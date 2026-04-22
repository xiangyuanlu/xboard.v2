#!/usr/bin/env bash
# Strip CRLF from every text file we just uploaded via put-dir (sftp.put is
# byte-exact and does NOT translate line endings).

set -euo pipefail

cd /root/e2e-run

echo "=== files with CR before fix ==="
grep -rl $'\r' deploy || true

echo "=== stripping CR ==="
# Only touch text-like extensions to avoid mangling binaries accidentally
find deploy -type f \( \
  -name '*.sh' -o \
  -name '*.py' -o \
  -name '*.json' -o \
  -name '*.yaml' -o \
  -name '*.yml' -o \
  -name 'Dockerfile*' \
  \) -print0 | xargs -0 sed -i 's/\r$//'

echo "=== files with CR after fix ==="
grep -rl $'\r' deploy || echo "(none)"

echo "=== perms on bootstrap ==="
chmod +x deploy/scripts/*.sh || true
ls -l deploy/scripts/
