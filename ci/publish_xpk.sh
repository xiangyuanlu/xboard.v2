#!/usr/bin/env bash
set -euo pipefail

publish_dir="${PUBLISH_DIR:-/Modules/xboard/}"
artifact_dir="${1:-ci-output/xpk}"

shopt -s nullglob
files=("${artifact_dir}"/*.tgz "${artifact_dir}"/*.md5)

if [ "${#files[@]}" -eq 0 ]; then
  echo "No xpk artifacts found under ${artifact_dir}" >&2
  exit 1
fi

if ! command -v gopub >/dev/null 2>&1; then
  echo "gopub command not found" >&2
  exit 1
fi

echo "Publishing xpk artifacts to ${publish_dir}"
for file in "${files[@]}"; do
  echo "  gopub -dir ${publish_dir} -file ${file}"
  gopub -dir "${publish_dir}" -file "${file}"
done
