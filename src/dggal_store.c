#include <dggal.h>
#include "dggsStore.h"
#include "duckdb_extension.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdatomic.h>
#include <ctype.h>

DUCKDB_EXTENSION_EXTERN

extern Module g_mDGGSStore;

extern C(Class) * class_Array_FieldValue;
extern C(Class) * class_Map_String_Array_FieldValue;
extern C(Class) * class_Map_DGGRSZone_FieldValue;
extern C(Class) * class_Array_byte;
extern C(Class) * class_Array_double;
extern C(Class) * class_Array_uint64;
extern C(Class) * class_HashMap_uint64_uint;

idx_t get_num_cpus(void);

void dggal_reg_fn(duckdb_connection con, const char *name, duckdb_logical_type *params, idx_t n_params, duckdb_logical_type ret, duckdb_scalar_function_t cb);

#define MAX_CACHED_STORES 32
typedef struct
{
   char alias[256];
   char root_path[512];
   char col_name[256];
   DGGSDataStore store;
} CachedStoreEntry;

static CachedStoreEntry g_store_cache[MAX_CACHED_STORES];
static int g_store_cache_count = 0;

static CachedStoreEntry *get_cached_entry_n(const char *alias_ptr, uint32_t alias_len)
{
   int i;
   if (!alias_ptr || alias_len == 0 || alias_len >= sizeof(g_store_cache[0].alias))
      return null;
   for (i = 0; i < g_store_cache_count; i++)
   {
      if (strlen(g_store_cache[i].alias) == alias_len &&
          strncmp(g_store_cache[i].alias, alias_ptr, alias_len) == 0)
         return &g_store_cache[i];
   }
   return null;
}

static CachedStoreEntry *get_cached_entry(const char *alias)
{
   return alias ? get_cached_entry_n(alias, (uint32_t)strlen(alias)) : null;
}

static int get_store_depth(struct CM(DGGSDataStore) *s)
{
   if (!s) return 0;
   if (s->depth > 0) return s->depth;
   if (s->config && IPTR(s->config, DGGSStoreConfig)->depth > 0)
      return IPTR(s->config, DGGSStoreConfig)->depth;
   return 0;
}

static int get_store_max_level(struct CM(DGGSDataStore) *s)
{
   if (!s) return 0;
   if (s->maxRefinementLevel > 0) return s->maxRefinementLevel;
   if (s->config && IPTR(s->config, DGGSStoreConfig)->maxRefinementLevel > 0)
      return IPTR(s->config, DGGSStoreConfig)->maxRefinementLevel;
   return 0;
}

static const char *get_store_dggrs_name(struct CM(DGGSDataStore) *s)
{
   if (!s) return "";
   if (s->dggrs) return s->dggrs->_class->name;
   if (s->config && IPTR(s->config, DGGSStoreConfig)->dggrs)
      return IPTR(s->config, DGGSStoreConfig)->dggrs;
   return "";
}

static FieldValue *map_lookup_fv(Map m, const char *key)
{
   if (!m) return null;
   IteratorPointer *it = Container_getAtPosition(m, TAp((void *)key), false, null);
   if (!it) return null;
   return pTA(FieldValue, Container_getData(m, it));
}

static char *dup_duck_str(duckdb_string_t *s)
{
   uint32_t len = duckdb_string_t_length(*s);
   const char *ptr = duckdb_string_t_data(s);
   char *out = (char *)malloc(len + 1);
   if (len > 0) memcpy(out, ptr, len);
   out[len] = '\0';
   return out;
}

/* dggal_store_init(alias, data_root, collection, dggrs, depth, max_refinement_level, group_size, title, description) */
static void FnStoreInit(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output)
{
   idx_t count = duckdb_data_chunk_get_size(input);
   duckdb_vector vAlias = duckdb_data_chunk_get_vector(input, 0);
   duckdb_vector vRoot  = duckdb_data_chunk_get_vector(input, 1);
   duckdb_vector vCol   = duckdb_data_chunk_get_vector(input, 2);
   duckdb_vector vDggrs = duckdb_data_chunk_get_vector(input, 3);
   duckdb_vector vDepth = duckdb_data_chunk_get_vector(input, 4);
   duckdb_vector vMaxL  = duckdb_data_chunk_get_vector(input, 5);
   duckdb_vector vGrp   = duckdb_data_chunk_get_vector(input, 6);
   duckdb_vector vTitle = duckdb_data_chunk_get_vector(input, 7);
   duckdb_vector vDesc  = duckdb_data_chunk_get_vector(input, 8);

   duckdb_string_t *dAlias = (duckdb_string_t *)duckdb_vector_get_data(vAlias);
   duckdb_string_t *dRoot  = (duckdb_string_t *)duckdb_vector_get_data(vRoot);
   duckdb_string_t *dCol   = (duckdb_string_t *)duckdb_vector_get_data(vCol);
   duckdb_string_t *dDggrs = (duckdb_string_t *)duckdb_vector_get_data(vDggrs);
   int32_t *dDepth         = (int32_t *)duckdb_vector_get_data(vDepth);
   int32_t *dMaxL          = (int32_t *)duckdb_vector_get_data(vMaxL);
   int32_t *dGrp           = (int32_t *)duckdb_vector_get_data(vGrp);
   duckdb_string_t *dTitle = (duckdb_string_t *)duckdb_vector_get_data(vTitle);
   duckdb_string_t *dDesc  = (duckdb_string_t *)duckdb_vector_get_data(vDesc);

   uint64_t *valAlias = duckdb_vector_get_validity(vAlias);
   uint64_t *valRoot  = duckdb_vector_get_validity(vRoot);
   uint64_t *valCol   = duckdb_vector_get_validity(vCol);
   uint64_t *valDggrs = duckdb_vector_get_validity(vDggrs);
   uint64_t *valDepth = duckdb_vector_get_validity(vDepth);
   uint64_t *valMaxL  = duckdb_vector_get_validity(vMaxL);
   uint64_t *valGrp   = duckdb_vector_get_validity(vGrp);
   uint64_t *valTitle = duckdb_vector_get_validity(vTitle);
   uint64_t *valDesc  = duckdb_vector_get_validity(vDesc);

   bool *out = (bool *)duckdb_vector_get_data(output);
   idx_t i;

   for (i = 0; i < count; i++)
   {
      char *alias, *rStr, *cStr;
      DGGSStoreConfig cfg = null;
      DGGSDataStore st = null;
      CachedStoreEntry *entry;

      out[i] = false;
      if (!duckdb_validity_row_is_valid(valAlias, i) ||
          !duckdb_validity_row_is_valid(valRoot, i) ||
          !duckdb_validity_row_is_valid(valCol, i))
         continue;

      alias = dup_duck_str(&dAlias[i]);
      rStr  = dup_duck_str(&dRoot[i]);
      cStr  = dup_duck_str(&dCol[i]);

      if (duckdb_validity_row_is_valid(valDggrs, i) && duckdb_string_t_length(dDggrs[i]) > 0)
      {
         char *dStr = dup_duck_str(&dDggrs[i]);
         char *tStr = (duckdb_validity_row_is_valid(valTitle, i) && duckdb_string_t_length(dTitle[i]) > 0)
            ? dup_duck_str(&dTitle[i]) : strdup(cStr);
         char *descStr = (duckdb_validity_row_is_valid(valDesc, i) && duckdb_string_t_length(dDesc[i]) > 0)
            ? dup_duck_str(&dDesc[i]) : strdup(cStr);
         struct CM(DGGSStoreConfig) *cp;

         cfg = Instance_new(CO(DGGSStoreConfig));
         cp = IPTR(cfg, DGGSStoreConfig);
         cp->dggrs = copyString(dStr);
         cp->depth = duckdb_validity_row_is_valid(valDepth, i) ? dDepth[i] : 6;
         cp->maxRefinementLevel = duckdb_validity_row_is_valid(valMaxL, i) ? dMaxL[i] : 17;
         cp->groupSize = (duckdb_validity_row_is_valid(valGrp, i) && dGrp[i] > 0) ? dGrp[i] : 5;
         cp->title = copyString(tStr);
         cp->description = copyString(descStr);
         cp->version = copyString("1.0");

         free(dStr);
         free(tStr);
         free(descStr);
      }

      st = DGGSDataStore_init(rStr, cStr, cfg);
      if (st)
      {
         entry = get_cached_entry(alias);
         if (entry)
         {
            deletei(entry->store);
         }
         else if (g_store_cache_count < MAX_CACHED_STORES)
         {
            entry = &g_store_cache[g_store_cache_count++];
            snprintf(entry->alias, sizeof(entry->alias), "%s", alias);
         }
         else
         {
            deletei(st);
            st = null;
         }

         if (entry && st)
         {
            snprintf(entry->root_path, sizeof(entry->root_path), "%s", rStr);
            snprintf(entry->col_name, sizeof(entry->col_name), "%s", cStr);
            entry->store = st;
            out[i] = true;
         }
      }

      free(alias);
      free(rStr);
      free(cStr);
   }
}

static void FnStoreInfo(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output)
{
   idx_t count = duckdb_data_chunk_get_size(input);
   duckdb_string_t *alias_v = (duckdb_string_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(input, 0));

   duckdb_vector v_dggrs = duckdb_struct_vector_get_child(output, 0);
   int32_t *depth_out = (int32_t *)duckdb_vector_get_data(duckdb_struct_vector_get_child(output, 1));
   int32_t *maxlvl_out = (int32_t *)duckdb_vector_get_data(duckdb_struct_vector_get_child(output, 2));
   bool *isvec_out = (bool *)duckdb_vector_get_data(duckdb_struct_vector_get_child(output, 3));
   duckdb_vector v_fields = duckdb_struct_vector_get_child(output, 4);
   duckdb_list_entry *f_entries = (duckdb_list_entry *)duckdb_vector_get_data(v_fields);

   duckdb_vector_ensure_validity_writable(output);
   uint64_t *valid = duckdb_vector_get_validity(output);
   idx_t f_offset = 0;

   for (idx_t i = 0; i < count; i++)
   {
      CachedStoreEntry *entry = get_cached_entry_n(
         duckdb_string_t_data(&alias_v[i]), duckdb_string_t_length(alias_v[i])
      );
      if (!entry || !entry->store) { duckdb_validity_set_row_invalid(valid, i); continue; }

      struct CM(DGGSDataStore) *s = IPTR(entry->store, DGGSDataStore);
      duckdb_vector_assign_string_element(v_dggrs, i, get_store_dggrs_name(s));
      depth_out[i] = get_store_depth(s);
      maxlvl_out[i] = get_store_max_level(s);
      isvec_out[i] = s->isVector;

      idx_t nf = s->fields ? (idx_t)Array_get_size(s->fields) : 0;
      f_entries[i].offset = f_offset;
      f_entries[i].length = nf;
      if (nf > 0)
      {
         duckdb_list_vector_reserve(v_fields, f_offset + nf);
         duckdb_vector f_child = duckdb_list_vector_get_child(v_fields);
         const char **f_arr = (const char **)IPTR(s->fields, Array)->array;
         for (idx_t j = 0; j < nf; j++)
            duckdb_vector_assign_string_element(f_child, f_offset + j, f_arr[j] ? f_arr[j] : "");
      }
      f_offset += nf;
      duckdb_list_vector_set_size(v_fields, f_offset);
   }
}

typedef struct
{
   char *pkgPath;
   DGGRSZone baseZone;
   Map batchMap;
} PkgWriteGroup;

// dggal_store_write(alias, root_zone, field_name, values)
static void FnStoreWrite(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output)
{
   idx_t count = duckdb_data_chunk_get_size(input);
   duckdb_vector vAlias = duckdb_data_chunk_get_vector(input, 0);
   duckdb_vector vRz = duckdb_data_chunk_get_vector(input, 1);
   duckdb_vector vFieldName = duckdb_data_chunk_get_vector(input, 2);
   duckdb_vector vValues = duckdb_data_chunk_get_vector(input, 3);

   duckdb_string_t *dAlias = (duckdb_string_t *)duckdb_vector_get_data(vAlias);
   uint64_t *dRz = (uint64_t *)duckdb_vector_get_data(vRz);
   duckdb_string_t *dFieldName = (duckdb_string_t *)duckdb_vector_get_data(vFieldName);
   duckdb_list_entry *dList = (duckdb_list_entry *)duckdb_vector_get_data(vValues);
   duckdb_vector childVec = duckdb_list_vector_get_child(vValues);
   double *childDbl = (double *)duckdb_vector_get_data(childVec);
   uint64_t *childValid = duckdb_vector_get_validity(childVec);

   bool *outData = (bool *)duckdb_vector_get_data(output);

   Array *sampledViews = (Array *)calloc(count > 0 ? count : 1, sizeof(Array));
   PkgWriteGroup *groups = (PkgWriteGroup *)calloc(count > 0 ? count : 1, sizeof(PkgWriteGroup));
   idx_t numGroups = 0;
   DGGSDataStore activeStore = null;
   int depth = 0;
   char dggrsUri[128] = "";
   idx_t i;

   for (i = 0; i < count; i++)
   {
      CachedStoreEntry *entry = get_cached_entry_n(
         duckdb_string_t_data(&dAlias[i]), duckdb_string_t_length(dAlias[i])
      );
      DGGSDataStore st = entry ? entry->store : null;

      outData[i] = false;
      if (st && IPTR(st, DGGSDataStore)->dggrs)
      {
         struct CM(DGGSDataStore) *s = IPTR(st, DGGSDataStore);
         DGGRSZone rz = (DGGRSZone)dRz[i];
         String pkg = DGGSDataStore_compute_package_path_for_root_zone(st, rz, null);

         if (!activeStore)
         {
            activeStore = st;
            depth = get_store_depth(s);
            sprintf(dggrsUri, "[ogc-dggrs:%s]", get_store_dggrs_name(s));
         }

         if (pkg)
         {
            bool hasNulls = false;
            bool hasValid = false;

            if (childValid)
            {
               for (idx_t k = 0; k < dList[i].length; k++)
               {
                  if (duckdb_validity_row_is_valid(childValid, dList[i].offset + k))
                     hasValid = true;
                  else
                     hasNulls = true;
               }
            }
            else if (dList[i].length > 0)
            {
               hasValid = true;
            }

            if (!hasValid)
            {
               delete(pkg);
               continue;
            }

            char *fieldName = dup_duck_str(&dFieldName[i]);
            char zoneText[256];
            Array sampled = null;
            Array depthEntries = newi(Array, FieldValue);
            FieldValue *deArr;
            Map fieldsMap = newi(Map, String_Array_FieldValue);
            FieldValue envelope;
            idx_t gIdx = numGroups;
            idx_t gi;

            for (gi = 0; gi < numGroups; gi++)
               if (strcmp(groups[gi].pkgPath, pkg) == 0)
                  gIdx = gi;

            if (gIdx == numGroups)
            {
               groups[gIdx].pkgPath = strdup(pkg);
               groups[gIdx].baseZone = rz;
               groups[gIdx].batchMap = newi(Map, DGGRSZone_FieldValue);
               numGroups++;
            }

            DGGRS_getZoneTextID(s->dggrs, rz, zoneText);

            if (!hasNulls)
            {
               sampled = newi(Array, double);
               struct CM(Array) *sArr = IPTR(sampled, Array);
               sArr->array = (void *)(childDbl + dList[i].offset);
               sArr->count = (uint)dList[i].length;
               sArr->minAllocSize = (uint)dList[i].length;
               sampledViews[i] = sampled;
            }
            else
            {
               sampled = newi(Array, FieldValue);
               Array_set_size(sampled, (uint)dList[i].length);
               FieldValue *fvArr = (FieldValue *)IPTR(sampled, Array)->array;
               for (idx_t k = 0; k < dList[i].length; k++)
               {
                  if (duckdb_validity_row_is_valid(childValid, dList[i].offset + k))
                     fvArr[k] = (FieldValue){ FieldType_real, .r = childDbl[dList[i].offset + k] };
                  else
                     fvArr[k] = (FieldValue){ FieldType_nil };
               }
            }

            Array_set_size(depthEntries, 1);
            deArr = (FieldValue *)IPTR(depthEntries, Array)->array;
            deArr[0] = makeDGGSJSONDepth(depth, (int)dList[i].length, sampled);

            {
               MapIterator it = { fieldsMap };
               Iterator_index((Iterator *)&it, TAp(copyString(fieldName)), true);
               MapIterator_set_value(&it, TAp(depthEntries));
            }

            envelope = makeDGGSJSONBlob(dggrsUri, zoneText, fieldsMap);
            {
               MapIterator it = { groups[gIdx].batchMap };
               Iterator_index((Iterator *)&it, TAui64(rz), true);
               MapIterator_set_value(&it, TAst(envelope));
            }

            deletei(fieldsMap);
            free(fieldName);
            delete(pkg);
            outData[i] = true;
         }
      }
   }

   for (i = 0; i < numGroups; i++)
   {
      if (activeStore)
         DGGSDataStore_writeZoneBatch(activeStore, groups[i].baseZone, groups[i].batchMap, null, groups[i].pkgPath, false);
   }

   // Detach borrowed DuckDB vector buffers BEFORE batchMap.Free() frees the Array wrappers
   for (i = 0; i < count; i++)
   {
      if (sampledViews[i])
      {
         struct CM(Array) *sArr = IPTR(sampledViews[i], Array);
         sArr->array = null;
         sArr->count = 0;
         sArr->minAllocSize = 0;
      }
   }

   for (i = 0; i < numGroups; i++)
   {
      Container_free(groups[i].batchMap);
      deletei(groups[i].batchMap);
      free(groups[i].pkgPath);
   }

   if (activeStore)
   {
      struct CM(DGGSDataStore) *s = IPTR(activeStore, DGGSDataStore);
      if (!s->fields || !IPTR(s->fields, Array)->count)
         DGGSDataStore__compute_fields(activeStore);
   }

   free(sampledViews);
   free(groups);
}

