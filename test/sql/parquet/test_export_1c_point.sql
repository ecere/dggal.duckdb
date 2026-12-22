.timer on
.shell mkdir -p data/export_test
LOAD 'build/release/dggal_store.duckdb_extension';
LOAD spatial;

SELECT dggal_store_init('gebco', '/projects/DGGAL.hvds/ivea', 'gebco', NULL, NULL, NULL, NULL, NULL, NULL);

COPY (
    SELECT
        zone_id,
        Elevation,
        ST_Point(lon, lat) AS geometry
    FROM dggal_store_read('gebco', level := 10)
) TO 'data/export_test/1c_global_point.geoparquet' (
    FORMAT PARQUET,
    COMPRESSION 'ZSTD',
    ROW_GROUP_SIZE 262144,
    KV_METADATA {
        geo: '{"version":"1.0.0","primary_column":"geometry","columns":{"geometry":{"encoding":"WKB","geometry_types":["Point"],"crs":{"$schema":"https://proj.org","type":"GeographicCRS","name":"WGS 84 (CRS84)","datum":{"type":"GeodeticReferenceFrame","name":"World Geodetic System 1984","ellipsoid":{"name":"WGS 84","semi_major_axis":6378137,"inverse_flattening":298.257223563}},"coordinate_system":{"subtype":"ellipsoidal","axis":[{"name":"Geodetic longitude","abbreviation":"Lon","direction":"east","unit":"degree"},{"name":"Geodetic latitude","abbreviation":"Lat","direction":"north","unit":"degree"}]},"id":{"authority":"OGC","code":"CRS84"}}}}}'
    }
);

SELECT key, value FROM parquet_kv_metadata('data/export_test/1c_global_point.geoparquet') WHERE key = 'geo';
SELECT count(*) AS rows_1c, count(geometry) AS valid_geoms FROM read_parquet('data/export_test/1c_global_point.geoparquet');
.shell ls -lh data/export_test/1c_global_point.geoparquet
SELECT ROUND(regexp_extract(content, 'VmHWM:\s+(\d+)', 1)::BIGINT / 1024.0, 1) AS peak_rss_mb FROM read_text('/proc/self/status');
