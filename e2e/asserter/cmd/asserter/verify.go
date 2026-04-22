package main

import (
	"fmt"
	"os"
	"path/filepath"
	"sort"
	"strings"

	"github.com/spf13/cobra"

	"github.com/xbrother/xboard.v2/e2e/asserter/internal/engine"
	"github.com/xbrother/xboard.v2/e2e/asserter/internal/model"
	"github.com/xbrother/xboard.v2/e2e/asserter/internal/report"
)

// verifyCmd runs the six-layer engine over the three trace files. L1 / L2
// are live; L3-L6 emit informational placeholder findings until their
// respective todos land.
type verifyFlags struct {
	caseID          string
	simTrace        string
	intent          string
	xboardTrace     string
	simDoc          string
	layers          []string
	mode            string
	reportsDir      string
	relTol          float64
	northPushMs     int
	requireChannels []string
}

func verifyCmd() *cobra.Command {
	var f verifyFlags
	cmd := &cobra.Command{
		Use:   "verify",
		Short: "reconcile three traces and emit verdict (L1-L6)",
		RunE: func(cmd *cobra.Command, args []string) error {
			return runVerify(f)
		},
	}
	cmd.Flags().StringVar(&f.caseID, "case", "", "case id (used in report filenames)")
	cmd.Flags().StringVar(&f.simTrace, "sim-trace", "", "path to sim.jsonl")
	cmd.Flags().StringVar(&f.intent, "intent", "", "path to intent.jsonl")
	cmd.Flags().StringVar(&f.xboardTrace, "xboard-trace", "", "path to xboard.jsonl")
	cmd.Flags().StringVar(&f.simDoc, "sim-doc", "", "path to .sim.json (for scanInterval lookup)")
	cmd.Flags().StringSliceVar(&f.layers, "layers", []string{"L1", "L2", "L4", "L5"}, "layers to run (L1..L6)")
	cmd.Flags().StringVar(&f.mode, "mode", "ci", "ci | nightly")
	cmd.Flags().StringVar(&f.reportsDir, "reports-dir", "reports", "output dir for JUnit / summary / html")
	cmd.Flags().Float64Var(&f.relTol, "rel-tol", 1e-4, "relative tolerance for numeric value comparisons")
	cmd.Flags().IntVar(&f.northPushMs, "north-push-interval-ms", 1000, "xboard north plugin push interval (ms); used when computing convergence windows")
	cmd.Flags().StringSliceVar(&f.requireChannels, "require-channels", nil,
		"restrict L1 reachability to a whitelist of xboard channels "+
			"(http-value, http-collect, mqtt, nats). Each listed channel "+
			"MUST have at least one event in the trace; channels outside "+
			"the list are ignored (pass nothing to keep legacy auto-detect).")
	_ = cmd.MarkFlagRequired("case")
	_ = cmd.MarkFlagRequired("xboard-trace")
	return cmd
}

// parseRequireChannels validates user-provided channel names against the
// fixed set of xboard Sources and returns them in canonical order. This
// is strict on purpose: typos like "http_collect" or "Mqtt" would
// silently weaken L1 otherwise.
func parseRequireChannels(raw []string) ([]model.Source, error) {
	if len(raw) == 0 {
		return nil, nil
	}
	valid := map[string]model.Source{
		string(model.SrcHTTPValue):   model.SrcHTTPValue,
		string(model.SrcHTTPCollect): model.SrcHTTPCollect,
		string(model.SrcMQTT):        model.SrcMQTT,
		string(model.SrcNATS):        model.SrcNATS,
	}
	seen := map[model.Source]bool{}
	var out []model.Source
	for _, r := range raw {
		name := strings.TrimSpace(r)
		if name == "" {
			continue
		}
		src, ok := valid[name]
		if !ok {
			names := make([]string, 0, len(valid))
			for n := range valid {
				names = append(names, n)
			}
			sort.Strings(names)
			return nil, fmt.Errorf("unknown --require-channels entry %q (valid: %s)",
				name, strings.Join(names, ","))
		}
		if seen[src] {
			continue
		}
		seen[src] = true
		out = append(out, src)
	}
	return out, nil
}

func runVerify(f verifyFlags) error {
	in, err := engine.Load(engine.LoadSpec{
		SimTrace:            f.simTrace,
		IntentTrace:         f.intent,
		XboardTrace:         f.xboardTrace,
		SimDoc:              f.simDoc,
		NorthPushIntervalMs: f.northPushMs,
		Mode:                f.mode,
	})
	if err != nil {
		return err
	}

	requireChans, err := parseRequireChannels(f.requireChannels)
	if err != nil {
		return err
	}
	layers, err := engine.BuildLayersOpts(f.layers, engine.BuildOptions{
		RelTol:          f.relTol,
		RequireChannels: requireChans,
	})
	if err != nil {
		return err
	}
	findings := engine.Run(layers, in)

	verdict := report.BuildVerdict(f.caseID, f.mode, findings, in, true)
	reportDir := filepath.Join(f.reportsDir, f.caseID)
	if err := report.WriteAll(reportDir, verdict, report.Options{IncludeTimeline: true}); err != nil {
		return fmt.Errorf("write report: %w", err)
	}

	printFindings(f.caseID, f.mode, findings)
	fmt.Fprintf(os.Stdout, "asserter report dir: %s\n", reportDir)
	if !verdict.Passed {
		return fmt.Errorf("verify: %d blocking findings", countBlocking(findings))
	}
	return nil
}

// printFindings writes a human-readable summary to stdout. Blocking
// semantics live in report.BuildVerdict so stdout and summary.json can't
// drift.
func printFindings(caseID, mode string, findings []engine.Finding) {
	fmt.Fprintf(os.Stdout, "asserter verify case=%s mode=%s: %d findings\n",
		caseID, mode, len(findings))
	for _, f := range findings {
		fmt.Fprintf(os.Stdout, "  [%s] %s rid=%s ch=%s: %s\n",
			f.Severity, f.Layer, f.RID, f.Channel, f.Message)
	}
}

func countBlocking(findings []engine.Finding) int {
	n := 0
	for _, f := range findings {
		if f.Severity >= engine.SevError {
			n++
		}
	}
	return n
}

