package model

import "testing"

func TestValueEqual(t *testing.T) {
	tests := []struct {
		name string
		a, b any
		tol  float64
		want bool
	}{
		{"nilNil", nil, nil, 0, true},
		{"nilX", nil, 1.0, 0, false},
		{"f64Equal", 1.2, 1.2, 0, true},
		{"f64Tol", 1.2, 1.20001, 1e-3, true},
		{"f64TolFail", 1.2, 1.5, 1e-3, false},
		{"strNum", "1.2", 1.2, 1e-6, true},
		{"strNumTol", "1.2", 1.20001, 1e-3, true},
		{"intF64", 7, 7.0, 0, true},
		{"bool", true, "true", 0, true},
		{"boolNeq", true, false, 0, false},
		{"strExact", "OK", "OK", 0, true},
		{"strTrim", "OK ", " OK", 0, true},
		{"strDiff", "-99998.0", 1.0, 1e-3, false},
	}
	for _, tt := range tests {
		t.Run(tt.name, func(t *testing.T) {
			if got := ValueEqual(tt.a, tt.b, tt.tol); got != tt.want {
				t.Errorf("ValueEqual(%v,%v,%g)=%v, want %v", tt.a, tt.b, tt.tol, got, tt.want)
			}
		})
	}
}

func TestEffectiveValue(t *testing.T) {
	if got := (Event{Value: 1.0}).EffectiveValue(); got != 1.0 {
		t.Errorf("Value preferred: %v", got)
	}
	if got := (Event{ReturnedValue: "x"}).EffectiveValue(); got != "x" {
		t.Errorf("ReturnedValue fallback: %v", got)
	}
	if got := (Event{NewValue: 42}).EffectiveValue(); got != 42 {
		t.Errorf("NewValue fallback: %v", got)
	}
}
