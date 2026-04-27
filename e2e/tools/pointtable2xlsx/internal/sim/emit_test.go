package sim

import (
	"testing"

	"github.com/xbrother/xboard.v2/e2e/tools/pointtable2xlsx/internal/model"
)

func TestBoardScanIntervalFromBaseInfo(t *testing.T) {
	spec := &model.Spec{
		Meta:  model.Meta{CaseID: "T"},
		Board: model.Board{BoardType: "t", Protocol: "Modbus"},
		Setting: model.Setting{BaseInfo: map[string]string{
			"protocol":       "ModbusTcp",
			"limit_interval": "2500",
		}},
	}
	doc := Build(spec)
	if doc.ScanIntervalMs != 2500 {
		t.Fatalf("doc.ScanIntervalMs = %d, want 2500", doc.ScanIntervalMs)
	}
}

func TestSimulatorDefaultsOverrideBaseInfo(t *testing.T) {
	spec := &model.Spec{
		Meta:  model.Meta{CaseID: "T"},
		Board: model.Board{BoardType: "t", Protocol: "Modbus"},
		Setting: model.Setting{BaseInfo: map[string]string{
			"limit_interval": "5000",
		}},
		Simulator: &model.Simulator{
			Defaults: map[string]any{"scanIntervalMs": 1000.0},
		},
	}
	doc := Build(spec)
	if doc.ScanIntervalMs != 1000 {
		t.Fatalf("doc.ScanIntervalMs = %d, want 1000 (Simulator.Defaults wins)", doc.ScanIntervalMs)
	}
}

func TestPerSpotScanIntervalOverride(t *testing.T) {
	fc := "0x03"
	spec := &model.Spec{
		Meta:  model.Meta{CaseID: "T"},
		Board: model.Board{BoardType: "t", Protocol: "Modbus"},
		Setting: model.Setting{BaseInfo: map[string]string{
			"limit_interval": "3000",
		}},
		Sheets: model.Sheets{
			Read: []model.Spot{
				{
					ID:     1,
					Modbus: &model.ModbusSpot{FuncCode: fc, Register: &model.RegisterRange{Raw: "40001"}},
					Sim:    &model.Sim{Value: 1.0, ScanIntervalMs: 500},
				},
			},
		},
	}
	doc := Build(spec)
	if len(doc.Points) != 1 {
		t.Fatalf("point count: %d", len(doc.Points))
	}
	if got := doc.Points[0].ScanIntervalMs; got != 500 {
		t.Fatalf("point.ScanIntervalMs = %d, want 500", got)
	}
	if doc.ScanIntervalMs != 3000 {
		t.Fatalf("doc.ScanIntervalMs = %d, want 3000", doc.ScanIntervalMs)
	}
}

func TestMissingScanIntervalIsZero(t *testing.T) {
	spec := &model.Spec{
		Meta:    model.Meta{CaseID: "T"},
		Board:   model.Board{BoardType: "t", Protocol: "Modbus"},
		Setting: model.Setting{BaseInfo: map[string]string{"protocol": "ModbusTcp"}},
	}
	doc := Build(spec)
	if doc.ScanIntervalMs != 0 {
		t.Fatalf("doc.ScanIntervalMs = %d, want 0 (no baseInfo key)", doc.ScanIntervalMs)
	}
}
