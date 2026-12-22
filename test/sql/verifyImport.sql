.timer on
LOAD 'build/release/dggal_store.duckdb_extension';

SELECT dggal_store_init('gebco',      '/projects/DGGAL.hvds/ivea', 'gebco',      NULL, NULL, NULL, NULL, NULL, NULL);
SELECT dggal_store_init('imp_pkts',   'data',                      'imp_pkts',   NULL, NULL, NULL, NULL, NULL, NULL);
SELECT dggal_store_init('imp_subidx', 'data',                      'imp_subidx', NULL, NULL, NULL, NULL, NULL, NULL);
SELECT dggal_store_init('imp_zid',    'data',                      'imp_zid',    NULL, NULL, NULL, NULL, NULL, NULL);
SELECT dggal_store_init('imp_cog',    'data',                      'imp_cog',    NULL, NULL, NULL, NULL, NULL, NULL);

-- 1. Global cell count, min, max, and average elevation across all 48,027,332 cells
SELECT 'gebco (orig)' AS store, COUNT(Elevation) AS cells, MIN(Elevation) AS min_elev, MAX(Elevation) AS max_elev, ROUND(AVG(Elevation), 4) AS avg_elev
FROM dggal_store_read('gebco', level := 14)
UNION ALL
SELECT 'imp_pkts',   COUNT(Elevation), MIN(Elevation), MAX(Elevation), ROUND(AVG(Elevation), 4)
FROM dggal_store_read('imp_pkts', level := 14)
UNION ALL
SELECT 'imp_subidx', COUNT(Elevation), MIN(Elevation), MAX(Elevation), ROUND(AVG(Elevation), 4)
FROM dggal_store_read('imp_subidx', level := 14)
UNION ALL
SELECT 'imp_zid',    COUNT(Elevation), MIN(Elevation), MAX(Elevation), ROUND(AVG(Elevation), 4)
FROM dggal_store_read('imp_zid', level := 14)
UNION ALL
SELECT 'imp_cog',    COUNT(Elevation), MIN(Elevation), MAX(Elevation), ROUND(AVG(Elevation), 4)
FROM dggal_store_read('imp_cog', level := 14);

-- 2. Whole-world per-root-zone cell-by-cell comparison across all 812 root zones (48,027,332 cells)
WITH diffs AS (
   SELECT
      len(g.Elevation) AS n_cells,
      list_max(list_transform(list_zip(g.Elevation, p.Elevation), lambda x : ABS(x[1] - x[2]))) AS diff_pkts,
      list_max(list_transform(list_zip(g.Elevation, s.Elevation), lambda x : ABS(x[1] - x[2]))) AS diff_subidx,
      list_max(list_transform(list_zip(g.Elevation, z.Elevation), lambda x : ABS(x[1] - x[2]))) AS diff_zid,
      list_max(list_transform(list_zip(g.Elevation, c.Elevation), lambda x : ABS(x[1] - x[2]))) AS diff_cog
   FROM dggal_store_read('gebco',      level := 14, packets := true) g
   JOIN dggal_store_read('imp_pkts',   level := 14, packets := true) p USING (root_zone)
   JOIN dggal_store_read('imp_subidx', level := 14, packets := true) s USING (root_zone)
   JOIN dggal_store_read('imp_zid',    level := 14, packets := true) z USING (root_zone)
   JOIN dggal_store_read('imp_cog',    level := 14, packets := true) c USING (root_zone)
)
SELECT
   COUNT(*) AS verified_roots,
   SUM(n_cells) AS checked_cells,
   MAX(diff_pkts) AS max_diff_pkts,
   MAX(diff_subidx) AS max_diff_subidx,
   MAX(diff_zid) AS max_diff_zid,
   MAX(diff_cog) AS max_diff_cog
FROM diffs;
