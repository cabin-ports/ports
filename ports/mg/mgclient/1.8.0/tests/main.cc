#include <mgclient.hpp>

#include <cstdio>
#include <string>
#include <string_view>

#define CHECK(cond)                                                   \
  do {                                                                \
    if (!(cond)) {                                                    \
      std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #cond); \
      return 1;                                                       \
    }                                                                 \
  } while (0)

// Deliberately offline checks through the C++ bindings; mg::Client::Connect
// always opens a socket, so it is not called.
int main() {
  CHECK(mg::Client::Init() == 0);
  CHECK(std::string_view(mg::Client::Version()) == "1.8.0");
  CHECK(mg::Client::Params().user_agent == "mgclient++/1.8.0");

  mg::Value i(static_cast<int64_t>(-42));
  CHECK(i.type() == mg::Value::Type::Int && i.ValueInt() == -42);
  mg::Value s("two");
  CHECK(s.type() == mg::Value::Type::String && s.ValueString() == "two");

  mg::List list(2);
  CHECK(list.Append(mg::Value(7)));
  CHECK(list.Append(s));
  CHECK(!list.Append(mg::Value(true)));
  CHECK(list.size() == 2);
  CHECK(list[0].ValueInt() == 7 && list[1].ValueString() == "two");

  mg::Map map(2);
  CHECK(map.Insert("k", mg::Value("v")));
  CHECK(!map.Insert("k", mg::Value(1.5)));
  CHECK(map.Insert("list", mg::Value(mg::List(list))));
  CHECK(!map.Insert("x", mg::Value(2)));
  CHECK(map.size() == 2);
  CHECK(map["k"].ValueString() == "v");
  CHECK(map.find("missing") == map.end());
  CHECK(map["list"].ValueList() == list);

  mg::Value copy(map["list"]);
  CHECK(copy == map["list"]);
  CHECK(copy != mg::Value(mg::List{mg::Value(7), mg::Value("three")}));

  mg::Client::Finalize();
  std::puts("mgclient++ ok");
  return 0;
}
