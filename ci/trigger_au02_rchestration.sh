#!/usr/bin/env bash
set -euo pipefail

if [ -z "${AU02_RCH_PROJECT:-}" ]; then
  echo "AU02_RCH_PROJECT is not set; skip downstream trigger." >&2
  exit 0
fi

if [ -z "${AU02_RCH_TRIGGER_TOKEN:-}" ]; then
  echo "AU02_RCH_TRIGGER_TOKEN is not set; skip downstream trigger." >&2
  exit 0
fi

gitlab_url="${CI_SERVER_URL:-https://gitlab.yanfa.xbrother.com}"
ref_name="${AU02_RCH_REF:-main}"
project="${AU02_RCH_PROJECT}"

trigger_url="${gitlab_url}/api/v4/projects/${project//\//%2F}/trigger/pipeline"

get_package_job_id() {
  local jobs_json
  jobs_json="$(mktemp)"

  if ! curl --fail --show-error --silent \
      --header "JOB-TOKEN: ${CI_JOB_TOKEN}" \
      "${CI_API_V4_URL}/projects/${CI_PROJECT_ID}/pipelines/${CI_PIPELINE_ID}/jobs?per_page=100" \
      > "${jobs_json}"; then
    rm -f "${jobs_json}"
    echo "Failed to list current pipeline jobs." >&2
    return 1
  fi

  local job_id
  job_id="$(
    tr '{' '\n' < "${jobs_json}" |
      awk -v job_name='"name":"au02_fragment_package"' '
        $0 ~ job_name && $0 ~ /"status":"success"/ {
          if (match($0, /"id":[0-9]+/)) {
            print substr($0, RSTART + 5, RLENGTH - 5)
            exit
          }
        }
      '
  )"
  rm -f "${jobs_json}"

  if [ -z "${job_id}" ]; then
    echo "Could not find successful au02_fragment_package job in pipeline ${CI_PIPELINE_ID}." >&2
    return 1
  fi

  printf '%s\n' "${job_id}"
}

shopt -s nullglob
xboard_packages=(ci-output/au02/*.tgz)
shopt -u nullglob

if [ "${#xboard_packages[@]}" -ne 1 ]; then
  echo "Expected exactly one xboard AU02 fragment package, found ${#xboard_packages[@]}:" >&2
  printf '  %s\n' "${xboard_packages[@]}" >&2
  exit 1
fi

component_package_file_path="${xboard_packages[0]}"
component_job_id="$(get_package_job_id)"

echo "Triggering au02_rchestration pipeline"
echo "  project: ${project}"
echo "  ref: ${ref_name}"
echo "  package: ${component_package_file_path}"
echo "  package job id: ${component_job_id}"

curl --fail --show-error --silent \
  --request POST \
  --form "token=${AU02_RCH_TRIGGER_TOKEN}" \
  --form "ref=${ref_name}" \
  --form "variables[COMPONENT_NAME]=xboard.v2" \
  --form "variables[COMPONENT_TAG]=${CI_COMMIT_TAG:-}" \
  --form "variables[COMPONENT_VERSION]=${TAG_VERSION:-}" \
  --form "variables[COMPONENT_COMMIT]=${CI_COMMIT_SHA:-}" \
  --form "variables[COMPONENT_PIPELINE_ID]=${CI_PIPELINE_ID:-}" \
  --form "variables[COMPONENT_JOB_ID]=${component_job_id}" \
  --form "variables[COMPONENT_PROJECT_PATH]=${CI_PROJECT_PATH:-}" \
  --form "variables[COMPONENT_PACKAGE_JOB]=au02_fragment_package" \
  --form "variables[COMPONENT_PACKAGE_GLOB]=ci-output/au02/*.tgz" \
  --form "variables[COMPONENT_PACKAGE_FILE_PATH]=${component_package_file_path}" \
  --form "variables[COMPONENT_REF]=${CI_COMMIT_REF_NAME:-}" \
  --form "variables[COMPONENT_ARCH]=${TARGET_ARCH:-arm32}" \
  --form "variables[COMPONENT_PRODUCT]=${PRODUCT_CODE:-AU02}" \
  "${trigger_url}"

echo
echo "Downstream pipeline trigger request sent."
