// Package engine executes the six-layer assertion pyramid defined in
// docs/superpowers/specs/2026-04-20-dataflow-assertion-design.md.
//
// Each layer (L1..L6) is an implementation of Layer. The pipeline runs
// selected layers in order, accumulating Findings. The verdict is pass
// when no Finding has Severity ≥ Error at the CI gate (L1/L2/L4/L5) — L3
// is warn-only and L6 is reported but not gating.
//
// All layer implementations land in the asserter-l1-l2 / asserter-l3-l5 /
// asserter-l6-stats todos. This file only declares the types so
// collectors and report generation can compile against them.
package engine

import (
	"fmt"

	"github.com/xbrother/xboard.v2/e2e/asserter/internal/model"
)

// Severity grades a Finding. Gating logic: CI fails on Error or higher.
type Severity int

const (
	SevInfo Severity = iota
	SevWarn
	SevError
	SevFatal
)

// String renders Severity for reports.
func (s Severity) String() string {
	switch s {
	case SevInfo:
		return "INFO"
	case SevWarn:
		return "WARN"
	case SevError:
		return "ERROR"
	case SevFatal:
		return "FATAL"
	}
	return "?"
}

// Finding is a single assertion observation. Everything in the verdict
// report is ultimately a list of Findings grouped by Layer/RID.
type Finding struct {
	Layer    string   // "L1" ... "L6"
	RID      string   // point or "*" for channel-wide
	Channel  string   // "http-value" / "mqtt" / "" when cross-channel
	Severity Severity
	Message  string
	Evidence []model.Event // events supporting this finding, best-effort
}

// Layer is implemented by each of L1..L6.
type Layer interface {
	Name() string
	Check(in Input) []Finding
}

// Input bundles all state the layers need. Timelines are pre-built by the
// engine driver so each layer doesn't have to re-scan the raw event slice.
type Input struct {
	Sim        *model.Timeline
	Intent     *model.Timeline
	Xboard     *model.Timeline
	SimDoc     *model.SimDoc
	Mode       string // "ci" | "nightly"
	NorthPushIntervalMs int
}

// Run dispatches each layer in order, concatenating Findings.
func Run(layers []Layer, in Input) []Finding {
	var out []Finding
	for _, l := range layers {
		out = append(out, l.Check(in)...)
	}
	return out
}

// BuildOptions configures per-layer behaviour knobs that live outside the
// layer names themselves. Keep fields additive — downstream callers opt
// into new options by literal struct initialisation, existing callers
// need no changes.
type BuildOptions struct {
	// RelTol feeds NewL1 / NewL2 / NewL5 / NewL6. Default 0 = byte-exact.
	RelTol float64

	// RequireChannels, when non-empty, flips L1 into strict whitelist mode
	// (see L1.RequireChannels). nil/empty preserves legacy behaviour.
	RequireChannels []model.Source
}

// BuildLayers resolves a list of layer names ("L1", "L2", ...) to their
// implementations. Unknown names return an error — typos must not
// silently skip coverage. Kept for backwards compatibility with callers
// that only care about relTol; new code should call BuildLayersOpts.
func BuildLayers(names []string, relTol float64) ([]Layer, error) {
	return BuildLayersOpts(names, BuildOptions{RelTol: relTol})
}

// BuildLayersOpts is the options-aware constructor. Every layer receives
// the global RelTol; L1 additionally receives RequireChannels.
func BuildLayersOpts(names []string, opt BuildOptions) ([]Layer, error) {
	var out []Layer
	for _, n := range names {
		switch n {
		case "L1":
			l := NewL1(opt.RelTol)
			if len(opt.RequireChannels) > 0 {
				l.RequireChannels = append([]model.Source(nil), opt.RequireChannels...)
			}
			out = append(out, l)
		case "L2":
			out = append(out, NewL2(opt.RelTol))
		case "L3":
			out = append(out, NewL3())
		case "L4":
			out = append(out, NewL4())
		case "L5":
			out = append(out, NewL5(opt.RelTol))
		case "L6":
			out = append(out, NewL6(opt.RelTol))
		default:
			return nil, fmt.Errorf("unknown layer %q", n)
		}
	}
	return out, nil
}


