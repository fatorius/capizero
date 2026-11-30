#!/usr/bin/env bash
# The output dataset is named ${OUT_PREFIX}_D${DEPTH}_Resolved.book —
# tuner-compatible, ready for `./capi_tuner_adam <file>`.
#
# Usage:
#   ./tools/datagen/run_selfplay.sh [workers] [games_per_worker] [out_prefix] [extra_selfplay_args...]
#
# Examples:
#   ./tools/datagen/run_selfplay.sh 8 1000 selfplay_run1
#   ./tools/datagen/run_selfplay.sh 8 500 myrun --time-per-move 200 --book openings.epd
#
# Resumable: if interrupted (Ctrl-C, sleep, crash), run the same command again.
#   - Phase A: each capi_selfplay keeps ${OUT_PREFIX}_raw_<i>.txt.progresso and
#     continues after its last finished game (same RNG stream). games_per_worker
#     may be raised on resume to play more games.
#   - Phase B: see run_resolve.sh.
# The run remembers the workers and the extra selfplay args
# (${OUT_PREFIX}_selfplay.config); a different value is refused, so a resumed
# run never mixes settings. Use a new out_prefix for a new dataset.
#
# Tuning notes:
#   - --time-per-move (default 100ms) controls Phase A search quality vs throughput.
#   - --depth-fixed N (Phase A alternative) for reproducible runs.
#   - Resolver depth (Phase B) is set via RESOLVE_DEPTH below, default 12 to
#     match the E12.33 dataset convention.

set -euo pipefail

WORKERS=${1:-8}
GAMES=${2:-1000}
OUT_PREFIX=${3:-selfplay}
shift 3 2>/dev/null || true
EXTRA_ARGS=("$@")

export RESOLVE_DEPTH=${RESOLVE_DEPTH:-12}
export RESOLVE_TT_MB=${RESOLVE_TT_MB:-16}

if [[ ! -x ./capi_selfplay ]]; then
    echo "error: ./capi_selfplay not found — run 'make selfplay' first" >&2
    exit 1
fi
if [[ ! -x ./capi_resolve ]]; then
    echo "error: ./capi_resolve not found — run 'make resolve' first" >&2
    exit 1
fi

raw_combined="${OUT_PREFIX}_raw.txt"

if [[ -f "${raw_combined}" ]]; then
    echo "==== Phase A already done: ${raw_combined} ($(wc -l < "${raw_combined}" | tr -d ' ') positions) ===="
else
    config_file="${OUT_PREFIX}_selfplay.config"
    config="workers=${WORKERS} args=${EXTRA_ARGS[*]:-}"
    if [[ -f "${config_file}" && "$(cat "${config_file}")" != "${config}" ]]; then
        echo "error: ${OUT_PREFIX} was started with: $(cat "${config_file}")" >&2
        echo "       this run asks for:          ${config}" >&2
        echo "       use the same settings to resume, or pick a new out_prefix" >&2
        exit 1
    fi
    echo "${config}" > "${config_file}"

    echo "==== Phase A: ${WORKERS} workers × ${GAMES} games ===="
    phase_a_start=$(date +%s)

    pids=()
    for i in $(seq 1 "${WORKERS}"); do
        seed=$((i * 1000 + RANDOM))     # ignored when the worker resumes
        out_file="${OUT_PREFIX}_raw_${i}.txt"
        ./capi_selfplay --games "${GAMES}" --out "${out_file}" --seed "${seed}" --resume \
            ${EXTRA_ARGS[@]+"${EXTRA_ARGS[@]}"} >> "${OUT_PREFIX}_worker_${i}.log" 2>&1 &
        pids+=($!)
    done
    status=0
    for pid in "${pids[@]}"; do
        wait "${pid}" || status=1
    done
    if (( status != 0 )); then
        echo "error: a selfplay worker failed — see ${OUT_PREFIX}_worker_*.log (rerun the same command to resume)" >&2
        exit 1
    fi

    phase_a_end=$(date +%s)
    echo "Phase A done in $((phase_a_end - phase_a_start))s"

    # Concatenate raw outputs; the rename makes the "Phase A done" state atomic.
    files=()
    for i in $(seq 1 "${WORKERS}"); do files+=("${OUT_PREFIX}_raw_${i}.txt"); done
    cat "${files[@]}" > "${raw_combined}.tmp"
    mv "${raw_combined}.tmp" "${raw_combined}"
    for f in "${files[@]}"; do rm -f "${f}" "${f}.progresso"; done
    rm -f "${config_file}"
    echo "Phase A produced $(wc -l < "${raw_combined}" | tr -d ' ') raw positions in ${raw_combined}"
fi

./tools/datagen/run_resolve.sh "${raw_combined}" "${WORKERS}" "${OUT_PREFIX}"
