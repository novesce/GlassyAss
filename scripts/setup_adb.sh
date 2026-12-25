#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# Sideload installer, default HOME role configurator, optional permission granter,
# and ART speed-profile AOT compiler for GlassyAss on an attached ADB device.
set -euo pipefail

PKG="org.glassyass.launcher"
SERIAL="${ADB_SERIAL:-}"
APK_PATH=""
GRANT_OPTIONAL=0

usage() {
    cat <<'EOF'
Usage: scripts/setup_adb.sh [options]
  --serial <id>       Target specific ADB device serial
  --apk <path>        Path to sideload APK (default: auto-detect in build/)
  --grant-optional    Grant optional runtime/appops permissions (overlay, write_settings, camera, media)
  -h, --help          Show this help
EOF
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        --serial) SERIAL="${2:?missing serial}"; shift 2 ;;
        --apk) APK_PATH="${2:?missing apk path}"; shift 2 ;;
        --grant-optional) GRANT_OPTIONAL=1; shift ;;
        -h|--help) usage; exit 0 ;;
        *) echo "Unknown argument: $1" >&2; usage >&2; exit 2 ;;
    esac
done

command -v adb >/dev/null 2>&1 || { echo "ERROR: adb not found in PATH" >&2; exit 1; }

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
if [[ -z "$APK_PATH" ]]; then
    for cand in \
        "$ROOT/build/GlassyAss-arm64-release.apk" \
        "$ROOT/build/GlassyAss-release.apk" \
        "$ROOT/build/GlassyAss.apk" \
        "$ROOT/build/glassyass.apk"; do
        if [[ -f "$cand" ]]; then
            APK_PATH="$cand"
            break
        fi
    done
fi

if [[ -z "$APK_PATH" || ! -f "$APK_PATH" ]]; then
    echo "ERROR: APK not found. Build first or pass --apk <path>." >&2
    exit 1
fi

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
    echo "[setup_adb] Using device: $ONLINE"
fi

echo "[setup_adb] Installing $APK_PATH ..."
"${ADB[@]}" install -r -d "$APK_PATH"

echo "[setup_adb] Setting default HOME role for $PKG ..."
"${ADB[@]}" shell cmd role add-role-holder --user 0 android.app.role.HOME "$PKG" || \
    echo "[setup_adb] WARN: cmd role failed (API < 29 or restricted); select GlassyAss in Home settings."

if [[ "$GRANT_OPTIONAL" -eq 1 ]]; then
    echo "[setup_adb] Granting optional permissions & appops ..."
    "${ADB[@]}" shell appops set "$PKG" SYSTEM_ALERT_WINDOW allow || true
    "${ADB[@]}" shell appops set "$PKG" WRITE_SETTINGS allow || true
    "${ADB[@]}" shell pm grant "$PKG" android.permission.CAMERA || true
    "${ADB[@]}" shell pm grant "$PKG" android.permission.READ_MEDIA_IMAGES || \
        "${ADB[@]}" shell pm grant "$PKG" android.permission.READ_EXTERNAL_STORAGE || true
fi

echo "[setup_adb] Compiling ART speed profile for $PKG ..."
"${ADB[@]}" shell cmd package compile -m speed -f "$PKG"

echo "[setup_adb] Done. Launching $PKG ..."
"${ADB[@]}" shell am start -a android.intent.action.MAIN -c android.intent.category.HOME -n "$PKG/.OsBridge" || true
