package render

import "github.com/xbrother/xboard.v2/e2e/tools/pointtable2xlsx/internal/model"

var lecsReadHeader = append(append([]string{}, commonReadHeader...), ColCID1, ColCID2, ColCMDINFO, ColByteLength)
var lecsWriteHeader = append(append([]string{}, commonWriteHeader...), ColCID1, ColCID2, ColCMDINFO, ColByteLength)

func renderLecs(spec *model.Spec) (*Workbook, error) {
	wb := &Workbook{}
	wb.Sheets = append(wb.Sheets, renderBaseInfo(spec))

	readRows := make([][]string, 0, len(spec.Sheets.Read))
	for _, spot := range spec.Sheets.Read {
		base := commonSpotValues(spot, commonReadHeader)
		row := append([]string{}, base...)
		cid1, cid2, cmdInfo, byteLen := "", "", "", ""
		if spot.Lecs != nil {
			cid1 = spot.Lecs.CID1
			cid2 = spot.Lecs.CID2
			cmdInfo = spot.Lecs.CmdInfo
			byteLen = spot.Lecs.ByteLength.Render()
		}
		row = append(row, cid1, cid2, cmdInfo, byteLen)
		readRows = append(readRows, row)
	}
	wb.appendSheetIfNonEmpty(SheetReadSpot, lecsReadHeader, readRows)

	writeRows := make([][]string, 0, len(spec.Sheets.Write))
	for _, spot := range spec.Sheets.Write {
		base := commonSpotValues(spot, commonWriteHeader)
		row := append([]string{}, base...)
		cid1, cid2, cmdInfo, byteLen := "", "", "", ""
		if spot.Lecs != nil {
			cid1 = spot.Lecs.CID1
			cid2 = spot.Lecs.CID2
			cmdInfo = spot.Lecs.CmdInfo
			byteLen = spot.Lecs.ByteLength.Render()
		}
		row = append(row, cid1, cid2, cmdInfo, byteLen)
		writeRows = append(writeRows, row)
	}
	wb.appendSheetIfNonEmpty(SheetWriteSpot, lecsWriteHeader, writeRows)
	return wb, nil
}
