package trace

import (
	"bufio"
	"encoding/json"
	"os"
	"path/filepath"
	"sync"
	"testing"
)

func TestWriterRoundTrip(t *testing.T) {
	dir := t.TempDir()
	path := filepath.Join(dir, "sub", "sim.jsonl")
	w, err := NewWriter(path)
	if err != nil {
		t.Fatalf("NewWriter: %v", err)
	}
	w.Emit(Event{Event: KindStart, Proto: "modbus", Extra: map[string]any{"listen": ":1502"}})
	w.Emit(Event{Event: KindResponse, Address: "0x03/40001", ReturnedValue: 220.0})
	if err := w.Close(); err != nil {
		t.Fatalf("Close: %v", err)
	}

	f, err := os.Open(path)
	if err != nil {
		t.Fatalf("open: %v", err)
	}
	defer f.Close()
	var lines []Event
	scanner := bufio.NewScanner(f)
	for scanner.Scan() {
		var ev Event
		if err := json.Unmarshal(scanner.Bytes(), &ev); err != nil {
			t.Fatalf("unmarshal: %v (line=%s)", err, scanner.Text())
		}
		lines = append(lines, ev)
	}
	if len(lines) != 2 {
		t.Fatalf("expected 2 events, got %d", len(lines))
	}
	if lines[0].Event != KindStart || lines[0].Proto != "modbus" {
		t.Errorf("unexpected event[0]: %+v", lines[0])
	}
	if lines[1].Event != KindResponse || lines[1].Address != "0x03/40001" {
		t.Errorf("unexpected event[1]: %+v", lines[1])
	}
	if lines[0].TS == 0 || lines[0].Src != "sim" {
		t.Errorf("auto-fields not populated: %+v", lines[0])
	}
}

func TestWriterZeroValueIsNoOp(t *testing.T) {
	var w *Writer
	w.Emit(Event{Event: KindResponse}) // must not panic
	if err := w.Close(); err != nil {
		t.Errorf("Close on nil: %v", err)
	}
	empty, _ := NewWriter("")
	empty.Emit(Event{Event: KindResponse})
	_ = empty.Close()
}

func TestWriterConcurrent(t *testing.T) {
	dir := t.TempDir()
	w, err := NewWriter(filepath.Join(dir, "sim.jsonl"))
	if err != nil {
		t.Fatalf("NewWriter: %v", err)
	}
	var wg sync.WaitGroup
	for g := 0; g < 8; g++ {
		wg.Add(1)
		go func(g int) {
			defer wg.Done()
			for i := 0; i < 100; i++ {
				w.Emit(Event{Event: KindResponse, Address: "a"})
			}
		}(g)
	}
	wg.Wait()
	_ = w.Close()
}
