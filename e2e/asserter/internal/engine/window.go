package engine

import (
	"math"
	"sort"

	"github.com/xbrother/xboard.v2/e2e/asserter/internal/model"
)

// Window is a half-open time interval [Start, End). Steady-state windows
// are the segments of a test run during which xboard should be reporting
// the true simulator value on every enabled channel.
type Window struct {
	Start float64
	End   float64
}

// Contains reports whether ts ∈ [Start, End).
func (w Window) Contains(ts float64) bool { return ts >= w.Start && ts < w.End }

// SteadyWindows returns the steady-state windows for the case: the
// complement of (fault-on intervals ∪ post-fault convergence windows ∪
// case-start convergence window).
//
// Algorithm:
//  1. Find case boundaries from intent events: KindCaseStart / KindCaseEnd.
//     If absent, fall back to min/max TS across all timelines.
//  2. Treat each intent fault-on → fault-off pair as a "dirty" interval.
//  3. Extend each dirty interval's END by ConvergenceWindow(...) because
//     xboard is allowed to lag while the simulator is returning again.
//  4. Also treat case-start → case-start + ConvergenceWindow(...) as dirty
//     (cold-boot placeholder zeros / "-").
//  5. Subtract the union of dirty intervals from [caseStart, caseEnd].
func SteadyWindows(in Input) []Window {
	start, end := caseBounds(in)
	if end <= start {
		return nil
	}

	scanMs := 5000
	if in.SimDoc != nil && in.SimDoc.ScanIntervalMs > 0 {
		scanMs = in.SimDoc.ScanIntervalMs
	}
	conv := model.ConvergenceWindow(scanMs, in.NorthPushIntervalMs).Seconds()

	dirty := []Window{{Start: start, End: start + conv}}

	faultOn := math.NaN()
	for _, ev := range in.Intent.Events() {
		switch ev.Event {
		case "fault-on":
			faultOn = ev.TS
		case "fault-off":
			if !math.IsNaN(faultOn) {
				dirty = append(dirty, Window{Start: faultOn, End: ev.TS + conv})
				faultOn = math.NaN()
			}
		}
	}
	if !math.IsNaN(faultOn) {
		// fault never turned off — the rest of the run is dirty.
		dirty = append(dirty, Window{Start: faultOn, End: end})
	}

	return subtract(Window{Start: start, End: end}, dirty)
}

func caseBounds(in Input) (float64, float64) {
	start, end := math.Inf(1), math.Inf(-1)
	for _, ev := range in.Intent.Events() {
		if ev.Event == "case-start" {
			start = math.Min(start, ev.TS)
		}
		if ev.Event == "case-end" {
			end = math.Max(end, ev.TS)
		}
	}
	if math.IsInf(start, 1) || math.IsInf(end, -1) {
		// Fall back to the widest envelope across all inputs.
		for _, tl := range []*model.Timeline{in.Intent, in.Sim, in.Xboard} {
			if tl == nil || tl.Len() == 0 {
				continue
			}
			ev := tl.Events()
			if ev[0].TS < start || math.IsInf(start, 1) {
				start = ev[0].TS
			}
			if ev[len(ev)-1].TS > end || math.IsInf(end, -1) {
				end = ev[len(ev)-1].TS
			}
		}
	}
	if math.IsInf(start, 1) || math.IsInf(end, -1) {
		return 0, 0
	}
	return start, end
}

// subtract returns base \ dirty, assuming base is the full run window and
// dirty is an unsorted collection of possibly-overlapping intervals.
func subtract(base Window, dirty []Window) []Window {
	if len(dirty) == 0 {
		return []Window{base}
	}
	sorted := make([]Window, len(dirty))
	copy(sorted, dirty)
	sort.Slice(sorted, func(i, j int) bool { return sorted[i].Start < sorted[j].Start })

	// Merge overlapping dirty intervals.
	merged := []Window{sorted[0]}
	for _, w := range sorted[1:] {
		last := &merged[len(merged)-1]
		if w.Start <= last.End {
			if w.End > last.End {
				last.End = w.End
			}
		} else {
			merged = append(merged, w)
		}
	}

	out := make([]Window, 0, len(merged)+1)
	cursor := base.Start
	for _, d := range merged {
		if d.Start > cursor {
			out = append(out, Window{Start: cursor, End: math.Min(d.Start, base.End)})
		}
		if d.End > cursor {
			cursor = d.End
		}
		if cursor >= base.End {
			break
		}
	}
	if cursor < base.End {
		out = append(out, Window{Start: cursor, End: base.End})
	}
	return out
}

// AnySteadyWindowContains returns true if ts falls inside any Window in ws.
func AnySteadyWindowContains(ws []Window, ts float64) bool {
	for _, w := range ws {
		if w.Contains(ts) {
			return true
		}
	}
	return false
}
