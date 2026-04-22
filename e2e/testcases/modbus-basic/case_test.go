// Package modbusbasic is the first end-to-end MVP case:
//
//	cold-boot → steady → drop-all fault → revert → steady (new value)
//
// It exercises the full three-trace pipeline:
//
//	intent.jsonl   (this test, via harness)
//	sim.jsonl      (simctl --trace-out)
//	xboard.jsonl   (asserter start --trace-out)
//
// and finishes with `asserter verify` gating the test outcome.
//
// Because this test requires real xboard, simctl and asserter processes
// running concurrently, it is skipped by default. Export XBOARD_E2E=1
// after `run.sh` has booted the sidecars to actually exercise it.
package modbusbasic

import (
	"context"
	"os"
	"testing"
	"time"

	"github.com/xbrother/xboard.v2/e2e/testcases/framework"
)

// Addresses and RIDs match modbus-basic.sim.json.
const (
	ridTemp  = "TEMP"
	ridVolt  = "VOLT"
	addrTemp = "0x04/30001"
	addrVolt = "0x04/30002"
)

// TestModbusBasic walks the canonical lifecycle. It is deliberately a
// single test function — each phase extends the intent timeline rather
// than spinning separate cases, so the asserter has a single contiguous
// trace to reconcile.
func TestModbusBasic(t *testing.T) {
	if os.Getenv("XBOARD_E2E") != "1" {
		t.Skip("requires simctl + xboard + asserter running; see run.sh (set XBOARD_E2E=1 to enable)")
	}

	simctl := envOr("SIMCTL_URL", "http://127.0.0.1:7600")
	workDir := envOr("WORK_DIR", "")

	c := harness.Start(t, harness.Options{
		CaseID:      "modbus-basic",
		SimctlURL:   simctl,
		WorkDir:     workDir,
		AsserterBin: os.Getenv("ASSERTER_BIN"),
		AsserterDir: envOr("ASSERTER_DIR", "../../asserter"),
		SimTrace:    envOr("SIM_TRACE", ""),
		XboardTrace: envOr("XBOARD_TRACE", ""),
		SimDoc:      envOr("SIM_DOC", "./modbus-basic.sim.json"),
		Layers:      []string{"L1", "L2", "L4", "L5"},
		Mode:        envOr("ASSERT_MODE", "ci"),
	})

	ctx := context.Background()

	// Phase 1: cold-boot settle. xboard is allowed to emit placeholder
	// zeros / UnKown for a convergence window; we just stake our claim
	// about the expected steady-state values.
	c.Expect(ridTemp, 30.5)
	c.Expect(ridVolt, 10.0)
	c.Wait("cold-boot convergence", convergenceWait())

	// Phase 2: push a new steady value via simctl PUT and wait for it
	// to propagate through the pipeline.
	c.SetValue(ctx, ridTemp, addrTemp, 42.0)
	c.Wait("push settle", convergenceWait())

	// Phase 3: inject a full-drop fault. xboard should downgrade
	// quality to OldData (enforced by L3 in nightly mode).
	c.InjectFault(ctx, ridTemp, map[string]any{"drop_rate": 100})
	c.Wait("hold fault", 5*time.Second)

	// Phase 4: revert the fault and wait for recovery. Expected steady
	// value is still 42.0 unless we changed it during the fault.
	c.RevertFault(ctx, ridTemp)
	c.Wait("post-fault convergence", convergenceWait())

	// Phase 5: final push to confirm pipeline still live after recovery.
	c.SetValue(ctx, ridTemp, addrTemp, 88.8)
	c.Expect(ridTemp, 88.8)
	c.Wait("final settle", convergenceWait())

	// c.End is registered via t.Cleanup in Start — it records case-end
	// and triggers asserter verify.
}

// convergenceWait returns the safety window we grant xboard for the
// data to move through scan + collect + north push. Configurable via
// CONVERGE_MS so nightly / slow CI runners can bump it without code
// changes. Defaults to 8s which is max(2*scanInterval, 3s) + 1s + pad.
func convergenceWait() time.Duration {
	if ms := os.Getenv("CONVERGE_MS"); ms != "" {
		if d, err := time.ParseDuration(ms + "ms"); err == nil {
			return d
		}
	}
	return 8 * time.Second
}

func envOr(key, fallback string) string {
	if v := os.Getenv(key); v != "" {
		return v
	}
	return fallback
}
