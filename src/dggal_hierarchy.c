#include <dggal.h>
#include <string.h>
#include "duckdb_extension.h"

DUCKDB_EXTENSION_EXTERN

DGGRS dggal_get_cached_dggrs(const char *name, idx_t len);

void dggal_reg_fn(duckdb_connection con, const char *name, duckdb_logical_type *params, idx_t n_params, duckdb_logical_type ret, duckdb_scalar_function_t cb);

#define ZONE_TO_ZONE_FN(fn_name, dggal_call) \
static void fn_name(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) { \
	idx_t count = duckdb_data_chunk_get_size(input); \
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0)); \
	uint64_t *z_v = (uint64_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1)); \
	uint64_t *out = (uint64_t *)duckdb_vector_get_data(output); \
	duckdb_vector_ensure_validity_writable(output); \
	uint64_t *valid = duckdb_vector_get_validity(output); \
	for (idx_t i = 0; i < count; i++) { \
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i])); \
		if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; } \
		DGGRSZone r = dggal_call(d, (DGGRSZone)z_v[i]); \
		if (r == nullZone) duckdb_validity_set_row_invalid(valid, i); \
		else out[i] = (uint64_t)r; \
	} \
}

ZONE_TO_ZONE_FN(FnGetZoneCentroidParent, DGGRS_getZoneCentroidParent)
ZONE_TO_ZONE_FN(FnGetZoneCentroidChild, DGGRS_getZoneCentroidChild)

static void FnGetFirstSubZone(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) {
	idx_t count = duckdb_data_chunk_get_size(input);
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));
	uint64_t *z_v = (uint64_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1));
	int32_t *depth_v = (int32_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 2));
	uint64_t *out = (uint64_t *)duckdb_vector_get_data(output);
	duckdb_vector_ensure_validity_writable(output);
	uint64_t *valid = duckdb_vector_get_validity(output);
	for (idx_t i = 0; i < count; i++) {
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
		if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; }
		DGGRSZone r = DGGRS_getFirstSubZone(d, (DGGRSZone)z_v[i], depth_v[i]);
		if (r == nullZone) duckdb_validity_set_row_invalid(valid, i);
		else out[i] = (uint64_t)r;
	}
}

static void FnGetSubZoneAtIndex(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) {
	idx_t count = duckdb_data_chunk_get_size(input);
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));
	uint64_t *z_v = (uint64_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1));
	int32_t *depth_v = (int32_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 2));
	int64_t *idx_v = (int64_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 3));
	uint64_t *out = (uint64_t *)duckdb_vector_get_data(output);
	duckdb_vector_ensure_validity_writable(output);
	uint64_t *valid = duckdb_vector_get_validity(output);
	for (idx_t i = 0; i < count; i++) {
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
		if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; }
		DGGRSZone r = DGGRS_getSubZoneAtIndex(d, (DGGRSZone)z_v[i], depth_v[i], idx_v[i]);
		if (r == nullZone) duckdb_validity_set_row_invalid(valid, i);
		else out[i] = (uint64_t)r;
	}
}

static void FnGetSubZoneIndex(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) {
	idx_t count = duckdb_data_chunk_get_size(input);
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));
	uint64_t *p_v = (uint64_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1));
	uint64_t *s_v = (uint64_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 2));
	int64_t *out = (int64_t *)duckdb_vector_get_data(output);
	duckdb_vector_ensure_validity_writable(output);
	uint64_t *valid = duckdb_vector_get_validity(output);
	for (idx_t i = 0; i < count; i++) {
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i]));
		if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; }
		out[i] = DGGRS_getSubZoneIndex(d, (DGGRSZone)p_v[i], (DGGRSZone)s_v[i]);
	}
}

#define REL_BOOL_FN(fn_name, dggal_call) \
static void fn_name(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) { \
	idx_t count = duckdb_data_chunk_get_size(input); \
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0)); \
	uint64_t *a_v = (uint64_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1)); \
	uint64_t *b_v = (uint64_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 2)); \
	uint8_t *out = (uint8_t *)duckdb_vector_get_data(output); \
	duckdb_vector_ensure_validity_writable(output); \
	uint64_t *valid = duckdb_vector_get_validity(output); \
	for (idx_t i = 0; i < count; i++) { \
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i])); \
		if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; } \
		out[i] = dggal_call(d, (DGGRSZone)a_v[i], (DGGRSZone)b_v[i]) ? 1 : 0; \
	} \
}

REL_BOOL_FN(FnAreZonesNeighbors, DGGRS_areZonesNeighbors)
REL_BOOL_FN(FnAreZonesSiblings, DGGRS_areZonesSiblings)
REL_BOOL_FN(FnDoZonesOverlap, DGGRS_doZonesOverlap)
REL_BOOL_FN(FnDoesZoneContain, DGGRS_doesZoneContain)
REL_BOOL_FN(FnIsZoneContainedIn, DGGRS_isZoneContainedIn)
REL_BOOL_FN(FnIsZoneImmediateChildOf, DGGRS_isZoneImmediateChildOf)
REL_BOOL_FN(FnIsZoneImmediateParentOf, DGGRS_isZoneImmediateParentOf)
REL_BOOL_FN(FnZoneHasSubZone, DGGRS_zoneHasSubZone)