typedef struct
{
   char *pkg_path;
   DGGRSZone *zones;
   idx_t count;
   atomic_size_t next_zone;
} StorePkgGroup;

typedef struct
{
   char *pkg;
   DGGRSZone zone;
} ZonePkgPair;

static int cmp_zone_pkg(const void *a, const void *b)
{
   const ZonePkgPair *pa = (const ZonePkgPair *)a;
   const ZonePkgPair *pb = (const ZonePkgPair *)b;
   int c = strcmp(pa->pkg, pb->pkg);
   if (c != 0)
      return c;
   return (pa->zone > pb->zone) - (pa->zone < pb->zone);
}

typedef struct
{
   char *root_path;
   char *col_name;
   StorePkgGroup *pkgs;
   idx_t pkg_count;
   idx_t root_count;
   int depth_idx;
   bool packets;
   bool has_bbox;
   GeoExtent bbox;
   idx_t num_fields;
   char **field_names;
} StoreReadBindData;

typedef struct
{
   atomic_size_t next_worker;
   atomic_size_t pkg_cursor;
   idx_t num_workers;
   idx_t col_count;
   idx_t *col_ids;
} StoreReadGlobalData;

typedef struct
{
   DGGSDataStore store;
   PackageDB pkg_db;
   Array raw_buf;
   DGGRSZone cur_rz;
   int32_t cur_edge_count;
   Array sub_zones;
   Array wgs84_centroids;
   Array crs_centroids;
   Array *field_arrays;
   Array *field_validities;
   uint *field_present;
   uint8_t *skip_mask;
   idx_t skip_cap;
   idx_t *sel;
   bool has_skips;
   idx_t num_fields;
   idx_t cur_pkg;
   idx_t cur_zone_idx;
   idx_t zone_end;
   idx_t cur_sub_offset;
   idx_t cur_sub_count;
} StoreReadLocalData;


static bool store_read_nb_in_pkgs(StoreReadBindData *bdata, DGGRSZone nb)
{
   idx_t p, z;
   for (p = 0; p < bdata->pkg_count; p++)
      for (z = 0; z < bdata->pkgs[p].count; z++)
         if (bdata->pkgs[p].zones[z] == nb)
            return true;
   return false;
}

static bool store_read_next_root(StoreReadBindData *bdata, StoreReadGlobalData *gdata, StoreReadLocalData *ldata, DGGRSZone *out_rz)
{
   bool single_pkg_mode = bdata->pkg_count < gdata->num_workers;

   if (single_pkg_mode)
   {
      idx_t p;
      for (p = 0; p < bdata->pkg_count; p++)
      {
         idx_t z = (idx_t)atomic_fetch_add(&bdata->pkgs[p].next_zone, 1);
         if (z < bdata->pkgs[p].count)
         {
            if (ldata->cur_pkg != p)
            {
               deletei(ldata->pkg_db);
               ldata->pkg_db = DGGSDataStore_openPackage(ldata->store, bdata->pkgs[p].pkg_path, false);
               ldata->cur_pkg = p;
            }
            if (ldata->pkg_db)
            {
               *out_rz = bdata->pkgs[p].zones[z];
               return true;
            }
         }
      }
      deletei(ldata->pkg_db);
      ldata->pkg_db = null;
      ldata->cur_pkg = bdata->pkg_count;
      return false;
   }

   while (true)
   {
      if (ldata->cur_pkg < bdata->pkg_count && ldata->cur_zone_idx < ldata->zone_end)
      {
         *out_rz = bdata->pkgs[ldata->cur_pkg].zones[ldata->cur_zone_idx++];
         return true;
      }

      deletei(ldata->pkg_db);
      ldata->pkg_db = null;

      ldata->cur_pkg = (idx_t)atomic_fetch_add(&gdata->pkg_cursor, 1);
      if (ldata->cur_pkg >= bdata->pkg_count)
         return false;
      ldata->cur_zone_idx = 0;
      ldata->zone_end = bdata->pkgs[ldata->cur_pkg].count;

      if (ldata->cur_zone_idx < ldata->zone_end)
      {
         ldata->pkg_db = DGGSDataStore_openPackage(ldata->store, bdata->pkgs[ldata->cur_pkg].pkg_path, false);
         if (!ldata->pkg_db)
            ldata->cur_zone_idx = ldata->zone_end;
      }
   }
}

static void destroy_bind_data(void *ptr)
{
   StoreReadBindData *b = (StoreReadBindData *)ptr;
   if (b)
   {
      idx_t i;
      free(b->root_path);
      free(b->col_name);
      if (b->pkgs)
      {
         for (i = 0; i < b->pkg_count; i++)
         {
            free(b->pkgs[i].pkg_path);
            free(b->pkgs[i].zones);
         }
         free(b->pkgs);
      }
      if (b->field_names)
      {
         for (i = 0; i < b->num_fields; i++)
            free(b->field_names[i]);
         free(b->field_names);
      }
      free(b);
   }
}

static void destroy_global_data(void *ptr)
{
   StoreReadGlobalData *g = (StoreReadGlobalData *)ptr;
   if (g)
   {
      free(g->col_ids);
      free(g);
   }
}

static void destroy_local_data(void *ptr)
{
   StoreReadLocalData *l = (StoreReadLocalData *)ptr;
   if (l)
   {
      idx_t f;
      deletei(l->pkg_db);
      deletei(l->raw_buf);
      deletei(l->sub_zones);
      deletei(l->wgs84_centroids);
      deletei(l->crs_centroids);
      if (l->field_arrays)
      {
         for (f = 0; f < l->num_fields; f++)
            deletei(l->field_arrays[f]);
         free(l->field_arrays);
      }
      if (l->field_validities)
      {
         for (f = 0; f < l->num_fields; f++)
            deletei(l->field_validities[f]);
         free(l->field_validities);
      }
      free(l->field_present);
      free(l->skip_mask);
      free(l->sel);
      deletei(l->store);
      free(l);
   }
}

static void StoreReadGlobalInit(duckdb_init_info info)
{
   StoreReadBindData *bdata = (StoreReadBindData *)duckdb_init_get_bind_data(info);
   StoreReadGlobalData *gdata = (StoreReadGlobalData *)calloc(1, sizeof(StoreReadGlobalData));
   idx_t n_cpus = get_num_cpus(); // / 2;
   idx_t max_threads = 1;

   if (n_cpus < 1) n_cpus = 1;
   atomic_init(&gdata->next_worker, 0);
   atomic_init(&gdata->pkg_cursor, 0);
   gdata->col_count = duckdb_init_get_column_count(info);
   if (gdata->col_count > 0)
   {
      idx_t i;
      gdata->col_ids = (idx_t *)malloc(gdata->col_count * sizeof(idx_t));
      for (i = 0; i < gdata->col_count; i++)
         gdata->col_ids[i] = duckdb_init_get_column_index(info, i);
   }
   if (bdata && bdata->root_count > 0)
   {
      idx_t work = bdata->pkg_count >= n_cpus ? bdata->pkg_count : bdata->root_count;
      max_threads = work < n_cpus ? work : n_cpus;
   }
   gdata->num_workers = max_threads;
   duckdb_init_set_max_threads(info, max_threads);
   duckdb_init_set_init_data(info, gdata, destroy_global_data);
}

static void StoreReadLocalInit(duckdb_init_info info)
{
   StoreReadBindData *bdata = (StoreReadBindData *)duckdb_init_get_bind_data(info);
   StoreReadLocalData *ldata = (StoreReadLocalData *)calloc(1, sizeof(StoreReadLocalData));

   ldata->cur_pkg = (idx_t)-1;
   ldata->cur_zone_idx = 0;
   if (bdata && bdata->root_path && bdata->col_name)
   {
      ldata->store = DGGSDataStore_init(bdata->root_path, bdata->col_name, null);
      ldata->raw_buf = newi(Array, byte);
      ldata->num_fields = bdata->num_fields;
      if (bdata->num_fields > 0)
      {
         ldata->field_arrays = (Array *)calloc(bdata->num_fields, sizeof(Array));
         ldata->field_validities = (Array *)calloc(bdata->num_fields, sizeof(Array));
         ldata->field_present = (uint *)calloc(bdata->num_fields, sizeof(uint));
      }
   }
   duckdb_init_set_init_data(info, ldata, destroy_local_data);
}

static bool store_read_point_in_bbox(GeoPoint pt, GeoExtent bbox)
{
   if (pt.lat < bbox.ll.lat || pt.lat > bbox.ur.lat)
      return false;
   if (bbox.ll.lon <= bbox.ur.lon)
      return pt.lon >= bbox.ll.lon && pt.lon <= bbox.ur.lon;
   return pt.lon >= bbox.ll.lon || pt.lon <= bbox.ur.lon;
}

static void store_read_emit_packets(StoreReadBindData *bdata, StoreReadGlobalData *gdata, StoreReadLocalData *ldata, struct CM(DGGSDataStore) *s, bool need_blob, idx_t meta_cols, duckdb_data_chunk output)
{
   DGGRSZone rz = nullZone;
   bool found = false;
   idx_t c;

   while (!found)
   {
      if (!store_read_next_root(bdata, gdata, ldata, &rz))
      {
         duckdb_data_chunk_set_size(output, 0);
         return;
      }

      if (!need_blob)
         found = (bool)PackageDB_zoneExists(ldata->pkg_db, s->dggrs, rz);
      else
         found = (bool)PackageDB_readZoneValues(
            ldata->pkg_db, s->dggrs, rz, ldata->raw_buf, bdata->depth_idx,
            (int)bdata->num_fields, (const char **)bdata->field_names,
            ldata->field_arrays, ldata->field_validities, ldata->field_present
         );
   }

   duckdb_data_chunk_set_size(output, 1);

   for (c = 0; c < gdata->col_count; c++)
   {
      idx_t orig_col = gdata->col_ids[c];
      duckdb_vector out_v = duckdb_data_chunk_get_vector(output, c);
      if (orig_col == 0)
         ((uint64_t *)duckdb_vector_get_data(out_v))[0] = (uint64_t)rz;
      else if (orig_col == 1)
      {
         char rzText[256];
         DGGRS_getZoneTextID(s->dggrs, rz, rzText);
         duckdb_vector_assign_string_element(out_v, 0, rzText);
      }
      else if (orig_col == 2)
         ((int32_t *)duckdb_vector_get_data(out_v))[0] = (int32_t)bdata->depth_idx;
      else if (orig_col == 3)
         ((int32_t *)duckdb_vector_get_data(out_v))[0] = (int32_t)DGGRS_countZoneEdges(s->dggrs, rz);
      else
      {
         idx_t f_idx = orig_col - meta_cols;
         duckdb_list_entry *entries = (duckdb_list_entry *)duckdb_vector_get_data(out_v);
         uint64_t *valid;

         duckdb_vector_ensure_validity_writable(out_v);
         valid = duckdb_vector_get_validity(out_v);

         if (f_idx >= bdata->num_fields || !ldata->field_present[f_idx] || !ldata->field_arrays[f_idx])
            duckdb_validity_set_row_invalid(valid, 0);
         else
         {
            struct CM(Array) *arr = IPTR(ldata->field_arrays[f_idx], Array);
            struct CM(Array) *val_arr = ldata->field_validities[f_idx] ? IPTR(ldata->field_validities[f_idx], Array) : null;
            idx_t n = (idx_t)arr->count;
            entries[0].offset = 0;
            entries[0].length = n;
            if (n > 0)
            {
               duckdb_list_vector_reserve(out_v, n);
               duckdb_vector child_v = duckdb_list_vector_get_child(out_v);
               double *dst = (double *)duckdb_vector_get_data(child_v);
               memcpy(dst, arr->array, n * sizeof(double));
               if (val_arr && val_arr->count > 0)
               {
                  duckdb_vector_ensure_validity_writable(child_v);
                  uint64_t *c_valid = duckdb_vector_get_validity(child_v);
                  idx_t n_words = (n + 63) / 64;
                  memset(c_valid, 0xFF, n_words * sizeof(uint64_t));
                  memcpy(c_valid, val_arr->array, val_arr->count * sizeof(uint64_t));
               }
            }
            duckdb_list_vector_set_size(out_v, n);
         }
      }
   }
}

static bool store_read_load_root(StoreReadBindData *bdata, StoreReadGlobalData *gdata, StoreReadLocalData *ldata, struct CM(DGGSDataStore) *s, bool need_zones, bool need_wgs84, bool need_crs, bool need_blob)
{
   while (ldata->cur_sub_offset >= ldata->cur_sub_count)
   {
      DGGRSZone rz = nullZone;
      bool found = false;

      if (!store_read_next_root(bdata, gdata, ldata, &rz))
         return false;

      if (!need_blob)
      {
         found = (bool)PackageDB_zoneExists(ldata->pkg_db, s->dggrs, rz);
         if (found)
            ldata->cur_sub_count = (idx_t)DGGRS_countSubZones(s->dggrs, rz, bdata->depth_idx);
      }
      else
      {
         found = (bool)PackageDB_readZoneValues(
            ldata->pkg_db, s->dggrs, rz, ldata->raw_buf, bdata->depth_idx,
            (int)bdata->num_fields, (const char **)bdata->field_names,
            ldata->field_arrays, ldata->field_validities, ldata->field_present
         );
         if (found)
         {
            idx_t f, sub_cnt = 0;
            for (f = 0; f < bdata->num_fields; f++)
               if (ldata->field_present[f] && ldata->field_arrays[f])
               {
                  idx_t fc = (idx_t)IPTR(ldata->field_arrays[f], Array)->count;
                  if (fc > sub_cnt) sub_cnt = fc;
               }
            ldata->cur_sub_count = sub_cnt;
         }
      }

      if (found && ldata->cur_sub_count > 0)
      {
         DGGRSZone smaller_nbs[6];
         int num_smaller = 0;

         ldata->cur_rz = rz;
         ldata->cur_edge_count = (int32_t)DGGRS_countZoneEdges(s->dggrs, rz);
         ldata->cur_sub_offset = 0;
         ldata->has_skips = false;

         if (bdata->root_count > 1)
         {
            DGGRSZone nbs[6];
            int n_nb = DGGRS_getZoneNeighbors(s->dggrs, rz, nbs, null);
            for (int k = 0; k < n_nb; k++)
               if (nbs[k] != nullZone && (uint64_t)nbs[k] < (uint64_t)rz && store_read_nb_in_pkgs(bdata, nbs[k]))
                  smaller_nbs[num_smaller++] = nbs[k];
         }

         if (need_zones || num_smaller > 0)
         {
            deletei(ldata->sub_zones);
            ldata->sub_zones = DGGRS_getSubZones(s->dggrs, rz, bdata->depth_idx);
         }
         if (need_wgs84 || bdata->has_bbox)
         {
            deletei(ldata->wgs84_centroids);
            ldata->wgs84_centroids = DGGRS_getSubZoneWGS84Centroids(s->dggrs, rz, bdata->depth_idx);
         }
         if (need_crs)
         {
            deletei(ldata->crs_centroids);
            ldata->crs_centroids = DGGRS_getSubZoneCRSCentroids(s->dggrs, rz, 0, bdata->depth_idx);
         }

         if ((num_smaller > 0 && ldata->sub_zones) || (bdata->has_bbox && ldata->wgs84_centroids))
         {
            if (ldata->cur_sub_count > ldata->skip_cap)
            {
               ldata->skip_mask = (uint8_t *)realloc(ldata->skip_mask, ldata->cur_sub_count);
               ldata->skip_cap = ldata->cur_sub_count;
            }
            memset(ldata->skip_mask, 0, ldata->cur_sub_count);

            if (num_smaller > 0 && ldata->sub_zones)
            {
               const DGGRSZone *zarr = (const DGGRSZone *)IPTR(ldata->sub_zones, Array)->array;
               idx_t zcnt = (idx_t)IPTR(ldata->sub_zones, Array)->count;
               if (zcnt > ldata->cur_sub_count) zcnt = ldata->cur_sub_count;
               for (idx_t k = 0; k < zcnt; k++)
                  for (int m = 0; m < num_smaller; m++)
                     if (DGGRS_zoneHasSubZone(s->dggrs, smaller_nbs[m], zarr[k]))
                     {
                        ldata->skip_mask[k] = 1;
                        ldata->has_skips = true;
                        break;
                     }
            }

            if (bdata->has_bbox && ldata->wgs84_centroids)
            {
               const GeoPoint *warr = (const GeoPoint *)IPTR(ldata->wgs84_centroids, Array)->array;
               idx_t wcnt = (idx_t)IPTR(ldata->wgs84_centroids, Array)->count;
               if (wcnt > ldata->cur_sub_count) wcnt = ldata->cur_sub_count;
               for (idx_t k = 0; k < wcnt; k++)
                  if (!ldata->skip_mask[k] && !store_read_point_in_bbox(warr[k], bdata->bbox))
                  {
                     ldata->skip_mask[k] = 1;
                     ldata->has_skips = true;
                  }
            }
         }
      }
   }
   return true;
}

