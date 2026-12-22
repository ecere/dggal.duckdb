#include <dggal.h>
#include <string.h>
#include <stdlib.h>
#include "duckdb_extension.h"

DUCKDB_EXTENSION_EXTERN

DGGRS dggal_get_cached_dggrs(const char *name, idx_t len);

void dggal_reg_fn(duckdb_connection con, const char *name, duckdb_logical_type *params, idx_t n_params, duckdb_logical_type ret, duckdb_scalar_function_t cb);

extern Module g_mDGGAL;

static void write_u64_list(duckdb_vector output, idx_t row, idx_t offset, const uint64_t *src, idx_t len) {
	duckdb_list_entry *entries = (duckdb_list_entry *)duckdb_vector_get_data(output);
	entries[row].offset = offset;
	entries[row].length = len;
	if (len > 0) {
		duckdb_list_vector_reserve(output, offset + len);
		duckdb_vector child = duckdb_list_vector_get_child(output);
		uint64_t *dst = (uint64_t *)duckdb_vector_get_data(child);
		memcpy(dst + offset, src, len * sizeof(uint64_t));
	}
	duckdb_list_vector_set_size(output, offset + len);
}

static void FnGetZoneParents(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) {
	idx_t count = duckdb_data_chunk_get_size(input);
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));
	uint64_t *z_v = (uint64_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1));
	duckdb_vector_ensure_validity_writable(output);
	uint64_t *valid = duckdb_vector_get_validity(output);
	idx_t offset = 0;

	for (idx_t i = 0; i < count; i++) {
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
		if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; }
		DGGRSZone parents[3];
		int n = DGGRS_getZoneParents(d, (DGGRSZone)z_v[i], parents);
		write_u64_list(output, i, offset, (const uint64_t *)parents, (idx_t)n);
		offset += (idx_t)n;
	}
}

static void FnGetZoneChildren(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) {
	idx_t count = duckdb_data_chunk_get_size(input);
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));
	uint64_t *z_v = (uint64_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1));
	duckdb_vector_ensure_validity_writable(output);
	uint64_t *valid = duckdb_vector_get_validity(output);
	idx_t offset = 0;

	for (idx_t i = 0; i < count; i++) {
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
		if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; }
		DGGRSZone children[13];
		int n = DGGRS_getZoneChildren(d, (DGGRSZone)z_v[i], children);
		write_u64_list(output, i, offset, (const uint64_t *)children, (idx_t)n);
		offset += (idx_t)n;
	}
}

static void FnGetZoneNeighbors(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) {
	idx_t count = duckdb_data_chunk_get_size(input);
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));
	uint64_t *z_v = (uint64_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1));
	duckdb_vector_ensure_validity_writable(output);
	uint64_t *valid = duckdb_vector_get_validity(output);
	idx_t offset = 0;

	for (idx_t i = 0; i < count; i++) {
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
		if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; }
		DGGRSZone nbs[6];
		int nb_types[6];
		int n = DGGRS_getZoneNeighbors(d, (DGGRSZone)z_v[i], nbs, nb_types);
		write_u64_list(output, i, offset, (const uint64_t *)nbs, (idx_t)n);
		offset += (idx_t)n;
	}
}

static void FnGetZoneNeighborTypes(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) {
	idx_t count = duckdb_data_chunk_get_size(input);
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));
	uint64_t *z_v = (uint64_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1));
	duckdb_list_entry *entries = (duckdb_list_entry *)duckdb_vector_get_data(output);
	duckdb_vector_ensure_validity_writable(output);
	uint64_t *valid = duckdb_vector_get_validity(output);
	idx_t offset = 0;

	for (idx_t i = 0; i < count; i++) {
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
		if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; }
		DGGRSZone nbs[6];
		int nb_types[6];
		int n = DGGRS_getZoneNeighbors(d, (DGGRSZone)z_v[i], nbs, nb_types);
		entries[i].offset = offset;
		entries[i].length = (idx_t)n;
		if (n > 0) {
			duckdb_list_vector_reserve(output, offset + (idx_t)n);
			int32_t *dst = (int32_t *)duckdb_vector_get_data(duckdb_list_vector_get_child(output));
			for (int j = 0; j < n; j++) dst[offset + j] = (int32_t)nb_types[j];
		}
		offset += (idx_t)n;
		duckdb_list_vector_set_size(output, offset);
	}
}

