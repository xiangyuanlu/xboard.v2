package engine

import (
	"testing"

	"github.com/xbrother/xboard.v2/e2e/asserter/internal/model"
)

func TestL5_AllChannelsAgree(t *testing.T) {
	in := caseBase(
		[]model.Event{
			{TS: 10, Src: model.SrcMQTT, RID: "a", Value: 1.2},
			{TS: 10, Src: model.SrcHTTPValue, RID: "a", Value: 1.2},
			{TS: 10, Src: model.SrcNATS, RID: "a", Value: 1.2},
		},
		nil, nil,
	)
	if got := NewL5(1e-4).Check(in); len(got) != 0 {
		t.Errorf("agreeing channels: %+v", got)
	}
}

func TestL5_DisagreementInSteady(t *testing.T) {
	in := caseBase(
		[]model.Event{
			{TS: 10, Src: model.SrcMQTT, RID: "a", Value: 1.2},
			{TS: 10, Src: model.SrcHTTPValue, RID: "a", Value: 999.0},
		},
		nil, nil,
	)
	got := NewL5(1e-4).Check(in)
	if len(got) == 0 {
		t.Fatalf("expected at least one mismatch")
	}
	for _, f := range got {
		if f.Severity != SevError {
			t.Errorf("want SevError, got %v", f.Severity)
		}
	}
}

func TestL5_SkewToleratesSlightDelay(t *testing.T) {
	in := caseBase(
		[]model.Event{
			{TS: 10.0, Src: model.SrcMQTT, RID: "a", Value: 1.2},
			{TS: 10.4, Src: model.SrcHTTPValue, RID: "a", Value: 1.2},
		},
		nil, nil,
	)
	if got := NewL5(1e-4).Check(in); len(got) != 0 {
		t.Errorf("within-skew mismatch should not flag: %+v", got)
	}
}

func TestL5_SkipsFaultWindow(t *testing.T) {
	in := caseBase(
		[]model.Event{
			// During fault window these would legitimately disagree.
			{TS: 12, Src: model.SrcMQTT, RID: "a", Value: 1.2},
			{TS: 12, Src: model.SrcHTTPValue, RID: "a", Value: 999.0},
		},
		[]model.Event{
			{TS: 10, Src: model.SrcIntent, Event: "fault-on", RID: "a"},
			{TS: 15, Src: model.SrcIntent, Event: "fault-off", RID: "a"},
		},
		nil,
	)
	if got := NewL5(1e-4).Check(in); len(got) != 0 {
		t.Errorf("fault-window mismatches must be skipped: %+v", got)
	}
}

func TestL5_SingleChannel_NoFindings(t *testing.T) {
	in := caseBase(
		[]model.Event{
			{TS: 10, Src: model.SrcMQTT, RID: "a", Value: 1.2},
		},
		nil, nil,
	)
	if got := NewL5(1e-4).Check(in); len(got) != 0 {
		t.Errorf("single channel => no parity findings: %+v", got)
	}
}
