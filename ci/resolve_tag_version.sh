#!/usr/bin/env bash
set -euo pipefail

raw_tag="${1:-}"

if [ -z "${raw_tag}" ]; then
  echo "resolve_tag_version.sh: tag argument is required" >&2
  exit 1
fi

case "${raw_tag}" in
  au02-xboard-v*)
    printf '%s\n' "${raw_tag#au02-xboard-v}"
    ;;
  xboard-v*)
    printf '%s\n' "${raw_tag#xboard-v}"
    ;;
  *)
    printf '%s\n' "${raw_tag}"
    ;;
esac
