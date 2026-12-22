cmake_minimum_required(VERSION 3.5...3.29)
option(DUCKDB_WASM_EXTENSION "Whether compiling for Wasm target" OFF)

if(APPLE)
    set(PLATFORM "apple")
elseif(UNIX)
    set(PLATFORM "linux")
else()
    set(PLATFORM "win32")
endif()

###
# Configuration
###
if(NOT DEFINED EXTENSION_NAME)
    message(FATAL_ERROR "DuckDB extension name is required")
endif()
if (DEFINED TARGET_DUCKDB_VERSION_MAJOR)
    add_definitions(-DDUCKDB_EXTENSION_API_VERSION_MAJOR=${TARGET_DUCKDB_VERSION_MAJOR})
endif()
if (DEFINED TARGET_DUCKDB_VERSION_MINOR)
    add_definitions(-DDUCKDB_EXTENSION_API_VERSION_MINOR=${TARGET_DUCKDB_VERSION_MINOR})
endif()
if (DEFINED TARGET_DUCKDB_VERSION_PATCH)
    add_definitions(-DDUCKDB_EXTENSION_API_VERSION_PATCH=${TARGET_DUCKDB_VERSION_PATCH})
endif()

add_definitions(-DDUCKDB_EXTENSION_NAME=${EXTENSION_NAME})

if (DEFINED DUCKDB_EXTENSION_API_VERSION_UNSTABLE)
    add_definitions(-DDUCKDB_EXTENSION_API_VERSION_UNSTABLE=${DUCKDB_EXTENSION_API_VERSION_UNSTABLE})
endif()

###
# Build
###
project(${EXTENSION_NAME} LANGUAGES C)

