#include <dggal.h>
#include "dggsStore.h"
#include "duckdb_extension.h"

DUCKDB_EXTENSION_EXTERN

extern Application g_app;
Module g_mDGGSStore = null;

idx_t get_num_cpus(void);

C(Class) * class_Array_FieldValue = null;
C(Class) * class_Map_String_Array_FieldValue = null;
C(Class) * class_Map_DGGRSZone_FieldValue = null;
C(Class) * class_Array_byte = null;
C(Class) * class_Array_double = null;
C(Class) * class_Array_uint64 = null;
C(Class) * class_HashMap_uint64_uint = null;

bool dggal_common_init(duckdb_connection connection);
void RegisterDggalStoreFunctions(duckdb_connection connection);

#include <pthread.h>

#define MAX_DGGAL_CON_POOL 64
static duckdb_connection g_con_pool[MAX_DGGAL_CON_POOL];
static int g_con_pool_avail = 0;
static int g_con_pool_total = 0;
static pthread_mutex_t g_con_pool_lock = PTHREAD_MUTEX_INITIALIZER;

void dggal_init_con_pool(duckdb_database db, int count)
{
   pthread_mutex_lock(&g_con_pool_lock);
   if (count > MAX_DGGAL_CON_POOL) count = MAX_DGGAL_CON_POOL;
   for (int i = 0; i < count; i++)
   {
      if (duckdb_connect(db, &g_con_pool[g_con_pool_avail]) == DuckDBSuccess)
      {
         g_con_pool_avail++;
         g_con_pool_total++;
      }
      else
         break;
   }
   pthread_mutex_unlock(&g_con_pool_lock);
}

int dggal_con_pool_capacity(void)
{
   pthread_mutex_lock(&g_con_pool_lock);
   int cap = g_con_pool_total;
   pthread_mutex_unlock(&g_con_pool_lock);
   return cap;
}

duckdb_connection dggal_acquire_con(void)
{
   duckdb_connection con = NULL;
   pthread_mutex_lock(&g_con_pool_lock);
   if (g_con_pool_avail > 0)
      con = g_con_pool[--g_con_pool_avail];
   pthread_mutex_unlock(&g_con_pool_lock);
   return con;
}

void dggal_release_con(duckdb_connection con)
{
   if (!con) return;
   pthread_mutex_lock(&g_con_pool_lock);
   if (g_con_pool_avail < MAX_DGGAL_CON_POOL)
      g_con_pool[g_con_pool_avail++] = con;
   else
      duckdb_disconnect(&con);
   pthread_mutex_unlock(&g_con_pool_lock);
}


DUCKDB_EXTENSION_ENTRYPOINT(duckdb_connection connection, duckdb_extension_info info, struct duckdb_extension_access *access) {
   if (access && access->get_database)
   {
      duckdb_database *db_ptr = access->get_database(info);
      if (db_ptr && *db_ptr)
      {
         int n_cons = (int)get_num_cpus() + 2;
         if (n_cons < 4) n_cons = 4;
         dggal_init_con_pool(*db_ptr, n_cons);
      }
   }
   if (!dggal_common_init(connection)) return false;
   if (!g_mDGGSStore) {
      g_mDGGSStore = dggsStore_init(g_app);
   }
	if (!g_mDGGSStore) return false;

	class_Array_FieldValue = eC_findClass(g_mDGGSStore, "Array<FieldValue>");
   class_Array_byte = eC_findClass(g_mDGGSStore, "Array<byte>");
   class_Array_double = eC_findClass(g_mDGGSStore, "Array<double>");
   class_Array_uint64 = eC_findClass(g_mDGGSStore, "Array<uint64>");
	class_Map_String_Array_FieldValue = eC_findClass(g_mDGGSStore, "Map<String, Array<FieldValue>>");
	class_Map_DGGRSZone_FieldValue = eC_findClass(g_mDGGSStore, "Map<DGGRSZone, FieldValue>");
   class_HashMap_uint64_uint = eC_findClass(g_mDGGSStore, "HashMap<uint64, uint>");

	RegisterDggalStoreFunctions(connection);

	return true;
}
