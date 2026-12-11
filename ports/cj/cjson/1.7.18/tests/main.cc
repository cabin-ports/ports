#include <cJSON.h>

#include <cstdio>
#include <cstring>

int main() {
  cJSON* root = cJSON_Parse("{\"name\":\"cabin\",\"n\":[1,2,3],\"ok\":true}");
  if (!root) return 1;
  const cJSON* name = cJSON_GetObjectItemCaseSensitive(root, "name");
  if (!cJSON_IsString(name) || std::strcmp(name->valuestring, "cabin") != 0) return 2;
  const cJSON* n = cJSON_GetObjectItemCaseSensitive(root, "n");
  if (!cJSON_IsArray(n) || cJSON_GetArraySize(n) != 3) return 3;
  if (cJSON_GetArrayItem(n, 2)->valueint != 3) return 4;
  if (!cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(root, "ok"))) return 5;

  cJSON_AddNumberToObject(root, "extra", 7);
  char* text = cJSON_PrintUnformatted(root);
  if (!text) return 6;
  int bad = std::strcmp(text,
                        "{\"name\":\"cabin\",\"n\":[1,2,3],\"ok\":true,\"extra\":7}") != 0;
  cJSON_free(text);
  cJSON_Delete(root);
  if (bad) return 7;

  if (cJSON_Parse("{\"a\":") != nullptr) return 8;
  return 0;
}
