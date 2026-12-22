.timer on
.shell mkdir -p data/export_test
LOAD 'build/release/dggal_store.duckdb_extension';

SELECT dggal_store_init('gebco', '/projects/DGGAL.hvds/ivea', 'gebco', NULL, NULL, NULL, NULL, NULL, NULL);

COPY (
    SELECT zone_id, Elevation
    FROM dggal_store_read('gebco', level := 14)
) TO 'data/export_test/1a_global_u64.parquet' (
    FORMAT PARQUET,
    COMPRESSION 'ZSTD',
    ROW_GROUP_SIZE 262144,
    KV_METADATA { dggrs: 'IVEA3H', level: '14', id_encoding: 'uint64' }
);

SELECT key, value FROM parquet_kv_metadata('data/export_test/1a_global_u64.parquet')
WHERE key IN ('dggrs', 'level', 'id_encoding');
SELECT count(*) AS rows_1a FROM read_parquet('data/export_test/1a_global_u64.parquet');
.shell ls -lh data/export_test/1a_global_u64.parquet
SELECT ROUND(regexp_extract(content, 'VmHWM:\s+(\d+)', 1)::BIGINT / 1024.0, 1) AS peak_rss_mb FROM read_text('/proc/self/status');
