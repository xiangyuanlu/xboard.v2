package control

import (
	"bytes"
	"encoding/json"
	"io"
	"net/http"
	"net/http/httptest"
	"os"
	"path/filepath"
	"strings"
	"testing"

	"github.com/xbrother/xboard.v2/e2e/simulators/internal/fault"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/pointstore"
)

func mustWriteSim(t *testing.T, body string) string {
	t.Helper()
	dir := t.TempDir()
	f := filepath.Join(dir, "x.sim.json")
	if err := os.WriteFile(f, []byte(body), 0o644); err != nil {
		t.Fatal(err)
	}
	return f
}

const sampleSim = `{
  "schemaVersion": "1",
  "caseID": "X",
  "boardType": "t",
  "protocol": "Modbus",
  "points": [
    {"id": 1, "address": "0x03/40001", "value": 220.0},
    {"id": 2, "address": "0x03/40002", "value": 110}
  ]
}`

func newTestServer(t *testing.T) (*httptest.Server, *Server) {
	simPath := mustWriteSim(t, sampleSim)
	store, err := pointstore.Load(simPath)
	if err != nil {
		t.Fatal(err)
	}
	fp := fault.NewProfile()
	srv := New(store, fp, simPath, Options{PluginName: "test"})
	ts := httptest.NewServer(srv.Router)
	t.Cleanup(ts.Close)
	return ts, srv
}

func jsonGet(t *testing.T, ts *httptest.Server, path string, out any) {
	t.Helper()
	resp, err := http.Get(ts.URL + path)
	if err != nil {
		t.Fatal(err)
	}
	defer resp.Body.Close()
	if resp.StatusCode != http.StatusOK {
		b, _ := io.ReadAll(resp.Body)
		t.Fatalf("GET %s -> %d: %s", path, resp.StatusCode, string(b))
	}
	if err := json.NewDecoder(resp.Body).Decode(out); err != nil {
		t.Fatal(err)
	}
}

func jsonSend(t *testing.T, ts *httptest.Server, method, path string, body any, want int) []byte {
	t.Helper()
	var br io.Reader
	if body != nil {
		raw, _ := json.Marshal(body)
		br = bytes.NewReader(raw)
	}
	req, err := http.NewRequest(method, ts.URL+path, br)
	if err != nil {
		t.Fatal(err)
	}
	req.Header.Set("Content-Type", "application/json")
	resp, err := http.DefaultClient.Do(req)
	if err != nil {
		t.Fatal(err)
	}
	defer resp.Body.Close()
	raw, _ := io.ReadAll(resp.Body)
	if resp.StatusCode != want {
		t.Fatalf("%s %s -> %d (want %d): %s", method, path, resp.StatusCode, want, string(raw))
	}
	return raw
}

func TestHealthAndStatus(t *testing.T) {
	ts, _ := newTestServer(t)
	var health map[string]any
	resp, err := http.Get(ts.URL + "/v1/health")
	if err != nil {
		t.Fatal(err)
	}
	defer resp.Body.Close()
	if resp.StatusCode != http.StatusServiceUnavailable {
		b, _ := io.ReadAll(resp.Body)
		t.Fatalf("GET /v1/health -> %d: %s", resp.StatusCode, string(b))
	}
	if err := json.NewDecoder(resp.Body).Decode(&health); err != nil {
		t.Fatal(err)
	}
	if health["ok"] != false || health["ready"] != false {
		t.Fatalf("bad unready health: %+v", health)
	}

	_, srv := newTestServer(t)
	srv.MarkProtocolReady()
	ts = httptest.NewServer(srv.Router)
	defer ts.Close()
	jsonGet(t, ts, "/v1/health", &health)
	if health["ok"] != true || health["plugin"] != "test" {
		t.Fatalf("bad health: %+v", health)
	}
	var status statusResponse
	jsonGet(t, ts, "/v1/status", &status)
	if status.PointCount != 2 {
		t.Fatalf("point count: %d", status.PointCount)
	}
	if !status.Ready {
		t.Fatalf("status should report ready: %+v", status)
	}
}

func TestInjectAndRevert(t *testing.T) {
	ts, srv := newTestServer(t)
	jsonSend(t, ts, http.MethodPost, "/v1/inject",
		map[string]any{"delay_ms": 50, "error_rate": 30}, http.StatusOK)
	s := srv.Fault.Snapshot()
	if s.DelayMS != 50 || s.ErrorRate != 3000 {
		t.Fatalf("not applied: %+v", s)
	}
	jsonSend(t, ts, http.MethodPost, "/v1/inject/revert", nil, http.StatusOK)
	if srv.Fault.Snapshot() != (fault.Spec{}) {
		t.Fatal("revert did not clear profile")
	}
}

