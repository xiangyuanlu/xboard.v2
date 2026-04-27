// Package model defines the JSON spec that pointtable2xlsx consumes.
// It mirrors the contract documented in e2e/点表-json-schema.md.
package model

import (
	"encoding/json"
	"fmt"
)

const SchemaVersion = "1"

// FlexInt accepts either a JSON integer or a numeric string. Used for integer
// fields that repeat-expansion may fill in as string placeholders (e.g.
// "id": "${i}" → "1" after interpolation → still needs to unmarshal into int).
type FlexInt int

func (f *FlexInt) UnmarshalJSON(data []byte) error {
	if len(data) == 0 || string(data) == "null" {
		return nil
	}
	var n int
	if err := json.Unmarshal(data, &n); err == nil {
		*f = FlexInt(n)
		return nil
	}
	var s string
	if err := json.Unmarshal(data, &s); err != nil {
		return fmt.Errorf("expected integer or numeric string: %w", err)
	}
	if s == "" {
		*f = 0
		return nil
	}
	var n2 int
	if _, err := fmt.Sscanf(s, "%d", &n2); err != nil {
		return fmt.Errorf("expected numeric string, got %q: %w", s, err)
	}
	*f = FlexInt(n2)
	return nil
}

func (f FlexInt) MarshalJSON() ([]byte, error) {
	return json.Marshal(int(f))
}

// Int returns the underlying int value.
func (f FlexInt) Int() int { return int(f) }

type Spec struct {
	SchemaVersion string     `json:"schemaVersion"`
	Meta          Meta       `json:"meta"`
	Board         Board      `json:"board"`
	Setting       Setting    `json:"setting"`
	Sheets        Sheets     `json:"sheets"`
	Repeat        *Repeat    `json:"repeat,omitempty"`
	Simulator     *Simulator `json:"simulator,omitempty"`
}

type Meta struct {
	CaseID            string   `json:"caseID"`
	Description       string   `json:"description"`
	Owner             string   `json:"owner"`
	Tags              []string `json:"tags"`
	BaseInfoKnownKeys []string `json:"baseInfoKnownKeys"`
}

type Board struct {
	BoardType string `json:"boardType"`
	Protocol  string `json:"protocol"`
	Language  string `json:"language"`
}

type Setting struct {
	BaseInfo map[string]string `json:"baseInfo"`
}

type Sheets struct {
	Read       []Spot    `json:"read"`
	Write      []Spot    `json:"write"`
	ReadSoe    []Spot    `json:"readSoe"`
	Command    []Command `json:"command"`
	CommandSoe []Command `json:"commandSoe"`
}

type Spot struct {
	ID            FlexInt         `json:"id"`
	StandardID    string          `json:"standardID"`
	StandardName  string          `json:"standardName"`
	DataType      string          `json:"dataType"`
	SpotType      string          `json:"spotType"`
	IsShow        bool            `json:"isShow"`
	Unit          string          `json:"unit"`
	Priority      FlexInt         `json:"priority"`
	ParseFunc     string          `json:"parseFunc"`
	Transform     *float64        `json:"transform,omitempty"`
	TransformFunc string          `json:"transformFunc"`
	BitPlace      *BitPlace       `json:"bitPlace"`
	StateMap      []StateMapEntry `json:"stateMap"`
	Sim           *Sim            `json:"sim,omitempty"`

	Modbus   *ModbusSpot   `json:"modbus,omitempty"`
	Snmp     *SnmpSpot     `json:"snmp,omitempty"`
	Lecs     *LecsSpot     `json:"lecs,omitempty"`
	Universe *UniverseSpot `json:"universe,omitempty"`
	Santak   *SantakSpot   `json:"santak,omitempty"`
}

type BitPlace struct {
	Offset FlexInt `json:"offset"`
	Length FlexInt `json:"length"`
}

// Render returns the xboard bit-place string form, e.g. "0-3".
// Length <= 1 renders as a single offset.
func (b *BitPlace) Render() string {
	if b == nil {
		return ""
	}
	if b.Length.Int() <= 1 {
		return fmt.Sprintf("%d", b.Offset.Int())
	}
	return fmt.Sprintf("%d-%d", b.Offset.Int(), b.Offset.Int()+b.Length.Int()-1)
}

