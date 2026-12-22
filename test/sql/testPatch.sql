LOAD 'build/release/dggal_store.duckdb_extension';

-- 1. Pentagon template at Level 0 ('A0-0-A', IVEA7H, depth 3 -> 316 tokens, edge_count = 5)
SELECT
   edge_count,
   COUNT(*) AS token_count,
   ROUND(MIN(local_r2), 6) AS min_r2,
   ROUND(MAX(local_r2), 4) AS max_r2,
   ROUND(MIN(local_x), 4) AS min_x,
   ROUND(MAX(local_x), 4) AS max_x
FROM dggal_patch_template('IVEA7H', 'A0-0-A', 3)
GROUP BY edge_count;

-- 2. Hexagon template at Level 1 ('B0-0-C', IVEA7H, depth 3 -> 379 tokens, edge_count = 6)
SELECT
   edge_count,
   COUNT(*) AS token_count,
   ROUND(MIN(local_r2), 6) AS min_r2,
   ROUND(MAX(local_r2), 4) AS max_r2,
   ROUND(MIN(local_x), 4) AS min_x,
   ROUND(MAX(local_x), 4) AS max_x
FROM dggal_patch_template('IVEA7H', 'B0-0-C', 3)
GROUP BY edge_count;

-- 3. Verify scale invariance across resolution levels (Level 1 'B0-0-C' vs Level 4 'E0-0-C')
SELECT
   'L1_vs_L4' AS check_name,
   ROUND(MAX(ABS(a.local_r2 - b.local_r2)), 4) AS max_r2_diff,
   ROUND(MAX(ABS(a.local_x - b.local_x)), 4) AS max_x_diff,
   ROUND(MAX(ABS(a.local_y - b.local_y)), 4) AS max_y_diff
FROM dggal_patch_template('IVEA7H', 'B0-0-C', 3) a
JOIN dggal_patch_template('IVEA7H', 'E0-1-A', 3) b
  USING (sub_idx);

LOAD 'build/release/dggal_store.duckdb_extension';

