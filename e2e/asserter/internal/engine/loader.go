package engine

import (
	"fmt"

	"github.com/xbrother/xboard.v2/e2e/asserter/internal/model"
)

// LoadSpec bundles the paths the engine needs to reconstruct three
// timelines.
type LoadSpec struct {
	SimTrace            string
	IntentTrace         string
	XboardTrace         string
	SimDoc              string
	NorthPushIntervalMs int
	Mode                string
}

// Load parses all three JSONL files and builds an Input ready for engine
// layers. Empty paths are allowed — the timeline is simply empty, and
// layers that depend on it will emit a "missing trace" Finding.
func Load(spec LoadSpec) (Input, error) {
	sim, err := readOrEmpty(spec.SimTrace)
	if err != nil {
		return Input{}, fmt.Errorf("sim trace: %w", err)
	}
	intent, err := readOrEmpty(spec.IntentTrace)
	if err != nil {
		return Input{}, fmt.Errorf("intent trace: %w", err)
	}
	xb, err := readOrEmpty(spec.XboardTrace)
	if err != nil {
		return Input{}, fmt.Errorf("xboard trace: %w", err)
	}
	// Sim trace is emitted by e2e/simulators/internal/trace.Writer, which
	// stamps Src="sim" via its own writer. But just in case an older run
	// produced records without Src, backfill here.
	for i := range sim {
		if sim[i].Src == "" {
			sim[i].Src = model.SrcSim
		}
	}

	in := Input{
		Sim:                 model.NewTimeline(sim),
		Intent:              model.NewTimeline(intent),
		Xboard:              model.NewTimeline(xb),
		Mode:                spec.Mode,
		NorthPushIntervalMs: spec.NorthPushIntervalMs,
	}
	if spec.SimDoc != "" {
		doc, err := model.LoadSimDoc(spec.SimDoc)
		if err != nil {
			return Input{}, fmt.Errorf("sim doc: %w", err)
		}
		in.SimDoc = doc
	}
	return in, nil
}

func readOrEmpty(path string) ([]model.Event, error) {
	if path == "" {
		return nil, nil
	}
	return model.ReadJSONL(path)
}
