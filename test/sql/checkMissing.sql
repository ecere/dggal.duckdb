LOAD 'build/release/dggal_store.duckdb_extension';
SELECT dggal_store_init('gebco', '/projects/DGGAL.hvds/ivea', 'gebco', NULL, NULL, NULL, NULL, NULL, NULL);
SELECT dggal_store_init('dst5', 'data', 'imp_ivea9r', 'IVEA9R', NULL, NULL, NULL, NULL, NULL);
SELECT dggal_store_init('dst5_ll', 'data', 'imp_ivea9r_ll', 'IVEA9R', NULL, NULL, NULL, NULL, NULL);

-- 1. Check C8-1A and C8-23 directly: CRS 0 (x, y) vs WGS84 (lat, lon)
SELECT rz_text,
       COUNT(*) AS total,
       COUNT(dggal_get_zone_from_crs_point('IVEA3H', 13, 0, x, y)) AS crs_hits,
       COUNT(dggal_get_zone_from_wgs84_point('IVEA3H', 13, lat, lon)) AS wgs_hits
FROM (
   SELECT * FROM dggal_sub_zones('IVEA9R', 'C8-1A', 5)
   UNION ALL
   SELECT * FROM dggal_sub_zones('IVEA9R', 'C8-23', 5)
)
GROUP BY rz_text;

-- 2. Find every packet in dst5_ll that is missing or incomplete in dst5
SELECT p_ll.root_zone, p_ll.rz_text,
       list_count(p_ll.Elevation) AS ll_valid,
       list_count(p_xy.Elevation) AS xy_valid
FROM dggal_store_read('dst5_ll', level := 7, packets := true) p_ll
LEFT JOIN dggal_store_read('dst5', level := 7, packets := true) p_xy
  ON p_xy.root_zone = p_ll.root_zone
WHERE p_xy.root_zone IS NULL OR list_count(p_xy.Elevation) < list_count(p_ll.Elevation);

LOAD 'build/release/dggal_store.duckdb_extension';
SELECT dggal_store_init('gebco', '/projects/DGGAL.hvds/ivea', 'gebco', NULL, NULL, NULL, NULL, NULL, NULL);

-- Compare how many C8-1A zones are found WITH bbox vs WITHOUT bbox:
WITH target_zids AS (
   SELECT DISTINCT dggal_get_zone_from_crs_point('IVEA3H', 13, 0, x, y) AS zid
   FROM dggal_sub_zones('IVEA9R', 'C8-1A', 5)
)
SELECT COUNT(*) AS distinct_src_zones,
       (SELECT COUNT(*) FROM dggal_store_read('gebco', level := 13) g JOIN target_zids t ON g.zone_id = t.zid) AS found_without_bbox;

LOAD 'build/release/dggal_store.duckdb_extension';

SELECT sub_idx, zid_text, lat, lon, x, y,
       dggal_get_zone_from_crs_point('IVEA3H', 13, 0, x, y) AS src_zid
FROM dggal_sub_zones('IVEA9R', 'C8-1A', 5)
LIMIT 10;

LOAD 'build/release/dggal_store.duckdb_extension';
SELECT dggal_store_init('gebco', '/projects/DGGAL.hvds/ivea', 'gebco', NULL, NULL, NULL, NULL, NULL, NULL);

-- Check which IVEA3H root zones (rz_text) actually contain C8-1A's points, and why bbox missed them:
WITH target_zids AS (
   SELECT DISTINCT dggal_get_zone_from_crs_point('IVEA3H', 13, 0, x, y) AS zid
   FROM dggal_sub_zones('IVEA9R', 'C8-1A', 5)
)
SELECT g.rz_text, COUNT(*) AS matched_cells,
       MIN(g.lat) AS min_lat, MAX(g.lat) AS max_lat,
       MIN(g.lon) AS min_lon, MAX(g.lon) AS max_lon
FROM dggal_store_read('gebco', level := 13) g
JOIN target_zids t ON g.zone_id = t.zid
GROUP BY g.rz_text;

LOAD 'build/release/dggal_store.duckdb_extension';
SELECT dggal_store_init('gebco', '/projects/DGGAL.hvds/ivea', 'gebco', NULL, NULL, NULL, NULL, NULL, NULL);

-- Check what dggal_store_read returns for C8-1A's exact WGS84 extent:
SELECT rz_text, COUNT(*)
FROM dggal_store_read('gebco', level := 13, bbox := [72.3087232401715, 11.2000000000002, 80.4009769199887, 55.902002645205])
GROUP BY rz_text;

LOAD 'build/release/dggal_store.duckdb_extension';
SELECT dggal_store_init('dst5', 'data', 'imp_ivea9r', 'IVEA9R', NULL, NULL, NULL, NULL, NULL);

SELECT COUNT(*) AS packets,
       SUM(list_count(Elevation)) AS non_null_cells,
       SUM(len(Elevation) - list_count(Elevation)) AS null_cells
FROM dggal_store_read('dst5', level := 7, packets := true);