static void FnGetSubZones(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) {
	idx_t count = duckdb_data_chunk_get_size(input);
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));
	uint64_t *z_v = (uint64_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1));
	int32_t *depth_v = (int32_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 2));
	duckdb_vector_ensure_validity_writable(output);
	uint64_t *valid = duckdb_vector_get_validity(output);
	idx_t offset = 0;

	for (idx_t i = 0; i < count; i++) {
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
		if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; }
		Array arr = DGGRS_getSubZones(d, (DGGRSZone)z_v[i], depth_v[i]);
		if (!arr) { duckdb_validity_set_row_invalid(valid, i); continue; }
		idx_t n = (idx_t)Array_get_size(arr);
		write_u64_list(output, i, offset, (const uint64_t *)IPTR(arr, Array)->array, n);
		offset += n;
		deletei(arr);
	}
}

static void FnListZones(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) {
	idx_t count = duckdb_data_chunk_get_size(input);
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));
	int32_t *lvl_v = (int32_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1));
	duckdb_vector_ensure_validity_writable(output);
	uint64_t *valid = duckdb_vector_get_validity(output);
	idx_t offset = 0;

	for (idx_t i = 0; i < count; i++) {
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
		if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; }
		Array arr = DGGRS_listZones(d, lvl_v[i], null);
		if (!arr) { duckdb_validity_set_row_invalid(valid, i); continue; }
		idx_t n = (idx_t)Array_get_size(arr);
		write_u64_list(output, i, offset, (const uint64_t *)IPTR(arr, Array)->array, n);
		offset += n;
		deletei(arr);
	}
}

static void FnListZonesBBox(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) {
	idx_t count = duckdb_data_chunk_get_size(input);
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));
	int32_t *lvl_v = (int32_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1));
	double *min_lat = (double *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 2));
	double *min_lon = (double *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 3));
	double *max_lat = (double *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 4));
	double *max_lon = (double *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 5));
	duckdb_vector_ensure_validity_writable(output);
	uint64_t *valid = duckdb_vector_get_validity(output);
	idx_t offset = 0;

	for (idx_t i = 0; i < count; i++) {
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
		if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; }
		GeoExtent bbox = { { Degrees(min_lat[i]), Degrees(min_lon[i]) }, { Degrees(max_lat[i]), Degrees(max_lon[i]) } };
		Array arr = DGGRS_listZones(d, lvl_v[i], &bbox);
		if (!arr) { duckdb_validity_set_row_invalid(valid, i); continue; }
		idx_t n = (idx_t)Array_get_size(arr);
		write_u64_list(output, i, offset, (const uint64_t *)IPTR(arr, Array)->array, n);
		offset += n;
		deletei(arr);
	}
}

static void FnCompactZones(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) {
	idx_t count = duckdb_data_chunk_get_size(input);
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));
	duckdb_vector in_list = duckdb_data_chunk_get_vector(input, 1);
	duckdb_list_entry *in_entries = (duckdb_list_entry *)duckdb_vector_get_data(in_list);
	uint64_t *in_zones = (uint64_t *)duckdb_vector_get_data(duckdb_list_vector_get_child(in_list));
	duckdb_vector_ensure_validity_writable(output);
	uint64_t *valid = duckdb_vector_get_validity(output);
	idx_t offset = 0;
	Class *cls_arr = eC_findClass(g_mDGGAL, "Array<DGGRSZone>");

	for (idx_t i = 0; i < count; i++) {
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
		if (!d || !cls_arr) { duckdb_validity_set_row_invalid(valid, i); continue; }
		Array arr = Instance_new(cls_arr);
		uint in_len = (uint)in_entries[i].length;
		Array_set_size(arr, in_len);
		if (in_len > 0) {
			memcpy(IPTR(arr, Array)->array, in_zones + in_entries[i].offset, in_len * sizeof(DGGRSZone));
		}
		DGGRS_compactZones(d, arr);
		idx_t n = (idx_t)Array_get_size(arr);
		write_u64_list(output, i, offset, (const uint64_t *)IPTR(arr, Array)->array, n);
		offset += n;
		deletei(arr);
	}
}

// ============================================================================
// Scalar list twins for lateral UNNEST:
//   dggal_get_sub_zone_wgs84_centroids(dggrs, zone, depth) -> LIST(STRUCT(lat, lon))
//   dggal_get_sub_zone_crs_centroids(dggrs, zone, depth)   -> LIST(STRUCT(x, y))
// ============================================================================

