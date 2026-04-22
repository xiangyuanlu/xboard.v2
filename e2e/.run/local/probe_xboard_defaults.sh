#!/usr/bin/env bash
set -u
IMG="192.168.3.175:5000/xboard:2.5.4"

echo "--/opt/app/etc--"
docker run --rm --entrypoint sh "$IMG" -c 'find /opt/app/etc -maxdepth 3 -type f 2>/dev/null | head -50; echo ==ETC-LS==; ls -la /opt/app/etc 2>/dev/null; echo ==OTHERS==; ls -la /opt/app/others 2>/dev/null; echo ==PLUGINS==; ls /opt/app/lib/plugins 2>/dev/null; echo ==LIBS==; ls /opt/app/lib/libs 2>/dev/null | head -30'

echo
echo "--pluings for modbus / nats / http--"
docker run --rm --entrypoint sh "$IMG" -c 'ls /opt/app/lib/plugins 2>/dev/null | grep -Ei "modbus|nats|http|xbrother|universe"'

echo
echo "--embedded configs--"
docker run --rm --entrypoint sh "$IMG" -c 'for f in $(find /opt/app -maxdepth 4 -type f \( -name "*.json" -o -name "*.yaml" -o -name "agents*" -o -name "env*" \) 2>/dev/null | head -30); do echo "### $f"; head -60 "$f"; echo; done'

echo
echo "--registry other xboard-related--"
for r in xboardmanagement xtemplate xtemplate.v2 xanole xbroker xlog; do
  tags=$(curl -s "http://192.168.3.175:5000/v2/${r}/tags/list" | head -c 400)
  echo "### ${r}: ${tags}"
done
