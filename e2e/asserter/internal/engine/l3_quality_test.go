package engine

import (
	"testing"

	"github.com/xbrother/xboard.v2/e2e/asserter/internal/model"
)

func intPtr(v int) *int { return &v }

func TestL3_FaultWindow_GoodQualityIsBug(t *testing.T) {
	in := caseBase(
		[]model.Event{
			// Fault at ts=12 — xboard still publishes quality=Good / status=Normal.
			{TS: 12, Src: model.SrcMQTT, RID: "a", Value: 1.2,
				Quality: intPtr(model.QualityGood), Status: intPtr(model.StatusNormal)},
		},
		[]model.Event{
			{TS: 10, Src: model.SrcIntent, Event: "fault-on", RID: "a"},
			{TS: 15, Src: model.SrcIntent, Event: "fault-off", RID: "a"},
		},
		nil,
	)
	findings := NewL3().Check(in)
	if len(findings) != 1 || findings[0].Severity != SevWarn {
		t.Errorf("want 1 warn, got %+v", findings)
	}
}

func TestL3_FaultWindow_OldDataIsAccepted(t *testing.T) {
	in := caseBase(
		[]model.Event{
			// xboard correctly downgrades quality during fault.
			{TS: 12, Src: model.SrcMQTT, RID: "a", Value: 1.2,
				Quality: intPtr(model.QualityOldData), Status: intPtr(model.StatusNormal)},
		},
		[]model.Event{
			{TS: 10, Src: model.SrcIntent, Event: "fault-on", RID: "a"},
			{TS: 15, Src: model.SrcIntent, Event: "fault-off", RID: "a"},
		},
		nil,
	)
	findings := NewL3().Check(in)
	if len(findings) != 0 {
		t.Errorf("fault-window OldData should be accepted: %+v", findings)
	}
}

func TestL3_Steady_NonGoodIsBug(t *testing.T) {
	in := caseBase(
		[]model.Event{
			{TS: 20, Src: model.SrcMQTT, RID: "a", Value: 1.2,
				Quality: intPtr(model.QualityOldData), Status: intPtr(model.StatusNormal)},
		},
		nil, nil,
	)
	findings := NewL3().Check(in)
	if len(findings) != 1 || findings[0].Severity != SevWarn {
		t.Errorf("steady OldData must warn: %+v", findings)
	}
}

func TestL3_Steady_NormalStatusAccepted(t *testing.T) {
	in := caseBase(
		[]model.Event{
			{TS: 20, Src: model.SrcMQTT, RID: "a", Value: 1.2,
				Quality: intPtr(model.QualityGood), Status: intPtr(model.StatusNormal)},
		},
		nil, nil,
	)
	if got := NewL3().Check(in); len(got) != 0 {
		t.Errorf("steady Good+Normal must not flag: %+v", got)
	}
}

func TestL3_NoQualityField_NoFinding(t *testing.T) {
	in := caseBase(
		[]model.Event{
			{TS: 20, Src: model.SrcHTTPValue, RID: "a", Value: 1.2}, // no Quality/Status
		},
		nil, nil,
	)
	if got := NewL3().Check(in); len(got) != 0 {
		t.Errorf("events without contract fields must be ignored: %+v", got)
	}
}