static inline DGGRSZone lists_read_zone_param(DGGRS dggrs, duckdb_vector vec, idx_t row, duckdb_type vtype)
{
   uint64_t *valid = duckdb_vector_get_validity(vec);
   if (valid && !duckdb_validity_row_is_valid(valid, row))
      return nullZone;

   if (vtype == DUCKDB_TYPE_VARCHAR)
   {
      duckdb_string_t *sdata = (duckdb_string_t *)duckdb_vector_get_data(vec);
      uint32_t len = duckdb_string_t_length(sdata[row]);
      const char *ptr = duckdb_string_t_data(&sdata[row]);
      char buf[256];
      if (len >= sizeof(buf)) return nullZone;
      memcpy(buf, ptr, len);
      buf[len] = '\0';
      return DGGRS_getZoneFromTextID(dggrs, buf);
   }
   else if (vtype == DUCKDB_TYPE_UBIGINT)
      return (DGGRSZone)((uint64_t *)duckdb_vector_get_data(vec))[row];
   else if (vtype == DUCKDB_TYPE_BIGINT)
      return (DGGRSZone)((int64_t *)duckdb_vector_get_data(vec))[row];
   else if (vtype == DUCKDB_TYPE_UINTEGER)
      return (DGGRSZone)((uint32_t *)duckdb_vector_get_data(vec))[row];
   else if (vtype == DUCKDB_TYPE_INTEGER)
      return (DGGRSZone)((int32_t *)duckdb_vector_get_data(vec))[row];

   return nullZone;
}

static void FnGetSubZoneWGS84Centroids(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output)
{
   idx_t count = duckdb_data_chunk_get_size(input);
   duckdb_vector v_dggrs = duckdb_data_chunk_get_vector(input, 0);
   duckdb_vector v_rz    = duckdb_data_chunk_get_vector(input, 1);
   duckdb_vector v_depth = duckdb_data_chunk_get_vector(input, 2);

   duckdb_string_t *d_dggrs = (duckdb_string_t *)duckdb_vector_get_data(v_dggrs);
   int32_t *d_depth = (int32_t *)duckdb_vector_get_data(v_depth);
   uint64_t *val_dggrs = duckdb_vector_get_validity(v_dggrs);
   uint64_t *val_depth = duckdb_vector_get_validity(v_depth);

   duckdb_logical_type rz_ltype = duckdb_vector_get_column_type(v_rz);
   duckdb_type rz_type = duckdb_get_type_id(rz_ltype);
   duckdb_destroy_logical_type(&rz_ltype);

   duckdb_list_entry *out_entries = (duckdb_list_entry *)duckdb_vector_get_data(output);
   duckdb_vector struct_vec = duckdb_list_vector_get_child(output);
   duckdb_vector c_lat = duckdb_struct_vector_get_child(struct_vec, 0);
   duckdb_vector c_lon = duckdb_struct_vector_get_child(struct_vec, 1);

   idx_t total_items = 0;

   for (idx_t i = 0; i < count; i++)
   {
      if ((val_dggrs && !duckdb_validity_row_is_valid(val_dggrs, i)) ||
          (val_depth && !duckdb_validity_row_is_valid(val_depth, i)))
      {
         out_entries[i].offset = total_items;
         out_entries[i].length = 0;
         continue;
      }

      DGGRS dggrs = dggal_get_cached_dggrs(
         duckdb_string_t_data(&d_dggrs[i]),
         (idx_t)duckdb_string_t_length(d_dggrs[i])
      );
      int depth = d_depth[i];
      DGGRSZone rz = dggrs ? lists_read_zone_param(dggrs, v_rz, i, rz_type) : nullZone;

      if (!dggrs || depth < 0 || rz == nullZone)
      {
         out_entries[i].offset = total_items;
         out_entries[i].length = 0;
         continue;
      }

      Array centroids = DGGRS_getSubZoneWGS84Centroids(dggrs, rz, depth);
      idx_t n = centroids ? (idx_t)IPTR(centroids, Array)->count : 0;

      out_entries[i].offset = total_items;
      out_entries[i].length = n;

      if (n > 0)
      {
         duckdb_list_vector_reserve(output, total_items + n);
         const GeoPoint *pts = (const GeoPoint *)IPTR(centroids, Array)->array;
         double *dst_lat = ((double *)duckdb_vector_get_data(c_lat)) + total_items;
         double *dst_lon = ((double *)duckdb_vector_get_data(c_lon)) + total_items;

         for (idx_t k = 0; k < n; k++)
         {
            dst_lat[k] = Angle_in_Degrees(pts[k].lat);
            dst_lon[k] = Angle_in_Degrees(pts[k].lon);
         }
         total_items += n;
      }

      deletei(centroids);
   }

   duckdb_list_vector_set_size(output, total_items);
}

