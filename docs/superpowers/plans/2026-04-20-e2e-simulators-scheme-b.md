# E2E Simulators Scheme B Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Upgrade `e2e/simulators` from a partial prototype into a real E2E simulator framework: YAML-backed runtime configuration, protocol-ready health, Modbus and SNMP capability closure, and removal of MQTT/NATS from the simulator scope.

**Architecture:** Keep `simctl + internal/* + plugins/*` as the single in-house simulator runtime, but strengthen the shared skeleton first. Add shared config-file loading and protocol readiness in `cmd/simctl` / `internal/control`, then attach runtime point-store sync hooks so protocol plugins can react to `PUT /v1/points/*` and `POST /v1/points/reload`. After the skeleton is stable, complete `modbus` and `snmp` against real driver needs, then delete MQTT/NATS wrappers and update docs to match the new scope.

**Tech Stack:** Go 1.22+, Cobra, `tbrandon/mbserver`, `slayercat/GoSNMPServer`, `gosnmp`, `go.bug.st/serial`, `gopkg.in/yaml.v3`

---

### Task 1: Shared Runtime Skeleton

**Files:**
- Modify: `e2e/simulators/cmd/simctl/main.go`
- Modify: `e2e/simulators/internal/control/server.go`
- Modify: `e2e/simulators/internal/control/handlers.go`
- Modify: `e2e/simulators/internal/control/server_test.go`
- Modify: `e2e/simulators/internal/plugin/registry.go`

- [ ] **Step 1: Write failing control-plane tests for protocol readiness and post-store sync**

```go
func TestHealthRequiresProtocolReady(t *testing.T) {
	store := pointstore.New()
	fp := fault.NewProfile()
	s := New(store, fp, "", Options{PluginName: "x"})

	req := httptest.NewRequest(http.MethodGet, "/v1/health", nil)
	rr := httptest.NewRecorder()
	s.Router.ServeHTTP(rr, req)

	if rr.Code != http.StatusServiceUnavailable {
		t.Fatalf("health code=%d, want %d", rr.Code, http.StatusServiceUnavailable)
	}

	s.MarkProtocolReady()

	rr = httptest.NewRecorder()
	s.Router.ServeHTTP(rr, req)
	if rr.Code != http.StatusOK {
		t.Fatalf("health code=%d, want %d", rr.Code, http.StatusOK)
	}
}

func TestPutPointTriggersSyncer(t *testing.T) {
	store := pointstore.New()
	fp := fault.NewProfile()
	s := New(store, fp, "", Options{PluginName: "x"})
	var called int
	s.SetPointSyncer(func() error {
		called++
		return nil
	})

	body := strings.NewReader(`{"value":42}`)
	req := httptest.NewRequest(http.MethodPut, "/v1/points/a/b", body)
	req.Header.Set("Content-Type", "application/json")
	rr := httptest.NewRecorder()
	s.Router.ServeHTTP(rr, req)

	if rr.Code != http.StatusOK {
		t.Fatalf("status=%d, want 200", rr.Code)
	}
	if called != 1 {
		t.Fatalf("syncer called %d times, want 1", called)
	}
}
```

- [ ] **Step 2: Run the focused control tests and verify RED**

Run: `go test ./internal/control -run "TestHealthRequiresProtocolReady|TestPutPointTriggersSyncer" -v`

Expected: FAIL because `Server` does not yet track protocol readiness or a sync callback.

- [ ] **Step 3: Implement shared readiness and point-sync hooks**

```go
type PointSyncFunc func() error

type Server struct {
	Router        *chi.Mux
	Points        *pointstore.Store
	Fault         *fault.Profile
	Opts          Options
	simJSON       string
	startedAt     time.Time
	httpServer    *http.Server
	mu            sync.RWMutex
	protocolReady bool
	pointSyncer   PointSyncFunc
}

func (s *Server) MarkProtocolReady() {
	s.mu.Lock()
	defer s.mu.Unlock()
	s.protocolReady = true
}

func (s *Server) MarkProtocolNotReady() {
	s.mu.Lock()
	defer s.mu.Unlock()
	s.protocolReady = false
}

func (s *Server) SetPointSyncer(fn PointSyncFunc) {
	s.mu.Lock()
	defer s.mu.Unlock()
	s.pointSyncer = fn
}
```

```go
func (s *Server) handleHealth(w http.ResponseWriter, r *http.Request) {
	if !s.ProtocolReady() {
		writeJSON(w, http.StatusServiceUnavailable, map[string]any{
			"ok":     false,
			"plugin": s.Opts.PluginName,
			"ready":  false,
		})
		return
	}
	writeJSON(w, http.StatusOK, map[string]any{
		"ok":     true,
		"plugin": s.Opts.PluginName,
		"ready":  true,
	})
}

func (s *Server) syncPoints() error {
	s.mu.RLock()
	fn := s.pointSyncer
	s.mu.RUnlock()
	if fn == nil {
		return nil
	}
	return fn()
}
```

- [ ] **Step 4: Add `--config-file` support with plugin-side YAML loading contract**

