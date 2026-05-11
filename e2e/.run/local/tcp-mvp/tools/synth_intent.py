#!/usr/bin/env python3
"""synth_intent.py — build an intent.jsonl from a declarative spec.

lib.sh already emits intents inline via `_emit_intent` (see
`e2e/.run/local/tcp-mvp/lib.sh`), which is fine for scripts that drive
fault injection live. This CLI fills two other use cases:

  1. A-class cases that don't inject any fault — the whole timeline is
     known up front, so we can synthesise intent.jsonl once and stop
     worrying about racing case_init / expect emissions against the
     asserter's polling loop.

  2. Go testcases (the `bench_tools/Gotest.v2` side of the pipeline)
     that want a stable off-the-shelf intent generator without porting
     the bash emitter.

Schema of the emitted file matches the records written by lib.sh:

    {"ts": <epoch_seconds>, "src": "intent",
     "event": "case-start" | "expect" | "fault-on" | "fault-off" | "case-end",
     "rid": "...", "value": ..., "channel": "...",
     "extra": {"type": "...", ...}}

Invocation:

    python3 synth_intent.py \
        --case mvp-a-01 \
        --anchor now \
        --out /tmp/tcp-mvp/mvp-a-01/intent.jsonl \
        --event 'case-start@0' \
        --expect 'e2e_tcp_1_1=23' \
        --expect 'e2e_tcp_1_2=55' \
        --event 'case-end@30'

or, for structured timelines:

    python3 synth_intent.py --spec case.json --out intent.jsonl

where `case.json` is:

    {
      "case": "mvp-a-01",
      "anchor": "now" | <float epoch>,
      "expects": [{"rid": "e2e_tcp_1_1", "value": 23}, ...],
      "events": [
        {"t": 0,  "event": "case-start"},
        {"t": 30, "event": "fault-on",  "rid": "e2e_tcp_1",
                   "extra": {"type": "container-stop"}},
        {"t": 45, "event": "fault-off", "rid": "e2e_tcp_1",
                   "extra": {"type": "container-stop"}},
        {"t": 90, "event": "case-end"}
      ]
    }
"""
from __future__ import annotations

import argparse
import json
import pathlib
import sys
import time
from typing import Any


def _number_or_string(raw: str) -> Any:
    try:
        if "." in raw:
            return float(raw)
        return int(raw)
    except ValueError:
        return raw


def _event_record(anchor: float, t: float, event: str, **fields: Any) -> dict[str, Any]:
    rec: dict[str, Any] = {"ts": round(anchor + t, 3), "src": "intent", "event": event}
    extra = fields.pop("extra", None) or {}
    for k, v in list(fields.items()):
        if v is None:
            fields.pop(k, None)
    rec.update({k: v for k, v in fields.items() if v is not None})
    if extra:
        rec["extra"] = extra
    return rec


def from_spec_file(path: pathlib.Path, anchor_override: float | None) -> tuple[str, list[dict[str, Any]]]:
    raw = json.loads(path.read_text(encoding="utf-8"))
    case_id = raw.get("case", "")
    if anchor_override is not None:
        anchor = float(anchor_override)
    else:
        anchor_raw = raw.get("anchor", "now")
        anchor = time.time() if anchor_raw == "now" else float(anchor_raw)
    records: list[dict[str, Any]] = []
    for exp in raw.get("expects", []):
        records.append(
            _event_record(
                anchor, 0.0, "expect",
                rid=exp["rid"], value=exp.get("value"),
            )
        )
    for ev in raw.get("events", []):
        t = float(ev.get("t", 0.0))
        event = ev["event"]
        rec_kwargs = {
            "rid": ev.get("rid"),
            "value": ev.get("value"),
            "channel": ev.get("channel"),
            "extra": ev.get("extra"),
        }
        records.append(_event_record(anchor, t, event, **rec_kwargs))
    # Ensure the list is time-ordered (expects are anchored at t=0 so they
    # will sort before any later event naturally).
    records.sort(key=lambda r: r["ts"])
    return case_id, records


def from_flags(args: argparse.Namespace) -> tuple[str, list[dict[str, Any]]]:
    if args.anchor == "now":
        anchor = time.time()
    else:
        try:
            anchor = float(args.anchor)
        except ValueError:
            raise SystemExit(f"--anchor must be 'now' or a float epoch; got {args.anchor!r}")
    records: list[dict[str, Any]] = []
    # expects are all anchored at t=0 (before any event-specific delay).
    for exp in args.expect:
        if "=" not in exp:
            raise SystemExit(f"--expect must be RID=VALUE; got {exp!r}")
        rid, _, val = exp.partition("=")
        records.append(
            _event_record(anchor, 0.0, "expect", rid=rid, value=_number_or_string(val))
        )
    # events: name[@t] [key=val...]
    for raw in args.event:
        parts = raw.split()
        head = parts[0]
        fields = {}
        for kv in parts[1:]:
            if "=" not in kv:
                continue
            k, _, v = kv.partition("=")
            fields[k] = _number_or_string(v)
        if "@" in head:
            name, _, tt = head.partition("@")
            t = float(tt)
        else:
            name, t = head, 0.0
        extra = {k: v for k, v in fields.items() if k not in {"rid", "value", "channel"}}
        records.append(
            _event_record(
                anchor, t, name,
                rid=fields.get("rid"),
                value=fields.get("value"),
                channel=fields.get("channel"),
                extra=extra or None,
            )
        )
    records.sort(key=lambda r: r["ts"])
    return args.case or "", records


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("--out", required=True, help="target intent.jsonl path")
    p.add_argument("--spec", help="structured JSON spec (see docstring)")
    p.add_argument("--case", default="", help="case id (ignored if --spec provides 'case')")
    p.add_argument("--anchor", default="now", help="'now' or an epoch seconds float")
    p.add_argument(
        "--expect",
        action="append",
        default=[],
        metavar="RID=VALUE",
        help="declare a steady expect pair; may be passed multiple times",
    )
    p.add_argument(
        "--event",
        action="append",
        default=[],
        metavar="'NAME[@T] key=val...'",
        help="add a timeline event (case-start, fault-on, fault-off, case-end)",
    )
    args = p.parse_args()

    if args.spec:
        case_id, records = from_spec_file(
            pathlib.Path(args.spec),
            anchor_override=None if args.anchor == "now" else float(args.anchor),
        )
        if not args.case:
            args.case = case_id
    else:
        if not (args.expect or args.event):
            print("synth_intent: need --spec or at least one --expect / --event", file=sys.stderr)
            return 2
        _, records = from_flags(args)

    out_path = pathlib.Path(args.out)
    out_path.parent.mkdir(parents=True, exist_ok=True)
    with out_path.open("w", encoding="utf-8") as fh:
        for rec in records:
            fh.write(json.dumps(rec, ensure_ascii=False) + "\n")

    print(f"synth_intent: wrote {len(records)} events to {out_path}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
