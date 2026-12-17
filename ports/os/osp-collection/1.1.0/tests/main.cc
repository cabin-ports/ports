extern "C" {
#include <collection/i_array.h>
#include <collection/i_dictionary.h>
}

int main() {
  int first = 3, last = 7;
  IArray *array = collection_array_new();
  if (!array)
    return 1;
  bool ok = array->push(array, &first) && array->push(array, &last) &&
            array->get(array, 1) == &last && array->pop(array) == &last &&
            array->pop(array) == &first && array->count(array) == 0 &&
            array->pop(array) == nullptr;
  collection_array_dealloc(&array, nullptr);
  if (!ok || array)
    return 1;

  IDictionary *dict = collection_dictionary_new();
  if (!dict)
    return 2;
  ok = dict->put(dict, "item", &first) &&
       dict->replace(dict, "item", &last) == &first &&
       dict->get(dict, "item") == &last &&
       dict->remove_item(dict, "item") == &last &&
       !dict->contains_key(dict, "item");
  collection_dictionary_dealloc(&dict, nullptr);
  if (!ok || dict)
    return 2;
  return 0;
}
