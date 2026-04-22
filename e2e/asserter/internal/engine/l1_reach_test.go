package engine

import (
	"testing"

	"github.com/xbrother/xboard.v2/e2e/asserter/internal/model"
)

// caseBase builds a minimal Input covering [0,30) with a 1-second scan
// and no north push delay, so steady-state = [3,30). Tests layer extra
// events on top.
func caseBase(xb []model.Event, intentExtra []model.Event, simExtra []model.Event) Input {
	base := []model.Event{
		{TS: 0, Src: model.SrcIntent, Event: "case-start"},
		{TS: 30, Src: model.SrcIntent, Event: "case-end"},
	}
	intent := append([]model.Event{}, base...)
	intent = append(intent, intentExtra...)
	return Input{
		Intent: model.NewTimeline(intent),
		Sim:    model.NewTimeline(simExtra),
		Xboard: model.NewTimeline(xb),
		SimDoc: &model.SimDoc{ScanIntervalMs: 1000},
	}
}

func TestL1_AllChannelsReach(t *testing.T) {
	in := caseBase(
		[]model.Event{
			{TS: 5, Src: model.SrcHTTPValue, RID: "a", Value: 1.2},
			{TS: 5, Src: model.SrcHTTPCollect, RID: "a", Value: 1.2},
			{TS: 5, Src: model.SrcMQTT, RID: "a", Value: 1.2},
			{TS: 5, Src: model.SrcNATS, RID: "a", Value: 1.2},
		},
		[]model.Event{
			{TS: 1, Src: model.SrcIntent, Event: "set-value", RID: "a", Value: 1.2},
		},
		nil,
	)
	findings := NewL1(1e-4).Check(in)
	if len(findings) != 0 {
		t.Errorf("unexpected findings: %+v", findings)
	}
}

func TestL1_ChannelMissing(t *testing.T) {
	in := caseBase(
		[]model.Event{
			// Only MQTT delivered — missing http/nats.
			{TS: 5, Src: model.SrcMQTT, RID: "a", Value: 1.2},
		},
		[]model.Event{
			{TS: 1, Src: model.SrcIntent, Event: "set-value", RID: "a", Value: 1.2},
		},
		nil,
	)
	findings := NewL1(1e-4).Check(in)
	// Only MQTT is "enabled" (had any events), so L1 only checks MQTT.
	// MQTT delivered the expected value → zero findings.
	if len(findings) != 0 {
		t.Errorf("L1 should only check enabled channels; got %+v", findings)
	}
}

func TestL1_NoChannelEvents(t *testing.T) {
	in := caseBase(nil,
		[]model.Event{
			{TS: 1, Src: model.SrcIntent, Event: "set-value", RID: "a", Value: 1.2},
		},
		nil,
	)
	findings := NewL1(1e-4).Check(in)
	if len(findings) != 1 || findings[0].Severity != SevError {
		t.Errorf("expected one SevError on no-channel-events, got %+v", findings)
	}
}

func TestL1_WrongValue(t *testing.T) {
	in := caseBase(
		[]model.Event{
			{TS: 5, Src: model.SrcMQTT, RID: "a", Value: 999.0},
		},
		[]model.Event{
			{TS: 1, Src: model.SrcIntent, Event: "set-value", RID: "a", Value: 1.2},
		},
		nil,
	)
	findings := NewL1(1e-4).Check(in)
	if len(findings) != 1 || findings[0].Severity != SevError || findings[0].Channel != string(model.SrcMQTT) {
		t.Errorf("expected one MQTT SevError, got %+v", findings)
	}
}

func TestL1_IgnoreColdBoot(t *testing.T) {
	in := caseBase(
		[]model.Event{
			// Published value during cold-boot window shouldn't satisfy L1.
			{TS: 2, Src: model.SrcMQTT, RID: "a", Value: 1.2},
			// Steady-state delivery.
			{TS: 10, Src: model.SrcMQTT, RID: "a", Value: 1.2},
		},
		[]model.Event{
			{TS: 1, Src: model.SrcIntent, Event: "set-value", RID: "a", Value: 1.2},
		},
		nil,
	)
	findings := NewL1(1e-4).Check(in)
	if len(findings) != 0 {
		t.Errorf("steady-state event should satisfy L1: %+v", findings)
	}
}

// When RequireChannels lists a channel that is silent in the trace we MUST
// fail (strict whitelist). Channels outside the whitelist — even if they
// have events — are ignored, mirroring `/value` cache that isn't populated
// yet in the TCP MVP stack.
func TestL1_RequireChannels_Strict(t *testing.T) {
	in := caseBase(
		[]model.Event{
			// http-collect delivers the expected value.
			{TS: 5, Src: model.SrcHTTPCollect, RID: "a", Value: 1.2},
			// nats is silent — expected to trigger the strict error.
			// http-value emits junk; strict mode should ignore it.
			{TS: 5, Src: model.SrcHTTPValue, RID: "a", Value: 999.0},
		},
		[]model.Event{
			{TS: 1, Src: model.SrcIntent, Event: "set-value", RID: "a", Value: 1.2},
		},
		nil,
	)
	l := NewL1(1e-4)
	l.RequireChannels = []model.Source{model.SrcHTTPCollect, model.SrcNATS}
	findings := l.Check(in)

	// Expect exactly one SevError: nats unreachable. http-value must NOT
	// appear (we didn't require it); http-collect must NOT appear
	// (it delivered the expected value).
	if len(findings) != 1 {
		t.Fatalf("want exactly 1 finding, got %+v", findings)
	}
	got := findings[0]
	if got.Severity != SevError || got.Channel != string(model.SrcNATS) {
		t.Errorf("expected SevError on nats, got %+v", got)
	}
}

// When every required channel is present and delivers the expected value
// the run must be clean, even if *other* channels are silent or wrong.
func TestL1_RequireChannels_AllGreen(t *testing.T) {
	in := caseBase(
		[]model.Event{
			{TS: 5, Src: model.SrcHTTPCollect, RID: "a", Value: 1.2},
			{TS: 5, Src: model.SrcNATS, RID: "a", Value: 1.2},
			// http-value intentionally junk to prove it's ignored.
			{TS: 5, Src: model.SrcHTTPValue, RID: "a", Value: 999.0},
		},
		[]model.Event{
			{TS: 1, Src: model.SrcIntent, Event: "set-value", RID: "a", Value: 1.2},
		},
		nil,
	)
	l := NewL1(1e-4)
	l.RequireChannels = []model.Source{model.SrcHTTPCollect, model.SrcNATS}
	findings := l.Check(in)
	if len(findings) != 0 {
		t.Errorf("expected zero findings in strict mode, got %+v", findings)
	}
}

// Wrong value on a required channel must fail just like the legacy mode.
func TestL1_RequireChannels_WrongValue(t *testing.T) {
	in := caseBase(
		[]model.Event{
			{TS: 5, Src: model.SrcHTTPCollect, RID: "a", Value: 999.0},
			{TS: 5, Src: model.SrcNATS, RID: "a", Value: 1.2},
		},
		[]model.Event{
			{TS: 1, Src: model.SrcIntent, Event: "set-value", RID: "a", Value: 1.2},
		},
		nil,
	)
	l := NewL1(1e-4)
	l.RequireChannels = []model.Source{model.SrcHTTPCollect, model.SrcNATS}
	findings := l.Check(in)
	if len(findings) != 1 || findings[0].Channel != string(model.SrcHTTPCollect) || findings[0].Severity != SevError {
		t.Errorf("expected one SevError on http-collect, got %+v", findings)
	}
}
