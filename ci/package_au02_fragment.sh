#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

product_code="${PRODUCT_CODE:-AU02}"
target_arch="${TARGET_ARCH:-arm32}"
package_model="${PACKAGE_MODEL:-release}"
tag_version="${TAG_VERSION:?TAG_VERSION is required}"
commit_sha="${CI_COMMIT_SHA:-$(git -C "${repo_root}" rev-parse HEAD)}"
commit_short_sha="${CI_COMMIT_SHORT_SHA:-$(git -C "${repo_root}" rev-parse --short HEAD)}"
build_time="$(date -u +%Y-%m-%dT%H:%M:%SZ)"
timestamp="$(date +%s)"

case "${target_arch}" in
  arm32)
    make_target="arm32"
    linux_dir="linux_arm32"
    ;;
  arm64)
    make_target="arm64"
    linux_dir="linux_arm64"
    ;;
  amd64)
    make_target="x86"
    linux_dir="linux_amd64"
    ;;
  *)
    echo "Unsupported TARGET_ARCH='${target_arch}'. Supported values: arm32, arm64, amd64." >&2
    exit 2
    ;;
esac

build_root="${repo_root}/KE_BUILD_XPK"
output_root="${repo_root}/ci-output"
package_root="${output_root}/package-root"
product_slug="$(printf '%s' "${product_code}" | tr '[:upper:]' '[:lower:]')"
package_base="xboard.v2-${product_slug}-${target_arch}-${tag_version}-${commit_short_sha}"
archive_path="${output_root}/${package_base}.tgz"
manifest_path="${output_root}/${package_base}.manifest.json"

echo "Product: ${product_code}"
echo "Target arch: ${target_arch}"
echo "Package model: ${package_model}"
echo "Package version: ${tag_version}"
echo "Commit: ${commit_sha}"

cd "${build_root}"
make clean
make "${make_target}" -e PACKAGES_MODEL="${package_model}"

bin_dir="${build_root}/bin/${linux_dir}"
lib_dir="${build_root}/lib/${linux_dir}/libs"
plugin_dir="${build_root}/lib/${linux_dir}/plugins"

required_paths=(
  "${bin_dir}/xboard.v2"
  "${lib_dir}"
  "${plugin_dir}"
  "${repo_root}/configs/xtemplate"
  "${repo_root}/configs/agents.json"
  "${repo_root}/configs/collect.json"
  "${repo_root}/configs/env.json"
  "${repo_root}/init/xboardConsole"
)

for required_path in "${required_paths[@]}"; do
  if [ ! -e "${required_path}" ]; then
    echo "Required package input is missing: ${required_path}" >&2
    exit 1
  fi
done

rm -rf "${package_root}"
mkdir -p \
  "${package_root}/xboard.v2/bin" \
  "${package_root}/xboard.v2/config" \
  "${package_root}/xboard.v2/libs" \
  "${package_root}/xtemplate"

cp -f "${bin_dir}/xboard.v2" "${package_root}/xboard.v2/bin/"
cp -f "${repo_root}/init/xboardConsole" "${package_root}/xboard.v2/bin/"
chmod 755 "${package_root}/xboard.v2/bin/xboard.v2" "${package_root}/xboard.v2/bin/xboardConsole"

cp -f "${repo_root}"/configs/*.json "${package_root}/xboard.v2/config/"
sed -i "s/@TIMESTAMP@/${timestamp}/g" "${package_root}/xboard.v2/config/"*.json

cp -f "${lib_dir}"/* "${package_root}/xboard.v2/libs/"

cp -a "${repo_root}/configs/xtemplate/." "${package_root}/xtemplate/"
cp -f "${repo_root}/configs/agents.json" "${package_root}/xtemplate/agents.json"
mkdir -p "${package_root}/xtemplate/plugins"
plugin_files=("${plugin_dir}"/*.so)
if [ ! -e "${plugin_files[0]}" ]; then
  echo "No plugin shared libraries were built under ${plugin_dir}" >&2
  exit 1
fi
cp -f "${plugin_files[@]}" "${package_root}/xtemplate/plugins/"

if [ ! -s "${package_root}/xboard.v2/config/collect.json" ]; then
  echo "collect.json is empty or missing after package assembly" >&2
  exit 1
fi

if ! grep -q '"/xbrother/app/xtemplate/plugins"' "${package_root}/xboard.v2/config/collect.json"; then
  echo "collect.json does not point to /xbrother/app/xtemplate/plugins" >&2
  exit 1
fi

rm -f "${archive_path}" "${archive_path}.md5" "${manifest_path}"
tar -C "${package_root}" -zcf "${archive_path}" xboard.v2 xtemplate
md5sum "${archive_path}" | awk '{print $1}' > "${archive_path}.md5"

python3 - "${package_root}" "${manifest_path}" <<PY
import hashlib
import json
import os
import sys

package_root = sys.argv[1]
manifest_path = sys.argv[2]

files = []
for current_root, _, names in os.walk(package_root):
    for name in sorted(names):
        path = os.path.join(current_root, name)
        relpath = os.path.relpath(path, package_root)
        sha256 = hashlib.sha256()
        with open(path, "rb") as fp:
            for chunk in iter(lambda: fp.read(1024 * 1024), b""):
                sha256.update(chunk)
        files.append({
            "path": relpath,
            "size": os.path.getsize(path),
            "sha256": sha256.hexdigest(),
        })

manifest = {
    "name": "xboard.v2-au02-fragment",
    "product": "${product_code}",
    "target_arch": "${target_arch}",
    "version": "${tag_version}",
    "commit": "${commit_sha}",
    "build_time": "${build_time}",
    "package_layout": "au02-product-fragment-v1",
    "install_root": "/xbrother/app",
    "entries": ["xboard.v2", "xtemplate"],
    "files": files,
}

with open(manifest_path, "w", encoding="utf-8") as fp:
    json.dump(manifest, fp, ensure_ascii=False, indent=2)
    fp.write("\\n")
PY

echo "Created package:"
ls -lh "${archive_path}" "${archive_path}.md5" "${manifest_path}"