# Create Extension library
if(NOT DEFINED DGGAL_DIR)
    if(DEFINED ENV{DGGAL_DIR})
        file(TO_CMAKE_PATH "$ENV{DGGAL_DIR}" DGGAL_DIR)
    else()
        set(DGGAL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../dggal")
    endif()
endif()

if(NOT DEFINED EC_DIR)
    if(DEFINED ENV{EC_DIR})
        file(TO_CMAKE_PATH "$ENV{EC_DIR}" EC_DIR)
    else()
        set(EC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../eC")
    endif()
endif()

if(NOT DEFINED ECSQLITE_DIR)
    if(DEFINED ENV{ECSQLITE_DIR})
        file(TO_CMAKE_PATH "$ENV{ECSQLITE_DIR}" ECSQLITE_DIR)
    else()
        set(ECSQLITE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../sqlite")
    endif()
endif()

if(NOT EXTENSION_NAME STREQUAL "dggal_store")
   set(EXTENSION_SOURCES
           src/dggal_ext.c
           src/dggal_common.c
           src/dggal_scalar.c
           src/dggal_hierarchy.c
           src/dggal_lists.c
           src/dggal_geom.c
           src/dggal_patch.c
           ${DGGAL_DIR}/bindings/c/dggal.c
           ${EC_DIR}/bindings/c/ecrt.c
   )

   # When compiled in-tree as part of a DuckDB build (via duckdb_extension_load(... SOURCE_DIR ...)),
   # DuckDB provides the C-API build helpers. Build through them so the static target is compiled with
   # DUCKDB_BUILD_STATIC_EXTENSION and tagged DUCKDB_EXTENSION_KIND=CAPI, letting DuckDB's generated
   # loader statically link and auto-register the extension - no separate wrapper CMakeLists needed.
   # Stable vs unstable is driven by the same variables the standalone build uses:
   # DUCKDB_EXTENSION_API_VERSION_UNSTABLE selects the unstable API, otherwise the stable API is targeted
   # at TARGET_DUCKDB_VERSION_*. In-tree neither is set by default, so it falls back to the unstable
   # helpers, which target the exact DuckDB being built.
   if(COMMAND build_static_extension_capi_unstable)
       if(DEFINED DUCKDB_EXTENSION_API_VERSION_UNSTABLE OR NOT DEFINED TARGET_DUCKDB_VERSION_MAJOR)
           build_loadable_extension_capi_unstable(${EXTENSION_NAME} ${EXTENSION_SOURCES})
           build_static_extension_capi_unstable(${EXTENSION_NAME} ${EXTENSION_SOURCES})
       else()
           # TARGET_DUCKDB_VERSION_MINOR/PATCH may be unset - either from a partial standalone
           # TARGET_DUCKDB_VERSION (e.g. "v1" or "v1.2"), or from a duckdb_extension_load() caller that
           # only defines a partial version. The stable helpers take MAJOR MINOR PATCH positionally, so
           # default the missing parts to 0 (semver: "v1" -> 1.0.0).
           if(NOT DEFINED TARGET_DUCKDB_VERSION_MINOR)
               set(TARGET_DUCKDB_VERSION_MINOR 0)
           endif()
           if(NOT DEFINED TARGET_DUCKDB_VERSION_PATCH)
               set(TARGET_DUCKDB_VERSION_PATCH 0)
           endif()
           build_loadable_extension_capi(${EXTENSION_NAME} ${TARGET_DUCKDB_VERSION_MAJOR} ${TARGET_DUCKDB_VERSION_MINOR} ${TARGET_DUCKDB_VERSION_PATCH} ${EXTENSION_SOURCES})
           build_static_extension_capi(${EXTENSION_NAME} ${TARGET_DUCKDB_VERSION_MAJOR} ${TARGET_DUCKDB_VERSION_MINOR} ${TARGET_DUCKDB_VERSION_PATCH} ${EXTENSION_SOURCES})
       endif()
       foreach(_capi_target ${EXTENSION_NAME}_loadable_extension ${EXTENSION_NAME}_extension)
           target_include_directories(${_capi_target} PRIVATE src/include)
       endforeach()
       return()
   endif()

   if (DUCKDB_WASM_EXTENSION)
   	add_library(${EXTENSION_NAME} STATIC ${EXTENSION_SOURCES})
   else()
   	add_library(${EXTENSION_NAME} SHARED ${EXTENSION_SOURCES})
   endif()

   # Hide symbols
   set(CMAKE_CXX_VISIBILITY_PRESET hidden)
   set(CMAKE_C_VISIBILITY_PRESET hidden)
   set(VISIBILITY_INLINES_HIDDEN ON)
   set(CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE} -s")
   set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -s")

   if(WIN32)
      set_target_properties(dggal PROPERTIES PREFIX "")
   endif()

   target_compile_options(${EXTENSION_NAME} PRIVATE -std=gnu11 -fno-strict-aliasing -fpic -DEC_STATIC)

   # Include own headers
   target_include_directories(${EXTENSION_NAME} PRIVATE src/include)

   # Include DuckDB C API headers
   target_include_directories(${EXTENSION_NAME} PRIVATE duckdb_capi)

   target_include_directories(${EXTENSION_NAME} PRIVATE
           ${DGGAL_DIR}/bindings/c
           ${EC_DIR}/bindings/c
   )

   target_link_libraries(${EXTENSION_NAME} PRIVATE
           ${DGGAL_DIR}/obj/${PLATFORM}/lib/libdggalStatic.a
           ${EC_DIR}/obj/${PLATFORM}/lib/libecrtStatic.a
           ${EC_DIR}/deps/zlib/obj/release.${PLATFORM}/libz.a
           m
           dl
           pthread
   )

   if(WIN32)
      target_link_libraries(dggal PRIVATE
          winmm
          mpr
      )
   endif()

else()
   # dggal_store extension target
    add_library(dggal_store SHARED
        src/dggal_store_ext.c
        src/dggal_common.c
        src/dggal_scalar.c
        src/dggal_hierarchy.c
        src/dggal_lists.c
        src/dggal_geom.c
        src/dggal_patch.c
        src/dggal_store.c
        ${DGGAL_DIR}/dggsStore/bindings/c/dggsStore.c
        ${DGGAL_DIR}/bindings/c/dggal.c
        ${EC_DIR}/bindings/c/ecrt.c
    )

    set(CMAKE_C_VISIBILITY_PRESET hidden)
    set(VISIBILITY_INLINES_HIDDEN ON)
    set(CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE} -s")

    if(WIN32)
        set_target_properties(dggal_store PROPERTIES PREFIX "")
    endif()

    target_compile_options(dggal_store PRIVATE -std=gnu11 -fno-strict-aliasing -fpic -DEC_STATIC)

    target_include_directories(dggal_store PRIVATE
        duckdb_capi
        ${DGGAL_DIR}/dggsStore/bindings/c
        ${DGGAL_DIR}/bindings/c
        ${EC_DIR}/bindings/c
    )

    target_link_libraries(dggal_store PRIVATE
        ${DGGAL_DIR}/dggsStore/obj/static.${PLATFORM}/libdggsStore.a
        ${DGGAL_DIR}/obj/${PLATFORM}/lib/libdggalStatic.a
        ${ECSQLITE_DIR}/obj/${PLATFORM}/lib/libeCSQLiteStatic.a
        ${EC_DIR}/obj/${PLATFORM}/lib/libecrtStatic.a
        ${EC_DIR}/deps/zlib/obj/release.${PLATFORM}/libz.a
        m
        dl
        pthread
    )

    if(WIN32)
       target_link_libraries(dggal_store PRIVATE
           winmm
           mpr
       )
    endif()

    if(UNIX AND NOT APPLE)
        target_link_options(dggal_store PRIVATE "-Wl,--exclude-libs,ALL")
    endif()
endif()
