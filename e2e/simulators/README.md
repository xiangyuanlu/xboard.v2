# E2E Protocol Simulators

This module implements the in-house protocol simulators required by
`e2e/E2E-前置资产清单.md` §2. One static binary (`bin/simctl`) hosts every
simulator as a plugin: `modbus`, `snmp`, `santak`, `lecs`.

---

## 1. What's in the box

| Driver | Shape | Implementation | Transports | Status |
|---|---|---|---|---|
| `modbus` | TCP + RTU slave | Go, [`tbrandon/mbserver`](https://github.com/tbrandon/mbserver) | `tcp`, `rtu` (socat pty on Linux) | ✅ |
| `snmp`   | v1/v2c agent + Trap sender | Go, [`slayercat/GoSNMPServer`](https://github.com/slayercat/GoSNMPServer) + [`gosnmp/gosnmp`](https://github.com/gosnmp/gosnmp) | UDP | ✅ |
| `santak` | MEGA-tec style UPS | Go, custom ASCII framing (see `plugins/santak`) | `tcp`, `serial` | ✅ |
| `lecs`   | 0x7E/0x0D ASCII-hex | Go, custom framing mirroring `drivers/lecs/protocol/lecs_packet.cpp` | `tcp`, `serial` | ✅ |

### Library selection — rationale

- **`tbrandon/mbserver`** is the only pure-Go library that exposes both
  Modbus TCP and RTU server endpoints with register-level handlers and
  per-function-code overrides — exactly what fault injection needs.
  We wrap it so writes propagate into our shared pointstore.
- **`slayercat/GoSNMPServer`** is the only Go SNMP *agent* (server-side)
  that implements v1/v2c and lets you register handlers per OID. The
  sibling `gosnmp/gosnmp` handles SNMP clients and Trap emission, which
  we reuse in `POST /v1/snmp/trap`.
- **Santak / LECS** have no off-the-shelf Go implementations. Both are
  proprietary ASCII protocols with small surface area, so we re-implement
  them directly, cross-checking against the C++ drivers in
  `drivers/santak` and `drivers/lecs`.
- Runtime defaults come from `configs/*.yaml`. `run.sh start` forwards the
  corresponding `--config-file` (or, for Santak, the command-profile
  `--config`) and then layers env / CLI overrides on top.

---

## 2. Quick start

```bash
# 1. Build once per checkout
cd e2e/simulators
bash scripts/build.sh          # produces bin/simctl

# 2. Launch a simulator (picks up .sim.json produced by pointtable2xlsx)
SIM_POINTS=../examples/demo.sim.json bash modbus/run.sh start
# → prints ctrl addr, pid, log path and writes .run/modbus.meta

# 3. Introspect / mutate
bash modbus/run.sh get-status
bash modbus/run.sh inject-fault '{"error_rate": 30}'
curl -s localhost:8081/v1/points/0x03/40001

# 4. Tear down
bash modbus/run.sh stop
```

### Runtime prerequisites

- Go 1.22+ (for `scripts/build.sh`; produced binary is static, CGO off)
- `curl` in `$PATH` (used by `run.sh`)
- `jq` or `python3` optional for pretty `get-status` output
- `socat` + Linux `/dev/pts` for Modbus RTU / Santak-serial / LECS-serial

### Talking to `pointtable2xlsx`

Each case in `e2e/cases/` generates a `.sim.json` sidecar. Feed it to the
simulator via `SIM_POINTS`; the control plane's `POST /v1/points/reload`
re-reads the same path at runtime.

```bash
go run ./e2e/tools/pointtable2xlsx \
    --in  e2e/cases/modbus-basic.case.json \
    --out build/e2e/modbus-basic.xlsx       # emits .sim.json alongside

SIM_POINTS=build/e2e/modbus-basic.sim.json bash e2e/simulators/modbus/run.sh start
# ... run your tests ...
curl -X POST localhost:8081/v1/points/reload    # hot-reload after editing
bash e2e/simulators/modbus/run.sh stop
```

Address conventions the simulators honour (matches
`e2e/tools/pointtable2xlsx/internal/sim/emit.go`):

| Protocol | Address format in `.sim.json` |
|---|---|
| Modbus   | `<funcCode>/<register>` (e.g. `0x03/40001`) |
| SNMP     | OID string (e.g. `1.3.6.1.4.1.99999.1.1.0`) |
| Santak   | `<commandID>/<testPointCode>` (e.g. `Q1/0`) |
| LECS     | `<CID1:2hex>/<CID2:2hex>[/<cmdInfo>]` (e.g. `40/42/01`) |

---

## 3. `run.sh` contract

Every driver ships an `e2e/simulators/<driver>/run.sh` with this exact CLI:

```
run.sh start                   # idempotent; exits 0 when healthy
run.sh stop                    # idempotent; tolerates "not running"
run.sh inject-fault [json]     # forwards JSON to POST /v1/inject
                               #   body on stdin or as first arg
run.sh inject-fault --revert   # POST /v1/inject/revert
run.sh get-status              # GET /v1/status (pretty-printed)
```

Shared wiring lives in `scripts/common.sh`. Per-driver wrappers just set
four variables (`DRIVER`, `DEFAULT_CTRL_ADDR`, `DEFAULT_PLUGIN_FLAGS` and
optional overrides) and `source` it. State (pid, log, meta) lands under
`${SIM_RUN_DIR:-.run}/<driver>.{pid,log,meta}` so multiple simulators can
coexist on the same host.

Environment knobs common to all wrappers:

| Variable | Purpose |
|---|---|
| `SIM_POINTS`    | Path to `.sim.json` to load at startup |
| `SIM_CTRL_ADDR` | Override the HTTP control plane `[host]:port` (defaults differ per driver: 8081 modbus, 8082 snmp, 8083 santak, 8084 lecs) |
| `SIMCTL`        | Path to a prebuilt `simctl` binary (otherwise falls back to `bin/simctl`, then `go run ./cmd/simctl`) |
| `SIM_RUN_DIR`   | Where pid/log files live; defaults to `e2e/simulators/.run` |

Each wrapper exports additional driver-specific variables — see the first
few lines of each `run.sh`.

---

## 4. Fault injection cheat sheet

All in-house simulators accept `POST /v1/inject` with this shape:

```json
{
  "delay_ms":     100,      // constant delay applied to every reply
  "jitter_ms":    50,       // added random 0..jitter_ms ms
  "error_rate":   30,       // 0..100 = percent; 101..10000 = basis points
  "malform_rate": 10,       // same scale as error_rate
  "hang":         false,    // true → stop replying but keep socket open
  "crash_in_ms":  0         // >0 → schedule os.Exit(1) after N ms
}
```

Per-protocol behaviour when a decision fires:

| Protocol | Drop (hang) | Malform | Exception | Delay |
|---|---|---|---|---|
| Modbus | no reply | reply with corrupted payload (length byte flipped) | reply with exception code (`--exception-code`, default 0x04) | applied before reply |
| SNMP   | no reply | handler returns `NoSuchObject` (v1 NoSuchName) | handler returns `GenErr` | applied before reply |
| Santak | no reply | `(XXXXX\r` | `NAK\r` | applied before reply |
| LECS   | no reply | reply with last checksum byte flipped (Decode rejects) | reply with RTN != 0, zero-length DATA | applied before reply |

Quick recipes:

```bash
# 30% exception rate
bash modbus/run.sh inject-fault '{"error_rate": 30}'

# flaky link: 50ms ± 30ms delay, 10% malformed
bash snmp/run.sh   inject-fault '{"delay_ms":50,"jitter_ms":30,"malform_rate":10}'

# pulled cable (no reply forever)
bash lecs/run.sh   inject-fault '{"hang": true}'

# watchdog regression test
bash santak/run.sh inject-fault '{"crash_in_ms": 500}'

# revert everything (equivalent to Spec{})
bash modbus/run.sh inject-fault --revert
```

---

## 5. HTTP control plane

| Method & path | Purpose |
|---|---|
| `GET  /v1/health` | Readiness. Returns 200 only after the protocol listener is ready, 503 while the control plane is up but the protocol side is not yet accepting traffic. |
| `GET  /v1/status` | Uptime, point count, sim.json meta, active fault profile. |
| `POST /v1/inject` | Apply a `fault.Spec` JSON body. |
| `POST /v1/inject/revert` | Equivalent to `Spec{}`. |
| `GET  /v1/points` | Dump all points (sorted by address). |
| `GET  /v1/points/<addr>` | Fetch a single point. Wildcard path — `/` in address is preserved. |
| `PUT  /v1/points/<addr>` | `{"value": ...}` — set a point value live. |
| `POST /v1/points/reload` | Re-read the `.sim.json` file. |
| `POST /v1/shutdown` | Graceful stop (used by `run.sh stop`). |

Plugin-specific extensions:

| Path | Purpose |
|---|---|
| `POST /v1/snmp/trap` | Fire a SNMP Trap from the simulator to a collector (see `configs/snmp.yaml`). |

---

## 6. CI fragment (GitHub Actions-style)

```yaml
jobs:
  e2e-modbus:
    runs-on: ubuntu-22.04
    steps:
      - uses: actions/checkout@v4
      - uses: actions/setup-go@v5
        with: { go-version: '1.22.x' }
      - name: Build simulator
        working-directory: e2e/simulators
        run: bash scripts/build.sh
      - name: Generate point table + .sim.json
        run: go run ./e2e/tools/pointtable2xlsx \
                --in  e2e/cases/modbus-basic.case.json \
                --out build/e2e/modbus-basic.xlsx
      - name: Start simulator
        working-directory: e2e/simulators
        env:
          SIM_POINTS: ../../build/e2e/modbus-basic.sim.json
        run: bash modbus/run.sh start
      - name: Run xboard against simulator
        run: ./build/xboard --config configs/e2e-modbus.yaml --duration 30s
      - name: Fault matrix
        working-directory: e2e/simulators
        run: |
          bash modbus/run.sh inject-fault '{"error_rate": 30}'
          sleep 5
          bash modbus/run.sh inject-fault --revert
      - name: Stop
        if: always()
        working-directory: e2e/simulators
        run: bash modbus/run.sh stop
```

---

## 7. Known limitations

- **Modbus RTU requires Linux**: `go.bug.st/serial` drives `/dev/ttyS*`
  or `/dev/pts/*`. Windows COM ports are not a tested configuration for
  this module — use the TCP transport on Windows and switch to Linux /
  WSL for RTU coverage.
- **Santak-serial and LECS-serial** likewise depend on `/dev/pts`
  fixtures. Running them on macOS will work with real USB converters but
  our CI lanes only cover Linux.
- **SNMPv3** is not implemented (the production driver does not ship a
  contract for it; reopen if a product SKU does).
- **Write support for LECS** is stubbed — the plugin mirrors read-side
  framing only. Writes that the driver may emit are accepted and ACK'd
  with RTN=0 but not persisted. This matches how the xboard driver
  generally uses LECS (read-dominated telemetry).
- **No `:8080` collisions**: the default control-plane ports are
  distinct per driver (8081–8084) so launching every simulator at once
  for mixed-protocol tests Just Works.
