.timer on
.shell rm -rf data/cog_world_land
LOAD 'build/release/dggal_store.duckdb_extension';
LOAD raster;

-- 1. Initialize global HighVibes DGGS-UBJSON store (IVEA3H, depth=10, max_level=14, group_size=5)
SELECT dggal_store_init(
   'dst', 'data', 'cog_world_land', 'IVEA3H',
   10, 14, 5, 'COG World Land Only', 'Whole-world GEBCO COG land-only import (elevation > 0, ocean = NULL)'
);

-- 2. Import land-only values via RT_CoordValues (mapping Elevation <= 0 or nodata to NULL)
SELECT SUM(packages_written) AS packages_written,
       SUM(packets_written) AS packets_written,
       SUM(cells_written) AS cells_written
FROM dggal_store_import(
   'dst',
   'SELECT list_transform(
       RT_CoordValues(''gebco-cog.tiff'', 0, $lons, $lats, -99999.0),
       lambda v : CASE WHEN v > 0 THEN v ELSE NULL END
    ) AS Elevation'
);

-- 3. Verify existing land root zones, read-back stats, and peak RSS
SELECT COUNT(*) AS existing_land_roots
FROM dggal_store_list_roots('dst', level := 14, existing := true);

SELECT
   COUNT(*) AS total_rows,
   COUNT(Elevation) AS land_cells,
   COUNT(*) - COUNT(Elevation) AS null_cells,
   ROUND(MIN(Elevation), 2) AS min_land,
   ROUND(AVG(Elevation), 2) AS avg_land,
   ROUND(MAX(Elevation), 2) AS max_land
FROM dggal_store_read('dst', level := 14);

SELECT ROUND(regexp_extract(content, 'VmHWM:\s+(\d+)', 1)::BIGINT / 1024.0, 1) AS peak_rss_mb
FROM read_text('/proc/self/status');
