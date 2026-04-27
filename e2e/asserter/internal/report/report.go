// Package report serialises engine.Finding slices into three artefacts:
//
//   - junit.xml       — CI ingest (GitHub Actions, Jenkins, ...)
//   - summary.json    — machine post-processing; raw finding list + counters
//   - timeline.html   — human-readable lanes of sim/intent/xboard events
//
// Each artefact targets a different consumer; none is derived from the
// others at render time so changes stay localised.
package report

import (
	"encoding/json"
	"encoding/xml"
	"fmt"
	"os"
	"path/filepath"
	"sort"
	"strings"

	"github.com/xbrother/xboard.v2/e2e/asserter/internal/engine"
	"github.com/xbrother/xboard.v2/e2e/asserter/internal/model"
)

// Verdict is the top-level object written to summary.json and fed into
// the other writers. It is the single source of truth for "did this run
// pass"; writers must not invent extra findings.
type Verdict struct {
	Case     string            `json:"case"`
	Mode     string            `json:"mode"`
	Passed   bool              `json:"passed"`
	Counters map[string]int    `json:"counters"` // {layer: total, ...}
	BySev    map[string]int    `json:"bySeverity"`
	Findings []engine.Finding  `json:"findings"`
	Timeline *TimelinePayload  `json:"timeline,omitempty"`
}

// TimelinePayload carries compact event rows for the HTML renderer. We
// strip Evidence from the engine findings before embedding — timeline
// panels only need (layer, rid, channel, message, severity).
type TimelinePayload struct {
	Sim    []TimelineRow `json:"sim"`
	Intent []TimelineRow `json:"intent"`
	Xboard []TimelineRow `json:"xboard"`
}

// TimelineRow is one lane entry.
type TimelineRow struct {
	TS      float64 `json:"ts"`
	Src     string  `json:"src"`
	Event   string  `json:"event,omitempty"`
	RID     string  `json:"rid,omitempty"`
	Value   any     `json:"value,omitempty"`
	Message string  `json:"message,omitempty"`
}

// Options controls which artefacts to emit.
type Options struct {
	IncludeTimeline bool
}

// WriteAll emits the three artefacts into dir (created if missing).
func WriteAll(dir string, v Verdict, opts Options) error {
	if err := os.MkdirAll(dir, 0o755); err != nil {
		return fmt.Errorf("mkdir %s: %w", dir, err)
	}
	if err := writeJUnit(filepath.Join(dir, "junit.xml"), v); err != nil {
		return err
	}
	if err := writeSummary(filepath.Join(dir, "summary.json"), v); err != nil {
		return err
	}
	if opts.IncludeTimeline {
		if err := writeHTML(filepath.Join(dir, "timeline.html"), v); err != nil {
			return err
		}
	}
	return nil
}

// BuildVerdict synthesises a Verdict from the engine output. mode ∈
// {"ci", "nightly"}; gating follows the same rule the CLI uses: CI gates
// on SevError, nightly on SevFatal.
func BuildVerdict(caseID, mode string, findings []engine.Finding, in engine.Input, includeTimeline bool) Verdict {
	v := Verdict{
		Case:     caseID,
		Mode:     mode,
		Passed:   true,
		Counters: map[string]int{},
		BySev:    map[string]int{},
		Findings: findings,
	}
	threshold := engine.SevError
	if mode == "nightly" {
		threshold = engine.SevFatal
	}
	for _, f := range findings {
		v.Counters[f.Layer]++
		v.BySev[f.Severity.String()]++
		if f.Severity >= threshold {
			v.Passed = false
		}
	}
	if includeTimeline {
		v.Timeline = buildTimeline(in)
	}
	return v
}

func buildTimeline(in engine.Input) *TimelinePayload {
	t := &TimelinePayload{}
	if in.Sim != nil {
		t.Sim = rowsFrom(in.Sim)
	}
	if in.Intent != nil {
		t.Intent = rowsFrom(in.Intent)
	}
	if in.Xboard != nil {
		t.Xboard = rowsFrom(in.Xboard)
	}
	return t
}

func rowsFrom(tl *model.Timeline) []TimelineRow {
	evs := tl.Events()
	out := make([]TimelineRow, 0, len(evs))
	for _, ev := range evs {
		out = append(out, TimelineRow{
			TS:      ev.TS,
			Src:     string(ev.Src),
			Event:   ev.Event,
			RID:     ev.RID,
			Value:   ev.EffectiveValue(),
			Message: ev.Reason,
		})
	}
	return out
}

// ----- JUnit -----

