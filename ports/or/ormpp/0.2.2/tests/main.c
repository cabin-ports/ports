#include <sqlite3.h>

int main(void) {
  sqlite3 *db = 0;
  sqlite3_stmt *stmt = 0;
  int ok = sqlite3_open(":memory:", &db) == SQLITE_OK &&
           sqlite3_prepare_v2(db, "SELECT ?1 * 2", -1, &stmt, 0) == SQLITE_OK &&
           sqlite3_bind_int(stmt, 1, 21) == SQLITE_OK &&
           sqlite3_step(stmt) == SQLITE_ROW &&
           sqlite3_column_int(stmt, 0) == 42 &&
           sqlite3_step(stmt) == SQLITE_DONE;
  sqlite3_finalize(stmt);
  sqlite3_close(db);
  return !ok;
}
