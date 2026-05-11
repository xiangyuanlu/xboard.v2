#!/bin/sh
set -e
TRACE=/tmp/e2e-mvp-report/xboard.jsonl
echo "===== source counts ====="
python3 - <<'PY'
import json, collections, sys
src = collections.Counter()
has_value = collections.Counter()
rids = collections.Counter()
messages = collections.Counter()
with open('/tmp/e2e-mvp-report/xboard.jsonl') as f:
    for line in f:
        line = line.strip()
        if not line:
            continue
        try:
            rec = json.loads(line)
        except Exception:
            continue
        s = rec.get('src', '?')
        src[s] += 1
        if rec.get('value') is not None:
            has_value[s] += 1
            if rec.get('rid'):
                rids[(s, rec['rid'])] += 1
        elif rec.get('reason'):
            messages[(s, rec['reason'][:60])] += 1
print('[src]')
for k, v in src.most_common():
    print(f'  {k:15} total={v:6}  with_value={has_value.get(k,0):6}')
print('\n[sample rid histogram for events with value]')
for (s, rid), v in rids.most_common(20):
    print(f'  {s:15} rid={rid:20} count={v}')
print('\n[top reason messages]')
for (s, msg), v in messages.most_common(10):
    print(f'  {s:15} [{v:5}x] {msg}')
PY

echo
echo "===== first success http-collect sample ====="
grep -n '"src":"http-collect"' /tmp/e2e-mvp-report/xboard.jsonl | grep -v '"reason"' | head -3

echo
echo "===== first success nats sample ====="
grep -n '"src":"nats"' /tmp/e2e-mvp-report/xboard.jsonl | grep -v 'decode failed' | head -3

echo
echo "===== timeline.html size / summary.json size ====="
ls -la /tmp/e2e-mvp-report/modbus-tcp-smoke/