type StateMapEntry struct {
	Value string `json:"value"`
	Label string `json:"label"`
}

// RenderStateMap joins state map entries into xboard "v=label;..." form.
func RenderStateMap(entries []StateMapEntry) string {
	if len(entries) == 0 {
		return ""
	}
	out := ""
	for i, e := range entries {
		if i > 0 {
			out += ";"
		}
		out += e.Value + "=" + e.Label
	}
	return out
}

type Sim struct {
	Value  any     `json:"value"`
	Jitter float64 `json:"jitter"`
	// ScanIntervalMs overrides the board-level scan interval for this
	// specific spot. Omit/zero means "inherit board default". The E2E
	// asserter uses it to size convergence_window for per-point assertions.
	ScanIntervalMs int `json:"scanIntervalMs,omitempty"`
}

// ModbusSpot describes a Modbus-specific spot. Register accepts
// either a raw string ("40001" or "40001-40010") or a typed object
// {"start": 40001, "end": 40010}.
type ModbusSpot struct {
	FuncCode string           `json:"funcCode"`
	Register *RegisterRange   `json:"register"`
}

type RegisterRange struct {
	Raw   string
	Start *int
	End   *int
}

func (r *RegisterRange) UnmarshalJSON(data []byte) error {
	if len(data) == 0 || string(data) == "null" {
		return nil
	}
	var s string
	if err := json.Unmarshal(data, &s); err == nil {
		r.Raw = s
		return nil
	}
	var obj struct {
		Start *int `json:"start"`
		End   *int `json:"end"`
	}
	if err := json.Unmarshal(data, &obj); err != nil {
		return fmt.Errorf("modbus.register: expected string or {start,end} object: %w", err)
	}
	r.Start = obj.Start
	r.End = obj.End
	return nil
}

func (r *RegisterRange) MarshalJSON() ([]byte, error) {
	if r == nil {
		return []byte("null"), nil
	}
	if r.Raw != "" {
		return json.Marshal(r.Raw)
	}
	return json.Marshal(struct {
		Start *int `json:"start,omitempty"`
		End   *int `json:"end,omitempty"`
	}{r.Start, r.End})
}

// Render returns xboard cell form: "40001" or "40001-40010".
func (r *RegisterRange) Render() string {
	if r == nil {
		return ""
	}
	if r.Raw != "" {
		return r.Raw
	}
	if r.Start == nil {
		return ""
	}
	if r.End == nil || *r.End == *r.Start {
		return fmt.Sprintf("%d", *r.Start)
	}
	return fmt.Sprintf("%d-%d", *r.Start, *r.End)
}

type SnmpSpot struct {
	OID  string `json:"oid"`
	Flag string `json:"flag"`
}

type LecsSpot struct {
	CID1       string       `json:"cid1"`
	CID2       string       `json:"cid2"`
	CmdInfo    string       `json:"cmdInfo"`
	ByteLength *ByteLength  `json:"byteLength"`
}

type ByteLength struct {
	Raw    string
	Offset *int
	Size   *int
}

func (b *ByteLength) UnmarshalJSON(data []byte) error {
	if len(data) == 0 || string(data) == "null" {
		return nil
	}
	var s string
	if err := json.Unmarshal(data, &s); err == nil {
		b.Raw = s
		return nil
	}
	var obj struct {
		Offset *int `json:"offset"`
		Size   *int `json:"size"`
	}
	if err := json.Unmarshal(data, &obj); err != nil {
		return fmt.Errorf("byteLength: expected string or {offset,size}: %w", err)
	}
	b.Offset = obj.Offset
	b.Size = obj.Size
	return nil
}

func (b *ByteLength) MarshalJSON() ([]byte, error) {
	if b == nil {
		return []byte("null"), nil
	}
	if b.Raw != "" {
		return json.Marshal(b.Raw)
	}
	return json.Marshal(struct {
		Offset *int `json:"offset,omitempty"`
		Size   *int `json:"size,omitempty"`
	}{b.Offset, b.Size})
}

