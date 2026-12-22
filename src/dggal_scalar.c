#include <dggal.h>
#include <string.h>
#include "duckdb_extension.h"

DUCKDB_EXTENSION_EXTERN

DGGRS dggal_get_cached_dggrs(const char *name, idx_t len);

void dggal_reg_fn(duckdb_connection con, const char *name, duckdb_logical_type *params, idx_t n_params, duckdb_logical_type ret, duckdb_scalar_function_t cb);

static void FnGetZoneFromTextID(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) {
	idx_t count = duckdb_data_chunk_get_size(input);
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));
	duckdb_string_t *text_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1));
	uint64_t *out = (uint64_t *)duckdb_vector_get_data(output);
	duckdb_vector_ensure_validity_writable(output);
	uint64_t *valid = duckdb_vector_get_validity(output);

	for (idx_t i = 0; i < count; i++) {
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
		if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; }
		uint32_t tlen = duckdb_string_t_length(text_v[i]);
		char tbuf[256];
		if (tlen >= sizeof(tbuf)) { duckdb_validity_set_row_invalid(valid, i); continue; }
		memcpy(tbuf, duckdb_string_t_data(&text_v[i]), tlen);
		tbuf[tlen] = '\0';
		DGGRSZone z = DGGRS_getZoneFromTextID(d, tbuf);
		if (z == nullZone) duckdb_validity_set_row_invalid(valid, i);
		else out[i] = (uint64_t)z;
	}
}

static void FnGetZoneTextID(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) {
	idx_t count = duckdb_data_chunk_get_size(input);
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));
	uint64_t *zone_v = (uint64_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1));
	duckdb_vector_ensure_validity_writable(output);
	uint64_t *valid = duckdb_vector_get_validity(output);

	for (idx_t i = 0; i < count; i++) {
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
		if (!d || (DGGRSZone)zone_v[i] == nullZone) { duckdb_validity_set_row_invalid(valid, i); continue; }
		char buf[256];
		DGGRS_getZoneTextID(d, (DGGRSZone)zone_v[i], buf);
		duckdb_vector_assign_string_element(output, i, buf);
	}
}

static void FnGetZoneFromWGS84Point(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) {
	idx_t count = duckdb_data_chunk_get_size(input);
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));
	int32_t *lvl_v = (int32_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1));
	double *lat_v = (double *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 2));
	double *lon_v = (double *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 3));
	uint64_t *out = (uint64_t *)duckdb_vector_get_data(output);
	duckdb_vector_ensure_validity_writable(output);
	uint64_t *valid = duckdb_vector_get_validity(output);

	for (idx_t i = 0; i < count; i++) {
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
		if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; }
		GeoPoint pt = { Degrees(lat_v[i]), Degrees(lon_v[i]) };
		DGGRSZone z = DGGRS_getZoneFromWGS84Centroid(d, lvl_v[i], &pt);
		if (z == nullZone) duckdb_validity_set_row_invalid(valid, i);
		else out[i] = (uint64_t)z;
	}
}

static void FnGetZoneFromCRSPoint(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) {
	idx_t count = duckdb_data_chunk_get_size(input);
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));
	int32_t *lvl_v = (int32_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1));
	uint64_t *crs_v = (uint64_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 2));
	double *x_v = (double *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 3));
	double *y_v = (double *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 4));
	uint64_t *out = (uint64_t *)duckdb_vector_get_data(output);
	duckdb_vector_ensure_validity_writable(output);
	uint64_t *valid = duckdb_vector_get_validity(output);

	for (idx_t i = 0; i < count; i++) {
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
		if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; }
		Pointd pt = { x_v[i], y_v[i] };
		DGGRSZone z = DGGRS_getZoneFromCRSCentroid(d, lvl_v[i], (CRS)crs_v[i], &pt);
		if (z == nullZone) duckdb_validity_set_row_invalid(valid, i);
		else out[i] = (uint64_t)z;
	}
}

static void FnGetZoneLevel(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) {
	idx_t count = duckdb_data_chunk_get_size(input);
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));
	uint64_t *zone_v = (uint64_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1));
	int32_t *out = (int32_t *)duckdb_vector_get_data(output);
	duckdb_vector_ensure_validity_writable(output);
	uint64_t *valid = duckdb_vector_get_validity(output);

	for (idx_t i = 0; i < count; i++) {
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
		if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; }
		out[i] = DGGRS_getZoneLevel(d, (DGGRSZone)zone_v[i]);
	}
}

static void FnCountZoneEdges(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) {
	idx_t count = duckdb_data_chunk_get_size(input);
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));
	uint64_t *zone_v = (uint64_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1));
	int32_t *out = (int32_t *)duckdb_vector_get_data(output);
	duckdb_vector_ensure_validity_writable(output);
	uint64_t *valid = duckdb_vector_get_validity(output);

	for (idx_t i = 0; i < count; i++) {
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
		if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; }
		out[i] = DGGRS_countZoneEdges(d, (DGGRSZone)zone_v[i]);
	}
}

