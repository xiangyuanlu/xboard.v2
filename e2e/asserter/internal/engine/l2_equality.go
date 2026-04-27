package engine

import (
	"fmt"

	"github.com/xbrother/xboard.v2/e2e/asserter/internal/model"
)

// L2 enforces functional equality inside steady-state windows: every
// xboard sample in a steady window must equal the oracle value at that
// instant. The oracle is, in order of preference:
//
//   1. sim KindPointChanged latest before this sample's TS (authoritative
//      — the simulator's internal store is the source of truth)
//   2. intent KindSetValue latest before this sample's TS (what the test
//      script asked for, used when the sim doesn't self-report)
//
// If neither oracle exists before the sample, the sample is skipped
// (there's nothing to compare against — likely a stale value from a
// previous case).
type L2 struct {
	RelTol float64
	// MaxFindingsPerRID caps the number of L2 findings per (rid,channel)
	// to keep reports readable. Zero means unlimited.
	MaxFindingsPerRID int
}

// NewL2 builds an L2 checker.
func NewL2(relTol float64) *L2 {
	return &L2{RelTol: relTol, MaxFindingsPerRID: 5}
}

// Name implements Layer.
func (l *L2) Name() string { return "L2" }

// Check implements Layer.
func (l *L2) Check(in Input) []Finding {
	steady := SteadyWindows(in)
	if len(steady) == 0 {
		return []Finding{{
			Layer:    "L2",
			RID:      "*",
			Severity: SevWarn,
			Message:  "no steady-state windows — L2 is vacuously satisfied",
		}}
	}

	// Build oracle timelines per RID, filtered to the relevant event kinds.
	simByRID := oracleByRID(in.Sim, func(e model.Event) bool {
		return e.Event == "point_changed" && e.NewValue != nil
	})
	intentByRID := oracleByRID(in.Intent, func(e model.Event) bool {
		return e.Event == "set-value" && e.Value != nil
	})

	var findings []Finding
	perRIDCount := map[string]int{}

	for _, ch := range enabledChannels(in.Xboard) {
		for _, ev := range in.Xboard.FilterBySource(ch).Events() {
			if !AnySteadyWindowContains(steady, ev.TS) {
				continue
			}
			oracle, ok := lookupOracle(simByRID, intentByRID, ev.RID, ev.TS)
			if !ok {
				continue
			}
			if model.ValueEqual(ev.EffectiveValue(), oracle, l.RelTol) {
				continue
			}
			key := string(ch) + "|" + ev.RID
			if l.MaxFindingsPerRID > 0 && perRIDCount[key] >= l.MaxFindingsPerRID {
				continue
			}
			perRIDCount[key]++
			findings = append(findings, Finding{
				Layer:    "L2",
				RID:      ev.RID,
				Channel:  string(ch),
				Severity: SevError,
				Message: fmt.Sprintf("steady-state value mismatch: got %v, oracle %v",
					ev.EffectiveValue(), oracle),
				Evidence: []model.Event{ev},
			})
		}
	}
	return findings
}

type oracleIndex map[string]*model.Timeline

// oracleByRID groups events by RID into per-RID timelines so lookup is
// O(log N) per xboard sample rather than O(N²) overall.
func oracleByRID(src *model.Timeline, keep func(model.Event) bool) oracleIndex {
	buckets := map[string][]model.Event{}
	for _, ev := range src.Events() {
		if !keep(ev) || ev.RID == "" {
			continue
		}
		buckets[ev.RID] = append(buckets[ev.RID], ev)
	}
	out := make(oracleIndex, len(buckets))
	for rid, evs := range buckets {
		out[rid] = model.NewTimeline(evs)
	}
	return out
}

// lookupOracle returns the best-known true value for rid at ts, with
// preference: sim.point_changed > intent.set-value.
func lookupOracle(sim, intent oracleIndex, rid string, ts float64) (any, bool) {
	if tl, ok := sim[rid]; ok {
		if ev, ok := tl.ValueAt(ts); ok {
			return ev.EffectiveValue(), true
		}
	}
	if tl, ok := intent[rid]; ok {
		if ev, ok := tl.ValueAt(ts); ok {
			return ev.EffectiveValue(), true
		}
	}
	return nil, false
}
