#!/usr/bin/env python3
"""status_verdict.py — status-field window verdict for Modbus TCP MVP cases.

xboard's `/collect/value` (and the nested nats north payload) carries a
per-spot `status` field:

  * 1  → spot healthy; last read succeeded within `status_rule`'s window
  * 0  → spot unhealthy (device unreachable, timeout, 3x retries exhausted)
  * 255→ board never loaded / severe internal state (rare; seen in
         `collect_app.cc:1634`)

The asserter's L1 layer cares about *values*; it doesn't assert on `status`
directly. This CLI fills that gap.

### Spec grammar

    WINDOWS := WINDOW ( ( '|' | ';' ) WINDOW )*
    WINDOW  := LABEL '=' RANGE OP
    LABEL   := [A-Za-z0-9_-]+
    RANGE   := INT ':' INT           # seconds relative to case-start
    OP      := ('==' | '!=') INT     # per-sample predicate

A single `WINDOW` **passes** when every sample of every considered
(rid, channel) inside `[case_start + tA, case_start + tB]` satisfies `OP`.
At least one sample is required — a silent window fails with
`no status samples`.

### Typical specs

    # F05 (network partition)
    "baseline=0:20 ==1 | fault=25:50 !=1 | recovery=55:120 ==1"

    # R02 (no cross-talk on e2e_tcp_2 while e2e_tcp_1 is partitioned)
    "steady=0:120 ==1"  --rid e2e_tcp_2_1,e2e_tcp_2_2

### Outputs

    <out-dir>/junit.xml       JUnit with one <testcase> per label
    <out-dir>/summary.json    {case, windows:[{label, passed, samples, failures}]}

Exit code 0 iff all windows pass.
"""
from __future__ import annotations

import argparse
import json
import os
import pathlib
import re
import sys
from dataclasses import dataclass, field
from typing import Any, Iterable

WINDOW_RE = re.compile(
    r"""^\s*
        (?P<label>[A-Za-z0-9_-]+)
        \s*=\s*
        (?P<a>\d+)\s*:\s*(?P<b>\d+)
        \s+(?P<op>==|!=)\s*(?P<val>-?\d+)
        \s*$""",
    re.VERBOSE,
)


@dataclass
class Window:
    label: str
    t_start: float  # epoch seconds, inclusive
    t_end: float  # epoch seconds, inclusive
    op: str  # '==' | '!='
    expected: int
    samples: int = 0
    failures: list[dict[str, Any]] = field(default_factory=list)

    @property
    def passed(self) -> bool:
        return self.samples > 0 and not self.failures

    def judge(self, ev: dict[str, Any]) -> None:
        st = ev.get("status")
        if st is None:
            return
        self.samples += 1
        ok = (self.op == "==" and st == self.expected) or (
            self.op == "!=" and st != self.expected
        )
        if not ok:
            self.failures.append(
                {
                    "ts": ev.get("ts"),
                    "src": ev.get("src"),
                    "rid": ev.get("rid"),
                    "status": st,
                    "value": ev.get("value"),
                }
            )


def parse_spec(raw: str, case_start: float) -> list[Window]:
    if not raw:
        raise ValueError("empty --spec")
    windows = []
    # Accept '|' or ';' as separators so users can embed spec in shell
    # double-quoted strings without wrestling the pipe.
    for chunk in re.split(r"[|;]", raw):
        chunk = chunk.strip()
        if not chunk:
            continue
        m = WINDOW_RE.match(chunk)
        if not m:
            raise ValueError(f"bad window spec: {chunk!r}")
        a, b = int(m["a"]), int(m["b"])
        if a > b:
            raise ValueError(f"window {m['label']} has tA ({a}) > tB ({b})")
        windows.append(
            Window(
                label=m["label"],
                t_start=case_start + a,
                t_end=case_start + b,
                op=m["op"],
                expected=int(m["val"]),
            )
        )
    if not windows:
        raise ValueError("no windows parsed from --spec")
    return windows


def find_case_start(intent_path: pathlib.Path) -> float:
    with intent_path.open("r", encoding="utf-8") as fh:
        for line in fh:
            line = line.strip()
            if not line:
                continue
            try:
                ev = json.loads(line)
            except ValueError:
                continue
            if ev.get("event") == "case-start":
                return float(ev["ts"])
    raise ValueError(f"no case-start event in {intent_path}")


def iter_trace(
    trace_path: pathlib.Path,
    channels: set[str] | None,
    rids: set[str] | None,
) -> Iterable[dict[str, Any]]:
    with trace_path.open("r", encoding="utf-8") as fh:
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


