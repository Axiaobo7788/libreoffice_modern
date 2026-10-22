#!/usr/bin/env bash
set -euo pipefail
repo_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
run_name="${LM_RUN_NAME:-wayland}"
build_dir="${LM_BUILD_DIR:-$repo_root/out/validation}"
[[ "$build_dir" = /* ]] || build_dir="$repo_root/$build_dir"
mkdir -p "$repo_root/.local/fixtures" "$repo_root/.local/evidence/$run_name"
python3 "$repo_root/scripts/generate-fixtures.py" "$repo_root/.local/fixtures"
export LM_TEST_DOCUMENT="$repo_root/.local/fixtures/多页 validation.odt"
export LM_TEST_EVIDENCE="$repo_root/.local/evidence/$run_name"
exec python3 "$repo_root/scripts/test/run-isolated-gui-tests.py" \
    --owned-base "$repo_root/.local/isolated-gui" --gui-only \
    --timeout 240 -- "$build_dir/validation-tests" "$@" \
    -o "$LM_TEST_EVIDENCE/results.txt,txt"
