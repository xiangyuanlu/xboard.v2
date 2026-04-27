package report

import (
	"encoding/json"
	"encoding/xml"
	"os"
	"path/filepath"
	"strings"
	"testing"

	"github.com/xbrother/xboard.v2/e2e/asserter/internal/engine"
	"github.com/xbrother/xboard.v2/e2e/asserter/internal/model"
)

func sampleVerdict() (Verdict, engine.Input) {
	findings := []engine.Finding{
		{Layer: "L1", RID: "a", Channel: "mqtt", Severity: engine.SevError, Message: "missing"},
		{Layer: "L6", RID: "a", Channel: "mqtt", Severity: engine.SevInfo, Message: "glitch 0%"},
	}
	in := engine.Input{
		Sim: model.NewTimeline([]model.Event{
			{TS: 1, Src: model.SrcSim, Event: "point_changed", RID: "a", NewValue: 1.2},
		}),
		Intent: model.NewTimeline([]model.Event{
			{TS: 0, Src: model.SrcIntent, Event: "case-start"},
			{TS: 30, Src: model.SrcIntent, Event: "case-end"},
		}),
		Xboard: model.NewTimeline([]model.Event{
			{TS: 10, Src: model.SrcMQTT, Event: "publish", RID: "a", Value: 1.2},
		}),
	}
	v := BuildVerdict("demo", "ci", findings, in, true)
	return v, in
}

func TestBuildVerdict_Counters(t *testing.T) {
	v, _ := sampleVerdict()
	if v.Counters["L1"] != 1 || v.Counters["L6"] != 1 {
		t.Errorf("counters=%v", v.Counters)
	}
	if v.BySev["ERROR"] != 1 || v.BySev["INFO"] != 1 {
		t.Errorf("bySev=%v", v.BySev)
	}
	if v.Passed {
		t.Errorf("passed should be false with SevError in ci mode")
	}
}

func TestBuildVerdict_NightlyAllowsErrors(t *testing.T) {
	_, in := sampleVerdict()
	findings := []engine.Finding{{Layer: "L1", Severity: engine.SevError, Message: "x"}}
	v := BuildVerdict("demo", "nightly", findings, in, false)
	if !v.Passed {
		t.Errorf("nightly gates only on FATAL, want pass")
	}
}

func TestWriteAll_EmitsFilesAndJUnitStructure(t *testing.T) {
	dir := t.TempDir()
	v, _ := sampleVerdict()
	if err := WriteAll(dir, v, Options{IncludeTimeline: true}); err != nil {
		t.Fatal(err)
	}
	for _, name := range []string{"junit.xml", "summary.json", "timeline.html"} {
		if _, err := os.Stat(filepath.Join(dir, name)); err != nil {
			t.Errorf("missing %s: %v", name, err)
		}
	}

	raw, _ := os.ReadFile(filepath.Join(dir, "junit.xml"))
	if !strings.HasPrefix(string(raw), "<?xml") {
		t.Errorf("junit missing prolog: %q", string(raw[:20]))
	}
	var suites junitSuites
	if err := xml.Unmarshal(raw, &suites); err != nil {
		t.Fatalf("junit re-parse: %v", err)
	}
	if suites.Failures != 1 || suites.Tests != 2 {
		t.Errorf("suites counters wrong: %+v", suites)
	}

	rawJSON, _ := os.ReadFile(filepath.Join(dir, "summary.json"))
	var parsed Verdict
	if err := json.Unmarshal(rawJSON, &parsed); err != nil {
		t.Fatalf("summary parse: %v", err)
	}
	if parsed.Case != v.Case || parsed.Passed != v.Passed {
		t.Errorf("round-trip mismatch: %+v vs %+v", parsed, v)
	}

	html, _ := os.ReadFile(filepath.Join(dir, "timeline.html"))
	htmlStr := string(html)
	if !strings.Contains(htmlStr, "asserter — case") {
		t.Errorf("html header missing")
	}
	if !strings.Contains(htmlStr, `"case":"demo"`) {
		t.Errorf("html payload missing case: %q", htmlStr[:200])
	}
}
