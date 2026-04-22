#!/usr/bin/env python3
"""self_heal_timing.py — measure xboard's fault-detect & recovery latency.

Given a xboard.jsonl trace and an intent.jsonl, emit:
  * fault_detect_latency_s: seconds between fault-on event and the first
    sample on (rid ∈ rids, src ∈ channels) with status != 1.
  * recovery_latency_s:     seconds between fault-off event and the first
    sample on (rid, src) with status == 1, *after* at least one status
    != 1 sample was observed (so we don't mis-count pre-fault samples).

The tool writes two JUnit tests (fault_detect_under_sla, recovery_under_sla)
so CI surfaces them individually.

This is strictly additive on top of status_verdict.py: a case can run both.

Usage:
  self_heal_timing.py \
      --trace xboard.jsonl --intent intent.jsonl \
      --rids e2e_tcp_1_1,e2e_tcp_1_2 \
      --channels http-collect,nats \
      --sla-fault 15 --sla-recovery 20 \
      --case mvp-b-r01 --out-dir /tmp/tcp-mvp/mvp-b-r01/reports/r01-timing

Exit code 0 iff both latencies exist AND are ≤ their SLA.
"""
from __future__ import annotations

import argparse
import json
import pathlib
import sys
from dataclasses import dataclass
from typing import Iterable


@dataclass
class Intent:
    fault_on_ts: float | None = None
    fault_off_ts: float | None = None


def load_intent(path: pathlib.Path) -> Intent:
    out = Intent()
    with path.open("r", encoding="utf-8") as fh:
        for line in fh:
            line = line.strip()
            if not line:
                continue
            try:
                ev = json.loads(line)
            except ValueError:
                continue
            et = ev.get("event")
            ts = float(ev.get("ts", 0.0))
            if et == "fault-on" and out.fault_on_ts is None:
                out.fault_on_ts = ts
            elif et == "fault-off" and out.fault_off_ts is None:
                out.fault_off_ts = ts
    return out


def iter_trace(
    path: pathlib.Path,
    channels: set[str] | None,
    rids: set[str] | None,
) -> Iterable[dict]:
    with path.open("r", encoding="utf-8") as fh:
        for line in fh:
            line = line.strip()
            if not line:
                continue
            try:
                ev = json.loads(line)
            except ValueError:
                continue
            if channels and ev.get("src") not in channels:
                continue
            if rids and ev.get("rid") not in rids:
                continue
            yield ev


def measure(trace: pathlib.Path, intent: Intent, channels, rids) -> dict:
    fault_detect_s: float | None = None
    recovery_s: float | None = None
    seen_bad_after_fault_on = False

    if intent.fault_on_ts is None:
        return {
            "error": "intent.jsonl missing fault-on event",
            "fault_detect_s": None,
            "recovery_s": None,
        }

    for ev in iter_trace(trace, channels, rids):
        ts = float(ev.get("ts", 0.0))
        st = ev.get("status")
        if ts < intent.fault_on_ts:
            continue
        if fault_detect_s is None and st is not None and st != 1:
            fault_detect_s = ts - intent.fault_on_ts
            seen_bad_after_fault_on = True
        if intent.fault_off_ts is not None and ts >= intent.fault_off_ts:
            if seen_bad_after_fault_on and st == 1 and recovery_s is None:
                recovery_s = ts - intent.fault_off_ts
                break
        else:
            if st is not None and st != 1:
                seen_bad_after_fault_on = True

    return {
        "fault_detect_s": fault_detect_s,
        "recovery_s": recovery_s,
    }


def run(args) -> int:
    trace = pathlib.Path(args.trace)
    intent = load_intent(pathlib.Path(args.intent))
    out_dir = pathlib.Path(args.out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)

    channels = {c.strip() for c in args.channels.split(",") if c.strip()} if args.channels else None
    rids = {r.strip() for r in args.rids.split(",") if r.strip()} if args.rids else None

    result = measure(trace, intent, channels, rids)
    if "error" in result:
        print(f"self_heal_timing: {result['error']}", file=sys.stderr)
        return 2

    fault_ok = result["fault_detect_s"] is not None and result["fault_detect_s"] <= args.sla_fault
    rec_ok = result["recovery_s"] is not None and result["recovery_s"] <= args.sla_recovery

    summary = {
        "case": args.case,
        "fault_on_ts": intent.fault_on_ts,
        "fault_off_ts": intent.fault_off_ts,
        "fault_detect_s": result["fault_detect_s"],
        "recovery_s": result["recovery_s"],
        "sla_fault": args.sla_fault,
        "sla_recovery": args.sla_recovery,
        "fault_ok": fault_ok,
        "recovery_ok": rec_ok,
    }
    (out_dir / "summary.json").write_text(
        json.dumps(summary, indent=2, ensure_ascii=False), encoding="utf-8"
    )

    tests = 2
    failures = (0 if fault_ok else 1) + (0 if rec_ok else 1)
    xml = [
        '<?xml version="1.0" encoding="UTF-8"?>',
        f'<testsuite name="self-heal-timing.{args.case}" tests="{tests}" failures="{failures}">',
    ]

    def _case(name: str, ok: bool, measured, sla):
        xml.append(f'  <testcase classname="{args.case}" name="{name}">')
        if not ok:
            if measured is None:
                msg = "latency not measurable (no qualifying sample)"
            else:
                msg = f"measured {measured:.2f}s exceeds SLA {sla}s"
            xml.append(
                f'    <failure message="{msg}"><![CDATA[{json.dumps(summary, ensure_ascii=False)}]]></failure>'
            )
        xml.append("  </testcase>")

    _case("fault_detect_under_sla", fault_ok, result["fault_detect_s"], args.sla_fault)
    _case("recovery_under_sla", rec_ok, result["recovery_s"], args.sla_recovery)
    xml.append("</testsuite>")
    (out_dir / "junit.xml").write_text("\n".join(xml) + "\n", encoding="utf-8")

    fd = result["fault_detect_s"]
    rv = result["recovery_s"]
    fd_s = f"{fd:.2f}s" if fd is not None else "n/a"
    rv_s = f"{rv:.2f}s" if rv is not None else "n/a"
    print(
        f"[{args.case}] fault_detect={fd_s} (sla≤{args.sla_fault}s, {'OK' if fault_ok else 'FAIL'})  "
        f"recovery={rv_s} (sla≤{args.sla_recovery}s, {'OK' if rec_ok else 'FAIL'})"
    )
    return 0 if fault_ok and rec_ok else 1


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("--trace", required=True)
    p.add_argument("--intent", required=True)
    p.add_argument("--case", required=True)
    p.add_argument("--out-dir", required=True)
    p.add_argument("--channels", default="http-collect,nats")
    p.add_argument("--rids", help="comma-separated rid whitelist")
    p.add_argument("--sla-fault", type=float, default=15.0)
    p.add_argument("--sla-recovery", type=float, default=20.0)
    args = p.parse_args()
    return run(args)


if __name__ == "__main__":
    sys.exit(main())
