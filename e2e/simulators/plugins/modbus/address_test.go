package modbus

import "testing"

func TestParseAddress(t *testing.T) {
	cases := []struct {
		addr       string
		wantFC     uint8
		wantReg    uint16
		wantParses bool
	}{
		{"0x03/40001", 0x03, 0, true},
		{"0x03/40010", 0x03, 9, true},
		{"0x04/30001", 0x04, 0, true},
		{"0x01/00001", 0x01, 0, true},
		{"0x01/0", 0x01, 0, true},
		{"0x06/40100", 0x06, 99, true},
		{"0x03/40001-40010", 0x03, 0, true},
		{"bad", 0, 0, false},
		{"xxx/40001", 0, 0, false},
		{"0x03/notnum", 0, 0, false},
	}
	for _, tc := range cases {
		fc, reg, err := parseAddress(tc.addr)
		ok := err == nil
		if ok != tc.wantParses {
			t.Errorf("%s: got err=%v, wantParses=%v", tc.addr, err, tc.wantParses)
			continue
		}
		if !ok {
			continue
		}
		if fc != tc.wantFC || reg != tc.wantReg {
			t.Errorf("%s: fc=%#x reg=%d (want fc=%#x reg=%d)",
				tc.addr, fc, reg, tc.wantFC, tc.wantReg)
		}
	}
}

func TestExceptionCodeFromString(t *testing.T) {
	cases := map[string]uint8{
		"0x01":               1,
		"2":                  2,
		"IllegalDataValue":   3,
		"slavedevicefailure": 4,
		"":                   4,
		"garbage":            4,
	}
	for in, want := range cases {
		if got := exceptionCodeFromString(in); got != want {
			t.Errorf("%q -> %d, want %d", in, got, want)
		}
	}
}
