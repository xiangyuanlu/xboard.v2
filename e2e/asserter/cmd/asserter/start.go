package main

import (
	"context"
	"fmt"
	"log/slog"
	"os"
	"os/signal"
	"sync"
	"syscall"

	"github.com/spf13/cobra"

	"github.com/xbrother/xboard.v2/e2e/asserter/internal/collector"
	"github.com/xbrother/xboard.v2/e2e/asserter/internal/model"
)

// startFlags groups the command-line knobs for `asserter start`.
type startFlags struct {
	caseID    string
	config    string
	traceOut  string
	logLevel  string
	httpBase  string
	httpRIDs  []string
	mqttURL   string
	mqttTopic string
	natsURL   string
	natsSubj  string
}

func startCmd() *cobra.Command {
	var f startFlags
	cmd := &cobra.Command{
		Use:   "start",
		Short: "boot collectors (HTTP / MQTT / NATS) and write xboard.jsonl until SIGTERM",
		RunE: func(cmd *cobra.Command, args []string) error {
			return runStart(cmd.Context(), f)
		},
	}
	cmd.Flags().StringVar(&f.caseID, "case", "", "case id (used in logs / pidfile)")
	cmd.Flags().StringVar(&f.config, "config", "", "YAML collector config (overrides CLI flags)")
	cmd.Flags().StringVar(&f.traceOut, "trace-out", "", "path to xboard.jsonl (required)")
	cmd.Flags().StringVar(&f.logLevel, "log-level", "info", "info | debug")
	cmd.Flags().StringVar(&f.httpBase, "http-base", "", "xboard HTTP base URL, e.g. http://127.0.0.1:8990")
	cmd.Flags().StringSliceVar(&f.httpRIDs, "http-rid", nil, "rids to poll (repeatable)")
	cmd.Flags().StringVar(&f.mqttURL, "mqtt-url", "", "MQTT broker URL, e.g. tcp://127.0.0.1:1883")
	cmd.Flags().StringVar(&f.mqttTopic, "mqtt-topic", "xlink/v1/+/bizmod.UpSide/PushValue", "MQTT subscribe pattern")
	cmd.Flags().StringVar(&f.natsURL, "nats-url", "", "NATS URL, e.g. nats://127.0.0.1:4222")
	cmd.Flags().StringVar(&f.natsSubj, "nats-subject", "xboard", "NATS subject")
	_ = cmd.MarkFlagRequired("trace-out")
	return cmd
}

func runStart(parent context.Context, f startFlags) error {
	logger := newLogger(f.logLevel).With("case", f.caseID)

	w, err := model.NewWriter(f.traceOut)
	if err != nil {
		return fmt.Errorf("open trace-out: %w", err)
	}
	defer w.Close()

	cfg, err := loadCollectorConfig(f)
	if err != nil {
		return err
	}
	collectors := buildCollectors(cfg, w, logger)
	if len(collectors) == 0 {
		return fmt.Errorf("no collectors configured; need at least one of --http-base / --mqtt-url / --nats-url")
	}

	ctx, cancel := signal.NotifyContext(parent, syscall.SIGINT, syscall.SIGTERM)
	defer cancel()

	var wg sync.WaitGroup
	errCh := make(chan error, len(collectors))
	for _, c := range collectors {
		wg.Add(1)
		go func(c collector.Collector) {
			defer wg.Done()
			if err := c.Start(ctx); err != nil {
				errCh <- fmt.Errorf("%s: %w", c.Name(), err)
			}
		}(c)
	}
	logger.Info("asserter collectors started", "count", len(collectors))
	wg.Wait()
	close(errCh)
	for e := range errCh {
		if e != nil {
			return e
		}
	}
	return nil
}

func buildCollectors(cfg *collector.Config, w *model.Writer, logger *slog.Logger) []collector.Collector {
	var out []collector.Collector
	if cfg.HTTP != nil && cfg.HTTP.BaseURL != "" {
		out = append(out, collector.NewHTTP(*cfg.HTTP, w, logger.With("ch", "http")))
	}
	if cfg.MQTT != nil && cfg.MQTT.BrokerURL != "" {
		out = append(out, collector.NewMQTT(*cfg.MQTT, w, logger.With("ch", "mqtt")))
	}
	if cfg.NATS != nil && cfg.NATS.URL != "" {
		out = append(out, collector.NewNATS(*cfg.NATS, w, logger.With("ch", "nats")))
	}
	return out
}

func loadCollectorConfig(f startFlags) (*collector.Config, error) {
	// Future: parse f.config (YAML) here. Keep CLI-flag assembly for the
	// scaffold so asserter can be smoke-tested without a config file.
	cfg := &collector.Config{}
	if f.httpBase != "" {
		cfg.HTTP = &collector.HTTPConfig{
			BaseURL: f.httpBase,
			RIDs:    f.httpRIDs,
		}
	}
	if f.mqttURL != "" {
		cfg.MQTT = &collector.MQTTConfig{
			BrokerURL: f.mqttURL,
			Topic:     f.mqttTopic,
		}
	}
	if f.natsURL != "" {
		cfg.NATS = &collector.NATSConfig{
			URL:     f.natsURL,
			Subject: f.natsSubj,
		}
	}
	return cfg, nil
}

func newLogger(level string) *slog.Logger {
	lvl := slog.LevelInfo
	if level == "debug" {
		lvl = slog.LevelDebug
	}
	return slog.New(slog.NewTextHandler(os.Stderr, &slog.HandlerOptions{Level: lvl}))
}
