package engine

import (
	"testing"

	"github.com/xbrother/xboard.v2/e2e/asserter/internal/model"
)

func TestL4_Monotonic(t *testing.T) {
	in := caseBase(
		[]model.Event{
			{TS: 5, Src: model.SrcMQTT, RID: "a", Value: 1.0, XBTsMs: 1000},
			{TS: 6, Src: model.SrcMQTT, RID: "a", Value: 1.1, XBTsMs: 2000},
			{TS: 7, Src: model.SrcMQTT, RID: "a", Value: 1.2, XBTsMs: 3000},
		},
		nil, nil,
	)
	if got := NewL4().Check(in); len(got) != 0 {
		t.Errorf("monotonic trace must be clean: %+v", got)
	}
}

func TestL4_Regression(t *testing.T) {
	in := caseBase(
		[]model.Event{
			{TS: 5, Src: model.SrcMQTT, RID: "a", XBTsMs: 2000},
			{TS: 6, Src: model.SrcMQTT, RID: "a", XBTsMs: 1500}, // goes back
		},
		nil, nil,
	)
	got := NewL4().Check(in)
	if len(got) != 1 || got[0].Severity != SevError {
		t.Errorf("regression must be SevError: %+v", got)
	}
}

func TestL4_EqualAllowedByDefault(t *testing.T) {
	in := caseBase(
		[]model.Event{
			{TS: 5, Src: model.SrcMQTT, RID: "a", XBTsMs: 1000},
			{TS: 6, Src: model.SrcMQTT, RID: "a", XBTsMs: 1000},
		},
		nil, nil,
	)
	if got := NewL4().Check(in); len(got) != 0 {
		t.Errorf("equal ts allowed: %+v", got)
	}
	strict := NewL4()
	strict.AllowEqual = false
	if got := strict.Check(in); len(got) != 1 {
		t.Errorf("strict mode should flag equal ts: %+v", got)
	}
}

func TestL4_NoXBTsMs_Skipped(t *testing.T) {
	in := caseBase(
		[]model.Event{
			{TS: 5, Src: model.SrcHTTPValue, RID: "a"},
			{TS: 6, Src: model.SrcHTTPValue, RID: "a"},
		},
		nil, nil,
	)
	if got := NewL4().Check(in); len(got) != 0 {
		t.Errorf("no xbTsMs means no L4 opinion: %+v", got)
	}
}
