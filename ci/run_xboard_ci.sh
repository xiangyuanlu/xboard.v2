#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
command_file="$repo_root/KE_BUILD_XPK/ci.txt"
output_dir="$repo_root/ci-output/xboard"
toolchain_env="$output_dir/toolchains.env"
tools_env="$output_dir/tools.env"
build_log="$output_dir/build.log"
version="${CI_COMMIT_TAG:-}"

mkdir -p "$output_dir"

if [ -z "$version" ]; then
  echo "An xboard release tag is required." >&2
  exit 1
fi
case "$version" in
  xboard-v*) version="${version#xboard-v}" ;;
esac
case "$version" in
  ""|*[!A-Za-z0-9._+-]*)
    echo "Unsupported xboard package version: $version" >&2
    exit 1
    ;;
esac

if [ ! -s "$command_file" ]; then
  echo "Missing or empty CI command file: $command_file" >&2
  exit 1
fi
if [ ! -s "$toolchain_env" ] || [ ! -s "$tools_env" ]; then
  echo "CI toolchain or tool environment is missing." >&2
  exit 1
fi

# shellcheck disable=SC1090
source "$toolchain_env"
# shellcheck disable=SC1090
source "$tools_env"

if [ "${CI_COMMAND_DRY_RUN:-false}" != "true" ]; then
  pack_host="${XBOARD_PACK_HOST:?XBOARD_PACK_HOST is required}"
  pack_dir="${XBOARD_PACK_DIR:?XBOARD_PACK_DIR is required}"
  pack_identity_file="${XBOARD_PACK_IDENTITY_FILE:?XBOARD_PACK_IDENTITY_FILE is required}"
  pack_stage="${pack_dir}.ci-${CI_JOB_ID:-$$}"
  pack_backup="${pack_dir}.ci-backup"
  ssh_options=(
    -i "$pack_identity_file"
    -o BatchMode=yes
    -o ConnectTimeout=15
    -o StrictHostKeyChecking=no
    -o UserKnownHostsFile=/dev/null
  )

  if ! command -v ssh >/dev/null 2>&1 ||
    ! command -v scp >/dev/null 2>&1 ||
    ! command -v tar >/dev/null 2>&1; then
    echo "ssh, scp and tar are required for remote XPK packaging." >&2
    exit 1
  fi
  if [ ! -r "$pack_identity_file" ]; then
    echo "XPK pack host SSH key is missing: $pack_identity_file" >&2
    exit 1
  fi
  if ! ssh "${ssh_options[@]}" "$pack_host" \
    "test -d \"$(dirname "$pack_dir")\" &&
      command -v tar >/dev/null &&
      command -v make >/dev/null"; then
    echo "Passwordless SSH to the XPK pack host is required: $pack_host" >&2
    exit 1
  fi

  if [ ! -r /etc/xbrother.env ]; then
    echo "/etc/xbrother.env is required by KE_BUILD_XPK/Makefile." >&2
    exit 1
  fi
  if [ "$(id -u)" -eq 0 ]; then
    sudo_shim_dir="$output_dir/ci-bin"
    mkdir -p "$sudo_shim_dir"
    printf '%s\n' '#!/usr/bin/env sh' 'exec "$@"' >"$sudo_shim_dir/sudo"
    chmod +x "$sudo_shim_dir/sudo"
    export PATH="$sudo_shim_dir:$PATH"
  elif command -v sudo >/dev/null 2>&1 && sudo -n true; then
    :
  else
    echo "The xboard build requires root or passwordless sudo." >&2
    exit 1
  fi

  host_zlib_dir=""
  for candidate in /usr/lib/x86_64-linux-gnu /usr/lib64 /lib64; do
    if compgen -G "$candidate/libz.so*" >/dev/null; then
      host_zlib_dir="$candidate"
      break
    fi
  done
  if [ -z "$host_zlib_dir" ]; then
    echo "Host zlib directory was not found." >&2
    exit 1
  fi
  export amd64_zlib_dir="$host_zlib_dir"

  restore_host_zlib() {
    sudo rm -f /usr/local/lib/libz.*
    sudo cp -P "$host_zlib_dir"/libz.* /usr/local/lib
  }
  trap 'restore_host_zlib || echo "Failed to restore host zlib." >&2' EXIT
  restore_host_zlib

  protoc="$repo_root/third_party/grpc/cmake/tools/protoc"
  if [ ! -x "$protoc" ]; then
    echo "Building host protoc before cross-compilation."
    (
      cd "$repo_root/third_party/grpc"
      bash "$repo_root/scripts/protoc/protoc.sh"
    )
  fi
  if [ ! -x "$protoc" ]; then
    echo "Host protoc was not generated: $protoc" >&2
    exit 1
  fi
  "$protoc" --version
