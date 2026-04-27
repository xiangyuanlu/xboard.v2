# modbus-basic — MVP E2E case

This is the canary for the whole dataflow assertion pipeline. It walks
xboard through the full lifecycle:

1. **Cold boot** — xboard starts against a Modbus/TCP simulator
   publishing `TEMP=30.5`, `VOLT=10.0`. During the first convergence
   window xboard may serve placeholder zeros / `UnKown`; assertions
   ignore this region.
2. **Steady state** — All four xboard output channels should agree on
   `TEMP=30.5, VOLT=10.0` (later `42.0` after the first PUT).
3. **Fault injection** — `drop_rate:100` on simctl. xboard should stop
   advancing `TEMP`, and (nightly only) downgrade `quality` from `Good`
   to `OldData`.
4. **Recovery** — After `revert`, xboard re-converges to the live value.
   L6 reports the p50/p95/p99 recovery latency.
5. **Post-recovery push** — A second SetValue confirms the pipeline is
   still end-to-end live.

## Layout

```
modbus-basic.sim.json   # simctl loads this via --points
case_test.go            # Go test using e2e/testcases/framework
run.sh                  # boots simctl + asserter (+ xboard) and runs go test
work/                   # per-run logs, sim.jsonl, intent.jsonl, xboard.jsonl, reports/
```

## Running

```
cd e2e/testcases/modbus-basic
# 1) Start xboard externally (CMake build) pointed at 127.0.0.1:1502 modbus server,
#    MQTT broker 127.0.0.1:1883 and NATS 127.0.0.1:4222.
#    OR let run.sh do it by setting XBOARD_CMD:
XBOARD_CMD='./build/xboard --config tests/configs/modbus-basic.yaml' \
  ./run.sh
```

Output artefacts land in `work/reports/modbus-basic/`:

- `junit.xml` — GitHub Actions / GitLab CI ingest
- `summary.json` — machine post-processing, per-layer counters
- `timeline.html` — browser-open view with lanes for intent / sim / xboard

## Knobs

| Env | Default | Purpose |
|-----|---------|---------|
| `XBOARD_E2E` | unset | Must be `1` for the Go test to actually run; otherwise skipped (safe in `go test ./...`) |
| `ASSERT_MODE` | `ci` | `ci` gates on L1/L2/L4/L5; `nightly` additionally gates on L3/L6 |
| `CONVERGE_MS` | `8000` | Wait between a SetValue/InjectFault and the next assertion — lift this if your CI box is slow |
| `SIMCTL_URL` | `http://127.0.0.1:7600` | Override if simctl is bound elsewhere |
| `XBOARD_HTTP` | `http://127.0.0.1:8990` | xboard's ApiApp HTTP base URL |
| `XBOARD_MQTT` | `tcp://127.0.0.1:1883` | MQTT broker xboard publishes to |
| `XBOARD_NATS` | `nats://127.0.0.1:4222` | NATS server xboard publishes to |
| `XBOARD_CMD` | unset | If set, `run.sh` boots xboard with this command; else assumes user pre-started it |
| `ASSERTER_BIN` | `../../asserter/bin/asserter` | Pre-built asserter binary; auto-built by `run.sh` |

## Known limitations

- The Windows/PowerShell equivalent of `run.sh` isn't scripted yet; on
  Windows start the three sidecars manually and run `go test` with the
  env vars above.
- xboard build is NOT automated by this script — the main project uses
  CMake; this case assumes the binary already exists.
