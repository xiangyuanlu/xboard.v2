package modbus

import (
	"fmt"
	"strconv"
	"strings"
)

// parseAddress decodes a pointstore address string of the form
//
//	<funcCode>/<register>
//
// where funcCode is a hex literal like 0x03 and register is either decimal
// or prefixed with 0x. The register is normalised to 0-based internal index:
// Modbus "40001" means holding register #0, "30001" means input register #0,
// "10001" discrete input #0, "00001" coil #0.
func parseAddress(addr string) (funcCode uint8, register uint16, err error) {
	slash := strings.IndexByte(addr, '/')
	if slash < 0 {
		return 0, 0, fmt.Errorf("modbus: address %q missing '/'", addr)
	}
	fcStr := strings.TrimSpace(addr[:slash])
	regStr := strings.TrimSpace(addr[slash+1:])
	if dash := strings.IndexByte(regStr, '-'); dash >= 0 {
		startStr := strings.TrimSpace(regStr[:dash])
		endStr := strings.TrimSpace(regStr[dash+1:])
		if startStr == "" || endStr == "" {
			return 0, 0, fmt.Errorf("modbus: bad register range %q", regStr)
		}
		start, err := parseRegister(startStr)
		if err != nil {
			return 0, 0, err
		}
		end, err := parseRegister(endStr)
		if err != nil {
			return 0, 0, err
		}
		if end < start {
			return 0, 0, fmt.Errorf("modbus: bad register range %q", regStr)
		}
		regStr = startStr
	}

	fc, err := strconv.ParseUint(fcStr, 0, 8)
	if err != nil {
		return 0, 0, fmt.Errorf("modbus: bad func code %q: %w", fcStr, err)
	}
	r, err := parseRegister(regStr)
	if err != nil {
		return 0, 0, err
	}
	if r > 65535 {
		return 0, 0, fmt.Errorf("modbus: register %d out of range", r)
	}
	return uint8(fc), uint16(r), nil
}

func parseRegister(regStr string) (uint64, error) {
	// Parse as decimal – leading-zero strings like "00001" are bank form,
	// not octal. A 5-digit string whose first digit is 0-4 means the
	// public Modbus bank convention (40001/30001/10001/00001); shorter
	// strings are treated as raw 0-based indices.
	r, err := strconv.ParseUint(regStr, 10, 32)
	if err != nil {
		return 0, fmt.Errorf("modbus: bad register %q: %w", regStr, err)
	}
	if len(regStr) == 5 && regStr[0] >= '0' && regStr[0] <= '4' {
		switch regStr[0] {
		case '4':
			r -= 40001
		case '3':
			r -= 30001
		case '1':
			r -= 10001
		case '0':
			r -= 1
		}
	}
	return r, nil
}

// exceptionCodeFromString accepts "0x01", "1", "IllegalFunction", etc.
func exceptionCodeFromString(s string) uint8 {
	if s == "" {
		return 4
	}
	s = strings.TrimSpace(s)
	if n, err := strconv.ParseUint(s, 0, 8); err == nil {
		return uint8(n)
	}
	switch strings.ToLower(s) {
	case "illegalfunction":
		return 1
	case "illegaldataaddress":
		return 2
	case "illegaldatavalue":
		return 3
	case "slavedevicefailure":
		return 4
	}
	return 4
}
