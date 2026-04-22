package model

import (
	"encoding/json"
	"fmt"
	"os"
)

// SimDoc is the relevant subset of e2e/tools/pointtable2xlsx/internal/sim.Doc.
// We keep our own copy so the asserter module stays closed over its own
// module graph (no cross-module import). Keep fields in sync with emit.go.
type SimDoc struct {
	SchemaVersion  string      `json:"schemaVersion"`
	CaseID         string      `json:"caseID"`
	BoardType      string      `json:"boardType"`
	Protocol       string      `json:"protocol"`
	ScanIntervalMs int         `json:"scanIntervalMs"`
	Points         []SimPoint `json:"points"`
}

type SimPoint struct {
	ID             int    `json:"id"`
	StandardID     string `json:"standardID,omitempty"`
	StandardName   string `json:"standardName,omitempty"`
	Address        string `json:"address"`
	Value          any    `json:"value,omitempty"`
	Jitter         float64 `json:"jitter,omitempty"`
	IsWrite        bool   `json:"isWrite,omitempty"`
	ScanIntervalMs int    `json:"scanIntervalMs,omitempty"`
}

// LoadSimDoc reads and parses the .sim.json file.
func LoadSimDoc(path string) (*SimDoc, error) {
	raw, err := os.ReadFile(path)
	if err != nil {
		return nil, fmt.Errorf("read sim doc %s: %w", path, err)
	}
	var doc SimDoc
	if err := json.Unmarshal(raw, &doc); err != nil {
		return nil, fmt.Errorf("parse sim doc %s: %w", path, err)
	}
	return &doc, nil
}

// EffectiveScanInterval returns the per-point scan interval, falling back
// to the doc-level default, falling back to 5000ms when neither is set.
// The final fallback matches xboard's historical limit_interval default and
// keeps the asserter useful when a fresh pointtable hasn't been regenerated
// yet.
func (d *SimDoc) EffectiveScanInterval(rid string) int {
	if d == nil {
		return 5000
	}
	for _, p := range d.Points {
		if p.StandardID == rid && p.ScanIntervalMs > 0 {
			return p.ScanIntervalMs
		}
	}
	if d.ScanIntervalMs > 0 {
		return d.ScanIntervalMs
	}
	return 5000
}

// PointByRID looks up a point by its standardID.
func (d *SimDoc) PointByRID(rid string) (SimPoint, bool) {
	if d == nil {
		return SimPoint{}, false
	}
	for _, p := range d.Points {
		if p.StandardID == rid {
			return p, true
		}
	}
	return SimPoint{}, false
}
