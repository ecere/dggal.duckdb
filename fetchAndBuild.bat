@echo off
setlocal EnableDelayedExpansion

echo This script attempts to fetch and build eC, DGGAL, eCSQLite, and the DGGAL extensions for DuckDB.
echo Please make sure you have git, CMake, GNU Make, zlib, and a C compiler (such as MinGW-w64) installed.
echo.
echo Building in 'dgduckbuild' directory...

if not exist "dgduckbuild" (
    mkdir "dgduckbuild"
    if errorlevel 1 goto :error
)

cd /d "dgduckbuild"
if errorlevel 1 goto :error
set "BUILD_DIR=%CD%"

echo.
echo **************************************
echo ******** Fetching Repositories *******
echo **************************************

echo Fetching eC core development environment...
if exist "eC\.git\" (
    git -C eC pull
    if errorlevel 1 goto :error
) else (
    git clone -b main --single-branch --recurse-submodules https://github.com/ecere/eC
    if errorlevel 1 goto :error
)

echo Fetching DGGAL...
if exist "dggal\.git\" (
    git -C dggal pull
    if errorlevel 1 goto :error
) else (
    git clone -b main --single-branch https://github.com/ecere/dggal
    if errorlevel 1 goto :error
)

echo Fetching eC SQLite bindings...
if exist "sqlite\.git\" (
    git -C sqlite pull
    if errorlevel 1 goto :error
) else (
    git clone -b main --single-branch https://github.com/ecere/sqlite
    if errorlevel 1 goto :error
)

echo Fetching DGGAL DuckDB extension...
if exist "dggal.duckdb\.git\" (
    git -C dggal.duckdb pull
    if errorlevel 1 goto :error
    git -C dggal.duckdb submodule update --init --recursive
    if errorlevel 1 goto :error
) else (
    git clone -b main --single-branch --recurse-submodules https://github.com/ecere/dggal.duckdb
     if errorlevel 1 goto :error
)

echo.
echo **************************************
echo ************* Building eC ************
echo **************************************
cd /d "%BUILD_DIR%\eC"
if errorlevel 1 goto :error

mingw32-make V=1 GCC_FLAGS="-D_X86INTRIN_H_INCLUDED -D_IMMINTRIN_H_INCLUDED" DISABLE_MEMMGR=y USE_ATOMICS=y
if errorlevel 1 goto :error

echo Building eC C bindings...
cd /d "%BUILD_DIR%\eC\bindings\c"
if errorlevel 1 goto :error
mingw32-make -j4 V=1
if errorlevel 1 goto :error

echo Building zlib...
cd /d "%BUILD_DIR%\eC\deps\zlib"
mingw32-make -j4 V=1
if errorlevel 1 goto :error

echo.
echo **************************************
echo ********** Building eCSQLite *********
echo **************************************
cd /d "%BUILD_DIR%\sqlite"
if errorlevel 1 goto :error
mingw32-make -j4 V=1 SQLITE_NOREGEXP=1 GCC_FLAGS="-D_X86INTRIN_H_INCLUDED -D_IMMINTRIN_H_INCLUDED"
if errorlevel 1 goto :error
mingw32-make -f Makefile.static -j4 V=1 SQLITE_NOREGEXP=1 GCC_FLAGS="-D_X86INTRIN_H_INCLUDED -D_IMMINTRIN_H_INCLUDED"
if errorlevel 1 goto :error

echo.
echo **************************************
echo *********** Building DGGAL ***********
echo **************************************
cd /d "%BUILD_DIR%\dggal"
if errorlevel 1 goto :error
mingw32-make -j4 V=1 GCC_FLAGS="-D_X86INTRIN_H_INCLUDED -D_IMMINTRIN_H_INCLUDED"
if errorlevel 1 goto :error

echo Building DGGAL C bindings...
cd /d "%BUILD_DIR%\dggal\bindings\c"
if errorlevel 1 goto :error
mingw32-make -j4 V=1
if errorlevel 1 goto :error

echo Building DGGS-UBJSON Data Store module and C bindings...
cd /d "%BUILD_DIR%\dggal\dggsStore"
if errorlevel 1 goto :error
mingw32-make -f Makefile.static -j4 V=1 GCC_FLAGS="-D_X86INTRIN_H_INCLUDED -D_IMMINTRIN_H_INCLUDED"
if errorlevel 1 goto :error

echo.
echo **************************************
echo ***** Building DuckDB Extensions *****
echo **************************************
cd /d "%BUILD_DIR%\dggal.duckdb"
if errorlevel 1 goto :error

if exist "build" (
    rmdir /s /q "build"
    if errorlevel 1 goto :error
)
if exist "configure" (
    rmdir /s /q "configure"
    if errorlevel 1 goto :error
)

set CMAKE_GENERATOR=MinGW Makefiles

mingw32-make configure CMAKE_C_COMPILER=mingw-w64
if errorlevel 1 goto :error

if exist cmake_build rmdir /s /q cmake_build
set CMAKE_GENERATOR=MinGW Makefiles
set "EC_DIR=%BUILD_DIR%\eC"
set "DGGAL_DIR=%BUILD_DIR%\dggal"
set "ECSQLITE_DIR=%BUILD_DIR%\sqlite"
mingw32-make release -j4

if errorlevel 1 goto :error

echo.
echo All done! The dggal and dggal_store DuckDB extensions have been built in '%BUILD_DIR%\dggal.duckdb\build'.
exit /b 0

:error
echo.
echo Build failed with exit code %ERRORLEVEL%.
exit /b %ERRORLEVEL%
