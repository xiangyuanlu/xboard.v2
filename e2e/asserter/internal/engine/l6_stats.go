package engine

import (
	"fmt"
	"math"
	"sort"

	"github.com/xbrother/xboard.v2/e2e/asserter/internal/model"
)

// L6 computes three statistical indicators per (rid, channel):
//
//   - GlitchRate: share of steady-state samples whose value deviates
//     from the oracle beyond RelTol. A healthy run should be ~0.
//
//   - ConvergenceLatency: seconds between case-start and the first
//     sample that matches the oracle. Must be inside one convergence
//     window to be "as designed".
//
//   - RecoveryTimeP99: for each fault-off event, measure how long until
//     the first matching sample appears. We report p50/p95/p99 across
//     the samples; p99 is the gating number for nightly.
//
// L6 emits one Finding per metric per (rid, channel). Each Finding
// carries the numeric measurement inside Evidence[0].Extra so reports
// can pivot them without re-parsing the message string.
//
// Thresholds are exposed as fields so test cases can tighten or loosen
// them. CI mode is skipped entirely by the engine driver; nightly runs
// get the full report and gate on SevError.
type L6 struct {
	RelTol              float64
	MaxGlitchRate       float64 // e.g. 0.001 (0.1%)
	MaxConvergenceSec   float64 // e.g. 2 * convergence window
	MaxRecoveryP99Sec   float64 // e.g. 2 * convergence window
}

// NewL6 returns a checker seeded with spec-level defaults.
func NewL6(relTol float64) *L6 {
	return &L6{
		RelTol:            relTol,
		MaxGlitchRate:     0.001,
		MaxConvergenceSec: 15,
		MaxRecoveryP99Sec: 15,
	}
}

// Name implements Layer.
func (l *L6) Name() string { return "L6" }

// Check implements Layer.
func (l *L6) Check(in Input) []Finding {
	steady := SteadyWindows(in)
	faults := faultWindows(in)
	_ = faults // referenced via recovery computation below via intent events

	simByRID := oracleByRID(in.Sim, func(e model.Event) bool {
		return e.Event == "point_changed" && e.NewValue != nil
	})
	intentByRID := oracleByRID(in.Intent, func(e model.Event) bool {
		return e.Event == "set-value" && e.Value != nil
	})

	var findings []Finding

	for _, ch := range enabledChannels(in.Xboard) {
		byRID := groupByRID(in.Xboard.FilterBySource(ch))
		rids := sortedKeys(mapKeys(byRID))
		for _, rid := range rids {
			evs := byRID[rid]
			findings = append(findings, l.glitch(ch, rid, evs, steady, simByRID, intentByRID)...)
			findings = append(findings, l.convergence(ch, rid, evs, in, simByRID, intentByRID)...)
			findings = append(findings, l.recovery(ch, rid, evs, in, simByRID, intentByRID)...)
		}
	}
	return findings
}

func (l *L6) glitch(ch model.Source, rid string, evs []model.Event, steady []Window,
	sim, intent oracleIndex) []Finding {
	var total, bad int
	for _, ev := range evs {
		if !AnySteadyWindowContains(steady, ev.TS) {
			continue
		}
		oracle, ok := lookupOracle(sim, intent, rid, ev.TS)
		if !ok {
			continue
		}
		total++
		if !model.ValueEqual(ev.EffectiveValue(), oracle, l.RelTol) {
			bad++
		}
	}
	if total == 0 {
		return nil
	}
	rate := float64(bad) / float64(total)
	sev := SevInfo
	if rate > l.MaxGlitchRate {
		sev = SevWarn
	}
	return []Finding{{
		Layer:    "L6",
		RID:      rid,
		Channel:  string(ch),
		Severity: sev,
		Message: fmt.Sprintf("glitch rate %.4f%% (%d/%d) threshold %.4f%%",
			rate*100, bad, total, l.MaxGlitchRate*100),
		Evidence: []model.Event{{
			Extra: map[string]any{
				"metric":    "glitchRate",
				"rate":      rate,
				"bad":       bad,
				"total":     total,
				"threshold": l.MaxGlitchRate,
			},
		}},
	}}
}

