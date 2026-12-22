#include "duckdb_extension.h"

bool dggal_common_init(duckdb_connection connection);

DUCKDB_EXTENSION_ENTRYPOINT(duckdb_connection connection, duckdb_extension_info info, struct duckdb_extension_access *access) {
	return dggal_common_init(connection);
}
