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

# Building eC and DGGAL static libraries automatically via Make
find_program(MAKE_EXE NAMES gmake mingw32-make make REQUIRED)

if(WIN32)
    find_program(SH_EXE sh.exe)
    if(SH_EXE)
        set(EC_MSYS_FLAG MSYSCON=y)
    else()
        set(EC_MSYS_FLAG "")
    endif()

    if(NOT MINGW)
        set(EC_MAKE_FLAGS ${EC_MSYS_FLAG} V=1 CC=x86_64-w64-mingw32-gcc CPP=x86_64-w64-mingw32-gcc LD=x86_64-w64-mingw32-gcc ECFLAGS="-D_X86INTRIN_H_INCLUDED -D_IMMINTRIN_H_INCLUDED")
    else()
        set(EC_MAKE_FLAGS ${EC_MSYS_FLAG} GCC_FLAGS="-D_X86INTRIN_H_INCLUDED -D_IMMINTRIN_H_INCLUDED")
    endif()
else()
    set(EC_MAKE_FLAGS "")
endif()

if(DEFINED ENV{CMAKE_BUILD_PARALLEL_LEVEL} AND NOT "$ENV{CMAKE_BUILD_PARALLEL_LEVEL}" STREQUAL "")
    set(N_JOBS "$ENV{CMAKE_BUILD_PARALLEL_LEVEL}")
else()
    include(ProcessorCount)
    ProcessorCount(N_JOBS)
    if(N_JOBS EQUAL 0)
        set(N_JOBS 4)
    endif()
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
        set(DGGAL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/dggal")
    endif()
endif()

if(NOT DEFINED EC_DIR)
    if(DEFINED ENV{EC_DIR})
        file(TO_CMAKE_PATH "$ENV{EC_DIR}" EC_DIR)
    else()
        set(EC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/eC")
    endif()
endif()

if(NOT DEFINED ECSQLITE_DIR)
    if(DEFINED ENV{ECSQLITE_DIR})
        file(TO_CMAKE_PATH "$ENV{ECSQLITE_DIR}" ECSQLITE_DIR)
    else()
        set(ECSQLITE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/sqlite")
    endif()
endif()

add_custom_target(build_dggal_deps
    COMMAND ${MAKE_EXE} -C "${EC_DIR}/deps/zlib" -j${N_JOBS} ${EC_MAKE_FLAGS}
    COMMAND ${MAKE_EXE} -C "${EC_DIR}" bootstrap -j${N_JOBS} DISABLE_MEMMGR=y USE_ATOMICS=y ${EC_MAKE_FLAGS}
    COMMAND ${CMAKE_COMMAND} -E make_directory "${EC_DIR}/ecrt/obj/release.win32"
    COMMAND "${EC_DIR}/bootstrap/obj/bin.win32/ecc.exe" -std=gnu11 -cpp x86_64-w64-mingw32-gcc -D_X86INTRIN_H_INCLUDED -D_IMMINTRIN_H_INCLUDED -I"${EC_DIR}/deps/zlib/src" -DBUILDING_ECRT -c "${EC_DIR}/ecrt/src/types/String.ec" -o "${EC_DIR}/ecrt/obj/release.win32/String.c" -symbols "${EC_DIR}/ecrt/obj/release.win32/"
    COMMAND ${MAKE_EXE} -C "${EC_DIR}" -j${N_JOBS} DISABLE_MEMMGR=y USE_ATOMICS=y ${EC_MAKE_FLAGS}
    COMMAND ${MAKE_EXE} -C "${DGGAL_DIR}" -j${N_JOBS} ${EC_MAKE_FLAGS}
    BYPRODUCTS
        "${DGGAL_DIR}/obj/${PLATFORM}/lib/libdggalStatic.a"
        "${EC_DIR}/obj/${PLATFORM}/lib/libecrtStatic.a"
        "${EC_DIR}/deps/zlib/obj/release.${PLATFORM}/libz.a"
    COMMENT "Building zlib, eC, and DGGAL static libraries with ${N_JOBS} jobs..."
)

if(EXTENSION_NAME STREQUAL "dggal_store")
    add_custom_target(build_dggal_store_deps
        DEPENDS build_dggal_deps
        COMMAND ${MAKE_EXE} -C "${ECSQLITE_DIR}" -j${N_JOBS} ${EC_MAKE_FLAGS}
        COMMAND ${MAKE_EXE} -C "${ECSQLITE_DIR}" -f Makefile.static -j${N_JOBS} ${EC_MAKE_FLAGS}
        COMMAND ${MAKE_EXE} -C "${DGGAL_DIR}/dggsStore" -f Makefile.static -j${N_JOBS} ${EC_MAKE_FLAGS}
        BYPRODUCTS
            "${DGGAL_DIR}/dggsStore/obj/static.${PLATFORM}/libdggsStore.a"
            "${ECSQLITE_DIR}/obj/${PLATFORM}/lib/libeCSQLiteStatic.a"
        COMMENT "Building eCSQLite and dggsStore static libraries..."
    )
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

   add_dependencies(${EXTENSION_NAME} build_dggal_deps)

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
   )

   if(UNIX)
       target_link_libraries(${EXTENSION_NAME} PRIVATE m dl pthread)
   endif()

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

    add_dependencies(dggal_store build_dggal_store_deps)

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
    )

    if(UNIX)
       target_link_libraries(${EXTENSION_NAME} PRIVATE m dl pthread)
    endif()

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
