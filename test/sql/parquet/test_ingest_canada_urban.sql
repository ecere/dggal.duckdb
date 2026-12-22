.timer on
.shell rm -rf /tmp/canada_urban_hvds
.shell mkdir -p data/export_test
LOAD 'build/release/dggal_store.duckdb_extension';
LOAD spatial;

-- 1. Create sparse IVEA3H HighVibes store (Levels 0..17, group_size = 5)
SELECT dggal_store_create(
    '/tmp/canada_urban_hvds',
    'canada_urban',
    'IVEA3H',
    17,
    5,
    [
        {'name': 'bldgs_per_km2',  'type': 'float64', 'unit': '1/km2'},
        {'name': 'places_per_km2', 'type': 'float64', 'unit': '1/km2'}
    ]
);

SELECT dggal_store_init(
    'ca_urban',
    '/tmp/canada_urban_hvds',
    'canada_urban',
    NULL, NULL, NULL, NULL, NULL, NULL
);

-- 2. Quantize canada_buildings.parquet + canada_places.parquet at Level 17 into a temp table
CREATE TEMP TABLE ca_l17_density AS
WITH bldgs AS (
    SELECT
        dggal_get_zone_from_wgs84_point('IVEA3H', 17, lat, lon) AS zone_id,
        count(*)::DOUBLE AS bldg_cnt
    FROM read_parquet('canada_buildings.parquet')
    GROUP BY zone_id
),
places AS (
    SELECT
        dggal_get_zone_from_wgs84_point('IVEA3H', 17, lat, lon) AS zone_id,
        count(*)::DOUBLE AS place_cnt
    FROM read_parquet('canada_places.parquet')
    GROUP BY zone_id
)
SELECT
    coalesce(b.zone_id, p.zone_id) AS zone_id,
    coalesce(b.bldg_cnt, 0.0) / (dggal_get_zone_area('IVEA3H', coalesce(b.zone_id, p.zone_id)) / 1e6) AS bldgs_per_km2,
    coalesce(p.place_cnt, 0.0) / (dggal_get_zone_area('IVEA3H', coalesce(b.zone_id, p.zone_id)) / 1e6) AS places_per_km2
FROM bldgs b
FULL OUTER JOIN places p ON b.zone_id = p.zone_id;

SELECT count(*) AS active_l17_zones FROM ca_l17_density;

-- 3. Ingest into HighVibes DGGS-UBJSON store (automatically builds all overviews down to Level 0!)
SELECT * FROM dggal_store_import('ca_urban', 'ca_l17_density');

-- 4. Inspect store footprint and query every overview level (L0, L2, L7, L12, L17)
.shell du -sh /tmp/canada_urban_hvds

SELECT 0  AS lvl, count(*) AS zones, round(max(bldgs_per_km2), 1) AS max_bldg_km2 FROM dggal_store_read('ca_urban', level := 0)  WHERE bldgs_per_km2 > 0
UNION ALL
SELECT 2  AS lvl, count(*) AS zones, round(max(bldgs_per_km2), 1) AS max_bldg_km2 FROM dggal_store_read('ca_urban', level := 2)  WHERE bldgs_per_km2 > 0
UNION ALL
SELECT 7  AS lvl, count(*) AS zones, round(max(bldgs_per_km2), 1) AS max_bldg_km2 FROM dggal_store_read('ca_urban', level := 7)  WHERE bldgs_per_km2 > 0
UNION ALL
SELECT 12 AS lvl, count(*) AS zones, round(max(bldgs_per_km2), 1) AS max_bldg_km2 FROM dggal_store_read('ca_urban', level := 12) WHERE bldgs_per_km2 > 0
UNION ALL
SELECT 17 AS lvl, count(*) AS zones, round(max(bldgs_per_km2), 1) AS max_bldg_km2 FROM dggal_store_read('ca_urban', level := 17) WHERE bldgs_per_km2 > 0
ORDER BY lvl;

-- 5. Export Ottawa-Gatineau Level 17 polygons to GeoParquet for visual verification
COPY (
    WITH raw AS (
        SELECT
            zone_id,
            bldgs_per_km2,
            places_per_km2,
            lon AS clon,
            dggal_get_zone_wgs84_vertices('IVEA3H', zone_id) AS verts
        FROM dggal_store_read('ca_urban', level := 17, bbox := [45.36, -75.86, 45.52, -75.58])
        WHERE bldgs_per_km2 > 0 OR places_per_km2 > 0
    ),
    pts AS (
        SELECT
            zone_id,
            bldgs_per_km2,
            places_per_km2,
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
        round(bldgs_per_km2, 1)  AS bldgs_per_km2,
        round(places_per_km2, 1) AS places_per_km2,
        ST_MakePolygon(ST_MakeLine(list_append(ring, ring[1]))) AS geometry
    FROM pts
) TO 'data/export_test/2_ottawa_urban_l17.geoparquet' (
    FORMAT PARQUET,
    COMPRESSION 'ZSTD',
    ROW_GROUP_SIZE 131072,
    KV_METADATA {
        geo: '{"version":"1.0.0","primary_column":"geometry","columns":{"geometry":{"encoding":"WKB","geometry_types":["Polygon"],"crs":{"$schema":"https://proj.org","type":"GeographicCRS","name":"WGS 84 (CRS84)","datum":{"type":"GeodeticReferenceFrame","name":"World Geodetic System 1984","ellipsoid":{"name":"WGS 84","semi_major_axis":6378137,"inverse_flattening":298.257223563}},"coordinate_system":{"subtype":"ellipsoidal","axis":[{"name":"Geodetic longitude","abbreviation":"Lon","direction":"east","unit":"degree"},{"name":"Geodetic latitude","abbreviation":"Lat","direction":"north","unit":"degree"}]},"id":{"authority":"OGC","code":"CRS84"}}}}}'
    }
);

.shell ls -lh data/export_test/2_ottawa_urban_l17.geoparquet
SELECT ROUND(regexp_extract(content, 'VmHWM:\s+(\d+)', 1)::BIGINT / 1024.0, 1) AS peak_rss_mb FROM read_text('/proc/self/status');
