#include <libpq-events.h>
#include <libpq-fe.h>
#include <libpq/libpq-fs.h>
#include <pg_config_manual.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                       \
  do {                                                                         \
    if (!(condition)) {                                                        \
      fprintf(stderr, "line %d: %s\n", __LINE__, #condition);                  \
      return 1;                                                                \
    }                                                                          \
  } while (0)

static const char *option(PQconninfoOption *options, const char *keyword) {
  for (; options->keyword; options++)
    if (strcmp(options->keyword, keyword) == 0)
      return options->val;
  return NULL;
}

static int connection_strings(void) {
  char *error = NULL;
  PQconninfoOption *options = PQconninfoParse(
      "postgresql://joe:p%40ss@[::1]:5433/my%20db?sslmode=verify-full", &error);
  CHECK(options && !error);
  CHECK(strcmp(option(options, "user"), "joe") == 0);
  CHECK(strcmp(option(options, "password"), "p@ss") == 0);
  CHECK(strcmp(option(options, "host"), "::1") == 0);
  CHECK(strcmp(option(options, "port"), "5433") == 0);
  CHECK(strcmp(option(options, "dbname"), "my db") == 0);
  CHECK(strcmp(option(options, "sslmode"), "verify-full") == 0);
  PQconninfoFree(options);

  CHECK(!PQconninfoParse("host=a colour=blue", &error));
  CHECK(error && strstr(error, "colour"));
  PQfreemem(error);
  return 0;
}

/* Rejects the parameters before it opens a socket.  A service the environment
 * names is read even earlier. */
static int bad_parameters(void) {
  PGconn *connection = PQconnectStart("host=localhost sslmode=perhaps");
  CHECK(connection && PQstatus(connection) == CONNECTION_BAD);
  CHECK(getenv("PGSERVICE") || strstr(PQerrorMessage(connection), "perhaps"));
  PQfinish(connection);
  return 0;
}

static int escaping(void) {
  static const unsigned char bytes[] = {'a', 0, '\\', 0xff};
  char text[32];
  unsigned char *escaped, *plain;
  size_t size;
  CHECK(PQescapeString(text, "it's", 4) == 5);
  CHECK(strcmp(text, "it''s") == 0);
  escaped = PQescapeBytea(bytes, sizeof bytes, &size);
  CHECK(escaped && size == strlen((char *)escaped) + 1);
  PQfreemem(escaped);
  plain = PQunescapeBytea((const unsigned char *)"\\x61005cff", &size);
  CHECK(plain && size == sizeof bytes && memcmp(plain, bytes, size) == 0);
  PQfreemem(plain);
  return 0;
}

/* These go through OpenSSL. */
static int cryptography(void) {
  char *hash = PQencryptPassword("secret", "joe");
  CHECK(hash);
  CHECK(strcmp(hash, "md5c59ec932d911ffdf487595b5a2adf973") == 0);
  PQfreemem(hash);
  CHECK(strcmp(PQsslAttribute(NULL, "library"), "OpenSSL") == 0);
  return 0;
}

static int results(void) {
  PGresAttDesc columns[2] = {{0}};
  char id[] = "id", name[] = "name", one[] = "1";
  PGresult *result = PQmakeEmptyPGresult(NULL, PGRES_TUPLES_OK), *copy;
  int row;
  columns[0].name = id;
  columns[0].typid = 23;
  columns[1].name = name;
  columns[1].typid = 25;
  CHECK(result && PQsetResultAttrs(result, 2, columns));
  /* Enough rows to make the result grow. */
  for (row = 0; row < 1000; row++) {
    CHECK(PQsetvalue(result, row, 0, one, 1));
    CHECK(PQsetvalue(result, row, 1, NULL, -1));
  }
  copy = PQcopyResult(result, PG_COPYRES_TUPLES);
  PQclear(result);
  CHECK(copy && PQntuples(copy) == 1000 && PQnfields(copy) == 2);
  CHECK(PQfnumber(copy, "name") == 1 && PQftype(copy, 0) == 23);
  CHECK(strcmp(PQgetvalue(copy, 999, 0), "1") == 0);
  CHECK(PQgetisnull(copy, 999, 1) && !PQgetisnull(copy, 999, 0));
  PQclear(copy);
  return 0;
}

int main(void) {
  CHECK(PQlibVersion() == 190000);
  CHECK(PQisthreadsafe());
  CHECK(INV_READ == 0x40000 && NAMEDATALEN == 64);
  CHECK(PQmblen("\xc3\xa9", pg_char_to_encoding("UTF8")) == 2);
  return connection_strings() || bad_parameters() || escaping() ||
         cryptography() || results();
}