// Render produces xboard cell form.
func (b *ByteLength) Render() string {
	if b == nil {
		return ""
	}
	if b.Raw != "" {
		return b.Raw
	}
	if b.Size == nil {
		return ""
	}
	if b.Offset == nil {
		return fmt.Sprintf("%d", *b.Size)
	}
	return fmt.Sprintf("%d-%d", *b.Offset, *b.Size)
}

type UniverseSpot struct {
	CommandID  string          `json:"commandID"`
	Offset     *UniverseOffset `json:"offset"`
	ByteLength FlexInt         `json:"byteLength"`
}

// UniverseOffset accepts integer (fixed offset) or string (field name).
type UniverseOffset struct {
	Raw    string
	IntVal *int
}

func (u *UniverseOffset) UnmarshalJSON(data []byte) error {
	if len(data) == 0 || string(data) == "null" {
		return nil
	}
	var n int
	if err := json.Unmarshal(data, &n); err == nil {
		u.IntVal = &n
		return nil
	}
	var s string
	if err := json.Unmarshal(data, &s); err != nil {
		return fmt.Errorf("universe.offset: expected integer or string: %w", err)
	}
	u.Raw = s
	return nil
}

func (u *UniverseOffset) MarshalJSON() ([]byte, error) {
	if u == nil {
		return []byte("null"), nil
	}
	if u.IntVal != nil {
		return json.Marshal(*u.IntVal)
	}
	return json.Marshal(u.Raw)
}

func (u *UniverseOffset) Render() string {
	if u == nil {
		return ""
	}
	if u.IntVal != nil {
		return fmt.Sprintf("%d", *u.IntVal)
	}
	return u.Raw
}

type SantakSpot struct {
	CommandID     string  `json:"commandID"`
	TestPointCode FlexInt `json:"testPointCode"`
}

type Command struct {
	ID          string           `json:"id"`
	Description string           `json:"description"`
	Modbus      *ModbusCommand   `json:"modbus,omitempty"`
	Universe    *UniverseCommand `json:"universe,omitempty"`
	Santak      *SantakCommand   `json:"santak,omitempty"`
}

type ModbusCommand struct {
	FuncCode string `json:"funcCode"`
	StartReg string `json:"startReg"`
	EndReg   string `json:"endReg"`
}

type UniverseCommand struct {
	Flows []UniverseFlow `json:"flows"`
}

type UniverseFlow struct {
	FlowID string `json:"flowID"`
	NodeID string `json:"nodeID"`
	Params string `json:"params"`
}

type SantakCommand struct {
	Label        string `json:"label"`
	Template     string `json:"template"`
	ResponseHead string `json:"responseHead"`
	ResponseTail string `json:"responseTail"`
}

type Repeat struct {
	Read    []RepeatBlock `json:"read"`
	Write   []RepeatBlock `json:"write"`
	Command []RepeatBlock `json:"command"`
}

type RepeatBlock struct {
	Count    int                    `json:"count"`
	Vars     map[string]RepeatVar   `json:"vars"`
	Template map[string]any         `json:"template"`
}

type RepeatVar struct {
	From int `json:"from"`
	Step int `json:"step"`
}

type Simulator struct {
	Defaults  map[string]any `json:"defaults"`
	Overrides []SimOverride  `json:"overrides"`
}

type SimOverride struct {
	Address string  `json:"address"`
	Value   any     `json:"value"`
	Jitter  float64 `json:"jitter"`
}

// Boolean helper: xboard isShow cell is always "1" or "0".
func BoolToCell(b bool) string {
	if b {
		return "1"
	}
	return "0"
}

// TransformOrDefault renders Transform with default 1 when unset.
func TransformOrDefault(t *float64) string {
	v := 1.0
	if t != nil {
		v = *t
	}
	return formatFloat(v)
}

func formatFloat(v float64) string {
	// render with up to 6 decimals, trim trailing zeros
	s := fmt.Sprintf("%g", v)
	return s
}
