package model

import (
	"encoding/json"
	"testing"
)

func TestBoolToCell(t *testing.T) {
	if BoolToCell(true) != "1" {
		t.Fatalf("true should be 1, got %q", BoolToCell(true))
	}
	if BoolToCell(false) != "0" {
		t.Fatalf("false should be 0, got %q", BoolToCell(false))
	}
}

func TestBitPlaceRender(t *testing.T) {
	cases := []struct {
		name string
		bp   *BitPlace
		want string
	}{
		{"nil", nil, ""},
		{"offset only", &BitPlace{Offset: 0, Length: 1}, "0"},
		{"range", &BitPlace{Offset: 0, Length: 4}, "0-3"},
		{"range offset>0", &BitPlace{Offset: 5, Length: 3}, "5-7"},
	}
	for _, c := range cases {
		if got := c.bp.Render(); got != c.want {
			t.Errorf("%s: want %q, got %q", c.name, c.want, got)
		}
	}
}

func TestRenderStateMap(t *testing.T) {
	in := []StateMapEntry{{Value: "0", Label: "Off"}, {Value: "1", Label: "On"}}
	if got := RenderStateMap(in); got != "0=Off;1=On" {
		t.Fatalf("got %q", got)
	}
	if got := RenderStateMap(nil); got != "" {
		t.Fatalf("empty stateMap should render empty, got %q", got)
	}
}

func TestRegisterRangeUnmarshal(t *testing.T) {
	var r RegisterRange
	if err := json.Unmarshal([]byte(`"40001-40010"`), &r); err != nil {
		t.Fatalf("string unmarshal: %v", err)
	}
	if r.Render() != "40001-40010" {
		t.Fatalf("raw string path: got %q", r.Render())
	}

	var r2 RegisterRange
	if err := json.Unmarshal([]byte(`{"start": 40001, "end": 40005}`), &r2); err != nil {
		t.Fatalf("object unmarshal: %v", err)
	}
	if r2.Render() != "40001-40005" {
		t.Fatalf("object path: got %q", r2.Render())
	}

	var r3 RegisterRange
	if err := json.Unmarshal([]byte(`{"start": 40001}`), &r3); err != nil {
		t.Fatalf("object unmarshal (no end): %v", err)
	}
	if r3.Render() != "40001" {
		t.Fatalf("single register: got %q", r3.Render())
	}
}

func TestByteLengthUnmarshal(t *testing.T) {
	var b ByteLength
	if err := json.Unmarshal([]byte(`"2"`), &b); err != nil {
		t.Fatalf("%v", err)
	}
	if b.Render() != "2" {
		t.Fatalf("got %q", b.Render())
	}
	var b2 ByteLength
	if err := json.Unmarshal([]byte(`{"offset": 1, "size": 4}`), &b2); err != nil {
		t.Fatalf("%v", err)
	}
	if b2.Render() != "1-4" {
		t.Fatalf("got %q", b2.Render())
	}
}

func TestUniverseOffsetUnmarshal(t *testing.T) {
	var o UniverseOffset
	if err := json.Unmarshal([]byte(`5`), &o); err != nil {
		t.Fatalf("int path: %v", err)
	}
	if o.Render() != "5" {
		t.Fatalf("int path: got %q", o.Render())
	}
	var o2 UniverseOffset
	if err := json.Unmarshal([]byte(`"fieldName"`), &o2); err != nil {
		t.Fatalf("string path: %v", err)
	}
	if o2.Render() != "fieldName" {
		t.Fatalf("string path: got %q", o2.Render())
	}
}
