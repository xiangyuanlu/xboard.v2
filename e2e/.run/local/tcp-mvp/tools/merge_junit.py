#!/usr/bin/env python3
"""merge_junit.py — combine every per-case JUnit XML into one roll-up.

Finds each `junit.xml` under an input root, parses `<testsuite>` elements,
and stitches them into one `<testsuites>` envelope. Aggregated totals are
recomputed rather than trusted so that CI surfaces the same numbers as
`cat */junit.xml | grep -c failure` would.

Usage:
    merge_junit.py \\
        --in-dir /root/e2e-run/artifacts/tcp-mvp \\
        --out    /root/e2e-run/artifacts/tcp-mvp/junit-roll-up.xml

Assumes xml.etree in stdlib (no lxml needed) — every JUnit produced by
this repo (asserter verify + status_verdict.py) is small and simple.
"""
from __future__ import annotations

import argparse
import pathlib
import sys
import xml.etree.ElementTree as ET


def merge(in_dir: pathlib.Path, out_path: pathlib.Path) -> int:
    if not in_dir.is_dir():
        print(f"merge_junit: {in_dir} is not a directory", file=sys.stderr)
        return 2

    suites: list[ET.Element] = []
    totals = {"tests": 0, "failures": 0, "errors": 0, "skipped": 0, "time": 0.0}
    seen = set()

    for junit in sorted(in_dir.rglob("junit.xml")):
        if junit in seen:
            continue
        seen.add(junit)
        try:
            tree = ET.parse(junit)
        except ET.ParseError as e:
            print(f"merge_junit: skipping {junit}: {e}", file=sys.stderr)
            continue
        root = tree.getroot()
        # Some producers wrap in <testsuites>, others emit a single
        # <testsuite>. Normalise.
        if root.tag == "testsuites":
            leaves = list(root.findall("testsuite"))
        elif root.tag == "testsuite":
            leaves = [root]
        else:
            print(f"merge_junit: {junit}: unknown root <{root.tag}>", file=sys.stderr)
            continue

        for suite in leaves:
            # Disambiguate suite names by path relative to in_dir (keeps
            # CI's tree view readable when a case has both asserter and
            # status-verdict JUnits).
            rel = junit.relative_to(in_dir).parent.as_posix()
            prefix = rel.replace("/", ".") if rel and rel != "." else ""
            base = suite.get("name", "unnamed")
            suite.set("name", f"{prefix}.{base}" if prefix else base)

            totals["tests"] += int(suite.get("tests", 0) or 0)
            totals["failures"] += int(suite.get("failures", 0) or 0)
            totals["errors"] += int(suite.get("errors", 0) or 0)
            totals["skipped"] += int(suite.get("skipped", 0) or 0)
            try:
                totals["time"] += float(suite.get("time", 0) or 0)
            except ValueError:
                pass
            suites.append(suite)

    out_root = ET.Element(
        "testsuites",
        {
            "name": "tcp-mvp",
            "tests": str(totals["tests"]),
            "failures": str(totals["failures"]),
            "errors": str(totals["errors"]),
            "skipped": str(totals["skipped"]),
            "time": f"{totals['time']:.3f}",
        },
    )
    for suite in suites:
        out_root.append(suite)

    out_path.parent.mkdir(parents=True, exist_ok=True)
    tree = ET.ElementTree(out_root)
    try:
        ET.indent(tree, space="  ")  # py3.9+
    except AttributeError:
        pass
    tree.write(out_path, encoding="utf-8", xml_declaration=True)

    print(
        f"merge_junit: {len(suites)} suites  "
        f"tests={totals['tests']}  failures={totals['failures']}  "
        f"errors={totals['errors']}  → {out_path}"
    )
    return 0 if totals["failures"] == 0 and totals["errors"] == 0 else 1


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("--in-dir", required=True)
    p.add_argument("--out", required=True)
    args = p.parse_args()
    return merge(pathlib.Path(args.in_dir), pathlib.Path(args.out))


if __name__ == "__main__":
    sys.exit(main())
