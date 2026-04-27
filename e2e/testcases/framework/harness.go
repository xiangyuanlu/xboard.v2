// Package harness is the Go test DSL that drives an xboard E2E case.
//
// A Case has three responsibilities:
//
//  1. Record the test script's INTENT into intent.jsonl so the asserter
//     can later reconcile it against sim.jsonl and xboard.jsonl.
//
//  2. Talk to simctl's control plane to actually change simulator state —
//     set point values, inject faults, revert them.
//
//  3. At shutdown, invoke `asserter verify` on the captured traces and
//     fail the Go test with the JUnit summary when findings block.
//
// Process topology the harness ASSUMES is already running (via
// testcases/<case>/run.sh):
//
//   simctl ... --ctrl-addr 127.0.0.1:7600 --trace-out sim.jsonl
//   asserter start --trace-out xboard.jsonl --http-base ... --mqtt-url ... --nats-url ...
//   xboard (production binary) pointed at the simulator
//
// The harness talks to simctl's control plane, writes intent.jsonl
// locally, then (at End) kills those sidecars via signals written to the
// respective pidfiles and invokes `asserter verify`.
package harness

import (
	"bytes"
	"context"
	"encoding/json"
	"fmt"
	"io"
	"net/http"
	"os"
	"os/exec"
	"path/filepath"
	"testing"
	"time"

	"github.com/xbrother/xboard.v2/e2e/asserter/intent"
)

// Options configures one Case. All paths are relative to the test's
// working directory unless absolute.
type Options struct {
	CaseID      string
	SimctlURL   string // http://host:port
	WorkDir     string // where intent.jsonl / reports/ live; default os.TempDir()+"/asserter-<CaseID>"

	// Asserter invocation for the verify step.
	AsserterBin string   // path to the built asserter binary; empty → `go run ./cmd/asserter`
	AsserterDir string   // module dir when AsserterBin is empty
	SimTrace    string   // path to sim.jsonl produced by simctl
	XboardTrace string   // path to xboard.jsonl produced by asserter start
	SimDoc      string   // path to the .sim.json (for scanInterval)
	Layers      []string // default {"L1","L2","L4","L5"}
	Mode        string   // "ci" | "nightly"
	RelTol      float64  // default 1e-4
	NorthPushMs int      // default 1000

	HTTPClient *http.Client
}

// Case is the harness handle. Construct with Start, drive with the
// action methods, finalise with End — typically via t.Cleanup.
type Case struct {
	t       *testing.T
	opts    Options
	emitter *intent.Emitter
	hc      *http.Client
}

// Start registers a case, emits case-start into intent.jsonl, and
// installs a t.Cleanup that invokes End automatically. Returning an
// error fails the test immediately.
func Start(t *testing.T, opts Options) *Case {
	t.Helper()
	if opts.CaseID == "" {
		t.Fatal("harness.Start: CaseID required")
	}
	if opts.WorkDir == "" {
		opts.WorkDir = filepath.Join(os.TempDir(), "asserter-"+opts.CaseID)
	}
	if err := os.MkdirAll(opts.WorkDir, 0o755); err != nil {
		t.Fatalf("harness: mkdir %s: %v", opts.WorkDir, err)
	}
	if opts.HTTPClient == nil {
		opts.HTTPClient = &http.Client{Timeout: 5 * time.Second}
	}
	if len(opts.Layers) == 0 {
		opts.Layers = []string{"L1", "L2", "L4", "L5"}
	}
	if opts.Mode == "" {
		opts.Mode = "ci"
	}
	if opts.RelTol == 0 {
		opts.RelTol = 1e-4
	}
	if opts.NorthPushMs == 0 {
		opts.NorthPushMs = 1000
	}

	intentPath := filepath.Join(opts.WorkDir, "intent.jsonl")
	em, err := intent.NewEmitter(intentPath)
	if err != nil {
		t.Fatalf("harness: open intent.jsonl: %v", err)
	}
	c := &Case{t: t, opts: opts, emitter: em, hc: opts.HTTPClient}
	c.emitter.Emit(intent.KindCaseStart, "", nil, map[string]any{
		"case": opts.CaseID, "mode": opts.Mode,
	})
	t.Cleanup(func() { c.End() })
	return c
}

// IntentPath returns the intent.jsonl location — used by the run script
// to wire it back into `asserter verify`.
func (c *Case) IntentPath() string { return filepath.Join(c.opts.WorkDir, "intent.jsonl") }

// WorkDir exposes the temp work dir so external tools (verify command,
// report readers) can pick it up.
func (c *Case) WorkDir() string { return c.opts.WorkDir }

// SetValue overwrites the simulator's point value and records the intent.
// rid is the xboard-facing standardID; addr is simctl's address path
// (e.g. "0x03/40001" for Modbus, "1.3.6.1.2.1.1.3.0" for SNMP).
func (c *Case) SetValue(ctx context.Context, rid, addr string, value any) {
	c.t.Helper()
	body, err := json.Marshal(map[string]any{"value": value})
	if err != nil {
		c.t.Fatalf("SetValue marshal: %v", err)
	}
	url := fmt.Sprintf("%s/v1/points/%s", c.opts.SimctlURL, addr)
	c.do(ctx, http.MethodPut, url, body)
	c.emitter.Emit(intent.KindSetValue, rid, value, map[string]any{"address": addr})
}

