# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.22)
project(origamiking_dsmod LANGUAGES C CXX)

if(ANDROID AND NOT ANDROID_STL STREQUAL "c++_static")
    message(FATAL_ERROR "Native DSMod modules must use -DANDROID_STL=c++_static")
endif()

set(_default_eden_root "$ENV{EDEN_SOURCE_ROOT}")
if(NOT _default_eden_root)
    set(_default_eden_root "C:/Users/jhhar/OneDrive/Documents/Projects/eden-duo-build")
endif()
set(EDEN_SOURCE_ROOT "${_default_eden_root}" CACHE PATH "Path to Eden Duo checkout containing src/core/mods/dsmod_module_abi.h")

if(NOT IS_ABSOLUTE "${EDEN_SOURCE_ROOT}")
    get_filename_component(EDEN_SOURCE_ROOT "${EDEN_SOURCE_ROOT}" ABSOLUTE)
endif()

foreach(header IN ITEMS dsmod_module_abi.h dsmod_module_extensions.h modules/dsmod_module_sdk.h)
    if(NOT EXISTS "${EDEN_SOURCE_ROOT}/src/core/mods/${header}")
        message(FATAL_ERROR "Eden Duo SDK header missing: ${EDEN_SOURCE_ROOT}/src/core/mods/${header}")
    endif()
endforeach()

set(EDEN_CPM_CACHE "${EDEN_SOURCE_ROOT}/.cache/cpm" CACHE PATH "Eden CPM cache")
file(GLOB TOK_ZSTD_LIB LIST_DIRECTORIES true "${EDEN_CPM_CACHE}/zstd/*/lib")
list(LENGTH TOK_ZSTD_LIB zstd_count)
if(NOT zstd_count EQUAL 1)
    message(FATAL_ERROR "Expected one zstd source in ${EDEN_CPM_CACHE}/zstd")
endif()
list(GET TOK_ZSTD_LIB 0 TOK_ZSTD_LIB)
set(TOK_ZSTD_SOURCES
    "${TOK_ZSTD_LIB}/common/entropy_common.c"
    "${TOK_ZSTD_LIB}/common/error_private.c"
    "${TOK_ZSTD_LIB}/common/fse_decompress.c"
    "${TOK_ZSTD_LIB}/common/xxhash.c"
    "${TOK_ZSTD_LIB}/common/zstd_common.c"
    "${TOK_ZSTD_LIB}/decompress/huf_decompress.c"
    "${TOK_ZSTD_LIB}/decompress/zstd_ddict.c"
    "${TOK_ZSTD_LIB}/decompress/zstd_decompress.c"
    "${TOK_ZSTD_LIB}/decompress/zstd_decompress_block.c"
)
set_source_files_properties(${TOK_ZSTD_SOURCES} PROPERTIES
    COMPILE_DEFINITIONS "ZSTD_DISABLE_ASM=1;ZSTD_MULTITHREAD=0;XXH_NAMESPACE=TOK_"
)

add_library(dsmod-origamiking SHARED
    src/main.cpp
    src/bflyt.cpp
    src/bflyt.h
    src/tex_decode.cpp
    src/tex_decode.h
    src/msbt.cpp
    src/msbt.h
    "${EDEN_SOURCE_ROOT}/externals/bc_decoder/bc_decoder.cpp"
    ${TOK_ZSTD_SOURCES}
    "${EDEN_SOURCE_ROOT}/src/core/mods/dsmod_module_abi.h"
    "${EDEN_SOURCE_ROOT}/src/core/mods/dsmod_module_extensions.h"
    "${EDEN_SOURCE_ROOT}/src/core/mods/modules/dsmod_module_sdk.h"
)

target_compile_features(dsmod-origamiking PRIVATE cxx_std_20)
target_include_directories(dsmod-origamiking PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/src"
    "${EDEN_SOURCE_ROOT}/src"
    "${EDEN_SOURCE_ROOT}/externals/bc_decoder"
    "${TOK_ZSTD_LIB}"
)

set_target_properties(dsmod-origamiking PROPERTIES
    PREFIX ""
    OUTPUT_NAME "0100A3900C3E2000"
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
)

if(MSVC)
    target_link_options(dsmod-origamiking PRIVATE
        "/EXPORT:eden_dsmod_get_module"
        "/EXPORT:eden_dsmod_get_extensions"
    )
endif()

if(UNIX AND NOT APPLE)
    set(_exports_script "{\n    global:\n        eden_dsmod_get_module;\n        eden_dsmod_get_extensions;\n    local:\n        *;\n};\n")
    set(_exports_file "${CMAKE_CURRENT_BINARY_DIR}/dsmod-origamiking.exports")
    file(GENERATE OUTPUT "${_exports_file}" CONTENT "${_exports_script}")
    target_link_options(dsmod-origamiking PRIVATE
        "-Wl,--no-undefined"
        "-Wl,--version-script=${_exports_file}"
    )
    set_property(TARGET dsmod-origamiking APPEND PROPERTY LINK_DEPENDS "${_exports_file}")
endif()

if(ANDROID)
    target_link_options(dsmod-origamiking PRIVATE "-Wl,--exclude-libs,ALL")
endif()