static void FnGetSubZoneCRSCentroids(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output)
{
   idx_t count = duckdb_data_chunk_get_size(input);
   duckdb_vector v_dggrs = duckdb_data_chunk_get_vector(input, 0);
   duckdb_vector v_rz    = duckdb_data_chunk_get_vector(input, 1);
   duckdb_vector v_depth = duckdb_data_chunk_get_vector(input, 2);

   duckdb_string_t *d_dggrs = (duckdb_string_t *)duckdb_vector_get_data(v_dggrs);
   int32_t *d_depth = (int32_t *)duckdb_vector_get_data(v_depth);
   uint64_t *val_dggrs = duckdb_vector_get_validity(v_dggrs);
   uint64_t *val_depth = duckdb_vector_get_validity(v_depth);

   duckdb_logical_type rz_ltype = duckdb_vector_get_column_type(v_rz);
   duckdb_type rz_type = duckdb_get_type_id(rz_ltype);
   duckdb_destroy_logical_type(&rz_ltype);

   duckdb_list_entry *out_entries = (duckdb_list_entry *)duckdb_vector_get_data(output);
   duckdb_vector struct_vec = duckdb_list_vector_get_child(output);
   duckdb_vector c_x = duckdb_struct_vector_get_child(struct_vec, 0);
   duckdb_vector c_y = duckdb_struct_vector_get_child(struct_vec, 1);

   idx_t total_items = 0;

   for (idx_t i = 0; i < count; i++)
   {
      if ((val_dggrs && !duckdb_validity_row_is_valid(val_dggrs, i)) ||
          (val_depth && !duckdb_validity_row_is_valid(val_depth, i)))
      {
         out_entries[i].offset = total_items;
         out_entries[i].length = 0;
         continue;
      }

      DGGRS dggrs = dggal_get_cached_dggrs(
         duckdb_string_t_data(&d_dggrs[i]),
         (idx_t)duckdb_string_t_length(d_dggrs[i])
      );
      int depth = d_depth[i];
      DGGRSZone rz = dggrs ? lists_read_zone_param(dggrs, v_rz, i, rz_type) : nullZone;

      if (!dggrs || depth < 0 || rz == nullZone)
      {
         out_entries[i].offset = total_items;
         out_entries[i].length = 0;
         continue;
      }

      Array centroids = DGGRS_getSubZoneCRSCentroids(dggrs, rz, 0, depth);
      idx_t n = centroids ? (idx_t)IPTR(centroids, Array)->count : 0;

      out_entries[i].offset = total_items;
      out_entries[i].length = n;

      if (n > 0)
      {
         duckdb_list_vector_reserve(output, total_items + n);
         const Pointd *pts = (const Pointd *)IPTR(centroids, Array)->array;
         double *dst_x = ((double *)duckdb_vector_get_data(c_x)) + total_items;
         double *dst_y = ((double *)duckdb_vector_get_data(c_y)) + total_items;

         for (idx_t k = 0; k < n; k++)
         {
            dst_x[k] = pts[k].x;
            dst_y[k] = pts[k].y;
         }
         total_items += n;
      }

      deletei(centroids);
   }

   duckdb_list_vector_set_size(output, total_items);
}

// ============================================================================
// Table function: dggal_sub_zones(dggrs, zone, depth)
// Columns: zone_id, zid_text, root_zone, rz_text, depth, edge_count, sub_idx,
//          lat, lon, x, y
// ============================================================================

typedef struct {
   DGGRS dggrs;
   DGGRSZone root_zone;
   int depth;
   int32_t edge_count;
   idx_t total_count;
} SubZonesBindData;

typedef struct {
   idx_t offset;
   idx_t col_count;
   idx_t *col_ids;
   bool need_zones;
   bool need_wgs84;
   bool need_crs;
   Array sub_zones;
   Array wgs84_centroids;
   Array crs_centroids;
} SubZonesInitData;

