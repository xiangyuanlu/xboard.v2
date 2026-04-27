// Package telemetry centralises stdout logging so every plugin emits the
// same slog-json format (per E2E asset list §2.1 "stdout 且可分级").
package telemetry

import (
	"log/slog"
	"os"
)

// NewLogger builds a slog.Logger that writes JSON to stdout. level must be
// "info" or "debug"; unknown values fall back to info.
func NewLogger(level string) *slog.Logger {
	lvl := slog.LevelInfo
	if level == "debug" {
		lvl = slog.LevelDebug
	}
	h := slog.NewJSONHandler(os.Stdout, &slog.HandlerOptions{Level: lvl})
	return slog.New(h)
}
