.timer on
.shell rm -rf data/imp_cog
LOAD 'build/release/dggal_store.duckdb_extension';
LOAD raster;

-- 4. Approach 4: Whole-world COG resampling via RT_CoordValues (bounded per root zone!)
SELECT dggal_store_init('dst4', 'data', 'imp_cog', 'IVEA3H', 10, 14, 5, 'Import COG', 'Bounded whole-world COG import');
SELECT SUM(packages_written) AS packages_written,
       SUM(packets_written) AS packets_written,
       SUM(cells_written) AS cells_written
FROM dggal_store_import(
   'dst4',
   'SELECT RT_CoordValues(''gebco-cog.tiff'', 0, $lons, $lats, -99999.0) AS Elevation'
);

-- Check Peak RSS for global import 4
SELECT ROUND(regexp_extract(content, 'VmHWM:\s+(\d+)', 1)::BIGINT / 1024.0, 1) AS peak_rss_mb
FROM read_text('/proc/self/status');
