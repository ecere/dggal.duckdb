#include <dggal.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "duckdb_extension.h"

DUCKDB_EXTENSION_EXTERN

DGGRS dggal_get_cached_dggrs(const char *name, idx_t len);

void dggal_reg_fn(duckdb_connection con, const char *name, duckdb_logical_type *params, idx_t n_params, duckdb_logical_type ret, duckdb_scalar_function_t cb);

static void FnCRS(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) {
	idx_t count = duckdb_data_chunk_get_size(input);
	int32_t *reg_v = (int32_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));
	uint32_t *code_v = (uint32_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1));
	int32_t *h_v = (int32_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 2));
	uint64_t *out = (uint64_t *)duckdb_vector_get_data(output);
	for (idx_t i = 0; i < count; i++) {
		out[i] = (uint64_t)CRS(reg_v[i], code_v[i], h_v[i]);
	}
}

static void FnGetZoneWGS84Centroid(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) {
	idx_t count = duckdb_data_chunk_get_size(input);
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));
	uint64_t *z_v = (uint64_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1));
	double *lat_out = (double *)duckdb_vector_get_data(duckdb_struct_vector_get_child(output, 0));
	double *lon_out = (double *)duckdb_vector_get_data(duckdb_struct_vector_get_child(output, 1));
	duckdb_vector_ensure_validity_writable(output);
	uint64_t *valid = duckdb_vector_get_validity(output);

	for (idx_t i = 0; i < count; i++) {
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
		if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; }
		GeoPoint pt = { 0 };
		DGGRS_getZoneWGS84Centroid(d, (DGGRSZone)z_v[i], &pt);
      lat_out[i] = Angle_in_Degrees(pt.lat);
      lon_out[i] = Angle_in_Degrees(pt.lon);
	}
}

static void FnGetZoneCRSCentroid(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) {
	idx_t count = duckdb_data_chunk_get_size(input);
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));
	uint64_t *z_v = (uint64_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1));
	uint64_t *crs_v = (uint64_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 2));
	double *x_out = (double *)duckdb_vector_get_data(duckdb_struct_vector_get_child(output, 0));
	double *y_out = (double *)duckdb_vector_get_data(duckdb_struct_vector_get_child(output, 1));
	duckdb_vector_ensure_validity_writable(output);
	uint64_t *valid = duckdb_vector_get_validity(output);

	for (idx_t i = 0; i < count; i++) {
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
		if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; }
		Pointd pt = { 0 };
		DGGRS_getZoneCRSCentroid(d, (DGGRSZone)z_v[i], (CRS)crs_v[i], &pt);
		x_out[i] = pt.x;
		y_out[i] = pt.y;
	}
}

static void FnGetZoneWGS84Extent(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) {
	idx_t count = duckdb_data_chunk_get_size(input);
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));
	uint64_t *z_v = (uint64_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1));
	double *min_lat = (double *)duckdb_vector_get_data(duckdb_struct_vector_get_child(output, 0));
	double *min_lon = (double *)duckdb_vector_get_data(duckdb_struct_vector_get_child(output, 1));
	double *max_lat = (double *)duckdb_vector_get_data(duckdb_struct_vector_get_child(output, 2));
	double *max_lon = (double *)duckdb_vector_get_data(duckdb_struct_vector_get_child(output, 3));
	duckdb_vector_ensure_validity_writable(output);
	uint64_t *valid = duckdb_vector_get_validity(output);

	for (idx_t i = 0; i < count; i++) {
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
		if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; }
		GeoExtent ext = { 0 };
		DGGRS_getZoneWGS84Extent(d, (DGGRSZone)z_v[i], &ext);
		min_lat[i] = Angle_in_Degrees(ext.ll.lat);
		min_lon[i] = Angle_in_Degrees(ext.ll.lon);
		max_lat[i] = Angle_in_Degrees(ext.ur.lat);
		max_lon[i] = Angle_in_Degrees(ext.ur.lon);
	}
}

