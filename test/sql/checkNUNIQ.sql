LOAD 'build/release/dggal_store.duckdb_extension';
SELECT dggal_store_init('dst6', 'data', 'imp_healpix', 'HEALPix_NUNIQ', NULL, NULL, NULL, NULL, NULL);

SELECT COUNT(*) AS packets,
       SUM(list_count(Elevation)) AS non_null_cells,
       SUM(len(Elevation) - list_count(Elevation)) AS null_cells
FROM dggal_store_read('dst6', level := 11, packets := true);

SELECT rz_text,
       list_count(Elevation) AS non_nulls,
       len(Elevation) - list_count(Elevation) AS nulls
FROM dggal_store_read('dst6', level := 11, packets := true)
WHERE list_count(Elevation) < len(Elevation)
ORDER BY nulls DESC;
