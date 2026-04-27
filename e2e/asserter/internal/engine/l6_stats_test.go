package engine

import (
	"testing"

	"github.com/xbrother/xboard.v2/e2e/asserter/internal/model"
)

// gatherMetrics pulls the numeric fields out of L6's Evidence extras so
// tests can assert on them without regex-matching the human message.
func gatherMetrics(findings []Finding, metric string) []map[string]any {
	var out []map[string]any
	for _, f := range findings {
		for _, e := range f.Evidence {
			if e.Extra == nil {
				continue
			}
			if m, ok := e.Extra["metric"].(string); ok && m == metric {
				e.Extra["_severity"] = f.Severity
				out = append(out, e.Extra)
			}
		}
	}
	return out
}

func TestL6_GlitchRateWithinThreshold(t *testing.T) {
	// 5 samples, all correct → rate 0.
	xb := []model.Event{}
	for i := 0; i < 5; i++ {
		xb = append(xb, model.Event{
			TS: float64(10 + i), Src: model.SrcMQTT, RID: "a", Value: 1.2,
		})
	}
	in := caseBase(xb, nil, []model.Event{{
		TS: 1, Event: "point_changed", RID: "a", NewValue: 1.2,
	}})
	findings := NewL6(1e-4).Check(in)
	metrics := gatherMetrics(findings, "glitchRate")
	if len(metrics) != 1 {
		t.Fatalf("want 1 glitchRate, got %d", len(metrics))
	}
	if metrics[0]["rate"].(float64) != 0 {
		t.Errorf("want rate=0, got %v", metrics[0]["rate"])
	}
	if metrics[0]["_severity"] != SevInfo {
		t.Errorf("want SevInfo, got %v", metrics[0]["_severity"])
	}
}

func TestL6_GlitchRateExceedsThreshold(t *testing.T) {
	xb := []model.Event{
		{TS: 10, Src: model.SrcMQTT, RID: "a", Value: 1.2},
		{TS: 11, Src: model.SrcMQTT, RID: "a", Value: 999.0}, // glitch
	}
	in := caseBase(xb, nil, []model.Event{{
		TS: 1, Event: "point_changed", RID: "a", NewValue: 1.2,
	}})
	l6 := NewL6(1e-4)
	l6.MaxGlitchRate = 0 // any glitch is unacceptable
	findings := l6.Check(in)
	metrics := gatherMetrics(findings, "glitchRate")
	if len(metrics) != 1 {
		t.Fatalf("want 1 glitchRate: %+v", findings)
	}
	if metrics[0]["_severity"] != SevWarn {
		t.Errorf("want SevWarn, got %v", metrics[0]["_severity"])
	}
}

func TestL6_ConvergenceLatency(t *testing.T) {
	// case-start at TS=0; first correct sample at TS=5 → latency 5s.
	xb := []model.Event{
		{TS: 5, Src: model.SrcMQTT, RID: "a", Value: 1.2},
	}
	in := caseBase(xb, nil, []model.Event{{
		TS: 0.5, Event: "point_changed", RID: "a", NewValue: 1.2,
	}})
	findings := NewL6(1e-4).Check(in)
	metrics := gatherMetrics(findings, "convergenceSec")
	if len(metrics) != 1 {
		t.Fatalf("got %d", len(metrics))
	}
	if lat := metrics[0]["latency"].(float64); lat != 5.0 {
		t.Errorf("latency=%v, want 5", lat)
	}
}

func TestL6_Recovery(t *testing.T) {
	xb := []model.Event{
		{TS: 10, Src: model.SrcMQTT, RID: "a", Value: 1.2},  // steady before fault
		{TS: 14, Src: model.SrcMQTT, RID: "a", Value: 999.0}, // during fault
		{TS: 17, Src: model.SrcMQTT, RID: "a", Value: 1.2},  // recovered 2s after fault-off
	}
	in := caseBase(xb,
		[]model.Event{
			{TS: 12, Src: model.SrcIntent, Event: "fault-on", RID: "a"},
			{TS: 15, Src: model.SrcIntent, Event: "fault-off", RID: "a"},
		},
		[]model.Event{
			{TS: 1, Event: "point_changed", RID: "a", NewValue: 1.2},
		},
	)
	findings := NewL6(1e-4).Check(in)
	metrics := gatherMetrics(findings, "recoverySec")
	if len(metrics) != 1 {
		t.Fatalf("recovery metric: %+v", findings)
	}
	if p99 := metrics[0]["p99"].(float64); p99 != 2.0 {
		t.Errorf("p99=%v want 2", p99)
	}
}

func TestPercentile(t *testing.T) {
	s := []float64{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}
	if p := percentile(s, 0.5); p != 5.5 {
		t.Errorf("p50=%v", p)
	}
	if p := percentile(s, 0.9); p != 9.1 {
		t.Errorf("p90=%v", p)
	}
	if p := percentile([]float64{}, 0.5); p != 0 {
		t.Errorf("empty=%v", p)
	}
	if p := percentile([]float64{7}, 0.99); p != 7 {
		t.Errorf("single=%v", p)
	}
}
