package snmp

import (
	"context"
	"encoding/json"
	"fmt"
	"io"
	"log/slog"
	"net"
	"net/http"
	"net/http/httptest"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"

	"github.com/gosnmp/gosnmp"

	"github.com/xbrother/xboard.v2/e2e/simulators/internal/control"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/fault"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/plugin"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/pointstore"
)

const sampleSNMPSim = `{
  "schemaVersion": "1",
  "caseID": "T",
  "boardType": "t",
  "protocol": "Snmp",
  "points": [
    {"id": 1, "address": "1.3.6.1.4.1.99999.1.1.0", "value": 220.5},
    {"id": 2, "address": "1.3.6.1.4.1.99999.1.2.0", "value": 42},
    {"id": 3, "address": "1.3.6.1.4.1.99999.1.3.0", "value": "hello"},
    {"id": 4, "address": "1.3.6.1.4.1.99999.1.200.0", "value": 1, "isWrite": true}
  ]
}`

func freeUDPPort(t *testing.T) int {
	t.Helper()
	c, err := net.ListenPacket("udp", "127.0.0.1:0")
	if err != nil {
		t.Fatal(err)
	}
	defer c.Close()
	return c.LocalAddr().(*net.UDPAddr).Port
}

func setupSNMP(t *testing.T) (*snmpPlugin, plugin.Runtime, *httptest.Server, context.CancelFunc, int) {
	t.Helper()
	dir := t.TempDir()
	simPath := filepath.Join(dir, "board.sim.json")
	if err := os.WriteFile(simPath, []byte(sampleSNMPSim), 0o644); err != nil {
		t.Fatal(err)
	}
	store, err := pointstore.Load(simPath)
	if err != nil {
		t.Fatal(err)
	}
	fp := fault.NewProfile()
	logger := slog.New(slog.NewTextHandler(os.Stderr, &slog.HandlerOptions{Level: slog.LevelWarn}))
	ctrl := control.New(store, fp, simPath, control.Options{PluginName: "snmp"})

	ts := httptest.NewServer(ctrl.Router)
	t.Cleanup(ts.Close)

	port := freeUDPPort(t)
	p := &snmpPlugin{cfg: Config{
		ListenAddr:     fmt.Sprintf("127.0.0.1:%d", port),
		ReadCommunity:  "public",
		WriteCommunity: "private",
		TrapTarget:     "127.0.0.1:0",
	}}
	rt := plugin.Runtime{
		Points:  store,
		Fault:   fp,
		Logger:  logger,
		Control: ctrl,
	}
	ctx, cancel := context.WithCancel(context.Background())
	go func() { _ = p.Start(ctx, rt) }()
	waitSNMP(t, p.cfg.ListenAddr)
	return p, rt, ts, cancel, port
}

func waitSNMP(t *testing.T, addr string) {
	t.Helper()
	g := &gosnmp.GoSNMP{
		Target:    strings.Split(addr, ":")[0],
		Community: "public",
		Version:   gosnmp.Version2c,
		Timeout:   100 * time.Millisecond,
		Retries:   0,
	}
	host, portStr, _ := net.SplitHostPort(addr)
	g.Target = host
	_, p := parsePort(portStr)
	g.Port = p

	deadline := time.Now().Add(3 * time.Second)
	for time.Now().Before(deadline) {
		if err := g.Connect(); err == nil {
			res, err := g.Get([]string{"1.3.6.1.4.1.99999.1.2.0"})
			g.Conn.Close()
			if err == nil && res != nil && len(res.Variables) > 0 {
				return
			}
		}
		time.Sleep(50 * time.Millisecond)
	}
	t.Fatalf("snmp agent never answered on %s", addr)
}

func parsePort(s string) (error, uint16) {
	var p int
	_, err := fmt.Sscanf(s, "%d", &p)
	return err, uint16(p)
}

func newSNMPClient(t *testing.T, port int) *gosnmp.GoSNMP {
	return newSNMPClientWithCommunity(t, port, "public")
}

func newSNMPClientWithCommunity(t *testing.T, port int, community string) *gosnmp.GoSNMP {
	g := &gosnmp.GoSNMP{
		Target:    "127.0.0.1",
		Port:      uint16(port),
		Community: community,
		Version:   gosnmp.Version2c,
		Timeout:   2 * time.Second,
		Retries:   0,
	}
	if err := g.Connect(); err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { _ = g.Conn.Close() })
	return g
}

func writeTempYAML(t *testing.T, body string) string {
	t.Helper()
	dir := t.TempDir()
	path := filepath.Join(dir, "snmp.yaml")
	if err := os.WriteFile(path, []byte(body), 0o644); err != nil {
		t.Fatal(err)
	}
	return path
}

func TestSNMP_HappyGet(t *testing.T) {
	_, _, _, cancel, port := setupSNMP(t)
	defer cancel()
	g := newSNMPClient(t, port)

	res, err := g.Get([]string{"1.3.6.1.4.1.99999.1.2.0"})
	if err != nil {
		t.Fatal(err)
	}
	if len(res.Variables) != 1 {
		t.Fatalf("vars: %+v", res.Variables)
	}
	v := res.Variables[0].Value
	if n, ok := v.(int); !ok || n != 42 {
		t.Fatalf("value: %+v (%T)", v, v)
	}
}

