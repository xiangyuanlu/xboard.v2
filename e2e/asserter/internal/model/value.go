package model

import (
	"math"
	"strconv"
	"strings"
)

// ValueEqual compares two values the way the assertion engine wants them
// compared: numerics are compared with relative tolerance, strings and
// booleans are exact. Mixed types are compared after best-effort numeric
// parsing — this matters because xboard's JSON output normally quotes
// numeric values ("1.2") while the simulator store may expose them as
// float64 (1.2).
//
// tol is the relative tolerance; pass 0 for exact numeric equality.
func ValueEqual(a, b any, tol float64) bool {
	if a == nil && b == nil {
		return true
	}
	if a == nil || b == nil {
		return false
	}
	// Fast path: both reduce to float64.
	if af, aok := toFloat64(a); aok {
		if bf, bok := toFloat64(b); bok {
			return floatClose(af, bf, tol)
		}
	}
	// Boolean compare.
	if ab, aok := toBool(a); aok {
		if bb, bok := toBool(b); bok {
			return ab == bb
		}
	}
	// Fall back to string exact match (trim whitespace).
	return strings.TrimSpace(anyToString(a)) == strings.TrimSpace(anyToString(b))
}

func floatClose(a, b, tol float64) bool {
	if math.IsNaN(a) || math.IsNaN(b) {
		return false
	}
	if tol == 0 {
		return a == b
	}
	diff := math.Abs(a - b)
	base := math.Max(1.0, math.Max(math.Abs(a), math.Abs(b)))
	return diff/base <= tol
}

func toFloat64(v any) (float64, bool) {
	switch x := v.(type) {
	case float64:
		return x, true
	case float32:
		return float64(x), true
	case int:
		return float64(x), true
	case int32:
		return float64(x), true
	case int64:
		return float64(x), true
	case uint:
		return float64(x), true
	case uint32:
		return float64(x), true
	case uint64:
		return float64(x), true
	case string:
		s := strings.TrimSpace(x)
		if s == "" {
			return 0, false
		}
		f, err := strconv.ParseFloat(s, 64)
		if err != nil {
			return 0, false
		}
		return f, true
	}
	return 0, false
}

func toBool(v any) (bool, bool) {
	switch x := v.(type) {
	case bool:
		return x, true
	case string:
		switch strings.ToLower(strings.TrimSpace(x)) {
		case "true":
			return true, true
		case "false":
			return false, true
		}
	}
	return false, false
}

func anyToString(v any) string {
	if s, ok := v.(string); ok {
		return s
	}
	if f, ok := toFloat64(v); ok {
		return strconv.FormatFloat(f, 'g', -1, 64)
	}
	if b, ok := toBool(v); ok {
		if b {
			return "true"
		}
		return "false"
	}
	return ""
}
