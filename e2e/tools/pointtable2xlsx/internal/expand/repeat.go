// Package expand materializes repeat blocks into concrete rows, producing
// fully-expanded Spec.Sheets arrays before validation/rendering.
package expand

import (
	"encoding/json"
	"errors"
	"fmt"
	"regexp"
	"strconv"
	"strings"

	"github.com/xbrother/xboard.v2/e2e/tools/pointtable2xlsx/internal/model"
)

// Apply walks Spec.Repeat and appends expanded rows into Spec.Sheets.
// After Apply, Spec.Repeat is cleared.
func Apply(spec *model.Spec) error {
	if spec.Repeat == nil {
		return nil
	}
	readExpanded, err := expandSpotBlocks(spec.Repeat.Read)
	if err != nil {
		return fmt.Errorf("repeat.read: %w", err)
	}
	writeExpanded, err := expandSpotBlocks(spec.Repeat.Write)
	if err != nil {
		return fmt.Errorf("repeat.write: %w", err)
	}
	commandExpanded, err := expandCommandBlocks(spec.Repeat.Command)
	if err != nil {
		return fmt.Errorf("repeat.command: %w", err)
	}
	spec.Sheets.Read = append(spec.Sheets.Read, readExpanded...)
	spec.Sheets.Write = append(spec.Sheets.Write, writeExpanded...)
	spec.Sheets.Command = append(spec.Sheets.Command, commandExpanded...)
	spec.Repeat = nil
	return nil
}

func expandSpotBlocks(blocks []model.RepeatBlock) ([]model.Spot, error) {
	var out []model.Spot
	for bi, block := range blocks {
		rows, err := expandBlock(block)
		if err != nil {
			return nil, fmt.Errorf("block[%d]: %w", bi, err)
		}
		for ri, row := range rows {
			raw, err := json.Marshal(row)
			if err != nil {
				return nil, fmt.Errorf("block[%d].row[%d] marshal: %w", bi, ri, err)
			}
			var spot model.Spot
			if err := json.Unmarshal(raw, &spot); err != nil {
				return nil, fmt.Errorf("block[%d].row[%d] decode Spot: %w", bi, ri, err)
			}
			out = append(out, spot)
		}
	}
	return out, nil
}

func expandCommandBlocks(blocks []model.RepeatBlock) ([]model.Command, error) {
	var out []model.Command
	for bi, block := range blocks {
		rows, err := expandBlock(block)
		if err != nil {
			return nil, fmt.Errorf("block[%d]: %w", bi, err)
		}
		for ri, row := range rows {
			raw, err := json.Marshal(row)
			if err != nil {
				return nil, fmt.Errorf("block[%d].row[%d] marshal: %w", bi, ri, err)
			}
			var cmd model.Command
			if err := json.Unmarshal(raw, &cmd); err != nil {
				return nil, fmt.Errorf("block[%d].row[%d] decode Command: %w", bi, ri, err)
			}
			out = append(out, cmd)
		}
	}
	return out, nil
}

func expandBlock(block model.RepeatBlock) ([]map[string]any, error) {
	if block.Count <= 0 {
		return nil, errors.New("count must be >= 1")
	}
	if block.Template == nil {
		return nil, errors.New("template must be non-empty")
	}
	rows := make([]map[string]any, 0, block.Count)
	for i := 0; i < block.Count; i++ {
		env := make(map[string]int, len(block.Vars))
		for name, v := range block.Vars {
			env[name] = v.From + i*v.Step
		}
		copied := deepCopyMap(block.Template)
		if err := interpolate(copied, env); err != nil {
			return nil, fmt.Errorf("iter %d: %w", i, err)
		}
		rows = append(rows, copied)
	}
	return rows, nil
}

// deepCopyMap returns a deep copy of a map[string]any, used to avoid mutating the template.
func deepCopyMap(in map[string]any) map[string]any {
	out := make(map[string]any, len(in))
	for k, v := range in {
		out[k] = deepCopyValue(v)
	}
	return out
}

