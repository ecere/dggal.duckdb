LOAD 'build/release/dggal_store.duckdb_extension';
LOAD raster;

SELECT dggal_store_init('gebco',   '/projects/DGGAL.hvds/ivea', 'gebco',   NULL, NULL, NULL, NULL, NULL, NULL);
SELECT dggal_store_init('imp_cog', 'data',                      'imp_cog', NULL, NULL, NULL, NULL, NULL, NULL);

-- Check Everest / Himalayas bbox directly (no subqueries in table function args)
SELECT
   g.zid_text,
   ROUND(g.lat, 5) AS lat,
   ROUND(g.lon, 5) AS lon,
   ROUND(g.Elevation, 2) AS gebco_elev,
   ROUND(c.Elevation, 2) AS imp_cog_elev,
   ROUND(ABS(g.Elevation - c.Elevation), 2) AS diff,
   ROUND(RT_CoordValues('gebco-cog.tiff', 0, [g.lon], [g.lat], -99999.0)[1], 2) AS cog_lon_lat,
   ROUND(RT_CoordValues('gebco-cog.tiff', 0, [g.lat], [g.lon], -99999.0)[1], 2) AS cog_lat_lon
FROM dggal_store_read('gebco',   level := 14, bbox := [27.0, 86.0, 29.0, 88.0]) g
JOIN dggal_store_read('imp_cog', level := 14, bbox := [27.0, 86.0, 29.0, 88.0]) c USING (zone_id)
ORDER BY diff DESC
LIMIT 5;