static void FnGetZoneArea(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) {
	idx_t count = duckdb_data_chunk_get_size(input);
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));
	uint64_t *zone_v = (uint64_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1));
	double *out = (double *)duckdb_vector_get_data(output);
	duckdb_vector_ensure_validity_writable(output);
	uint64_t *valid = duckdb_vector_get_validity(output);

	for (idx_t i = 0; i < count; i++) {
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
		if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; }
		out[i] = DGGRS_getZoneArea(d, (DGGRSZone)zone_v[i]);
	}
}

static void FnIsZoneCentroidChild(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) {
	idx_t count = duckdb_data_chunk_get_size(input);
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));
	uint64_t *zone_v = (uint64_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1));
	uint8_t *out = (uint8_t *)duckdb_vector_get_data(output);
	duckdb_vector_ensure_validity_writable(output);
	uint64_t *valid = duckdb_vector_get_validity(output);

	for (idx_t i = 0; i < count; i++) {
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
		if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; }
		out[i] = DGGRS_isZoneCentroidChild(d, (DGGRSZone)zone_v[i]) ? 1 : 0;
	}
}

static void FnCountSubZones(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) {
	idx_t count = duckdb_data_chunk_get_size(input);
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));
	uint64_t *zone_v = (uint64_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1));
	int32_t *depth_v = (int32_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 2));
	uint64_t *out = (uint64_t *)duckdb_vector_get_data(output);
	duckdb_vector_ensure_validity_writable(output);
	uint64_t *valid = duckdb_vector_get_validity(output);

	for (idx_t i = 0; i < count; i++) {
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
		if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; }
		out[i] = (uint64_t)DGGRS_countSubZones(d, (DGGRSZone)zone_v[i], depth_v[i]);
	}
}

static void FnCountZones(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) {
	idx_t count = duckdb_data_chunk_get_size(input);
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));
	int32_t *lvl_v = (int32_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1));
	uint64_t *out = (uint64_t *)duckdb_vector_get_data(output);
	duckdb_vector_ensure_validity_writable(output);
	uint64_t *valid = duckdb_vector_get_validity(output);

	for (idx_t i = 0; i < count; i++) {
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
		if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; }
		out[i] = (uint64_t)DGGRS_countZones(d, lvl_v[i]);
	}
}

void RegisterDggalFunctions(duckdb_connection connection) {
	duckdb_logical_type t_str = duckdb_create_logical_type(DUCKDB_TYPE_VARCHAR);
	duckdb_logical_type t_int = duckdb_create_logical_type(DUCKDB_TYPE_INTEGER);
	duckdb_logical_type t_dbl = duckdb_create_logical_type(DUCKDB_TYPE_DOUBLE);
	duckdb_logical_type t_u64 = duckdb_create_logical_type(DUCKDB_TYPE_UBIGINT);
	duckdb_logical_type t_bool = duckdb_create_logical_type(DUCKDB_TYPE_BOOLEAN);

	duckdb_logical_type p_str_str[] = {t_str, t_str};
	duckdb_logical_type p_str_u64[] = {t_str, t_u64};
	duckdb_logical_type p_str_int_dbl_dbl[] = {t_str, t_int, t_dbl, t_dbl};
	duckdb_logical_type p_str_int_u64_dbl_dbl[] = {t_str, t_int, t_u64, t_dbl, t_dbl};
	duckdb_logical_type p_str_u64_int[] = {t_str, t_u64, t_int};
	duckdb_logical_type p_str_int[] = {t_str, t_int};

	dggal_reg_fn(connection, "dggal_get_zone_from_text_id", p_str_str, 2, t_u64, FnGetZoneFromTextID);
	dggal_reg_fn(connection, "dggal_get_zone_text_id", p_str_u64, 2, t_str, FnGetZoneTextID);
	dggal_reg_fn(connection, "dggal_get_zone_from_wgs84_point", p_str_int_dbl_dbl, 4, t_u64, FnGetZoneFromWGS84Point);
	dggal_reg_fn(connection, "dggal_get_zone_from_crs_point", p_str_int_u64_dbl_dbl, 5, t_u64, FnGetZoneFromCRSPoint);
	dggal_reg_fn(connection, "dggal_get_zone_level", p_str_u64, 2, t_int, FnGetZoneLevel);
	dggal_reg_fn(connection, "dggal_count_zone_edges", p_str_u64, 2, t_int, FnCountZoneEdges);
	dggal_reg_fn(connection, "dggal_get_zone_area", p_str_u64, 2, t_dbl, FnGetZoneArea);
	dggal_reg_fn(connection, "dggal_is_zone_centroid_child", p_str_u64, 2, t_bool, FnIsZoneCentroidChild);
	dggal_reg_fn(connection, "dggal_count_sub_zones", p_str_u64_int, 3, t_u64, FnCountSubZones);
	dggal_reg_fn(connection, "dggal_count_zones", p_str_int, 2, t_u64, FnCountZones);

	duckdb_destroy_logical_type(&t_str);
	duckdb_destroy_logical_type(&t_int);
	duckdb_destroy_logical_type(&t_dbl);
	duckdb_destroy_logical_type(&t_u64);
	duckdb_destroy_logical_type(&t_bool);
}
