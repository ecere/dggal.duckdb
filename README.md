# DGGAL Extension for DuckDB

An extension for DuckDB, based on **C Extension API** template, for [DGGAL](https://dggal.org).

This repository is currently organized as two extensions:

- `dggal`: only the grid functionality
- `dggal_store`: the grid functionality, plus the SQLite/DGGS-UBJSON data store

## Building

Dependencies:

- The [eC](https://ec-lang.org) compiler and runtime library: https://github.com/ecere/eC (and C bindings)

- The [Discrete Global Grid Abstraction Library](https://dggal.org): https://github.com/ecere/dggal (and C bindings)

Additional dependencies for `dggal_store`:

- The [DGGS-UBJSON](https://docs.ogc.org/is/21-038r1/21-038r1.html#rc_data-ubjson) Data Store module and C bindings: https://github.com/ecere/dggal/tree/main/dggsStore

- The eC SQLite bindings (also embedding SQLite itself): https://github.com/ecere/sqlite

All of these need to be built statically.

The [fetchAndBuild.sh](fetchAndBuild.sh) and [fetchAndBuild.bat](fetchAndBuild.bat) scripts will fetch and build all these,
pass the `DISABLE_MEMMGR=y USE_ATOMICS=y` ECFLAGS to the eC Runtime Library's `Makefile.static` to achieve better performance,
set up the CMake variables `EC_DIR`, `DGGAL_DIR`, and `ECSQLITE_DIR` to point to the correct locations,
and proceed to build the extensions automatically.

You may also want to install DGGAL High Vibes (`pip install dgg-vibes`) for additonal tools working with
[DGGS-UBJSON](https://docs.ogc.org/is/21-038r1/21-038r1.html#rc_data-ubjson) Data Stores (import/export/serve/fetch), some newer fixes are available from
https://github.com/ecere/dggal/tree/main/high-vibes

See also the [OGC API - DGGS Demonstration Client](https://github.com/ecere/dggs-client.js) demonstrating use of these extensions.
