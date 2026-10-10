#!/usr/bin/env bash
set -euo pipefail
project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$project_root"
build_dir="${LM_BUILD_DIR:-$project_root/out/validation}"
[[ "$build_dir" = /* ]] || build_dir="$project_root/$build_dir"
if [[ ${1:-} == --test ]]; then
    shift
    export QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-offscreen}"
    export QT_QUICK_BACKEND="${QT_QUICK_BACKEND:-software}"
    export LM_DESIGN_EVIDENCE="${LM_DESIGN_EVIDENCE:-$project_root/.local/design-lab}"
    mkdir -p "$LM_DESIGN_EVIDENCE"
    exec "$build_dir/design-lab-tests" "$@"
fi
exec "$build_dir/libreoffice-modern" --design-lab "$@"
