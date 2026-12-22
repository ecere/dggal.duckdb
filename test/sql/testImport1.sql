.timer on
.shell rm -rf data/imp_pkts
LOAD 'build/release/dggal_store.duckdb_extension';
LOAD raster;

SELECT dggal_store_init('gebco', '/projects/DGGAL.hvds/ivea', 'gebco', NULL, NULL, NULL, NULL, NULL, NULL);

-- 1. Approach 1: Packet passthrough (auto-detected LIST<DOUBLE> via packets := true)
SELECT dggal_store_init('dst1', 'data', 'imp_pkts', 'IVEA3H', 10, 14, 5, 'Import Packets', 'Auto-detected packet mode');
SELECT SUM(packages_written) AS packages_written,
       SUM(packets_written) AS packets_written,
       SUM(cells_written) AS cells_written
FROM dggal_store_import(
   'dst1',
   'SELECT Elevation FROM dggal_store_read(''gebco'', level := 14, root_zone := $rz, packets := true)'
);

-- Build multi-resolution overviews (Levels 13 down to 0)
SELECT dggal_store_rebuild_overviews('dst1');

SELECT COUNT(*) AS dst1_roots FROM dggal_store_list_roots('dst1', level := 14, existing := true);

-- Check Peak RSS
SELECT ROUND(regexp_extract(content, 'VmHWM:\s+(\d+)', 1)::BIGINT / 1024.0, 1) AS peak_rss_mb
FROM read_text('/proc/self/status');