static void StoreReadScan(duckdb_function_info info, duckdb_data_chunk output)
{
   StoreReadBindData *bdata = (StoreReadBindData *)duckdb_function_get_bind_data(info);
   StoreReadGlobalData *gdata = (StoreReadGlobalData *)duckdb_function_get_init_data(info);
   StoreReadLocalData *ldata = (StoreReadLocalData *)duckdb_function_get_local_init_data(info);

   if (!bdata || !gdata || !ldata || !ldata->store || bdata->pkg_count == 0)
   {
      duckdb_data_chunk_set_size(output, 0);
      return;
   }

   struct CM(DGGSDataStore) *s = IPTR(ldata->store, DGGSDataStore);
   const idx_t meta_cols = bdata->packets ? 4 : 11;
   bool need_zones = false;
   bool need_wgs84 = false;
   bool need_crs = false;
   bool need_blob = false;
   idx_t c;

   for (c = 0; c < gdata->col_count; c++)
   {
      idx_t orig_col = gdata->col_ids[c];
      if (!bdata->packets)
      {
         if (orig_col == 0 || orig_col == 1) need_zones = true;
         if (orig_col == 7 || orig_col == 8) need_wgs84 = true;
         if (orig_col == 9 || orig_col == 10) need_crs = true;
      }
      if (orig_col >= meta_cols)
      {
         idx_t f = orig_col - meta_cols;
         need_blob = true;
         if (f < bdata->num_fields && !ldata->field_arrays[f])
         {
            ldata->field_arrays[f] = newi(Array, double);
            ldata->field_validities[f] = newi(Array, uint64);
         }
      }
   }

   if (bdata->packets)
   {
      store_read_emit_packets(bdata, gdata, ldata, s, need_blob, meta_cols, output);
      return;
   }

   idx_t vec_cap = duckdb_vector_size();
   idx_t chunk_n = 0;
   idx_t off = 0;

   while (chunk_n == 0)
   {
      if (!store_read_load_root(bdata, gdata, ldata, s, need_zones, need_wgs84, need_crs, need_blob))
      {
         duckdb_data_chunk_set_size(output, 0);
         return;
      }

      off = ldata->cur_sub_offset;
      if (!ldata->has_skips)
      {
         idx_t rem = ldata->cur_sub_count - off;
         chunk_n = rem < vec_cap ? rem : vec_cap;
         ldata->cur_sub_offset += chunk_n;
      }
      else
      {
         if (!ldata->sel)
            ldata->sel = (idx_t *)malloc(vec_cap * sizeof(idx_t));
         idx_t pos = off;
         while (pos < ldata->cur_sub_count && chunk_n < vec_cap)
         {
            if (!ldata->skip_mask[pos])
               ldata->sel[chunk_n++] = pos;
            pos++;
         }
         ldata->cur_sub_offset = pos;
      }
   }

   const DGGRSZone *zones = ldata->sub_zones ? (const DGGRSZone *)IPTR(ldata->sub_zones, Array)->array : null;
   const GeoPoint *wpts = ldata->wgs84_centroids ? (const GeoPoint *)IPTR(ldata->wgs84_centroids, Array)->array : null;
   const Pointd *cpts = ldata->crs_centroids ? (const Pointd *)IPTR(ldata->crs_centroids, Array)->array : null;

   duckdb_data_chunk_set_size(output, chunk_n);

   for (c = 0; c < gdata->col_count; c++)
   {
      idx_t orig_col = gdata->col_ids[c];
      duckdb_vector out_v = duckdb_data_chunk_get_vector(output, c);

      if (orig_col == 0) // zone_id
      {
         uint64_t *dst = (uint64_t *)duckdb_vector_get_data(out_v);
         if (!zones || (idx_t)IPTR(ldata->sub_zones, Array)->count < ldata->cur_sub_offset)
            memset(dst, 0, chunk_n * sizeof(uint64_t));
         else if (!ldata->has_skips)
            memcpy(dst, zones + off, chunk_n * sizeof(uint64_t));
         else
            for (idx_t j = 0; j < chunk_n; j++)
               dst[j] = (uint64_t)zones[ldata->sel[j]];
      }
      else if (orig_col == 1) // zid_text
      {
         char zoneText[256];
         for (idx_t j = 0; j < chunk_n; j++)
         {
            idx_t src_idx = ldata->has_skips ? ldata->sel[j] : (off + j);
            if (zones)
            {
               DGGRS_getZoneTextID(s->dggrs, zones[src_idx], zoneText);
               duckdb_vector_assign_string_element(out_v, j, zoneText);
            }
            else
               duckdb_vector_assign_string_element(out_v, j, "");
         }
      }
      else if (orig_col == 2) // root_zone
      {
         uint64_t *dst = (uint64_t *)duckdb_vector_get_data(out_v);
         uint64_t rz_val = (uint64_t)ldata->cur_rz;
         for (idx_t j = 0; j < chunk_n; j++)
            dst[j] = rz_val;
      }
      else if (orig_col == 3) // rz_text
      {
         char rzText[256];
         DGGRS_getZoneTextID(s->dggrs, ldata->cur_rz, rzText);
         for (idx_t j = 0; j < chunk_n; j++)
            duckdb_vector_assign_string_element(out_v, j, rzText);
      }
      else if (orig_col == 4) // depth
      {
         int32_t *dst = (int32_t *)duckdb_vector_get_data(out_v);
         int32_t d_val = (int32_t)bdata->depth_idx;
         for (idx_t j = 0; j < chunk_n; j++)
            dst[j] = d_val;
      }
      else if (orig_col == 5) // edge_count
      {
         int32_t *dst = (int32_t *)duckdb_vector_get_data(out_v);
         int32_t ec_val = ldata->cur_edge_count;
         for (idx_t j = 0; j < chunk_n; j++)
            dst[j] = ec_val;
      }
      else if (orig_col == 6) // sub_idx
      {
         int32_t *dst = (int32_t *)duckdb_vector_get_data(out_v);
         for (idx_t j = 0; j < chunk_n; j++)
            dst[j] = (int32_t)(ldata->has_skips ? ldata->sel[j] : (off + j));
      }
      else if (orig_col == 7) // lat
      {
         double *dst = (double *)duckdb_vector_get_data(out_v);
         if (wpts)
         {
            for (idx_t j = 0; j < chunk_n; j++)
               dst[j] = Angle_in_Degrees(wpts[ldata->has_skips ? ldata->sel[j] : (off + j)].lat);
         }
         else
            memset(dst, 0, chunk_n * sizeof(double));
      }
      else if (orig_col == 8) // lon
      {
         double *dst = (double *)duckdb_vector_get_data(out_v);
         if (wpts)
         {
            for (idx_t j = 0; j < chunk_n; j++)
               dst[j] = Angle_in_Degrees(wpts[ldata->has_skips ? ldata->sel[j] : (off + j)].lon);
         }
         else
            memset(dst, 0, chunk_n * sizeof(double));
      }
      else if (orig_col == 9) // x
      {
         double *dst = (double *)duckdb_vector_get_data(out_v);
         if (cpts)
         {
            for (idx_t j = 0; j < chunk_n; j++)
               dst[j] = cpts[ldata->has_skips ? ldata->sel[j] : (off + j)].x;
         }
         else
            memset(dst, 0, chunk_n * sizeof(double));
      }
      else if (orig_col == 10) // y
      {
         double *dst = (double *)duckdb_vector_get_data(out_v);
         if (cpts)
         {
            for (idx_t j = 0; j < chunk_n; j++)
               dst[j] = cpts[ldata->has_skips ? ldata->sel[j] : (off + j)].y;
         }
         else
            memset(dst, 0, chunk_n * sizeof(double));
      }
      else // data fields
      {
         idx_t f_idx = orig_col - meta_cols;
         double *dst = (double *)duckdb_vector_get_data(out_v);

         if (f_idx >= bdata->num_fields || !ldata->field_present[f_idx] || !ldata->field_arrays[f_idx])
         {
            uint64_t *valid;
            duckdb_vector_ensure_validity_writable(out_v);
            valid = duckdb_vector_get_validity(out_v);
            memset(valid, 0, ((chunk_n + 63) / 64) * sizeof(uint64_t));
         }
         else
         {
            struct CM(Array) *arr = IPTR(ldata->field_arrays[f_idx], Array);
            struct CM(Array) *val_arr = ldata->field_validities[f_idx] ? IPTR(ldata->field_validities[f_idx], Array) : null;

            if (!ldata->has_skips)
            {
               idx_t avail = (idx_t)arr->count > off ? (idx_t)arr->count - off : 0;
               idx_t copy_n = avail < chunk_n ? avail : chunk_n;

               if (copy_n > 0)
                  memcpy(dst, ((const double *)arr->array) + off, copy_n * sizeof(double));
               if (copy_n < chunk_n || (val_arr && val_arr->count > 0))
               {
                  uint64_t *valid;
                  idx_t j;
                  duckdb_vector_ensure_validity_writable(out_v);
                  valid = duckdb_vector_get_validity(out_v);
                  memset(valid, 0xFF, ((chunk_n + 63) / 64) * sizeof(uint64_t));
                  for (j = 0; j < copy_n; j++)
                  {
                     idx_t src_idx = off + j;
                     uint word = (uint)(src_idx >> 6);
                     if (val_arr && word < val_arr->count && !(((const uint64_t *)val_arr->array)[word] & (1ULL << (src_idx & 63))))
                        duckdb_validity_set_row_invalid(valid, j);
                  }
                  for (j = copy_n; j < chunk_n; j++)
                     duckdb_validity_set_row_invalid(valid, j);
               }
            }
            else
            {
               uint64_t *valid = null;
               for (idx_t j = 0; j < chunk_n; j++)
               {
                  idx_t src_idx = ldata->sel[j];
                  uint word = (uint)(src_idx >> 6);
                  bool is_valid = (src_idx < (idx_t)arr->count) &&
                     (!val_arr || word >= val_arr->count || (((const uint64_t *)val_arr->array)[word] & (1ULL << (src_idx & 63))));
                  if (is_valid)
                     dst[j] = ((const double *)arr->array)[src_idx];
                  else
                  {
                     if (!valid)
                     {
                        duckdb_vector_ensure_validity_writable(out_v);
                        valid = duckdb_vector_get_validity(out_v);
                        memset(valid, 0xFF, ((chunk_n + 63) / 64) * sizeof(uint64_t));
                     }
                     duckdb_validity_set_row_invalid(valid, j);
                  }
               }
            }
         }
      }
   }
}

