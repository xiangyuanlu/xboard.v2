// Package model defines the unified event schema shared by every collector
// and every engine layer. Keeping one shape means engine code never has to
// branch on "where did this come from" — the source field is enough.
package model

import (
	"encoding/json"
	"fmt"
)

// Source enumerates the five trace producers the assertion engine knows
// about. Keep these stable: they appear as strings in xboard.jsonl and
// summary reports.
type Source string

const (
	SrcSim           Source = "sim"
	SrcIntent        Source = "intent"
	SrcHTTPValue     Source = "http-value"
	SrcHTTPCollect   Source = "http-collect"
	SrcMQTT          Source = "mqtt"
	SrcNATS          Source = "nats"
)

// XboardChannels returns the four xboard-side output channels the engine
// cross-checks in L5 parity.
func XboardChannels() []Source {
	return []Source{SrcHTTPValue, SrcHTTPCollect, SrcMQTT, SrcNATS}
}

// Event is the universal observation. Most fields are optional; the engine
// interprets absence as "not applicable to this Source".
//
// Timestamps: TS is the wall-clock time the event was observed (float
// seconds with ms fraction). XBTsMs is xboard's own timestamp as reported
// on the wire, used for detecting clock skew.
type Event struct {
	TS     float64 `json:"ts"`
	Src    Source  `json:"src"`
	Event  string  `json:"event,omitempty"`
	RID    string  `json:"rid,omitempty"`
	Value  any     `json:"value,omitempty"`

	// NewValue / ReturnedValue are sim-side shapes (trace.Event in
	// e2e/simulators/internal/trace). We mirror them here so ReadJSONL
	// can ingest the sim trace without a translation layer. Engine code
	// should prefer EffectiveValue() over touching these directly.
	NewValue      any `json:"newValue,omitempty"`
	ReturnedValue any `json:"returnedValue,omitempty"`

	// Quality / status bits as emitted by xboard north payloads.
	Quality *int `json:"quality,omitempty"`
	Status  *int `json:"status,omitempty"`

	// xboard's self-reported timestamps (ms). May differ from TS by MQTT
	// broker delay + asserter receive latency.
	XBTsMs      int64 `json:"xbTsMs,omitempty"`
	XBCollectMs int64 `json:"xbCollectMs,omitempty"`

	// Addressing helpers for sim-side events.
	Address string `json:"address,omitempty"`
	Proto   string `json:"proto,omitempty"`

	// Fault observation (sim-side).
	FaultApplied string         `json:"faultApplied,omitempty"`
	FaultProfile map[string]any `json:"faultProfile,omitempty"`

	// Free-form context.
	Topic  string         `json:"topic,omitempty"`
	Reason string         `json:"reason,omitempty"`
	Extra  map[string]any `json:"extra,omitempty"`
}

// Encode marshals e to a single JSONL line (no trailing newline — callers
// add it so we don't have to allocate twice).
func (e Event) Encode() ([]byte, error) {
	return json.Marshal(e)
}

// DecodeEvent parses one JSONL record.
func DecodeEvent(line []byte) (Event, error) {
	var e Event
	if err := json.Unmarshal(line, &e); err != nil {
		return Event{}, fmt.Errorf("decode event: %w", err)
	}
	return e, nil
}

// EffectiveValue returns the single "what was the value on this event"
// scalar, consolidating the three producers into one surface:
//
//   - intent / xboard channels populate Value
//   - sim KindPointChanged populates NewValue
//   - sim KindResponse populates ReturnedValue (what sim actually put on
//     the wire — may differ from NewValue when sim itself has a bug)
//
// Preference order matches how the engine reconciles: Value wins
// (explicit, unambiguous), then ReturnedValue (what xboard received),
// then NewValue (authoritative ground truth from the store).
func (e Event) EffectiveValue() any {
	if e.Value != nil {
		return e.Value
	}
	if e.ReturnedValue != nil {
		return e.ReturnedValue
	}
	return e.NewValue
}

// ValueAsString normalises Value to a string — engines and reports
// routinely need to print or compare values; this avoids each caller
// repeating the type-switch.
func (e Event) ValueAsString() string {
	v := e.EffectiveValue()
	if v == nil {
		return ""
	}
	switch x := v.(type) {
	case string:
		return x
	case float64:
		return fmt.Sprintf("%g", x)
	case int:
		return fmt.Sprintf("%d", x)
	case int64:
		return fmt.Sprintf("%d", x)
	case bool:
		if x {
			return "true"
		}
		return "false"
	}
	return fmt.Sprintf("%v", v)
}