```go
type ConfigFileLoader interface {
	LoadConfigFile(path string) error
}

func applyConfigFile(cmd *cobra.Command, p plugin.Plugin, path string) error {
	if path == "" {
		return nil
	}
	loader, ok := p.(plugin.ConfigFileLoader)
	if !ok {
		return fmt.Errorf("%s does not support --config-file", p.Name())
	}

	overrides := map[string]string{}
	cmd.Flags().Visit(func(f *pflag.Flag) {
		overrides[f.Name] = f.Value.String()
	})

	if err := loader.LoadConfigFile(path); err != nil {
		return err
	}
	for name, value := range overrides {
		_ = cmd.Flags().Set(name, value)
	}
	return nil
}
```

- [ ] **Step 5: Re-run shared tests and full control package**

Run: `go test ./internal/control ./cmd/simctl -v`

Expected: PASS

---

### Task 2: Modbus Completion

**Files:**
- Modify: `e2e/simulators/plugins/modbus/config.go`
- Modify: `e2e/simulators/plugins/modbus/plugin.go`
- Modify: `e2e/simulators/plugins/modbus/server.go`
- Modify: `e2e/simulators/plugins/modbus/address.go`
- Modify: `e2e/simulators/plugins/modbus/server_test.go`
- Modify: `e2e/simulators/modbus/run.sh`
- Modify: `e2e/simulators/configs/modbus.yaml`

- [ ] **Step 1: Write failing tests for control-plane sync, unit-id gating, and config-file loading**

```go
func TestModbus_PutPointReflectsOnWire(t *testing.T) {
	p, rt, cancel, port := setupPlugin(t)
	defer cancel()
	cli := newClient(t, port)

	rt.Points.Set("0x03/40001", 999)
	if err := p.syncPointstore(); err != nil {
		t.Fatal(err)
	}

	regs, err := cli.ReadRegisters(0, 1, smodbus.HOLDING_REGISTER)
	if err != nil {
		t.Fatal(err)
	}
	if regs[0] != 999 {
		t.Fatalf("got %d, want 999", regs[0])
	}
}

func TestModbus_WrongUnitIDTimesOut(t *testing.T) {
	_, _, cancel, port := setupPlugin(t)
	defer cancel()
	cli := newClient(t, port)
	_ = cli.SetUnitId(2)

	if _, err := cli.ReadRegisters(0, 1, smodbus.HOLDING_REGISTER); err == nil {
		t.Fatal("expected timeout or transport error for wrong unit id")
	}
}

func TestModbus_LoadConfigFile(t *testing.T) {
	p := &mbPlugin{cfg: Config{Transport: "tcp", ListenAddr: ":5020", SlaveID: 1}}
	path := writeTempYAML(t, "transport: tcp\nlisten: \"127.0.0.1:1502\"\nslave_id: 7\n")
	if err := p.LoadConfigFile(path); err != nil {
		t.Fatal(err)
	}
	if p.cfg.SlaveID != 7 {
		t.Fatalf("slave id=%d, want 7", p.cfg.SlaveID)
	}
}
```

- [ ] **Step 2: Run the focused Modbus tests and verify RED**

Run: `go test ./plugins/modbus -run "TestModbus_PutPointReflectsOnWire|TestModbus_WrongUnitIDTimesOut|TestModbus_LoadConfigFile" -v`

Expected: FAIL because point sync and unit-id gating are incomplete, and YAML config loading does not exist.

- [ ] **Step 3: Replace `mbserver.ListenTCP/ListenRTU` with plugin-owned loops that can filter unit id**

```go
func serveTCP(ctx context.Context, ln net.Listener, p *mbPlugin, rt plugin.Runtime) error {
	rt.Control.SetPointSyncer(func() error { return p.syncPointstore(rt.Points, rt.Logger) })
	rt.Control.MarkProtocolReady()
	defer rt.Control.MarkProtocolNotReady()
	return serverutil.AcceptLoop(ctx, ln, func(c net.Conn) {
		defer c.Close()
		_ = p.serveTCPConn(ctx, c, rt)
	})
}

func (p *mbPlugin) serveTCPConn(ctx context.Context, c net.Conn, rt plugin.Runtime) error {
	for {
		packet, err := readOneTCPFrame(c)
		if err != nil {
			return err
		}
		frame, err := mbserver.NewTCPFrame(packet)
		if err != nil {
			return err
		}
		if int(frame.Device) != p.cfg.SlaveID {
			continue
		}
		resp, err := p.dispatchFrame(ctx, frame, rt)
		if err != nil {
			return err
		}
		if _, err := c.Write(resp.Bytes()); err != nil {
			return err
		}
	}
}
```

- [ ] **Step 4: Implement address parsing and sync semantics**

```go
func parseAddress(addr string) (funcCode uint8, register uint16, end *uint16, err error) {
	// Support:
	//   0x03/40001
	//   0x03/40001-40010
	// Range addresses return start register plus optional end.
}

func (p *mbPlugin) syncPointstore(store *pointstore.Store, logger interface{ Warn(string, ...any) }) error {
	if p.srv == nil {
		return nil
	}
	syncFromStore(p.srv, store, logger)
	return nil
}
```