// dggal_store_read(alias, level := ..., root_zone := ..., fields := ..., bbox := ..., packets := ...)
// dggal_store_read(alias, level := ..., root_zone := ..., fields := ..., bbox := ..., packets := ...)
static void StoreReadBind(duckdb_bind_info info)
{
   duckdb_value v_alias = duckdb_bind_get_parameter(info, 0);
   char *alias_str = duckdb_get_varchar(v_alias);
   CachedStoreEntry *entry = get_cached_entry(alias_str);
   duckdb_destroy_value(&v_alias);
   duckdb_free(alias_str);

   if (!entry || !entry->store || !IPTR(entry->store, DGGSDataStore)->dggrs)
   {
      duckdb_bind_set_error(info, "Store alias not initialized; call dggal_store_init first");
      return;
   }

   DGGSDataStore st = entry->store;
   struct CM(DGGSDataStore) *s = IPTR(st, DGGSDataStore);
   int store_depth = get_store_depth(s);
   int target_lvl = get_store_max_level(s);
   bool has_rz = false;
   bool has_bbox = false;
   bool packets = false;
   DGGRSZone single_rz = nullZone;
   GeoExtent bbox = wholeWorld;

   duckdb_value v_lvl = duckdb_bind_get_named_parameter(info, "level");
   if (v_lvl)
   {
      if (!duckdb_is_null_value(v_lvl))
         target_lvl = duckdb_get_int32(v_lvl);
      duckdb_destroy_value(&v_lvl);
   }

   duckdb_value v_pkts = duckdb_bind_get_named_parameter(info, "packets");
   if (v_pkts)
   {
      if (!duckdb_is_null_value(v_pkts))
         packets = duckdb_get_bool(v_pkts);
      duckdb_destroy_value(&v_pkts);
   }

   duckdb_value v_rz = duckdb_bind_get_named_parameter(info, "root_zone");
   if (v_rz)
   {
      if (!duckdb_is_null_value(v_rz))
      {
         duckdb_type rz_type = duckdb_get_type_id(duckdb_get_value_type(v_rz));
         if (rz_type == DUCKDB_TYPE_VARCHAR)
         {
            char *rz_str = duckdb_get_varchar(v_rz);
            if (rz_str)
            {
               single_rz = DGGRS_getZoneFromTextID(s->dggrs, rz_str);
               duckdb_free(rz_str);
            }
            if (single_rz == nullZone)
            {
               duckdb_destroy_value(&v_rz);
               duckdb_bind_set_error(info, "Invalid text zone ID for root_zone in dggal_store_read");
               return;
            }
         }
         else if (rz_type == DUCKDB_TYPE_UBIGINT || rz_type == DUCKDB_TYPE_UINTEGER ||
                  rz_type == DUCKDB_TYPE_USMALLINT || rz_type == DUCKDB_TYPE_UTINYINT)
         {
            single_rz = (DGGRSZone)duckdb_get_uint64(v_rz);
         }
         else
         {
            single_rz = (DGGRSZone)duckdb_get_int64(v_rz);
         }
         has_rz = (single_rz != nullZone);
      }
      duckdb_destroy_value(&v_rz);
   }

   duckdb_value v_bbox = duckdb_bind_get_named_parameter(info, "bbox");
   if (v_bbox)
   {
      if (!duckdb_is_null_value(v_bbox) && duckdb_get_list_size(v_bbox) >= 4)
      {
         duckdb_value c0 = duckdb_get_list_child(v_bbox, 0);
         duckdb_value c1 = duckdb_get_list_child(v_bbox, 1);
         duckdb_value c2 = duckdb_get_list_child(v_bbox, 2);
         duckdb_value c3 = duckdb_get_list_child(v_bbox, 3);
         bbox.ll.lat = Degrees(duckdb_get_double(c0));
         bbox.ll.lon = Degrees(duckdb_get_double(c1));
         bbox.ur.lat = Degrees(duckdb_get_double(c2));
         bbox.ur.lon = Degrees(duckdb_get_double(c3));
         has_bbox = true;
         duckdb_destroy_value(&c0);
         duckdb_destroy_value(&c1);
         duckdb_destroy_value(&c2);
         duckdb_destroy_value(&c3);
      }
      duckdb_destroy_value(&v_bbox);
   }

   // Resolve field list: optional fields := overrides all collection fields
   idx_t nf = 0;
   char **field_names = null;
   duckdb_value v_fields = duckdb_bind_get_named_parameter(info, "fields");
   if (v_fields && !duckdb_is_null_value(v_fields))
   {
      nf = duckdb_get_list_size(v_fields);
      if (nf > 0)
      {
         field_names = (char **)calloc(nf, sizeof(char *));
         for (idx_t j = 0; j < nf; j++)
         {
            duckdb_value elem = duckdb_get_list_child(v_fields, j);
            char *fs = duckdb_get_varchar(elem);
            field_names[j] = fs ? strdup(fs) : strdup("");
            if (fs) duckdb_free(fs);
            duckdb_destroy_value(&elem);
         }
      }
   }
   else
   {
      nf = s->fields ? (idx_t)Array_get_size(s->fields) : 0;
      if (nf > 0)
      {
         const char **f_arr = (const char **)IPTR(s->fields, Array)->array;
         field_names = (char **)calloc(nf, sizeof(char *));
         for (idx_t j = 0; j < nf; j++)
            field_names[j] = f_arr[j] ? strdup(f_arr[j]) : null;
      }
   }
   if (v_fields) duckdb_destroy_value(&v_fields);

   duckdb_logical_type t_u64 = duckdb_create_logical_type(DUCKDB_TYPE_UBIGINT);
   duckdb_logical_type t_str = duckdb_create_logical_type(DUCKDB_TYPE_VARCHAR);
   duckdb_logical_type t_i32 = duckdb_create_logical_type(DUCKDB_TYPE_INTEGER);
   duckdb_logical_type t_dbl = duckdb_create_logical_type(DUCKDB_TYPE_DOUBLE);

   if (packets)
   {
      duckdb_logical_type t_dbl_list = duckdb_create_list_type(t_dbl);
      duckdb_bind_add_result_column(info, "root_zone", t_u64);  // 0
      duckdb_bind_add_result_column(info, "rz_text", t_str);    // 1
      duckdb_bind_add_result_column(info, "depth", t_i32);      // 2
      duckdb_bind_add_result_column(info, "edge_count", t_i32); // 3
      for (idx_t j = 0; j < nf; j++)
         duckdb_bind_add_result_column(info, field_names[j] ? field_names[j] : "field", t_dbl_list);
      duckdb_destroy_logical_type(&t_dbl_list);
   }
   else
   {
      duckdb_bind_add_result_column(info, "zone_id", t_u64);    // 0
      duckdb_bind_add_result_column(info, "zid_text", t_str);   // 1
      duckdb_bind_add_result_column(info, "root_zone", t_u64);  // 2
      duckdb_bind_add_result_column(info, "rz_text", t_str);    // 3
      duckdb_bind_add_result_column(info, "depth", t_i32);      // 4
      duckdb_bind_add_result_column(info, "edge_count", t_i32); // 5
      duckdb_bind_add_result_column(info, "sub_idx", t_i32);    // 6
      duckdb_bind_add_result_column(info, "lat", t_dbl);        // 7
      duckdb_bind_add_result_column(info, "lon", t_dbl);        // 8
      duckdb_bind_add_result_column(info, "x", t_dbl);          // 9
      duckdb_bind_add_result_column(info, "y", t_dbl);          // 10
      for (idx_t j = 0; j < nf; j++)
         duckdb_bind_add_result_column(info, field_names[j] ? field_names[j] : "field", t_dbl);
   }

   duckdb_destroy_logical_type(&t_u64);
   duckdb_destroy_logical_type(&t_str);
   duckdb_destroy_logical_type(&t_i32);
   duckdb_destroy_logical_type(&t_dbl);

   int root_lvl = (has_rz && packets) ? DGGRS_getZoneLevel(s->dggrs, single_rz) : (target_lvl - store_depth);
   if (root_lvl < 0) root_lvl = 0;
   int depth_idx = target_lvl - root_lvl;
   if (depth_idx < 0) depth_idx = 0;

   Array arr = null;
   uint n = 0;
   const DGGRSZone *zones = null;
   if (has_rz)
   {
      int rz_lvl = DGGRS_getZoneLevel(s->dggrs, single_rz);
      if (packets || rz_lvl == root_lvl)
      {
         n = 1;
         zones = &single_rz;
      }
      else if (rz_lvl < root_lvl)
      {
         arr = DGGRS_getSubZones(s->dggrs, single_rz, root_lvl - rz_lvl);
         n = arr ? Array_get_size(arr) : 0;
         zones = n > 0 ? (const DGGRSZone *)IPTR(arr, Array)->array : null;
      }
      else
      {
         DGGRSZone anc = DGGRS_getZonePrimaryParent(s->dggrs, single_rz);
         while (anc != nullZone && DGGRS_getZoneLevel(s->dggrs, anc) > root_lvl)
            anc = DGGRS_getZonePrimaryParent(s->dggrs, anc);
         if (anc != nullZone && DGGRS_getZoneLevel(s->dggrs, anc) == root_lvl)
         {
            single_rz = anc;
            n = 1;
            zones = &single_rz;
         }
      }
   }
   else
   {
      arr = DGGRS_listZones(s->dggrs, root_lvl, &bbox);
      n = arr ? Array_get_size(arr) : 0;
      zones = n > 0 ? (const DGGRSZone *)IPTR(arr, Array)->array : null;
   }

   StorePkgGroup *pkgs = null;
   idx_t pkg_count = 0;
   if (n > 0)
   {
      ZonePkgPair *pairs = (ZonePkgPair *)malloc(n * sizeof(ZonePkgPair));
      uint valid_pairs = 0;
      for (uint k = 0; k < n; k++)
      {
         String pkg = DGGSDataStore_compute_package_path_for_root_zone(st, zones[k], null);
         if (pkg)
         {
            pairs[valid_pairs].pkg = strdup(pkg);
            pairs[valid_pairs].zone = zones[k];
            valid_pairs++;
            delete(pkg);
         }
      }

      if (valid_pairs > 0)
      {
         uint start = 0;
         qsort(pairs, valid_pairs, sizeof(ZonePkgPair), cmp_zone_pkg);
         pkgs = (StorePkgGroup *)calloc(valid_pairs, sizeof(StorePkgGroup));
         while (start < valid_pairs)
         {
            uint end = start + 1;
            idx_t cnt, m;
            while (end < valid_pairs && strcmp(pairs[start].pkg, pairs[end].pkg) == 0)
               end++;
            cnt = (idx_t)(end - start);
            pkgs[pkg_count].pkg_path = pairs[start].pkg;
            pkgs[pkg_count].zones = (DGGRSZone *)malloc(cnt * sizeof(DGGRSZone));
            pkgs[pkg_count].count = cnt;
            atomic_init(&pkgs[pkg_count].next_zone, 0);
            for (m = 0; m < cnt; m++)
            {
               pkgs[pkg_count].zones[m] = pairs[start + m].zone;
               if (m > 0) free(pairs[start + m].pkg);
            }
            pkg_count++;
            start = end;
         }
      }
      free(pairs);
   }
   deletei(arr);

   StoreReadBindData *bdata = (StoreReadBindData *)calloc(1, sizeof(StoreReadBindData));
   bdata->root_path = strdup(entry->root_path);
   bdata->col_name = strdup(entry->col_name);
   bdata->pkgs = pkgs;
   bdata->pkg_count = pkg_count;
   bdata->root_count = (idx_t)n;
   bdata->depth_idx = depth_idx;
   bdata->packets = packets;
   bdata->has_bbox = has_bbox;
   bdata->bbox = bbox;
   bdata->num_fields = nf;
   bdata->field_names = field_names;
   duckdb_bind_set_bind_data(info, bdata, destroy_bind_data);
}

typedef struct
{
   char *root_path;
   char *col_name;
   int root_lvl;
   bool existing_only;
   bool has_bbox;
   GeoExtent bbox;
   BaseZoneEntry *bases;
   idx_t base_count;
} StoreListRootsBindData;

typedef struct
{
   atomic_size_t base_cursor;
   idx_t col_count;
   idx_t *col_ids;
} StoreListRootsGlobalData;

typedef struct
{
   DGGSDataStore store;
   PackageDB pkg_db;
   char *cur_pkg_path;
   DGGRSZone cur_base;
   Array cur_roots;
   idx_t cur_root_idx;
} StoreListRootsLocalData;

static void destroy_list_roots_bind(void *ptr)
{
   StoreListRootsBindData *b = (StoreListRootsBindData *)ptr;
   if (b)
   {
      idx_t i;
      free(b->root_path);
      free(b->col_name);
      if (b->bases)
      {
         for (i = 0; i < b->base_count; i++)
            deletei(b->bases[i].baseAncestors);
         free(b->bases);
      }
      free(b);
   }
}

static void destroy_list_roots_global(void *ptr)
{
   StoreListRootsGlobalData *g = (StoreListRootsGlobalData *)ptr;
   if (g)
   {
      free(g->col_ids);
      free(g);
   }
}

static void destroy_list_roots_local(void *ptr)
{
   StoreListRootsLocalData *l = (StoreListRootsLocalData *)ptr;
   if (l)
   {
      deletei(l->pkg_db);
      free(l->cur_pkg_path);
      deletei(l->cur_roots);
      deletei(l->store);
      free(l);
   }
}

static void StoreListRootsBind(duckdb_bind_info info)
{
   duckdb_value v_alias = duckdb_bind_get_parameter(info, 0);
   char *alias_str = duckdb_get_varchar(v_alias);
   CachedStoreEntry *entry = get_cached_entry(alias_str);
   duckdb_destroy_value(&v_alias);
   duckdb_free(alias_str);

   if (!entry || !entry->store || !IPTR(entry->store, DGGSDataStore)->dggrs)
   {
      duckdb_bind_set_error(info, "Store alias not initialized; call dggal_store_init first");
      return;
   }

   DGGSDataStore st = entry->store;
   struct CM(DGGSDataStore) *s = IPTR(st, DGGSDataStore);
   int store_depth = get_store_depth(s);
   int target_lvl = get_store_max_level(s);
   bool existing_only = false;
   bool has_bbox = false;
   GeoExtent bbox = { { Degrees(-90.0), Degrees(-180.0) }, { Degrees(90.0), Degrees(180.0) } };

   duckdb_value v_lvl = duckdb_bind_get_named_parameter(info, "level");
   if (v_lvl)
   {
      if (!duckdb_is_null_value(v_lvl))
         target_lvl = duckdb_get_int32(v_lvl);
      duckdb_destroy_value(&v_lvl);
   }

   duckdb_value v_ex = duckdb_bind_get_named_parameter(info, "existing");
   if (v_ex)
   {
      if (!duckdb_is_null_value(v_ex))
         existing_only = duckdb_get_bool(v_ex);
      duckdb_destroy_value(&v_ex);
   }

   duckdb_value v_bbox = duckdb_bind_get_named_parameter(info, "bbox");
   if (v_bbox)
   {
      if (!duckdb_is_null_value(v_bbox) && duckdb_get_list_size(v_bbox) >= 4)
      {
         duckdb_value c0 = duckdb_get_list_child(v_bbox, 0);
         duckdb_value c1 = duckdb_get_list_child(v_bbox, 1);
         duckdb_value c2 = duckdb_get_list_child(v_bbox, 2);
         duckdb_value c3 = duckdb_get_list_child(v_bbox, 3);
         bbox.ll.lat = Degrees(duckdb_get_double(c0));
         bbox.ll.lon = Degrees(duckdb_get_double(c1));
         bbox.ur.lat = Degrees(duckdb_get_double(c2));
         bbox.ur.lon = Degrees(duckdb_get_double(c3));
         has_bbox = true;
         duckdb_destroy_value(&c0);
         duckdb_destroy_value(&c1);
         duckdb_destroy_value(&c2);
         duckdb_destroy_value(&c3);
      }
      duckdb_destroy_value(&v_bbox);
   }

   duckdb_logical_type t_varchar = duckdb_create_logical_type(DUCKDB_TYPE_VARCHAR);
   duckdb_logical_type t_u64 = duckdb_create_logical_type(DUCKDB_TYPE_UBIGINT);

   duckdb_bind_add_result_column(info, "package", t_varchar);
   duckdb_bind_add_result_column(info, "base_zone", t_u64);
   duckdb_bind_add_result_column(info, "root_zone", t_u64);

   duckdb_destroy_logical_type(&t_varchar);
   duckdb_destroy_logical_type(&t_u64);

   int root_lvl = target_lvl - store_depth;
   if (root_lvl < 0) root_lvl = 0;

   Array bases_arr = DGGSDataStore_listBases(st, root_lvl, false, has_bbox ? &bbox : null);
   idx_t b_cnt = bases_arr ? (idx_t)Array_get_size(bases_arr) : 0;
   BaseZoneEntry *bases_copy = null;
   if (b_cnt > 0)
   {
      BaseZoneEntry *src = (BaseZoneEntry *)IPTR(bases_arr, Array)->array;
      bases_copy = (BaseZoneEntry *)malloc(b_cnt * sizeof(BaseZoneEntry));
      memcpy(bases_copy, src, b_cnt * sizeof(BaseZoneEntry));
      memset(src, 0, b_cnt * sizeof(BaseZoneEntry));
   }
   deletei(bases_arr);

   StoreListRootsBindData *bdata = (StoreListRootsBindData *)calloc(1, sizeof(StoreListRootsBindData));
   bdata->root_path = strdup(entry->root_path);
   bdata->col_name = strdup(entry->col_name);
   bdata->root_lvl = root_lvl;
   bdata->existing_only = existing_only;
   bdata->has_bbox = has_bbox;
   bdata->bbox = bbox;
   bdata->bases = bases_copy;
   bdata->base_count = b_cnt;
   duckdb_bind_set_bind_data(info, bdata, destroy_list_roots_bind);
}

static void StoreListRootsGlobalInit(duckdb_init_info info)
{
   StoreListRootsBindData *bdata = (StoreListRootsBindData *)duckdb_init_get_bind_data(info);
   StoreListRootsGlobalData *gdata = (StoreListRootsGlobalData *)calloc(1, sizeof(StoreListRootsGlobalData));
   idx_t n_cpus = get_num_cpus();
   idx_t max_threads = 1;

   if (n_cpus < 1) n_cpus = 1;
   atomic_init(&gdata->base_cursor, 0);
   gdata->col_count = duckdb_init_get_column_count(info);
   if (gdata->col_count > 0)
   {
      idx_t i;
      gdata->col_ids = (idx_t *)malloc(gdata->col_count * sizeof(idx_t));
      for (i = 0; i < gdata->col_count; i++)
         gdata->col_ids[i] = duckdb_init_get_column_index(info, i);
   }
   if (bdata && bdata->base_count > 0)
      max_threads = bdata->base_count < n_cpus ? bdata->base_count : n_cpus;
   duckdb_init_set_max_threads(info, max_threads);
   duckdb_init_set_init_data(info, gdata, destroy_list_roots_global);
}

static void StoreListRootsLocalInit(duckdb_init_info info)
{
   StoreListRootsBindData *bdata = (StoreListRootsBindData *)duckdb_init_get_bind_data(info);
   StoreListRootsLocalData *ldata = (StoreListRootsLocalData *)calloc(1, sizeof(StoreListRootsLocalData));

   ldata->cur_base = nullZone;
   if (bdata && bdata->root_path && bdata->col_name)
      ldata->store = DGGSDataStore_init(bdata->root_path, bdata->col_name, null);
   duckdb_init_set_init_data(info, ldata, destroy_list_roots_local);
}

static void StoreListRootsScan(duckdb_function_info info, duckdb_data_chunk output)
{
   StoreListRootsBindData *bdata = (StoreListRootsBindData *)duckdb_function_get_bind_data(info);
   StoreListRootsGlobalData *gdata = (StoreListRootsGlobalData *)duckdb_function_get_init_data(info);
   StoreListRootsLocalData *ldata = (StoreListRootsLocalData *)duckdb_function_get_local_init_data(info);

   if (!bdata || !gdata || !ldata || !ldata->store || bdata->base_count == 0)
   {
      duckdb_data_chunk_set_size(output, 0);
      return;
   }

   struct CM(DGGSDataStore) *s = IPTR(ldata->store, DGGSDataStore);
   idx_t vec_cap = duckdb_vector_size();
   idx_t out_row = 0;
   idx_t c;

   while (out_row < vec_cap)
   {
      idx_t cur_cnt = ldata->cur_roots ? (idx_t)Array_get_size(ldata->cur_roots) : 0;

      if (ldata->cur_root_idx >= cur_cnt)
      {
         idx_t b_idx = (idx_t)atomic_fetch_add(&gdata->base_cursor, 1);
         deletei(ldata->cur_roots);
         ldata->cur_roots = null;
         ldata->cur_root_idx = 0;

         if (b_idx >= bdata->base_count)
            break;

         {
            BaseZoneEntry *be = &bdata->bases[b_idx];
            ldata->cur_base = be->baseZone;
            ldata->cur_roots = DGGSDataStore_listRootsForBase(
               ldata->store, ldata->cur_base, bdata->root_lvl, false, bdata->has_bbox ? &bdata->bbox : null
            );
            cur_cnt = ldata->cur_roots ? (idx_t)Array_get_size(ldata->cur_roots) : 0;
            if (cur_cnt == 0)
               continue;

            {
               DGGRSZone first_rz = ((const DGGRSZone *)IPTR(ldata->cur_roots, Array)->array)[0];
               String pkg = DGGSDataStore_compute_package_path_for_root_zone(ldata->store, first_rz, be->baseAncestors);
               if (!ldata->cur_pkg_path || !pkg || strcmp(ldata->cur_pkg_path, pkg) != 0)
               {
                  deletei(ldata->pkg_db);
                  ldata->pkg_db = null;
                  free(ldata->cur_pkg_path);
                  ldata->cur_pkg_path = pkg ? strdup(pkg) : null;
                  if (bdata->existing_only && ldata->cur_pkg_path)
                     ldata->pkg_db = DGGSDataStore_openPackage(ldata->store, ldata->cur_pkg_path, false);
               }
               delete(pkg);
            }
         }

         if (bdata->existing_only && !ldata->pkg_db)
         {
            ldata->cur_root_idx = cur_cnt;
            continue;
         }
      }

      {
         DGGRSZone rz = ((const DGGRSZone *)IPTR(ldata->cur_roots, Array)->array)[ldata->cur_root_idx++];
         if (bdata->existing_only && !PackageDB_zoneExists(ldata->pkg_db, s->dggrs, rz))
            continue;

         for (c = 0; c < gdata->col_count; c++)
         {
            idx_t orig_col = gdata->col_ids[c];
            duckdb_vector out_v = duckdb_data_chunk_get_vector(output, c);

            if (orig_col == 0)
            {
               if (ldata->cur_pkg_path)
                  duckdb_vector_assign_string_element(out_v, out_row, ldata->cur_pkg_path);
               else
               {
                  uint64_t *valid;
                  duckdb_vector_ensure_validity_writable(out_v);
                  valid = duckdb_vector_get_validity(out_v);
                  duckdb_validity_set_row_invalid(valid, out_row);
               }
            }
            else if (orig_col == 1)
            {
               if (ldata->cur_base == nullZone)
               {
                  uint64_t *valid;
                  duckdb_vector_ensure_validity_writable(out_v);
                  valid = duckdb_vector_get_validity(out_v);
                  duckdb_validity_set_row_invalid(valid, out_row);
               }
               else
                  ((uint64_t *)duckdb_vector_get_data(out_v))[out_row] = (uint64_t)ldata->cur_base;
            }
            else if (orig_col == 2)
               ((uint64_t *)duckdb_vector_get_data(out_v))[out_row] = (uint64_t)rz;
         }
         out_row++;
      }
   }

   duckdb_data_chunk_set_size(output, out_row);
}