static void destroy_sub_zones_bind(void *data)
{
   free(data);
}

static void destroy_sub_zones_init(void *data)
{
   SubZonesInitData *idata = (SubZonesInitData *)data;
   if (!idata) return;
   if (idata->sub_zones) deletei(idata->sub_zones);
   if (idata->wgs84_centroids) deletei(idata->wgs84_centroids);
   if (idata->crs_centroids) deletei(idata->crs_centroids);
   free(idata->col_ids);
   free(idata);
}

static void SubZonesBind(duckdb_bind_info info)
{
   duckdb_value v_dggrs = duckdb_bind_get_parameter(info, 0);
   duckdb_value v_rz    = duckdb_bind_get_parameter(info, 1);
   duckdb_value v_depth = duckdb_bind_get_parameter(info, 2);

   char *dggrs_str = duckdb_is_null_value(v_dggrs) ? null : duckdb_get_varchar(v_dggrs);
   int depth = duckdb_is_null_value(v_depth) ? -1 : duckdb_get_int32(v_depth);

   DGGRS dggrs = dggrs_str ? dggal_get_cached_dggrs(dggrs_str, (idx_t)strlen(dggrs_str)) : null;
   if (dggrs_str) duckdb_free(dggrs_str);

   if (!dggrs)
   {
      duckdb_destroy_value(&v_dggrs);
      duckdb_destroy_value(&v_rz);
      duckdb_destroy_value(&v_depth);
      duckdb_bind_set_error(info, "Unknown DGGRS in dggal_sub_zones");
      return;
   }

   DGGRSZone rz = nullZone;
   if (!duckdb_is_null_value(v_rz))
   {
      duckdb_type rz_type = duckdb_get_type_id(duckdb_get_value_type(v_rz));
      if (rz_type == DUCKDB_TYPE_VARCHAR)
      {
         char *rz_str = duckdb_get_varchar(v_rz);
         if (rz_str)
         {
            rz = DGGRS_getZoneFromTextID(dggrs, rz_str);
            duckdb_free(rz_str);
         }
         if (rz == nullZone)
         {
            duckdb_destroy_value(&v_dggrs);
            duckdb_destroy_value(&v_rz);
            duckdb_destroy_value(&v_depth);
            duckdb_bind_set_error(info, "Invalid text zone ID in dggal_sub_zones");
            return;
         }
      }
      else if (rz_type == DUCKDB_TYPE_UBIGINT || rz_type == DUCKDB_TYPE_UINTEGER ||
               rz_type == DUCKDB_TYPE_USMALLINT || rz_type == DUCKDB_TYPE_UTINYINT)
      {
         rz = (DGGRSZone)duckdb_get_uint64(v_rz);
      }
      else
      {
         rz = (DGGRSZone)duckdb_get_int64(v_rz);
      }
   }

   duckdb_destroy_value(&v_dggrs);
   duckdb_destroy_value(&v_rz);
   duckdb_destroy_value(&v_depth);

   if (depth < 0)
   {
      duckdb_bind_set_error(info, "Depth must be >= 0 in dggal_sub_zones");
      return;
   }

   duckdb_logical_type t_u64 = duckdb_create_logical_type(DUCKDB_TYPE_UBIGINT);
   duckdb_logical_type t_str = duckdb_create_logical_type(DUCKDB_TYPE_VARCHAR);
   duckdb_logical_type t_i32 = duckdb_create_logical_type(DUCKDB_TYPE_INTEGER);
   duckdb_logical_type t_dbl = duckdb_create_logical_type(DUCKDB_TYPE_DOUBLE);

   duckdb_bind_add_result_column(info, "zone_id", t_u64);    // col 0
   duckdb_bind_add_result_column(info, "zid_text", t_str);   // col 1
   duckdb_bind_add_result_column(info, "root_zone", t_u64);  // col 2
   duckdb_bind_add_result_column(info, "rz_text", t_str);    // col 3
   duckdb_bind_add_result_column(info, "depth", t_i32);      // col 4
   duckdb_bind_add_result_column(info, "edge_count", t_i32); // col 5
   duckdb_bind_add_result_column(info, "sub_idx", t_i32);    // col 6
   duckdb_bind_add_result_column(info, "lat", t_dbl);        // col 7
   duckdb_bind_add_result_column(info, "lon", t_dbl);        // col 8
   duckdb_bind_add_result_column(info, "x", t_dbl);          // col 9
   duckdb_bind_add_result_column(info, "y", t_dbl);          // col 10

   duckdb_destroy_logical_type(&t_u64);
   duckdb_destroy_logical_type(&t_str);
   duckdb_destroy_logical_type(&t_i32);
   duckdb_destroy_logical_type(&t_dbl);

   SubZonesBindData *bdata = (SubZonesBindData *)calloc(1, sizeof(SubZonesBindData));
   bdata->dggrs = dggrs;
   bdata->root_zone = rz;
   bdata->depth = depth;
   bdata->edge_count = (rz == nullZone) ? 0 : (int32_t)DGGRS_countZoneEdges(dggrs, rz);
   bdata->total_count = (rz == nullZone) ? 0 : (idx_t)DGGRS_countSubZones(dggrs, rz, depth);

   duckdb_bind_set_bind_data(info, bdata, destroy_sub_zones_bind);
}

