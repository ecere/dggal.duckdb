#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define HINSTANCE HINSTANCE_
#include <windows.h>
#undef HINSTANCE
#else
#include <unistd.h>
#endif

#include <dggal.h>
#include <string.h>
#include "duckdb_extension.h"

DUCKDB_EXTENSION_EXTERN

Application g_app = null;
Module g_mDGGAL = null;

#ifdef _WIN32
idx_t get_num_cpus(void) { SYSTEM_INFO si; GetSystemInfo(&si); return si.dwNumberOfProcessors > 0 ? si.dwNumberOfProcessors : 1; }
#else
idx_t get_num_cpus(void) { long n = sysconf(_SC_NPROCESSORS_ONLN); return n > 0 ? (idx_t)n : 1; }
#endif

void RegisterDggalFunctions(duckdb_connection connection);
void RegisterDggalHierarchyFunctions(duckdb_connection connection);
void RegisterDggalListFunctions(duckdb_connection connection);
void RegisterDggalGeomFunctions(duckdb_connection connection);
void RegisterDggalPatchTemplateFunction(duckdb_connection connection);

#define MAX_CACHED_DGGRS 32
static struct {
	char name[64];
	DGGRS instance;
} g_dggrs_cache[MAX_CACHED_DGGRS];
static int g_dggrs_count = 0;

DGGRS dggal_get_cached_dggrs(const char *name, idx_t len) {
	if (len == 0 || len >= 64) return null;
	for (int i = 0; i < g_dggrs_count; i++) {
		if (strncmp(g_dggrs_cache[i].name, name, len) == 0 && g_dggrs_cache[i].name[len] == '\0') {
			return g_dggrs_cache[i].instance;
		}
	}
	char buf[64];
	memcpy(buf, name, len);
	buf[len] = '\0';
	Class *cls = eC_findClass(g_mDGGAL, buf);
	if (!cls) return null;
	DGGRS inst = Instance_new(cls);
	if (inst && g_dggrs_count < MAX_CACHED_DGGRS) {
		memcpy(g_dggrs_cache[g_dggrs_count].name, buf, len + 1);
		g_dggrs_cache[g_dggrs_count].instance = inst;
		g_dggrs_count++;
	}
	return inst;
}

void dggal_reg_fn(duckdb_connection con, const char *name, duckdb_logical_type *params, idx_t n_params, duckdb_logical_type ret, duckdb_scalar_function_t cb) {
	duckdb_scalar_function fn = duckdb_create_scalar_function();
	duckdb_scalar_function_set_name(fn, name);
	for (idx_t i = 0; i < n_params; i++) {
		duckdb_scalar_function_add_parameter(fn, params[i]);
	}
	duckdb_scalar_function_set_return_type(fn, ret);
	duckdb_scalar_function_set_function(fn, cb);
	duckdb_register_scalar_function(con, fn);
	duckdb_destroy_scalar_function(&fn);
}

bool dggal_common_init(duckdb_connection connection) {
	if (!g_app) {
      // eC_setPoolingDisabled(true);
		g_app = ecrt_init(null, true, false, 0, null);
		g_mDGGAL = dggal_init(g_app);
	}
	if (!g_mDGGAL) return false;

	RegisterDggalFunctions(connection);
	RegisterDggalHierarchyFunctions(connection);
	RegisterDggalListFunctions(connection);
	RegisterDggalGeomFunctions(connection);
   RegisterDggalPatchTemplateFunction(connection);
	return true;
}
