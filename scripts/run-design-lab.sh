#!/usr/bin/env bash
set -euo pipefail
project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$project_root"
build_dir="${LM_BUILD_DIR:-$project_root/out/validation}"
[[ "$build_dir" = /* ]] || build_dir="$project_root/$build_dir"
authorization_args=()
if [[ "${LM_GUI_TEST_HUMAN_AUTHORIZED:-}" == "1" || -n "${LM_GUI_TEST_HUMAN_AUTH_SCOPE:-}" ]]; then
    if [[ "${LM_GUI_TEST_HUMAN_AUTHORIZED:-}" != "1" || -z "${LM_GUI_TEST_HUMAN_AUTH_SCOPE:-}" ]]; then
        echo "incomplete GUI authorization lease: set LM_GUI_TEST_HUMAN_AUTHORIZED=1 and LM_GUI_TEST_HUMAN_AUTH_SCOPE" >&2
        exit 125
    fi
    authorization_args+=(--human-authorized-active-host)
fi
if [[ ${1:-} == --test ]]; then
    shift
    export LM_DESIGN_EVIDENCE="${LM_DESIGN_EVIDENCE:-$project_root/.local/design-lab}"
    mkdir -p "$LM_DESIGN_EVIDENCE"
    exec python3 "$project_root/scripts/test/run-isolated-gui-tests.py" \
        --owned-base "$project_root/.local/isolated-gui" "${authorization_args[@]}" --offscreen \
        --timeout 720 -- "$build_dir/design-lab-tests" "$@"
fi
exec "$build_dir/libreoffice-modern" --design-lab "$@"
