#include <sqlite3.h>

#include <cmath>
#include <cstring>

// The first column of a one-row query as a double; NaN when the query fails,
// as one naming a function the build leaves out does ("no such function").
static double scalar(sqlite3* db, const char* sql) {
  sqlite3_stmt* st = nullptr;
  double value = std::nan("");
  if (sqlite3_prepare_v2(db, sql, -1, &st, nullptr) == SQLITE_OK && sqlite3_step(st) == SQLITE_ROW)
    value = sqlite3_column_double(st, 0);
  sqlite3_finalize(st);
  return value;
}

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

  // The math functions and percentile aggregates, on in upstream's builds by default.
  if (rc == 0 && (scalar(db, "SELECT pow(2, 10)") != 1024.0 || scalar(db, "SELECT sqrt(144)") != 12.0 ||
                  scalar(db, "SELECT floor(-1.5)") != -2.0 || scalar(db, "SELECT mod(7, 3)") != 1.0))
    rc = 8;
  if (rc == 0 && (scalar(db, "SELECT median(id) FROM t") != 2.0 ||
                  scalar(db, "SELECT percentile(id, 25) FROM t") != 1.5 ||
                  scalar(db, "SELECT percentile_disc(id, 0.75) FROM t") != 2.0))
    rc = 9;

#if defined(_MSC_VER) && !defined(__clang__)
  // The extensions Makefile.msc, upstream's build for MSVC, also compiles in.
  // Checked with cl only: clang targeting MSVC defines _MSC_VER too, and only
  // clang-cl builds with them.
  if (rc == 0 && sqlite3_exec(db, "CREATE VIRTUAL TABLE f4 USING fts4(body);"
                                  "CREATE VIRTUAL TABLE f5 USING fts5(body);"
                                  "INSERT INTO f4 VALUES('quick brown fox'),('lazy dog');"
                                  "INSERT INTO f5 SELECT body FROM f4;"
                                  "CREATE VIRTUAL TABLE r USING rtree(id, x0, x1);"
                                  "INSERT INTO r VALUES(1, 0, 1),(2, 5, 6);",
                              nullptr, nullptr, nullptr) != SQLITE_OK)
    rc = 10;
  if (rc == 0 && (scalar(db, "SELECT rowid FROM f4 WHERE f4 MATCH 'dog'") != 2.0 ||
                  scalar(db, "SELECT rowid FROM f5 WHERE f5 MATCH 'fox'") != 1.0 ||
                  scalar(db, "SELECT id FROM r WHERE x0 >= 4") != 2.0 ||
                  scalar(db, "SELECT geopoly_area('[[0,0],[2,0],[2,3],[0,3],[0,0]]')") != 6.0))
    rc = 11;
  if (rc == 0 && (scalar(db, "SELECT count(*) FROM sqlite_stmt WHERE sql LIKE '%sqlite_stmt%'") != 1.0 ||
                  scalar(db, "SELECT count(*) > 0 FROM bytecode('SELECT 1')") != 1.0 ||
                  scalar(db, "SELECT count(*) FROM dbstat WHERE name = 't'") != 1.0 ||
                  scalar(db, "SELECT count(*) = (SELECT page_count FROM pragma_page_count) FROM sqlite_dbpage") != 1.0))
    rc = 12;
  if (rc == 0) {
    static int values[] = {3, 5, 7};
    if (sqlite3_prepare_v2(db, "SELECT sum(value) FROM carray(?1)", -1, &st, nullptr) != SQLITE_OK ||
        sqlite3_carray_bind(st, 1, values, 3, SQLITE_CARRAY_INT32, SQLITE_STATIC) != SQLITE_OK ||
        sqlite3_step(st) != SQLITE_ROW || sqlite3_column_int(st, 0) != 15)
      rc = 13;
    sqlite3_finalize(st);
  }
  if (rc == 0) {
    if (sqlite3_prepare_v2(db, "SELECT name AS label FROM t", -1, &st, nullptr) != SQLITE_OK ||
        std::strcmp(sqlite3_column_database_name(st, 0), "main") != 0 ||
        std::strcmp(sqlite3_column_table_name(st, 0), "t") != 0 ||
        std::strcmp(sqlite3_column_origin_name(st, 0), "name") != 0)
      rc = 14;
    sqlite3_finalize(st);
  }
#endif

  sqlite3_close(db);
  return rc;
}