#include <math.h>

void dggal_init_con_pool(duckdb_database db, int count);
duckdb_connection dggal_acquire_con(void);
void dggal_release_con(duckdb_connection con);
int dggal_con_pool_capacity(void);

typedef enum
{
   IMPORT_MODE_PACKETS = 1,         /* Mode 1: LIST packets passthrough (same DGGRS, root_zone, depth) */
   IMPORT_MODE_SUB_IDX = 2,         /* Mode 2: (root_zone, depth, sub_idx) positional alignment */
   IMPORT_MODE_ZONE_ID = 3,         /* Mode 3: Canonical zone_id join (same DGGRS, different depth/layout) */
   IMPORT_MODE_PROJ_CENTROID = 4,   /* Mode 4: Same projection, different DGGH via 2D (x, y) centroids */
   IMPORT_MODE_WGS84_CENTROID = 5   /* Mode 5: Cross-projection / COG / spatial via WGS84 (lat, lon) centroids */
} ImportSourceMode;

typedef struct
{
   DGGSDataStore store;
   char *root_path;
   char *col_name;
   char *source_sql;
   char *zone_col;
   bool has_bbox;
   GeoExtent clip_bbox;
   StorePkgGroup *pkgs;
   idx_t pkg_count;
   idx_t root_count;
   int target_lvl;
   int depth_idx;
   idx_t num_fields;
   char **field_names;
   ImportSourceMode mode;
} StoreImportBindData;

typedef struct
{
   atomic_size_t pkg_cursor;
   idx_t num_workers;
   idx_t col_count;
   idx_t *col_ids;
   atomic_flag fields_computed;
   DGGSDataStore store;
} StoreImportGlobalData;

typedef struct
{
   DGGSDataStore store;
   duckdb_connection con;
   idx_t cur_pkg;
   idx_t cur_zone_idx;
   idx_t zone_end;
   Map batch_map;
   char *batch_pkg_path;
   DGGRSZone batch_base_zone;
   double **field_bufs;
   idx_t field_buf_cap;
   idx_t field_buf_count;
   size_t local_pkgs;
   size_t local_pkts;
   size_t local_cells;
   bool started;
   bool counted;
} StoreImportLocalData;

static void flush_import_batch(StoreImportBindData *bdata, StoreImportLocalData *ldata)
{
   if (ldata->batch_map && ldata->batch_pkg_path && Container_getCount(ldata->batch_map) > 0)
   {
      DGGSDataStore_writeZoneBatch(
         bdata->store, ldata->batch_base_zone, ldata->batch_map, null, ldata->batch_pkg_path, false
      );
      ldata->local_pkgs++;
   }
   if (ldata->batch_map)
   {
      Container_free(ldata->batch_map);
      deletei(ldata->batch_map);
      ldata->batch_map = null;
   }
   free(ldata->batch_pkg_path);
   ldata->batch_pkg_path = null;
   ldata->batch_base_zone = nullZone;
}

static void destroy_import_bind(void *ptr)
{
   StoreImportBindData *b = (StoreImportBindData *)ptr;
   if (!b) return;
   free(b->root_path);
   free(b->col_name);
   free(b->source_sql);
   free(b->zone_col);
   if (b->pkgs)
   {
      for (idx_t i = 0; i < b->pkg_count; i++)
      {
         free(b->pkgs[i].pkg_path);
         free(b->pkgs[i].zones);
      }
      free(b->pkgs);
   }
   if (b->field_names)
   {
      for (idx_t i = 0; i < b->num_fields; i++)
         free(b->field_names[i]);
      free(b->field_names);
   }
   free(b);
}

static void destroy_import_global(void *ptr)
{
   StoreImportGlobalData *gdata = (StoreImportGlobalData *)ptr;
   if (gdata->store)
   {
      struct CM(DGGSDataStore) *s = IPTR(gdata->store, DGGSDataStore);
      if (!s->fields || !IPTR(s->fields, Array)->count)
         DGGSDataStore__compute_fields(gdata->store);
      DGGSDataStore_aggregateOverviews(gdata->store);
   }

   free(ptr);
}

static void destroy_import_local(void *ptr)
{
   StoreImportLocalData *l = (StoreImportLocalData *)ptr;
   if (l)
   {
      if (l->batch_map)
      {
         Container_free(l->batch_map);
         deletei(l->batch_map);
      }
      free(l->batch_pkg_path);
      dggal_release_con(l->con);
      free(l);
   }
}

static inline double read_double_from_vec(duckdb_vector vec, idx_t row, duckdb_type vtype)
{
   switch (vtype)
   {
      case DUCKDB_TYPE_DOUBLE:   return ((double *)duckdb_vector_get_data(vec))[row];
      case DUCKDB_TYPE_FLOAT:    return (double)((float *)duckdb_vector_get_data(vec))[row];
      case DUCKDB_TYPE_INTEGER:  return (double)((int32_t *)duckdb_vector_get_data(vec))[row];
      case DUCKDB_TYPE_BIGINT:   return (double)((int64_t *)duckdb_vector_get_data(vec))[row];
      case DUCKDB_TYPE_UINTEGER: return (double)((uint32_t *)duckdb_vector_get_data(vec))[row];
      case DUCKDB_TYPE_UBIGINT:  return (double)((uint64_t *)duckdb_vector_get_data(vec))[row];
      case DUCKDB_TYPE_SMALLINT: return (double)((int16_t *)duckdb_vector_get_data(vec))[row];
      case DUCKDB_TYPE_TINYINT:  return (double)((int8_t *)duckdb_vector_get_data(vec))[row];
      default: return NAN;
   }
}

static void bind_double_list_param(
   duckdb_prepared_statement stmt, const char *name, const double *vals, idx_t count
)
{
   idx_t idx = 0;
   if (duckdb_bind_parameter_index(stmt, &idx, name) != DuckDBSuccess)
      return;

   duckdb_logical_type t_dbl = duckdb_create_logical_type(DUCKDB_TYPE_DOUBLE);
   duckdb_value *elems = count > 0 ? (duckdb_value *)malloc((size_t)count * sizeof(duckdb_value)) : NULL;
   for (idx_t i = 0; i < count; i++)
      elems[i] = duckdb_create_double(vals[i]);

   duckdb_value list_val = duckdb_create_list_value(t_dbl, elems, count);
   for (idx_t i = 0; i < count; i++)
      duckdb_destroy_value(&elems[i]);
   free(elems);
   duckdb_destroy_logical_type(&t_dbl);

   duckdb_bind_value(stmt, idx, list_val);
   duckdb_destroy_value(&list_val);
}
static void bind_import_std_params(
   duckdb_prepared_statement stmt, DGGRS dggrs, DGGRSZone rz, const char *zone_text,
   int32_t depth_idx, double xmin, double ymin, double xmax, double ymax, bool is_probe
)
{
   idx_t idx = 0;
   double dummy = 0.0;
   if (duckdb_bind_parameter_index(stmt, &idx, "rz") == DuckDBSuccess)
      duckdb_bind_uint64(stmt, idx, (uint64_t)rz);
   if (duckdb_bind_parameter_index(stmt, &idx, "rz_text") == DuckDBSuccess)
      duckdb_bind_varchar(stmt, idx, zone_text);
   if (duckdb_bind_parameter_index(stmt, &idx, "depth") == DuckDBSuccess)
      duckdb_bind_int32(stmt, idx, depth_idx);
   if (duckdb_bind_parameter_index(stmt, &idx, "xmin") == DuckDBSuccess)
      duckdb_bind_double(stmt, idx, xmin);
   if (duckdb_bind_parameter_index(stmt, &idx, "ymin") == DuckDBSuccess)
      duckdb_bind_double(stmt, idx, ymin);
   if (duckdb_bind_parameter_index(stmt, &idx, "xmax") == DuckDBSuccess)
      duckdb_bind_double(stmt, idx, xmax);
   if (duckdb_bind_parameter_index(stmt, &idx, "ymax") == DuckDBSuccess)
      duckdb_bind_double(stmt, idx, ymax);

   if (duckdb_nparams(stmt) >= 1 && duckdb_bind_parameter_index(stmt, &idx, "rz") != DuckDBSuccess)
   {
      const char *p0 = duckdb_parameter_name(stmt, 0);
      if (p0 && strcmp(p0, "1") == 0)
         duckdb_bind_uint64(stmt, 1, (uint64_t)rz);
      if (p0) duckdb_free((void *)p0);
   }

   bool need_lons = (duckdb_bind_parameter_index(stmt, &idx, "lons") == DuckDBSuccess);
   bool need_lats = (duckdb_bind_parameter_index(stmt, &idx, "lats") == DuckDBSuccess);
   if (need_lons || need_lats)
   {
      if (is_probe || !dggrs)
      {
         if (need_lons) bind_double_list_param(stmt, "lons", &dummy, 1);
         if (need_lats) bind_double_list_param(stmt, "lats", &dummy, 1);
      }
      else
      {
         Array wgs_arr = DGGRS_getSubZoneWGS84Centroids(dggrs, rz, depth_idx);
         const GeoPoint *wpts = wgs_arr ? (const GeoPoint *)IPTR(wgs_arr, Array)->array : null;
         idx_t cnt = wgs_arr ? (idx_t)Array_get_size(wgs_arr) : 0;
         if (wpts && cnt > 0)
         {
            double *buf = (double *)malloc((size_t)cnt * sizeof(double));
            if (need_lons)
            {
               for (idx_t i = 0; i < cnt; i++) buf[i] = Angle_in_Degrees(wpts[i].lon);
               bind_double_list_param(stmt, "lons", buf, cnt);
            }
            if (need_lats)
            {
               for (idx_t i = 0; i < cnt; i++) buf[i] = Angle_in_Degrees(wpts[i].lat);
               bind_double_list_param(stmt, "lats", buf, cnt);
            }
            free(buf);
         }
         deletei(wgs_arr);
      }
   }

   bool need_x = (duckdb_bind_parameter_index(stmt, &idx, "x") == DuckDBSuccess);
   bool need_y = (duckdb_bind_parameter_index(stmt, &idx, "y") == DuckDBSuccess);
   if (need_x || need_y)
   {
      if (is_probe || !dggrs)
      {
         if (need_x) bind_double_list_param(stmt, "x", &dummy, 1);
         if (need_y) bind_double_list_param(stmt, "y", &dummy, 1);
      }
      else
      {
         Array crs_arr = DGGRS_getSubZoneCRSCentroids(dggrs, rz, 0, depth_idx);
         const Pointd *cpts = crs_arr ? (const Pointd *)IPTR(crs_arr, Array)->array : null;
         idx_t cnt = crs_arr ? (idx_t)Array_get_size(crs_arr) : 0;
         if (cpts && cnt > 0)
         {
            double *buf = (double *)malloc((size_t)cnt * sizeof(double));
            if (need_x)
            {
               for (idx_t i = 0; i < cnt; i++) buf[i] = cpts[i].x;
               bind_double_list_param(stmt, "x", buf, cnt);
            }
            if (need_y)
            {
               for (idx_t i = 0; i < cnt; i++) buf[i] = cpts[i].y;
               bind_double_list_param(stmt, "y", buf, cnt);
            }
            free(buf);
         }
         deletei(crs_arr);
      }
   }
}

static inline bool has_sql_bind_params(const char *sql)
{
   const char *p = sql;
   while (*p)
   {
      if (*p == '$' && (isalnum((unsigned char)p[1]) || p[1] == '_'))
         return true;
      p++;
   }
   return false;
}

static char *build_antimeridian_union_sql(const char *sql)
{
   size_t len = strlen(sql);
   size_t cap = len * 2 + 64;
   char *buf = (char *)malloc(cap);
   size_t pos = 0;

   pos += (size_t)snprintf(buf + pos, cap - pos, "(%s) UNION ALL (", sql);
   for (size_t i = 0; i < len; )
   {
      if (pos + 16 >= cap)
      {
         cap *= 2;
         buf = (char *)realloc(buf, cap);
      }
      if (sql[i] == '$' && strncmp(sql + i, "$xmin", 5) == 0 &&
          !isalnum((unsigned char)sql[i + 5]) && sql[i + 5] != '_')
      {
         memcpy(buf + pos, "$xmin2", 6);
         pos += 6;
         i += 5;
      }
      else if (sql[i] == '$' && strncmp(sql + i, "$xmax", 5) == 0 &&
               !isalnum((unsigned char)sql[i + 5]) && sql[i + 5] != '_')
      {
         memcpy(buf + pos, "$xmax2", 6);
         pos += 6;
         i += 5;
      }
      else
      {
         buf[pos++] = sql[i++];
      }
   }
   buf[pos++] = ')';
   buf[pos] = '\0';
   return buf;
}


static bool resolve_root_query_bbox(
   StoreImportBindData *bdata, DGGRS dggrs, DGGRSZone rz,
   double *out_xmin, double *out_ymin, double *out_xmax, double *out_ymax
)
{
   GeoExtent ext = { 0 };
   DGGRS_getZoneWGS84Extent(dggrs, rz, &ext);
   double xmin = Angle_in_Degrees(ext.ll.lon);
   double ymin = Angle_in_Degrees(ext.ll.lat);
   double xmax = Angle_in_Degrees(ext.ur.lon);
   double ymax = Angle_in_Degrees(ext.ur.lat);

   if (ymax >= 89.9 || ymin <= -89.9)
   {
      xmin = -180.0;
      xmax = 180.0;
   }
   if (ymin < -90.0) ymin = -90.0;
   if (ymax >  90.0) ymax =  90.0;

   if (bdata->has_bbox)
   {
      double c_xmin = Angle_in_Degrees(bdata->clip_bbox.ll.lon);
      double c_ymin = Angle_in_Degrees(bdata->clip_bbox.ll.lat);
      double c_xmax = Angle_in_Degrees(bdata->clip_bbox.ur.lon);
      double c_ymax = Angle_in_Degrees(bdata->clip_bbox.ur.lat);
      if (c_xmin > xmin) xmin = c_xmin;
      if (c_ymin > ymin) ymin = c_ymin;
      if (c_xmax < xmax) xmax = c_xmax;
      if (c_ymax < ymax) ymax = c_ymax;
      if (xmin >= xmax || ymin >= ymax)
         return false;
   }

   *out_xmin = xmin;
   *out_ymin = ymin;
   *out_xmax = xmax;
   *out_ymax = ymax;
   return true;
}

