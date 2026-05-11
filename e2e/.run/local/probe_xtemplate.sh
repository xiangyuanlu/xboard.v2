#!/usr/bin/env bash
set -u
IMG="192.168.3.175:5000/xtemplate.v2:1.8.1"

echo "--PULL $IMG--"
docker pull "$IMG" 2>&1 | tail -3

echo "--INSPECT--"
docker inspect "$IMG" --format 'Cmd={{.Config.Cmd}}
Entry={{.Config.Entrypoint}}
Volumes={{range $k, $v := .Config.Volumes}}{{$k}} {{end}}' 2>&1 | head -20

echo "--TOP FS--"
docker run --rm --entrypoint sh "$IMG" -c 'ls -la / 2>&1 | head -30; echo ==OPT==; ls -la /opt 2>/dev/null; echo ==DATA==; find /opt/data -maxdepth 4 -type d 2>/dev/null | head -40; echo ==XTEMPLATE==; find / -maxdepth 5 -type d -name "xtemplate*" 2>/dev/null | head -20' 2>&1 | head -120

echo "--MODBUS SUBTREE--"
docker run --rm --entrypoint sh "$IMG" -c '
  ROOT=$(find / -maxdepth 5 -type d -name "xtemplate.v2" 2>/dev/null | head -1)
  echo "ROOT=$ROOT"
  [ -z "$ROOT" ] && exit 0
  echo ==TREE==
  find "$ROOT" -maxdepth 3 -type d | head -40
  echo ==DRIVERS==
  ls "$ROOT/drivers" 2>&1 | head -30
  echo ==PROTOCOL==
  ls "$ROOT/protocol" 2>&1 | head -30
  echo ==FIRST-MODBUS-DRIVER==
  DRV=$(ls "$ROOT/drivers" 2>/dev/null | grep -i modbus | head -1)
  echo "DRV=$DRV"
  if [ -n "$DRV" ]; then
    ls "$ROOT/drivers/$DRV" 2>&1 | head -20
    for f in "$ROOT/drivers/$DRV"/*.json "$ROOT/drivers/$DRV"/*.xlsx; do
      [ -e "$f" ] && echo "### $f"; [ -e "$f" ] && ls -la "$f"
    done
  fi
' 2>&1 | head -100
