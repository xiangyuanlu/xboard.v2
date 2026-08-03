#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cache_root="${CI_TOOLCHAIN_CACHE_DIR:-/opt/xboard-ci-toolchains}"
output_dir="$repo_root/ci-output/xboard"
env_file="$output_dir/toolchains.env"
report_file="$output_dir/toolchains.txt"

if ! mkdir -p "$cache_root/downloads" "$cache_root/extracted" 2>/dev/null; then
  cache_root="$repo_root/.ci-cache/toolchains"
  mkdir -p "$cache_root/downloads" "$cache_root/extracted"
fi
mkdir -p "$output_dir"

download_file() {
  local url="$1"
  local destination="$2"
  local temporary="${destination}.partial.${CI_JOB_ID:-$$}"

  rm -f "$temporary"
  if command -v curl >/dev/null 2>&1; then
    curl --fail --location --retry 3 --connect-timeout 15 \
      --output "$temporary" "$url"
  elif command -v wget >/dev/null 2>&1; then
    wget --tries=3 --timeout=30 --output-document="$temporary" "$url"
  else
    echo "curl or wget is required to download xboard SDKs." >&2
    exit 1
  fi
  mv "$temporary" "$destination"
}

prepare_sdk() {
  local name="$1"
  local compiler_name="$2"
  local cxx_name="$3"
  local url="$4"
  local expected_sha="$5"
  local archive="$cache_root/downloads/$name-$expected_sha.tgz"
  local extract_dir="$cache_root/extracted/$name/$expected_sha"
  local compiler=""
  local cxx=""
  local sdk_root=""

  compiler="$(find "$extract_dir" -path "*/bin/$compiler_name" \
    -print -quit 2>/dev/null || true)"
  if [ -z "$compiler" ]; then
    if [ ! -s "$archive" ]; then
      echo "Downloading $name SDK from $url"
      download_file "$url" "$archive"
    else
      echo "Using cached $name SDK archive: $archive"
    fi

    if ! printf '%s  %s\n' "$expected_sha" "$archive" | sha256sum --check -; then
      echo "Cached $name SDK checksum failed; downloading it again."
      rm -f "$archive"
      download_file "$url" "$archive"
      printf '%s  %s\n' "$expected_sha" "$archive" | sha256sum --check -
    fi

    staging="${extract_dir}.partial.${CI_JOB_ID:-$$}"
    rm -rf "$staging"
    mkdir -p "$staging"
    tar -xzf "$archive" -C "$staging"
    rm -rf "$extract_dir"
    mkdir -p "$(dirname "$extract_dir")"
    mv "$staging" "$extract_dir"
    compiler="$(find "$extract_dir" -path "*/bin/$compiler_name" \
      -print -quit 2>/dev/null || true)"
    echo "Extracted $name SDK into the persistent cache."
  else
    echo "Using cached $name SDK: $(dirname "$(dirname "$compiler")")"
  fi

  if [ -z "$compiler" ]; then
    echo "$name SDK does not contain bin/$compiler_name" >&2
    exit 1
  fi
  cxx="$(dirname "$compiler")/$cxx_name"
  if [ ! -x "$cxx" ]; then
    echo "$name SDK does not contain executable bin/$cxx_name" >&2
    exit 1
  fi

  sdk_root="$(dirname "$(dirname "$compiler")")"
  printf 'export %s=%q\n' "${name}_sdk_root" "$sdk_root" >>"$env_file"
  printf 'export %s=%q\n' "${name}_c_compiler_path" "$compiler" >>"$env_file"
  printf 'export %s=%q\n' "${name}_cxx_compiler_path" "$cxx" >>"$env_file"

  test_source="$output_dir/test-$name.c"
  test_binary="$output_dir/test-$name"
  printf 'int main(void) { return 0; }\n' >"$test_source"
  "$compiler" "$test_source" -o "$test_binary"
  rm -f "$test_source" "$test_binary"

  {
    echo "$name.sdk_root=$sdk_root"
    echo "$name.sha256=$expected_sha"
    "$compiler" --version 2>&1 | sed -n '1p'
    "$cxx" --version 2>&1 | sed -n '1p'
    echo "$name.test_compile=ok"
  } >>"$report_file"
}

: >"$env_file"
: >"$report_file"
echo "toolchain_cache=$cache_root" | tee -a "$report_file"

prepare_sdk \
  arm32 \
  arm-linux-gcc \
  arm-linux-g++ \
  "${XBOARD_ARM32_SDK_URL:?XBOARD_ARM32_SDK_URL is required}" \
  "${XBOARD_ARM32_SDK_SHA256:?XBOARD_ARM32_SDK_SHA256 is required}"

prepare_sdk \
  arm64 \
  aarch64-linux-gcc \
  aarch64-linux-g++ \
  "${XBOARD_ARM64_SDK_URL:?XBOARD_ARM64_SDK_URL is required}" \
  "${XBOARD_ARM64_SDK_SHA256:?XBOARD_ARM64_SDK_SHA256 is required}"

echo "toolchain_env=$env_file" | tee -a "$report_file"
