package engine

import (
	"testing"

	"github.com/xbrother/xboard.v2/e2e/asserter/internal/model"
)

func TestL2_MatchInSteady(t *testing.T) {
	in := caseBase(
		[]model.Event{
			{TS: 10, Src: model.SrcMQTT, RID: "a", Value: 1.2},
			{TS: 20, Src: model.SrcMQTT, RID: "a", Value: 3.4},
		},
		[]model.Event{
			{TS: 1, Src: model.SrcIntent, Event: "set-value", RID: "a", Value: 1.2},
		},
		[]model.Event{
			{TS: 1, Event: "point_changed", RID: "a", NewValue: 1.2},
			{TS: 19, Event: "point_changed", RID: "a", NewValue: 3.4},
		},
	)
	findings := NewL2(1e-4).Check(in)
	if len(findings) != 0 {
		t.Errorf("unexpected findings: %+v", findings)
	}
}

func TestL2_MismatchInSteady(t *testing.T) {
	in := caseBase(
		[]model.Event{
			{TS: 10, Src: model.SrcMQTT, RID: "a", Value: 999.0},
		},
		[]model.Event{
			{TS: 1, Src: model.SrcIntent, Event: "set-value", RID: "a", Value: 1.2},
		},
		[]model.Event{
			{TS: 1, Event: "point_changed", RID: "a", NewValue: 1.2},
		},
	)
	findings := NewL2(1e-4).Check(in)
	if len(findings) != 1 || findings[0].Severity != SevError {
		t.Errorf("want 1 error, got %+v", findings)
	}
}

func TestL2_IgnoreColdBoot(t *testing.T) {
	in := caseBase(
		[]model.Event{
			// During cold-boot (TS=2): xboard may publish 0; L2 must ignore.
			{TS: 2, Src: model.SrcMQTT, RID: "a", Value: 0.0},
			// Steady value is correct:
			{TS: 10, Src: model.SrcMQTT, RID: "a", Value: 1.2},
		},
		[]model.Event{
			{TS: 1, Src: model.SrcIntent, Event: "set-value", RID: "a", Value: 1.2},
		},
		[]model.Event{
			{TS: 1, Event: "point_changed", RID: "a", NewValue: 1.2},
		},
	)
	findings := NewL2(1e-4).Check(in)
	if len(findings) != 0 {
		t.Errorf("cold-boot sample must not be flagged: %+v", findings)
	}
}

func TestL2_IgnoreDuringFault(t *testing.T) {
	// Fault window: [10,15+3=18). Sample at 12 must not be checked.
	in := caseBase(
		[]model.Event{
			{TS: 12, Src: model.SrcMQTT, RID: "a", Value: 999.0},
			{TS: 25, Src: model.SrcMQTT, RID: "a", Value: 1.2},
		},
		[]model.Event{
			{TS: 1, Src: model.SrcIntent, Event: "set-value", RID: "a", Value: 1.2},
			{TS: 10, Src: model.SrcIntent, Event: "fault-on", RID: "a"},
			{TS: 15, Src: model.SrcIntent, Event: "fault-off", RID: "a"},
		},
		[]model.Event{
			{TS: 1, Event: "point_changed", RID: "a", NewValue: 1.2},
		},
	)
	findings := NewL2(1e-4).Check(in)
	if len(findings) != 0 {
		t.Errorf("fault-window sample must not be flagged: %+v", findings)
	}
}

func TestL2_PrefersSimOracleOverIntent(t *testing.T) {
	// Intent asked for 1.2; sim actually returned 1.3 (sim bug). L2
	// should compare xboard sample against sim's authoritative NewValue.
	in := caseBase(
		[]model.Event{
			// xboard mirrors sim: 1.3 — should PASS L2 because sim is
			// the primary oracle. The intent/sim mismatch belongs to L5
			// / three-way reconciliation (separate concern).
			{TS: 10, Src: model.SrcMQTT, RID: "a", Value: 1.3},
		},
		[]model.Event{
			{TS: 1, Src: model.SrcIntent, Event: "set-value", RID: "a", Value: 1.2},
		},
		[]model.Event{
			{TS: 1, Event: "point_changed", RID: "a", NewValue: 1.3},
		},
	)
	findings := NewL2(1e-4).Check(in)
	if len(findings) != 0 {
		t.Errorf("sim oracle preferred; got %+v", findings)
	}
}