- [ ] **Step 5: Re-run Modbus tests and full simulator suite**

Run: `go test ./plugins/modbus -v`

Expected: PASS

---

### Task 3: SNMP Completion

**Files:**
- Modify: `e2e/simulators/plugins/snmp/config.go`
- Modify: `e2e/simulators/plugins/snmp/plugin.go`
- Modify: `e2e/simulators/plugins/snmp/server.go`
- Modify: `e2e/simulators/plugins/snmp/trap.go`
- Modify: `e2e/simulators/plugins/snmp/server_test.go`
- Modify: `e2e/simulators/snmp/run.sh`
- Modify: `e2e/simulators/configs/snmp.yaml`

- [ ] **Step 1: Write failing tests for SET, read/write community split, dynamic OID reload, and config-file loading**

```go
func TestSNMP_SetWritePoint(t *testing.T) {
	rt, _, cancel, port := setupSNMP(t)
	defer cancel()
	g := newSNMPClient(t, port)

	pdus := []gosnmp.SnmpPDU{{
		Name:  "1.3.6.1.4.1.99999.1.200.0",
		Type:  gosnmp.Integer,
		Value: 7,
	}}
	if _, err := g.Set(pdus); err != nil {
		t.Fatal(err)
	}
	p, ok := rt.Points.Get("1.3.6.1.4.1.99999.1.200.0")
	if !ok || p.Value != 7 {
		t.Fatalf("pointstore not updated: %+v", p)
	}
}

func TestSNMP_LoadConfigFile(t *testing.T) {
	p := &snmpPlugin{cfg: Config{ListenAddr: "127.0.0.1:1161", ReadCommunity: "public"}}
	path := writeTempYAML(t, "listen: \"127.0.0.1:2161\"\nread_community: public\nwrite_community: private\ntrap_target: \"127.0.0.1:2162\"\n")
	if err := p.LoadConfigFile(path); err != nil {
		t.Fatal(err)
	}
	if p.cfg.WriteCommunity != "private" {
		t.Fatalf("write community=%q, want private", p.cfg.WriteCommunity)
	}
}
```

- [ ] **Step 2: Run the focused SNMP tests and verify RED**

Run: `go test ./plugins/snmp -run "TestSNMP_SetWritePoint|TestSNMP_LoadConfigFile" -v`

Expected: FAIL because the plugin has no OnSet wiring and no YAML config loader.

- [ ] **Step 3: Build explicit read/write subagent state and dynamic resync**

```go
type runtimeState struct {
	mu       sync.RWMutex
	readSub  *gosnmpserver.SubAgent
	writeSub *gosnmpserver.SubAgent
}

func (s *runtimeState) rebuild(store *pointstore.Store, cfg Config, logger *slog.Logger) error {
	readItems, writeItems := buildOIDItems(store, cfg, logger)
	s.readSub.OIDs = readItems
	if s.writeSub != nil {
		s.writeSub.OIDs = writeItems
		return s.writeSub.SyncConfig()
	}
	return s.readSub.SyncConfig()
}
```

- [ ] **Step 4: Implement `OnSet`, split communities, and protocol-ready hook**

```go
func buildOIDItems(store *pointstore.Store, cfg Config, logger *slog.Logger) (readItems []*gosnmpserver.PDUValueControlItem, writeItems []*gosnmpserver.PDUValueControlItem) {
	// For readable points: OnGet
	// For write points: OnSet -> store.Set(...)
	// Set UserErrorMarkPacket = true so handler errors become GenErr
}
```

- [ ] **Step 5: Re-run SNMP tests and full suite**

Run: `go test ./plugins/snmp -v`

Expected: PASS

---

### Task 4: Remove MQTT/NATS From Simulator Scope

**Files:**
- Delete: `e2e/simulators/mqtt/run.sh`
- Delete: `e2e/simulators/mqtt/mosquitto.conf`
- Delete: `e2e/simulators/nats/run.sh`
- Delete: `e2e/simulators/nats/nats-server.conf`
- Modify: `e2e/simulators/README.md`
- Modify: `e2e/simulators/doc/architecture.md`
- Modify: `e2e/E2E-前置资产清单.md`

- [ ] **Step 1: Write a regression check that simulator docs no longer list MQTT/NATS as simulators**

```bash
rg -n "\`mqtt\`|\`nats\`|mosquitto|nats-server" e2e/simulators/README.md e2e/simulators/doc/architecture.md e2e/E2E-前置资产清单.md
```

Expected before change: matches exist.

- [ ] **Step 2: Delete wrapper files and rewrite docs**

```markdown
- `e2e/simulators` now covers only in-house采集协议模拟器：`modbus` / `snmp` / `santak` / `lecs`
- MQTT / NATS are no longer part of simulator scope and must be managed elsewhere as出口依赖
```

- [ ] **Step 3: Run final repository-local verification**

Run: `go test ./e2e/simulators/...`

Expected: PASS

Run: `rg -n "\`mqtt\`|\`nats\`|mosquitto|nats-server" e2e/simulators`

Expected: no matches in active simulator docs/code paths.