static void SubZonesInit(duckdb_init_info info)
{
   SubZonesBindData *bdata = (SubZonesBindData *)duckdb_init_get_bind_data(info);
   SubZonesInitData *idata = (SubZonesInitData *)calloc(1, sizeof(SubZonesInitData));

   idata->col_count = duckdb_init_get_column_count(info);
   if (idata->col_count > 0)
   {
      idata->col_ids = (idx_t *)malloc(idata->col_count * sizeof(idx_t));
      for (idx_t i = 0; i < idata->col_count; i++)
      {
         idx_t cid = duckdb_init_get_column_index(info, i);
         idata->col_ids[i] = cid;
         if (cid == 0 || cid == 1) idata->need_zones = true;
         if (cid == 7 || cid == 8) idata->need_wgs84 = true;
         if (cid == 9 || cid == 10) idata->need_crs = true;
      }
   }

   if (bdata && bdata->total_count > 0)
   {
      if (idata->need_zones)
         idata->sub_zones = DGGRS_getSubZones(bdata->dggrs, bdata->root_zone, bdata->depth);
      if (idata->need_wgs84)
         idata->wgs84_centroids = DGGRS_getSubZoneWGS84Centroids(bdata->dggrs, bdata->root_zone, bdata->depth);
      if (idata->need_crs)
         idata->crs_centroids = DGGRS_getSubZoneCRSCentroids(bdata->dggrs, bdata->root_zone, 0, bdata->depth);
   }

   duckdb_init_set_max_threads(info, 1);
   duckdb_init_set_init_data(info, idata, destroy_sub_zones_init);
}