static void FnGetZoneWGS84WKT(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) {
	idx_t count = duckdb_data_chunk_get_size(input);
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));
	uint64_t *z_v = (uint64_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1));
	int32_t *ref_v = (int32_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 2));
	duckdb_vector_ensure_validity_writable(output);
	uint64_t *valid = duckdb_vector_get_validity(output);

	for (idx_t i = 0; i < count; i++) {
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
		if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; }
		Array arr = DGGRS_getZoneRefinedWGS84Vertices(d, (DGGRSZone)z_v[i], ref_v[i]);
		if (!arr) { duckdb_validity_set_row_invalid(valid, i); continue; }
		uint n = Array_get_size(arr);
		const GeoPoint *pts = (const GeoPoint *)IPTR(arr, Array)->array;
		if (n < 3) { deletei(arr); duckdb_validity_set_row_invalid(valid, i); continue; }

		size_t cap = (n + 1) * 48 + 32;
		char *wkt = (char *)malloc(cap);
		size_t pos = snprintf(wkt, cap, "POLYGON((");
		for (uint j = 0; j < n; j++) {
         pos += snprintf(wkt + pos, cap - pos, "%.12g %.12g, ", Angle_in_Degrees(pts[j].lon), Angle_in_Degrees(pts[j].lat));
		}
		snprintf(wkt + pos, cap - pos, "%.12g %.12g))", Angle_in_Degrees(pts[0].lon), Angle_in_Degrees(pts[0].lat));
		duckdb_vector_assign_string_element(output, i, wkt);
		free(wkt);
		deletei(arr);
	}
}

#define DGGRS_INT_PROP_FN(fn_name, dggal_call) \
static void fn_name(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) { \
	idx_t count = duckdb_data_chunk_get_size(input); \
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0)); \
	int32_t *out = (int32_t *)duckdb_vector_get_data(output); \
	duckdb_vector_ensure_validity_writable(output); \
	uint64_t *valid = duckdb_vector_get_validity(output); \
	for (idx_t i = 0; i < count; i++) { \
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i])); \
		if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; } \
		out[i] = dggal_call(d); \
	} \
}

DGGRS_INT_PROP_FN(FnGetRefinementRatio, DGGRS_getRefinementRatio)
DGGRS_INT_PROP_FN(FnGetMaxDGGRSZoneLevel, DGGRS_getMaxDGGRSZoneLevel)
DGGRS_INT_PROP_FN(FnGet64KDepth, DGGRS_get64KDepth)
DGGRS_INT_PROP_FN(FnGetMaxDepth, DGGRS_getMaxDepth)

static void FnGetRefZoneArea(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) {
	idx_t count = duckdb_data_chunk_get_size(input);
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));
	int32_t *lvl_v = (int32_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1));
	double *out = (double *)duckdb_vector_get_data(output);
	duckdb_vector_ensure_validity_writable(output);
	uint64_t *valid = duckdb_vector_get_validity(output);
	for (idx_t i = 0; i < count; i++) {
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
		if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; }
		out[i] = DGGRS_getRefZoneArea(d, lvl_v[i]);
	}
}

static void FnGetLevelFromRefZoneArea(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) {
	idx_t count = duckdb_data_chunk_get_size(input);
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));
	double *area_v = (double *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1));
	int32_t *out = (int32_t *)duckdb_vector_get_data(output);
	duckdb_vector_ensure_validity_writable(output);
	uint64_t *valid = duckdb_vector_get_validity(output);
	for (idx_t i = 0; i < count; i++) {
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
		if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; }
		out[i] = DGGRS_getLevelFromRefZoneArea(d, area_v[i]);
	}
}

static void FnGetMetersPerSubZoneFromLevel(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) {
	idx_t count = duckdb_data_chunk_get_size(input);
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));
	int32_t *lvl_v = (int32_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1));
	int32_t *depth_v = (int32_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 2));
	double *out = (double *)duckdb_vector_get_data(output);
	duckdb_vector_ensure_validity_writable(output);
	uint64_t *valid = duckdb_vector_get_validity(output);
	for (idx_t i = 0; i < count; i++) {
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
		if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; }
		out[i] = DGGRS_getMetersPerSubZoneFromLevel(d, lvl_v[i], depth_v[i]);
	}
}

