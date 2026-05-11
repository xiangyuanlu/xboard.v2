// Package sim produces a .sim.json companion file that points a simulator
// at the value (and jitter) it should return for each spot.
package sim

import (
	"encoding/json"
	"fmt"
	"os"
	"path/filepath"
	"strconv"
	"strings"

	"github.com/xbrother/xboard.v2/e2e/tools/pointtable2xlsx/internal/model"
)

type Doc struct {
	SchemaVersion string  `json:"schemaVersion"`
	CaseID        string  `json:"caseID"`
	BoardType     string  `json:"boardType"`
	Protocol      string  `json:"protocol"`
	// ScanIntervalMs is the board-level default collect interval (derived
	// from baseInfo.limit_interval in ms). The asserter uses it to size
	// convergence_window = max(2 * scanInterval, 3s) + north_push_interval.
	// Points may override via Point.ScanIntervalMs.
	ScanIntervalMs int     `json:"scanIntervalMs,omitempty"`
	Points         []Point `json:"points"`
}

type Point struct {
	ID           int     `json:"id"`
	StandardID   string  `json:"standardID,omitempty"`
	StandardName string  `json:"standardName,omitempty"`
	Address      string  `json:"address"`
	Value        any     `json:"value,omitempty"`
	Jitter       float64 `json:"jitter,omitempty"`
	IsWrite      bool    `json:"isWrite,omitempty"`
	// ScanIntervalMs overrides the doc-level default for this spot.
	ScanIntervalMs int `json:"scanIntervalMs,omitempty"`
}

// Build assembles a sim.Doc from a fully-expanded Spec.
func Build(spec *model.Spec) Doc {
	doc := Doc{
		SchemaVersion:  "1",
		CaseID:         spec.Meta.CaseID,
		BoardType:      spec.Board.BoardType,
		Protocol:       spec.Board.Protocol,
		ScanIntervalMs: boardScanIntervalMs(spec),
	}
	overrides := map[string]model.SimOverride{}
	var defaultValue any
	var defaultJitter float64
	if spec.Simulator != nil {
		for _, o := range spec.Simulator.Overrides {
			overrides[o.Address] = o
		}
		if v, ok := spec.Simulator.Defaults["value"]; ok {
			defaultValue = v
		}
		if v, ok := spec.Simulator.Defaults["jitter"].(float64); ok {
			defaultJitter = v
		}
	}
	for _, spot := range spec.Sheets.Read {
		addr := addressOf(spec.Board.Protocol, spot)
		p := Point{
			ID:           int(spot.ID),
			StandardID:   spot.StandardID,
			StandardName: spot.StandardName,
			Address:      addr,
			Jitter:       defaultJitter,
		}
		if defaultValue != nil {
			p.Value = defaultValue
		}
		if o, ok := overrides[addr]; ok {
			p.Value = o.Value
			p.Jitter = o.Jitter
		}
		if spot.Sim != nil {
			if spot.Sim.Value != nil {
				p.Value = spot.Sim.Value
			}
			if spot.Sim.Jitter != 0 {
				p.Jitter = spot.Sim.Jitter
			}
			if spot.Sim.ScanIntervalMs != 0 {
				p.ScanIntervalMs = spot.Sim.ScanIntervalMs
			}
		}
		doc.Points = append(doc.Points, p)
	}
	for _, spot := range spec.Sheets.Write {
		addr := addressOf(spec.Board.Protocol, spot)
		doc.Points = append(doc.Points, Point{
			ID:           int(spot.ID),
			StandardID:   spot.StandardID,
			StandardName: spot.StandardName,
			Address:      addr,
			IsWrite:      true,
		})
	}
	return doc
}

func addressOf(protocol string, spot model.Spot) string {
	switch protocol {
	case "Modbus", "ModbusTcp", "ModbusRtu":
		if spot.Modbus == nil {
			return ""
		}
		return spot.Modbus.FuncCode + "/" + spot.Modbus.Register.Render()
	case "Snmp", "SnmpV2c", "SnmpV3":
		if spot.Snmp == nil {
			return ""
		}
		return spot.Snmp.OID
	case "Lecs":
		if spot.Lecs == nil {
			return ""
		}
		parts := []string{spot.Lecs.CID1, spot.Lecs.CID2}
		if spot.Lecs.CmdInfo != "" {
			parts = append(parts, spot.Lecs.CmdInfo)
		}
		return strings.Join(parts, "/")
	case "Universe":
		if spot.Universe == nil {
			return ""
		}
		return spot.Universe.CommandID + "@" + spot.Universe.Offset.Render()
	case "Santak":
		if spot.Santak == nil {
			return ""
		}
		return fmt.Sprintf("%s/%d", spot.Santak.CommandID, spot.Santak.TestPointCode)
	}
	return ""
}

// boardScanIntervalMs pulls the board-wide default collect interval out of
// baseInfo. xboard reads this into BoardInfo.limit_interval at load time
// (see drivers/localos/localos_command_builder.cpp:63) and consults it per
// poll cycle. Keys tried in order: limit_interval, limitInterval,
// scanInterval, scan_interval. Units are milliseconds – callers that use
// seconds in baseInfo should prefer the explicit Simulator.Defaults route.
// Returns 0 when no usable value is present; the asserter falls back to a
// conservative default in that case.
func boardScanIntervalMs(spec *model.Spec) int {
	if spec == nil {
		return 0
	}
	// Allow an explicit Simulator.Defaults override to win over baseInfo –
	// baseInfo is shared with xboard runtime while Simulator.Defaults is
	// test-plan authored and therefore more intentional.
	if spec.Simulator != nil {
		if v, ok := spec.Simulator.Defaults["scanIntervalMs"]; ok {
			if n, ok := anyToInt(v); ok && n > 0 {
				return n
			}
		}
	}
	bi := spec.Setting.BaseInfo
	if bi == nil {
		return 0
	}
	for _, key := range []string{"limit_interval", "limitInterval", "scanInterval", "scan_interval"} {
		if raw, ok := bi[key]; ok {
			if n, err := strconv.Atoi(strings.TrimSpace(raw)); err == nil && n > 0 {
				return n
			}
		}
	}
	return 0
}

func anyToInt(v any) (int, bool) {
	switch x := v.(type) {
	case int:
		return x, true
	case int64:
		return int(x), true
	case float64:
		return int(x), true
	case string:
		n, err := strconv.Atoi(strings.TrimSpace(x))
		return n, err == nil
	}
	return 0, false
}

// Write persists doc to filename. Parent directories are created as needed.
func Write(doc Doc, filename string) error {
	if err := os.MkdirAll(filepath.Dir(filename), 0o755); err != nil {
		return err
	}
	raw, err := json.MarshalIndent(doc, "", "  ")
	if err != nil {
		return err
	}
	return os.WriteFile(filename, raw, 0o644)
}
