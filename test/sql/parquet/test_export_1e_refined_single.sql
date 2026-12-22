.timer on
.shell mkdir -p data/export_test
LOAD 'build/release/dggal_store.duckdb_extension';
LOAD spatial;

SELECT dggal_store_init('gebco', '/projects/DGGAL.hvds/ivea', 'gebco', NULL, NULL, NULL, NULL, NULL, NULL);

COPY (
    WITH raw AS (
        SELECT
            zone_id,
            Elevation,
            lon AS clon,
            dggal_get_zone_wgs84_refined_vertices('IVEA3H', zone_id, 0) AS verts
        FROM dggal_store_read('gebco', level := 10, bbox := [55.0, 165.0, 70.0, -160.0])
    ),
    pts AS (
        SELECT
            zone_id,
            Elevation,
            list_transform(verts, lambda v : ST_Point(
                CASE
                    WHEN (v.lon - clon) >  180.0 THEN v.lon - 360.0
                    WHEN (v.lon - clon) < -180.0 THEN v.lon + 360.0
                    ELSE v.lon
                END,
                v.lat
            )) AS ring
        FROM raw
    )
    SELECT
        zone_id,
        Elevation,
        ST_MakePolygon(ST_MakeLine(list_append(ring, ring[1]))) AS geometry
    FROM pts
) TO 'data/export_test/1e_bering_refined_single.geoparquet' (
    FORMAT PARQUET,
    COMPRESSION 'ZSTD',
    ROW_GROUP_SIZE 131072,
    KV_METADATA {
        geo: '{"version":"1.0.0","primary_column":"geometry","columns":{"geometry":{"encoding":"WKB","geometry_types":["Polygon"],"crs":{"$schema":"https://proj.org","type":"GeographicCRS","name":"WGS 84 (CRS84)","datum":{"type":"GeodeticReferenceFrame","name":"World Geodetic System 1984","ellipsoid":{"name":"WGS 84","semi_major_axis":6378137,"inverse_flattening":298.257223563}},"coordinate_system":{"subtype":"ellipsoidal","axis":[{"name":"Geodetic longitude","abbreviation":"Lon","direction":"east","unit":"degree"},{"name":"Geodetic latitude","abbreviation":"Lat","direction":"north","unit":"degree"}]},"id":{"authority":"OGC","code":"CRS84"}}}}}'
    }
);

SELECT
    count(*) AS rows_1e,
    count(*) FILTER (WHERE ST_XMax(geometry) > 180.0 OR ST_XMin(geometry) < -180.0) AS unwrapped_crossing_zones
FROM read_parquet('data/export_test/1e_bering_refined_single.geoparquet');
.shell ls -lh data/export_test/1e_bering_refined_single.geoparquet
SELECT ROUND(regexp_extract(content, 'VmHWM:\s+(\d+)', 1)::BIGINT / 1024.0, 1) AS peak_rss_mb FROM read_text('/proc/self/status');
