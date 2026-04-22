package harness

import (
	"context"
	"encoding/json"
	"net/http"
	"net/http/httptest"
	"os"
	"path/filepath"
	"strings"
	"sync"
	"testing"
	"time"
)

// TestHarness_TalksToSimctlAndEmitsIntent stubs a simctl control plane
// with httptest, drives the harness through SetValue / InjectFault /
// RevertFault / Wait / End, then verifies:
//
//  1. simctl received each call with the expected path + body.
//  2. intent.jsonl contains start / set-value / fault-on / fault-off /
//     wait / end records in the right order.
//
// verify() is NOT invoked (XboardTrace empty) because that would shell
// out to `asserter verify`.
func TestHarness_TalksToSimctlAndEmitsIntent(t *testing.T) {
	var mu sync.Mutex
	var calls []string
	srv := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		b, _ := func() ([]byte, error) { buf := make([]byte, 1024); n, _ := r.Body.Read(buf); return buf[:n], nil }()
		mu.Lock()
		calls = append(calls, r.Method+" "+r.URL.Path+" "+string(b))
		mu.Unlock()
		w.WriteHeader(http.StatusOK)
		_, _ = w.Write([]byte("{}"))
	}))
	defer srv.Close()

	tmp := t.TempDir()
	c := Start(t, Options{
		CaseID:    "smoke",
		SimctlURL: srv.URL,
		WorkDir:   tmp,
	})

	ctx := context.Background()
	c.SetValue(ctx, "rid1", "0x03/40001", 12.34)
	c.InjectFault(ctx, "rid1", map[string]any{"drop_rate": 100})
	c.Wait("convergence", 10*time.Millisecond)
	c.RevertFault(ctx, "rid1")
	c.Expect("rid1", 12.34)
	// End is called automatically via t.Cleanup.

	// Force cleanup now so we can assert on the intent stream.
	// t.Cleanup runs after the test body ends; to observe the file we
	// flush by explicitly ending:
	c.End()

	mu.Lock()
	defer mu.Unlock()
	if len(calls) != 3 {
		t.Fatalf("expected 3 simctl calls, got %d: %v", len(calls), calls)
	}
	wantPrefix := []string{
		"PUT /v1/points/0x03/40001",
		"POST /v1/inject",
		"POST /v1/inject/revert",
	}
	for i, want := range wantPrefix {
		if !strings.HasPrefix(calls[i], want) {
			t.Errorf("call[%d] mismatch: got %q want prefix %q", i, calls[i], want)
		}
	}

	raw, err := os.ReadFile(filepath.Join(tmp, "intent.jsonl"))
	if err != nil {
		t.Fatalf("read intent: %v", err)
	}
	lines := strings.Split(strings.TrimSpace(string(raw)), "\n")
	events := make([]string, 0, len(lines))
	for _, ln := range lines {
		var parsed map[string]any
		if err := json.Unmarshal([]byte(ln), &parsed); err != nil {
			t.Fatalf("intent line: %s err=%v", ln, err)
		}
		events = append(events, parsed["event"].(string))
	}
	wantEvents := []string{"case-start", "set-value", "fault-on", "wait", "fault-off", "expect", "case-end"}
	if len(events) != len(wantEvents) {
		t.Fatalf("intent events = %v, want %v", events, wantEvents)
	}
	for i, w := range wantEvents {
		if events[i] != w {
			t.Errorf("events[%d]=%s want %s", i, events[i], w)
		}
	}
}
