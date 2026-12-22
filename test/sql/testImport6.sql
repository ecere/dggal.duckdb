.timer on
.shell rm -rf data/imp_healpix
LOAD 'build/release/dggal_store.duckdb_extension';

SELECT dggal_store_init('gebco', '/projects/DGGAL.hvds/ivea', 'gebco', NULL, NULL, NULL, NULL, NULL, NULL);

SELECT dggal_store_init(
   'dst6', 'data', 'imp_healpix', 'HEALPix_NUNIQ',
   dggal_get_64k_depth('HEALPix_NUNIQ'),
   dggal_get_level_from_ref_zone_area('HEALPix_NUNIQ', dggal_get_ref_zone_area(dggal_store_info('gebco').dggrs, 13)),
   4,
   'Import HEALPix_NUNIQ', 'Cross-DGGH IVEA3H -> HEALPix_NUNIQ via sub_zones'
);

SELECT SUM(packages_written) AS packages_written,
       SUM(packets_written) AS packets_written,
       SUM(cells_written) AS cells_written
FROM dggal_store_import(
   'dst6',
   'WITH src AS (SELECT dggal_store_info(''gebco'') AS info)
    SELECT sz.sub_idx, g.Elevation
    FROM dggal_sub_zones(''HEALPix_NUNIQ'', $rz, $depth) sz
    CROSS JOIN src
    JOIN dggal_store_read(''gebco'', level := 13, bbox := [$ymin, $xmin, $ymax, $xmax]) g
      ON g.zone_id = dggal_get_zone_from_wgs84_point(src.info.dggrs, 13, sz.lat, sz.lon)'
);
