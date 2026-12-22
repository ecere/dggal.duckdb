-- Approach 4: Geodetic WGS84 Centroid Resampling (COGs / Cross-DGGRS)
-- Use when: Source is a COG raster, vector dataset, or a different DGGRS.
.timer on
.shell rm -rf data/cog_approach4_wgs84
LOAD 'build/release/dggal_store.duckdb_extension';
LOAD raster;

SELECT dggal_store_init('dst', 'data', 'cog_approach4_wgs84', 'IVEA3H', 10, 14, 5, 'Approach 4: COG WGS84 Resampling', 'Whole-world GEBCO COG import via RT_CoordValues');

WITH roots AS (
   SELECT root_zone
   FROM dggal_store_list_roots('dst', level := 14)
   ORDER BY package, root_zone
),
sampled AS (
   SELECT
      r.root_zone,
      dggal_get_sub_zone_wgs84_centroids('IVEA3H', r.root_zone, 10) AS pts
   FROM roots r
)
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
         RT_CoordValues(
            'gebco-cog.tiff',
            0,
            list_transform(pts, lambda p : p.lon),
            list_transform(pts, lambda p : p.lat),
            -99999.0
         )
      ) AS ok
   FROM sampled
);

SELECT COUNT(*) AS existing_roots
FROM dggal_store_list_roots('dst', level := 14, existing := true);

SELECT ROUND(regexp_extract(content, 'VmHWM:\s+(\d+)', 1)::BIGINT / 1024.0, 1) AS peak_rss_mb
FROM read_text('/proc/self/status');
