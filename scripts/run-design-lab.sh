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
    # Default matrix suite owns all 16 publish-evidence.py SELECTED captures & BASE_DESIGN (0 skips, 0 failures).
    suite="classic-shell-chrome-ui-tests"
    suite_explicit=0
    run_all=0
    timeout_seconds=720
    qtest_args=()

    # Ordered unfiltered-safe normal offscreen Classic UI suites (keep synced with tests/cmake/UiSuites.cmake;
    # excludes multi-lane suites containing Wayland-only, PARKED, pdftotext, SIGSTOP, CJK/CTL-locale-gated, or
    # .oxt-gated shards — use `ctest --test-dir "$build_dir" -L UI -L OFFSCREEN_PRIVATE` for sharded multi-lane execution).
    all_offscreen_suites=(
        classic-shell-chrome-ui-tests
        classic-lifecycle-ui-tests
        classic-table-ui-tests
        classic-insert-fields-ui-tests
        classic-review-ui-tests
        classic-image-ui-tests
    )

    while [[ $# -gt 0 ]]; do
        case "$1" in
            --suite)
                [[ $# -ge 2 ]] || { echo "--suite requires a value" >&2; exit 2; }
                suite="$2"; suite_explicit=1; shift 2 ;;
            --suite=*)
                suite="${1#--suite=}"; suite_explicit=1; shift ;;
            --all-suites)
                run_all=1; shift ;;
            --dpr)
                [[ $# -ge 2 ]] || { echo "--dpr requires 1 or 2" >&2; exit 2; }
                export QT_SCALE_FACTOR="$2"; shift 2 ;;
            --dpr=*)
                export QT_SCALE_FACTOR="${1#--dpr=}"; shift ;;
            --evidence-dir)
                [[ $# -ge 2 ]] || { echo "--evidence-dir requires a path" >&2; exit 2; }
                export LM_DESIGN_EVIDENCE="$2"; shift 2 ;;
            --evidence-dir=*)
                export LM_DESIGN_EVIDENCE="${1#--evidence-dir=}"; shift ;;
            --case)
                [[ $# -ge 2 ]] || { echo "--case requires a slot name" >&2; exit 2; }
                qtest_args+=("$2"); shift 2 ;;
            --case=*)
                qtest_args+=("${1#--case=}"); shift ;;
            --timeout)
                [[ $# -ge 2 ]] || { echo "--timeout requires positive integer seconds" >&2; exit 2; }
                timeout_seconds="$2"; shift 2 ;;
            --timeout=*)
                timeout_seconds="${1#--timeout=}"; shift ;;
            --)
                shift
                qtest_args+=("$@")
                break ;;
            *)
                qtest_args+=("$1"); shift ;;
        esac
    done

    if [[ -n "${QT_SCALE_FACTOR:-}" && ! "${QT_SCALE_FACTOR}" =~ ^[12]$ ]]; then
        echo "invalid QT_SCALE_FACTOR / --dpr '${QT_SCALE_FACTOR}': expected 1 or 2" >&2
        exit 2
    fi
    if [[ ! "$timeout_seconds" =~ ^[1-9][0-9]*$ ]]; then
        echo "invalid --timeout '$timeout_seconds': expected positive integer" >&2
        exit 2
    fi

    if [[ -z "${LM_TEST_DOCUMENT:-}" ]]; then
        if [[ -f "$project_root/.local/ctest/fixtures/多页 validation.odt" ]]; then
            export LM_TEST_DOCUMENT="$project_root/.local/ctest/fixtures/多页 validation.odt"
        elif [[ -f "$project_root/.local/fixtures/多页 validation.odt" ]]; then
            export LM_TEST_DOCUMENT="$project_root/.local/fixtures/多页 validation.odt"
        fi
    fi

    if [[ "$run_all" -eq 1 ]]; then
        if [[ "$suite_explicit" -eq 1 || ${#qtest_args[@]} -gt 0 ]]; then
            echo "--all-suites cannot be combined with --suite, --case, or extra Qt Test arguments" >&2
            exit 2
        fi
        base_evidence="${LM_DESIGN_EVIDENCE:-}"
        for current_suite in "${all_offscreen_suites[@]}"; do
            if [[ ! -x "$build_dir/$current_suite" ]]; then
                echo "missing test binary: $build_dir/$current_suite; build $current_suite first" >&2
                exit 127
            fi
            suite_name="${current_suite%-tests}"
            if [[ -n "$base_evidence" ]]; then
                suite_evidence="$base_evidence/$suite_name"
                mkdir -p "$suite_evidence"
                LM_DESIGN_EVIDENCE="$suite_evidence" python3 "$project_root/scripts/test/run-isolated-gui-tests.py" \
                    --owned-base "$project_root/.local/isolated-gui" \
                    --suite-name "$suite_name" \
                    ${authorization_args[@]+"${authorization_args[@]}"} --offscreen \
                    --timeout "$timeout_seconds" -- "$build_dir/$current_suite"
            else
                python3 "$project_root/scripts/test/run-isolated-gui-tests.py" \
                    --owned-base "$project_root/.local/isolated-gui" \
                    --suite-name "$suite_name" \
                    ${authorization_args[@]+"${authorization_args[@]}"} --offscreen \
                    --timeout "$timeout_seconds" -- "$build_dir/$current_suite"
            fi
        done
        exit 0
    fi

    if [[ ! "$suite" =~ ^classic-[a-z0-9-]+-ui-tests$ ]]; then
        echo "invalid --suite '$suite': expected classic-*-ui-tests" >&2
        exit 2
    fi
    if [[ "$suite" == "classic-wayland-feature-ui-tests" ]]; then
        echo "classic-wayland-feature-ui-tests requires private Wayland (--gui-only); run via ctest -R classic-wayland-feature-ui" >&2
        exit 2
    fi
    if [[ ! -x "$build_dir/$suite" ]]; then
        echo "missing test binary: $build_dir/$suite; build $suite first" >&2
        exit 127
    fi
    if [[ -n "${LM_DESIGN_EVIDENCE:-}" ]]; then
        mkdir -p "$LM_DESIGN_EVIDENCE"
    fi
    suite_name="${suite%-tests}"
    exec python3 "$project_root/scripts/test/run-isolated-gui-tests.py" \
        --owned-base "$project_root/.local/isolated-gui" \
        --suite-name "$suite_name" \
        ${authorization_args[@]+"${authorization_args[@]}"} --offscreen \
        --timeout "$timeout_seconds" -- "$build_dir/$suite" \
        ${qtest_args[@]+"${qtest_args[@]}"}
fi

exec "$build_dir/libreoffice-modern" --design-lab "$@"
