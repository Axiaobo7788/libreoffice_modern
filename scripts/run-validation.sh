#!/usr/bin/env bash
set -euo pipefail
repo_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
run_name="${LM_RUN_NAME:-wayland}"
mkdir -p "$repo_root/.local/fixtures" "$repo_root/.local/evidence/$run_name"
python3 "$repo_root/scripts/generate-fixtures.py" "$repo_root/.local/fixtures"
if [[ -n "${LM_LO_RUNTIME:-}" ]]; then
    export LD_LIBRARY_PATH="$LM_LO_RUNTIME/program${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
fi
export LM_TEST_DOCUMENT="$repo_root/.local/fixtures/多页 validation.odt"
export LM_TEST_EVIDENCE="$repo_root/.local/evidence/$run_name"
export QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-wayland}"
"$repo_root/out/validation/validation-tests" "$@" -o "$LM_TEST_EVIDENCE/results.txt,txt"
cat "$LM_TEST_EVIDENCE/metrics.json"
