#include <sqlite3.h>

#include <cstring>

int main() {
  sqlite3* db = nullptr;
  if (sqlite3_open(":memory:", &db) != SQLITE_OK) return 1;
  int rc = 0;
  sqlite3_stmt* st = nullptr;

  if (sqlite3_exec(db, "CREATE TABLE t(id INTEGER PRIMARY KEY, name TEXT);"
                       "INSERT INTO t(name) VALUES('alpha'),('beta'),('gamma');",
                   nullptr, nullptr, nullptr) != SQLITE_OK) {
    rc = 2;
  } else if (sqlite3_prepare_v2(db, "SELECT id, name FROM t WHERE id >= ? ORDER BY id", -1, &st, nullptr) !=
             SQLITE_OK) {
    rc = 3;
  } else {
    sqlite3_bind_int(st, 1, 2);
    if (sqlite3_step(st) != SQLITE_ROW || sqlite3_column_int(st, 0) != 2 ||
        std::strcmp(reinterpret_cast<const char*>(sqlite3_column_text(st, 1)), "beta") != 0)
      rc = 4;
    else if (sqlite3_step(st) != SQLITE_ROW || sqlite3_column_int(st, 0) != 3 ||
             std::strcmp(reinterpret_cast<const char*>(sqlite3_column_text(st, 1)), "gamma") != 0)
      rc = 5;
    else if (sqlite3_step(st) != SQLITE_DONE)
      rc = 6;
  }
  sqlite3_finalize(st);
  if (rc == 0 && sqlite3_exec(db, "SELECT * FROM missing", nullptr, nullptr, nullptr) == SQLITE_OK) rc = 7;
  sqlite3_close(db);
  return rc;
}