type junitSuites struct {
	XMLName  xml.Name     `xml:"testsuites"`
	Name     string       `xml:"name,attr"`
	Tests    int          `xml:"tests,attr"`
	Failures int          `xml:"failures,attr"`
	Errors   int          `xml:"errors,attr"`
	Suites   []junitSuite `xml:"testsuite"`
}
type junitSuite struct {
	Name      string          `xml:"name,attr"`
	Tests     int             `xml:"tests,attr"`
	Failures  int             `xml:"failures,attr"`
	Errors    int             `xml:"errors,attr"`
	TestCases []junitTestcase `xml:"testcase"`
}
type junitTestcase struct {
	Name      string         `xml:"name,attr"`
	Classname string         `xml:"classname,attr"`
	Failure   *junitMessage  `xml:"failure,omitempty"`
	Error     *junitMessage  `xml:"error,omitempty"`
	SystemOut string         `xml:"system-out,omitempty"`
}
type junitMessage struct {
	Message string `xml:"message,attr"`
	Type    string `xml:"type,attr"`
	Body    string `xml:",chardata"`
}

func writeJUnit(path string, v Verdict) error {
	suites := junitSuites{Name: "asserter-" + v.Case}
	byLayer := groupFindings(v.Findings)
	for _, layer := range sortedLayers(byLayer) {
		s := junitSuite{Name: layer}
		for _, f := range byLayer[layer] {
			tc := junitTestcase{
				Name:      fmt.Sprintf("%s [%s]", f.RID, f.Channel),
				Classname: "asserter." + layer,
				SystemOut: f.Message,
			}
			switch f.Severity {
			case engine.SevFatal:
				tc.Error = &junitMessage{
					Message: f.Message,
					Type:    "fatal",
					Body:    formatEvidence(f),
				}
				s.Errors++
			case engine.SevError:
				tc.Failure = &junitMessage{
					Message: f.Message,
					Type:    "error",
					Body:    formatEvidence(f),
				}
				s.Failures++
			}
			s.TestCases = append(s.TestCases, tc)
			s.Tests++
		}
		suites.Tests += s.Tests
		suites.Failures += s.Failures
		suites.Errors += s.Errors
		suites.Suites = append(suites.Suites, s)
	}
	raw, err := xml.MarshalIndent(suites, "", "  ")
	if err != nil {
		return fmt.Errorf("junit marshal: %w", err)
	}
	// xml.MarshalIndent does not emit the prolog; prepend it so standard
	// JUnit ingestors (GitHub Actions' publish action) accept it.
	body := append([]byte(xml.Header), raw...)
	return os.WriteFile(path, body, 0o644)
}

func formatEvidence(f engine.Finding) string {
	if len(f.Evidence) == 0 {
		return ""
	}
	var b strings.Builder
	for _, e := range f.Evidence {
		line, _ := json.Marshal(e)
		b.Write(line)
		b.WriteByte('\n')
	}
	return b.String()
}

// ----- summary.json -----

func writeSummary(path string, v Verdict) error {
	raw, err := json.MarshalIndent(v, "", "  ")
	if err != nil {
		return fmt.Errorf("summary marshal: %w", err)
	}
	return os.WriteFile(path, append(raw, '\n'), 0o644)
}

// ----- HTML timeline -----