fi

command_count=0
: >"$build_log"
while IFS= read -r raw_line || [ -n "$raw_line" ]; do
  line="${raw_line%$'\r'}"
  case "$line" in
    ""|\#*) continue ;;
  esac
  if [ "$line" != "make build -e" ]; then
    echo "Unsupported command in KE_BUILD_XPK/ci.txt: $line" >&2
    exit 1
  fi

  command_count=$((command_count + 1))
  {
    echo "xboard CI command: make build -e"
    echo "PLATFORM=all"
    echo "PACKAGES_MODEL=release"
    echo "TAG_VERSION=$version"
  } | tee -a "$build_log"

  if [ "${CI_COMMAND_DRY_RUN:-false}" = "true" ]; then
    echo "dry-run: command validated" | tee -a "$build_log"
  else
    (
      cd "$repo_root/KE_BUILD_XPK"
      make build -e \
        PLATFORM=all \
        PACKAGES_MODEL=release \
        "TAG_VERSION=$version" \
        XPK_BIN=/bin/true
    ) 2>&1 | tee -a "$build_log"
  fi
done <"$command_file"

if [ "$command_count" -eq 0 ]; then
  echo "No executable commands found in $command_file" >&2
  exit 1
fi
if [ "${CI_COMMAND_DRY_RUN:-false}" = "true" ]; then
  exit 0
fi

echo "Synchronizing KE_BUILD_XPK to $pack_host:$pack_dir" | tee -a "$build_log"
ssh "${ssh_options[@]}" "$pack_host" \
  "rm -rf '$pack_stage' && mkdir -p '$pack_stage'"
tar \
  --exclude='./output' \
  --exclude='./xpk' \
  --exclude='./xpk.1' \
  -C "$repo_root/KE_BUILD_XPK" \
  -cf - . |
  ssh "${ssh_options[@]}" "$pack_host" \
    "tar -xf - -C '$pack_stage'"
scp "${ssh_options[@]}" "$XBOARD_XPK_BIN" \
  "$pack_host:$pack_stage/xpk"

ssh "${ssh_options[@]}" "$pack_host" "
  set -e
  chmod +x '$pack_stage/xpk'
  rm -rf '$pack_backup'
  if [ -e '$pack_dir' ]; then
    mv '$pack_dir' '$pack_backup'
  fi
  mv '$pack_stage' '$pack_dir'
  cd '$pack_dir'
  make pack -e TAG_VERSION='$version' XPK_BIN=./xpk
  rm -rf '$pack_backup'
"

rm -rf "$repo_root/KE_BUILD_XPK/output"
mkdir -p "$repo_root/KE_BUILD_XPK/output"
scp "${ssh_options[@]}" -r \
  "$pack_host:$pack_dir/output/." \
  "$repo_root/KE_BUILD_XPK/output/"

find "$repo_root/KE_BUILD_XPK/output" -maxdepth 1 -type f \
  \( -name '*.tgz' -o -name '*.md5' -o -name '*.xpk' \) \
  -printf '%f %s bytes\n' | sort | tee "$output_dir/artifacts.txt"
if [ ! -s "$output_dir/artifacts.txt" ]; then
  echo "xboard build completed without xpk output files." >&2
  exit 1
fi

(
  cd "$repo_root/KE_BUILD_XPK/output"
  sha256sum *.tgz *.md5 *.xpk 2>/dev/null
) | tee "$output_dir/SHA256SUMS"
