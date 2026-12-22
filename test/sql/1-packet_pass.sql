-- Approach 1: Direct DGGS-UBJSON Packet Passthrough (packets := true)
-- Use when: Source and target share the exact same DGGRS, depth, and root_zone layout.
.timer on
.shell rm -rf data/gebco_approach1_pkts
LOAD 'build/release/dggal_store.duckdb_extension';

SELECT dggal_store_init('gebco', '/projects/DGGAL.hvds/ivea', 'gebco', NULL, NULL, NULL, NULL, NULL, NULL);
SELECT dggal_store_init('dst', 'data', 'gebco_approach1_pkts', 'IVEA3H', 10, 14, 5, 'Approach 1: Packet Passthrough', 'Direct packet copy');

SELECT
   COUNT(*) AS total_roots,
   COUNT(*) FILTER (WHERE ok) AS written_roots
FROM (
   SELECT
      root_zone,
      dggal_store_write('dst', root_zone, 'Elevation', Elevation) AS ok
   FROM dggal_store_read('gebco', level := 14, packets := true)
);

SELECT COUNT(*) AS existing_roots
FROM dggal_store_list_roots('dst', level := 14, existing := true);

SELECT ROUND(regexp_extract(content, 'VmHWM:\s+(\d+)', 1)::BIGINT / 1024.0, 1) AS peak_rss_mb
FROM read_text('/proc/self/status');