static void FnGetLevelFromMetersPerSubZone(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) {
	idx_t count = duckdb_data_chunk_get_size(input);
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));
	double *m_v = (double *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1));
	int32_t *depth_v = (int32_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 2));
	int32_t *out = (int32_t *)duckdb_vector_get_data(output);
	duckdb_vector_ensure_validity_writable(output);
	uint64_t *valid = duckdb_vector_get_validity(output);
	for (idx_t i = 0; i < count; i++) {
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
		if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; }
		out[i] = DGGRS_getLevelFromMetersPerSubZone(d, m_v[i], depth_v[i]);
	}
}

// dggal_get_scale_denominator_from_level(dggrs VARCHAR, level INT, relative_depth INT, mm_per_pixel DOUBLE) -> DOUBLE
static void FnGetScaleDenominatorFromLevel(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output)
{
   idx_t count = duckdb_data_chunk_get_size(input);
   duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));
   int32_t *lvl_v           = (int32_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1));
   int32_t *depth_v         = (int32_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 2));
   double *mm_v             = (double *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 3));

   double *out = (double *)duckdb_vector_get_data(output);
   duckdb_vector_ensure_validity_writable(output);
   uint64_t *valid = duckdb_vector_get_validity(output);

   for (idx_t i = 0; i < count; i++)
   {
      DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
      if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; }
      out[i] = DGGRS_getScaleDenominatorFromLevel(d, lvl_v[i], depth_v[i], mm_v[i]);
   }
}

// dggal_get_level_from_scale_denominator(dggrs VARCHAR, scale_denominator DOUBLE, relative_depth INT, mm_per_pixel DOUBLE) -> INT
static void FnGetLevelFromScaleDenominator(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output)
{
   idx_t count = duckdb_data_chunk_get_size(input);
   duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));
   double *sd_v             = (double *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1));
   int32_t *depth_v         = (int32_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 2));
   double *mm_v             = (double *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 3));

   int32_t *out = (int32_t *)duckdb_vector_get_data(output);
   duckdb_vector_ensure_validity_writable(output);
   uint64_t *valid = duckdb_vector_get_validity(output);

   for (idx_t i = 0; i < count; i++)
   {
      DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
      if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; }
      out[i] = DGGRS_getLevelFromScaleDenominator(d, sd_v[i], depth_v[i], mm_v[i]);
   }
}

// ---------------------------------------------------------------------------
// 1. dggal_get_zone_wgs84_vertices(dggrs VARCHAR, zone_id UBIGINT)
//    -> LIST<STRUCT(lat DOUBLE, lon DOUBLE)>  (5 or 6 coarse vertices)
// ---------------------------------------------------------------------------
static void FnGetZoneWGS84Vertices(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output)
{
   idx_t count = duckdb_data_chunk_get_size(input);
   duckdb_vector v_dggrs = duckdb_data_chunk_get_vector(input, 0);
   duckdb_vector v_zone  = duckdb_data_chunk_get_vector(input, 1);

   duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(v_dggrs);
   uint64_t *z_v = (uint64_t *)duckdb_vector_get_data(v_zone);
   uint64_t *m_dggrs = duckdb_vector_get_validity(v_dggrs);
   uint64_t *m_zone  = duckdb_vector_get_validity(v_zone);

   duckdb_vector_ensure_validity_writable(output);
   uint64_t *valid = duckdb_vector_get_validity(output);
   duckdb_list_entry *entries = (duckdb_list_entry *)duckdb_vector_get_data(output);
   duckdb_vector child = duckdb_list_vector_get_child(output);
   duckdb_vector c_lat = duckdb_struct_vector_get_child(child, 0);
   duckdb_vector c_lon = duckdb_struct_vector_get_child(child, 1);

   idx_t total_verts = 0;

   for(idx_t i = 0; i < count; i++)
   {
      if((m_dggrs && !duckdb_validity_row_is_valid(m_dggrs, i)) ||
         (m_zone  && !duckdb_validity_row_is_valid(m_zone, i)))
      {
         duckdb_validity_set_row_invalid(valid, i);
         entries[i].offset = total_verts;
         entries[i].length = 0;
         continue;
      }

      DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
      if(!d)
      {
         duckdb_validity_set_row_invalid(valid, i);
         entries[i].offset = total_verts;
         entries[i].length = 0;
         continue;
      }

      GeoPoint verts[6];
      int n = DGGRS_getZoneWGS84Vertices(d, (DGGRSZone)z_v[i], verts);

      entries[i].offset = total_verts;
      entries[i].length = (idx_t)(n > 0 ? n : 0);

      if(n > 0)
      {
         duckdb_list_vector_reserve(output, total_verts + n);
         double *lats = (double *)duckdb_vector_get_data(c_lat);
         double *lons = (double *)duckdb_vector_get_data(c_lon);
         for(int j = 0; j < n; j++)
         {
            lats[total_verts + j] = Angle_in_Degrees(verts[j].lat);
            lons[total_verts + j] = Angle_in_Degrees(verts[j].lon);
         }
         total_verts += n;
      }
   }
   duckdb_list_vector_set_size(output, total_verts);
}

