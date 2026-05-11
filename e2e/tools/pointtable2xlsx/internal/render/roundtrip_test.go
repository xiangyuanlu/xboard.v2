package render_test

import (
	"path/filepath"
	"strings"
	"testing"

	"github.com/xbrother/xboard.v2/e2e/tools/pointtable2xlsx/internal/inspect"
	"github.com/xbrother/xboard.v2/e2e/tools/pointtable2xlsx/internal/model"
	"github.com/xbrother/xboard.v2/e2e/tools/pointtable2xlsx/internal/render"
	"github.com/xbrother/xboard.v2/e2e/tools/pointtable2xlsx/internal/xlsxw"
)

func floatPtr(f float64) *float64 { return &f }

func modbusSpec() *model.Spec {
	return &model.Spec{
		SchemaVersion: model.SchemaVersion,
		Meta:          model.Meta{CaseID: "RT-MOD-01"},
		Board: model.Board{
			BoardType: "rt.modbus",
			Protocol:  "Modbus",
			Language:  "zh-CN",
		},
		Setting: model.Setting{
			BaseInfo: map[string]string{
				"protocol":     "ModbusTcp",
				"retry_times":  "3",
			},
		},
		Sheets: model.Sheets{
			Read: []model.Spot{
				{
					ID:           1,
					StandardID:   "VOLT_A",
					StandardName: "A相电压",
					DataType:     "float",
					SpotType:     "采集点",
					IsShow:       true,
					Unit:         "V",
					Transform:    floatPtr(1),
					Modbus: &model.ModbusSpot{
						FuncCode: "0x03",
						Register: &model.RegisterRange{Raw: "40001"},
					},
				},
				{
					ID:           2,
					StandardID:   "CURR_A",
					StandardName: "A相电流",
					DataType:     "float",
					SpotType:     "采集点",
					IsShow:       true,
					Unit:         "A",
					Transform:    floatPtr(1),
					Modbus: &model.ModbusSpot{
						FuncCode: "0x03",
						Register: &model.RegisterRange{Raw: "40002"},
					},
				},
			},
		},
	}
}

func snmpSpec() *model.Spec {
	return &model.Spec{
		SchemaVersion: model.SchemaVersion,
		Meta:          model.Meta{CaseID: "RT-SNMP-01"},
		Board: model.Board{
			BoardType: "rt.snmp",
			Protocol:  "Snmp",
			Language:  "zh-CN",
		},
		Setting: model.Setting{
			BaseInfo: map[string]string{
				"protocol":      "SnmpV2c",
				"max_oid_count": "30",
			},
		},
		Sheets: model.Sheets{
			Read: []model.Spot{
				{ID: 1, StandardID: "SYSNAME", DataType: "string", IsShow: true, Snmp: &model.SnmpSpot{OID: "1.3.6.1.2.1.1.5.0"}},
				{ID: 2, StandardID: "TRAPPED", DataType: "int", IsShow: true, Snmp: &model.SnmpSpot{OID: "1.3.6.1.2.1.2.2.1.1.1", Flag: "trap"}},
			},
		},
	}
}

func lecsSpec() *model.Spec {
	return &model.Spec{
		SchemaVersion: model.SchemaVersion,
		Meta:          model.Meta{CaseID: "RT-LECS-01"},
		Board: model.Board{
			BoardType: "rt.lecs",
			Protocol:  "Lecs",
			Language:  "zh-CN",
		},
		Setting: model.Setting{
			BaseInfo: map[string]string{
				"protocol":        "Lecs",
				"command_version": "0x21",
			},
		},
		Sheets: model.Sheets{
			Read: []model.Spot{
				{
					ID: 1, StandardID: "BATT_V", DataType: "float", IsShow: true,
					Lecs: &model.LecsSpot{
						CID1: "0x40", CID2: "0x41",
						ByteLength: &model.ByteLength{Raw: "2"},
					},
				},
			},
		},
	}
}

