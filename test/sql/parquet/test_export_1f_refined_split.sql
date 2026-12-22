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
    ),
    polys AS (
        SELECT
            zone_id,
            Elevation,
            ST_MakePolygon(ST_MakeLine(list_append(ring, ring[1]))) AS g
        FROM pts
    )
    SELECT
        zone_id,
        Elevation,
        CASE
            WHEN ST_XMax(g) > 180.0 THEN
                ST_Union(
                    ST_Intersection(g, ST_MakeEnvelope(-180.0, -90.0, 180.0, 90.0)),
                    ST_Translate(ST_Intersection(g, ST_MakeEnvelope(180.0, -90.0, 360.0, 90.0)), -360.0, 0.0)
                )
            WHEN ST_XMin(g) < -180.0 THEN
                ST_Union(
                    ST_Intersection(g, ST_MakeEnvelope(-180.0, -90.0, 180.0, 90.0)),
                    ST_Translate(ST_Intersection(g, ST_MakeEnvelope(-360.0, -90.0, -180.0, 90.0)), 360.0, 0.0)
                )
            ELSE g
        END AS geometry
    FROM polys
) TO 'data/export_test/1f_bering_refined_split.geoparquet' (
    FORMAT PARQUET,
    COMPRESSION 'ZSTD',
    ROW_GROUP_SIZE 131072,
    KV_METADATA {
        geo: '{"version":"1.0.0","primary_column":"geometry","columns":{"geometry":{"encoding":"WKB","geometry_types":["Polygon","MultiPolygon"],"crs":{"$schema":"https://proj.org","type":"GeographicCRS","name":"WGS 84 (CRS84)","datum":{"type":"GeodeticReferenceFrame","name":"World Geodetic System 1984","ellipsoid":{"name":"WGS 84","semi_major_axis":6378137,"inverse_flattening":298.257223563}},"coordinate_system":{"subtype":"ellipsoidal","axis":[{"name":"Geodetic longitude","abbreviation":"Lon","direction":"east","unit":"degree"},{"name":"Geodetic latitude","abbreviation":"Lat","direction":"north","unit":"degree"}]},"id":{"authority":"OGC","code":"CRS84"}}}}}'
    }
);

SELECT
    count(*) AS rows_1f,
    count(*) FILTER (WHERE ST_GeometryType(geometry) = 'MULTIPOLYGON') AS split_multipolygons,
    round(min(ST_XMin(geometry)), 4) AS min_lon,
    round(max(ST_XMax(geometry)), 4) AS max_lon
FROM read_parquet('data/export_test/1f_bering_refined_split.geoparquet');
.shell ls -lh data/export_test/1f_bering_refined_split.geoparquet
SELECT ROUND(regexp_extract(content, 'VmHWM:\s+(\d+)', 1)::BIGINT / 1024.0, 1) AS peak_rss_mb FROM read_text('/proc/self/status');