// htmlTemplate is a self-contained page: everything lives in one file so
// CI artefact download + local open works without a web server. Data is
// inlined as a JSON blob the <script> block parses at load.
const htmlTemplate = `<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8">
<title>asserter - {{CASE}}</title>
<style>
body { font-family: -apple-system, "Segoe UI", Roboto, sans-serif; margin: 0; padding: 20px; color: #222; }
h1 { margin: 0 0 4px 0; font-size: 18px; }
.verdict-pass { color: #0a7e28; }
.verdict-fail { color: #b20a1c; }
.counters { color: #555; font-size: 13px; margin-bottom: 16px; }
.lane { display: flex; align-items: flex-start; margin-bottom: 12px; border-left: 3px solid #eee; padding-left: 12px; }
.lane h2 { min-width: 90px; margin: 0 16px 0 0; font-size: 14px; color: #444; }
.events { flex: 1; display: flex; flex-wrap: wrap; gap: 6px; }
.ev { font-size: 11px; padding: 2px 6px; border-radius: 4px; border: 1px solid #d8d8d8; background: #fafafa; }
.ev.sim { background: #eef7ff; border-color: #bedbf2; }
.ev.intent { background: #fff8e1; border-color: #e8d097; }
.ev.xb { background: #f0f7ea; border-color: #c4dfa9; }
.ev .ts { color: #888; margin-right: 6px; font-family: "SF Mono", Consolas, monospace; }
.findings table { border-collapse: collapse; margin-top: 16px; width: 100%; font-size: 13px; }
.findings th, .findings td { border: 1px solid #ddd; padding: 6px 10px; text-align: left; }
.sev-ERROR, .sev-FATAL { background: #ffefef; }
.sev-WARN { background: #fff8d6; }
</style>
</head>
<body>
<h1>asserter — case <code>{{CASE}}</code> / mode <code>{{MODE}}</code></h1>
<div id="verdict"></div>
<div class="counters" id="counters"></div>

<div class="lane"><h2>intent</h2><div class="events" id="lane-intent"></div></div>
<div class="lane"><h2>sim</h2><div class="events" id="lane-sim"></div></div>
<div class="lane"><h2>xboard</h2><div class="events" id="lane-xb"></div></div>

<div class="findings"><h2>findings</h2><table id="findings">
<thead><tr><th>sev</th><th>layer</th><th>rid</th><th>channel</th><th>message</th></tr></thead>
<tbody></tbody></table></div>

<script id="payload" type="application/json">{{PAYLOAD}}</script>
<script>
const data = JSON.parse(document.getElementById("payload").textContent);
const verdictEl = document.getElementById("verdict");
verdictEl.className = data.passed ? "verdict-pass" : "verdict-fail";
verdictEl.textContent = data.passed ? "✔ PASS" : "✘ FAIL";

document.getElementById("counters").textContent =
  "findings: " + data.findings.length +
  " | layers: " + JSON.stringify(data.counters) +
  " | severity: " + JSON.stringify(data.bySeverity);

function renderLane(id, rows, clsName) {
  const host = document.getElementById(id);
  (rows || []).forEach(r => {
    const span = document.createElement("div");
    span.className = "ev " + clsName;
    const label = r.event ? r.event : "";
    const rid = r.rid ? " " + r.rid : "";
    const val = (r.value !== null && r.value !== undefined) ? " = " + JSON.stringify(r.value) : "";
    span.innerHTML = '<span class="ts">' + r.ts.toFixed(3) + '</span>' + label + rid + val;
    host.appendChild(span);
  });
}
if (data.timeline) {
  renderLane("lane-intent", data.timeline.intent, "intent");
  renderLane("lane-sim", data.timeline.sim, "sim");
  renderLane("lane-xb", data.timeline.xboard, "xb");
}

const tbody = document.querySelector("#findings tbody");
(data.findings || []).forEach(f => {
  const tr = document.createElement("tr");
  tr.className = "sev-" + f.Severity;
  tr.innerHTML = "<td>" + f.Severity + "</td><td>" + f.Layer + "</td><td>" + (f.RID || "") + "</td><td>" + (f.Channel || "") + "</td><td>" + escapeHTML(f.Message) + "</td>";
  tbody.appendChild(tr);
});
function escapeHTML(s) { return String(s).replace(/[&<>]/g, c => ({"&":"&amp;","<":"&lt;",">":"&gt;"}[c])); }
</script>
</body>
</html>`

func writeHTML(path string, v Verdict) error {
	// Severity needs to render as string in the JSON blob so the HTML
	// can switch on it; re-marshal via a shadow struct.
	shadow := struct {
		Case     string           `json:"case"`
		Mode     string           `json:"mode"`
		Passed   bool             `json:"passed"`
		Counters map[string]int   `json:"counters"`
		BySev    map[string]int   `json:"bySeverity"`
		Findings []shadowFinding  `json:"findings"`
		Timeline *TimelinePayload `json:"timeline,omitempty"`
	}{
		Case:     v.Case,
		Mode:     v.Mode,
		Passed:   v.Passed,
		Counters: v.Counters,
		BySev:    v.BySev,
		Timeline: v.Timeline,
	}
	for _, f := range v.Findings {
		shadow.Findings = append(shadow.Findings, shadowFinding{
			Layer:    f.Layer,
			RID:      f.RID,
			Channel:  f.Channel,
			Severity: f.Severity.String(),
			Message:  f.Message,
		})
	}
	payload, err := json.Marshal(shadow)
	if err != nil {
		return fmt.Errorf("html payload: %w", err)
	}
	body := strings.ReplaceAll(htmlTemplate, "{{CASE}}", htmlEscape(v.Case))
	body = strings.ReplaceAll(body, "{{MODE}}", htmlEscape(v.Mode))
	body = strings.ReplaceAll(body, "{{PAYLOAD}}", string(payload))
	return os.WriteFile(path, []byte(body), 0o644)
}

type shadowFinding struct {
	Layer    string `json:"Layer"`
	RID      string `json:"RID"`
	Channel  string `json:"Channel"`
	Severity string `json:"Severity"`
	Message  string `json:"Message"`
}

func htmlEscape(s string) string {
	r := strings.NewReplacer("&", "&amp;", "<", "&lt;", ">", "&gt;", "\"", "&quot;")
	return r.Replace(s)
}

// ----- helpers -----

func groupFindings(findings []engine.Finding) map[string][]engine.Finding {
	out := map[string][]engine.Finding{}
	for _, f := range findings {
		out[f.Layer] = append(out[f.Layer], f)
	}
	return out
}

func sortedLayers(m map[string][]engine.Finding) []string {
	out := make([]string, 0, len(m))
	for k := range m {
		out = append(out, k)
	}
	sort.Strings(out)
	return out
}
