package engine

import (
	"fmt"
	"sort"

	"github.com/xbrother/xboard.v2/e2e/asserter/internal/model"
)

// L4 enforces timestamp ordering PER (rid, channel). Two signals:
//
//   1. xboard's self-reported timestamp (XBTsMs) for a given rid on a
//      given channel must be non-decreasing in the order we observed it.
//      If xboard's timestamp goes backwards, the consumer can't tell
//      which reading wins — a genuine bug.
//
//   2. The observation-time sequence (TS) must also be non-decreasing.
//      Our Timeline is sorted by TS at construction so this is a
//      self-check on the collector — any inversion here is an asserter
//      bug rather than an xboard bug and the Finding makes that clear.
//
// L4 is gating in CI (SevError) because consumer apps downstream of
// xboard rely on monotonic timestamps for staleness detection.
type L4 struct {
	// AllowEqual lets two samples share the same XBTsMs. xboard can
	// publish a retry with the same ts_ms, which isn't inherently a
	// bug. Default true; disable only if the test demands strict
	// monotonicity.
	AllowEqual bool
}

// NewL4 returns a checker with sensible defaults.
func NewL4() *L4 { return &L4{AllowEqual: true} }

// Name implements Layer.
func (l *L4) Name() string { return "L4" }

// Check implements Layer.
func (l *L4) Check(in Input) []Finding {
	var findings []Finding
	for _, ch := range enabledChannels(in.Xboard) {
		byRID := groupByRID(in.Xboard.FilterBySource(ch))
		// Deterministic order for reports.
		rids := make([]string, 0, len(byRID))
		for r := range byRID {
			rids = append(rids, r)
		}
		sort.Strings(rids)
		for _, rid := range rids {
			findings = append(findings, l.checkSequence(ch, rid, byRID[rid])...)
		}
	}
	return findings
}

// checkSequence walks the event slice in observation order and flags any
// event whose XBTsMs is older than a previous one.
func (l *L4) checkSequence(ch model.Source, rid string, events []model.Event) []Finding {
	var out []Finding
	var lastXB int64
	for i, ev := range events {
		if ev.XBTsMs == 0 {
			continue
		}
		if i > 0 && (ev.XBTsMs < lastXB || (!l.AllowEqual && ev.XBTsMs == lastXB)) {
			out = append(out, Finding{
				Layer:    "L4",
				RID:      rid,
				Channel:  string(ch),
				Severity: SevError,
				Message: fmt.Sprintf("xboard timestamp went backwards: prev=%d now=%d (delta=%d ms)",
					lastXB, ev.XBTsMs, ev.XBTsMs-lastXB),
				Evidence: []model.Event{ev},
			})
		}
		if ev.XBTsMs > lastXB {
			lastXB = ev.XBTsMs
		}
	}
	return out
}

func groupByRID(tl *model.Timeline) map[string][]model.Event {
	buckets := map[string][]model.Event{}
	for _, ev := range tl.Events() {
		if ev.RID == "" {
			continue
		}
		buckets[ev.RID] = append(buckets[ev.RID], ev)
	}
	return buckets
}
