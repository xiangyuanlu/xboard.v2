package lecs

import (
	"context"
	"fmt"
	"io"
	"log/slog"
	"net"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"

	"github.com/xbrother/xboard.v2/e2e/simulators/internal/fault"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/plugin"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/pointstore"
)

// simJSON seeds three points under CID1=0x40/CID2=0x42 (a representative
// LECS read command) plus one under a different tuple to make sure the
// simulator doesn't leak across commands.
const simJSON = `{
  "schemaVersion": "1",
  "caseID": "T",
  "boardType": "t",
  "protocol": "Lecs",
  "points": [
    {"id": 1, "address": "40/42/01", "value": 100},
    {"id": 2, "address": "40/42/02", "value": 200},
    {"id": 3, "address": "40/42/03", "value": 50000},
    {"id": 4, "address": "41/42/01", "value": 7}
  ]
}`

func freeTCP(t *testing.T) int {
	t.Helper()
	ln, err := net.Listen("tcp", "127.0.0.1:0")
	if err != nil {
		t.Fatal(err)
	}
	defer ln.Close()
	return ln.Addr().(*net.TCPAddr).Port
}

func startLECS(t *testing.T) (plugin.Runtime, context.CancelFunc, int, Config) {
	t.Helper()
	dir := t.TempDir()
	simPath := filepath.Join(dir, "x.sim.json")
	if err := os.WriteFile(simPath, []byte(simJSON), 0o644); err != nil {
		t.Fatal(err)
	}
	store, err := pointstore.Load(simPath)
	if err != nil {
		t.Fatal(err)
	}
	port := freeTCP(t)
	cfg := Config{
		Transport:     "tcp",
		ListenAddr:    fmt.Sprintf("127.0.0.1:%d", port),
		Version:       0x21,
		Address:       0x01,
		PointBytes:    2,
		ReadTimeoutMS: 200,
	}
	p := &lecsPlugin{cfg: cfg}
	logger := slog.New(slog.NewTextHandler(os.Stderr, &slog.HandlerOptions{Level: slog.LevelWarn}))
	rt := plugin.Runtime{
		Points: store,
		Fault:  fault.NewProfile(),
		Logger: logger,
	}
	ctx, cancel := context.WithCancel(context.Background())
	go func() { _ = p.Start(ctx, rt) }()
	waitListening(t, cfg.ListenAddr)
	return rt, cancel, port, cfg
}

func waitListening(t *testing.T, addr string) {
	t.Helper()
	deadline := time.Now().Add(2 * time.Second)
	for time.Now().Before(deadline) {
		c, err := net.DialTimeout("tcp", addr, 200*time.Millisecond)
		if err == nil {
			c.Close()
			return
		}
		time.Sleep(20 * time.Millisecond)
	}
	t.Fatalf("lecs never listened on %s", addr)
}

// readFrame reads until it sees EOI (0x0D) or the per-call deadline fires.
// It is deliberately tolerant of trailing bytes – a flaky serial line might
// emit garbage before the next frame starts.
func readFrame(t *testing.T, c net.Conn, timeout time.Duration) ([]byte, error) {
	t.Helper()
	_ = c.SetReadDeadline(time.Now().Add(timeout))
	buf := make([]byte, 0, 128)
	tmp := make([]byte, 64)
	for {
		n, err := c.Read(tmp)
		if n > 0 {
			buf = append(buf, tmp[:n]...)
			if i := indexByte(buf, EOI); i >= 0 {
				return buf[:i+1], nil
			}
		}
		if err != nil {
			if err == io.EOF && len(buf) > 0 {
				return buf, nil
			}
			return buf, err
		}
	}
}

func sendRequest(t *testing.T, port int, cid1, cid2 byte, cmdInfo string, timeout time.Duration) ([]byte, error) {
	t.Helper()
	c, err := net.DialTimeout("tcp", fmt.Sprintf("127.0.0.1:%d", port), 2*time.Second)
	if err != nil {
		return nil, err
	}
	defer c.Close()
	_ = c.SetDeadline(time.Now().Add(timeout))
	req := Frame{Ver: 0x21, Addr: 0x01, CID1: cid1, CID2: cid2, Data: []byte(cmdInfo)}
	if _, err := c.Write(req.Encode()); err != nil {
		return nil, err
	}
	return readFrame(t, c, timeout)
}

