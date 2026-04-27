package engine

import (
	"fmt"
	"sort"

	"github.com/xbrother/xboard.v2/e2e/asserter/internal/model"
)

// L1 enforces reachability: every (rid, value) pair that intent.jsonl
// declares (via KindSetValue) must appear at least once on every enabled
// xboard channel inside a steady-state window. If a channel is present in
// the Input (i.e. the collector produced at least one event for it) it
// counts as "enabled"; a channel with zero events is flagged separately.
//
// This is the cheapest gating check: it catches "channel dead" and
// "wrong point mapping" without needing any temporal reasoning.
type L1 struct {
	// RelTol is the relative tolerance applied when comparing values on
	// each channel. Keep 0 for byte-exact match.
	RelTol float64

	// RequireChannels, when non-empty, switches L1 into a strict whitelist
	// mode:
	//   - Only channels in this list are checked for value reachability.
	//   - Each listed channel MUST have at least one event, or L1 emits a
	//     SevError "required channel X has no events".
	//   - Any channel outside this list is ignored entirely (even if it
	//     produced events — useful to silence http-value when the case is
	//     known to only route through http-collect + nats).
	// When empty/nil, L1 falls back to the legacy "enabled = has events"
	// behaviour used by unit tests and older cases.
	RequireChannels []model.Source
}

// NewL1 constructs an L1 checker. Pass 1e-4 as RelTol to tolerate xboard's
// JSON float round-trip.
func NewL1(relTol float64) *L1 { return &L1{RelTol: relTol} }

// Name implements Layer.
func (l *L1) Name() string { return "L1" }

// Check implements Layer.
func (l *L1) Check(in Input) []Finding {
	expected := expectedValues(in.Intent)
	if len(expected) == 0 {
		return []Finding{{
			Layer:    "L1",
			RID:      "*",
			Severity: SevWarn,
			Message:  "no intent set-value / expect events → L1 trivially passes",
		}}
	}

	steady := SteadyWindows(in)

	var findings []Finding
	var channels []model.Source

	if len(l.RequireChannels) > 0 {
		// Strict whitelist mode. Listed channels are the only ones checked
		// AND they must have at least one event each — otherwise the case
		// author asserted a channel is alive when the trace says it isn't.
		present := presentChannels(in.Xboard)
		for _, req := range l.RequireChannels {
			if !present[req] {
				findings = append(findings, Finding{
					Layer:    "L1",
					RID:      "*",
					Channel:  string(req),
					Severity: SevError,
					Message:  fmt.Sprintf("required channel %s produced no events — unreachable", req),
				})
				continue
			}
			channels = append(channels, req)
		}
	} else {
		// Legacy auto-detect mode: only check channels that emitted events.
		// A completely silent xboard is treated as fatal up-front so we
		// don't bury the signal in per-channel noise.
		channels = enabledChannels(in.Xboard)
		if len(channels) == 0 {
			return []Finding{{
				Layer:    "L1",
				RID:      "*",
				Severity: SevError,
				Message:  "xboard trace contains no channel events — every channel unreachable",
			}}
		}
	}
	for _, channel := range channels {
		chLine := in.Xboard.FilterBySource(channel)
		for _, exp := range expected {
			found := false
			var evidence []model.Event
			for _, ev := range chLine.FilterByRID(exp.RID).Events() {
				if !AnySteadyWindowContains(steady, ev.TS) {
					continue
				}
				if model.ValueEqual(ev.EffectiveValue(), exp.Value, l.RelTol) {
					found = true
					evidence = append(evidence, ev)
					break
				}
			}
			if !found {
				findings = append(findings, Finding{
					Layer:    "L1",
					RID:      exp.RID,
					Channel:  string(channel),
					Severity: SevError,
					Message: fmt.Sprintf("expected value %v never appeared on %s in any steady window",
						exp.Value, channel),
					Evidence: evidence,
				})
			}
		}
	}
	return findings
}

// expectedPair captures a single (rid, value) obligation from intent.
type expectedPair struct {
	RID   string
	Value any
}

// expectedValues extracts the distinct (rid, value) pairs test scripts
// have asked xboard to observe. Both KindSetValue and KindExpect
// contribute; duplicates are suppressed so channels don't get flagged
// twice for the same oracle. Ordering is stable for reproducible reports.
func expectedValues(intent *model.Timeline) []expectedPair {
	seen := map[string]bool{}
	var out []expectedPair
	for _, ev := range intent.Events() {
		if ev.Event != "set-value" && ev.Event != "expect" {
			continue
		}
		if ev.RID == "" || ev.EffectiveValue() == nil {
			continue
		}
		key := ev.RID + "|" + ev.ValueAsString()
		if seen[key] {
			continue
		}
		seen[key] = true
		out = append(out, expectedPair{RID: ev.RID, Value: ev.EffectiveValue()})
	}
	sort.Slice(out, func(i, j int) bool {
		if out[i].RID != out[j].RID {
			return out[i].RID < out[j].RID
		}
		return fmt.Sprintf("%v", out[i].Value) < fmt.Sprintf("%v", out[j].Value)
	})
	return out
}

// enabledChannels returns the xboard Sources that actually emitted events
// in this run. The engine treats "no events" as "channel not deployed"
// rather than "channel broken" — use --require-channels on the CLI when
// the case demands a specific channel be present.
func enabledChannels(xb *model.Timeline) []model.Source {
	present := presentChannels(xb)
	var out []model.Source
	for _, ch := range model.XboardChannels() {
		if present[ch] {
			out = append(out, ch)
		}
	}
	return out
}

// presentChannels builds a set of xboard Sources that have at least one
// event in the timeline. Shared between auto-detect and strict modes.
func presentChannels(xb *model.Timeline) map[model.Source]bool {
	out := map[model.Source]bool{}
	for _, ev := range xb.Events() {
		out[ev.Src] = true
	}
	return out
}