func TestPointsCRUD(t *testing.T) {
	ts, srv := newTestServer(t)

	var all map[string]any
	jsonGet(t, ts, "/v1/points", &all)
	if pts, _ := all["points"].([]any); len(pts) != 2 {
		t.Fatalf("point list: %+v", all)
	}

	var p pointstore.Point
	jsonGet(t, ts, "/v1/points/0x03/40001", &p)
	if p.Address != "0x03/40001" {
		t.Fatalf("got: %+v", p)
	}

	jsonSend(t, ts, http.MethodPut, "/v1/points/0x03/40001",
		map[string]any{"value": 999.5}, http.StatusOK)
	if got, _ := srv.Points.Get("0x03/40001"); got.Value != 999.5 {
		t.Fatalf("put did not persist: %+v", got)
	}
}

func TestReload(t *testing.T) {
	ts, srv := newTestServer(t)
	// overwrite sim.json on disk with a different point set
	if err := os.WriteFile(srv.simJSON, []byte(`{
      "schemaVersion":"1","caseID":"X","boardType":"t","protocol":"Modbus",
      "points":[{"id":1,"address":"NEW/1","value":1}]
    }`), 0o644); err != nil {
		t.Fatal(err)
	}
	jsonSend(t, ts, http.MethodPost, "/v1/points/reload", nil, http.StatusOK)
	if srv.Points.Len() != 1 {
		t.Fatalf("reload did not take: len=%d", srv.Points.Len())
	}
}

func TestPutPointTriggersSyncer(t *testing.T) {
	ts, srv := newTestServer(t)
	srv.MarkProtocolReady()
	var called int
	srv.SetPointSyncer(func() error {
		called++
		return nil
	})

	jsonSend(t, ts, http.MethodPut, "/v1/points/0x03/40001",
		map[string]any{"value": 42}, http.StatusOK)
	if called != 1 {
		t.Fatalf("point syncer called %d times, want 1", called)
	}
}

func TestReloadTriggersSyncer(t *testing.T) {
	ts, srv := newTestServer(t)
	srv.MarkProtocolReady()
	var called int
	srv.SetPointSyncer(func() error {
		called++
		return nil
	})

	if err := os.WriteFile(srv.simJSON, []byte(`{
      "schemaVersion":"1","caseID":"X","boardType":"t","protocol":"Modbus",
      "points":[{"id":1,"address":"NEW/1","value":1}]
    }`), 0o644); err != nil {
		t.Fatal(err)
	}
	jsonSend(t, ts, http.MethodPost, "/v1/points/reload", nil, http.StatusOK)
	if called != 1 {
		t.Fatalf("point syncer called %d times, want 1", called)
	}
}

func TestPutPointSyncerErrorReturns500(t *testing.T) {
	ts, srv := newTestServer(t)
	srv.MarkProtocolReady()
	srv.SetPointSyncer(func() error { return os.ErrInvalid })

	body := strings.NewReader(`{"value":1}`)
	req, err := http.NewRequest(http.MethodPut, ts.URL+"/v1/points/0x03/40001", body)
	if err != nil {
		t.Fatal(err)
	}
	req.Header.Set("Content-Type", "application/json")
	resp, err := http.DefaultClient.Do(req)
	if err != nil {
		t.Fatal(err)
	}
	defer resp.Body.Close()
	if resp.StatusCode != http.StatusInternalServerError {
		raw, _ := io.ReadAll(resp.Body)
		t.Fatalf("PUT /v1/points/* -> %d: %s", resp.StatusCode, string(raw))
	}
}

func TestShutdownCallsHook(t *testing.T) {
	simPath := mustWriteSim(t, sampleSim)
	store, _ := pointstore.Load(simPath)
	fp := fault.NewProfile()
	called := make(chan struct{}, 1)
	srv := New(store, fp, simPath, Options{
		PluginName: "test",
		Shutdown:   func() { called <- struct{}{} },
	})
	ts := httptest.NewServer(srv.Router)
	defer ts.Close()

	jsonSend(t, ts, http.MethodPost, "/v1/shutdown", nil, http.StatusAccepted)
	<-called
}
