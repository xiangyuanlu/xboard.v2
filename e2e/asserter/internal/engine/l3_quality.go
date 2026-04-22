package engine

import (
	"fmt"

	"github.com/xbrother/xboard.v2/e2e/asserter/internal/model"
)

// L3 enforces the quality / status contract across the three phases of a
// case:
//
//   - Cold-boot / convergence: no assertion (transient by definition).
//   - Steady state: for every xboard sample that carries a quality
//     field, quality must be Good (0) and status must be Normal-ish.
//   - Fault-on interval (before convergence end): for every sample
//     xboard produces while the simulator is refusing to answer, quality
//     must NOT be Good. If xboard keeps publishing quality=Good while
//     sim is dropping, that's a genuine bug (stale read served as fresh).
//
// L3 is warn-only in CI mode per the spec (nightly gates on it). The
// engine driver's isBlocking() decides blocking vs informational based on
// Severity + Mode.
type L3 struct{}

// NewL3 constructs an L3 checker.
func NewL3() *L3 { return &L3{} }

// Name implements Layer.
func (l *L3) Name() string { return "L3" }

// Check implements Layer.
func (l *L3) Check(in Input) []Finding {
	steady := SteadyWindows(in)
	faults := faultWindows(in)

	var findings []Finding
	for _, ch := range enabledChannels(in.Xboard) {
		for _, ev := range in.Xboard.FilterBySource(ch).Events() {
			if ev.Quality == nil && ev.Status == nil {
				continue // channel payload doesn't carry contract data
			}
			switch {
			case AnySteadyWindowContains(steady, ev.TS):
				findings = append(findings, l.checkSteady(ch, ev)...)
			case inFault(faults, ev.TS):
				findings = append(findings, l.checkFault(ch, ev)...)
			}
		}
	}
	if len(findings) == 0 {
		return nil
	}
	return findings
}

// checkSteady ensures xboard's samples in steady windows carry Good
// quality and non-failure status. Anything else means xboard is
// advertising suspect data as fresh — report as WARN.
func (l *L3) checkSteady(ch model.Source, ev model.Event) []Finding {
	var out []Finding
	if ev.Quality != nil && *ev.Quality != model.QualityGood {
		out = append(out, Finding{
			Layer:    "L3",
			RID:      ev.RID,
			Channel:  string(ch),
			Severity: SevWarn,
			Message: fmt.Sprintf("steady sample has non-Good quality=%d (expected %d)",
				*ev.Quality, model.QualityGood),
			Evidence: []model.Event{ev},
		})
	}
	if ev.Status != nil && !model.IsNormalStatus(*ev.Status) {
		out = append(out, Finding{
			Layer:    "L3",
			RID:      ev.RID,
			Channel:  string(ch),
			Severity: SevWarn,
			Message: fmt.Sprintf("steady sample has non-normal status=%d", *ev.Status),
			Evidence: []model.Event{ev},
		})
	}
	return out
}

// checkFault ensures xboard *doesn't* advertise Good/Normal while the sim
// is dropping. Allowing quality=Good during a drop means xboard is
// serving cached values as live — the exact bug L3 guards against.
func (l *L3) checkFault(ch model.Source, ev model.Event) []Finding {
	var out []Finding
	if ev.Quality != nil && *ev.Quality == model.QualityGood &&
		ev.Status != nil && model.IsNormalStatus(*ev.Status) {
		out = append(out, Finding{
			Layer:    "L3",
			RID:      ev.RID,
			Channel:  string(ch),
			Severity: SevWarn,
			Message: fmt.Sprintf("fault-window sample still reports Good+Normal (quality=%d,status=%d); xboard may be serving cached value as fresh",
				*ev.Quality, *ev.Status),
			Evidence: []model.Event{ev},
		})
	}
	return out
}

// faultWindows extracts the intent-declared fault intervals (excluding
// the convergence tail that SteadyWindows adds). L3 uses them to check
// xboard's behaviour DURING the fault, not during the catch-up window.
func faultWindows(in Input) []Window {
	var out []Window
	var on float64
	active := false
	for _, ev := range in.Intent.Events() {
		switch ev.Event {
		case "fault-on":
			on = ev.TS
			active = true
		case "fault-off":
			if active {
				out = append(out, Window{Start: on, End: ev.TS})
				active = false
			}
		}
	}
	if active {
		// fault-on without a matching fault-off: extend to end of case.
		start, end := caseBounds(in)
		if on > start {
			out = append(out, Window{Start: on, End: end})
		}
	}
	return out
}

func inFault(ws []Window, ts float64) bool {
	for _, w := range ws {
		if w.Contains(ts) {
			return true
		}
	}
	return false
}