static bool prepare_unparameterized_import(
   StoreImportBindData *bdata, duckdb_connection con, DGGRS dggrs, DGGRSZone rz,
   idx_t n_sub, duckdb_prepared_statement *out_stmt
)
{
   Array sub_zones = DGGRS_getSubZones(dggrs, rz, bdata->depth_idx);
   const DGGRSZone *sz_ptr = sub_zones ? (const DGGRSZone *)IPTR(sub_zones, Array)->array : null;
   if (!sz_ptr)
   {
      deletei(sub_zones);
      return false;
   }

   size_t sql_cap = 512 + (size_t)bdata->num_fields * 128 + strlen(bdata->source_sql);
   char *sql = (char *)malloc(sql_cap);
   size_t pos = 0;

   pos += (size_t)snprintf(
      sql + pos, sql_cap - pos,
      "WITH _rz AS (SELECT unnest($1) AS zid, generate_subscripts($1, 1) - 1 AS sub_idx) "
      "SELECT _rz.sub_idx"
   );
   for (idx_t f = 0; f < bdata->num_fields; f++)
      pos += (size_t)snprintf(sql + pos, sql_cap - pos, ", _src.\"%s\"", bdata->field_names[f]);
   pos += (size_t)snprintf(
      sql + pos, sql_cap - pos,
      " FROM _rz JOIN (%s) AS _src ON _src.\"%s\" = _rz.zid",
      bdata->source_sql, bdata->zone_col
   );

   if (duckdb_prepare(con, sql, out_stmt) == DuckDBError)
   {
      free(sql);
      duckdb_destroy_prepare(out_stmt);
      deletei(sub_zones);
      return false;
   }
   free(sql);

   duckdb_logical_type t_u64 = duckdb_create_logical_type(DUCKDB_TYPE_UBIGINT);
   duckdb_value *elem_vals = (duckdb_value *)malloc((size_t)n_sub * sizeof(duckdb_value));
   for (idx_t i = 0; i < n_sub; i++)
      elem_vals[i] = duckdb_create_uint64((uint64_t)sz_ptr[i]);
   duckdb_value list_val = duckdb_create_list_value(t_u64, elem_vals, n_sub);
   for (idx_t i = 0; i < n_sub; i++)
      duckdb_destroy_value(&elem_vals[i]);
   free(elem_vals);
   duckdb_destroy_logical_type(&t_u64);
   deletei(sub_zones);

   duckdb_bind_value(*out_stmt, 1, list_val);
   duckdb_destroy_value(&list_val);
   return true;
}

static void accumulate_import_result(
   StoreImportBindData *bdata, DGGRS dggrs, DGGRSZone rz, idx_t n_sub,
   duckdb_result *res, FieldValue **fv_bufs, idx_t *valid_counts,
   Array *io_sub_zones, const DGGRSZone **io_sz_ptr, HashMap *io_zone_map
)
{
   idx_t ncols = duckdb_column_count(res);
   idx_t sub_idx_col = (idx_t)-1;
   idx_t zone_id_col = (idx_t)-1;
   idx_t *field_col_idx = (idx_t *)malloc((size_t)bdata->num_fields * sizeof(idx_t));
   for (idx_t f = 0; f < bdata->num_fields; f++)
      field_col_idx[f] = (idx_t)-1;

   for (idx_t c = 0; c < ncols; c++)
   {
      const char *cname = duckdb_column_name(res, c);
      if (!cname) continue;
      if (strcasecmp(cname, "sub_idx") == 0)
         sub_idx_col = c;
      else if (strcasecmp(cname, bdata->zone_col) == 0 || strcasecmp(cname, "zone_id") == 0 || strcasecmp(cname, "zid_text") == 0)
         zone_id_col = c;
      else
      {
         for (idx_t f = 0; f < bdata->num_fields; f++)
         {
            if (field_col_idx[f] == (idx_t)-1 && strcasecmp(cname, bdata->field_names[f]) == 0)
            {
               field_col_idx[f] = c;
               break;
            }
         }
      }
   }

   while (true)
   {
      duckdb_data_chunk chunk = duckdb_fetch_chunk(*res);
      if (!chunk) break;
      idx_t rows = duckdb_data_chunk_get_size(chunk);
      if (rows > 0)
      {
         for (idx_t f = 0; f < bdata->num_fields; f++)
         {
            idx_t col = field_col_idx[f];
            if (col == (idx_t)-1) continue;

            duckdb_vector fv = duckdb_data_chunk_get_vector(chunk, col);
            duckdb_logical_type fltype = duckdb_vector_get_column_type(fv);
            duckdb_type ftype = duckdb_get_type_id(fltype);
            duckdb_destroy_logical_type(&fltype);
            uint64_t *f_val = duckdb_vector_get_validity(fv);

            if (ftype == DUCKDB_TYPE_LIST)
            {
               duckdb_list_entry *entries = (duckdb_list_entry *)duckdb_vector_get_data(fv);
               duckdb_vector child_v = duckdb_list_vector_get_child(fv);
               duckdb_logical_type cltype = duckdb_vector_get_column_type(child_v);
               duckdb_type ctype = duckdb_get_type_id(cltype);
               duckdb_destroy_logical_type(&cltype);
               uint64_t *c_val = duckdb_vector_get_validity(child_v);

               for (idx_t r = 0; r < rows; r++)
               {
                  if (f_val && !duckdb_validity_row_is_valid(f_val, r)) continue;
                  idx_t off = (idx_t)entries[r].offset;
                  idx_t len = (idx_t)entries[r].length;
                  idx_t copy_n = len < n_sub ? len : n_sub;
                  for (idx_t k = 0; k < copy_n; k++)
                  {
                     if (c_val && !duckdb_validity_row_is_valid(c_val, off + k)) continue;
                     double v = read_double_from_vec(child_v, off + k, ctype);
                     if (fv_bufs[f][k].type == FieldType_nil)
                        valid_counts[f]++;
                     fv_bufs[f][k] = (FieldValue){ FieldType_real, .r = v };
                  }
               }
            }
            else if (sub_idx_col != (idx_t)-1)
            {
               duckdb_vector iv = duckdb_data_chunk_get_vector(chunk, sub_idx_col);
               duckdb_logical_type iltype = duckdb_vector_get_column_type(iv);
               duckdb_type itype = duckdb_get_type_id(iltype);
               duckdb_destroy_logical_type(&iltype);
               uint64_t *i_val = duckdb_vector_get_validity(iv);

               for (idx_t r = 0; r < rows; r++)
               {
                  if ((i_val && !duckdb_validity_row_is_valid(i_val, r)) ||
                      (f_val && !duckdb_validity_row_is_valid(f_val, r)))
                     continue;

                  int64_t raw_idx = (itype == DUCKDB_TYPE_INTEGER)
                     ? (int64_t)((int32_t *)duckdb_vector_get_data(iv))[r]
                     : ((int64_t *)duckdb_vector_get_data(iv))[r];

                  if (raw_idx >= 0 && (idx_t)raw_idx < n_sub)
                  {
                     idx_t k = (idx_t)raw_idx;
                     double v = read_double_from_vec(fv, r, ftype);
                     if (fv_bufs[f][k].type == FieldType_nil)
                        valid_counts[f]++;
                     fv_bufs[f][k] = (FieldValue){ FieldType_real, .r = v };
                  }
               }
            }
            else if (zone_id_col != (idx_t)-1)
            {
               if (!*io_sub_zones)
               {
                  *io_sub_zones = DGGRS_getSubZones(dggrs, rz, bdata->depth_idx);
                  *io_sz_ptr = *io_sub_zones ? (const DGGRSZone *)IPTR(*io_sub_zones, Array)->array : null;
                  if (*io_sz_ptr && class_HashMap_uint64_uint)
                  {
                     *io_zone_map = newi(HashMap, uint64_uint);
                     HashMap_set_initSize(*io_zone_map, (int)(n_sub * 2));
                     HashMapIterator it = { *io_zone_map };
                     for (idx_t k = 0; k < n_sub; k++)
                     {
                        Iterator_index((Iterator *)&it, TAui64((*io_sz_ptr)[k]), true);
                        HashMapIterator_set_value(&it, TAui((uint)k));
                     }
                  }
               }
               if (!*io_sz_ptr || !*io_zone_map) continue;

               duckdb_vector zv = duckdb_data_chunk_get_vector(chunk, zone_id_col);
               duckdb_logical_type zltype = duckdb_vector_get_column_type(zv);
               duckdb_type ztype = duckdb_get_type_id(zltype);
               duckdb_destroy_logical_type(&zltype);
               uint64_t *z_val = duckdb_vector_get_validity(zv);
               idx_t cursor = 0;

               for (idx_t r = 0; r < rows; r++)
               {
                  if ((z_val && !duckdb_validity_row_is_valid(z_val, r)) ||
                      (f_val && !duckdb_validity_row_is_valid(f_val, r)))
                     continue;

                  DGGRSZone z = nullZone;
                  if (ztype == DUCKDB_TYPE_VARCHAR)
                  {
                     duckdb_string_t *sdata = (duckdb_string_t *)duckdb_vector_get_data(zv);
                     uint32_t len = duckdb_string_t_length(sdata[r]);
                     const char *ptr = duckdb_string_t_data(&sdata[r]);
                     char buf[256];
                     if (len < sizeof(buf))
                     {
                        memcpy(buf, ptr, len);
                        buf[len] = '\0';
                        z = DGGRS_getZoneFromTextID(dggrs, buf);
                     }
                  }
                  else if (ztype == DUCKDB_TYPE_UBIGINT)
                     z = (DGGRSZone)((uint64_t *)duckdb_vector_get_data(zv))[r];
                  else if (ztype == DUCKDB_TYPE_BIGINT)
                     z = (DGGRSZone)((int64_t *)duckdb_vector_get_data(zv))[r];

                  if (z == nullZone) continue;

                  idx_t k = (idx_t)-1;
                  if (cursor < n_sub && (*io_sz_ptr)[cursor] == z)
                  {
                     k = cursor++;
                  }
                  else
                  {
                     HashMapIterator it = { *io_zone_map };
                     if (Iterator_index((Iterator *)&it, TAui64(z), false))
                     {
                        k = (idx_t)uiTA(HashMapIterator_get_value(&it));
                        cursor = k + 1;
                     }
                  }

                  if (k != (idx_t)-1)
                  {
                     double v = read_double_from_vec(fv, r, ftype);
                     if (fv_bufs[f][k].type == FieldType_nil)
                        valid_counts[f]++;
                     fv_bufs[f][k] = (FieldValue){ FieldType_real, .r = v };
                  }
               }
            }
         }
      }
      duckdb_destroy_data_chunk(&chunk);
   }
   free(field_col_idx);
}

static bool import_root_query(
   StoreImportBindData *bdata, StoreImportLocalData *ldata, DGGRSZone rz, const char *dggrs_uri
)
{
   struct CM(DGGSDataStore) *s = IPTR(bdata->store, DGGSDataStore);
   idx_t n_sub = (idx_t)DGGRS_countSubZones(s->dggrs, rz, bdata->depth_idx);
   if (n_sub == 0)
      return false;

   double xmin, ymin, xmax, ymax;
   if (!resolve_root_query_bbox(bdata, s->dggrs, rz, &xmin, &ymin, &xmax, &ymax))
      return false;

   char zoneText[256];
   DGGRS_getZoneTextID(s->dggrs, rz, zoneText);

   bool parameterized = has_sql_bind_params(bdata->source_sql);
   int n_passes = (parameterized && xmin > xmax) ? 2 : 1;
   double pass_xmin[2] = { xmin, -180.0 };
   double pass_xmax[2] = { (xmin > xmax) ? 180.0 : xmax, xmax };

   duckdb_prepared_statement stmt = NULL;
   if (parameterized)
   {
      if (duckdb_prepare(ldata->con, bdata->source_sql, &stmt) == DuckDBError)
      {
         duckdb_destroy_prepare(&stmt);
         return false;
      }
   }
   else if (!prepare_unparameterized_import(bdata, ldata->con, s->dggrs, rz, n_sub, &stmt))
   {
      return false;
   }

   Array *fv_arrays = (Array *)calloc(bdata->num_fields, sizeof(Array));
   FieldValue **fv_bufs = (FieldValue **)calloc(bdata->num_fields, sizeof(FieldValue *));
   idx_t *valid_counts = (idx_t *)calloc(bdata->num_fields, sizeof(idx_t));

   for (idx_t f = 0; f < bdata->num_fields; f++)
   {
      fv_arrays[f] = newi(Array, FieldValue);
      Array_set_size(fv_arrays[f], (uint)n_sub);
      fv_bufs[f] = (FieldValue *)IPTR(fv_arrays[f], Array)->array;
      for (idx_t i = 0; i < n_sub; i++)
         fv_bufs[f][i] = (FieldValue){ FieldType_nil };
   }

   Array sub_zones = null;
   const DGGRSZone *sz_ptr = null;
   HashMap zone_map = null;

   for (int pass = 0; pass < n_passes; pass++)
   {
      if (parameterized)
      {
         bind_import_std_params(
            stmt, s->dggrs, rz, zoneText, (int32_t)bdata->depth_idx,
            pass_xmin[pass], ymin, pass_xmax[pass], ymax, false
         );
      }

      duckdb_result res;
      if (duckdb_execute_prepared(stmt, &res) == DuckDBError)
      {
         duckdb_destroy_result(&res);
         continue;
      }

      accumulate_import_result(
         bdata, s->dggrs, rz, n_sub, &res, fv_bufs, valid_counts,
         &sub_zones, &sz_ptr, &zone_map
      );
      duckdb_destroy_result(&res);
   }

   duckdb_destroy_prepare(&stmt);
   deletei(zone_map);
   deletei(sub_zones);

   bool any_field = false;
   for (idx_t f = 0; f < bdata->num_fields; f++)
      if (valid_counts[f] > 0) any_field = true;

   if (any_field)
   {
      Map fieldsMap = newi(Map, String_Array_FieldValue);
      for (idx_t f = 0; f < bdata->num_fields; f++)
      {
         Array payloadArr = fv_arrays[f];
         if (valid_counts[f] == n_sub)
         {
            Array dblArr = newi(Array, double);
            Array_set_size(dblArr, (uint)n_sub);
            double *dst = (double *)IPTR(dblArr, Array)->array;
            for (idx_t i = 0; i < n_sub; i++)
               dst[i] = fv_bufs[f][i].r;
            deletei(fv_arrays[f]);
            payloadArr = dblArr;
         }

         Array depthEntries = newi(Array, FieldValue);
         FieldValue *deArr;
         Array_set_size(depthEntries, 1);
         deArr = (FieldValue *)IPTR(depthEntries, Array)->array;
         deArr[0] = makeDGGSJSONDepth(bdata->depth_idx, (int)n_sub, payloadArr);

         {
            MapIterator it = { fieldsMap };
            Iterator_index((Iterator *)&it, TAp(copyString(bdata->field_names[f])), true);
            MapIterator_set_value(&it, TAp(depthEntries));
         }
      }

      FieldValue env = makeDGGSJSONBlob(dggrs_uri, zoneText, fieldsMap);
      {
         MapIterator it = { ldata->batch_map };
         Iterator_index((Iterator *)&it, TAui64(rz), true);
         MapIterator_set_value(&it, TAst(env));
      }
      deletei(fieldsMap);

      idx_t max_valid = 0;
      for (idx_t f = 0; f < bdata->num_fields; f++)
         if (valid_counts[f] > max_valid) max_valid = valid_counts[f];

      ldata->local_pkts++;
      ldata->local_cells += (size_t)max_valid;
   }
   else
   {
      for (idx_t f = 0; f < bdata->num_fields; f++)
         deletei(fv_arrays[f]);
   }

   free(fv_arrays);
   free(fv_bufs);
   free(valid_counts);
   return any_field;
}