// ---------------------------------------------------------------------------
// 2. dggal_get_zone_wgs84_refined_vertices(dggrs VARCHAR, zone_id UBIGINT, edge_refinement INT)
//    -> LIST<STRUCT(lat DOUBLE, lon DOUBLE)>  (densified WGS84 boundary)
// ---------------------------------------------------------------------------
static void FnGetZoneWGS84RefinedVertices(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output)
{
   idx_t count = duckdb_data_chunk_get_size(input);
   duckdb_vector v_dggrs = duckdb_data_chunk_get_vector(input, 0);
   duckdb_vector v_zone  = duckdb_data_chunk_get_vector(input, 1);
   duckdb_vector v_ref   = duckdb_data_chunk_get_vector(input, 2);

   duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(v_dggrs);
   uint64_t *z_v   = (uint64_t *)duckdb_vector_get_data(v_zone);
   int32_t  *ref_v = (int32_t *)duckdb_vector_get_data(v_ref);
   uint64_t *m_dggrs = duckdb_vector_get_validity(v_dggrs);
   uint64_t *m_zone  = duckdb_vector_get_validity(v_zone);
   uint64_t *m_ref   = duckdb_vector_get_validity(v_ref);

   duckdb_vector_ensure_validity_writable(output);
   uint64_t *valid = duckdb_vector_get_validity(output);
   duckdb_list_entry *entries = (duckdb_list_entry *)duckdb_vector_get_data(output);
   duckdb_vector child = duckdb_list_vector_get_child(output);
   duckdb_vector c_lat = duckdb_struct_vector_get_child(child, 0);
   duckdb_vector c_lon = duckdb_struct_vector_get_child(child, 1);

   idx_t total_verts = 0;

   for(idx_t i = 0; i < count; i++)
   {
      if((m_dggrs && !duckdb_validity_row_is_valid(m_dggrs, i)) ||
         (m_zone  && !duckdb_validity_row_is_valid(m_zone, i)) ||
         (m_ref   && !duckdb_validity_row_is_valid(m_ref, i)))
      {
         duckdb_validity_set_row_invalid(valid, i);
         entries[i].offset = total_verts;
         entries[i].length = 0;
         continue;
      }

      DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
      if(!d)
      {
         duckdb_validity_set_row_invalid(valid, i);
         entries[i].offset = total_verts;
         entries[i].length = 0;
         continue;
      }

      Array arr = DGGRS_getZoneRefinedWGS84Vertices(d, (DGGRSZone)z_v[i], ref_v[i]);
      if(!arr)
      {
         duckdb_validity_set_row_invalid(valid, i);
         entries[i].offset = total_verts;
         entries[i].length = 0;
         continue;
      }

      uint n = Array_get_size(arr);
      const GeoPoint *pts = (const GeoPoint *)IPTR(arr, Array)->array;

      entries[i].offset = total_verts;
      entries[i].length = (idx_t)n;

      if(n > 0)
      {
         duckdb_list_vector_reserve(output, total_verts + n);
         double *lats = (double *)duckdb_vector_get_data(c_lat);
         double *lons = (double *)duckdb_vector_get_data(c_lon);
         for(uint j = 0; j < n; j++)
         {
            lats[total_verts + j] = Angle_in_Degrees(pts[j].lat);
            lons[total_verts + j] = Angle_in_Degrees(pts[j].lon);
         }
         total_verts += n;
      }
      deletei(arr);
   }
   duckdb_list_vector_set_size(output, total_verts);
}

