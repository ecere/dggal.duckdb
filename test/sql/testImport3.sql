.timer on
.shell rm -rf data/imp_zid
LOAD 'build/release/dggal_store.duckdb_extension';
LOAD raster;

SELECT dggal_store_init('gebco', '/projects/DGGAL.hvds/ivea', 'gebco', NULL, NULL, NULL, NULL, NULL, NULL);

-- 3. Approach 3: Canonical zone_id lookup (auto-detected zone_id + scalar field)
SELECT dggal_store_init('dst3', 'data', 'imp_zid', 'IVEA3H', 10, 14, 5, 'Import ZoneID', 'Auto-detected zone_id mode');


-- Using SUM() or setting preserve_insertion_order to false is necessary for DuckDB to spawn multiple worker threads...
SELECT SUM(packages_written) AS packages_written, SUM(packets_written) AS packets_written, SUM(cells_written) AS cells_written
FROM dggal_store_import(
   'dst3',
   'SELECT zone_id, Elevation FROM dggal_store_read(''gebco'', level := 14, root_zone := $rz)'
)  WHERE packages_written >= 0;
SELECT COUNT(*) AS dst3_roots FROM dggal_store_list_roots('dst3', level := 14, existing := true);

-- Check Peak RSS
SELECT ROUND(regexp_extract(content, 'VmHWM:\s+(\d+)', 1)::BIGINT / 1024.0, 1) AS peak_rss_mb
FROM read_text('/proc/self/status');