func universeSpec() *model.Spec {
	off := 0
	return &model.Spec{
		SchemaVersion: model.SchemaVersion,
		Meta:          model.Meta{CaseID: "RT-UNI-01"},
		Board: model.Board{
			BoardType: "rt.universe",
			Protocol:  "Universe",
			Language:  "zh-CN",
		},
		Setting: model.Setting{
			BaseInfo: map[string]string{"protocol": "Universe"},
		},
		Sheets: model.Sheets{
			Read: []model.Spot{
				{
					ID: 1, StandardID: "BAT", DataType: "float", IsShow: true,
					Universe: &model.UniverseSpot{
						CommandID:  "CMD_READ",
						Offset:     &model.UniverseOffset{IntVal: &off},
						ByteLength: 2,
					},
				},
			},
			Write: []model.Spot{
				{
					ID: 2, StandardID: "RESET", DataType: "int", IsShow: true,
					Universe: &model.UniverseSpot{CommandID: "XCMD_RESET", ByteLength: 1},
				},
			},
			Command: []model.Command{
				{
					ID: "CMD_READ",
					Universe: &model.UniverseCommand{
						Flows: []model.UniverseFlow{
							{FlowID: "f1", NodeID: "n1", Params: ""},
							{FlowID: "f2", NodeID: "n2", Params: "a=1"},
						},
					},
				},
				{
					ID: "XCMD_RESET",
					Universe: &model.UniverseCommand{
						Flows: []model.UniverseFlow{{FlowID: "wf1", NodeID: "wn1"}},
					},
				},
			},
		},
	}
}

func santakSpec() *model.Spec {
	return &model.Spec{
		SchemaVersion: model.SchemaVersion,
		Meta:          model.Meta{CaseID: "RT-SNT-01"},
		Board: model.Board{
			BoardType: "rt.santak",
			Protocol:  "Santak",
			Language:  "zh-CN",
		},
		Setting: model.Setting{
			BaseInfo: map[string]string{"protocol": "Santak"},
		},
		Sheets: model.Sheets{
			Read: []model.Spot{
				{
					ID: 1, StandardID: "UPS_VOLT", DataType: "float", IsShow: true,
					Santak: &model.SantakSpot{CommandID: "CMDQ1", TestPointCode: 0},
				},
			},
			Command: []model.Command{
				{
					ID: "CMDQ1",
					Santak: &model.SantakCommand{
						Label:        "读 UPS 状态",
						Template:     "Q1\r",
						ResponseHead: "(",
						ResponseTail: "\r",
					},
				},
			},
		},
	}
}

type protoCase struct {
	name   string
	spec   *model.Spec
	assert func(t *testing.T, rep *inspect.Report)
}