// ---------------------------------------------------------------------------
// 3. dggal_get_zone_crs_vertices(dggrs VARCHAR, zone_id UBIGINT, crs UBIGINT)
//    -> LIST<STRUCT(x DOUBLE, y DOUBLE)>  (5 or 6 coarse CRS vertices)
// ---------------------------------------------------------------------------
static void FnGetZoneCRSVertices(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output)
{
   idx_t count = duckdb_data_chunk_get_size(input);
   duckdb_vector v_dggrs = duckdb_data_chunk_get_vector(input, 0);
   duckdb_vector v_zone  = duckdb_data_chunk_get_vector(input, 1);
   duckdb_vector v_crs   = duckdb_data_chunk_get_vector(input, 2);

   duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(v_dggrs);
   uint64_t *z_v   = (uint64_t *)duckdb_vector_get_data(v_zone);
   uint64_t *crs_v = (uint64_t *)duckdb_vector_get_data(v_crs);
   uint64_t *m_dggrs = duckdb_vector_get_validity(v_dggrs);
   uint64_t *m_zone  = duckdb_vector_get_validity(v_zone);
   uint64_t *m_crs   = duckdb_vector_get_validity(v_crs);

   duckdb_vector_ensure_validity_writable(output);
   uint64_t *valid = duckdb_vector_get_validity(output);
   duckdb_list_entry *entries = (duckdb_list_entry *)duckdb_vector_get_data(output);
   duckdb_vector child = duckdb_list_vector_get_child(output);
   duckdb_vector c_x = duckdb_struct_vector_get_child(child, 0);
   duckdb_vector c_y = duckdb_struct_vector_get_child(child, 1);

   idx_t total_verts = 0;

   for(idx_t i = 0; i < count; i++)
   {
      if((m_dggrs && !duckdb_validity_row_is_valid(m_dggrs, i)) ||
         (m_zone  && !duckdb_validity_row_is_valid(m_zone, i)) ||
         (m_crs   && !duckdb_validity_row_is_valid(m_crs, i)))
      {
         duckdb_validity_set_row_invalid(valid, i);
         entries[i].offset = total_verts;
         entries[i].length = 0;
         continue;
      }

      DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
      if(!d)
      {
         duckdb_validity_set_row_invalid(valid, i);
         entries[i].offset = total_verts;
         entries[i].length = 0;
         continue;
      }

      Pointd verts[6];
      int n = DGGRS_getZoneCRSVertices(d, (DGGRSZone)z_v[i], (CRS)crs_v[i], verts);

      entries[i].offset = total_verts;
      entries[i].length = (idx_t)(n > 0 ? n : 0);

      if(n > 0)
      {
         duckdb_list_vector_reserve(output, total_verts + n);
         double *xs = (double *)duckdb_vector_get_data(c_x);
         double *ys = (double *)duckdb_vector_get_data(c_y);
         for(int j = 0; j < n; j++)
         {
            xs[total_verts + j] = verts[j].x;
            ys[total_verts + j] = verts[j].y;
         }
         total_verts += n;
      }
   }
   duckdb_list_vector_set_size(output, total_verts);
}

