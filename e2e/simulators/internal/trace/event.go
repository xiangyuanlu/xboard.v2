// Package trace records simulator-side events in a stable JSONL schema so
// the e2e asserter can cross-check what the simulator actually said against
// what xboard later emitted on its output channels. Writes are append-only,
// one line per event, safe for concurrent use by protocol plugins.
//
// The file is the sim trace (one of the three inputs to the assertion
// engine: intent → sim → xboard). Keep the schema stable: external tools
// read it directly.
package trace

import (
	"encoding/json"
	"fmt"
	"io"
	"os"
	"path/filepath"
	"sync"
	"time"
)

// Kind is the event discriminator. All events share the top-level schema
// {ts, src:"sim", event, ...}; each kind brings its own payload fields.
type Kind string

const (
	// KindStart is emitted once when the simulator finishes boot and starts
	// accepting requests. It carries the plugin name and listen addresses.
	KindStart Kind = "start"

	// KindPointChanged means the point store's value for an address
	// changed (via .sim.json reload, control-plane PUT, or
	// plugin-initiated write-through).
	KindPointChanged Kind = "point_changed"

	// KindResponse means the simulator just replied (or declined to reply)
	// to a client request. It is the ground truth for what xboard received
	// on the wire for that address at that instant.
	KindResponse Kind = "response"

	// KindFaultInjected means the fault profile was updated (either via
	// POST /v1/inject or POST /v1/inject/revert).
	KindFaultInjected Kind = "fault_injected"

	// KindTrap / KindNotify are protocol-specific emissions (SNMP trap
	// push, LECS unsolicited frame). Asserter uses them to line up async
	// events with xboard's ingest.
	KindTrap   Kind = "trap"
	KindNotify Kind = "notify"
)

// Event is the universal record. Fields are intentionally flat so readers
// (Python/pandas, jq) don't need nested handling. Unknown fields on the
// reader side are ignored.
type Event struct {
	TS    float64 `json:"ts"`    // unix seconds with fractional ms
	Src   string  `json:"src"`   // always "sim"
	Event Kind    `json:"event"` // see Kind constants
	Proto string  `json:"proto,omitempty"`

	// Addressing. Every event references at most one point.
	Address string `json:"address,omitempty"`
	RID     string `json:"rid,omitempty"`

	// Value payloads.
	NewValue      any `json:"newValue,omitempty"`
	ReturnedValue any `json:"returnedValue,omitempty"`

	// Fault observation.
	FaultApplied string         `json:"faultApplied,omitempty"`
	FaultProfile map[string]any `json:"faultProfile,omitempty"`

	// Free-form context.
	Reason string         `json:"reason,omitempty"`
	Extra  map[string]any `json:"extra,omitempty"`
}

// Writer is the per-process append-only JSONL sink. Zero value is a no-op
// (all Emit calls are dropped); this lets plugins stay lean: they always
// call rt.Trace.Emit(...) without nil checks.
type Writer struct {
	mu sync.Mutex
	w  io.Writer
	// closer retains the file handle so Close is symmetric with Open.
	closer io.Closer
}

// NewWriter opens filename for append and returns a ready-to-use Writer.
// The parent directory is created if missing.
func NewWriter(filename string) (*Writer, error) {
	if filename == "" {
		return &Writer{}, nil
	}
	if err := os.MkdirAll(filepath.Dir(filename), 0o755); err != nil {
		return nil, fmt.Errorf("trace: mkdir %s: %w", filepath.Dir(filename), err)
	}
	f, err := os.OpenFile(filename, os.O_APPEND|os.O_CREATE|os.O_WRONLY, 0o644)
	if err != nil {
		return nil, fmt.Errorf("trace: open %s: %w", filename, err)
	}
	return &Writer{w: f, closer: f}, nil
}

// Close flushes and releases the underlying file. Safe on zero-value.
func (tw *Writer) Close() error {
	if tw == nil || tw.closer == nil {
		return nil
	}
	tw.mu.Lock()
	defer tw.mu.Unlock()
	err := tw.closer.Close()
	tw.closer = nil
	tw.w = nil
	return err
}

// Emit writes one Event. Fields TS and Src are filled in automatically if
// unset so plugins can pass the minimum needed. Concurrency-safe.
//
// Failures (disk full, closed file) are swallowed intentionally: losing a
// trace line must never crash the simulator. Callers wanting to surface
// write errors should use the slog logger.
func (tw *Writer) Emit(ev Event) {
	if tw == nil || tw.w == nil {
		return
	}
	if ev.TS == 0 {
		ev.TS = float64(time.Now().UnixNano()) / float64(time.Second)
	}
	if ev.Src == "" {
		ev.Src = "sim"
	}
	raw, err := json.Marshal(ev)
	if err != nil {
		return
	}
	raw = append(raw, '\n')
	tw.mu.Lock()
	_, _ = tw.w.Write(raw)
	tw.mu.Unlock()
}