static void SubZonesScan(duckdb_function_info info, duckdb_data_chunk output)
{
   SubZonesBindData *bdata = (SubZonesBindData *)duckdb_function_get_bind_data(info);
   SubZonesInitData *idata = (SubZonesInitData *)duckdb_function_get_init_data(info);

   if (!bdata || !idata || idata->offset >= bdata->total_count)
   {
      duckdb_data_chunk_set_size(output, 0);
      return;
   }

   idx_t vec_cap = duckdb_vector_size();
   idx_t rem = bdata->total_count - idata->offset;
   idx_t chunk_n = rem < vec_cap ? rem : vec_cap;
   idx_t off = idata->offset;

   const DGGRSZone *zones = idata->sub_zones ? (const DGGRSZone *)IPTR(idata->sub_zones, Array)->array : null;
   const GeoPoint *wpts = idata->wgs84_centroids ? (const GeoPoint *)IPTR(idata->wgs84_centroids, Array)->array : null;
   const Pointd *cpts = idata->crs_centroids ? (const Pointd *)IPTR(idata->crs_centroids, Array)->array : null;

   duckdb_data_chunk_set_size(output, chunk_n);

   for (idx_t c = 0; c < idata->col_count; c++)
   {
      idx_t orig_col = idata->col_ids[c];
      duckdb_vector out_v = duckdb_data_chunk_get_vector(output, c);

      if (orig_col == 0) // zone_id
      {
         uint64_t *dst = (uint64_t *)duckdb_vector_get_data(out_v);
         if (zones)
            memcpy(dst, zones + off, chunk_n * sizeof(uint64_t));
         else
            memset(dst, 0, chunk_n * sizeof(uint64_t));
      }
      else if (orig_col == 1) // zid_text
      {
         char zoneText[256];
         for (idx_t i = 0; i < chunk_n; i++)
         {
            if (zones)
            {
               DGGRS_getZoneTextID(bdata->dggrs, zones[off + i], zoneText);
               duckdb_vector_assign_string_element(out_v, i, zoneText);
            }
            else
               duckdb_vector_assign_string_element(out_v, i, "");
         }
      }
      else if (orig_col == 2) // root_zone
      {
         uint64_t *dst = (uint64_t *)duckdb_vector_get_data(out_v);
         uint64_t rz_val = (uint64_t)bdata->root_zone;
         for (idx_t i = 0; i < chunk_n; i++)
            dst[i] = rz_val;
      }
      else if (orig_col == 3) // rz_text
      {
         char rzText[256];
         DGGRS_getZoneTextID(bdata->dggrs, bdata->root_zone, rzText);
         for (idx_t i = 0; i < chunk_n; i++)
            duckdb_vector_assign_string_element(out_v, i, rzText);
      }
      else if (orig_col == 4) // depth
      {
         int32_t *dst = (int32_t *)duckdb_vector_get_data(out_v);
         int32_t d_val = (int32_t)bdata->depth;
         for (idx_t i = 0; i < chunk_n; i++)
            dst[i] = d_val;
      }
      else if (orig_col == 5) // edge_count
      {
         int32_t *dst = (int32_t *)duckdb_vector_get_data(out_v);
         int32_t ec = bdata->edge_count;
         for (idx_t i = 0; i < chunk_n; i++)
            dst[i] = ec;
      }
      else if (orig_col == 6) // sub_idx
      {
         int32_t *dst = (int32_t *)duckdb_vector_get_data(out_v);
         for (idx_t i = 0; i < chunk_n; i++)
            dst[i] = (int32_t)(off + i);
      }
      else if (orig_col == 7) // lat
      {
         double *dst = (double *)duckdb_vector_get_data(out_v);
         if (wpts)
         {
            for (idx_t i = 0; i < chunk_n; i++)
               dst[i] = Angle_in_Degrees(wpts[off + i].lat);
         }
         else
            memset(dst, 0, chunk_n * sizeof(double));
      }
      else if (orig_col == 8) // lon
      {
         double *dst = (double *)duckdb_vector_get_data(out_v);
         if (wpts)
         {
            for (idx_t i = 0; i < chunk_n; i++)
               dst[i] = Angle_in_Degrees(wpts[off + i].lon);
         }
         else
            memset(dst, 0, chunk_n * sizeof(double));
      }
      else if (orig_col == 9) // x (native DGGRS CRS)
      {
         double *dst = (double *)duckdb_vector_get_data(out_v);
         if (cpts)
         {
            for (idx_t i = 0; i < chunk_n; i++)
               dst[i] = cpts[off + i].x;
         }
         else
            memset(dst, 0, chunk_n * sizeof(double));
      }
      else if (orig_col == 10) // y (native DGGRS CRS)
      {
         double *dst = (double *)duckdb_vector_get_data(out_v);
         if (cpts)
         {
            for (idx_t i = 0; i < chunk_n; i++)
               dst[i] = cpts[off + i].y;
         }
         else
            memset(dst, 0, chunk_n * sizeof(double));
      }
   }

   idata->offset += chunk_n;
}

void RegisterDggalSubZonesFunction(duckdb_connection connection)
{
   duckdb_table_function tf = duckdb_create_table_function();
   duckdb_logical_type t_str = duckdb_create_logical_type(DUCKDB_TYPE_VARCHAR);
   duckdb_logical_type t_any = duckdb_create_logical_type(DUCKDB_TYPE_ANY);
   duckdb_logical_type t_i32 = duckdb_create_logical_type(DUCKDB_TYPE_INTEGER);

   duckdb_table_function_set_name(tf, "dggal_sub_zones");
   duckdb_table_function_add_parameter(tf, t_str);
   duckdb_table_function_add_parameter(tf, t_any);
   duckdb_table_function_add_parameter(tf, t_i32);
   duckdb_table_function_supports_projection_pushdown(tf, true);
   duckdb_table_function_set_bind(tf, SubZonesBind);
   duckdb_table_function_set_init(tf, SubZonesInit);
   duckdb_table_function_set_function(tf, SubZonesScan);

   duckdb_register_table_function(connection, tf);

   duckdb_destroy_logical_type(&t_str);
   duckdb_destroy_logical_type(&t_any);
   duckdb_destroy_logical_type(&t_i32);
   duckdb_destroy_table_function(&tf);
}

