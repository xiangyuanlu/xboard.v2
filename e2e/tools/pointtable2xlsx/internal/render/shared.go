// Package render builds the sheet-level string matrices that the xlsx writer consumes.
// Each protocol renderer returns a Workbook that mirrors exactly the layout
// expected by xboard's LoadManager::LoadFromExcel (see pkg/template/load_template.cpp).
package render

import (
	"fmt"
	"sort"

	"github.com/xbrother/xboard.v2/e2e/tools/pointtable2xlsx/internal/model"
)

// Canonical sheet names — must match xboard label.h exactly.
const (
	SheetDeviceInfo = "设备信息表"
	SheetReadSpot   = "测点表_读"
	SheetWriteSpot  = "测点表_写"
	SheetCommand    = "命令表"
	SheetReadSoe    = "测点表_读-SOE"
	SheetCommandSoe = "命令表-SOE"
)

// Common (non-protocol) column labels — must match pkg/template/label.h.
const (
	ColID           = "序号"
	ColStandardID   = "标准化ID"
	ColStandardName = "标准测点名称"
	ColDataType     = "数据类型"
	ColSpotType     = "测点类型"
	ColIsShow       = "是否展示"
	ColParseFunc    = "解析函数"
	ColTransform    = "变比(乘法)"
	ColTransformFn  = "转换函数"
	ColBitPlace     = "bit位"
	ColPriority     = "优先级"
	ColUnit         = "单位"
	ColStateMap     = "状态映射"

	ColFuncCode      = "功能码"
	ColRegister      = "寄存器号"
	ColOID           = "OID"
	ColFlag          = "flag"
	ColCID1          = "CID1"
	ColCID2          = "CID2"
	ColCMDINFO       = "CMDINFO"
	ColByteLength    = "字节长度"
	ColCommandCode   = "命令序号"
	ColTestPointCode = "测点序号"
	ColOffset        = "偏移量"
)

// commonReadHeader is the ordered list of common columns emitted for any read sheet.
var commonReadHeader = []string{
	ColID,
	ColStandardID,
	ColStandardName,
	ColDataType,
	ColSpotType,
	ColIsShow,
	ColParseFunc,
	ColTransform,
	ColTransformFn,
	ColBitPlace,
	ColPriority,
	ColUnit,
}

// commonWriteHeader adds 状态映射 which is the primary consumer on write rows.
var commonWriteHeader = []string{
	ColID,
	ColStandardID,
	ColStandardName,
	ColDataType,
	ColSpotType,
	ColIsShow,
	ColParseFunc,
	ColTransform,
	ColTransformFn,
	ColBitPlace,
	ColPriority,
	ColUnit,
	ColStateMap,
}

// Sheet represents a rendered sheet: the header row plus data rows.
// For 设备信息表 header is nil and rows are 3-element tuples (A,B,C).
type Sheet struct {
	Name   string
	Header []string      // nil for kv-style sheets
	Rows   [][]string
}

// Workbook bundles all sheets in the order they should be written.
type Workbook struct {
	Sheets []Sheet
}

// renderBaseInfo builds the 设备信息表 sheet in the xboard-required layout:
// column A is ignored by the loader, column B is key, column C is value; no header row.
func renderBaseInfo(spec *model.Spec) Sheet {
	rows := make([][]string, 0, len(spec.Setting.BaseInfo))
	keys := make([]string, 0, len(spec.Setting.BaseInfo))
	for k := range spec.Setting.BaseInfo {
		keys = append(keys, k)
	}
	sort.Strings(keys)
	for i, k := range keys {
		rows = append(rows, []string{fmt.Sprintf("%d", i+1), k, spec.Setting.BaseInfo[k]})
	}
	return Sheet{Name: SheetDeviceInfo, Header: nil, Rows: rows}
}

// commonSpotValues writes values for the common header columns of a single spot.
func commonSpotValues(spot model.Spot, header []string) []string {
	vals := make([]string, len(header))
	lookup := map[string]string{
		ColID:           fmt.Sprintf("%d", spot.ID),
		ColStandardID:   spot.StandardID,
		ColStandardName: spot.StandardName,
		ColDataType:     spot.DataType,
		ColSpotType:     spot.SpotType,
		ColIsShow:       model.BoolToCell(spot.IsShow),
		ColParseFunc:    spot.ParseFunc,
		ColTransform:    model.TransformOrDefault(spot.Transform),
		ColTransformFn:  spot.TransformFunc,
		ColBitPlace:     spot.BitPlace.Render(),
		ColPriority:     fmt.Sprintf("%d", spot.Priority),
		ColUnit:         spot.Unit,
		ColStateMap:     model.RenderStateMap(spot.StateMap),
	}
	for i, col := range header {
		vals[i] = lookup[col]
	}
	return vals
}

// Render dispatches to the protocol-specific renderer. Unknown protocols fall
// back to a "generic" renderer that writes only common columns.
func Render(spec *model.Spec) (*Workbook, error) {
	switch normalizeProtocol(spec.Board.Protocol) {
	case "modbus":
		return renderModbus(spec)
	case "snmp":
		return renderSnmp(spec)
	case "lecs":
		return renderLecs(spec)
	case "universe":
		return renderUniverse(spec)
	case "santak":
		return renderSantak(spec)
	default:
		return renderGeneric(spec)
	}
}

func normalizeProtocol(p string) string {
	switch p {
	case "Modbus", "ModbusTcp", "ModbusRtu":
		return "modbus"
	case "Snmp", "SnmpV2c", "SnmpV3":
		return "snmp"
	case "Lecs":
		return "lecs"
	case "Universe":
		return "universe"
	case "Santak":
		return "santak"
	}
	return ""
}

// renderGeneric writes only the device info + common columns; no command sheet.
// Used when a new protocol needs to be stubbed before its renderer exists.
func renderGeneric(spec *model.Spec) (*Workbook, error) {
	wb := &Workbook{}
	wb.Sheets = append(wb.Sheets, renderBaseInfo(spec))
	if len(spec.Sheets.Read) > 0 {
		rows := make([][]string, 0, len(spec.Sheets.Read))
		for _, spot := range spec.Sheets.Read {
			rows = append(rows, commonSpotValues(spot, commonReadHeader))
		}
		wb.Sheets = append(wb.Sheets, Sheet{Name: SheetReadSpot, Header: commonReadHeader, Rows: rows})
	}
	if len(spec.Sheets.Write) > 0 {
		rows := make([][]string, 0, len(spec.Sheets.Write))
		for _, spot := range spec.Sheets.Write {
			rows = append(rows, commonSpotValues(spot, commonWriteHeader))
		}
		wb.Sheets = append(wb.Sheets, Sheet{Name: SheetWriteSpot, Header: commonWriteHeader, Rows: rows})
	}
	return wb, nil
}

// appendSheetIfNonEmpty appends a sheet only when rows is non-empty.
func (w *Workbook) appendSheetIfNonEmpty(name string, header []string, rows [][]string) {
	if len(rows) == 0 {
		return
	}
	w.Sheets = append(w.Sheets, Sheet{Name: name, Header: header, Rows: rows})
}
