#!/usr/bin/env bash
set -eu
docker run --rm --entrypoint='' xboard-e2e:local sh -c '
  echo "---binary---"
  ls -la /opt/app/bin/ 2>&1
  echo "---readelf interp---"
  for b in /opt/app/bin/xboard.v2; do
      head -c4 "$b" | od -c | head -1
      echo "size: $(stat -c %s "$b" 2>/dev/null || wc -c < "$b")"
      # first find the interpreter from the binary itself using readelf/strings
      strings "$b" 2>/dev/null | grep -E "^/lib.*ld-.*so" | head -3
  done
  echo "---lib deps---"
  for b in /opt/app/bin/xboard.v2; do
      # crude: use readelf if available, else grep strings of NEEDED
      (command -v readelf >/dev/null && readelf -d "$b" 2>/dev/null | grep NEEDED) || strings "$b" | grep -E "libappmgr|libiconv|libplatform_pkg|libstdc" | head -10
  done
  echo "---/lib---"
  ls /lib 2>&1 | head -40
  echo "---/opt/app/lib---"
  find /opt/app/lib -maxdepth 2 -type f 2>&1 | head -40
  echo "---libappmgr?---"
  find / -name "libappmgr.so" 2>/dev/null | head -5
  echo "---libiconv?---"
  find / -name "libiconv.so*" 2>/dev/null | head -5
'
