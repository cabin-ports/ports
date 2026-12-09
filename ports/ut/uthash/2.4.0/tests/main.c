/* uthash.h (hash table), utlist.h (linked list) and utarray.h. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "uthash.h"
#include "utlist.h"
#include "utarray.h"

#define CHECK(cond)                                              \
  do {                                                           \
    if (!(cond)) {                                               \
      fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #cond); \
      return 1;                                                  \
    }                                                            \
  } while (0)

struct entry {
  int id;
  char name[8];
  UT_hash_handle hh;
};

struct node {
  int value;
  struct node *next;
};

int main(void) {
  struct entry *table = NULL, *e, *found, *tmp;
  struct node *head = NULL, *n, *nt;
  UT_array *arr;
  int i, sum = 0, v, *p;

  for (i = 1; i <= 5; ++i) {
    e = (struct entry *)malloc(sizeof *e);
    CHECK(e != NULL);
    e->id = i * 10;
    e->name[0] = 'n'; e->name[1] = (char)('0' + i); e->name[2] = 0;
    HASH_ADD_INT(table, id, e);
  }
  CHECK(HASH_COUNT(table) == 5);

  i = 30;
  HASH_FIND_INT(table, &i, found);
  CHECK(found != NULL && strcmp(found->name, "n3") == 0);
  i = 31;
  HASH_FIND_INT(table, &i, found);
  CHECK(found == NULL);

  i = 30;
  HASH_FIND_INT(table, &i, found);
  HASH_DEL(table, found);
  free(found);
  CHECK(HASH_COUNT(table) == 4);
  HASH_FIND_INT(table, &i, found);
  CHECK(found == NULL);

  HASH_ITER(hh, table, e, tmp) {
    sum += e->id;
    HASH_DEL(table, e);
    free(e);
  }
  CHECK(sum == 120 && table == NULL);

  for (i = 1; i <= 3; ++i) {
    n = (struct node *)malloc(sizeof *n);
    CHECK(n != NULL);
    n->value = i;
    LL_PREPEND(head, n);
  }
  LL_COUNT(head, n, i);
  CHECK(i == 3 && head->value == 3 && head->next->next->value == 1);
  LL_FOREACH_SAFE(head, n, nt) {
    LL_DELETE(head, n);
    free(n);
  }
  CHECK(head == NULL);

  utarray_new(arr, &ut_int_icd);
  for (i = 0; i < 4; ++i) {
    v = i * i;
    utarray_push_back(arr, &v);
  }
  CHECK(utarray_len(arr) == 4);
  p = (int *)utarray_eltptr(arr, 3);
  CHECK(p != NULL && *p == 9);
  utarray_free(arr);
  return 0;
}
