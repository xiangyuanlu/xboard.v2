// Command simctl is the single entry point for every protocol simulator
// in this module. It discovers plugins via the registry (they register
// themselves in init()) and mounts each as a subcommand. Running
//
//	simctl modbus --ctrl-addr :8001 --points board.sim.json
//
// starts a Modbus simulator that listens on whatever ports the plugin
// publishes, plus the shared HTTP control plane on --ctrl-addr.
package main

import (
	"context"
	"fmt"
	"log/slog"
	"os"
	"os/signal"
	"syscall"

	"github.com/spf13/cobra"
	"github.com/spf13/pflag"

	// Importing plugins anonymously is what triggers their init() → Register.
	_ "github.com/xbrother/xboard.v2/e2e/simulators/plugins/lecs"
	_ "github.com/xbrother/xboard.v2/e2e/simulators/plugins/modbus"
	_ "github.com/xbrother/xboard.v2/e2e/simulators/plugins/santak"
	_ "github.com/xbrother/xboard.v2/e2e/simulators/plugins/snmp"

	"github.com/xbrother/xboard.v2/e2e/simulators/internal/control"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/fault"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/plugin"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/pointstore"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/telemetry"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/trace"
)

// sharedFlags are the knobs every plugin inherits. Plugin-specific flags are
// added by each plugin's BindFlags.
type sharedFlags struct {
	simJSON    string
	ctrlAddr   string
	logLevel   string
	traceOut   string
	configFile string
}

func main() {
	if err := rootCmd().Execute(); err != nil {
		fmt.Fprintln(os.Stderr, err)
		os.Exit(1)
	}
}

func rootCmd() *cobra.Command {
	root := &cobra.Command{
		Use:   "simctl",
		Short: "XBoard E2E protocol simulator launcher",
		Long: `simctl hosts protocol simulator plugins behind a common
control plane. Each subcommand runs exactly one protocol.`,
	}

	// enumerate plugins and build a subcommand for each
	plugin.ForEach(func(p plugin.Plugin) {
		sub := newPluginCmd(p)
		root.AddCommand(sub)
	})

	root.AddCommand(listCmd())
	return root
}

func newPluginCmd(p plugin.Plugin) *cobra.Command {
	var sf sharedFlags
	cmd := &cobra.Command{
		Use:   p.Name(),
		Short: fmt.Sprintf("run the %s simulator", p.Name()),
		RunE: func(cmd *cobra.Command, args []string) error {
			if err := applyConfigFile(cmd, p, sf.configFile); err != nil {
				return err
			}
			return runPlugin(cmd.Context(), p, sf)
		},
	}
	cmd.Flags().StringVarP(&sf.simJSON, "points", "p", "", "path to the .sim.json produced by pointtable2xlsx")
	cmd.Flags().StringVar(&sf.ctrlAddr, "ctrl-addr", ":8080", "HTTP control plane listen address")
	cmd.Flags().StringVar(&sf.logLevel, "log-level", "info", "log level: info | debug")
	cmd.Flags().StringVar(&sf.traceOut, "trace-out", "", "path to JSONL sim trace (consumed by e2e asserter); empty = disabled")
	cmd.Flags().StringVar(&sf.configFile, "config-file", "", "path to the plugin YAML runtime config")
	p.BindFlags(cmd)
	return cmd
}

func listCmd() *cobra.Command {
	return &cobra.Command{
		Use:   "list",
		Short: "list registered protocol plugins",
		Run: func(cmd *cobra.Command, args []string) {
			plugin.ForEach(func(p plugin.Plugin) {
				fmt.Println(p.Name())
			})
		},
	}
}

func runPlugin(parent context.Context, p plugin.Plugin, sf sharedFlags) error {
	logger := telemetry.NewLogger(sf.logLevel).With("plugin", p.Name())
	ctx, cancel := signal.NotifyContext(parent, syscall.SIGINT, syscall.SIGTERM)
	defer cancel()

	store, err := buildStore(sf.simJSON, logger)
	if err != nil {
		return err
	}
	profile := fault.NewProfile()

	tw, err := trace.NewWriter(sf.traceOut)
	if err != nil {
		return fmt.Errorf("open trace: %w", err)
	}
	defer tw.Close()

	ctrl := control.New(store, profile, sf.simJSON, control.Options{
		PluginName: p.Name(),
		Shutdown:   cancel,
		Trace:      tw,
	})

	rt := plugin.Runtime{
		Points:      store,
		Fault:       profile,
		Logger:      logger,
		Control:     ctrl,
		Trace:       tw,
		SimJSONPath: sf.simJSON,
	}

	tw.Emit(trace.Event{
		Event: trace.KindStart,
		Proto: p.Name(),
		Extra: map[string]any{
			"ctrlAddr": sf.ctrlAddr,
			"simJSON":  sf.simJSON,
			"points":   store.Len(),
		},
	})

	ctrlErrCh := make(chan error, 1)
	go func() { ctrlErrCh <- ctrl.Serve(ctx, sf.ctrlAddr) }()

	logger.Info("simctl start",
		slog.String("ctrl_addr", sf.ctrlAddr),
		slog.String("sim_json", sf.simJSON),
		slog.Int("points", store.Len()),
	)

	pluginErr := p.Start(ctx, rt)
	cancel()
	ctrlErr := <-ctrlErrCh

	switch {
	case pluginErr != nil:
		return fmt.Errorf("%s: %w", p.Name(), pluginErr)
	case ctrlErr != nil:
		return fmt.Errorf("control plane: %w", ctrlErr)
	}
	logger.Info("simctl stopped cleanly")
	return nil
}

func applyConfigFile(cmd *cobra.Command, p plugin.Plugin, path string) error {
	if path == "" {
		return nil
	}
	loader, ok := p.(plugin.ConfigFileLoader)
	if !ok {
		return fmt.Errorf("%s does not support --config-file", p.Name())
	}

	overrides := map[string]string{}
	cmd.Flags().Visit(func(f *pflag.Flag) {
		overrides[f.Name] = f.Value.String()
	})

	if err := loader.LoadConfigFile(path); err != nil {
		return err
	}
	for name, value := range overrides {
		if name == "config-file" {
			continue
		}
		if err := cmd.Flags().Set(name, value); err != nil {
			return err
		}
	}
	return nil
}

func buildStore(path string, logger *slog.Logger) (*pointstore.Store, error) {
	if path == "" {
		logger.Warn("no --points provided; starting with empty point store")
		return pointstore.New(), nil
	}
	return pointstore.Load(path)
}