SELECT 0 AS lvl, 'A0-0-A'  AS zone, edge_count, COUNT(*) AS n, ROUND(MIN(local_r2), 6) AS min_r2, ROUND(MAX(local_r2), 4) AS max_r2, ROUND(MIN(local_x), 4) AS min_x, ROUND(MAX(local_x), 4) AS max_x FROM dggal_patch_template('IVEA7H', 'A0-0-A',  3) GROUP BY ALL
UNION ALL
SELECT 1 AS lvl, 'B0-0-B'  AS zone, edge_count, COUNT(*) AS n, ROUND(MIN(local_r2), 6) AS min_r2, ROUND(MAX(local_r2), 4) AS max_r2, ROUND(MIN(local_x), 4) AS min_x, ROUND(MAX(local_x), 4) AS max_x FROM dggal_patch_template('IVEA7H', 'B0-0-B',  3) GROUP BY ALL
UNION ALL
SELECT 1 AS lvl, 'B0-0-C'  AS zone, edge_count, COUNT(*) AS n, ROUND(MIN(local_r2), 6) AS min_r2, ROUND(MAX(local_r2), 4) AS max_r2, ROUND(MIN(local_x), 4) AS min_x, ROUND(MAX(local_x), 4) AS max_x FROM dggal_patch_template('IVEA7H', 'B0-0-C',  3) GROUP BY ALL
UNION ALL
SELECT 2 AS lvl, 'C0-0-A'  AS zone, edge_count, COUNT(*) AS n, ROUND(MIN(local_r2), 6) AS min_r2, ROUND(MAX(local_r2), 4) AS max_r2, ROUND(MIN(local_x), 4) AS min_x, ROUND(MAX(local_x), 4) AS max_x FROM dggal_patch_template('IVEA7H', 'C0-0-A',  3) GROUP BY ALL
UNION ALL
SELECT 2 AS lvl, 'C0-1-A'  AS zone, edge_count, COUNT(*) AS n, ROUND(MIN(local_r2), 6) AS min_r2, ROUND(MAX(local_r2), 4) AS max_r2, ROUND(MIN(local_x), 4) AS min_x, ROUND(MAX(local_x), 4) AS max_x FROM dggal_patch_template('IVEA7H', 'C0-1-A',  3) GROUP BY ALL
UNION ALL
SELECT 3 AS lvl, 'D0-0-B'  AS zone, edge_count, COUNT(*) AS n, ROUND(MIN(local_r2), 6) AS min_r2, ROUND(MAX(local_r2), 4) AS max_r2, ROUND(MIN(local_x), 4) AS min_x, ROUND(MAX(local_x), 4) AS max_x FROM dggal_patch_template('IVEA7H', 'D0-0-B',  3) GROUP BY ALL
UNION ALL
SELECT 3 AS lvl, 'D0-1-C'  AS zone, edge_count, COUNT(*) AS n, ROUND(MIN(local_r2), 6) AS min_r2, ROUND(MAX(local_r2), 4) AS max_r2, ROUND(MIN(local_x), 4) AS min_x, ROUND(MAX(local_x), 4) AS max_x FROM dggal_patch_template('IVEA7H', 'D0-1-C',  3) GROUP BY ALL
UNION ALL
SELECT 4 AS lvl, 'E0-0-A'  AS zone, edge_count, COUNT(*) AS n, ROUND(MIN(local_r2), 6) AS min_r2, ROUND(MAX(local_r2), 4) AS max_r2, ROUND(MIN(local_x), 4) AS min_x, ROUND(MAX(local_x), 4) AS max_x FROM dggal_patch_template('IVEA7H', 'E0-0-A',  3) GROUP BY ALL
UNION ALL
SELECT 4 AS lvl, 'E0-1-A'  AS zone, edge_count, COUNT(*) AS n, ROUND(MIN(local_r2), 6) AS min_r2, ROUND(MAX(local_r2), 4) AS max_r2, ROUND(MIN(local_x), 4) AS min_x, ROUND(MAX(local_x), 4) AS max_x FROM dggal_patch_template('IVEA7H', 'E0-1-A',  3) GROUP BY ALL
UNION ALL
SELECT 4 AS lvl, 'E5-10-A' AS zone, edge_count, COUNT(*) AS n, ROUND(MIN(local_r2), 6) AS min_r2, ROUND(MAX(local_r2), 4) AS max_r2, ROUND(MIN(local_x), 4) AS min_x, ROUND(MAX(local_x), 4) AS max_x FROM dggal_patch_template('IVEA7H', 'E5-10-A', 3) GROUP BY ALL
UNION ALL
SELECT 5 AS lvl, 'F0-0-B'  AS zone, edge_count, COUNT(*) AS n, ROUND(MIN(local_r2), 6) AS min_r2, ROUND(MAX(local_r2), 4) AS max_r2, ROUND(MIN(local_x), 4) AS min_x, ROUND(MAX(local_x), 4) AS max_x FROM dggal_patch_template('IVEA7H', 'F0-0-B',  3) GROUP BY ALL
UNION ALL
SELECT 5 AS lvl, 'F0-1-C'  AS zone, edge_count, COUNT(*) AS n, ROUND(MIN(local_r2), 6) AS min_r2, ROUND(MAX(local_r2), 4) AS max_r2, ROUND(MIN(local_x), 4) AS min_x, ROUND(MAX(local_x), 4) AS max_x FROM dggal_patch_template('IVEA7H', 'F0-1-C',  3) GROUP BY ALL
UNION ALL
SELECT 5 AS lvl, 'F5-50-C' AS zone, edge_count, COUNT(*) AS n, ROUND(MIN(local_r2), 6) AS min_r2, ROUND(MAX(local_r2), 4) AS max_r2, ROUND(MIN(local_x), 4) AS min_x, ROUND(MAX(local_x), 4) AS max_x FROM dggal_patch_template('IVEA7H', 'F5-50-C', 3) GROUP BY ALL
ORDER BY lvl, edge_count, zone;
