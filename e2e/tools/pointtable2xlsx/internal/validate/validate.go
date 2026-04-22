// Package validate performs shared and protocol-level sanity checks on a Spec.
// It never mutates the spec. Warnings are informational; errors abort generation.
package validate

import (
	"fmt"
	"regexp"
	"strconv"
	"strings"

	"github.com/xbrother/xboard.v2/e2e/tools/pointtable2xlsx/internal/model"
)

// Report collects warnings and errors from a validation pass.
type Report struct {
	Warnings []string
	Errors   []string
}

func (r *Report) Warn(format string, args ...any) {
	r.Warnings = append(r.Warnings, fmt.Sprintf(format, args...))
}

func (r *Report) Err(format string, args ...any) {
	r.Errors = append(r.Errors, fmt.Sprintf(format, args...))
}

func (r *Report) HasErrors() bool { return len(r.Errors) > 0 }

func (r *Report) String() string {
	var b strings.Builder
	for _, w := range r.Warnings {
		b.WriteString("[WARN] ")
		b.WriteString(w)
		b.WriteString("\n")
	}
	for _, e := range r.Errors {
		b.WriteString("[ERR ] ")
		b.WriteString(e)
		b.WriteString("\n")
	}
	return b.String()
}

// Spec validates a fully-expanded Spec (repeat already applied).
func Spec(spec *model.Spec) *Report {
	r := &Report{}
	if spec.SchemaVersion != model.SchemaVersion {
		r.Err("schemaVersion: expected %q, got %q", model.SchemaVersion, spec.SchemaVersion)
	}
	if spec.Board.BoardType == "" {
		r.Err("board.boardType: must be non-empty")
	}
	if spec.Board.Protocol == "" {
		r.Err("board.protocol: must be non-empty")
	}
	if spec.Meta.CaseID == "" {
		r.Warn("meta.caseID: empty; sim.json / manifest entries will fall back to boardType")
	}
	validateBaseInfo(spec, r)
	validateSpots(spec.Sheets.Read, "sheets.read", spec.Board.Protocol, false, r)
	validateSpots(spec.Sheets.Write, "sheets.write", spec.Board.Protocol, true, r)
	validateCommands(spec, r)
	return r
}

func validateBaseInfo(spec *model.Spec, r *Report) {
	if spec.Setting.BaseInfo == nil {
		if protocolHardRequiresBaseInfo(spec.Board.Protocol) {
			r.Warn("setting.baseInfo: empty; some drivers require protocol/retry_times")
		}
		return
	}
	known := make(map[string]struct{}, len(spec.Meta.BaseInfoKnownKeys))
	for _, k := range spec.Meta.BaseInfoKnownKeys {
		known[k] = struct{}{}
	}
	if len(known) > 0 {
		for k := range spec.Setting.BaseInfo {
			if _, ok := known[k]; !ok {
				r.Warn("setting.baseInfo[%q]: not in meta.baseInfoKnownKeys (soft hint, not blocking)", k)
			}
		}
	}
}

func protocolHardRequiresBaseInfo(proto string) bool {
	switch strings.ToLower(proto) {
	case "lecs":
		return true
	}
	return false
}

var stateValueRe = regexp.MustCompile(`^-?\d+$`)

func validateSpots(spots []model.Spot, path, protocol string, isWrite bool, r *Report) {
	seen := make(map[int]int)
	for i, spot := range spots {
		p := fmt.Sprintf("%s[%d]", path, i)
		id := int(spot.ID)
		if id < 1 {
			r.Err("%s.id: must be >= 1 (xboard validateSpotInfo rejects id<1)", p)
		}
		if prev, ok := seen[id]; ok {
			r.Err("%s.id: duplicate with %s[%d]", p, path, prev)
		} else {
			seen[id] = i
		}
		if !spot.IsShow {
			r.Warn("%s.isShow=false: row will be rendered but xboard will silently drop it; tag the spec with `negative` if intentional", p)
		}
		switch spot.DataType {
		case "int", "float", "string", "":
		default:
			r.Warn("%s.dataType=%q: xboard falls back to string", p, spot.DataType)
		}
		if spot.BitPlace != nil {
			if int(spot.BitPlace.Offset) < 0 {
				r.Err("%s.bitPlace.offset: must be >= 0", p)
			}
			if int(spot.BitPlace.Length) < 0 {
				r.Err("%s.bitPlace.length: must be >= 0", p)
			}
		}
		for j, e := range spot.StateMap {
			if !stateValueRe.MatchString(e.Value) {
				r.Err("%s.stateMap[%d].value=%q: must be a valid integer string", p, j, e.Value)
			}
		}
		validateSpotProtocol(spot, p, protocol, isWrite, r)
	}
}

