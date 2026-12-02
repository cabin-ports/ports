#if !defined(_WIN32)
#define _XOPEN_SOURCE 700
#endif

#include <efsw/efsw.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <windows.h>
#define SEP "\\"
typedef SRWLOCK lock_type;
static void init_lock(lock_type *l) { InitializeSRWLock(l); }
static void lock(lock_type *l) { AcquireSRWLockExclusive(l); }
static void unlock(lock_type *l) { ReleaseSRWLockExclusive(l); }
static void pause_ms(unsigned ms) { Sleep(ms); }
#else
#include <pthread.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#define SEP "/"
typedef pthread_mutex_t lock_type;
static void init_lock(lock_type *l) { pthread_mutex_init(l, NULL); }
static void lock(lock_type *l) { pthread_mutex_lock(l); }
static void unlock(lock_type *l) { pthread_mutex_unlock(l); }
static void pause_ms(unsigned ms) {
  struct timespec t;
  t.tv_sec = ms / 1000;
  t.tv_nsec = (long)(ms % 1000) * 1000000L;
  nanosleep(&t, NULL);
}
#endif

static int failures = 0;

#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #cond); \
      ++failures;                                                              \
    }                                                                          \
  } while (0)

#define PATH_LEN 1024

/* What the callback, which runs on the watcher's thread, has seen. */
struct seen {
  lock_type lock;
  int probe_added;
};

static void on_action(efsw_watcher watcher, efsw_watchid id, const char *dir,
                      const char *filename, enum efsw_action action,
                      const char *old_filename, void *param) {
  struct seen *s = (struct seen *)param;
  (void)watcher;
  (void)id;
  (void)dir;
  (void)old_filename;
  lock(&s->lock);
  if (action == EFSW_ADD && strcmp(filename, "probe.txt") == 0)
    s->probe_added = 1;
  unlock(&s->lock);
}

/* Polls every 10 ms, for at most `ms` milliseconds, for the probe's Add. */
static int wait_probe(struct seen *s, int ms) {
  int waited, value = 0;
  for (waited = 0; waited <= ms && !value; waited += 10) {
    lock(&s->lock);
    value = s->probe_added;
    unlock(&s->lock);
    if (!value)
      pause_ms(10);
  }
  return value;
}

static int touch(char const *path) {
  FILE *f = fopen(path, "w");
  if (f == NULL)
    return 0;
  fputs("cabin", f);
  return fclose(f) == 0;
}

/* Makes a fresh directory under the system's temporary directory and gives
   its path with symbolic links resolved. */
static int make_dir(char *dir) {
#if defined(_WIN32)
  char base[MAX_PATH + 1];
  DWORD n = GetTempPathA(sizeof base, base);
  if (n == 0 || n > MAX_PATH)
    return 0;
  snprintf(dir, PATH_LEN, "%scabin-efsw-c-%lu", base,
           (unsigned long)GetCurrentProcessId());
  return CreateDirectoryA(dir, NULL) != 0;
#else
  char made[PATH_LEN];
  char *real;
  char const *base = getenv("TMPDIR");
  if (base == NULL || *base == '\0')
    base = "/tmp";
  snprintf(made, sizeof made, "%s/cabin-efsw-c-%ld", base, (long)getpid());
  if (mkdir(made, 0700) != 0)
    return 0;
  real = realpath(made, NULL);
  if (real == NULL)
    return 0;
  snprintf(dir, PATH_LEN, "%s", real);
  free(real);
  return 1;
#endif
}

int main(void) {
  static struct seen s;
  char dir[PATH_LEN];
  char missing[PATH_LEN + 16];
  char expected[PATH_LEN + 64];
  char probe[PATH_LEN + 16];
  efsw_watcher watcher;
  efsw_watchid id;

  init_lock(&s.lock);
  if (!make_dir(dir)) {
    fprintf(stderr, "cannot create a temporary directory\n");
    return 1;
  }
  snprintf(missing, sizeof missing, "%s" SEP "missing", dir);
  snprintf(expected, sizeof expected, "File not found ( %s" SEP " )", missing);
  snprintf(probe, sizeof probe, "%s" SEP "probe.txt", dir);

  /* The generic backend, which polls directory snapshots. */
  watcher = efsw_create(1);
  CHECK(watcher != NULL);

  CHECK(efsw_addwatch(watcher, missing, on_action, 0, &s) == EFSW_NOTFOUND);
  CHECK(strcmp(efsw_getlasterror(), expected) == 0);

  id = efsw_addwatch(watcher, dir, on_action, 0, &s);
  CHECK(id > 0);
  CHECK(efsw_addwatch(watcher, dir, on_action, 0, &s) == EFSW_REPEATED);

  efsw_watch(watcher);
  CHECK(touch(probe));
  CHECK(wait_probe(&s, 10000));

  efsw_removewatch_byid(watcher, id);
  efsw_release(watcher);

  remove(probe);
#if defined(_WIN32)
  RemoveDirectoryA(dir);
#else
  rmdir(dir);
#endif

  if (failures != 0) {
    fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  puts("efsw-c ok");
  return 0;
}
