package render

import "github.com/xbrother/xboard.v2/e2e/tools/pointtable2xlsx/internal/model"

var modbusReadHeader = append(append([]string{}, commonReadHeader...), ColFuncCode, ColRegister)
var modbusWriteHeader = append(append([]string{}, commonWriteHeader...), ColFuncCode, ColRegister)

func renderModbus(spec *model.Spec) (*Workbook, error) {
	wb := &Workbook{}
	wb.Sheets = append(wb.Sheets, renderBaseInfo(spec))

	readRows := make([][]string, 0, len(spec.Sheets.Read))
	for _, spot := range spec.Sheets.Read {
		base := commonSpotValues(spot, commonReadHeader)
		row := append([]string{}, base...)
		funcCode, register := "", ""
		if spot.Modbus != nil {
			funcCode = spot.Modbus.FuncCode
			register = spot.Modbus.Register.Render()
		}
		row = append(row, funcCode, register)
		readRows = append(readRows, row)
	}
	wb.appendSheetIfNonEmpty(SheetReadSpot, modbusReadHeader, readRows)

	writeRows := make([][]string, 0, len(spec.Sheets.Write))
	for _, spot := range spec.Sheets.Write {
		base := commonSpotValues(spot, commonWriteHeader)
		row := append([]string{}, base...)
		funcCode, register := "", ""
		if spot.Modbus != nil {
			funcCode = spot.Modbus.FuncCode
			register = spot.Modbus.Register.Render()
		}
		row = append(row, funcCode, register)
		writeRows = append(writeRows, row)
	}
	wb.appendSheetIfNonEmpty(SheetWriteSpot, modbusWriteHeader, writeRows)

	// Manual command sheet: xboard reads by position (cmdArgs[0..2]) and does not look up headers.
	// We write a minimal header purely for human readability.
	if len(spec.Sheets.Command) > 0 {
		header := []string{ColFuncCode, "起始寄存器", "结束寄存器"}
		rows := make([][]string, 0, len(spec.Sheets.Command))
		for _, cmd := range spec.Sheets.Command {
			if cmd.Modbus == nil {
				continue
			}
			rows = append(rows, []string{cmd.Modbus.FuncCode, cmd.Modbus.StartReg, cmd.Modbus.EndReg})
		}
		wb.appendSheetIfNonEmpty(SheetCommand, header, rows)
	}
	return wb, nil
}
