#!/bin/sh

set -e

echo "This script attempts to fetch and build eC, DGGAL, eCSQLite, and the DGGAL extensions for DuckDB."
echo "Please make sure you have git, CMake, GNU Make, zlib (dev package), and GCC or Clang installed."
echo ""
echo "Building in 'dgduckbuild' directory..."

mkdir -p dgduckbuild
cd dgduckbuild
BUILD_DIR=$(pwd)

echo ""
echo "**************************************"
echo "******** Fetching Repositories *******"
echo "**************************************"
echo "Fetching eC core development environment..."
if [ -d "eC/.git" ]; then
    git -C eC pull
else
    git clone -b main --single-branch --recurse-submodules https://github.com/ecere/eC
fi

echo "Fetching DGGAL..."
if [ -d "dggal/.git" ]; then
    git -C dggal pull
else
    git clone -b main --single-branch https://github.com/ecere/dggal
fi

echo "Fetching eC SQLite bindings..."
if [ -d "sqlite/.git" ]; then
    git -C sqlite pull
else
    git clone -b main --single-branch https://github.com/ecere/sqlite
fi

if [ -d "dggal.duckdb/.git" ]; then
    git -C dggal.duckdb pull
    git -C dggal.duckdb submodule update --init --recursive
else
    git clone -b main --single-branch --recurse-submodules https://github.com/ecere/dggal.duckdb
fi

echo ""
echo "**************************************"
echo "************* Building eC ************"
echo "**************************************"
cd "$BUILD_DIR/eC"
make -j4 DISABLE_MEMMGR=y USE_ATOMICS=y

echo "Building eC C bindings..."
cd bindings/c
make -j4

echo Building zlib...
cd "$BUILD_DIR/eC/deps/zlib"
make -j4

echo ""
echo "**************************************"
echo "********** Building eCSQLite *********"
echo "**************************************"
cd "$BUILD_DIR/sqlite"
make -j4
make -f Makefile.static -j4

echo ""
echo "**************************************"
echo "*********** Building DGGAL ***********"
echo "**************************************"
cd "$BUILD_DIR/dggal"
make -j4

echo "Building DGGAL C bindings..."
cd bindings/c
make -j4

echo "Building DGGS-UBJSON Data Store module and C bindings..."
cd "$BUILD_DIR/dggal/dggsStore"
make -f Makefile.static -j4

echo ""
echo "**************************************"
echo "***** Building DuckDB Extensions *****"
echo "**************************************"
cd "$BUILD_DIR/dggal.duckdb"

rm -rf build configure

make configure

make release -j4 EC_DIR="$BUILD_DIR/eC" DGGAL_DIR="$BUILD_DIR/dggal" ECSQLITE_DIR="$BUILD_DIR/sqlite"

echo ""
echo "All done! The dggal and dggal_store DuckDB extensions have been built in '$BUILD_DIR/dggal.duckdb/build'."
