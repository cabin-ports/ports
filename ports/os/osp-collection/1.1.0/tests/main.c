#include <collection/collection.h>

static int calls;
static void init_once(void) { ++calls; }

static void mark_released(void *item) { ++*(int *)item; }

int main(void) {
  static MutexOnce once = MUTEX_ONCE_INIT;
  if (mutex_once(&once, init_once) || mutex_once(&once, init_once) || calls != 1)
    return 1;

  int first = 0, last = 0;
  struct IArray *array = collection_array_new();
  if (!array)
    return 2;
  bool ok = array->push(array, &first) && array->push(array, &last) &&
            array->count(array) == 2 && array->get(array, 0) == &first &&
            array->pop(array) == &last && array->count(array) == 1;
  collection_array_dealloc(&array, mark_released);
  if (!ok || array || first != 1 || last != 0)
    return 2;

  struct IDictionary *dict = collection_dictionary_new();
  if (!dict)
    return 3;
  char key[] = "last";
  ok = dict->put(dict, key, &last);
  key[0] = 'p';
  ok = ok && dict->get(dict, "last") == &last;
  collection_dictionary_dealloc(&dict, mark_released);
  if (!ok || dict || last != 1)
    return 3;
  return 0;
}
