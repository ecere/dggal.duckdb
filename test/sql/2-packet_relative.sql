-- Approach 2: Packet-Relative Positional Alignment (root_zone, depth, sub_idx)
-- Use when: Same (dggrs, root_zone, depth) with per-cell SQL transforms, skipping 64-bit zone_id math.
.timer on
.shell rm -rf data/gebco_approach2_subidx
LOAD 'build/release/dggal_store.duckdb_extension';

SELECT dggal_store_init('gebco', '/projects/DGGAL.hvds/ivea', 'gebco', NULL, NULL, NULL, NULL, NULL, NULL);
SELECT dggal_store_init('dst', 'data', 'gebco_approach2_subidx', 'IVEA3H', 10, 14, 5, 'Approach 2: Positional sub_idx', 'Positional sub_idx repacking');

SELECT
   COUNT(*) AS total_roots,
   COUNT(*) FILTER (WHERE ok) AS written_roots
FROM (
   SELECT
      root_zone,
      dggal_store_write(
         'dst',
         root_zone,
         'Elevation',
         LIST(Elevation ORDER BY sub_idx)
      ) AS ok
   FROM dggal_store_read('gebco', level := 14)
   GROUP BY root_zone
);

SELECT COUNT(*) AS existing_roots
FROM dggal_store_list_roots('dst', level := 14, existing := true);

SELECT ROUND(regexp_extract(content, 'VmHWM:\s+(\d+)', 1)::BIGINT / 1024.0, 1) AS peak_rss_mb
FROM read_text('/proc/self/status');