#define REL_DEPTH_BOOL_FN(fn_name, dggal_call) \
static void fn_name(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output) { \
	idx_t count = duckdb_data_chunk_get_size(input); \
	duckdb_string_t *dggrs_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0)); \
	uint64_t *a_v = (uint64_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 1)); \
	uint64_t *b_v = (uint64_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 2)); \
	int32_t *md_v = (int32_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 3)); \
	uint8_t *out = (uint8_t *)duckdb_vector_get_data(output); \
	duckdb_vector_ensure_validity_writable(output); \
	uint64_t *valid = duckdb_vector_get_validity(output); \
	for (idx_t i = 0; i < count; i++) { \
		DGGRS d = dggal_get_cached_dggrs(duckdb_string_t_data(&dggrs_v[i]), duckdb_string_t_length(dggrs_v[i])); \
		if (!d) { duckdb_validity_set_row_invalid(valid, i); continue; } \
		out[i] = dggal_call(d, (DGGRSZone)a_v[i], (DGGRSZone)b_v[i], md_v[i]) ? 1 : 0; \
	} \
}

REL_DEPTH_BOOL_FN(FnIsZoneAncestorOf, DGGRS_isZoneAncestorOf)
REL_DEPTH_BOOL_FN(FnIsZoneDescendantOf, DGGRS_isZoneDescendantOf)

void RegisterDggalHierarchyFunctions(duckdb_connection connection) {
	duckdb_logical_type t_str = duckdb_create_logical_type(DUCKDB_TYPE_VARCHAR);
	duckdb_logical_type t_u64 = duckdb_create_logical_type(DUCKDB_TYPE_UBIGINT);
	duckdb_logical_type t_i64 = duckdb_create_logical_type(DUCKDB_TYPE_BIGINT);
	duckdb_logical_type t_int = duckdb_create_logical_type(DUCKDB_TYPE_INTEGER);
	duckdb_logical_type t_bool = duckdb_create_logical_type(DUCKDB_TYPE_BOOLEAN);

	duckdb_logical_type p_su[] = {t_str, t_u64};
	duckdb_logical_type p_sui[] = {t_str, t_u64, t_int};
	duckdb_logical_type p_suil[] = {t_str, t_u64, t_int, t_i64};
	duckdb_logical_type p_suu[] = {t_str, t_u64, t_u64};
	duckdb_logical_type p_suui[] = {t_str, t_u64, t_u64, t_int};

	dggal_reg_fn(connection, "dggal_get_zone_centroid_parent", p_su, 2, t_u64, FnGetZoneCentroidParent);
	dggal_reg_fn(connection, "dggal_get_zone_centroid_child", p_su, 2, t_u64, FnGetZoneCentroidChild);
	dggal_reg_fn(connection, "dggal_get_first_sub_zone", p_sui, 3, t_u64, FnGetFirstSubZone);
	dggal_reg_fn(connection, "dggal_get_sub_zone_at_index", p_suil, 4, t_u64, FnGetSubZoneAtIndex);
	dggal_reg_fn(connection, "dggal_get_sub_zone_index", p_suu, 3, t_i64, FnGetSubZoneIndex);

	dggal_reg_fn(connection, "dggal_are_zones_neighbors", p_suu, 3, t_bool, FnAreZonesNeighbors);
	dggal_reg_fn(connection, "dggal_are_zones_siblings", p_suu, 3, t_bool, FnAreZonesSiblings);
	dggal_reg_fn(connection, "dggal_do_zones_overlap", p_suu, 3, t_bool, FnDoZonesOverlap);
	dggal_reg_fn(connection, "dggal_does_zone_contain", p_suu, 3, t_bool, FnDoesZoneContain);
	dggal_reg_fn(connection, "dggal_is_zone_contained_in", p_suu, 3, t_bool, FnIsZoneContainedIn);
	dggal_reg_fn(connection, "dggal_is_zone_immediate_child_of", p_suu, 3, t_bool, FnIsZoneImmediateChildOf);
	dggal_reg_fn(connection, "dggal_is_zone_immediate_parent_of", p_suu, 3, t_bool, FnIsZoneImmediateParentOf);
	dggal_reg_fn(connection, "dggal_zone_has_sub_zone", p_suu, 3, t_bool, FnZoneHasSubZone);
	dggal_reg_fn(connection, "dggal_is_zone_ancestor_of", p_suui, 4, t_bool, FnIsZoneAncestorOf);
	dggal_reg_fn(connection, "dggal_is_zone_descendant_of", p_suui, 4, t_bool, FnIsZoneDescendantOf);

	duckdb_destroy_logical_type(&t_str);
	duckdb_destroy_logical_type(&t_u64);
	duckdb_destroy_logical_type(&t_i64);
	duckdb_destroy_logical_type(&t_int);
	duckdb_destroy_logical_type(&t_bool);
}
