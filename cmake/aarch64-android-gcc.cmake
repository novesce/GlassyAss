# SPDX-License-Identifier: GPL-3.0-only
# CMake toolchain file for cross-compiling pure C23 arm64-v8a Android libraries
# using aarch64-linux-gnu-gcc against Android NDK r29 Bionic sysroot.

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)
set(GLASSYASS_ANDROID_CROSS TRUE)
set(ANDROID_ABI "arm64-v8a")
set(ANDROID_API 26)

if(NOT DEFINED ANDROID_NDK_HOME)
  if(DEFINED ENV{ANDROID_NDK_HOME})
    set(ANDROID_NDK_HOME "$ENV{ANDROID_NDK_HOME}")
  elseif(EXISTS "$ENV{HOME}/.cache/glassyass/android-sdk/ndk/29.0.14206865")
    set(ANDROID_NDK_HOME "$ENV{HOME}/.cache/glassyass/android-sdk/ndk/29.0.14206865")
  elseif(EXISTS "$ENV{HOME}/.cache/pear-launcher/android-ndk-r29")
    set(ANDROID_NDK_HOME "$ENV{HOME}/.cache/pear-launcher/android-ndk-r29")
  else()
    message(FATAL_ERROR "Set ANDROID_NDK_HOME to Android NDK r29")
  endif()
endif()

set(NDK_SYSROOT "${ANDROID_NDK_HOME}/toolchains/llvm/prebuilt/linux-x86_64/sysroot")
set(NDK_TARGET "aarch64-linux-android")
set(NDK_API_LIB "${NDK_SYSROOT}/usr/lib/${NDK_TARGET}/${ANDROID_API}")

find_program(AARCH64_GCC
  NAMES aarch64-linux-gnu-gcc
  PATHS "$ENV{HOME}/.cache/glassyass/cross/usr/bin" /usr/bin /usr/local/bin
  REQUIRED
)
find_program(AARCH64_AR
  NAMES aarch64-linux-gnu-gcc-ar aarch64-linux-gnu-ar
  PATHS "$ENV{HOME}/.cache/glassyass/cross/usr/bin" /usr/bin /usr/local/bin
  REQUIRED
)
find_program(AARCH64_RANLIB
  NAMES aarch64-linux-gnu-gcc-ranlib aarch64-linux-gnu-ranlib
  PATHS "$ENV{HOME}/.cache/glassyass/cross/usr/bin" /usr/bin /usr/local/bin
  REQUIRED
)
find_program(AARCH64_STRIP
  NAMES aarch64-linux-gnu-strip
  PATHS "$ENV{HOME}/.cache/glassyass/cross/usr/bin" /usr/bin /usr/local/bin
  REQUIRED
)

set(CMAKE_C_COMPILER "${AARCH64_GCC}")
set(CMAKE_AR "${AARCH64_AR}" CACHE FILEPATH "" FORCE)
set(CMAKE_RANLIB "${AARCH64_RANLIB}" CACHE FILEPATH "" FORCE)
set(CMAKE_STRIP "${AARCH64_STRIP}" CACHE FILEPATH "" FORCE)
set(CMAKE_C_COMPILER_WORKS TRUE)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

execute_process(
  COMMAND "${AARCH64_GCC}" -print-file-name=include
  OUTPUT_VARIABLE GCC_BUILTIN_INCLUDE
  OUTPUT_STRIP_TRAILING_WHITESPACE
)

set(GLASSYASS_BIONIC_FLAGS
  "-march=armv8-a -ffixed-x18 -mno-outline-atomics -std=c23 -fPIC"
  "--sysroot=${NDK_SYSROOT} -nostdinc"
  "-isystem ${GCC_BUILTIN_INCLUDE}"
  "-isystem ${NDK_SYSROOT}/usr/include/${NDK_TARGET}"
  "-isystem ${NDK_SYSROOT}/usr/include"
  "-D__ANDROID__=1 -D__ANDROID_API__=${ANDROID_API} -D__ANDROID_MIN_SDK_VERSION__=${ANDROID_API} -D_GNU_SOURCE"
)
string(JOIN " " GLASSYASS_BIONIC_FLAGS_STR ${GLASSYASS_BIONIC_FLAGS})

set(CMAKE_C_FLAGS_INIT "${GLASSYASS_BIONIC_FLAGS_STR}")
set(CMAKE_FIND_ROOT_PATH "${NDK_SYSROOT}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
