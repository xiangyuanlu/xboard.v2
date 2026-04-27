// Package plugin defines the contract between cmd/simctl and individual
// protocol simulators. Every protocol (modbus, snmp, santak, lecs, ...) ships
// its own package whose init() calls Register. Main walks the registry and
// mounts each plugin as a cobra subcommand at startup.
package plugin

import (
	"context"
	"fmt"
	"log/slog"
	"sort"
	"sync"

	"github.com/spf13/cobra"

	"github.com/xbrother/xboard.v2/e2e/simulators/internal/control"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/fault"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/pointstore"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/trace"
)

// Runtime bundles everything a protocol plugin needs at start time: point
// store to answer reads, fault profile to misbehave on demand, shared logger,
// and the HTTP control mux so plugins can mount protocol-specific endpoints
// (for example /v1/snmp/trap). Trace is never nil – plugins can unconditionally
// call rt.Trace.Emit(...).
type Runtime struct {
	Points  *pointstore.Store
	Fault   *fault.Profile
	Logger  *slog.Logger
	Control *control.Server
	Trace   *trace.Writer
	// SimJSONPath is remembered so /v1/points/reload can re-read the file.
	SimJSONPath string
}

// Plugin is implemented by every protocol simulator. Start blocks until ctx
// is cancelled, then performs a graceful shutdown.
type Plugin interface {
	Name() string
	BindFlags(cmd *cobra.Command)
	Start(ctx context.Context, rt Runtime) error
}

// ConfigFileLoader is implemented by plugins that can decode a YAML runtime
// configuration file before Start. cmd/simctl applies the file first, then
// reapplies explicit CLI overrides.
type ConfigFileLoader interface {
	LoadConfigFile(path string) error
}

var (
	mu       sync.RWMutex
	registry = map[string]Plugin{}
)

// Register publishes a plugin under its Name. Panics on duplicate so wiring
// mistakes are caught at process start, not mid-test.
func Register(p Plugin) {
	mu.Lock()
	defer mu.Unlock()
	name := p.Name()
	if _, dup := registry[name]; dup {
		panic(fmt.Sprintf("simulator plugin %q registered twice", name))
	}
	registry[name] = p
}

// ForEach iterates plugins in deterministic name order. Used by main to build
// cobra subcommands and by tests that enumerate plugins.
func ForEach(fn func(Plugin)) {
	mu.RLock()
	names := make([]string, 0, len(registry))
	for n := range registry {
		names = append(names, n)
	}
	mu.RUnlock()
	sort.Strings(names)
	for _, n := range names {
		mu.RLock()
		p := registry[n]
		mu.RUnlock()
		fn(p)
	}
}

// Lookup returns the plugin registered under name (nil if absent).
func Lookup(name string) Plugin {
	mu.RLock()
	defer mu.RUnlock()
	return registry[name]
}