func TestSNMP_OctetString(t *testing.T) {
	_, _, _, cancel, port := setupSNMP(t)
	defer cancel()
	g := newSNMPClient(t, port)

	res, err := g.Get([]string{"1.3.6.1.4.1.99999.1.3.0"})
	if err != nil {
		t.Fatal(err)
	}
	v := res.Variables[0].Value
	s, ok := v.([]byte)
	if !ok {
		t.Fatalf("value type: %+v (%T)", v, v)
	}
	if string(s) != "hello" {
		t.Fatalf("got %q, want hello", string(s))
	}
}

func TestSNMP_ExceptionOnErrorRate(t *testing.T) {
	_, rt, _, cancel, port := setupSNMP(t)
	defer cancel()
	g := newSNMPClient(t, port)

	rt.Fault.Apply(fault.Spec{ErrorRate: 10000})
	res, err := g.Get([]string{"1.3.6.1.4.1.99999.1.2.0"})
	if err != nil {
		return // hard error also acceptable
	}
	// agent returns an error-prefixed OctetString rather than NoError; assert
	// value stringifies to "ERROR: ..." prefix
	v := res.Variables[0].Value
	if b, ok := v.([]byte); ok && strings.HasPrefix(string(b), "ERROR:") {
		return
	}
	t.Fatalf("expected error-tagged var, got %+v (%T)", v, v)
}

func TestSNMP_SetWritePoint(t *testing.T) {
	_, rt, _, cancel, port := setupSNMP(t)
	defer cancel()
	g := newSNMPClientWithCommunity(t, port, "private")

	packet, err := g.Set([]gosnmp.SnmpPDU{{
		Name:  "1.3.6.1.4.1.99999.1.200.0",
		Type:  gosnmp.Integer,
		Value: 7,
	}})
	if err != nil {
		t.Fatal(err)
	}
	if packet.Error != gosnmp.NoError {
		t.Fatalf("set packet error=%v", packet.Error)
	}
	p, ok := rt.Points.Get("1.3.6.1.4.1.99999.1.200.0")
	if !ok {
		t.Fatal("write point missing from pointstore")
	}
	if got, _ := toInt(p.Value); got != 7 {
		t.Fatalf("pointstore value=%v, want 7", p.Value)
	}
}

func TestSNMP_NewOIDVisibleAfterSync(t *testing.T) {
	p, rt, _, cancel, port := setupSNMP(t)
	defer cancel()
	rt.Points.Set("1.3.6.1.4.1.99999.1.201.0", 9)
	if err := p.syncPointstore(rt.Points, rt.Fault, rt.Logger, rt.Trace); err != nil {
		t.Fatal(err)
	}

	g := newSNMPClient(t, port)
	packet, err := g.Get([]string{"1.3.6.1.4.1.99999.1.201.0"})
	if err != nil {
		t.Fatal(err)
	}
	if len(packet.Variables) != 1 {
		t.Fatalf("vars=%+v", packet.Variables)
	}
	if got, ok := packet.Variables[0].Value.(int); !ok || got != 9 {
		t.Fatalf("value=%v (%T), want 9", packet.Variables[0].Value, packet.Variables[0].Value)
	}
}

func TestSNMP_LoadConfigFile(t *testing.T) {
	p := &snmpPlugin{cfg: Config{
		ListenAddr:    "127.0.0.1:1161",
		ReadCommunity: "public",
		TrapTarget:    "127.0.0.1:1162",
	}}
	path := writeTempYAML(t, "listen: \"127.0.0.1:2161\"\nread_community: public\nwrite_community: private\ntrap_target: \"127.0.0.1:2162\"\n")
	if err := p.LoadConfigFile(path); err != nil {
		t.Fatal(err)
	}
	if p.cfg.ListenAddr != "127.0.0.1:2161" {
		t.Fatalf("listen=%q, want 127.0.0.1:2161", p.cfg.ListenAddr)
	}
	if p.cfg.WriteCommunity != "private" {
		t.Fatalf("write community=%q, want private", p.cfg.WriteCommunity)
	}
	if p.cfg.TrapTarget != "127.0.0.1:2162" {
		t.Fatalf("trap target=%q, want 127.0.0.1:2162", p.cfg.TrapTarget)
	}
}

func TestSNMP_TrapEndpoint(t *testing.T) {
	_, _, ts, cancel, _ := setupSNMP(t)
	defer cancel()

	// Bind a UDP socket to act as trap receiver.
	pc, err := net.ListenPacket("udp", "127.0.0.1:0")
	if err != nil {
		t.Fatal(err)
	}
	defer pc.Close()
	trapAddr := pc.LocalAddr().(*net.UDPAddr)

	body, _ := json.Marshal(map[string]any{
		"target":    fmt.Sprintf("127.0.0.1:%d", trapAddr.Port),
		"community": "public",
		"varbinds": []map[string]any{
			{"oid": "1.3.6.1.4.1.99999.99.1", "type": "int", "value": 7},
		},
	})
	resp, err := http.Post(ts.URL+"/v1/snmp/trap", "application/json",
		strings.NewReader(string(body)))
	if err != nil {
		t.Fatal(err)
	}
	defer resp.Body.Close()
	if resp.StatusCode != http.StatusAccepted {
		b, _ := io.ReadAll(resp.Body)
		t.Fatalf("trap post returned %d: %s", resp.StatusCode, string(b))
	}

	_ = pc.SetReadDeadline(time.Now().Add(2 * time.Second))
	buf := make([]byte, 1500)
	n, _, err := pc.ReadFrom(buf)
	if err != nil {
		t.Fatalf("no trap received: %v", err)
	}
	if n == 0 {
		t.Fatal("empty trap")
	}
}
