#!/usr/bin/env bash
set -eu
docker run --rm --entrypoint='' xboard-e2e:local sh -c '
  echo "---top of lib/---"
  find /opt/app/lib -maxdepth 2 -type d
  echo "---linux_amd64/libsystem_centos/---"
  ls -la /opt/app/lib/linux_amd64/libsystem_centos/ 2>&1 | head -50
  echo "---linux_amd64/libsystem*---"
  ls /opt/app/lib/linux_amd64/ 2>&1
  echo "---looking for ld-linux---"
  find /opt/app -name "ld-linux*" -o -name "libstdc++*" 2>/dev/null | head -20
'
