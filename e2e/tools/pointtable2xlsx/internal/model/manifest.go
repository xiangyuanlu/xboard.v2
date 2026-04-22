package model

import (
	"encoding/json"
	"fmt"
	"os"
	"path/filepath"
	"sort"
	"time"
)

// ManifestEntry records the provenance of one generated xlsx / sim.json pair.
type ManifestEntry struct {
	CaseID    string    `json:"caseID"`
	BoardType string    `json:"boardType"`
	Protocol  string    `json:"protocol"`
	XlsxPath  string    `json:"xlsxPath"`
	SimPath   string    `json:"simPath,omitempty"`
	Generated time.Time `json:"generated"`
}

// Manifest is persisted next to the generated files so CI can cross-link a
// caseID to the physical xlsx it produced.
type Manifest struct {
	SchemaVersion string          `json:"schemaVersion"`
	Entries       []ManifestEntry `json:"entries"`
}

// AppendManifest merges an entry into an existing manifest file (creating it if absent).
// Keyed by (CaseID, BoardType) — later entries overwrite earlier ones.
func AppendManifest(path string, entry ManifestEntry) error {
	if err := os.MkdirAll(filepath.Dir(path), 0o755); err != nil {
		return err
	}
	var m Manifest
	if raw, err := os.ReadFile(path); err == nil && len(raw) > 0 {
		if err := json.Unmarshal(raw, &m); err != nil {
			return fmt.Errorf("parse existing manifest: %w", err)
		}
	}
	if m.SchemaVersion == "" {
		m.SchemaVersion = SchemaVersion
	}
	key := func(e ManifestEntry) string { return e.CaseID + "|" + e.BoardType }
	updated := false
	for i := range m.Entries {
		if key(m.Entries[i]) == key(entry) {
			m.Entries[i] = entry
			updated = true
			break
		}
	}
	if !updated {
		m.Entries = append(m.Entries, entry)
	}
	sort.SliceStable(m.Entries, func(i, j int) bool {
		return key(m.Entries[i]) < key(m.Entries[j])
	})
	raw, err := json.MarshalIndent(m, "", "  ")
	if err != nil {
		return err
	}
	return os.WriteFile(path, raw, 0o644)
}
