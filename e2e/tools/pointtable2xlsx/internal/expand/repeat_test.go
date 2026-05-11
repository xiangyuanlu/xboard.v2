package expand

import (
	"testing"

	"github.com/xbrother/xboard.v2/e2e/tools/pointtable2xlsx/internal/model"
)

func TestExpandReadBlock(t *testing.T) {
	spec := &model.Spec{
		Repeat: &model.Repeat{
			Read: []model.RepeatBlock{{
				Count: 3,
				Vars: map[string]model.RepeatVar{
					"i": {From: 1, Step: 1},
				},
				Template: map[string]any{
					"id":           "${i}",
					"standardID":   "VOLT_${i}",
					"standardName": "Point_${i}",
					"dataType":     "float",
					"isShow":       true,
					"modbus": map[string]any{
						"funcCode": "0x03",
						"register": "${40000 + i}",
					},
				},
			}},
		},
	}
	if err := Apply(spec); err != nil {
		t.Fatalf("Apply: %v", err)
	}
	if len(spec.Sheets.Read) != 3 {
		t.Fatalf("expected 3 rows, got %d", len(spec.Sheets.Read))
	}
	if spec.Sheets.Read[0].ID != 1 || spec.Sheets.Read[2].ID != 3 {
		t.Fatalf("ids wrong: %d..%d", spec.Sheets.Read[0].ID, spec.Sheets.Read[2].ID)
	}
	if got := spec.Sheets.Read[0].Modbus.Register.Render(); got != "40001" {
		t.Fatalf("register[0] wrong: %q", got)
	}
	if got := spec.Sheets.Read[2].Modbus.Register.Render(); got != "40003" {
		t.Fatalf("register[2] wrong: %q", got)
	}
	if spec.Repeat != nil {
		t.Fatalf("repeat should be cleared")
	}
}

func TestExpandUnknownVar(t *testing.T) {
	spec := &model.Spec{
		Repeat: &model.Repeat{
			Read: []model.RepeatBlock{{
				Count: 1,
				Vars:  map[string]model.RepeatVar{"i": {From: 1, Step: 1}},
				Template: map[string]any{
					"id":         "${j}", // undefined
					"isShow":     true,
					"dataType":   "int",
					"standardID": "bad",
				},
			}},
		},
	}
	if err := Apply(spec); err == nil {
		t.Fatalf("expected error for unknown variable")
	}
}

func TestExpandArithmetic(t *testing.T) {
	env := map[string]int{"i": 10}
	out, err := interpolateString("reg=${i * 2}; name=${i + 5}", env)
	if err != nil {
		t.Fatalf("%v", err)
	}
	if out != "reg=20; name=15" {
		t.Fatalf("got %q", out)
	}
}

func TestExpandCommandBlock(t *testing.T) {
	spec := &model.Spec{
		Repeat: &model.Repeat{
			Command: []model.RepeatBlock{{
				Count: 2,
				Vars:  map[string]model.RepeatVar{"i": {From: 0, Step: 1}},
				Template: map[string]any{
					"id": "CMD_${i}",
					"modbus": map[string]any{
						"funcCode": "0x03",
						"startReg": "${40000 + i}",
						"endReg":   "${40010 + i}",
					},
				},
			}},
		},
	}
	if err := Apply(spec); err != nil {
		t.Fatalf("%v", err)
	}
	if len(spec.Sheets.Command) != 2 {
		t.Fatalf("want 2 commands, got %d", len(spec.Sheets.Command))
	}
	if spec.Sheets.Command[0].Modbus.StartReg != "40000" {
		t.Fatalf("cmd[0].startReg: got %q", spec.Sheets.Command[0].Modbus.StartReg)
	}
}
