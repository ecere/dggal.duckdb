#include <dggal.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>

#include "duckdb_extension.h"

DUCKDB_EXTENSION_EXTERN

DGGRS dggal_get_cached_dggrs(const char *name, idx_t len);

void dggal_reg_fn(duckdb_connection con, const char *name, duckdb_logical_type *params, idx_t n_params, duckdb_logical_type ret, duckdb_scalar_function_t cb);

typedef struct {
   DGGRS dggrs;
   DGGRSZone root_zone;
   int depth;
   int32_t edge_count;
   idx_t total_count;
   double scale;
   double u0[3];
   double east[3];
   double north[3];
} PatchTemplateBindData;

typedef struct {
   idx_t offset;
   idx_t col_count;
   idx_t *col_ids;
   bool need_coords;
   Array centroids;
} PatchTemplateInitData;

static void destroy_patch_template_bind(void *data)
{
   free(data);
}

static void destroy_patch_template_init(void *data)
{
   PatchTemplateInitData *idata = (PatchTemplateInitData *)data;
   if (!idata) return;
   if (idata->centroids) deletei(idata->centroids);
   free(idata->col_ids);
   free(idata);
}

static void PatchTemplateBind(duckdb_bind_info info)
{
   duckdb_value v_dggrs = duckdb_bind_get_parameter(info, 0);
   duckdb_value v_rz = duckdb_bind_get_parameter(info, 1);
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
      duckdb_bind_set_error(info, "Unknown DGGRS in dggal_patch_template");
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
            duckdb_bind_set_error(info, "Invalid text zone ID in dggal_patch_template");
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
      duckdb_bind_set_error(info, "Depth must be >= 0 in dggal_patch_template");
      return;
   }

   duckdb_logical_type t_i32 = duckdb_create_logical_type(DUCKDB_TYPE_INTEGER);
   duckdb_logical_type t_dbl = duckdb_create_logical_type(DUCKDB_TYPE_DOUBLE);

   duckdb_bind_add_result_column(info, "edge_count", t_i32); // col 0
   duckdb_bind_add_result_column(info, "sub_idx", t_i32);    // col 1
   duckdb_bind_add_result_column(info, "local_x", t_dbl);    // col 2
   duckdb_bind_add_result_column(info, "local_y", t_dbl);    // col 3
   duckdb_bind_add_result_column(info, "local_r2", t_dbl);   // col 4

   duckdb_destroy_logical_type(&t_i32);
   duckdb_destroy_logical_type(&t_dbl);

   PatchTemplateBindData *bdata = (PatchTemplateBindData *)calloc(1, sizeof(PatchTemplateBindData));
   bdata->dggrs = dggrs;
   bdata->root_zone = rz;
   bdata->depth = depth;

   if (rz != nullZone)
   {
      GeoPoint c0 = { 0 };
      int level = DGGRS_getZoneLevel(dggrs, rz);
      int ratio = DGGRS_getRefinementRatio(dggrs);
      double lat0, lon0, sinLat0, cosLat0, sinLon0, cosLon0;

      bdata->edge_count = (int32_t)DGGRS_countZoneEdges(dggrs, rz);
      bdata->total_count = (idx_t)DGGRS_countSubZones(dggrs, rz, depth);
      bdata->scale = pow(sqrt((double)(ratio > 0 ? ratio : 1)), (double)level);

      DGGRS_getZoneWGS84Centroid(dggrs, rz, &c0);
      lat0 = (double)c0.lat;
      lon0 = (double)c0.lon;
      sinLat0 = sin(lat0);
      cosLat0 = cos(lat0);
      sinLon0 = sin(lon0);
      cosLon0 = cos(lon0);

      bdata->u0[0] = cosLat0 * cosLon0;
      bdata->u0[1] = cosLat0 * sinLon0;
      bdata->u0[2] = sinLat0;

      bdata->east[0] = -sinLon0;
      bdata->east[1] =  cosLon0;
      bdata->east[2] =  0.0;

      bdata->north[0] = -sinLat0 * cosLon0;
      bdata->north[1] = -sinLat0 * sinLon0;
      bdata->north[2] =  cosLat0;
   }

   duckdb_bind_set_bind_data(info, bdata, destroy_patch_template_bind);
}

static void PatchTemplateInit(duckdb_init_info info)
{
   PatchTemplateBindData *bdata = (PatchTemplateBindData *)duckdb_init_get_bind_data(info);
   PatchTemplateInitData *idata = (PatchTemplateInitData *)calloc(1, sizeof(PatchTemplateInitData));

   idata->col_count = duckdb_init_get_column_count(info);
   if (idata->col_count > 0)
   {
      idata->col_ids = (idx_t *)malloc(idata->col_count * sizeof(idx_t));
      for (idx_t i = 0; i < idata->col_count; i++)
      {
         idx_t cid = duckdb_init_get_column_index(info, i);
         idata->col_ids[i] = cid;
         if (cid == 2 || cid == 3 || cid == 4)
            idata->need_coords = true;
      }
   }

   if (bdata && bdata->total_count > 0 && idata->need_coords)
      idata->centroids = DGGRS_getSubZoneWGS84Centroids(bdata->dggrs, bdata->root_zone, bdata->depth);

   duckdb_init_set_max_threads(info, 1);
   duckdb_init_set_init_data(info, idata, destroy_patch_template_init);
}

