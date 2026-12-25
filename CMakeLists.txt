# SPDX-License-Identifier: GPL-3.0-only
cmake_minimum_required(VERSION 3.22)
project(GlassyAss C)

set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

option(GLASSYASS_NO_OPT "One-command toggle disabling LTO/PGO/ICF for fast debug or fallback builds" OFF)
option(GLASSYASS_STANDALONE_LEGACY "Build standalone GlassyAss Legacy C23 library" OFF)
set(GLASSYASS_PGO "" CACHE STRING "Two-stage GCC PGO mode: generate | use | empty")
set(GLASSYASS_PGO_DIR "${CMAKE_BINARY_DIR}/pgo-data" CACHE PATH "GCC PGO profile directory")
set(GLASSYASS_AUTOFDO "" CACHE FILEPATH "Optional AutoFDO profile path (-fauto-profile)")

set(GLASSYASS_CORE_SOURCES
  src/core/arena.c
  src/core/atrace.c
  src/core/catalog_soa.c
  src/core/fuzzy_search.c
  src/core/launcher_state.c
  src/core/persistence.c
  src/core/physics.c
  src/core/ringbuf.c
  src/simd/simd_dispatch.c
  src/simd/simd_kernels.c
  src/gfx/atlas_packer.c
  src/gfx/ttf_font.c
  src/gfx/ui_renderer.c
  src/gfx/vulkan_renderer.c
  src/input/input_engine.c
  src/input/pacing.c
  src/legacy/legacy_compat.c
  src/legacy/legacy_workspace.c
  shim/os_bridge_jni.c
  src/main_native.c
)

set(GLASSYASS_ENGINE_MATH_SOURCES
  native/art.c
  native/calculator.c
  native/cards.c
  native/control_edge.c
  native/control_edit.c
  native/control_layout.c
  native/control_settings.c
  native/desk.c
  native/dialplan.c
  native/find.c
  native/folder.c
  native/glass/software_glass.c
  native/home.c
  native/icon.c
  native/icon_cache.c
  native/indicator.c
  native/launch.c
  native/launcher_glass.c
  native/memoryplan.c
  native/mini.c
  native/mobile.c
  native/panels.c
  native/prefsmodel.c
  native/preview.c
  native/roles.c
  native/scene_cache.c
  native/search.c
  native/sections.c
  native/shelf.c
  native/toggle.c
  native/whitesur.c
  native/widgets.c
  native/workspace.c
)

set(TARGET_NAME glassyass)
if(GLASSYASS_STANDALONE_LEGACY)
  set(TARGET_NAME glassyass_legacy)
endif()

add_library(${TARGET_NAME} SHARED ${GLASSYASS_CORE_SOURCES} ${GLASSYASS_ENGINE_MATH_SOURCES})

target_include_directories(${TARGET_NAME} PRIVATE
  ${CMAKE_SOURCE_DIR}/generated
  ${CMAKE_SOURCE_DIR}/src
  ${CMAKE_SOURCE_DIR}/src/core
  ${CMAKE_SOURCE_DIR}/shim
  ${CMAKE_SOURCE_DIR}/native
)

if(GLASSYASS_STANDALONE_LEGACY)
  target_compile_definitions(${TARGET_NAME} PRIVATE GLASSYASS_STANDALONE_LEGACY=1)
endif()

set(RELEASE_FLAGS
  -fvisibility=hidden
  -fno-plt
  -fomit-frame-pointer
  -fno-exceptions
  -fno-unwind-tables
  -fno-asynchronous-unwind-tables
  -fstrict-aliasing
  -fmerge-all-constants
  -ffunction-sections
  -fdata-sections
  -Wall -Wextra -Werror
)

if(NOT GLASSYASS_NO_OPT)
  list(APPEND RELEASE_FLAGS -O3 -flto=auto -fno-fat-lto-objects -fvect-cost-model=dynamic)
  if(GLASSYASS_PGO STREQUAL "generate")
    list(APPEND RELEASE_FLAGS -fprofile-generate "-fprofile-dir=${GLASSYASS_PGO_DIR}")
  elseif(GLASSYASS_PGO STREQUAL "use")
    list(APPEND RELEASE_FLAGS -fprofile-use -fprofile-correction "-fprofile-dir=${GLASSYASS_PGO_DIR}")
  endif()
  if(GLASSYASS_AUTOFDO)
    list(APPEND RELEASE_FLAGS "-fauto-profile=${GLASSYASS_AUTOFDO}")
  endif()
else()
  list(APPEND RELEASE_FLAGS -O2 -fno-lto)
endif()

target_compile_options(${TARGET_NAME} PRIVATE ${RELEASE_FLAGS})

# Isolate -ffast-math strictly to non-IEEE spring/gesture/animation physics TU
set_source_files_properties(src/core/physics.c PROPERTIES COMPILE_OPTIONS "-ffast-math")
set_source_files_properties(${GLASSYASS_ENGINE_MATH_SOURCES} PROPERTIES
  COMPILE_OPTIONS "-fno-math-errno;-ffp-contract=off;-Wno-unused-parameter"
)

if(ANDROID OR GLASSYASS_ANDROID_CROSS)
  target_compile_options(${TARGET_NAME} PRIVATE -include "${CMAKE_SOURCE_DIR}/tools/android-gcc.h")
  target_link_options(${TARGET_NAME} PRIVATE
    -nostdlib
    -Wl,-soname,lib${TARGET_NAME}.so
    -Wl,--gc-sections
    -Wl,-z,relro
    -Wl,-z,now
    -Wl,-z,noexecstack
    -Wl,-z,text
    -Wl,-O3
    -Wl,--no-undefined
    -Wl,--hash-style=both
    -Wl,-z,max-page-size=16384
    -Wl,-z,common-page-size=16384
    "${NDK_API_LIB}/crtbegin_so.o"
    "${NDK_API_LIB}/libandroid.so"
    "${NDK_API_LIB}/liblog.so"
    "${NDK_API_LIB}/libjnigraphics.so"
    "${NDK_API_LIB}/libdl.so"
    "${NDK_API_LIB}/libm.so"
    "${NDK_API_LIB}/libc.so"
    "${NDK_API_LIB}/crtend_so.o"
  )
endif()