func TestRoundTripAllProtocols(t *testing.T) {
	cases := []protoCase{
		{"modbus", modbusSpec(), func(t *testing.T, rep *inspect.Report) {
			s, ok := rep.Sheets["测点表_读"]
			if !ok {
				t.Fatalf("missing 测点表_读; got sheets: %v", keys(rep.Sheets))
			}
			assertHeaderContains(t, s.Header, "序号", "是否展示", "功能码", "寄存器号")
			if len(s.Rows) != 2 {
				t.Fatalf("want 2 rows, got %d", len(s.Rows))
			}
			if s.Rows[0][0] != "1" {
				t.Errorf("row 1 序号: got %q", s.Rows[0][0])
			}
			if dev, ok := rep.Sheets["设备信息表"]; ok {
				found := false
				for _, r := range dev.Rows {
					if len(r) >= 3 && r[1] == "protocol" {
						found = true
						if r[2] != "ModbusTcp" {
							t.Errorf("device.protocol: got %q", r[2])
						}
					}
				}
				if !found {
					t.Errorf("设备信息表 missing protocol kv row")
				}
			}
		}},
		{"snmp", snmpSpec(), func(t *testing.T, rep *inspect.Report) {
			s := rep.Sheets["测点表_读"]
			assertHeaderContains(t, s.Header, "OID", "flag")
			flagIdx := indexOf(s.Header, "flag")
			if flagIdx < 0 || s.Rows[1][flagIdx] != "trap" {
				t.Fatalf("row 2 flag: got rows=%v", s.Rows)
			}
		}},
		{"lecs", lecsSpec(), func(t *testing.T, rep *inspect.Report) {
			s := rep.Sheets["测点表_读"]
			assertHeaderContains(t, s.Header, "CID1", "CID2", "CMDINFO", "字节长度")
			cid1 := indexOf(s.Header, "CID1")
			if s.Rows[0][cid1] != "0x40" {
				t.Fatalf("cid1: got %q", s.Rows[0][cid1])
			}
		}},
		{"universe", universeSpec(), func(t *testing.T, rep *inspect.Report) {
			s := rep.Sheets["测点表_读"]
			assertHeaderContains(t, s.Header, "命令序号", "偏移量", "字节长度")
			cmd := rep.Sheets["命令表"]
			if len(cmd.Rows) != 3 {
				t.Fatalf("universe 命令表 expected 3 rows (2 flows for CMD_READ + 1 for XCMD_RESET), got %d", len(cmd.Rows))
			}
			if cmd.Rows[0][0] != "CMD_READ" || cmd.Rows[2][0] != "XCMD_RESET" {
				t.Fatalf("命令表 ids: %v", cmd.Rows)
			}
		}},
		{"santak", santakSpec(), func(t *testing.T, rep *inspect.Report) {
			cmd := rep.Sheets["命令表"]
			if len(cmd.Rows) != 1 {
				t.Fatalf("santak 命令表 expected 1 row, got %d", len(cmd.Rows))
			}
			row := cmd.Rows[0]
			// per spec: [id, label, responseHead, template, responseTail]; xboard
			// reads cmdArgs[3] (index 3) as BOTH cmdTpl and body.
			if row[3] != "Q1\r" {
				t.Fatalf("santak row[3]=%q, want template", row[3])
			}
		}},
	}

	for _, c := range cases {
		t.Run(c.name, func(t *testing.T) {
			wb, err := render.Render(c.spec)
			if err != nil {
				t.Fatalf("render: %v", err)
			}
			tmp := filepath.Join(t.TempDir(), xlsxw.BoardTypeToFile(c.spec.Board.BoardType))
			if err := xlsxw.Write(wb, tmp); err != nil {
				t.Fatalf("write: %v", err)
			}
			rep, err := inspect.Inspect(tmp)
			if err != nil {
				t.Fatalf("inspect: %v", err)
			}
			c.assert(t, rep)
		})
	}
}

func TestBoardTypeToFile(t *testing.T) {
	got := xlsxw.BoardTypeToFile("2.3.1.1.1.16.6")
	if got != "2_3_1_1_1_16_6.xlsx" {
		t.Fatalf("got %q", got)
	}
	got = xlsxw.BoardTypeToFile("rt.modbus")
	if got != "rt_modbus.xlsx" {
		t.Fatalf("got %q", got)
	}
}

func assertHeaderContains(t *testing.T, header []string, wants ...string) {
	t.Helper()
	for _, w := range wants {
		found := false
		for _, c := range header {
			if c == w {
				found = true
				break
			}
		}
		if !found {
			t.Errorf("header missing %q; got %v", w, header)
		}
	}
}

func indexOf(xs []string, target string) int {
	for i, x := range xs {
		if x == target {
			return i
		}
	}
	return -1
}

func keys[V any](m map[string]V) []string {
	out := make([]string, 0, len(m))
	for k := range m {
		out = append(out, k)
	}
	return out
}

func TestModbusFilenameSuffix(t *testing.T) {
	if !strings.HasSuffix(xlsxw.BoardTypeToFile("a.b.c"), ".xlsx") {
		t.Fatalf("missing .xlsx suffix")
	}
}
