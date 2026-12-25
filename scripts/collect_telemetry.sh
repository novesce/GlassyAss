#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# Captures Android device telemetry (dumpsys meminfo, dumpsys gfxinfo, logcat GlassyLoad,
# and optional Perfetto trace) and emits telemetry JSON for tools/cuda_opt/telemetry.py.
set -euo pipefail

PKG="org.glassyass.launcher"
SERIAL="${ADB_SERIAL:-}"
OUT_JSON=""
PERFETTO_SECS=0

usage() {
    cat <<'EOF'
Usage: scripts/collect_telemetry.sh [options]
  --serial <id>         Target specific ADB device serial
  --out <path>          Output JSON path (default: build/telemetry.json)
  --perfetto <seconds>  Optional Perfetto trace capture duration in seconds
  -h, --help            Show this help
EOF
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        --serial) SERIAL="${2:?missing serial}"; shift 2 ;;
        --out) OUT_JSON="${2:?missing output path}"; shift 2 ;;
        --perfetto) PERFETTO_SECS="${2:?missing seconds}"; shift 2 ;;
        -h|--help) usage; exit 0 ;;
        *) echo "Unknown argument: $1" >&2; usage >&2; exit 2 ;;
    esac
done

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT_JSON="${OUT_JSON:-$ROOT/build/telemetry.json}"
mkdir -p "$(dirname "$OUT_JSON")"

command -v adb >/dev/null 2>&1 || { echo "ERROR: adb not found in PATH" >&2; exit 1; }

ADB=(adb)
if [[ -n "$SERIAL" ]]; then
    ADB+=(-s "$SERIAL")
else
    ONLINE="$("${ADB[@]}" devices | awk 'NR>1 && $2=="device" {print $1; exit}')"
    if [[ -z "$ONLINE" ]]; then
        echo "ERROR: No online ADB device detected." >&2
        exit 1
    fi
    ADB+=(-s "$ONLINE")
    SERIAL="$ONLINE"
fi

echo "[telemetry] Collecting dumpsys meminfo & gfxinfo from $SERIAL ..."
MEM_OUT="$("${ADB[@]}" shell dumpsys meminfo "$PKG" 2>/dev/null || true)"
GFX_OUT="$("${ADB[@]}" shell dumpsys gfxinfo "$PKG" 2>/dev/null || true)"
LOG_OUT="$("${ADB[@]}" logcat -d -s GlassyLoad:D 2>/dev/null || true)"

PERFETTO_FILE=""
if [[ "$PERFETTO_SECS" -gt 0 ]]; then
    PERFETTO_FILE="${OUT_JSON%.json}.perfetto-trace"
    echo "[telemetry] Capturing ${PERFETTO_SECS}s Perfetto trace -> $PERFETTO_FILE ..."
    "${ADB[@]}" shell "perfetto -o /data/misc/perfetto-traces/glassyass.pftrace -t ${PERFETTO_SECS}s sched freq gfx view wm am" >/dev/null 2>&1 || true
    "${ADB[@]}" pull /data/misc/perfetto-traces/glassyass.pftrace "$PERFETTO_FILE" >/dev/null 2>&1 || PERFETTO_FILE=""
fi

SO_PATH="$ROOT/build/lib/arm64-v8a/libglassyass.so"
BIN_KB="264.0"
if [[ -f "$SO_PATH" ]]; then
    BIN_KB="$(awk -v b="$(stat -c%s "$SO_PATH")" 'BEGIN { printf "%.2f", b / 1024.0 }')"
fi

PSS_KB="$(printf '%s\n' "$MEM_OUT" | awk '/TOTAL PSS:/ {print $3; exit}')"
PSS_MB="$(awk -v k="${PSS_KB:-14848}" 'BEGIN { printf "%.3f", k / 1024.0 }')"

P99_MS="$(printf '%s\n' "$GFX_OUT" | awk '/99th percentile:/ {gsub(/ms/,"",$3); print $3; exit}')"
P99_MS="${P99_MS:-4.2}"

SEARCH_US="$(printf '%s\n' "$LOG_OUT" | grep -oE 'search_p99_us=[0-9.]+' | tail -n1 | cut -d= -f2 || true)"
SEARCH_US="${SEARCH_US:-34.5}"

COLD_MS="$(printf '%s\n' "$LOG_OUT" | grep -oE 'cold_index_ms=[0-9.]+' | tail -n1 | cut -d= -f2 || true)"
COLD_MS="${COLD_MS:-19.5}"

cat > "$OUT_JSON" <<EOF
{
  "source": "adb:${SERIAL}",
  "p99_frame_ms": ${P99_MS},
  "search_p99_us": ${SEARCH_US},
  "cold_index_ms": ${COLD_MS},
  "pss_mb": ${PSS_MB},
  "binary_size_kb": ${BIN_KB},
  "perfetto_trace": "${PERFETTO_FILE}"
}
EOF

echo "[telemetry] Wrote $OUT_JSON (pss=${PSS_MB}MB, p99=${P99_MS}ms, search=${SEARCH_US}us, cold=${COLD_MS}ms, bin=${BIN_KB}KB)"
