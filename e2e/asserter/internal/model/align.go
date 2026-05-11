package model

import (
	"math"
	"sort"
	"time"
)

// ConvergenceWindow implements the formula from the design doc:
//
//	window = max(2 * scanInterval, 3s) + northPushInterval
//
// During this window after a fault injection / boot, engines only check
// quality ∈ legal transient set and skip value equality — xboard is
// legitimately allowed to return stale / placeholder values.
//
// scanIntervalMs and northPushIntervalMs are in milliseconds; the return
// is a time.Duration for direct use with After / IsBefore.
func ConvergenceWindow(scanIntervalMs, northPushIntervalMs int) time.Duration {
	if scanIntervalMs <= 0 {
		scanIntervalMs = 5000
	}
	base := int(math.Max(float64(2*scanIntervalMs), 3000))
	return time.Duration(base+northPushIntervalMs) * time.Millisecond
}

// Timeline is a convenience wrapper around []Event ordered by TS. The
// engine uses it to index-lookup the "what did sim claim at time T" event
// for a given RID.
type Timeline struct {
	events []Event
}

// NewTimeline sorts events by TS and returns a queryable Timeline.
func NewTimeline(events []Event) *Timeline {
	out := make([]Event, len(events))
	copy(out, events)
	sort.Slice(out, func(i, j int) bool { return out[i].TS < out[j].TS })
	return &Timeline{events: out}
}

// Events returns the underlying slice (read-only).
func (t *Timeline) Events() []Event { return t.events }

// Len returns the event count.
func (t *Timeline) Len() int { return len(t.events) }

// FilterBySource returns a new Timeline keeping only events from src.
func (t *Timeline) FilterBySource(src Source) *Timeline {
	out := make([]Event, 0, len(t.events))
	for _, e := range t.events {
		if e.Src == src {
			out = append(out, e)
		}
	}
	return &Timeline{events: out}
}

// FilterByRID keeps only events whose RID matches.
func (t *Timeline) FilterByRID(rid string) *Timeline {
	out := make([]Event, 0, len(t.events))
	for _, e := range t.events {
		if e.RID == rid {
			out = append(out, e)
		}
	}
	return &Timeline{events: out}
}

// ValueAt returns the last event on this timeline whose TS ≤ ts. The bool
// is false when no event precedes ts (e.g. before any sim response was
// recorded). Used for "what did sim claim at this instant".
func (t *Timeline) ValueAt(ts float64) (Event, bool) {
	if len(t.events) == 0 {
		return Event{}, false
	}
	// binary search for first event > ts, then step back one.
	idx := sort.Search(len(t.events), func(i int) bool { return t.events[i].TS > ts })
	if idx == 0 {
		return Event{}, false
	}
	return t.events[idx-1], true
}

// WithinWindow returns events whose TS is in [start, end].
func (t *Timeline) WithinWindow(start, end float64) []Event {
	out := make([]Event, 0)
	lo := sort.Search(len(t.events), func(i int) bool { return t.events[i].TS >= start })
	for i := lo; i < len(t.events) && t.events[i].TS <= end; i++ {
		out = append(out, t.events[i])
	}
	return out
}
