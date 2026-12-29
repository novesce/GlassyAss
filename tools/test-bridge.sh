#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# Run after build.sh. Exercise the Android JNI adapters on the host VM,
# which cannot load the Bionic shared library directly.
set -euo pipefail
cd "$(dirname "$0")/.."
source tools/gcc/gnu23.sh
out=build/bridge-test
mkdir -p "$out"
jdk=$(dirname "$(dirname "$(readlink -f "$(command -v javac)")")")
gcc "${gnu23_flags[@]}" -O2 -ffp-contract=off -Wall -Wextra -Werror -fPIC -shared -Wl,-z,defs \
    -I"$jdk/include" -I"$jdk/include/linux" native/{widgets,custom,look,pane,material,mini,setting_plan,mini_history,calculator,gallery,weather_plan}{,_jni}.c \
    native/{launch_shell,roles}{,_jni}.c native/preview_jni.c \
    native/spring_jni.c native/settings_ui_jni.c native/{workspace,preview,textures_jni,home,indicator,panels,labels_jni,label_cache,icon_cache}.c -lm -o "$out/libglassyass.so"
sdk=${ANDROID_SDK_ROOT:-${ANDROID_HOME:-$HOME/.local/share/pear-music/android-player/sdk}}
jar=${ANDROID_JAR:-$sdk/platforms/android-36/android.jar}
if [[ ! -f "$jar" ]]; then jar="$HOME/.cache/pear-launcher/android-36/android.jar"; fi
cp="$out:build/classes:$jar"
javac -cp "$cp" -d "$out" tests/{HomeMenuTest,WelcomePreviewTest,WidgetEditorTest,ControlEntryTest,look_editor,PaneTest,CoatingPlanTest,GlassTest,SettingsPresentationTest,MiniBridgeTest,MiniLayoutTest,WeatherBridgeTest,BuiltinTest,AppIconTest,LabelsTest,LanguageTest}.java
for test in HomeMenuTest WelcomePreviewTest WidgetEditorTest ControlEntryTest LookEditorTest PaneTest CoatingPlanTest GlassTest SettingsPresentationTest MiniBridgeTest MiniLayoutTest WeatherBridgeTest BuiltinTest AppIconTest LabelsTest LanguageTest; do
    java -ea -Xcheck:jni -Djava.library.path="$out" -cp "$cp" "org.glassyass.launcher.$test"
done

bash tools/test-theme-packs.sh
bash tools/port/review.sh --cpu-only