def run(args: argparse.Namespace) -> int:
    trace = pathlib.Path(args.trace)
    intent = pathlib.Path(args.intent) if args.intent else None
    out_dir = pathlib.Path(args.out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)

    if args.case_start is not None:
        case_start = float(args.case_start)
    elif intent:
        case_start = find_case_start(intent)
    else:
        print("status_verdict: --case-start or --intent required", file=sys.stderr)
        return 2

    channels = {c.strip() for c in args.channels.split(",") if c.strip()} if args.channels else None
    rids = {r.strip() for r in args.rids.split(",") if r.strip()} if args.rids else None

    try:
        windows = parse_spec(args.spec, case_start)
    except ValueError as e:
        print(f"status_verdict: {e}", file=sys.stderr)
        return 2

    for ev in iter_trace(trace, channels, rids):
        ts = ev.get("ts")
        if ts is None:
            continue
        ts = float(ts)
        for w in windows:
            if w.t_start <= ts <= w.t_end:
                w.judge(ev)

    summary = {
        "case": args.case,
        "case_start": case_start,
        "spec": args.spec,
        "channels": sorted(channels) if channels else None,
        "rids": sorted(rids) if rids else None,
        "windows": [
            {
                "label": w.label,
                "passed": w.passed,
                "op": f"status {w.op} {w.expected}",
                "t_start": w.t_start,
                "t_end": w.t_end,
                "samples": w.samples,
                "failures": w.failures[:20],  # cap for readability
                "failure_count": len(w.failures),
            }
            for w in windows
        ],
    }
    summary["passed"] = all(w.passed for w in windows)
    (out_dir / "summary.json").write_text(
        json.dumps(summary, indent=2, ensure_ascii=False), encoding="utf-8"
    )
    (out_dir / "junit.xml").write_text(render_junit(args.case, windows), encoding="utf-8")

    for w in windows:
        badge = "OK " if w.passed else "FAIL"
        reason = ""
        if not w.passed:
            if w.samples == 0:
                reason = "no status samples"
            else:
                reason = f"{len(w.failures)}/{w.samples} samples failed"
        print(
            f"[{badge}] {args.case}.{w.label} status {w.op} {w.expected}  "
            f"samples={w.samples}  {reason}"
        )

    return 0 if summary["passed"] else 1


def render_junit(case_id: str, windows: list[Window]) -> str:
    """Render a minimal JUnit XML. Each window is a <testcase>; a failed
    window gets a <failure> child carrying the first few offending samples
    so CI surfaces enough context without linking to summary.json.
    """
    total = len(windows)
    failures = sum(1 for w in windows if not w.passed)
    xml = [
        '<?xml version="1.0" encoding="UTF-8"?>',
        f'<testsuite name="status-verdict.{case_id}" tests="{total}" failures="{failures}">',
    ]
    for w in windows:
        name = f"{w.label}.status-{w.op}-{w.expected}"
        xml.append(f'  <testcase classname="{case_id}" name="{name}">')
        if not w.passed:
            msg = "no status samples" if w.samples == 0 else f"{len(w.failures)}/{w.samples} failed"
            sample_lines = "\n".join(json.dumps(f, ensure_ascii=False) for f in w.failures[:10])
            # CDATA-safe ']]>' is improbable in status strings but escape just in case.
            sample_lines = sample_lines.replace("]]>", "]]]]><![CDATA[>")
            xml.append(f'    <failure message="{_xml_attr(msg)}"><![CDATA[{sample_lines}]]></failure>')
        xml.append("  </testcase>")
    xml.append("</testsuite>")
    return "\n".join(xml) + "\n"


def _xml_attr(s: str) -> str:
    return s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;").replace('"', "&quot;")


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("--trace", required=True, help="xboard.jsonl for this case")
    p.add_argument("--intent", help="intent.jsonl (used to look up case-start ts)")
    p.add_argument("--case-start", type=float, help="epoch seconds; alternative to --intent")
    p.add_argument("--case", required=True, help="case id (used in JUnit classname)")
    p.add_argument("--out-dir", required=True, help="directory to write junit.xml + summary.json")
    p.add_argument("--spec", required=True, help="window spec; see docstring")
    p.add_argument(
        "--channels",
        default="http-collect,nats",
        help="comma-separated channel whitelist (default: http-collect,nats)",
    )
    p.add_argument("--rids", help="optional comma-separated rid whitelist")
    args = p.parse_args()
    return run(args)


if __name__ == "__main__":
    sys.exit(main())
