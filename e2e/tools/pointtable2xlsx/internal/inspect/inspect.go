// Package inspect dumps an xlsx point table in the same shape that xboard
// consumes, so a reviewer can cross-check it against the minimal spec.
package inspect

import (
	"encoding/json"
	"fmt"
	"io"
	"strings"

	"github.com/xuri/excelize/v2"
)

type Report struct {
	File   string                `json:"file"`
	Sheets map[string]SheetDump  `json:"sheets"`
}

type SheetDump struct {
	Header []string   `json:"header,omitempty"`
	Rows   [][]string `json:"rows"`
	Note   string     `json:"note,omitempty"`
}

// Inspect opens the xlsx and dumps all sheets we recognise (plus their raw rows).
func Inspect(path string) (*Report, error) {
	f, err := excelize.OpenFile(path)
	if err != nil {
		return nil, err
	}
	defer f.Close()
	rep := &Report{File: path, Sheets: map[string]SheetDump{}}
	for _, name := range f.GetSheetList() {
		rows, err := f.GetRows(name)
		if err != nil {
			return nil, fmt.Errorf("read rows %q: %w", name, err)
		}
		dump := SheetDump{Rows: rows}
		switch name {
		case "设备信息表":
			dump.Note = "kv style (no header): col A ignored, col B=key, col C=value"
		case "测点表_读", "测点表_写", "测点表_读-SOE", "命令表-SOE":
			if len(rows) > 0 {
				dump.Header = rows[0]
				dump.Rows = rows[1:]
				dump.Note = "row 1 is header; data rows end at first empty first-cell"
			}
		case "命令表":
			dump.Note = "positional read for universe/santak; first row may be a human-oriented header"
			if len(rows) > 0 {
				dump.Header = rows[0]
				dump.Rows = rows[1:]
			}
		}
		rep.Sheets[name] = dump
	}
	return rep, nil
}

// Dump writes a human-readable dump to w. JSON output is produced when asJSON is true.
func Dump(rep *Report, w io.Writer, asJSON bool) error {
	if asJSON {
		raw, err := json.MarshalIndent(rep, "", "  ")
		if err != nil {
			return err
		}
		_, err = w.Write(raw)
		return err
	}
	var b strings.Builder
	fmt.Fprintf(&b, "File: %s\n", rep.File)
	for name, dump := range rep.Sheets {
		fmt.Fprintf(&b, "\n## %s\n", name)
		if dump.Note != "" {
			fmt.Fprintf(&b, "   (%s)\n", dump.Note)
		}
		if dump.Header != nil {
			fmt.Fprintf(&b, "   Header: %v\n", dump.Header)
		}
		fmt.Fprintf(&b, "   Rows   : %d\n", len(dump.Rows))
		limit := len(dump.Rows)
		if limit > 5 {
			limit = 5
		}
		for i := 0; i < limit; i++ {
			fmt.Fprintf(&b, "     [%d] %v\n", i+1, dump.Rows[i])
		}
		if limit < len(dump.Rows) {
			fmt.Fprintf(&b, "     ... (%d more)\n", len(dump.Rows)-limit)
		}
	}
	_, err := w.Write([]byte(b.String()))
	return err
}
