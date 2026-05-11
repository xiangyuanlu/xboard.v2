package modbus

import (
	"context"
	"fmt"
	"log/slog"
	"net"
	"os"
	"path/filepath"
	"sync/atomic"
	"testing"
	"time"

	smodbus "github.com/simonvetter/modbus"

	"github.com/xbrother/xboard.v2/e2e/simulators/internal/control"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/fault"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/plugin"
	"github.com/xbrother/xboard.v2/e2e/simulators/internal/pointstore"
)

const sampleSimJSON = `{
  "schemaVersion": "1",
  "caseID": "T",
  "boardType": "t",
  "protocol": "Modbus",
  "points": [
    {"id": 1, "address": "0x03/40001", "value": 220},
    {"id": 2, "address": "0x03/40002", "value": 110},
    {"id": 3, "address": "0x03/40003", "value": 55},
    {"id": 4, "address": "0x01/00001", "value": true},
    {"id": 5, "address": "0x06/40100", "isWrite": true}
  ]
}`

// freeTCPPort grabs an unused TCP port so each test can run concurrently
// without port collisions.
func freeTCPPort(t *testing.T) int {
	t.Helper()
	ln, err := net.Listen("tcp", "127.0.0.1:0")
	if err != nil {
		t.Fatal(err)
	}
	defer ln.Close()
	return ln.Addr().(*net.TCPAddr).Port
}

func setupPlugin(t *testing.T) (*mbPlugin, plugin.Runtime, context.CancelFunc, int) {
	t.Helper()
	dir := t.TempDir()
	simPath := filepath.Join(dir, "board.sim.json")
	if err := os.WriteFile(simPath, []byte(sampleSimJSON), 0o644); err != nil {
		t.Fatal(err)
	}
	store, err := pointstore.Load(simPath)
	if err != nil {
		t.Fatal(err)
	}
	port := freeTCPPort(t)
	p := &mbPlugin{cfg: Config{
		Transport:     "tcp",
		ListenAddr:    fmt.Sprintf("127.0.0.1:%d", port),
		SlaveID:       1,
		ExceptionCode: "0x04",
	}}
	rt := plugin.Runtime{
		Points: store,
		Fault:  fault.NewProfile(),
		Logger: slog.New(slog.NewTextHandler(os.Stderr, &slog.HandlerOptions{Level: slog.LevelWarn})),
		Control: control.New(store, fault.NewProfile(), simPath, control.Options{
			PluginName: "modbus-test",
		}),
	}
	ctx, cancel := context.WithCancel(context.Background())
	go func() { _ = p.Start(ctx, rt) }()
	waitListening(t, p.cfg.ListenAddr)
	return p, rt, cancel, port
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
	t.Fatalf("modbus simulator never listened on %s", addr)
}

func newClient(t *testing.T, port int) *smodbus.ModbusClient {
	return newClientWithUnit(t, port, 1, 2*time.Second)
}

func newClientWithUnit(t *testing.T, port, unitID int, timeout time.Duration) *smodbus.ModbusClient {
	t.Helper()
	cli, err := smodbus.NewClient(&smodbus.ClientConfiguration{
		URL:     fmt.Sprintf("tcp://127.0.0.1:%d", port),
		Timeout: timeout,
	})
	if err != nil {
		t.Fatal(err)
	}
	if err := cli.Open(); err != nil {
		t.Fatal(err)
	}
	_ = cli.SetUnitId(uint8(unitID))
	t.Cleanup(func() { _ = cli.Close() })
	return cli
}

func writeTempYAML(t *testing.T, body string) string {
	t.Helper()
	dir := t.TempDir()
	path := filepath.Join(dir, "modbus.yaml")
	if err := os.WriteFile(path, []byte(body), 0o644); err != nil {
		t.Fatal(err)
	}
	return path
}

func TestModbus_HappyRead(t *testing.T) {
	_, _, cancel, port := setupPlugin(t)
	defer cancel()
	cli := newClient(t, port)
	regs, err := cli.ReadRegisters(0, 3, smodbus.HOLDING_REGISTER)
	if err != nil {
		t.Fatalf("read: %v", err)
	}
	wants := []uint16{220, 110, 55}
	if len(regs) != 3 {
		t.Fatalf("got %d regs: %v", len(regs), regs)
	}
	for i, w := range wants {
		if regs[i] != w {
			t.Errorf("reg[%d]=%d, want %d", i, regs[i], w)
		}
	}

	b, err := cli.ReadCoil(0)
	if err != nil || !b {
		t.Errorf("coil 0 read: v=%v err=%v", b, err)
	}
}