// ---------------------------------------------------------------------------
// 4. dggal_get_zone_refined_crs_vertices(dggrs VARCHAR, zone_id UBIGINT, crs UBIGINT, edge_refinement INT)
//    -> LIST<STRUCT(x DOUBLE, y DOUBLE)>
// ---------------------------------------------------------------------------
static void FnGetZoneRefinedCRSVertices(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output)
{
   idx_t count = duckdb_data_chunk_get_size(input);
   duckdb_vector v_dggrs = duckdb_data_chunk_get_vector(input, 0);
   duckdb_vector v_zone  = duckdb_data_chunk_get_vector(input, 1);
   duckdb_vector v_crs   = duckdb_data_chunk_get_vector(input, 2);
   duckdb_vector v_ref   = duckdb_data_chunk_get_vector(input, 3);

   duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(v_dggrs);
   uint64_t *z_v   = (uint64_t *)duckdb_vector_get_data(v_zone);
   uint64_t *crs_v = (uint64_t *)duckdb_vector_get_data(v_crs);
   int32_t  *ref_v = (int32_t *)duckdb_vector_get_data(v_ref);
   uint64_t *m_dggrs = duckdb_vector_get_validity(v_dggrs);
   uint64_t *m_zone  = duckdb_vector_get_validity(v_zone);
   uint64_t *m_crs   = duckdb_vector_get_validity(v_crs);
   uint64_t *m_ref   = duckdb_vector_get_validity(v_ref);

   duckdb_vector_ensure_validity_writable(output);
   uint64_t *valid = duckdb_vector_get_validity(output);
   duckdb_list_entry *entries = (duckdb_list_entry *)duckdb_vector_get_data(output);
   duckdb_vector child = duckdb_list_vector_get_child(output);
   duckdb_vector c_x = duckdb_struct_vector_get_child(child, 0);
   duckdb_vector c_y = duckdb_struct_vector_get_child(child, 1);

   idx_t total_verts = 0;

   for(idx_t i = 0; i < count; i++)
   {
      if((m_dggrs && !duckdb_validity_row_is_valid(m_dggrs, i)) ||
         (m_zone  && !duckdb_validity_row_is_valid(m_zone, i)) ||
         (m_crs   && !duckdb_validity_row_is_valid(m_crs, i)) ||
         (m_ref   && !duckdb_validity_row_is_valid(m_ref, i)))
      {
         duckdb_validity_set_row_invalid(valid, i);
         entries[i].offset = total_verts;
         entries[i].length = 0;
         continue;
      }

      DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
      if(!d)
      {
         duckdb_validity_set_row_invalid(valid, i);
         entries[i].offset = total_verts;
         entries[i].length = 0;
         continue;
      }

      Array arr = DGGRS_getZoneRefinedCRSVertices(d, (DGGRSZone)z_v[i], (CRS)crs_v[i], ref_v[i]);
      if(!arr)
      {
         duckdb_validity_set_row_invalid(valid, i);
         entries[i].offset = total_verts;
         entries[i].length = 0;
         continue;
      }

      uint n = Array_get_size(arr);
      const Pointd *pts = (const Pointd *)IPTR(arr, Array)->array;

      entries[i].offset = total_verts;
      entries[i].length = (idx_t)n;

      if(n > 0)
      {
         duckdb_list_vector_reserve(output, total_verts + n);
         double *xs = (double *)duckdb_vector_get_data(c_x);
         double *ys = (double *)duckdb_vector_get_data(c_y);
         for(uint j = 0; j < n; j++)
         {
            xs[total_verts + j] = pts[j].x;
            ys[total_verts + j] = pts[j].y;
         }
         total_verts += n;
      }
      deletei(arr);
   }
   duckdb_list_vector_set_size(output, total_verts);
}


