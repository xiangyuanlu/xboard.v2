package validate

import (
	"strings"
	"testing"

	"github.com/xbrother/xboard.v2/e2e/tools/pointtable2xlsx/internal/model"
)

func baseSpec(protocol string) *model.Spec {
	return &model.Spec{
		SchemaVersion: model.SchemaVersion,
		Meta:          model.Meta{CaseID: "CASE-1"},
		Board: model.Board{
			BoardType: "test.board",
			Protocol:  protocol,
		},
		Setting: model.Setting{
			BaseInfo: map[string]string{"protocol": protocol},
		},
	}
}

func TestModbusHappyPath(t *testing.T) {
	reg := &model.RegisterRange{Raw: "40001"}
	spec := baseSpec("Modbus")
	spec.Sheets.Read = []model.Spot{{
		ID:       1,
		DataType: "float",
		IsShow:   true,
		Modbus:   &model.ModbusSpot{FuncCode: "0x03", Register: reg},
	}}
	rep := Spec(spec)
	if rep.HasErrors() {
		t.Fatalf("unexpected errors:\n%s", rep.String())
	}
}

func TestModbusMissingRegister(t *testing.T) {
	spec := baseSpec("Modbus")
	spec.Sheets.Read = []model.Spot{{
		ID: 1, DataType: "float", IsShow: true,
		Modbus: &model.ModbusSpot{FuncCode: "0x03"},
	}}
	rep := Spec(spec)
	if !rep.HasErrors() {
		t.Fatalf("expected error for empty register")
	}
	if !strings.Contains(rep.String(), "register") {
		t.Fatalf("want error mentioning register, got:\n%s", rep.String())
	}
}

func TestDuplicateID(t *testing.T) {
	reg := &model.RegisterRange{Raw: "40001"}
	spec := baseSpec("Modbus")
	spec.Sheets.Read = []model.Spot{
		{ID: 1, DataType: "float", IsShow: true, Modbus: &model.ModbusSpot{FuncCode: "0x03", Register: reg}},
		{ID: 1, DataType: "float", IsShow: true, Modbus: &model.ModbusSpot{FuncCode: "0x03", Register: reg}},
	}
	rep := Spec(spec)
	if !rep.HasErrors() {
		t.Fatalf("expected duplicate id error")
	}
}

func TestSnmpHappyPath(t *testing.T) {
	spec := baseSpec("Snmp")
	spec.Sheets.Read = []model.Spot{{
		ID: 1, DataType: "float", IsShow: true,
		Snmp: &model.SnmpSpot{OID: "1.3.6.1.2.1.1.1.0"},
	}}
	rep := Spec(spec)
	if rep.HasErrors() {
		t.Fatalf("unexpected errors:\n%s", rep.String())
	}
}

func TestLecsHappyPath(t *testing.T) {
	spec := baseSpec("Lecs")
	spec.Setting.BaseInfo["command_version"] = "0x21"
	spec.Sheets.Read = []model.Spot{{
		ID: 1, DataType: "float", IsShow: true,
		Lecs: &model.LecsSpot{CID1: "0x40", CID2: "0x41"},
	}}
	rep := Spec(spec)
	if rep.HasErrors() {
		t.Fatalf("unexpected errors:\n%s", rep.String())
	}
}

func TestUniverseRequiresCommand(t *testing.T) {
	spec := baseSpec("Universe")
	spec.Sheets.Read = []model.Spot{{
		ID: 1, DataType: "float", IsShow: true,
		Universe: &model.UniverseSpot{CommandID: "CMD_A"},
	}}
	rep := Spec(spec)
	if !rep.HasErrors() {
		t.Fatalf("expected error (universe without command sheet)")
	}
	if !strings.Contains(rep.String(), "command") {
		t.Fatalf("want error mentioning command, got:\n%s", rep.String())
	}
}

func TestUniverseWriteMustStartWithX(t *testing.T) {
	spec := baseSpec("Universe")
	spec.Sheets.Write = []model.Spot{{
		ID: 1, DataType: "int", IsShow: true,
		Universe: &model.UniverseSpot{CommandID: "CMD_WRITE_A"},
	}}
	spec.Sheets.Command = []model.Command{{
		ID: "CMD_WRITE_A",
		Universe: &model.UniverseCommand{Flows: []model.UniverseFlow{
			{FlowID: "f1", NodeID: "n1"},
		}},
	}}
	rep := Spec(spec)
	if !rep.HasErrors() {
		t.Fatalf("expected error for write commandID missing 'X' prefix")
	}
	if !strings.Contains(rep.String(), "'X'") {
		t.Fatalf("want error mentioning X prefix, got:\n%s", rep.String())
	}
}

func TestUniverseReferenceResolved(t *testing.T) {
	spec := baseSpec("Universe")
	spec.Sheets.Read = []model.Spot{{
		ID: 1, DataType: "float", IsShow: true,
		Universe: &model.UniverseSpot{CommandID: "CMD_MISSING"},
	}}
	spec.Sheets.Command = []model.Command{{
		ID: "CMD_OTHER",
		Universe: &model.UniverseCommand{Flows: []model.UniverseFlow{
			{FlowID: "f1", NodeID: "n1"},
		}},
	}}
	rep := Spec(spec)
	if !rep.HasErrors() {
		t.Fatalf("expected dangling reference error")
	}
}

func TestSantakCommandColumns(t *testing.T) {
	spec := baseSpec("Santak")
	spec.Sheets.Read = []model.Spot{{
		ID: 1, DataType: "string", IsShow: true,
		Santak: &model.SantakSpot{CommandID: "CMD1", TestPointCode: 0},
	}}
	spec.Sheets.Command = []model.Command{{
		ID:     "CMD1",
		Santak: &model.SantakCommand{Template: "Q1\r", ResponseHead: "(", ResponseTail: "\r"},
	}}
	rep := Spec(spec)
	if rep.HasErrors() {
		t.Fatalf("unexpected errors:\n%s", rep.String())
	}
}

func TestSantakCommandMissingTemplate(t *testing.T) {
	spec := baseSpec("Santak")
	spec.Sheets.Read = []model.Spot{{
		ID: 1, DataType: "string", IsShow: true,
		Santak: &model.SantakSpot{CommandID: "CMD1"},
	}}
	spec.Sheets.Command = []model.Command{{
		ID:     "CMD1",
		Santak: &model.SantakCommand{ResponseHead: "(", ResponseTail: "\r"},
	}}
	rep := Spec(spec)
	if !rep.HasErrors() {
		t.Fatalf("expected error when santak template is empty")
	}
}

func TestSchemaVersionMismatch(t *testing.T) {
	spec := baseSpec("Modbus")
	spec.SchemaVersion = "999"
	rep := Spec(spec)
	if !rep.HasErrors() {
		t.Fatalf("expected schemaVersion error")
	}
}