func validateSpotProtocol(spot model.Spot, path, protocol string, isWrite bool, r *Report) {
	switch strings.ToLower(protocol) {
	case "modbus", "modbustcp", "modbusrtu":
		if spot.Modbus == nil {
			r.Err("%s.modbus: missing for protocol=%s", path, protocol)
			return
		}
		if spot.Modbus.FuncCode == "" {
			r.Err("%s.modbus.funcCode: empty", path)
		}
		if spot.Modbus.Register == nil || spot.Modbus.Register.Render() == "" {
			r.Err("%s.modbus.register: empty", path)
		}
	case "snmp", "snmpv2c", "snmpv3":
		if spot.Snmp == nil {
			r.Err("%s.snmp: missing for protocol=%s", path, protocol)
			return
		}
		if spot.Snmp.OID == "" {
			r.Err("%s.snmp.oid: empty", path)
		}
	case "lecs":
		if spot.Lecs == nil {
			r.Err("%s.lecs: missing for protocol=%s", path, protocol)
			return
		}
		if spot.Lecs.CID1 == "" || spot.Lecs.CID2 == "" {
			r.Err("%s.lecs.cid1/cid2: empty", path)
		}
		if isWrite {
			if spot.Lecs.ByteLength == nil || spot.Lecs.ByteLength.Render() == "" {
				r.Err("%s.lecs.byteLength: empty for write point", path)
			}
		}
	case "universe":
		if spot.Universe == nil {
			r.Err("%s.universe: missing for protocol=%s", path, protocol)
			return
		}
		if spot.Universe.CommandID == "" {
			r.Err("%s.universe.commandID: empty", path)
		}
		if isWrite && !strings.HasPrefix(spot.Universe.CommandID, "X") {
			r.Err("%s.universe.commandID=%q: write-point command id MUST start with 'X' (xboard universe_command.cpp:21)", path, spot.Universe.CommandID)
		}
	case "santak":
		if spot.Santak == nil {
			r.Err("%s.santak: missing for protocol=%s", path, protocol)
			return
		}
		if spot.Santak.CommandID == "" {
			r.Err("%s.santak.commandID: empty", path)
		}
		if _, err := strconv.Atoi(fmt.Sprintf("%d", spot.Santak.TestPointCode)); err != nil {
			r.Err("%s.santak.testPointCode: invalid", path)
		}
	default:
		r.Warn("%s: protocol %q uses generic renderer (no protocol-specific validation)", path, protocol)
	}
}

func validateCommands(spec *model.Spec, r *Report) {
	switch strings.ToLower(spec.Board.Protocol) {
	case "universe":
		if len(spec.Sheets.Command) == 0 {
			r.Err("sheets.command: universe protocol requires at least one command entry")
			return
		}
		referenced := collectUniverseRefs(spec)
		defined := make(map[string]struct{})
		for i, c := range spec.Sheets.Command {
			path := fmt.Sprintf("sheets.command[%d]", i)
			if c.ID == "" {
				r.Err("%s.id: empty", path)
				continue
			}
			defined[c.ID] = struct{}{}
			if c.Universe == nil {
				r.Err("%s.universe: missing for universe protocol", path)
				continue
			}
			if len(c.Universe.Flows) == 0 {
				r.Err("%s.universe.flows: must have at least one flow", path)
			}
		}
		for ref := range referenced {
			if _, ok := defined[ref]; !ok {
				r.Err("spot references unknown universe commandID=%q", ref)
			}
		}
	case "santak":
		if len(spec.Sheets.Command) == 0 {
			r.Err("sheets.command: santak protocol requires at least one command entry")
			return
		}
		defined := make(map[string]struct{})
		for i, c := range spec.Sheets.Command {
			path := fmt.Sprintf("sheets.command[%d]", i)
			if c.ID == "" {
				r.Err("%s.id: empty", path)
				continue
			}
			defined[c.ID] = struct{}{}
			if c.Santak == nil {
				r.Err("%s.santak: missing for santak protocol", path)
				continue
			}
			if c.Santak.Template == "" {
				r.Err("%s.santak.template: empty (xboard cmdArgs[3]); row will be silently dropped", path)
			}
			if c.Santak.ResponseHead == "" {
				r.Err("%s.santak.responseHead: empty (xboard cmdArgs[2])", path)
			}
			if c.Santak.ResponseTail == "" {
				r.Err("%s.santak.responseTail: empty (xboard cmdArgs[4])", path)
			}
		}
		for i, spot := range spec.Sheets.Read {
			if spot.Santak == nil {
				continue
			}
			if _, ok := defined[spot.Santak.CommandID]; !ok {
				r.Err("sheets.read[%d].santak.commandID=%q: not defined in sheets.command", i, spot.Santak.CommandID)
			}
		}
	case "modbus", "modbustcp", "modbusrtu":
		for i, c := range spec.Sheets.Command {
			path := fmt.Sprintf("sheets.command[%d]", i)
			if c.Modbus == nil {
				r.Err("%s.modbus: missing for modbus protocol", path)
				continue
			}
			if c.Modbus.FuncCode == "" || c.Modbus.StartReg == "" || c.Modbus.EndReg == "" {
				r.Err("%s.modbus: funcCode/startReg/endReg must all be non-empty", path)
			}
		}
	case "snmp", "snmpv2c", "snmpv3", "lecs":
		if len(spec.Sheets.Command) > 0 {
			r.Warn("sheets.command: protocol %s does not consume a command sheet; entries will be written but ignored by xboard", spec.Board.Protocol)
		}
	}
}

func collectUniverseRefs(spec *model.Spec) map[string]struct{} {
	out := map[string]struct{}{}
	for _, spot := range spec.Sheets.Read {
		if spot.Universe != nil && spot.Universe.CommandID != "" {
			out[spot.Universe.CommandID] = struct{}{}
		}
	}
	for _, spot := range spec.Sheets.Write {
		if spot.Universe != nil && spot.Universe.CommandID != "" {
			out[spot.Universe.CommandID] = struct{}{}
		}
	}
	return out
}
