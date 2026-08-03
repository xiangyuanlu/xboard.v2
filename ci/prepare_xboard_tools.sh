#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cache_root="${CI_TOOLCHAIN_CACHE_DIR:-/opt/xboard-ci-toolchains}"
output_dir="$repo_root/ci-output/xboard"
env_file="$output_dir/tools.env"
report_file="$output_dir/tools.txt"

if ! mkdir -p "$cache_root/tools" 2>/dev/null; then
  cache_root="$repo_root/.ci-cache/toolchains"
  mkdir -p "$cache_root/tools"
fi
mkdir -p "$output_dir"

download_tool() {
  local name="$1"
  local url="$2"
  local expected_sha="$3"
  local destination="$cache_root/tools/$name-$expected_sha"
  local temporary="${destination}.partial.${CI_JOB_ID:-$$}"

  if [ -x "$destination" ] &&
    printf '%s  %s\n' "$expected_sha" "$destination" |
      sha256sum --check - >/dev/null; then
    echo "Using cached $name: $destination" >&2
  else
    rm -f "$destination" "$temporary"
    curl --fail --location --retry 3 --connect-timeout 15 \
      --output "$temporary" "$url"
    printf '%s  %s\n' "$expected_sha" "$temporary" |
      sha256sum --check - >/dev/null
    chmod +x "$temporary"
    mv "$temporary" "$destination"
    echo "Downloaded and verified $name: $destination" >&2
  fi

  printf '%s\n' "$destination"
}

xpk="$(download_tool \
  xpk \
  "${XBOARD_XPK_URL:?XBOARD_XPK_URL is required}" \
  "${XBOARD_XPK_SHA256:?XBOARD_XPK_SHA256 is required}")"
gopub="$(download_tool \
  gopub \
  "${XBOARD_GOPUB_URL:?XBOARD_GOPUB_URL is required}" \
  "${XBOARD_GOPUB_SHA256:?XBOARD_GOPUB_SHA256 is required}")"

"$xpk" --help >/dev/null

{
  printf 'export XBOARD_XPK_BIN=%q\n' "$xpk"
  printf 'export XBOARD_GOPUB_BIN=%q\n' "$gopub"
} >"$env_file"

{
  echo "tool_cache=$cache_root/tools"
  echo "xpk=$xpk"
  echo "xpk_sha256=${XBOARD_XPK_SHA256}"
  "$xpk" --help 2>&1 | sed -n '1,8p'
  echo "gopub=$gopub"
  echo "gopub_sha256=${XBOARD_GOPUB_SHA256}"
} | tee "$report_file"
