package santak

import (
	"bufio"
	"context"
	"fmt"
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

const simJSON = `{
  "schemaVersion": "1",
  "caseID": "T",
  "boardType": "t",
  "protocol": "Santak",
  "points": [
    {"id": 1, "address": "Q1/0", "value": 220.0},
    {"id": 2, "address": "Q1/1", "value": 220.0},
    {"id": 3, "address": "Q1/2", "value": 220.0},
    {"id": 4, "address": "Q1/3", "value": 50},
    {"id": 5, "address": "Q1/4", "value": 50.0},
    {"id": 6, "address": "Q1/5", "value": 2.05},
    {"id": 7, "address": "Q1/6", "value": 25.0},
    {"id": 8, "address": "Q1/status", "value": "00001000"},
    {"id": 9, "address": "F/0", "value": 220.0},
    {"id": 10, "address": "F/1", "value": 3.0},
    {"id": 11, "address": "F/2", "value": 24.0},
    {"id": 12, "address": "F/3", "value": 50.0}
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

func startSantak(t *testing.T) (plugin.Runtime, context.CancelFunc, int) {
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
	p := &santakPlugin{cfg: Config{
		Transport:  "tcp",
		ListenAddr: fmt.Sprintf("127.0.0.1:%d", port),
		BaudRate:   2400,
	}}
	logger := slog.New(slog.NewTextHandler(os.Stderr, &slog.HandlerOptions{Level: slog.LevelWarn}))
	rt := plugin.Runtime{
		Points: store,
		Fault:  fault.NewProfile(),
		Logger: logger,
	}
	ctx, cancel := context.WithCancel(context.Background())
	go func() { _ = p.Start(ctx, rt) }()
	waitListening(t, p.cfg.ListenAddr)
	return rt, cancel, port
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
	t.Fatalf("santak never listened on %s", addr)
}

func sendCommand(t *testing.T, port int, cmd string, timeout time.Duration) (string, error) {
	t.Helper()
	c, err := net.DialTimeout("tcp", fmt.Sprintf("127.0.0.1:%d", port), 2*time.Second)
	if err != nil {
		return "", err
	}
	defer c.Close()
	_ = c.SetDeadline(time.Now().Add(timeout))
	if _, err := c.Write([]byte(cmd)); err != nil {
		return "", err
	}
	line, err := bufio.NewReader(c).ReadString('\r')
	if err != nil {
		return "", err
	}
	return line, nil
}

func TestSantak_HappyQ1(t *testing.T) {
	_, cancel, port := startSantak(t)
	defer cancel()

	resp, err := sendCommand(t, port, "Q1\r", 2*time.Second)
	if err != nil {
		t.Fatal(err)
	}
	// Every numeric point formats with "%05.1f" per valueToString; 2.05 rounds
	// to 002.0 due to IEEE-754 representation of 2.05 being slightly below.
	want := "(220.0 220.0 220.0 050.0 050.0 002.0 025.0 00001000\r"
	if resp != want {
		t.Fatalf("\ngot : %q\nwant: %q", resp, want)
	}
}

func TestSantak_FValues(t *testing.T) {
	_, cancel, port := startSantak(t)
	defer cancel()

	resp, err := sendCommand(t, port, "F\r", 2*time.Second)
	if err != nil {
		t.Fatal(err)
	}
	want := "#220.0 003.0 024.0 050.0\r"
	if resp != want {
		t.Fatalf("got %q, want %q", resp, want)
	}
}

func TestSantak_StatusBitsInjected(t *testing.T) {
	rt, cancel, port := startSantak(t)
	defer cancel()

	rt.Points.Set("Q1/status", "10100001")
	resp, err := sendCommand(t, port, "Q1\r", 2*time.Second)
	if err != nil {
		t.Fatal(err)
	}
	if !strings.HasSuffix(resp, " 10100001\r") {
		t.Fatalf("status bits not reflected: %q", resp)
	}
}

func TestSantak_ExceptionOnErrorRate(t *testing.T) {
	rt, cancel, port := startSantak(t)
	defer cancel()
	rt.Fault.Apply(fault.Spec{ErrorRate: 10000})

	resp, err := sendCommand(t, port, "Q1\r", 2*time.Second)
	if err != nil {
		t.Fatal(err)
	}
	if resp != "NAK\r" {
		t.Fatalf("want NAK, got %q", resp)
	}
}

func TestSantak_MalformOnFullRate(t *testing.T) {
	rt, cancel, port := startSantak(t)
	defer cancel()
	rt.Fault.Apply(fault.Spec{MalformRate: 10000})

	resp, err := sendCommand(t, port, "Q1\r", 2*time.Second)
	if err != nil {
		t.Fatal(err)
	}
	if !strings.HasPrefix(resp, "(X") {
		t.Fatalf("want malformed '(X...', got %q", resp)
	}
}

func TestSantak_HangProducesTimeout(t *testing.T) {
	rt, cancel, port := startSantak(t)
	defer cancel()
	rt.Fault.Apply(fault.Spec{Hang: true})

	_, err := sendCommand(t, port, "Q1\r", 150*time.Millisecond)
	if err == nil {
		t.Fatal("expected timeout, got response")
	}
}

func TestSantak_UnescapeCR(t *testing.T) {
	cases := map[string]string{
		"\\r":  "\r",
		"<cr>": "\r",
		"foo":  "foo",
	}
	for in, want := range cases {
		if got := unescapeCR(in); got != want {
			t.Errorf("unescapeCR(%q) = %q, want %q", in, got, want)
		}
	}
}
