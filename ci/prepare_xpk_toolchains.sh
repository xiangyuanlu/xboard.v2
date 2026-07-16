#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cache_root="${CI_TOOLCHAIN_CACHE_DIR:-/opt/xboard-ci-toolchains}"
output_dir="$repo_root/ci-output/xpk"
env_file="$output_dir/toolchains.env"
report_file="$output_dir/toolchains.txt"

if ! mkdir -p "$cache_root/downloads" 2>/dev/null; then
  cache_root="$repo_root/.ci-cache/toolchains"
  mkdir -p "$cache_root/downloads"
fi
mkdir -p "$output_dir"
: >"$env_file"
: >"$report_file"
echo "toolchain_cache=$cache_root" | tee -a "$report_file"

download_file() {
  local url="$1"
  local destination="$2"
  local temporary="${destination}.partial"

  rm -f "$temporary"
  if command -v curl >/dev/null 2>&1; then
    curl --fail --location --retry 3 --connect-timeout 15 \
      --output "$temporary" "$url"
  elif command -v wget >/dev/null 2>&1; then
    wget --tries=3 --timeout=30 --output-document="$temporary" "$url"
  else
    echo "Neither curl nor wget is available to download $url" >&2
    return 1
  fi
  mv "$temporary" "$destination"
}

prepare_toolchain() {
  local name="$1"
  local system_root="$2"
  local compiler_name="$3"
  local cxx_name="$4"
  local url_variable="$5"
  local sha_variable="$6"
  local url="${!url_variable:-}"
  local expected_sha="${!sha_variable:-}"
  local cache_identity=""
  local cache_dir=""
  local compiler=""
  local cxx=""

  if [ -n "$expected_sha" ]; then
    cache_identity="$expected_sha"
  elif [ -n "$url" ]; then
    cache_identity="$(printf '%s' "$url" | sha256sum | awk '{print $1}')"
  else
    cache_identity="unversioned"
  fi
  cache_dir="$cache_root/extracted/$name/$cache_identity"

  if [ -x "$system_root/bin/$compiler_name" ]; then
    compiler="$system_root/bin/$compiler_name"
    cxx="$system_root/bin/$cxx_name"
    echo "$name: using system toolchain $system_root" | tee -a "$report_file"
  else
    compiler="$(find -L "$cache_dir" -type f -path "*/bin/$compiler_name" -perm -u+x 2>/dev/null | head -n 1 || true)"
    if [ -n "$compiler" ]; then
      cxx="$(dirname "$compiler")/$cxx_name"
      echo "$name: using cached toolchain $(dirname "$(dirname "$compiler")")" | tee -a "$report_file"
    else
      if [ -z "$url" ]; then
        echo "$name toolchain is missing." >&2
        echo "Set GitLab CI variable $url_variable to a .tar, .tar.gz, .tgz, or .tar.xz archive URL." >&2
        return 1
      fi

      local archive_name="${url%%\?*}"
      archive_name="${archive_name##*/}"
      [ -n "$archive_name" ] || archive_name="$name-toolchain.tar"
      local archive="$cache_root/downloads/$name-$cache_identity-$archive_name"

      if [ ! -s "$archive" ]; then
        echo "$name: downloading $url" | tee -a "$report_file"
        download_file "$url" "$archive"
      else
        echo "$name: using cached archive $archive" | tee -a "$report_file"
      fi

      if [ -n "$expected_sha" ]; then
        if ! printf '%s  %s\n' "$expected_sha" "$archive" | sha256sum --check -; then
          echo "$name: cached archive checksum failed; downloading again" | tee -a "$report_file"
          rm -f "$archive"
          download_file "$url" "$archive"
          printf '%s  %s\n' "$expected_sha" "$archive" | sha256sum --check -
        fi
      fi

      rm -rf "$cache_dir"
      mkdir -p "$cache_dir"
      tar -xf "$archive" -C "$cache_dir"
      compiler="$(find -L "$cache_dir" -type f -path "*/bin/$compiler_name" -perm -u+x | head -n 1 || true)"
      if [ -z "$compiler" ]; then
        echo "$name archive does not contain bin/$compiler_name" >&2
        return 1
      fi
      cxx="$(dirname "$compiler")/$cxx_name"
      echo "$name: extracted toolchain $(dirname "$(dirname "$compiler")")" | tee -a "$report_file"
    fi
  fi

  if [ ! -x "$compiler" ] || [ ! -x "$cxx" ]; then
    echo "$name compiler pair is incomplete: $compiler $cxx" >&2
    return 1
  fi

  printf 'export %s=%q\n' "${name}_c_compiler_path" "$compiler" >>"$env_file"
  printf 'export %s=%q\n' "${name}_cxx_compiler_path" "$cxx" >>"$env_file"
  "$compiler" --version 2>&1 | sed -n '1p' | sed "s/^/$name: /" | tee -a "$report_file"
}

prepare_toolchain \
  arm32 \
  /opt/arm-buildroot-linux-gnueabihf_sdk-buildroot \
  arm-linux-gcc \
  arm-linux-g++ \
  ARM32_TOOLCHAIN_URL \
  ARM32_TOOLCHAIN_SHA256

prepare_toolchain \
  arm64 \
  /opt/aarch64--glibc--stable-2020.08-1 \
  aarch64-linux-gcc \
  aarch64-linux-g++ \
  ARM64_TOOLCHAIN_URL \
  ARM64_TOOLCHAIN_SHA256

printf 'export RUNTIME_ROOTFS=%q\n' "${RUNTIME_ROOTFS:-}" >>"$env_file"
echo "toolchain_env=$env_file" | tee -a "$report_file"
