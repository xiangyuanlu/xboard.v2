#!/usr/bin/env bash
set -eu
docker run --rm --entrypoint='' xboard-e2e:local sh -c '
  echo "---interp string in ELF---"
  strings /opt/app/bin/xboard.v2 | head -5
  echo "---elf interp segment (od -c)---"
  dd if=/opt/app/bin/xboard.v2 bs=1 count=256 skip=4096 2>/dev/null | od -c | head -3 || true
  echo "---directly invoke ld-linux-x86-64.so.2---"
  /lib/ld-linux-x86-64.so.2 --version 2>&1 | head -3 || true
  echo "---try running xboard directly---"
  ls -la /opt/app/bin/xboard.v2
  /opt/app/bin/xboard.v2 --help 2>&1 | head -10 || true
  echo "---try via full linker---"
  /lib/ld-linux-x86-64.so.2 /opt/app/bin/xboard.v2 --help 2>&1 | head -20 || true
  echo "---fetch INTERP via readelf -l---"
  readelf -l /opt/app/bin/xboard.v2 2>&1 | grep -A1 INTERP | head -4 || true
'
