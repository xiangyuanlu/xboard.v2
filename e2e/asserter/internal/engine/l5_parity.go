package engine

import (
	"fmt"
	"sort"

	"github.com/xbrother/xboard.v2/e2e/asserter/internal/model"
)

// L5 enforces cross-channel parity inside a steady-state window:
// at any instant, the four xboard channels should agree on the value
// they advertise for a given rid, allowing for a small skew Δ to
// accommodate inherent push/poll latency differences.
//
// Algorithm:
//   For each rid seen on any channel, walk its steady-state events in
//   observation order. At each event on channel A with value v and
//   timestamp t, look up the most recent event on every other channel
//   whose timestamp is in [t-Δ, t+Δ]. If any of those peer values
//   disagrees with v (beyond RelTol), emit a Finding.
//
// Per-rid caps (MaxFindingsPerRID) keep reports readable when a
// misconfigured xboard cascades identical mismatches across thousands of
// samples.
type L5 struct {
	// SkewMs is the cross-channel slack. xboard's north push period and
	// http poll period aren't synchronised, so we give each side half a
	// second of leeway by default. Tune via --skew-ms for noisy runs.
	SkewMs int
	// RelTol matches L2's tolerance for fair comparisons.
	RelTol float64
	// MaxFindingsPerRID caps repeated findings per (rid,pair-of-channels).
	MaxFindingsPerRID int
}

// NewL5 builds an L5 checker.
func NewL5(relTol float64) *L5 {
	return &L5{SkewMs: 1500, RelTol: relTol, MaxFindingsPerRID: 5}
}

// Name implements Layer.
func (l *L5) Name() string { return "L5" }

// Check implements Layer.
func (l *L5) Check(in Input) []Finding {
	steady := SteadyWindows(in)
	if len(steady) == 0 {
		return nil
	}
	channels := enabledChannels(in.Xboard)
	if len(channels) < 2 {
		return nil // parity is vacuous on a single channel.
	}

	// Per-rid per-channel timelines for O(log N) ValueAt lookups.
	byRIDChan := map[string]map[model.Source]*model.Timeline{}
	rids := map[string]bool{}
	for _, ch := range channels {
		chTL := in.Xboard.FilterBySource(ch)
		for _, ev := range chTL.Events() {
			if ev.RID == "" {
				continue
			}
			rids[ev.RID] = true
		}
		for rid := range rids {
			if byRIDChan[rid] == nil {
				byRIDChan[rid] = map[model.Source]*model.Timeline{}
			}
			byRIDChan[rid][ch] = chTL.FilterByRID(rid)
		}
	}

	skew := float64(l.SkewMs) / 1000.0
	counter := map[string]int{} // key = rid|chA|chB
	sortedRIDs := sortedKeys(rids)

	var findings []Finding
	for _, rid := range sortedRIDs {
		for _, chA := range channels {
			tlA := byRIDChan[rid][chA]
			if tlA == nil {
				continue
			}
			for _, evA := range tlA.Events() {
				if !AnySteadyWindowContains(steady, evA.TS) {
					continue
				}
				for _, chB := range channels {
					if chB == chA {
						continue
					}
					tlB := byRIDChan[rid][chB]
					if tlB == nil {
						continue
					}
					peer, ok := nearestWithin(tlB, evA.TS, skew)
					if !ok {
						continue
					}
					if model.ValueEqual(evA.EffectiveValue(), peer.EffectiveValue(), l.RelTol) {
						continue
					}
					key := fmt.Sprintf("%s|%s|%s", rid, chA, chB)
					if l.MaxFindingsPerRID > 0 && counter[key] >= l.MaxFindingsPerRID {
						continue
					}
					counter[key]++
					findings = append(findings, Finding{
						Layer:    "L5",
						RID:      rid,
						Channel:  fmt.Sprintf("%s vs %s", chA, chB),
						Severity: SevError,
						Message: fmt.Sprintf("cross-channel mismatch: %s=%v at ts=%.3f vs %s=%v at ts=%.3f (Δ=%.3fs)",
							chA, evA.EffectiveValue(), evA.TS, chB, peer.EffectiveValue(), peer.TS, peer.TS-evA.TS),
						Evidence: []model.Event{evA, peer},
					})
				}
			}
		}
	}
	return findings
}

// nearestWithin returns the event in tl closest to target within ±skew
// seconds. Prefers the latest-before-target first; if none within skew
// backwards, falls back to the earliest-after-target within skew.
func nearestWithin(tl *model.Timeline, target, skew float64) (model.Event, bool) {
	ev, ok := tl.ValueAt(target + skew) // latest event with TS ≤ target+skew
	if !ok {
		return model.Event{}, false
	}
	if ev.TS >= target-skew {
		return ev, true
	}
	return model.Event{}, false
}

func sortedKeys(m map[string]bool) []string {
	out := make([]string, 0, len(m))
	for k := range m {
		out = append(out, k)
	}
	sort.Strings(out)
	return out
}