// InjectFault sends a POST /v1/inject. profile is a free-form map
// matching fault.Spec fields ({delay_ms, error_rate, drop_rate, ...}).
func (c *Case) InjectFault(ctx context.Context, rid string, profile map[string]any) {
	c.t.Helper()
	body, err := json.Marshal(profile)
	if err != nil {
		c.t.Fatalf("InjectFault marshal: %v", err)
	}
	c.do(ctx, http.MethodPost, c.opts.SimctlURL+"/v1/inject", body)
	c.emitter.Emit(intent.KindFaultOn, rid, nil, profile)
}

// RevertFault clears the fault profile.
func (c *Case) RevertFault(ctx context.Context, rid string) {
	c.t.Helper()
	c.do(ctx, http.MethodPost, c.opts.SimctlURL+"/v1/inject/revert", nil)
	c.emitter.Emit(intent.KindFaultOff, rid, nil, nil)
}

// Expect records an expectation (engine layers read this as a gating
// oracle). Does NOT contact simctl.
func (c *Case) Expect(rid string, value any) {
	c.emitter.Emit(intent.KindExpect, rid, value, nil)
}

// Wait pauses the goroutine and records a small marker. Use instead of
// raw time.Sleep so the intent stream shows explicit pacing.
func (c *Case) Wait(reason string, d time.Duration) {
	c.t.Helper()
	c.emitter.Emit(intent.Kind("wait"), "", nil, map[string]any{
		"reason": reason, "durationMs": d.Milliseconds(),
	})
	time.Sleep(d)
}

// End finalises the case: emits case-end, closes intent.jsonl, then (if
// asserter traces are wired in Options) invokes `asserter verify` and
// fails the test on blocking findings. Idempotent.
func (c *Case) End() {
	if c.emitter == nil {
		return
	}
	c.emitter.Emit(intent.KindCaseEnd, "", nil, nil)
	_ = c.emitter.Close()
	c.emitter = nil

	if c.opts.XboardTrace == "" {
		// No xboard trace configured → the harness is being used as a
		// pure driver (e.g. to exercise simctl). Skip verify.
		return
	}
	if err := c.runVerify(); err != nil {
		c.t.Fatalf("asserter verify: %v", err)
	}
}

// runVerify shells out to the asserter binary. When AsserterBin is empty
// we fall back to `go run ./cmd/asserter` in AsserterDir — developer
// ergonomics beat startup latency in a test context.
func (c *Case) runVerify() error {
	reportsDir := filepath.Join(c.opts.WorkDir, "reports")
	args := []string{
		"verify",
		"--case", c.opts.CaseID,
		"--mode", c.opts.Mode,
		"--sim-trace", c.opts.SimTrace,
		"--intent", c.IntentPath(),
		"--xboard-trace", c.opts.XboardTrace,
		"--layers", join(c.opts.Layers, ","),
		"--rel-tol", fmt.Sprintf("%g", c.opts.RelTol),
		"--north-push-interval-ms", fmt.Sprintf("%d", c.opts.NorthPushMs),
		"--reports-dir", reportsDir,
	}
	if c.opts.SimDoc != "" {
		args = append(args, "--sim-doc", c.opts.SimDoc)
	}

	var cmd *exec.Cmd
	if c.opts.AsserterBin != "" {
		cmd = exec.Command(c.opts.AsserterBin, args...)
	} else {
		if c.opts.AsserterDir == "" {
			return fmt.Errorf("asserter: need AsserterBin or AsserterDir")
		}
		cmd = exec.Command("go", append([]string{"run", "./cmd/asserter"}, args...)...)
		cmd.Dir = c.opts.AsserterDir
	}
	cmd.Stdout = newTee(os.Stdout)
	cmd.Stderr = newTee(os.Stderr)
	return cmd.Run()
}

// do is the thin HTTP helper. It fails the test on transport errors and
// non-2xx responses — tests should react to specific simctl errors before
// they bubble up here.
func (c *Case) do(ctx context.Context, method, url string, body []byte) {
	c.t.Helper()
	req, err := http.NewRequestWithContext(ctx, method, url, bytes.NewReader(body))
	if err != nil {
		c.t.Fatalf("harness: build %s %s: %v", method, url, err)
	}
	if body != nil {
		req.Header.Set("Content-Type", "application/json")
	}
	resp, err := c.hc.Do(req)
	if err != nil {
		c.t.Fatalf("harness: %s %s: %v", method, url, err)
	}
	defer resp.Body.Close()
	if resp.StatusCode < 200 || resp.StatusCode >= 300 {
		raw, _ := io.ReadAll(resp.Body)
		c.t.Fatalf("harness: %s %s -> %d: %s", method, url, resp.StatusCode, string(raw))
	}
}

// join avoids pulling in strings for a single use on the hot path.
func join(parts []string, sep string) string {
	if len(parts) == 0 {
		return ""
	}
	out := parts[0]
	for _, p := range parts[1:] {
		out += sep + p
	}
	return out
}

// tee is a tiny writer that just forwards to w — kept so we can swap in
// a log prefix later without touching call sites.
type tee struct{ w io.Writer }

func newTee(w io.Writer) *tee         { return &tee{w: w} }
func (t *tee) Write(p []byte) (int, error) { return t.w.Write(p) }
