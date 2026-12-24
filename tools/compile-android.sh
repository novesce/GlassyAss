#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# Optional post-install ART compilation for one explicitly selected device.
set -euo pipefail
if (( $# != 1 )) || [[ -z "$1" || $1 == -* ]]; then
    echo "Usage: $0 ANDROID_SERIAL" >&2
    exit 2
fi
target=(adb -s "$1")
app=org.glassyass.launcher
"${target[@]}" shell pm path "$app" | grep '^package:' >/dev/null
result=$("${target[@]}" shell cmd package compile -m speed -f "$app" | tr -d '\r')
printf '%s\n' "$result"
grep -qx 'Success' <<<"$result"
# Android versions vary in the fields they include in dumpsys.
"${target[@]}" shell dumpsys package dexopt | awk -v pkg="[$app]" '
    $1 == pkg { active=1; next }
    active && /^  \[/ {active=0}
    active && /\[status=/ {print}
'
