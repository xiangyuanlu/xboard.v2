package render

import (
	"fmt"

	"github.com/xbrother/xboard.v2/e2e/tools/pointtable2xlsx/internal/model"
)

var santakReadHeader = append(append([]string{}, commonReadHeader...), ColCommandCode, ColTestPointCode)

func renderSantak(spec *model.Spec) (*Workbook, error) {
	wb := &Workbook{}
	wb.Sheets = append(wb.Sheets, renderBaseInfo(spec))

	readRows := make([][]string, 0, len(spec.Sheets.Read))
	for _, spot := range spec.Sheets.Read {
		base := commonSpotValues(spot, commonReadHeader)
		row := append([]string{}, base...)
		cmdID, testPoint := "", "0"
		if spot.Santak != nil {
			cmdID = spot.Santak.CommandID
			testPoint = fmt.Sprintf("%d", spot.Santak.TestPointCode)
		}
		row = append(row, cmdID, testPoint)
		readRows = append(readRows, row)
	}
	wb.appendSheetIfNonEmpty(SheetReadSpot, santakReadHeader, readRows)

	// Santak 命令表 is positional (cmdArgs[0..4]); column 3 (index 3) is consumed twice:
	// once as cmdTpl and once as body. We write the template string at index 3 so both
	// accesses yield the same value, matching santak_command_builder.cpp:80-82.
	cmdHeader := []string{ColCommandCode, "命令名", "响应头", "命令模板", "响应尾"}
	cmdRows := make([][]string, 0, len(spec.Sheets.Command))
	for _, cmd := range spec.Sheets.Command {
		if cmd.Santak == nil {
			continue
		}
		cmdRows = append(cmdRows, []string{
			cmd.ID,
			cmd.Santak.Label,
			cmd.Santak.ResponseHead,
			cmd.Santak.Template,
			cmd.Santak.ResponseTail,
		})
	}
	wb.appendSheetIfNonEmpty(SheetCommand, cmdHeader, cmdRows)
	return wb, nil
}