/* Pulls values for a single root_zone in Same-DGGRS mode via zone_id lookup */
static bool import_root_same_dggrs(
   StoreImportBindData *bdata, StoreImportLocalData *ldata, DGGRSZone rz, const char *dggrs_uri
)
{
   struct CM(DGGSDataStore) *s = IPTR(ldata->store, DGGSDataStore);
   Array sub_zones = DGGRS_getSubZones(s->dggrs, rz, bdata->depth_idx);
   idx_t n_sub = sub_zones ? (idx_t)Array_get_size(sub_zones) : 0;
   const DGGRSZone *sz_ptr = n_sub > 0 ? (const DGGRSZone *)IPTR(sub_zones, Array)->array : null;

   if (n_sub == 0 || !sz_ptr)
   {
      deletei(sub_zones);
      return false;
   }

   /* Build compact query using prepared UBIGINT[] parameter ($1) + UNNEST to avoid huge SQL ASTs */
   size_t sql_cap = 512 + (size_t)bdata->num_fields * 128 + strlen(bdata->source_sql);
   char *sql = (char *)malloc(sql_cap);
   size_t pos = 0;
   idx_t i, f;

   pos += (size_t)snprintf(
      sql + pos, sql_cap - pos,
      "WITH _rz AS (SELECT unnest($1) AS zid, generate_subscripts($1, 1) - 1 AS idx) "
      "SELECT _rz.idx"
   );
   for (f = 0; f < bdata->num_fields; f++)
   {
      pos += (size_t)snprintf(
         sql + pos, sql_cap - pos, ", CAST(_src.\"%s\" AS DOUBLE)", bdata->field_names[f]
      );
   }
   pos += (size_t)snprintf(
      sql + pos, sql_cap - pos,
      " FROM _rz JOIN (%s) AS _src ON _src.\"%s\" = _rz.zid",
      bdata->source_sql, bdata->zone_col
   );

   duckdb_prepared_statement stmt = NULL;
   if (duckdb_prepare(ldata->con, sql, &stmt) == DuckDBError)
   {
      free(sql);
      duckdb_destroy_prepare(&stmt);
      deletei(sub_zones);
      return false;
   }
   free(sql);

   /* Bind sub-zone ID array as $1 */
   duckdb_logical_type t_u64 = duckdb_create_logical_type(DUCKDB_TYPE_UBIGINT);
   duckdb_value *elem_vals = (duckdb_value *)malloc((size_t)n_sub * sizeof(duckdb_value));
   for (i = 0; i < n_sub; i++)
      elem_vals[i] = duckdb_create_uint64((uint64_t)sz_ptr[i]);

   duckdb_value list_val = duckdb_create_list_value(t_u64, elem_vals, n_sub);
   for (i = 0; i < n_sub; i++)
      duckdb_destroy_value(&elem_vals[i]);
   free(elem_vals);
   duckdb_destroy_logical_type(&t_u64);
   deletei(sub_zones);

   duckdb_bind_value(stmt, 1, list_val);
   duckdb_destroy_value(&list_val);

   duckdb_result res;
   if (duckdb_execute_prepared(stmt, &res) == DuckDBError)
   {
      duckdb_destroy_result(&res);
      duckdb_destroy_prepare(&stmt);
      return false;
   }
   duckdb_destroy_prepare(&stmt);

   double **field_bufs = (double **)calloc(bdata->num_fields, sizeof(double *));
   bool *field_has_data = (bool *)calloc(bdata->num_fields, sizeof(bool));
   size_t matched_cells = 0;

   for (f = 0; f < bdata->num_fields; f++)
   {
      field_bufs[f] = (double *)malloc((size_t)n_sub * sizeof(double));
      for (i = 0; i < n_sub; i++)
         field_bufs[f][i] = NAN;
   }

   while (true)
   {
      duckdb_data_chunk chunk = duckdb_fetch_chunk(res);
      if (!chunk) break;
      idx_t rows = duckdb_data_chunk_get_size(chunk);
      if (rows > 0)
      {
         int64_t *idx_col = (int64_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(chunk, 0));
         for (f = 0; f < bdata->num_fields; f++)
         {
            duckdb_vector fv = duckdb_data_chunk_get_vector(chunk, f + 1);
            double *f_data = (double *)duckdb_vector_get_data(fv);
            uint64_t *f_val = duckdb_vector_get_validity(fv);
            idx_t r;
            for (r = 0; r < rows; r++)
            {
               int64_t raw_idx = idx_col[r];
               if (raw_idx >= 0 && (idx_t)raw_idx < n_sub && duckdb_validity_row_is_valid(f_val, r) && !isnan(f_data[r]))
               {
                  field_bufs[f][(idx_t)raw_idx] = f_data[r];
                  field_has_data[f] = true;
                  if (f == 0) matched_cells++;
               }
            }
         }
      }
      duckdb_destroy_data_chunk(&chunk);
   }
   duckdb_destroy_result(&res);

   bool any_field = false;
   for (f = 0; f < bdata->num_fields; f++)
      if (field_has_data[f]) any_field = true;

   if (any_field)
   {
      Map fieldsMap = newi(Map, String_Array_FieldValue);
      char zoneText[256];
      DGGRS_getZoneTextID(s->dggrs, rz, zoneText);

      for (f = 0; f < bdata->num_fields; f++)
      {
         Array view = newi(Array, double);
         struct CM(Array) *vArr = IPTR(view, Array);
         Array depthEntries = newi(Array, FieldValue);
         FieldValue *deArr;

         vArr->array = (void *)field_bufs[f];
         vArr->count = (uint)n_sub;
         vArr->minAllocSize = (uint)n_sub;

         Array_set_size(depthEntries, 1);
         deArr = (FieldValue *)IPTR(depthEntries, Array)->array;
         deArr[0] = makeDGGSJSONDepth(bdata->depth_idx, (int)n_sub, view);

         {
            MapIterator it = { fieldsMap };
            Iterator_index((Iterator *)&it, TAp(copyString(bdata->field_names[f])), true);
            MapIterator_set_value(&it, TAp(depthEntries));
         }

         vArr->array = null;
         vArr->count = 0;
         vArr->minAllocSize = 0;
         deletei(view);
      }

      FieldValue env = makeDGGSJSONBlob(dggrs_uri, zoneText, fieldsMap);
      {
         MapIterator it = { ldata->batch_map };
         Iterator_index((Iterator *)&it, TAui64(rz), true);
         MapIterator_set_value(&it, TAst(env));
      }
      deletei(fieldsMap);

      ldata->local_pkts++;
      ldata->local_cells += matched_cells > 0 ? matched_cells : (size_t)n_sub;
   }

   for (f = 0; f < bdata->num_fields; f++)
      free(field_bufs[f]);
   free(field_bufs);
   free(field_has_data);
   return any_field;
}

static bool is_import_meta_column(const char *cname, const char *zone_col)
{
   if (!cname || !cname[0]) return true;
   if (zone_col && strcasecmp(cname, zone_col) == 0) return true;
   return strcasecmp(cname, "zone_id") == 0 ||
          strcasecmp(cname, "zid_text") == 0 ||
          strcasecmp(cname, "root_zone") == 0 ||
          strcasecmp(cname, "rz_text") == 0 ||
          strcasecmp(cname, "depth") == 0 ||
          strcasecmp(cname, "edge_count") == 0 ||
          strcasecmp(cname, "sub_idx") == 0 ||
          strcasecmp(cname, "lat") == 0 ||
          strcasecmp(cname, "lon") == 0 ||
          strcasecmp(cname, "x") == 0 ||
          strcasecmp(cname, "y") == 0;
}

static bool probe_import_fields(
   duckdb_bind_info info, const char *source_sql, const char *zone_col,
   char ***out_fields, idx_t *out_nf
)
{
   duckdb_connection con = dggal_acquire_con();
   if (!con)
   {
      duckdb_bind_set_error(info, "No pooled connection available to probe source fields");
      return false;
   }

   size_t len = strlen(source_sql) + 64;
   char *sql = (char *)malloc(len);
   snprintf(sql, len, "SELECT * FROM (%s) AS _probe LIMIT 0", source_sql);

   duckdb_prepared_statement stmt = NULL;
   if (duckdb_prepare(con, sql, &stmt) == DuckDBError)
   {
      const char *err = duckdb_prepare_error(stmt);
      char msg[512];
      snprintf(msg, sizeof(msg), "dggal_store_import source error: %s", err ? err : "prepare failed");
      duckdb_destroy_prepare(&stmt);
      free(sql);
      dggal_release_con(con);
      duckdb_bind_set_error(info, msg);
      return false;
   }

   bind_import_std_params(stmt, null, 0, "", 0, -180.0, -90.0, 180.0, 90.0, true);

   duckdb_result res;
   if (duckdb_execute_prepared(stmt, &res) == DuckDBError)
   {
      const char *rerr = duckdb_result_error(&res);
      char msg[512];
      snprintf(msg, sizeof(msg), "dggal_store_import probe failed: %s", rerr ? rerr : "unknown error");
      duckdb_destroy_result(&res);
      duckdb_destroy_prepare(&stmt);
      free(sql);
      dggal_release_con(con);
      duckdb_bind_set_error(info, msg);
      return false;
   }

   idx_t ncols = duckdb_column_count(&res);
   char **names = (char **)calloc(ncols > 0 ? ncols : 1, sizeof(char *));
   idx_t nf = 0;
   for (idx_t c = 0; c < ncols; c++)
   {
      const char *cname = duckdb_column_name(&res, c);
      if (!is_import_meta_column(cname, zone_col))
         names[nf++] = strdup(cname);
   }
   *out_fields = names;
   *out_nf = nf;

   duckdb_destroy_result(&res);
   duckdb_destroy_prepare(&stmt);
   free(sql);
   dggal_release_con(con);

   if (*out_nf == 0)
   {
      free(*out_fields);
      *out_fields = NULL;
      duckdb_bind_set_error(info, "No data fields found in dggal_store_import source query");
      return false;
   }
   return true;
}

static void StoreImportBind(duckdb_bind_info info)
{
   if (dggal_con_pool_capacity() <= 0)
   {
      duckdb_bind_set_error(info, "Connection pool unavailable for dggal_store_import");
      return;
   }

   duckdb_value v_alias = duckdb_bind_get_parameter(info, 0);
   duckdb_value v_src = duckdb_bind_get_parameter(info, 1);
   char *alias_str = duckdb_get_varchar(v_alias);
   char *src_str = duckdb_get_varchar(v_src);
   CachedStoreEntry *entry = get_cached_entry(alias_str);
   duckdb_destroy_value(&v_alias);
   duckdb_destroy_value(&v_src);

   if (!entry || !entry->store || !IPTR(entry->store, DGGSDataStore)->dggrs)
   {
      duckdb_free(alias_str);
      duckdb_free(src_str);
      duckdb_bind_set_error(info, "Target store alias not initialized; call dggal_store_init first");
      return;
   }
   if (!src_str || strlen(src_str) == 0)
   {
      duckdb_free(alias_str);
      duckdb_free(src_str);
      duckdb_bind_set_error(info, "Source query/table cannot be empty");
      return;
   }

   DGGSDataStore st = entry->store;
   struct CM(DGGSDataStore) *s = IPTR(st, DGGSDataStore);
   int store_depth = get_store_depth(s);
   int target_lvl = get_store_max_level(s);
   bool has_bbox = false;
   GeoExtent bbox = wholeWorld;
   char *zone_col = strdup("zone_id");

   duckdb_value v_zcol = duckdb_bind_get_named_parameter(info, "zone_col");
   if (v_zcol)
   {
      if (!duckdb_is_null_value(v_zcol))
      {
         char *zc = duckdb_get_varchar(v_zcol);
         if (zc && strlen(zc) > 0)
         {
            free(zone_col);
            zone_col = strdup(zc);
         }
         if (zc) duckdb_free(zc);
      }
      duckdb_destroy_value(&v_zcol);
   }

   duckdb_value v_bbox = duckdb_bind_get_named_parameter(info, "bbox");
   if (v_bbox)
   {
      if (!duckdb_is_null_value(v_bbox) && duckdb_get_list_size(v_bbox) >= 4)
      {
         duckdb_value c0 = duckdb_get_list_child(v_bbox, 0);
         duckdb_value c1 = duckdb_get_list_child(v_bbox, 1);
         duckdb_value c2 = duckdb_get_list_child(v_bbox, 2);
         duckdb_value c3 = duckdb_get_list_child(v_bbox, 3);
         bbox.ll.lat = Degrees(duckdb_get_double(c0));
         bbox.ll.lon = Degrees(duckdb_get_double(c1));
         bbox.ur.lat = Degrees(duckdb_get_double(c2));
         bbox.ur.lon = Degrees(duckdb_get_double(c3));
         has_bbox = true;
         duckdb_destroy_value(&c0);
         duckdb_destroy_value(&c1);
         duckdb_destroy_value(&c2);
         duckdb_destroy_value(&c3);
      }
      duckdb_destroy_value(&v_bbox);
   }

   char *source_sql = null;
   {
      const char *p = src_str;
      while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
      if (strncasecmp(p, "SELECT", 6) == 0 || strncasecmp(p, "WITH", 4) == 0 || strncasecmp(p, "FROM", 4) == 0)
         source_sql = strdup(src_str);
      else
      {
         size_t len = strlen(src_str) + 32;
         source_sql = (char *)malloc(len);
         snprintf(source_sql, len, "SELECT * FROM %s", src_str);
      }
   }

   idx_t nf = 0;
   char **field_names = null;
   duckdb_value v_fields = duckdb_bind_get_named_parameter(info, "fields");
   if (v_fields && !duckdb_is_null_value(v_fields))
   {
      nf = duckdb_get_list_size(v_fields);
      if (nf > 0)
      {
         field_names = (char **)calloc(nf, sizeof(char *));
         for (idx_t j = 0; j < nf; j++)
         {
            duckdb_value elem = duckdb_get_list_child(v_fields, j);
            char *fs = duckdb_get_varchar(elem);
            field_names[j] = fs ? strdup(fs) : strdup("");
            if (fs) duckdb_free(fs);
            duckdb_destroy_value(&elem);
         }
      }
   }
   else if (s->fields && Array_get_size(s->fields) > 0)
   {
      nf = (idx_t)Array_get_size(s->fields);
      const char **f_arr = (const char **)IPTR(s->fields, Array)->array;
      field_names = (char **)calloc(nf, sizeof(char *));
      for (idx_t j = 0; j < nf; j++)
         field_names[j] = f_arr[j] ? strdup(f_arr[j]) : strdup("");
   }
   if (v_fields) duckdb_destroy_value(&v_fields);

   if (nf == 0 && !probe_import_fields(info, source_sql, zone_col, &field_names, &nf))
   {
      free(source_sql);
      free(zone_col);
      duckdb_free(alias_str);
      duckdb_free(src_str);
      return;
   }

   duckdb_logical_type t_i64 = duckdb_create_logical_type(DUCKDB_TYPE_BIGINT);
   duckdb_bind_add_result_column(info, "packages_written", t_i64);
   duckdb_bind_add_result_column(info, "packets_written", t_i64);
   duckdb_bind_add_result_column(info, "cells_written", t_i64);
   duckdb_destroy_logical_type(&t_i64);

   int root_lvl = target_lvl - store_depth;
   if (root_lvl < 0) root_lvl = 0;
   int depth_idx = target_lvl - root_lvl;
   if (depth_idx < 0) depth_idx = 0;

   Array bases_arr = DGGSDataStore_listBases(st, root_lvl, false, has_bbox ? &bbox : null);
   idx_t b_cnt = bases_arr ? (idx_t)Array_get_size(bases_arr) : 0;
   StorePkgGroup *pkgs = null;
   idx_t pkg_count = 0;
   idx_t root_count = 0;

   if (b_cnt > 0)
   {
      BaseZoneEntry *bases = (BaseZoneEntry *)IPTR(bases_arr, Array)->array;
      pkgs = (StorePkgGroup *)calloc(b_cnt, sizeof(StorePkgGroup));
      for (idx_t b = 0; b < b_cnt; b++)
      {
         Array r_arr = DGGSDataStore_listRootsForBase(
            st, bases[b].baseZone, root_lvl, false, has_bbox ? &bbox : null
         );
         idx_t r_cnt = r_arr ? (idx_t)Array_get_size(r_arr) : 0;
         if (r_cnt > 0)
         {
            const DGGRSZone *r_src = (const DGGRSZone *)IPTR(r_arr, Array)->array;
            String pkg = DGGSDataStore_compute_package_path_for_root_zone(
               st, r_src[0], bases[b].baseAncestors
            );
            if (pkg)
            {
               pkgs[pkg_count].pkg_path = strdup(pkg);
               pkgs[pkg_count].zones = (DGGRSZone *)malloc(r_cnt * sizeof(DGGRSZone));
               memcpy(pkgs[pkg_count].zones, r_src, r_cnt * sizeof(DGGRSZone));
               pkgs[pkg_count].count = r_cnt;
               atomic_init(&pkgs[pkg_count].next_zone, 0);
               pkg_count++;
               root_count += r_cnt;
               delete(pkg);
            }
         }
         deletei(r_arr);
         deletei(bases[b].baseAncestors);
      }
   }
   deletei(bases_arr);

   StoreImportBindData *bdata = (StoreImportBindData *)calloc(1, sizeof(StoreImportBindData));
   bdata->store = st;
   bdata->root_path = strdup(entry->root_path);
   bdata->col_name = strdup(entry->col_name);
   bdata->source_sql = source_sql;
   bdata->zone_col = zone_col;
   bdata->has_bbox = has_bbox;
   bdata->clip_bbox = bbox;
   bdata->pkgs = pkgs;
   bdata->pkg_count = pkg_count;
   bdata->root_count = root_count;
   bdata->target_lvl = target_lvl;
   bdata->depth_idx = depth_idx;
   bdata->num_fields = nf;
   bdata->field_names = field_names;
   bdata->mode = IMPORT_MODE_ZONE_ID;

   duckdb_free(alias_str);
   duckdb_free(src_str);
   duckdb_bind_set_cardinality(info, root_count * 60000, false);
   duckdb_bind_set_bind_data(info, bdata, destroy_import_bind);
}

