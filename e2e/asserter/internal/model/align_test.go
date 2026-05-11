package model

import (
	"testing"
	"time"
)

func TestConvergenceWindow(t *testing.T) {
	tests := []struct {
		scan, north int
		want        time.Duration
	}{
		{scan: 1000, north: 0, want: 3 * time.Second},
		{scan: 2000, north: 0, want: 4 * time.Second},
		{scan: 500, north: 1000, want: 4 * time.Second},
		{scan: 0, north: 0, want: 10 * time.Second},
	}
	for _, tt := range tests {
		if got := ConvergenceWindow(tt.scan, tt.north); got != tt.want {
			t.Errorf("ConvergenceWindow(%d,%d)=%v, want %v", tt.scan, tt.north, got, tt.want)
		}
	}
}

func TestTimelineValueAt(t *testing.T) {
	tl := NewTimeline([]Event{
		{TS: 3.0, RID: "a", Value: 30.0},
		{TS: 1.0, RID: "a", Value: 10.0},
		{TS: 2.0, RID: "a", Value: 20.0},
	})
	if got, ok := tl.ValueAt(2.5); !ok || got.Value != 20.0 {
		t.Errorf("ValueAt(2.5)=%v,%v", got, ok)
	}
	if got, ok := tl.ValueAt(0.5); ok {
		t.Errorf("ValueAt(0.5) should be false, got %v", got)
	}
	if got, ok := tl.ValueAt(10.0); !ok || got.Value != 30.0 {
		t.Errorf("ValueAt(10.0)=%v,%v", got, ok)
	}
}

func TestTimelineWithinWindow(t *testing.T) {
	tl := NewTimeline([]Event{
		{TS: 1.0},
		{TS: 2.0},
		{TS: 3.0},
		{TS: 4.0},
	})
	got := tl.WithinWindow(2.0, 3.0)
	if len(got) != 2 || got[0].TS != 2.0 || got[1].TS != 3.0 {
		t.Errorf("WithinWindow: %+v", got)
	}
}

func TestTimelineFilter(t *testing.T) {
	tl := NewTimeline([]Event{
		{TS: 1.0, Src: SrcSim, RID: "a"},
		{TS: 2.0, Src: SrcMQTT, RID: "a"},
		{TS: 3.0, Src: SrcMQTT, RID: "b"},
	})
	if got := tl.FilterBySource(SrcMQTT).Len(); got != 2 {
		t.Errorf("FilterBySource: %d", got)
	}
	if got := tl.FilterByRID("a").Len(); got != 2 {
		t.Errorf("FilterByRID: %d", got)
	}
}
