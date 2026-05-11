#!/bin/sh
set -e

echo "=== centos libc GLIBC symbols (last 15) ==="
docker exec e2e-xboard sh -c 'strings /opt/app/others/driver-pv-storage/glusterfsdata/mount/xboard/libsystem_centos/libc.so.6 2>/dev/null | grep -E "^GLIBC_[0-9]" | sort -u | tail -15' || true

echo
echo "=== host libc GLIBC symbols (last 15) ==="
docker exec e2e-xboard sh -c 'strings /lib/libc.so.6 2>/dev/null | grep -E "^GLIBC_[0-9]" | sort -u | tail -15' || true
docker exec e2e-xboard sh -c 'strings /lib64/libc.so.6 2>/dev/null | grep -E "^GLIBC_[0-9]" | sort -u | tail -15' || true

echo
echo "=== nss files present ==="
docker exec e2e-xboard sh -c 'ls -la /lib64/libnss_* /lib/libnss_* 2>/dev/null'