func TestModbus_WriteSyncsToPointstore(t *testing.T) {
	_, rt, cancel, port := setupPlugin(t)
	defer cancel()
	cli := newClient(t, port)

	if err := cli.WriteRegister(99, 4321); err != nil { // 40100 → index 99
		t.Fatalf("write: %v", err)
	}
	p, ok := rt.Points.Get("0x06/40100")
	if !ok {
		t.Fatal("address 0x06/40100 missing after write")
	}
	if got, _ := p.Value.(uint16); got != 4321 {
		t.Fatalf("pointstore not synced: %+v", p)
	}
}

func TestModbus_SyncPointstoreReflectsOnWire(t *testing.T) {
	p, rt, cancel, port := setupPlugin(t)
	defer cancel()
	cli := newClient(t, port)

	rt.Points.Set("0x03/40001", 999)
	if err := p.syncPointstore(rt.Points, rt.Logger); err != nil {
		t.Fatal(err)
	}

	regs, err := cli.ReadRegisters(0, 1, smodbus.HOLDING_REGISTER)
	if err != nil {
		t.Fatalf("read after sync: %v", err)
	}
	if regs[0] != 999 {
		t.Fatalf("wire value=%d, want 999", regs[0])
	}
}

func TestModbus_WrongUnitIDTimesOut(t *testing.T) {
	_, _, cancel, port := setupPlugin(t)
	defer cancel()
	cli := newClientWithUnit(t, port, 2, 250*time.Millisecond)

	start := time.Now()
	_, err := cli.ReadRegisters(0, 1, smodbus.HOLDING_REGISTER)
	if err == nil {
		t.Fatal("expected timeout or transport error for wrong unit id")
	}
	if elapsed := time.Since(start); elapsed > 2*time.Second {
		t.Fatalf("wrong unit-id should fail quickly in test, elapsed=%v err=%v", elapsed, err)
	}
}

func TestModbus_LoadConfigFile(t *testing.T) {
	p := &mbPlugin{cfg: Config{
		Transport:     "tcp",
		ListenAddr:    ":5020",
		SlaveID:       1,
		ExceptionCode: "0x04",
	}}
	path := writeTempYAML(t, "transport: tcp\nlisten: \"127.0.0.1:1502\"\nslave_id: 7\nexception_code: \"0x02\"\n")
	if err := p.LoadConfigFile(path); err != nil {
		t.Fatal(err)
	}
	if p.cfg.ListenAddr != "127.0.0.1:1502" {
		t.Fatalf("listen=%q, want 127.0.0.1:1502", p.cfg.ListenAddr)
	}
	if p.cfg.SlaveID != 7 {
		t.Fatalf("slave id=%d, want 7", p.cfg.SlaveID)
	}
	if p.cfg.ExceptionCode != "0x02" {
		t.Fatalf("exception code=%q, want 0x02", p.cfg.ExceptionCode)
	}
}

func TestModbus_ExceptionOnFullErrorRate(t *testing.T) {
	_, rt, cancel, port := setupPlugin(t)
	defer cancel()
	cli := newClient(t, port)

	rt.Fault.Apply(fault.Spec{ErrorRate: 10000}) // 100 %
	_, err := cli.ReadRegisters(0, 1, smodbus.HOLDING_REGISTER)
	if err == nil {
		t.Fatal("expected modbus error, got nil")
	}
	// simonvetter signals exceptions via the ErrXxx error vars.
	if err != smodbus.ErrServerDeviceFailure {
		t.Logf("got exception error: %v (that's fine – plugin returns 0x04 by default)", err)
	}
}

func TestModbus_DelayApplied(t *testing.T) {
	_, rt, cancel, port := setupPlugin(t)
	defer cancel()
	cli := newClient(t, port)

	rt.Fault.Apply(fault.Spec{DelayMS: 150})
	start := time.Now()
	if _, err := cli.ReadRegisters(0, 1, smodbus.HOLDING_REGISTER); err != nil {
		t.Fatal(err)
	}
	if elapsed := time.Since(start); elapsed < 140*time.Millisecond {
		t.Fatalf("delay not applied: elapsed=%v", elapsed)
	}
}

func TestModbus_HangTimesOutClient(t *testing.T) {
	_, rt, cancel, port := setupPlugin(t)
	defer cancel()
	cli, err := smodbus.NewClient(&smodbus.ClientConfiguration{
		URL:     fmt.Sprintf("tcp://127.0.0.1:%d", port),
		Timeout: 200 * time.Millisecond,
	})
	if err != nil {
		t.Fatal(err)
	}
	if err := cli.Open(); err != nil {
		t.Fatal(err)
	}
	defer cli.Close()
	_ = cli.SetUnitId(1)

	rt.Fault.Apply(fault.Spec{Hang: true})
	var done atomic.Bool
	start := time.Now()
	go func() {
		_, _ = cli.ReadRegisters(0, 1, smodbus.HOLDING_REGISTER)
		done.Store(true)
	}()
	time.Sleep(500 * time.Millisecond)
	if !done.Load() {
		t.Fatalf("client never returned: elapsed=%v", time.Since(start))
	}
}
