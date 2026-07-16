#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
command_file="$repo_root/KE_BUILD_XPK/ci.txt"
output_dir="$repo_root/ci-output/xpk"
toolchain_env="$output_dir/toolchains.env"
build_log="$output_dir/build.log"

mkdir -p "$output_dir"

if [ ! -s "$command_file" ]; then
  echo "Missing or empty CI command file: $command_file" >&2
  exit 1
fi
if [ ! -s "$toolchain_env" ]; then
  echo "Missing toolchain environment: $toolchain_env" >&2
  exit 1
fi

# shellcheck disable=SC1090
source "$toolchain_env"

cd "$repo_root/KE_BUILD_XPK"
: >"$build_log"

command_index=0
while IFS= read -r raw_line || [ -n "$raw_line" ]; do
  line="${raw_line%$'\r'}"
  case "$line" in
    ""|\#*) continue ;;
  esac

  read -r -a command_parts <<<"$line"
  if [ "${command_parts[0]:-}" != "make" ]; then
    echo "Unsupported command in ci.txt: $line" >&2
    exit 1
  fi

  case "${command_parts[1]:-}" in
    clean|build|pack) ;;
    *)
      echo "Unsupported make target in ci.txt: ${command_parts[1]:-missing}" >&2
      exit 1
      ;;
  esac

  for argument in "${command_parts[@]:2}"; do
    case "$argument" in
      -e|[A-Za-z_][A-Za-z0-9_]*=*) ;;
      *)
        echo "Unsupported make argument in ci.txt: $argument" >&2
        exit 1
        ;;
    esac
  done

  command_index=$((command_index + 1))
  {
    echo
    echo "== CI command $command_index =="
    printf '%q ' "${command_parts[@]}"
    echo
  } | tee -a "$build_log"

  if [ "${CI_COMMAND_DRY_RUN:-false}" = "true" ]; then
    echo "dry-run: command validated" | tee -a "$build_log"
  else
    "${command_parts[@]}" 2>&1 | tee -a "$build_log"
  fi
done <"$command_file"

if [ "$command_index" -eq 0 ]; then
  echo "No executable commands found in $command_file" >&2
  exit 1
fi

if [ "${CI_COMMAND_DRY_RUN:-false}" = "true" ]; then
  echo "Validated $command_index CI commands"
  exit 0
fi

find output -maxdepth 2 -type f -print 2>/dev/null | sort | tee "$output_dir/artifacts.txt"
if [ ! -s "$output_dir/artifacts.txt" ]; then
  echo "XPK build completed without files in KE_BUILD_XPK/output" >&2
  exit 1
fi