static void StoreImportGlobalInit(duckdb_init_info info)
{
   StoreImportBindData *bdata = (StoreImportBindData *)duckdb_init_get_bind_data(info);
   StoreImportGlobalData *gdata = (StoreImportGlobalData *)calloc(1, sizeof(StoreImportGlobalData));
   idx_t n_cpus = get_num_cpus();
   idx_t pool_cap = (idx_t)dggal_con_pool_capacity();
   idx_t max_threads = 1;

   if (n_cpus < 1) n_cpus = 1;
   if (pool_cap > 0 && n_cpus > pool_cap) n_cpus = pool_cap;

   atomic_init(&gdata->pkg_cursor, 0);
   atomic_flag_clear(&gdata->fields_computed);
   gdata->col_count = duckdb_init_get_column_count(info);
   if (gdata->col_count > 0)
   {
      gdata->col_ids = (idx_t *)malloc(gdata->col_count * sizeof(idx_t));
      for (idx_t i = 0; i < gdata->col_count; i++)
         gdata->col_ids[i] = duckdb_init_get_column_index(info, i);
   }

   if (bdata && bdata->root_count > 0)
   {
      idx_t work = bdata->pkg_count >= 4 ? bdata->pkg_count : bdata->root_count;
      max_threads = work < n_cpus ? work : n_cpus;
   }
   gdata->num_workers = max_threads;
   duckdb_init_set_max_threads(info, max_threads);
   duckdb_init_set_init_data(info, gdata, destroy_import_global);

   gdata->store = bdata->store;
}

static void StoreImportLocalInit(duckdb_init_info info)
{
   StoreImportBindData *bdata = (StoreImportBindData *)duckdb_init_get_bind_data(info);
   StoreImportLocalData *ldata = (StoreImportLocalData *)calloc(1, sizeof(StoreImportLocalData));

   ldata->cur_pkg = (idx_t)-1;
   ldata->cur_zone_idx = 0;
   ldata->started = false;
   ldata->counted = false;

   if (bdata && bdata->store && dggal_con_pool_capacity() > 0)
      ldata->con = dggal_acquire_con();

   duckdb_init_set_init_data(info, ldata, destroy_import_local);
}


static bool store_import_next_root(
   StoreImportBindData *bdata, StoreImportGlobalData *gdata, StoreImportLocalData *ldata,
   DGGRSZone *out_rz, const char **out_pkg_path
)
{
   bool single_pkg_mode = bdata->pkg_count < gdata->num_workers;

   if (single_pkg_mode)
   {
      idx_t p;
      for (p = 0; p < bdata->pkg_count; p++)
      {
         idx_t z = (idx_t)atomic_fetch_add(&bdata->pkgs[p].next_zone, 1);
         if (z < bdata->pkgs[p].count)
         {
            if (ldata->cur_pkg != p)
            {
               flush_import_batch(bdata, ldata);
               ldata->cur_pkg = p;
               ldata->batch_pkg_path = strdup(bdata->pkgs[p].pkg_path);
               ldata->batch_base_zone = bdata->pkgs[p].zones[0];
               ldata->batch_map = newi(Map, DGGRSZone_FieldValue);
            }
            *out_rz = bdata->pkgs[p].zones[z];
            *out_pkg_path = bdata->pkgs[p].pkg_path;
            return true;
         }
      }
      flush_import_batch(bdata, ldata);
      ldata->cur_pkg = bdata->pkg_count;
      return false;
   }

   while (true)
   {
      if (ldata->cur_pkg < bdata->pkg_count && ldata->cur_zone_idx < ldata->zone_end)
      {
         *out_rz = bdata->pkgs[ldata->cur_pkg].zones[ldata->cur_zone_idx++];
         *out_pkg_path = bdata->pkgs[ldata->cur_pkg].pkg_path;
         return true;
      }

      flush_import_batch(bdata, ldata);

      ldata->cur_pkg = (idx_t)atomic_fetch_add(&gdata->pkg_cursor, 1);
      if (ldata->cur_pkg >= bdata->pkg_count)
         return false;

      ldata->cur_zone_idx = 0;
      ldata->zone_end = bdata->pkgs[ldata->cur_pkg].count;
      if (ldata->cur_zone_idx < ldata->zone_end)
      {
         ldata->batch_pkg_path = strdup(bdata->pkgs[ldata->cur_pkg].pkg_path);
         ldata->batch_base_zone = bdata->pkgs[ldata->cur_pkg].zones[0];
         ldata->batch_map = newi(Map, DGGRSZone_FieldValue);
      }
   }
}

static void StoreImportScan(duckdb_function_info info, duckdb_data_chunk output)
{
   StoreImportBindData *bdata = (StoreImportBindData *)duckdb_function_get_bind_data(info);
   StoreImportGlobalData *gdata = (StoreImportGlobalData *)duckdb_function_get_init_data(info);
   StoreImportLocalData *ldata = (StoreImportLocalData *)duckdb_function_get_local_init_data(info);

   if (!bdata || !gdata || !ldata || !bdata->store || !ldata->con || bdata->pkg_count == 0)
   {
      duckdb_data_chunk_set_size(output, 0);
      return;
   }

   struct CM(DGGSDataStore) *s = IPTR(bdata->store, DGGSDataStore);
   char dggrs_uri[128];
   snprintf(dggrs_uri, sizeof(dggrs_uri), "[ogc-dggrs:%s]", get_store_dggrs_name(s));

   DGGRSZone rz = nullZone;
   const char *pkg_path = null;

   while (store_import_next_root(bdata, gdata, ldata, &rz, &pkg_path))
   {
      if (import_root_query(bdata, ldata, rz, dggrs_uri))
      {
         int64_t pkgs_out = (int64_t)ldata->local_pkgs;
         int64_t pkts_out = (int64_t)ldata->local_pkts;
         int64_t cells_out = (int64_t)ldata->local_cells;
         ldata->local_pkgs = 0;
         ldata->local_pkts = 0;
         ldata->local_cells = 0;

         duckdb_data_chunk_set_size(output, 1);
         for (idx_t c = 0; c < gdata->col_count; c++)
         {
            idx_t orig_col = gdata->col_ids[c];
            int64_t *dst = (int64_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(output, c));
            if (orig_col == 0) dst[0] = pkgs_out;
            else if (orig_col == 1) dst[0] = pkts_out;
            else if (orig_col == 2) dst[0] = cells_out;
         }
         return;
      }
   }

   flush_import_batch(bdata, ldata);

   if (ldata->local_pkgs > 0 || ldata->local_pkts > 0 || ldata->local_cells > 0)
   {
      int64_t pkgs_out = (int64_t)ldata->local_pkgs;
      int64_t pkts_out = (int64_t)ldata->local_pkts;
      int64_t cells_out = (int64_t)ldata->local_cells;
      ldata->local_pkgs = 0;
      ldata->local_pkts = 0;
      ldata->local_cells = 0;

      duckdb_data_chunk_set_size(output, 1);
      for (idx_t c = 0; c < gdata->col_count; c++)
      {
         idx_t orig_col = gdata->col_ids[c];
         int64_t *dst = (int64_t *)duckdb_vector_get_data(duckdb_data_chunk_get_vector(output, c));
         if (orig_col == 0) dst[0] = pkgs_out;
         else if (orig_col == 1) dst[0] = pkts_out;
         else if (orig_col == 2) dst[0] = cells_out;
      }
      return;
   }

   if (!atomic_flag_test_and_set(&gdata->fields_computed))
   {
      int i;

      if (!s->fields || !IPTR(s->fields, Array)->count)
         DGGSDataStore__compute_fields(bdata->store);

      for (i = 0; i < g_store_cache_count; i++)
      {
         if (strcmp(g_store_cache[i].root_path, bdata->root_path) == 0 &&
             strcmp(g_store_cache[i].col_name, bdata->col_name) == 0 &&
             g_store_cache[i].store)
         {
            DGGSDataStore__compute_fields(g_store_cache[i].store);
         }
      }
   }
   duckdb_data_chunk_set_size(output, 0);
}

static void FnStoreRebuildOverviews(duckdb_function_info info, duckdb_data_chunk input, duckdb_vector output)
{
   idx_t count = duckdb_data_chunk_get_size(input);
   duckdb_vector vAlias = duckdb_data_chunk_get_vector(input, 0);
   duckdb_string_t *dAlias = (duckdb_string_t *)duckdb_vector_get_data(vAlias);
   bool *outData = (bool *)duckdb_vector_get_data(output);
   idx_t i;

   for (i = 0; i < count; i++)
   {
      CachedStoreEntry *entry = get_cached_entry_n(
         duckdb_string_t_data(&dAlias[i]), duckdb_string_t_length(dAlias[i])
      );
      if (entry && entry->store && IPTR(entry->store, DGGSDataStore)->dggrs)
      {
         DGGSDataStore_aggregateOverviews(entry->store);
         outData[i] = true;
      }
      else
         outData[i] = false;
   }
}

void RegisterDggalStoreFunctions(duckdb_connection connection)
{
   duckdb_logical_type t_str = duckdb_create_logical_type(DUCKDB_TYPE_VARCHAR);
   duckdb_logical_type t_u64 = duckdb_create_logical_type(DUCKDB_TYPE_UBIGINT);
   duckdb_logical_type t_int = duckdb_create_logical_type(DUCKDB_TYPE_INTEGER);
   duckdb_logical_type t_dbl = duckdb_create_logical_type(DUCKDB_TYPE_DOUBLE);
   duckdb_logical_type t_bool = duckdb_create_logical_type(DUCKDB_TYPE_BOOLEAN);
   duckdb_logical_type t_str_list = duckdb_create_list_type(t_str);
   duckdb_logical_type t_dbl_list = duckdb_create_list_type(t_dbl);

   // dggal_store_init(alias, data_root, collection, dggrs, depth, max_refinement_level, group_size, title, description)
   {
      duckdb_scalar_function fn = duckdb_create_scalar_function();
      duckdb_scalar_function_set_name(fn, "dggal_store_init");
      duckdb_scalar_function_add_parameter(fn, t_str);
      duckdb_scalar_function_add_parameter(fn, t_str);
      duckdb_scalar_function_add_parameter(fn, t_str);
      duckdb_scalar_function_add_parameter(fn, t_str);
      duckdb_scalar_function_add_parameter(fn, t_int);
      duckdb_scalar_function_add_parameter(fn, t_int);
      duckdb_scalar_function_add_parameter(fn, t_int);
      duckdb_scalar_function_add_parameter(fn, t_str);
      duckdb_scalar_function_add_parameter(fn, t_str);
      duckdb_scalar_function_set_return_type(fn, t_bool);
      duckdb_scalar_function_set_special_handling(fn);
      duckdb_scalar_function_set_function(fn, FnStoreInit);
      duckdb_register_scalar_function(connection, fn);
      duckdb_destroy_scalar_function(&fn);
   }

   // dggal_store_info(alias)
   duckdb_logical_type p_info[1] = { t_str };
   duckdb_logical_type st_info = duckdb_create_struct_type(
      (duckdb_logical_type[]){ t_str, t_int, t_int, t_bool, t_str_list },
      (const char *[]){ "dggrs", "depth", "max_level", "is_vector", "fields" }, 5
   );
   dggal_reg_fn(connection, "dggal_store_info", p_info, 1, st_info, FnStoreInfo);

   // dggal_store_write(alias, root_zone, field_name, values)
   duckdb_logical_type p_write[4] = { t_str, t_u64, t_str, t_dbl_list };
   dggal_reg_fn(connection, "dggal_store_write", p_write, 4, t_bool, FnStoreWrite);

   // dggal_store_read(alias, level := ..., root_zone := ..., fields := ..., bbox := ...)
   duckdb_table_function tf = duckdb_create_table_function();
   duckdb_table_function_set_name(tf, "dggal_store_read");
   duckdb_table_function_add_parameter(tf, t_str);
   duckdb_table_function_add_named_parameter(tf, "level", t_int);
   duckdb_table_function_add_named_parameter(tf, "root_zone", t_u64);
   duckdb_table_function_add_named_parameter(tf, "fields", t_str_list);
   duckdb_table_function_add_named_parameter(tf, "bbox", t_dbl_list);
   duckdb_table_function_add_named_parameter(tf, "packets", t_bool);
   duckdb_table_function_supports_projection_pushdown(tf, true);
   duckdb_table_function_set_bind(tf, StoreReadBind);
   duckdb_table_function_set_init(tf, StoreReadGlobalInit);
   duckdb_table_function_set_local_init(tf, StoreReadLocalInit);
   duckdb_table_function_set_function(tf, StoreReadScan);
   duckdb_register_table_function(connection, tf);
   duckdb_destroy_table_function(&tf);

   duckdb_destroy_logical_type(&st_info);
   duckdb_destroy_logical_type(&t_str);
   duckdb_destroy_logical_type(&t_u64);
   duckdb_destroy_logical_type(&t_int);
   duckdb_destroy_logical_type(&t_dbl);
   duckdb_destroy_logical_type(&t_bool);
   duckdb_destroy_logical_type(&t_str_list);
   duckdb_destroy_logical_type(&t_dbl_list);

   {
      duckdb_table_function tf_roots = duckdb_create_table_function();
      duckdb_logical_type t_str = duckdb_create_logical_type(DUCKDB_TYPE_VARCHAR);
      duckdb_logical_type t_i32 = duckdb_create_logical_type(DUCKDB_TYPE_INTEGER);
      duckdb_logical_type t_dbl = duckdb_create_logical_type(DUCKDB_TYPE_DOUBLE);
      duckdb_logical_type t_dbl_list = duckdb_create_list_type(t_dbl);
      duckdb_logical_type t_bool = duckdb_create_logical_type(DUCKDB_TYPE_BOOLEAN);

      duckdb_table_function_set_name(tf_roots, "dggal_store_list_roots");
      duckdb_table_function_add_parameter(tf_roots, t_str);
      duckdb_table_function_add_named_parameter(tf_roots, "level", t_i32);
      duckdb_table_function_add_named_parameter(tf_roots, "bbox", t_dbl_list);
      duckdb_table_function_add_named_parameter(tf_roots, "existing", t_bool);

      duckdb_table_function_set_bind(tf_roots, StoreListRootsBind);
      duckdb_table_function_set_init(tf_roots, StoreListRootsGlobalInit);
      duckdb_table_function_set_local_init(tf_roots, StoreListRootsLocalInit);
      duckdb_table_function_set_function(tf_roots, StoreListRootsScan);
      duckdb_table_function_supports_projection_pushdown(tf_roots, true);

      duckdb_register_table_function(connection, tf_roots);

      duckdb_destroy_logical_type(&t_str);
      duckdb_destroy_logical_type(&t_i32);
      duckdb_destroy_logical_type(&t_dbl);
      duckdb_destroy_logical_type(&t_dbl_list);
      duckdb_destroy_logical_type(&t_bool);
      duckdb_destroy_table_function(&tf_roots);
   }

   // dggal_store_import(alias, source, bbox := ..., fields := ..., zone_col := ...)
   {
      duckdb_table_function tf_imp = duckdb_create_table_function();
      duckdb_logical_type t_s = duckdb_create_logical_type(DUCKDB_TYPE_VARCHAR);
      duckdb_logical_type t_d = duckdb_create_logical_type(DUCKDB_TYPE_DOUBLE);
      duckdb_logical_type t_dl = duckdb_create_list_type(t_d);
      duckdb_logical_type t_sl = duckdb_create_list_type(t_s);

      duckdb_table_function_set_name(tf_imp, "dggal_store_import");
      duckdb_table_function_add_parameter(tf_imp, t_s);
      duckdb_table_function_add_parameter(tf_imp, t_s);
      duckdb_table_function_add_named_parameter(tf_imp, "bbox", t_dl);
      duckdb_table_function_add_named_parameter(tf_imp, "fields", t_sl);
      duckdb_table_function_add_named_parameter(tf_imp, "zone_col", t_s);

      duckdb_table_function_set_bind(tf_imp, StoreImportBind);
      duckdb_table_function_set_init(tf_imp, StoreImportGlobalInit);
      duckdb_table_function_set_local_init(tf_imp, StoreImportLocalInit);
      duckdb_table_function_set_function(tf_imp, StoreImportScan);

      duckdb_register_table_function(connection, tf_imp);

      duckdb_destroy_logical_type(&t_s);
      duckdb_destroy_logical_type(&t_d);
      duckdb_destroy_logical_type(&t_dl);
      duckdb_destroy_logical_type(&t_sl);
      duckdb_destroy_table_function(&tf_imp);
   }

   {
      duckdb_scalar_function fn = duckdb_create_scalar_function();
      duckdb_logical_type t_str = duckdb_create_logical_type(DUCKDB_TYPE_VARCHAR);
      duckdb_logical_type t_bool = duckdb_create_logical_type(DUCKDB_TYPE_BOOLEAN);
      duckdb_scalar_function_set_name(fn, "dggal_store_rebuild_overviews");
      duckdb_scalar_function_add_parameter(fn, t_str);
      duckdb_scalar_function_set_return_type(fn, t_bool);
      duckdb_scalar_function_set_function(fn, FnStoreRebuildOverviews);
      duckdb_register_scalar_function(connection, fn);
      duckdb_destroy_logical_type(&t_str);
      duckdb_destroy_logical_type(&t_bool);
      duckdb_destroy_scalar_function(&fn);
   }
}
