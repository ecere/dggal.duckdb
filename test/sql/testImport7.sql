.timer on
.shell rm -rf data/imp_ivea9r_ll
LOAD 'build/release/dggal_store.duckdb_extension';

SELECT dggal_store_init('gebco', '/projects/DGGAL.hvds/ivea', 'gebco', NULL, NULL, NULL, NULL, NULL, NULL);

SELECT dggal_store_init(
   'dst5_ll', 'data', 'imp_ivea9r_ll', 'IVEA9R',
   dggal_get_64k_depth('IVEA9R'),
   dggal_get_level_from_ref_zone_area('IVEA9R', dggal_get_ref_zone_area(dggal_store_info('gebco').dggrs, 13)),
   4,
   'Import IVEA9R (WGS84)', 'Cross-DGGH via lat, lon'
);

SELECT SUM(packages_written) AS packages_written,
       SUM(packets_written) AS packets_written,
       SUM(cells_written) AS cells_written
FROM dggal_store_import(
   'dst5_ll',
   'WITH src AS (SELECT dggal_store_info(''gebco'') AS info)
    SELECT sz.sub_idx, g.Elevation
    FROM dggal_sub_zones(''IVEA9R'', $rz, $depth) sz
    CROSS JOIN src
    JOIN dggal_store_read(''gebco'', level := 13, bbox := [$ymin, $xmin, $ymax, $xmax]) g
      ON g.zone_id = dggal_get_zone_from_wgs84_point(src.info.dggrs, 13, sz.lat, sz.lon)'
);
