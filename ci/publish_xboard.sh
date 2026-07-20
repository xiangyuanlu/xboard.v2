#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
dist_dir="$repo_root/KE_BUILD_XPK/output"
output_dir="$repo_root/ci-output/xboard"
tools_env="$output_dir/tools.env"
report_file="$output_dir/publish.txt"
publish_dir="${XBOARD_PUBLISH_DIR:?XBOARD_PUBLISH_DIR is required}"
publish_url="${XBOARD_PUBLISH_URL:?XBOARD_PUBLISH_URL is required}"

if [ ! -s "$tools_env" ]; then
  echo "CI tool environment is missing: $tools_env" >&2
  exit 1
fi
# shellcheck disable=SC1090
source "$tools_env"

mapfile -t artifacts < <(
  find "$dist_dir" -maxdepth 1 -type f \
    \( -name '*.tgz' -o -name '*.md5' -o -name '*.xpk' \) \
    -print | sort
)
if [ "${#artifacts[@]}" -eq 0 ]; then
  echo "No xboard package output found in $dist_dir" >&2
  exit 1
fi

: >"$report_file"
for artifact in "${artifacts[@]}"; do
  filename="$(basename "$artifact")"
  (
    cd "$dist_dir"
    "$XBOARD_GOPUB_BIN" -timeout 30m -dir "$publish_dir" -file "$filename"
  )

  case "$filename" in
    *.md5)
      cmp -s "$artifact" <(
        curl --fail --location --retry 3 "$publish_url/$filename"
      )
      ;;
    *)
      local_size="$(stat -c '%s' "$artifact")"
      remote_size="$(curl --fail --silent --show-error --location \
        --head "$publish_url/$filename" |
        awk 'BEGIN { IGNORECASE=1 } /^Content-Length:/ { gsub("\r", "", $2); print $2 }' |
        tail -n 1)"
      if [ "$remote_size" != "$local_size" ]; then
        echo "Published file size mismatch: $filename" >&2
        exit 1
      fi
      ;;
  esac

  printf '%s/%s\n' "$publish_url" "$filename" | tee -a "$report_file"
done
