.timer on
.shell rm -rf data/gebco_world_pkts
LOAD 'build/release/dggal_store.duckdb_extension';

SELECT dggal_store_init('gebco', '/projects/DGGAL.hvds/ivea', 'gebco', NULL, NULL, NULL, NULL, NULL, NULL);
SELECT dggal_store_init('dst', 'data', 'gebco_world_pkts', 'IVEA3H', 10, 14, 5, 'GEBCO World L14 Packets', 'Pure SQL packet passthrough');

SELECT
   COUNT(*) AS total_packets,
   COUNT(*) FILTER (WHERE dggal_store_write('dst', root_zone, 'Elevation', Elevation)) AS written_packets
FROM dggal_store_read('gebco', level := 14, packets := true);

SELECT COUNT(*) AS existing_roots
FROM dggal_store_list_roots('dst', level := 14, existing := true);
