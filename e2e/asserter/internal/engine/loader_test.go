package engine

import (
	"os"
	"path/filepath"
	"testing"
)

// TestLoad_RoundTrip writes a tiny trio of JSONL files and confirms
// Load→BuildLayers→Run produces the expected verdict. Guards against
// accidental schema drift.
func TestLoad_RoundTrip(t *testing.T) {
	dir := t.TempDir()
	intentPath := filepath.Join(dir, "intent.jsonl")
	simPath := filepath.Join(dir, "sim.jsonl")
	xbPath := filepath.Join(dir, "xboard.jsonl")

	write(t, intentPath, []string{
		`{"ts":0,"src":"intent","event":"case-start"}`,
		`{"ts":1,"src":"intent","event":"set-value","rid":"a","value":1.2}`,
		`{"ts":30,"src":"intent","event":"case-end"}`,
	})
	write(t, simPath, []string{
		`{"ts":1,"src":"sim","event":"point_changed","rid":"a","newValue":1.2}`,
	})
	write(t, xbPath, []string{
		`{"ts":10,"src":"mqtt","event":"publish","rid":"a","value":1.2}`,
		`{"ts":11,"src":"http-value","rid":"a","value":1.2}`,
	})

	in, err := Load(LoadSpec{
		SimTrace:    simPath,
		IntentTrace: intentPath,
		XboardTrace: xbPath,
		Mode:        "ci",
	})
	if err != nil {
		t.Fatalf("Load: %v", err)
	}
	layers, err := BuildLayers([]string{"L1", "L2"}, 1e-4)
	if err != nil {
		t.Fatalf("BuildLayers: %v", err)
	}
	findings := Run(layers, in)
	for _, f := range findings {
		if f.Severity >= SevError {
			t.Errorf("blocking finding: %+v", f)
		}
	}
}

func write(t *testing.T, path string, lines []string) {
	t.Helper()
	var body []byte
	for _, l := range lines {
		body = append(body, []byte(l+"\n")...)
	}
	if err := os.WriteFile(path, body, 0o644); err != nil {
		t.Fatal(err)
	}
}
