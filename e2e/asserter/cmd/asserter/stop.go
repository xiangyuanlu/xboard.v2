package main

import (
	"fmt"

	"github.com/spf13/cobra"
)

// stopCmd is a placeholder: start currently exits on SIGINT/SIGTERM, and
// tests kill it by ctx.CancelFunc. Once we introduce a pidfile-driven
// daemonisation path, this command will signal that pid.
func stopCmd() *cobra.Command {
	var caseID string
	cmd := &cobra.Command{
		Use:   "stop",
		Short: "placeholder: send SIGTERM to a named asserter start process",
		RunE: func(cmd *cobra.Command, args []string) error {
			if caseID == "" {
				return fmt.Errorf("--case is required")
			}
			// Intentionally stubbed until pidfile wiring lands with the
			// Go test-case driver.
			return fmt.Errorf("asserter stop is not implemented yet; send SIGTERM to the start process directly")
		},
	}
	cmd.Flags().StringVar(&caseID, "case", "", "case id")
	return cmd
}
