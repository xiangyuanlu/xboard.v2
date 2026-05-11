// Command asserter is the xboard E2E dataflow assertion engine. It
// collects xboard's four output channels into a unified JSONL trace,
// reconciles against sim / intent traces, and produces a verdict per the
// six-layer pyramid defined in
// docs/superpowers/specs/2026-04-20-dataflow-assertion-design.md.
package main

import (
	"fmt"
	"os"

	"github.com/spf13/cobra"
)

func main() {
	if err := rootCmd().Execute(); err != nil {
		fmt.Fprintln(os.Stderr, err)
		os.Exit(1)
	}
}

func rootCmd() *cobra.Command {
	root := &cobra.Command{
		Use:   "asserter",
		Short: "xboard E2E dataflow assertion engine",
	}
	root.AddCommand(startCmd())
	root.AddCommand(stopCmd())
	root.AddCommand(verifyCmd())
	return root
}