void RegisterDggalListFunctions(duckdb_connection connection)
{
   duckdb_logical_type t_str = duckdb_create_logical_type(DUCKDB_TYPE_VARCHAR);
   duckdb_logical_type t_u64 = duckdb_create_logical_type(DUCKDB_TYPE_UBIGINT);
   duckdb_logical_type t_int = duckdb_create_logical_type(DUCKDB_TYPE_INTEGER);
   duckdb_logical_type t_dbl = duckdb_create_logical_type(DUCKDB_TYPE_DOUBLE);
   duckdb_logical_type t_any = duckdb_create_logical_type(DUCKDB_TYPE_ANY);
   duckdb_logical_type t_u64_list = duckdb_create_list_type(t_u64);
   duckdb_logical_type t_int_list = duckdb_create_list_type(t_int);

   const char *ll_names[2] = { "lat", "lon" };
   duckdb_logical_type ll_types[2] = { t_dbl, t_dbl };
   duckdb_logical_type t_ll_struct = duckdb_create_struct_type(ll_types, ll_names, 2);
   duckdb_logical_type t_ll_list = duckdb_create_list_type(t_ll_struct);

   const char *xy_names[2] = { "x", "y" };
   duckdb_logical_type xy_types[2] = { t_dbl, t_dbl };
   duckdb_logical_type t_xy_struct = duckdb_create_struct_type(xy_types, xy_names, 2);
   duckdb_logical_type t_xy_list = duckdb_create_list_type(t_xy_struct);

   duckdb_logical_type p_su[] = {t_str, t_u64};
   duckdb_logical_type p_sui[] = {t_str, t_u64, t_int};
   duckdb_logical_type p_sai[] = {t_str, t_any, t_int};
   duckdb_logical_type p_si[] = {t_str, t_int};
   duckdb_logical_type p_sidddd[] = {t_str, t_int, t_dbl, t_dbl, t_dbl, t_dbl};
   duckdb_logical_type p_sul[] = {t_str, t_u64_list};

   dggal_reg_fn(connection, "dggal_get_zone_parents", p_su, 2, t_u64_list, FnGetZoneParents);
   dggal_reg_fn(connection, "dggal_get_zone_children", p_su, 2, t_u64_list, FnGetZoneChildren);
   dggal_reg_fn(connection, "dggal_get_zone_neighbors", p_su, 2, t_u64_list, FnGetZoneNeighbors);
   dggal_reg_fn(connection, "dggal_get_zone_neighbor_types", p_su, 2, t_int_list, FnGetZoneNeighborTypes);
   dggal_reg_fn(connection, "dggal_get_sub_zones", p_sui, 3, t_u64_list, FnGetSubZones);
   dggal_reg_fn(connection, "dggal_get_sub_zone_wgs84_centroids", p_sai, 3, t_ll_list, FnGetSubZoneWGS84Centroids);
   dggal_reg_fn(connection, "dggal_get_sub_zone_crs_centroids", p_sai, 3, t_xy_list, FnGetSubZoneCRSCentroids);
   dggal_reg_fn(connection, "dggal_list_zones", p_si, 2, t_u64_list, FnListZones);
   dggal_reg_fn(connection, "dggal_list_zones_bbox", p_sidddd, 6, t_u64_list, FnListZonesBBox);
   dggal_reg_fn(connection, "dggal_compact_zones", p_sul, 2, t_u64_list, FnCompactZones);

   duckdb_destroy_logical_type(&t_str);
   duckdb_destroy_logical_type(&t_u64);
   duckdb_destroy_logical_type(&t_int);
   duckdb_destroy_logical_type(&t_dbl);
   duckdb_destroy_logical_type(&t_any);
   duckdb_destroy_logical_type(&t_u64_list);
   duckdb_destroy_logical_type(&t_int_list);
   duckdb_destroy_logical_type(&t_ll_struct);
   duckdb_destroy_logical_type(&t_ll_list);
   duckdb_destroy_logical_type(&t_xy_struct);
   duckdb_destroy_logical_type(&t_xy_list);

   RegisterDggalSubZonesFunction(connection);
}
