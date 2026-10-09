#!/usr/bin/env bash
set -euo pipefail
project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$project_root"
if [[ ${1:-} == --test ]]; then
    shift
    export QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-offscreen}"
    export QT_QUICK_BACKEND="${QT_QUICK_BACKEND:-software}"
    export LM_DESIGN_EVIDENCE="${LM_DESIGN_EVIDENCE:-$project_root/.local/design-lab}"
    mkdir -p "$LM_DESIGN_EVIDENCE"
    exec "$project_root/out/validation/design-lab-tests" "$@"
fi
exec "$project_root/out/validation/libreoffice-modern" --design-lab "$@"