func (l *L6) convergence(ch model.Source, rid string, evs []model.Event, in Input,
	sim, intent oracleIndex) []Finding {
	caseStart, _ := caseBounds(in)
	first := math.Inf(1)
	for _, ev := range evs {
		oracle, ok := lookupOracle(sim, intent, rid, ev.TS)
		if !ok {
			continue
		}
		if !model.ValueEqual(ev.EffectiveValue(), oracle, l.RelTol) {
			continue
		}
		if ev.TS < first {
			first = ev.TS
			break
		}
	}
	if math.IsInf(first, 1) {
		return []Finding{{
			Layer:    "L6",
			RID:      rid,
			Channel:  string(ch),
			Severity: SevError,
			Message:  "never converged to oracle value within case bounds",
			Evidence: []model.Event{{
				Extra: map[string]any{"metric": "convergenceSec", "converged": false},
			}},
		}}
	}
	latency := first - caseStart
	sev := SevInfo
	if latency > l.MaxConvergenceSec {
		sev = SevWarn
	}
	return []Finding{{
		Layer:    "L6",
		RID:      rid,
		Channel:  string(ch),
		Severity: sev,
		Message: fmt.Sprintf("converged in %.3fs (threshold %.3fs)",
			latency, l.MaxConvergenceSec),
		Evidence: []model.Event{{
			Extra: map[string]any{
				"metric":    "convergenceSec",
				"latency":   latency,
				"threshold": l.MaxConvergenceSec,
				"converged": true,
			},
		}},
	}}
}

func (l *L6) recovery(ch model.Source, rid string, evs []model.Event, in Input,
	sim, intent oracleIndex) []Finding {
	var offs []float64
	for _, ev := range in.Intent.Events() {
		if ev.Event == "fault-off" && (ev.RID == "" || ev.RID == rid) {
			offs = append(offs, ev.TS)
		}
	}
	if len(offs) == 0 {
		return nil
	}
	var samples []float64
	for _, off := range offs {
		// First matching sample after this fault-off.
		first := math.Inf(1)
		for _, ev := range evs {
			if ev.TS <= off {
				continue
			}
			oracle, ok := lookupOracle(sim, intent, rid, ev.TS)
			if !ok {
				continue
			}
			if model.ValueEqual(ev.EffectiveValue(), oracle, l.RelTol) {
				first = ev.TS
				break
			}
		}
		if !math.IsInf(first, 1) {
			samples = append(samples, first-off)
		}
	}
	if len(samples) == 0 {
		return nil
	}
	p50 := percentile(samples, 0.50)
	p95 := percentile(samples, 0.95)
	p99 := percentile(samples, 0.99)
	sev := SevInfo
	if p99 > l.MaxRecoveryP99Sec {
		sev = SevWarn
	}
	return []Finding{{
		Layer:    "L6",
		RID:      rid,
		Channel:  string(ch),
		Severity: sev,
		Message: fmt.Sprintf("recovery p50=%.3fs p95=%.3fs p99=%.3fs n=%d (threshold p99<%.3fs)",
			p50, p95, p99, len(samples), l.MaxRecoveryP99Sec),
		Evidence: []model.Event{{
			Extra: map[string]any{
				"metric":    "recoverySec",
				"p50":       p50,
				"p95":       p95,
				"p99":       p99,
				"samples":   samples,
				"threshold": l.MaxRecoveryP99Sec,
			},
		}},
	}}
}

// percentile returns the pct-th percentile (0..1). Linear interpolation
// so small sample sets still produce a sensible middle number.
func percentile(samples []float64, pct float64) float64 {
	if len(samples) == 0 {
		return 0
	}
	sorted := make([]float64, len(samples))
	copy(sorted, samples)
	sort.Float64s(sorted)
	if len(sorted) == 1 {
		return sorted[0]
	}
	idx := pct * float64(len(sorted)-1)
	lo := int(math.Floor(idx))
	hi := int(math.Ceil(idx))
	if lo == hi {
		return sorted[lo]
	}
	frac := idx - float64(lo)
	return sorted[lo]*(1-frac) + sorted[hi]*frac
}

func mapKeys(m map[string][]model.Event) map[string]bool {
	out := make(map[string]bool, len(m))
	for k := range m {
		out[k] = true
	}
	return out
}
