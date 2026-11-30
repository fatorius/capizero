#!/usr/bin/env bash
# Usage:
#   ./tools/datagen/run_resolve.sh <raw_file> [workers] [out_prefix]
#
# Defaults: workers = all logical cores; out_prefix = raw file name without
# its "_raw.txt" suffix (sp_v1_raw.txt → sp_v1).
#
# Examples:
#   ./tools/datagen/run_resolve.sh sp_v1_raw.txt
#   RESOLVE_DEPTH=10 ./tools/datagen/run_resolve.sh sp_v1_raw.txt 8 sp_v1_d10
#
# Resumable: if interrupted (Ctrl-C, sleep, crash), run the same command again.
# The split chunks and the per-chunk outputs are kept in ${out_prefix}_resolve_work/
# and each capi_resolve continues after the last complete line it wrote. The
# work directory remembers the workers and depth; a different value is refused.
#
# On macOS the run is wrapped in `caffeinate -i` so the machine does not
# idle-sleep mid-run (lid-close sleep still applies — keep it open or on
# an external display, or run the whole thing under `caffeinate -s` on AC).

set -euo pipefail

RAW=${1:?usage: $0 <raw_file> [workers] [out_prefix]}
WORKERS=${2:-$( (sysctl -n hw.ncpu 2>/dev/null || nproc) )}
OUT_PREFIX=${3:-$(basename "${RAW}" .txt)}
OUT_PREFIX=${OUT_PREFIX%_raw}

RESOLVE_DEPTH=${RESOLVE_DEPTH:-12}
RESOLVE_TT_MB=${RESOLVE_TT_MB:-16}

# Re-exec under caffeinate once, if available.
if [[ -z "${CAPI_CAFFEINATED:-}" ]] && command -v caffeinate >/dev/null 2>&1; then
    export CAPI_CAFFEINATED=1
    exec caffeinate -i "$0" "$@"
fi

if [[ ! -x ./capi_resolve ]]; then
    echo "error: ./capi_resolve not found — run 'make resolve' first" >&2
    exit 1
fi

final_out="${OUT_PREFIX}_D${RESOLVE_DEPTH}_Resolved.book"
work_dir="${OUT_PREFIX}_resolve_work"

if [[ -f "${final_out}" && ! -d "${work_dir}" ]]; then
    echo "==== Already done: ${final_out} ($(wc -l < "${final_out}" | tr -d ' ') positions) ===="
    exit 0
fi
if [[ ! -f "${RAW}" ]]; then
    echo "error: ${RAW} not found" >&2
    exit 1
fi

total=$(wc -l < "${RAW}" | tr -d ' ')
chunk_prefix="${work_dir}/chunk_"
config="workers=${WORKERS} depth=${RESOLVE_DEPTH} tt_mb=${RESOLVE_TT_MB} raw=$(basename "${RAW}") lines=${total}"

if [[ -f "${work_dir}/config" ]]; then
    if [[ "$(cat "${work_dir}/config")" != "${config}" ]]; then
        echo "error: ${work_dir} was started with: $(cat "${work_dir}/config")" >&2
        echo "       this run asks for:             ${config}" >&2
        echo "       use the same settings to resume, or delete ${work_dir} to start over" >&2
        exit 1
    fi
    echo "==== Resuming Phase B in ${work_dir} ===="
else
    # Round-robin split, same as before (portable to macOS awk). The config
    # file is written last, so an interrupted split is simply redone.
    mkdir -p "${work_dir}"
    rm -f "${chunk_prefix}"*
    awk -v n="${WORKERS}" -v prefix="${chunk_prefix}" '
        { print > sprintf("%s%02d", prefix, (NR - 1) % n) }
    ' "${RAW}"
    echo "${config}" > "${work_dir}/config"
fi

echo "==== Phase B: ${total} positions, ${WORKERS} resolvers at depth ${RESOLVE_DEPTH} ===="
start=$(date +%s)

# Lines already resolved. Never fails (no .resolved yet is 0), because the
# script runs with set -e / pipefail.
resolved_so_far() {
    { cat "${chunk_prefix}"*.resolved 2>/dev/null || true; } | wc -l | tr -d ' '
}
done_start=$(resolved_so_far)

pids=()
for i in $(seq 0 $((WORKERS - 1))); do
    chunk=$(printf "%s%02d" "${chunk_prefix}" "${i}")
    [[ -f "${chunk}" ]] || continue
    ./capi_resolve --in "${chunk}" --out "${chunk}.resolved" --resume \
                   --depth "${RESOLVE_DEPTH}" --tt-mb "${RESOLVE_TT_MB}" \
        >> "${chunk}.log" 2>&1 &
    pids+=($!)
done

# Progress line every 5 minutes (ETA from this run's pace only).
(
    while sleep 300; do
        done_n=$(resolved_so_far)
        elapsed=$(( $(date +%s) - start ))
        new_n=$(( done_n - done_start ))
        if (( new_n > 0 )); then
            eta=$(( elapsed * (total - done_n) / new_n ))
            printf "[%s] %d/%d (%d%%) | elapsed %dm | ETA %dh%02dm\n" \
                "$(date '+%F %T')" "${done_n}" "${total}" $(( done_n * 100 / total )) \
                $(( elapsed / 60 )) $(( eta / 3600 )) $(( eta % 3600 / 60 ))
        fi
    done
) &
progress_pid=$!

status=0
for pid in "${pids[@]}"; do
    wait "${pid}" || status=1
done
kill "${progress_pid}" 2>/dev/null || true

end=$(date +%s)
echo "Phase B done in $((end - start))s"

if (( status != 0 )); then
    echo "error: a resolver failed — see ${work_dir}/*.log (rerun the same command to resume)" >&2
    exit 1
fi

cat "${chunk_prefix}"*.resolved > "${final_out}.tmp"
mv "${final_out}.tmp" "${final_out}"
rm -rf "${work_dir}"

echo "==== Done ===="
echo "Final dataset: ${final_out} ($(wc -l < "${final_out}" | tr -d ' ') positions)"
echo "Feed to tuner: ./capi_tuner_adam ${final_out}"
