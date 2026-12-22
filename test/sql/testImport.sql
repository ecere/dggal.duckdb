.timer on
.shell rm -rf data/imp_pkts data/imp_subidx data/imp_zid data/imp_cog
LOAD 'build/debug/dggal_store.duckdb_extension';
LOAD raster;

SELECT dggal_store_init('gebco', '/projects/DGGAL.hvds/ivea', 'gebco', NULL, NULL, NULL, NULL, NULL, NULL);

-- 1. Approach 1: Packet passthrough (auto-detected LIST<DOUBLE> via packets := true)
SELECT dggal_store_init('dst1', 'data', 'imp_pkts', 'IVEA3H', 10, 14, 5, 'Import Packets', 'Auto-detected packet mode');
SELECT * FROM dggal_store_import(
   'dst1',
   'SELECT Elevation FROM dggal_store_read(''gebco'', level := 14, root_zone := $rz, packets := true)'
);
SELECT COUNT(*) AS dst1_roots FROM dggal_store_list_roots('dst1', level := 14, existing := true);

-- 2. Approach 2: Positional sub_idx (auto-detected scalar rows + sub_idx)
SELECT dggal_store_init('dst2', 'data', 'imp_subidx', 'IVEA3H', 10, 14, 5, 'Import SubIdx', 'Auto-detected sub_idx mode');
SELECT * FROM dggal_store_import(
   'dst2',
   'SELECT sub_idx, Elevation FROM dggal_store_read(''gebco'', level := 14, root_zone := $rz)'
);
SELECT COUNT(*) AS dst2_roots FROM dggal_store_list_roots('dst2', level := 14, existing := true);

-- 3. Approach 3: Canonical zone_id lookup (auto-detected zone_id + scalar field)
SELECT dggal_store_init('dst3', 'data', 'imp_zid', 'IVEA3H', 10, 14, 5, 'Import ZoneID', 'Auto-detected zone_id mode');
SELECT * FROM dggal_store_import(
   'dst3',
   'SELECT zone_id, Elevation FROM dggal_store_read(''gebco'', level := 14, root_zone := $rz)'
);
SELECT COUNT(*) AS dst3_roots FROM dggal_store_list_roots('dst3', level := 14, existing := true);

-- 4. Approach 4: Whole-world COG resampling via RT_CoordValues (bounded per root zone!)
SELECT dggal_store_init('dst4', 'data', 'imp_cog', 'IVEA3H', 10, 14, 5, 'Import COG', 'Bounded whole-world COG import');
SELECT * FROM dggal_store_import(
   'dst4',
   'SELECT RT_CoordValues(''gebco-cog.tiff'', 0, $lons, $lats, -99999.0) AS Elevation'
);
SELECT COUNT(*) AS dst4_roots FROM dggal_store_list_roots('dst4', level := 14, existing := true);

-- Check Peak RSS across all 4 global imports combined
SELECT ROUND(regexp_extract(content, 'VmHWM:\s+(\d+)', 1)::BIGINT / 1024.0, 1) AS peak_rss_mb
FROM read_text('/proc/self/status');
