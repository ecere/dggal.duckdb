.timer on
.shell rm -rf data/gebco_world
LOAD 'build/release/dggal_store.duckdb_extension';

SELECT dggal_store_init('gebco', '/projects/DGGAL.hvds/ivea', 'gebco', NULL, NULL, NULL, NULL, NULL, NULL);
SELECT dggal_store_init('dst', 'data', 'gebco_world', 'IVEA3H', 10, 14, 5, 'GEBCO World L14', 'Pure SQL GEBCO import');

WITH roots AS (
   SELECT root_zone
   FROM dggal_store_list_roots('dst', level := 14)
   ORDER BY package, root_zone
),
rz AS (
   SELECT
      r.root_zone,
      u.ord - 1 AS sub_idx,
      u.zone_id
   FROM roots r
   CROSS JOIN LATERAL UNNEST(dggal_get_sub_zones('IVEA3H', r.root_zone, 10)) WITH ORDINALITY AS u(zone_id, ord)
),
src AS (
   SELECT zone_id, Elevation AS val
   FROM dggal_store_read('gebco', level := 14)
)
SELECT
   COUNT(*) AS total_roots,
   COUNT(*) FILTER (WHERE ok) AS written_roots
FROM (
   SELECT
      rz.root_zone,
      dggal_store_write(
         'dst',
         rz.root_zone,
         'Elevation',
         LIST(src.val ORDER BY rz.sub_idx)
      ) AS ok
   FROM rz
   LEFT JOIN src ON src.zone_id = rz.zone_id
   GROUP BY rz.root_zone
);

SELECT COUNT(*) AS existing_roots
FROM dggal_store_list_roots('dst', level := 14, existing := true);
