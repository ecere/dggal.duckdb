# DGGAL Extension for DuckDB

An extension for DuckDB, based on **C Extension API** template, for [DGGAL](https://dggal.org).

This repository is currently organized as two extensions:

- `dggal`: only the grid functionality
- `dggal_store`: the grid functionality, plus the SQLite/DGGS-UBJSON data store

## Building

Dependencies:

- The eC compiler and runtime library: https://github.com/ecere/eC (and C bindings)

- The Discrete Global Grid Abstraction Library: https://github.com/ecere/dggal (and C bindings)

- The DGGS-UBJSON Data Store module and C bindings: https://github.com/ecere/dggal/tree/main/dggsStore

NOTE: The script at https://raw.githubusercontent.com/ecere/dggal/refs/heads/main/fetchAndBuild.sh
will set most of this up automatically. Better performance might be achieved by building the static library with
`-DDISABLE_MEMMGR -DUSE_ATOMICS` (add to `CFLAGS` in `eC/ecrt/Makefile.static`).

- The eC SQLite bindings: https://github.com/ecere/sqlite

All of these needs to be built statically.

Edit or override the CMake variables `EC_DIR`, `DGGAL_DIR`, and `ECSQLITE_DIR` to point to the correct locations.

You may also want to install DGGAL High Vibes (`pip install dgg-vibes`) for additonal tools working with
[DGGS-UBJSON](https://docs.ogc.org/is/21-038r1/21-038r1.html#rc_data-ubjson) Data Stores (import/export/serve/fetch), some newer fixes are available from
https://github.com/ecere/dggal/tree/main/high-vibes

See also [OGC API - DGGS Demonstration Client](https://github.com/ecere/dggs-client.js).
