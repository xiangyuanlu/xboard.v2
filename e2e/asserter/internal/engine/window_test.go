package engine

import (
	"testing"

	"github.com/xbrother/xboard.v2/e2e/asserter/internal/model"
)

func TestSteadyWindows_ColdBootExcluded(t *testing.T) {
	intent := model.NewTimeline([]model.Event{
		{TS: 0, Src: model.SrcIntent, Event: "case-start"},
		{TS: 30, Src: model.SrcIntent, Event: "case-end"},
	})
	in := Input{
		Intent: intent,
		Sim:    model.NewTimeline(nil),
		Xboard: model.NewTimeline(nil),
		SimDoc: &model.SimDoc{ScanIntervalMs: 1000},
		NorthPushIntervalMs: 0,
	}
	// ConvergenceWindow = max(2*1000, 3000) + 0 = 3000ms => 3s
	got := SteadyWindows(in)
	if len(got) != 1 {
		t.Fatalf("len=%d, want 1; got=%v", len(got), got)
	}
	if got[0].Start != 3.0 || got[0].End != 30.0 {
		t.Errorf("want [3,30), got %+v", got[0])
	}
}

func TestSteadyWindows_FaultIntervalAndConvergence(t *testing.T) {
	intent := model.NewTimeline([]model.Event{
		{TS: 0, Src: model.SrcIntent, Event: "case-start"},
		{TS: 10, Src: model.SrcIntent, Event: "fault-on"},
		{TS: 15, Src: model.SrcIntent, Event: "fault-off"},
		{TS: 30, Src: model.SrcIntent, Event: "case-end"},
	})
	in := Input{
		Intent: intent,
		Sim:    model.NewTimeline(nil),
		Xboard: model.NewTimeline(nil),
		SimDoc: &model.SimDoc{ScanIntervalMs: 1000},
	}
	got := SteadyWindows(in)
	// Cold-boot: [0,3); fault: [10,15+3=18) → steady: [3,10) ∪ [18,30)
	if len(got) != 2 {
		t.Fatalf("want 2 windows, got %d: %+v", len(got), got)
	}
	if got[0].Start != 3.0 || got[0].End != 10.0 {
		t.Errorf("window[0]=%+v want [3,10)", got[0])
	}
	if got[1].Start != 18.0 || got[1].End != 30.0 {
		t.Errorf("window[1]=%+v want [18,30)", got[1])
	}
}

func TestSteadyWindows_FaultNeverOff(t *testing.T) {
	intent := model.NewTimeline([]model.Event{
		{TS: 0, Src: model.SrcIntent, Event: "case-start"},
		{TS: 20, Src: model.SrcIntent, Event: "fault-on"},
		{TS: 30, Src: model.SrcIntent, Event: "case-end"},
	})
	in := Input{
		Intent: intent, Sim: model.NewTimeline(nil), Xboard: model.NewTimeline(nil),
		SimDoc: &model.SimDoc{ScanIntervalMs: 1000},
	}
	got := SteadyWindows(in)
	if len(got) != 1 || got[0].Start != 3.0 || got[0].End != 20.0 {
		t.Errorf("want [3,20), got %+v", got)
	}
}

func TestAnySteadyWindowContains(t *testing.T) {
	ws := []Window{{Start: 3, End: 10}, {Start: 18, End: 30}}
	tests := []struct {
		ts   float64
		want bool
	}{
		{0, false},
		{3, true},
		{9.9, true},
		{10, false},
		{15, false},
		{18, true},
		{30, false},
	}
	for _, tt := range tests {
		if got := AnySteadyWindowContains(ws, tt.ts); got != tt.want {
			t.Errorf("ts=%g got=%v want=%v", tt.ts, got, tt.want)
		}
	}
}
