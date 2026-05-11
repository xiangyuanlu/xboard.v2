package render

import (
	"fmt"

	"github.com/xbrother/xboard.v2/e2e/tools/pointtable2xlsx/internal/model"
)

var universeReadHeader = append(append([]string{}, commonReadHeader...), ColCommandCode, ColOffset, ColByteLength)
var universeWriteHeader = append(append([]string{}, commonWriteHeader...), ColCommandCode, ColByteLength)

func renderUniverse(spec *model.Spec) (*Workbook, error) {
	wb := &Workbook{}
	wb.Sheets = append(wb.Sheets, renderBaseInfo(spec))

	readRows := make([][]string, 0, len(spec.Sheets.Read))
	for _, spot := range spec.Sheets.Read {
		base := commonSpotValues(spot, commonReadHeader)
		row := append([]string{}, base...)
		cmdID, offset, byteLen := "", "", ""
		if spot.Universe != nil {
			cmdID = spot.Universe.CommandID
			offset = spot.Universe.Offset.Render()
			byteLen = fmt.Sprintf("%d", spot.Universe.ByteLength)
		}
		row = append(row, cmdID, offset, byteLen)
		readRows = append(readRows, row)
	}
	wb.appendSheetIfNonEmpty(SheetReadSpot, universeReadHeader, readRows)

	writeRows := make([][]string, 0, len(spec.Sheets.Write))
	for _, spot := range spec.Sheets.Write {
		base := commonSpotValues(spot, commonWriteHeader)
		row := append([]string{}, base...)
		cmdID, byteLen := "", ""
		if spot.Universe != nil {
			cmdID = spot.Universe.CommandID
			byteLen = fmt.Sprintf("%d", spot.Universe.ByteLength)
		}
		row = append(row, cmdID, byteLen)
		writeRows = append(writeRows, row)
	}
	wb.appendSheetIfNonEmpty(SheetWriteSpot, universeWriteHeader, writeRows)

	// 命令表: xboard reads by fixed column position (cmdArgs[0..3]); header is for humans only.
	cmdHeader := []string{ColCommandCode, "流程ID", "节点ID", "流程参数"}
	cmdRows := make([][]string, 0)
	for _, cmd := range spec.Sheets.Command {
		if cmd.Universe == nil {
			continue
		}
		for _, flow := range cmd.Universe.Flows {
			cmdRows = append(cmdRows, []string{cmd.ID, flow.FlowID, flow.NodeID, flow.Params})
		}
	}
	wb.appendSheetIfNonEmpty(SheetCommand, cmdHeader, cmdRows)
	return wb, nil
}