func TestLECS_HappyRead(t *testing.T) {
	_, cancel, port, _ := startLECS(t)
	defer cancel()

	raw, err := sendRequest(t, port, 0x40, 0x42, "", 2*time.Second)
	if err != nil {
		t.Fatalf("send: %v (raw=%q)", err, raw)
	}
	resp, err := Decode(raw)
	if err != nil {
		t.Fatalf("decode response: %v (raw=%q)", err, raw)
	}
	if resp.CID1 != 0 || resp.CID2 != 0 {
		t.Fatalf("want RTN=0, got CID1=%X CID2=%X", resp.CID1, resp.CID2)
	}
	// 3 points × 2 bytes × 2 hex chars = 12 bytes of DATA.
	if resp.Length != 12 {
		t.Fatalf("want 12 data bytes, got %d (%q)", resp.Length, resp.Data)
	}
	// values are 100(0x0064), 200(0x00C8), 50000(0xC350), big-endian.
	want := "006400C8C350"
	if string(resp.Data) != want {
		t.Fatalf("data payload %q, want %q", resp.Data, want)
	}
}

func TestLECS_Read_CmdInfoFilter(t *testing.T) {
	_, cancel, port, _ := startLECS(t)
	defer cancel()

	// Requesting CID1/CID2 with cmdInfo="02" must yield only the single
	// matching point (value 200 → 0x00C8).
	raw, err := sendRequest(t, port, 0x40, 0x42, "02", 2*time.Second)
	if err != nil {
		t.Fatalf("send: %v", err)
	}
	resp, err := Decode(raw)
	if err != nil {
		t.Fatalf("decode: %v", err)
	}
	if resp.Length != 4 {
		t.Fatalf("want 4 data bytes for single point, got %d (%q)", resp.Length, resp.Data)
	}
	if string(resp.Data) != "00C8" {
		t.Fatalf("want 00C8, got %q", resp.Data)
	}
}

func TestLECS_Exception(t *testing.T) {
	rt, cancel, port, _ := startLECS(t)
	defer cancel()
	rt.Fault.Apply(fault.Spec{ErrorRate: 10000})

	raw, err := sendRequest(t, port, 0x40, 0x42, "", 2*time.Second)
	if err != nil {
		t.Fatalf("send: %v", err)
	}
	resp, err := Decode(raw)
	if err != nil {
		t.Fatalf("decode: %v", err)
	}
	if resp.CID2 == 0 {
		t.Fatal("expected non-zero RTN (exception)")
	}
	if resp.Length != 0 {
		t.Fatalf("exception response must carry no payload, got %d bytes", resp.Length)
	}
}

func TestLECS_Malform_ChecksumInvalid(t *testing.T) {
	rt, cancel, port, _ := startLECS(t)
	defer cancel()
	rt.Fault.Apply(fault.Spec{MalformRate: 10000})

	raw, err := sendRequest(t, port, 0x40, 0x42, "", 2*time.Second)
	if err != nil {
		t.Fatalf("send: %v", err)
	}
	if _, err := Decode(raw); err == nil {
		t.Fatal("expected Decode to reject malformed frame")
	}
}

func TestLECS_Hang_Timeout(t *testing.T) {
	rt, cancel, port, _ := startLECS(t)
	defer cancel()
	rt.Fault.Apply(fault.Spec{Hang: true})

	_, err := sendRequest(t, port, 0x40, 0x42, "", 200*time.Millisecond)
	if err == nil {
		t.Fatal("expected timeout while server hangs")
	}
}

func TestLECS_PointUpdate_ReflectsImmediately(t *testing.T) {
	rt, cancel, port, _ := startLECS(t)
	defer cancel()

	rt.Points.Set("40/42/02", 0x1234)
	raw, err := sendRequest(t, port, 0x40, 0x42, "02", 2*time.Second)
	if err != nil {
		t.Fatalf("send: %v", err)
	}
	resp, err := Decode(raw)
	if err != nil {
		t.Fatalf("decode: %v", err)
	}
	if !strings.EqualFold(string(resp.Data), "1234") {
		t.Fatalf("expected updated value 1234, got %q", resp.Data)
	}
}
