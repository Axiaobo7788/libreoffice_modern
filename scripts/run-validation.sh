#!/usr/bin/env bash
set -euo pipefail
repo_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
run_name="${LM_RUN_NAME:-wayland}"
build_dir="${LM_BUILD_DIR:-$repo_root/out/validation}"
[[ "$build_dir" = /* ]] || build_dir="$repo_root/$build_dir"
authorization_args=()
if [[ "${LM_GUI_TEST_HUMAN_AUTHORIZED:-}" == "1" || -n "${LM_GUI_TEST_HUMAN_AUTH_SCOPE:-}" ]]; then
    if [[ "${LM_GUI_TEST_HUMAN_AUTHORIZED:-}" != "1" || -z "${LM_GUI_TEST_HUMAN_AUTH_SCOPE:-}" ]]; then
        echo "incomplete GUI authorization lease: set LM_GUI_TEST_HUMAN_AUTHORIZED=1 and LM_GUI_TEST_HUMAN_AUTH_SCOPE" >&2
        exit 125
    fi
    authorization_args+=(--human-authorized-active-host)
fi
mkdir -p "$repo_root/.local/fixtures" "$repo_root/.local/evidence/$run_name"
python3 "$repo_root/scripts/generate-fixtures.py" "$repo_root/.local/fixtures"
export LM_TEST_DOCUMENT="$repo_root/.local/fixtures/多页 validation.odt"
export LM_TEST_EVIDENCE="$repo_root/.local/evidence/$run_name"
exec python3 "$repo_root/scripts/test/run-isolated-gui-tests.py" \
    --owned-base "$repo_root/.local/isolated-gui" "${authorization_args[@]}" --gui-only \
    --timeout 240 -- "$build_dir/validation-tests" "$@" \
    -o "$LM_TEST_EVIDENCE/results.txt,txt"
