package render

import "github.com/xbrother/xboard.v2/e2e/tools/pointtable2xlsx/internal/model"

var snmpReadHeader = append(append([]string{}, commonReadHeader...), ColOID, ColFlag)
var snmpWriteHeader = append(append([]string{}, commonWriteHeader...), ColOID)

func renderSnmp(spec *model.Spec) (*Workbook, error) {
	wb := &Workbook{}
	wb.Sheets = append(wb.Sheets, renderBaseInfo(spec))

	readRows := make([][]string, 0, len(spec.Sheets.Read))
	for _, spot := range spec.Sheets.Read {
		base := commonSpotValues(spot, commonReadHeader)
		row := append([]string{}, base...)
		oid, flag := "", ""
		if spot.Snmp != nil {
			oid = spot.Snmp.OID
			flag = spot.Snmp.Flag
		}
		row = append(row, oid, flag)
		readRows = append(readRows, row)
	}
	wb.appendSheetIfNonEmpty(SheetReadSpot, snmpReadHeader, readRows)

	writeRows := make([][]string, 0, len(spec.Sheets.Write))
	for _, spot := range spec.Sheets.Write {
		base := commonSpotValues(spot, commonWriteHeader)
		row := append([]string{}, base...)
		oid := ""
		if spot.Snmp != nil {
			oid = spot.Snmp.OID
		}
		row = append(row, oid)
		writeRows = append(writeRows, row)
	}
	wb.appendSheetIfNonEmpty(SheetWriteSpot, snmpWriteHeader, writeRows)
	return wb, nil
}