func deepCopyValue(v any) any {
	switch tv := v.(type) {
	case map[string]any:
		return deepCopyMap(tv)
	case []any:
		arr := make([]any, len(tv))
		for i, item := range tv {
			arr[i] = deepCopyValue(item)
		}
		return arr
	default:
		return v
	}
}

func interpolate(obj any, env map[string]int) error {
	switch v := obj.(type) {
	case map[string]any:
		for k, item := range v {
			switch child := item.(type) {
			case string:
				out, err := interpolateString(child, env)
				if err != nil {
					return fmt.Errorf("key %q: %w", k, err)
				}
				v[k] = out
			case map[string]any:
				if err := interpolate(child, env); err != nil {
					return fmt.Errorf("key %q: %w", k, err)
				}
			case []any:
				if err := interpolateSlice(child, env); err != nil {
					return fmt.Errorf("key %q: %w", k, err)
				}
			}
		}
	case []any:
		return interpolateSlice(v, env)
	}
	return nil
}

func interpolateSlice(arr []any, env map[string]int) error {
	for i, item := range arr {
		switch child := item.(type) {
		case string:
			out, err := interpolateString(child, env)
			if err != nil {
				return fmt.Errorf("idx %d: %w", i, err)
			}
			arr[i] = out
		case map[string]any:
			if err := interpolate(child, env); err != nil {
				return fmt.Errorf("idx %d: %w", i, err)
			}
		case []any:
			if err := interpolateSlice(child, env); err != nil {
				return fmt.Errorf("idx %d: %w", i, err)
			}
		}
	}
	return nil
}

var placeholderRe = regexp.MustCompile(`\$\{([^}]+)\}`)

func interpolateString(s string, env map[string]int) (string, error) {
	var firstErr error
	result := placeholderRe.ReplaceAllStringFunc(s, func(match string) string {
		inner := strings.TrimSpace(match[2 : len(match)-1])
		val, err := evaluateExpression(inner, env)
		if err != nil {
			if firstErr == nil {
				firstErr = err
			}
			return match
		}
		return val
	})
	if firstErr != nil {
		return "", firstErr
	}
	return result, nil
}

// evaluateExpression supports a tiny language:
//   - bare ident  -> env[ident]
//   - literal integer
//   - ident (+|-|*) integer / ident
//
// It intentionally avoids a full expression engine.
var exprRe = regexp.MustCompile(`^\s*([A-Za-z_][A-Za-z0-9_]*|\d+)\s*(?:([+\-*])\s*([A-Za-z_][A-Za-z0-9_]*|\d+))?\s*$`)

func evaluateExpression(expr string, env map[string]int) (string, error) {
	m := exprRe.FindStringSubmatch(expr)
	if m == nil {
		return "", fmt.Errorf("unsupported expression: %q", expr)
	}
	left, err := resolveToken(m[1], env)
	if err != nil {
		return "", err
	}
	if m[2] == "" {
		return strconv.Itoa(left), nil
	}
	right, err := resolveToken(m[3], env)
	if err != nil {
		return "", err
	}
	var out int
	switch m[2] {
	case "+":
		out = left + right
	case "-":
		out = left - right
	case "*":
		out = left * right
	default:
		return "", fmt.Errorf("unsupported operator %q", m[2])
	}
	return strconv.Itoa(out), nil
}

func resolveToken(tok string, env map[string]int) (int, error) {
	if n, err := strconv.Atoi(tok); err == nil {
		return n, nil
	}
	v, ok := env[tok]
	if !ok {
		return 0, fmt.Errorf("unknown variable %q", tok)
	}
	return v, nil
}

// Preview returns the first N expanded rows of block for debugging.
func Preview(block model.RepeatBlock, n int) ([]map[string]any, error) {
	rows, err := expandBlock(block)
	if err != nil {
		return nil, err
	}
	if n > len(rows) {
		n = len(rows)
	}
	return rows[:n], nil
}