static void PatchTemplateScan(duckdb_function_info info, duckdb_data_chunk output)
{
   PatchTemplateBindData *bdata = (PatchTemplateBindData *)duckdb_function_get_bind_data(info);
   PatchTemplateInitData *idata = (PatchTemplateInitData *)duckdb_function_get_init_data(info);

   if (!bdata || !idata || idata->offset >= bdata->total_count)
   {
      duckdb_data_chunk_set_size(output, 0);
      return;
   }

   idx_t vec_cap = duckdb_vector_size();
   idx_t rem = bdata->total_count - idata->offset;
   idx_t chunk_n = rem < vec_cap ? rem : vec_cap;
   idx_t off = idata->offset;

   const GeoPoint *pts = idata->centroids ? (const GeoPoint *)IPTR(idata->centroids, Array)->array : null;
   double *out_x = null, *out_y = null, *out_r2 = null;

   duckdb_data_chunk_set_size(output, chunk_n);

   for (idx_t c = 0; c < idata->col_count; c++)
   {
      idx_t orig_col = idata->col_ids[c];
      duckdb_vector out_v = duckdb_data_chunk_get_vector(output, c);

      if (orig_col == 0)
      {
         int32_t *dst = (int32_t *)duckdb_vector_get_data(out_v);
         int32_t ec = bdata->edge_count;
         for (idx_t i = 0; i < chunk_n; i++) dst[i] = ec;
      }
      else if (orig_col == 1)
      {
         int32_t *dst = (int32_t *)duckdb_vector_get_data(out_v);
         for (idx_t i = 0; i < chunk_n; i++) dst[i] = (int32_t)(off + i);
      }
      else if (orig_col == 2) out_x = (double *)duckdb_vector_get_data(out_v);
      else if (orig_col == 3) out_y = (double *)duckdb_vector_get_data(out_v);
      else if (orig_col == 4) out_r2 = (double *)duckdb_vector_get_data(out_v);
   }

   if (out_x || out_y || out_r2)
   {
      const double *u0 = bdata->u0, *east = bdata->east, *north = bdata->north;
      const double scale = bdata->scale, scale2 = scale * scale;

      for (idx_t i = 0; i < chunk_n; i++)
      {
         if (pts)
         {
            double lat = (double)pts[off + i].lat;
            double lon = (double)pts[off + i].lon;
            double cosLat = cos(lat);
            double ux = cosLat * cos(lon);
            double uy = cosLat * sin(lon);
            double uz = sin(lat);

            double dot = ux * u0[0] + uy * u0[1] + uz * u0[2];
            if (dot > 1.0) dot = 1.0;
            else if (dot < -1.0) dot = -1.0;

            double psi = acos(dot);
            double sin_psi = sin(psi);
            double factor = (sin_psi > 1e-12) ? (scale * psi / sin_psi) : scale;

            double tx = ux - dot * u0[0];
            double ty = uy - dot * u0[1];
            double tz = uz - dot * u0[2];

            if (out_x)  out_x[i]  = factor * (tx * east[0]  + ty * east[1]  + tz * east[2]);
            if (out_y)  out_y[i]  = factor * (tx * north[0] + ty * north[1] + tz * north[2]);
            if (out_r2) out_r2[i] = scale2 * psi * psi;
         }
         else
         {
            if (out_x)  out_x[i]  = 0.0;
            if (out_y)  out_y[i]  = 0.0;
            if (out_r2) out_r2[i] = 0.0;
         }
      }
   }

   idata->offset += chunk_n;
}

void RegisterDggalPatchTemplateFunction(duckdb_connection connection)
{
   duckdb_table_function tf = duckdb_create_table_function();
   duckdb_logical_type t_str = duckdb_create_logical_type(DUCKDB_TYPE_VARCHAR);
   duckdb_logical_type t_any = duckdb_create_logical_type(DUCKDB_TYPE_ANY);
   duckdb_logical_type t_i32 = duckdb_create_logical_type(DUCKDB_TYPE_INTEGER);

   duckdb_table_function_set_name(tf, "dggal_patch_template");
   duckdb_table_function_add_parameter(tf, t_str);
   duckdb_table_function_add_parameter(tf, t_any);
   duckdb_table_function_add_parameter(tf, t_i32);
   duckdb_table_function_supports_projection_pushdown(tf, true);
   duckdb_table_function_set_bind(tf, PatchTemplateBind);
   duckdb_table_function_set_init(tf, PatchTemplateInit);
   duckdb_table_function_set_function(tf, PatchTemplateScan);

   duckdb_register_table_function(connection, tf);

   duckdb_destroy_logical_type(&t_str);
   duckdb_destroy_logical_type(&t_any);
   duckdb_destroy_logical_type(&t_i32);
   duckdb_destroy_table_function(&tf);
}
