#!/usr/bin/env bash
set -u

TAG="${TAG:-2.5.4}"
REPO=192.168.3.175:5000/xboard

echo "--DOCKER-INFO--"
docker info --format '{{.ServerVersion}} / insecure={{.RegistryConfig.InsecureRegistryCIDRs}} / mirrors={{.RegistryConfig.Mirrors}}' 2>&1 | head -5

echo "--PULL ${REPO}:${TAG}--"
docker pull "${REPO}:${TAG}" 2>&1 | tail -5

echo "--INSPECT ${REPO}:${TAG}--"
docker inspect "${REPO}:${TAG}" \
  --format '
Os/Arch  = {{.Os}} / {{.Architecture}}
Cmd      = {{.Config.Cmd}}
Entry    = {{.Config.Entrypoint}}
WorkDir  = {{.Config.WorkingDir}}
User     = {{.Config.User}}
Expose   = {{range $k, $v := .Config.ExposedPorts}}{{$k}} {{end}}
Volumes  = {{range $k, $v := .Config.Volumes}}{{$k}} {{end}}
' 2>&1 | head -40

echo "--ENV--"
docker inspect "${REPO}:${TAG}" --format '{{range .Config.Env}}{{println .}}{{end}}' 2>&1 | head -40

echo "--LS /xbrother--"
docker run --rm --entrypoint sh "${REPO}:${TAG}" -c 'ls -la /xbrother/ 2>/dev/null; echo --APP--; ls -la /xbrother/app 2>/dev/null | head -40; echo --BIN--; ls /xbrother/app/xboard* 2>/dev/null; echo --START--; find / -maxdepth 4 -name "start*.sh" -o -name "entrypoint*.sh" 2>/dev/null | head -10' 2>&1 | head -80
