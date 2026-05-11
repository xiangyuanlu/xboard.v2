// Package xlsxw wraps the excelize library, writing each sheet as plain text cells
// so that xboard's OpenXLSX-based stringstream reader gets stable output (no
// scientific notation, no locale-dependent number format).
package xlsxw

import (
	"fmt"
	"os"
	"path/filepath"

	"github.com/xuri/excelize/v2"

	"github.com/xbrother/xboard.v2/e2e/tools/pointtable2xlsx/internal/render"
)

// Write persists a Workbook to path. Parent directories are created as needed.
func Write(wb *render.Workbook, path string) error {
	if err := os.MkdirAll(filepath.Dir(path), 0o755); err != nil {
		return fmt.Errorf("mkdir: %w", err)
	}
	f := excelize.NewFile()
	defer f.Close()

	textStyle, err := f.NewStyle(&excelize.Style{NumFmt: 49}) // "@" text format
	if err != nil {
		return fmt.Errorf("new text style: %w", err)
	}

	const defaultSheet = "Sheet1"

	for i, sheet := range wb.Sheets {
		if i == 0 {
			if err := f.SetSheetName(defaultSheet, sheet.Name); err != nil {
				return fmt.Errorf("rename default sheet: %w", err)
			}
		} else {
			if _, err := f.NewSheet(sheet.Name); err != nil {
				return fmt.Errorf("new sheet %q: %w", sheet.Name, err)
			}
		}
		if err := writeSheet(f, sheet, textStyle); err != nil {
			return fmt.Errorf("write sheet %q: %w", sheet.Name, err)
		}
	}

	if len(wb.Sheets) > 0 {
		f.SetActiveSheet(0)
	}

	if err := f.SaveAs(path); err != nil {
		return fmt.Errorf("save %q: %w", path, err)
	}
	return nil
}

func writeSheet(f *excelize.File, sheet render.Sheet, textStyle int) error {
	rowIdx := 1
	if sheet.Header != nil {
		for col, v := range sheet.Header {
			cell, err := excelize.CoordinatesToCellName(col+1, rowIdx)
			if err != nil {
				return err
			}
			if err := f.SetCellStr(sheet.Name, cell, v); err != nil {
				return err
			}
			if err := f.SetCellStyle(sheet.Name, cell, cell, textStyle); err != nil {
				return err
			}
		}
		rowIdx++
	}
	for _, row := range sheet.Rows {
		for col, v := range row {
			cell, err := excelize.CoordinatesToCellName(col+1, rowIdx)
			if err != nil {
				return err
			}
			if err := f.SetCellStr(sheet.Name, cell, v); err != nil {
				return err
			}
			if err := f.SetCellStyle(sheet.Name, cell, cell, textStyle); err != nil {
				return err
			}
		}
		rowIdx++
	}
	return nil
}

// FilePath computes the xboard-compatible xlsx filename derived from boardType
// and a target directory (dir may be empty for cwd).
func FilePath(dir, boardType string) string {
	return filepath.Join(dir, BoardTypeToFile(boardType))
}

// BoardTypeToFile mirrors xboard's `absl::StrReplaceAll(brdTypeTxt, {{".", "_"}}) + ".xlsx"`.
// Only '.' is substituted; no other slug normalisation is performed.
func BoardTypeToFile(boardType string) string {
	out := make([]rune, 0, len(boardType)+5)
	for _, r := range boardType {
		if r == '.' {
			out = append(out, '_')
			continue
		}
		out = append(out, r)
	}
	return string(out) + ".xlsx"
}
