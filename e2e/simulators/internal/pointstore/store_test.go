package pointstore

import (
	"os"
	"path/filepath"
	"sync"
	"testing"
)

const sampleSim = `{
  "schemaVersion": "1",
  "caseID": "TEST-CASE",
  "boardType": "2_3_1_1_1_16_6",
  "protocol": "Modbus",
  "points": [
    {"id": 1, "address": "0x03/40001", "value": 220.0, "jitter": 0.01},
    {"id": 2, "address": "0x03/40002", "value": 110, "jitter": 0},
    {"id": 3, "address": "0x06/40100", "isWrite": true}
  ]
}`

func writeTemp(t *testing.T, body string) string {
	t.Helper()
	dir := t.TempDir()
	f := filepath.Join(dir, "x.sim.json")
	if err := os.WriteFile(f, []byte(body), 0o644); err != nil {
		t.Fatal(err)
	}
	return f
}

func TestLoadAndGet(t *testing.T) {
	path := writeTemp(t, sampleSim)
	s, err := Load(path)
	if err != nil {
		t.Fatal(err)
	}
	if s.Len() != 3 {
		t.Fatalf("len=%d, want 3", s.Len())
	}
	p, ok := s.Get("0x03/40001")
	if !ok || p.Value != 220.0 || p.ID != 1 {
		t.Fatalf("unexpected point: %+v (ok=%v)", p, ok)
	}
	meta := s.Meta()
	if meta.Protocol != "Modbus" || meta.CaseID != "TEST-CASE" {
		t.Fatalf("meta wrong: %+v", meta)
	}
}

func TestReloadAtomic(t *testing.T) {
	path := writeTemp(t, sampleSim)
	s, err := Load(path)
	if err != nil {
		t.Fatal(err)
	}
	if err := s.Reload("does-not-exist"); err == nil {
		t.Fatal("expected error for missing file")
	}
	if s.Len() != 3 {
		t.Fatalf("len should be preserved after failed reload, got %d", s.Len())
	}
}

func TestSetOverridesValue(t *testing.T) {
	path := writeTemp(t, sampleSim)
	s, err := Load(path)
	if err != nil {
		t.Fatal(err)
	}
	s.Set("0x03/40001", 100.5)
	p, _ := s.Get("0x03/40001")
	if p.Value != 100.5 {
		t.Fatalf("override failed: %+v", p)
	}
	s.Set("custom/addr", "new")
	if s.Len() != 4 {
		t.Fatalf("new addr should insert, got len=%d", s.Len())
	}
}

func TestConcurrentGetSet(t *testing.T) {
	path := writeTemp(t, sampleSim)
	s, err := Load(path)
	if err != nil {
		t.Fatal(err)
	}
	var wg sync.WaitGroup
	for i := 0; i < 50; i++ {
		wg.Add(2)
		go func(i int) {
			defer wg.Done()
			for j := 0; j < 500; j++ {
				s.Set("0x03/40001", i*j)
			}
		}(i)
		go func() {
			defer wg.Done()
			for j := 0; j < 500; j++ {
				_, _ = s.Get("0x03/40001")
				_ = s.Snapshot()
			}
		}()
	}
	wg.Wait()
}

func TestMalformedJSON(t *testing.T) {
	path := writeTemp(t, "not json")
	if _, err := Load(path); err == nil {
		t.Fatal("expected parse error")
	}
}
