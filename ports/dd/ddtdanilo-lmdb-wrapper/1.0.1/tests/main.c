#include <lmdb_wrapper.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#include <process.h>
#define MKDIR(d) _mkdir(d)
#define RMDIR _rmdir
#define GETPID _getpid
#else
#include <sys/stat.h>
#include <unistd.h>
#define MKDIR(d) mkdir(d, 0755)
#define RMDIR rmdir
#define GETPID getpid
#endif

#define CHECK(c)                                                          \
  do {                                                                    \
    if (!(c)) {                                                           \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); \
      return 1;                                                           \
    }                                                                     \
  } while (0)

int main(void) {
  char dir[512];
  char file[600];
  const char *tmp = getenv("TMPDIR");
  lmdbWrapperEnv_t *env = NULL;
  lmdbWrapperConfig_t cfg;
  char buf[16];
  size_t n = 0;

  if (tmp == NULL || *tmp == '\0') tmp = getenv("TEMP");
  if (tmp == NULL || *tmp == '\0') tmp = "/tmp";
  snprintf(dir, sizeof dir, "%s/lmdbw-c-%ld", tmp, (long)GETPID());
  CHECK(MKDIR(dir) == 0);
  cfg.path = dir;
  cfg.mapSize = (size_t)1 << 20;
  cfg.maxDbs = 0;

  CHECK(lmdbWrapperEnvCreate(NULL, &cfg) == LMDB_WRAPPER_ERR_NULL_PARAM);
  CHECK(lmdbWrapperEnvCreate(&env, &cfg) == LMDB_WRAPPER_SUCCESS);
  CHECK(env != NULL);

  CHECK(lmdbWrapperPut(env, "key", 3, "hello", 5) == LMDB_WRAPPER_SUCCESS);
  CHECK(lmdbWrapperGet(env, "key", 3, buf, sizeof buf, &n) == LMDB_WRAPPER_SUCCESS);
  CHECK(n == 5 && memcmp(buf, "hello", 5) == 0);

  CHECK(lmdbWrapperGet(env, "key", 3, buf, 2, &n) == LMDB_WRAPPER_ERR_BUFFER_TOO_SMALL);
  CHECK(n == 5);

  CHECK(lmdbWrapperDel(env, "key", 3) == LMDB_WRAPPER_SUCCESS);
  CHECK(lmdbWrapperGet(env, "key", 3, buf, sizeof buf, &n) == LMDB_WRAPPER_ERR_NOT_FOUND);

  CHECK(strcmp(lmdbWrapperStrerror(LMDB_WRAPPER_ERR_NOT_FOUND), "Record not found") == 0);
  lmdbWrapperEnvClose(env);

  snprintf(file, sizeof file, "%s/data.mdb", dir);
  remove(file);
  snprintf(file, sizeof file, "%s/lock.mdb", dir);
  remove(file);
  RMDIR(dir);
  puts("ok");
  return 0;
}
