#include <mgclient.h>

#include <stdio.h>
#include <string.h>

#define CHECK(cond)                                              \
  do {                                                           \
    if (!(cond)) {                                               \
      fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #cond); \
      return 1;                                                  \
    }                                                            \
  } while (0)

static int string_is(const mg_value *v, const char *s) {
  return v != NULL && mg_value_get_type(v) == MG_VALUE_TYPE_STRING &&
         mg_string_size(mg_value_string(v)) == strlen(s) &&
         memcmp(mg_string_data(mg_value_string(v)), s, strlen(s)) == 0;
}

static mg_value *string_list(const char *a, const char *b) {
  mg_list *l = mg_list_make_empty(2);
  mg_list_append(l, mg_value_make_string(a));
  if (b != NULL) {
    mg_list_append(l, mg_value_make_string(b));
  }
  return mg_value_make_list(l);
}

static mg_value *server(const char *role, mg_value *addresses) {
  mg_map *m = mg_map_make_empty(2);
  mg_map_insert(m, "role", mg_value_make_string(role));
  mg_map_insert(m, "addresses", addresses);
  return mg_value_make_map(m);
}

// Deliberately offline: mg_connect is only driven into its parameter
// validation, which fails before any socket is opened.
int main(void) {
  CHECK(mg_init() == MG_SUCCESS);
  CHECK(strcmp(mg_client_version(), "1.8.0") == 0);

  {
    mg_value *i = mg_value_make_integer(-42);
    CHECK(mg_value_get_type(i) == MG_VALUE_TYPE_INTEGER);
    CHECK(mg_value_integer(i) == -42);
    mg_value_destroy(i);

    mg_list *l = mg_list_make_empty(2);
    CHECK(mg_list_append(l, mg_value_make_integer(7)) == 0);
    CHECK(mg_list_append(l, mg_value_make_string("two")) == 0);
    mg_value *extra = mg_value_make_bool(1);
    CHECK(mg_list_append(l, extra) == MG_ERROR_CONTAINER_FULL);
    mg_value_destroy(extra);
    CHECK(mg_list_size(l) == 2);
    CHECK(mg_value_integer(mg_list_at(l, 0)) == 7);
    CHECK(string_is(mg_list_at(l, 1), "two"));
    CHECK(mg_list_at(l, 2) == NULL);

    mg_map *m = mg_map_make_empty(2);
    CHECK(mg_map_insert(m, "k", mg_value_make_string("v")) == 0);
    mg_value *dup = mg_value_make_float(1.5);
    CHECK(mg_map_insert(m, "k", dup) == MG_ERROR_DUPLICATE_KEY);
    mg_value_destroy(dup);
    CHECK(mg_map_insert(m, "list", mg_value_make_list(l)) == 0);
    CHECK(mg_map_size(m) == 2);
    CHECK(string_is(mg_map_at(m, "k"), "v"));
    CHECK(mg_map_at(m, "missing") == NULL);

    mg_value *copy = mg_value_copy(mg_map_at(m, "list"));
    mg_map_destroy(m);
    CHECK(mg_value_get_type(copy) == MG_VALUE_TYPE_LIST);
    CHECK(mg_list_size(mg_value_list(copy)) == 2);
    CHECK(string_is(mg_list_at(mg_value_list(copy), 1), "two"));
    mg_value_destroy(copy);
  }

  {
    mg_list *servers = mg_list_make_empty(3);
    mg_list_append(servers, server("WRITE", string_list("a:7687", NULL)));
    mg_list_append(servers,
                   server("READ", string_list("b:7687", "c:7687")));
    mg_list_append(servers, server("NONE", string_list("d:7687", NULL)));
    mg_map *raw = mg_map_make_empty(2);
    mg_map_insert(raw, "ttl", mg_value_make_integer(300));
    mg_map_insert(raw, "servers", mg_value_make_list(servers));
    mg_routing_table *t = mg_routing_table_parse(raw);
    mg_map_destroy(raw);
    CHECK(t != NULL);
    CHECK(mg_routing_table_ttl(t) == 300);
    CHECK(mg_routing_table_address_count(t, MG_ROUTING_ROLE_WRITE) == 1);
    CHECK(mg_routing_table_address_count(t, MG_ROUTING_ROLE_READ) == 2);
    CHECK(mg_routing_table_address_count(t, MG_ROUTING_ROLE_ROUTE) == 0);
    CHECK(strcmp(mg_routing_table_address_at(t, MG_ROUTING_ROLE_READ, 1),
                 "c:7687") == 0);
    CHECK(mg_routing_table_address_at(t, MG_ROUTING_ROLE_READ, 2) == NULL);
    mg_routing_table_destroy(t);

    CHECK(mg_error_is_transient(MG_ERROR_TRANSIENT_ERROR));
    CHECK(mg_error_is_transient(MG_ERROR_NETWORK_FAILURE));
    CHECK(!mg_error_is_transient(MG_ERROR_BAD_PARAMETER));
  }

  {
    mg_session_params *p = mg_session_params_make();
    CHECK(strcmp(mg_session_params_get_user_agent(p), "mgclient/1.8.0") == 0);
    mg_session *s = NULL;
    CHECK(mg_connect(p, &s) == MG_ERROR_BAD_PARAMETER);
    CHECK(s != NULL && mg_session_status(s) == MG_SESSION_BAD);
    CHECK(strcmp(mg_session_error(s), "exactly one of 'host' and 'address' "
                                      "parameters must be specified") == 0);
    mg_session_destroy(s);

    mg_session_params_set_host(p, "localhost");
    mg_session_params_set_username(p, "user");
    CHECK(mg_connect(p, &s) == MG_ERROR_BAD_PARAMETER);
    CHECK(strcmp(mg_session_error(s),
                 "both username and password should be provided") == 0);
    mg_session_destroy(s);
    mg_session_params_destroy(p);
  }

  mg_finalize();
  puts("mgclient ok");
  return 0;
}
