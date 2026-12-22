.timer on
.shell rm -rf data/imp_subidx
LOAD 'build/release/dggal_store.duckdb_extension';
LOAD raster;

SELECT dggal_store_init('gebco', '/projects/DGGAL.hvds/ivea', 'gebco', NULL, NULL, NULL, NULL, NULL, NULL);

-- 2. Approach 2: Positional sub_idx (auto-detected scalar rows + sub_idx)
SELECT dggal_store_init('dst2', 'data', 'imp_subidx', 'IVEA3H', 10, 14, 5, 'Import SubIdx', 'Auto-detected sub_idx mode');
SELECT SUM(packages_written) AS packages_written,
       SUM(packets_written) AS packets_written,
       SUM(cells_written) AS cells_written
FROM dggal_store_import(
   'dst2',
   'SELECT sub_idx, Elevation FROM dggal_store_read(''gebco'', level := 14, root_zone := $rz)'
);
SELECT COUNT(*) AS dst2_roots FROM dggal_store_list_roots('dst2', level := 14, existing := true);

-- Check Peak RSS
SELECT ROUND(regexp_extract(content, 'VmHWM:\s+(\d+)', 1)::BIGINT / 1024.0, 1) AS peak_rss_mb
FROM read_text('/proc/self/status');