void RegisterDggalGeomFunctions(duckdb_connection connection) {
	duckdb_logical_type t_str = duckdb_create_logical_type(DUCKDB_TYPE_VARCHAR);
	duckdb_logical_type t_u64 = duckdb_create_logical_type(DUCKDB_TYPE_UBIGINT);
	duckdb_logical_type t_u32 = duckdb_create_logical_type(DUCKDB_TYPE_UINTEGER);
	duckdb_logical_type t_int = duckdb_create_logical_type(DUCKDB_TYPE_INTEGER);
	duckdb_logical_type t_dbl = duckdb_create_logical_type(DUCKDB_TYPE_DOUBLE);

	duckdb_logical_type st_geopt = duckdb_create_struct_type((duckdb_logical_type[]){t_dbl, t_dbl}, (const char *[]){"lat", "lon"}, 2);
	duckdb_logical_type st_ptd = duckdb_create_struct_type((duckdb_logical_type[]){t_dbl, t_dbl}, (const char *[]){"x", "y"}, 2);
	duckdb_logical_type st_ext = duckdb_create_struct_type((duckdb_logical_type[]){t_dbl, t_dbl, t_dbl, t_dbl}, (const char *[]){"min_lat", "min_lon", "max_lat", "max_lon"}, 4);

	dggal_reg_fn(connection, "dggal_crs", (duckdb_logical_type[]){t_int, t_u32, t_int}, 3, t_u64, FnCRS);
	dggal_reg_fn(connection, "dggal_get_zone_wgs84_centroid", (duckdb_logical_type[]){t_str, t_u64}, 2, st_geopt, FnGetZoneWGS84Centroid);
	dggal_reg_fn(connection, "dggal_get_zone_crs_centroid", (duckdb_logical_type[]){t_str, t_u64, t_u64}, 3, st_ptd, FnGetZoneCRSCentroid);
	dggal_reg_fn(connection, "dggal_get_zone_wgs84_extent", (duckdb_logical_type[]){t_str, t_u64}, 2, st_ext, FnGetZoneWGS84Extent);
	dggal_reg_fn(connection, "dggal_get_zone_wgs84_wkt", (duckdb_logical_type[]){t_str, t_u64, t_int}, 3, t_str, FnGetZoneWGS84WKT);

	dggal_reg_fn(connection, "dggal_get_refinement_ratio", (duckdb_logical_type[]){t_str}, 1, t_int, FnGetRefinementRatio);
	dggal_reg_fn(connection, "dggal_get_max_dggrs_zone_level", (duckdb_logical_type[]){t_str}, 1, t_int, FnGetMaxDGGRSZoneLevel);
	dggal_reg_fn(connection, "dggal_get_64k_depth", (duckdb_logical_type[]){t_str}, 1, t_int, FnGet64KDepth);
	dggal_reg_fn(connection, "dggal_get_max_depth", (duckdb_logical_type[]){t_str}, 1, t_int, FnGetMaxDepth);
	dggal_reg_fn(connection, "dggal_get_ref_zone_area", (duckdb_logical_type[]){t_str, t_int}, 2, t_dbl, FnGetRefZoneArea);
	dggal_reg_fn(connection, "dggal_get_level_from_ref_zone_area", (duckdb_logical_type[]){t_str, t_dbl}, 2, t_int, FnGetLevelFromRefZoneArea);
	dggal_reg_fn(connection, "dggal_get_meters_per_sub_zone_from_level", (duckdb_logical_type[]){t_str, t_int, t_int}, 3, t_dbl, FnGetMetersPerSubZoneFromLevel);
	dggal_reg_fn(connection, "dggal_get_level_from_meters_per_sub_zone", (duckdb_logical_type[]){t_str, t_dbl, t_int}, 3, t_int, FnGetLevelFromMetersPerSubZone);

   duckdb_logical_type t_ll_list = duckdb_create_list_type(st_geopt);
   duckdb_logical_type t_xy_list = duckdb_create_list_type(st_ptd);

   dggal_reg_fn(connection, "dggal_get_zone_wgs84_vertices",
      (duckdb_logical_type[]){t_str, t_u64}, 2, t_ll_list, FnGetZoneWGS84Vertices);
   dggal_reg_fn(connection, "dggal_get_zone_wgs84_refined_vertices",
      (duckdb_logical_type[]){t_str, t_u64, t_int}, 3, t_ll_list, FnGetZoneWGS84RefinedVertices);
   dggal_reg_fn(connection, "dggal_get_zone_crs_vertices",
      (duckdb_logical_type[]){t_str, t_u64, t_u64}, 3, t_xy_list, FnGetZoneCRSVertices);
   dggal_reg_fn(connection, "dggal_get_zone_refined_crs_vertices",
      (duckdb_logical_type[]){t_str, t_u64, t_u64, t_int}, 4, t_xy_list, FnGetZoneRefinedCRSVertices);

   duckdb_destroy_logical_type(&t_ll_list);
   duckdb_destroy_logical_type(&t_xy_list);

   dggal_reg_fn(connection, "dggal_get_scale_denominator_from_level",
      (duckdb_logical_type[]){t_str, t_int, t_int, t_dbl}, 4, t_dbl, FnGetScaleDenominatorFromLevel);
   dggal_reg_fn(connection, "dggal_get_level_from_scale_denominator",
      (duckdb_logical_type[]){t_str, t_dbl, t_int, t_dbl}, 4, t_int, FnGetLevelFromScaleDenominator);

	duckdb_destroy_logical_type(&st_geopt);
	duckdb_destroy_logical_type(&st_ptd);
	duckdb_destroy_logical_type(&st_ext);
	duckdb_destroy_logical_type(&t_str);
	duckdb_destroy_logical_type(&t_u64);
	duckdb_destroy_logical_type(&t_u32);
	duckdb_destroy_logical_type(&t_int);
	duckdb_destroy_logical_type(&t_dbl);
}
