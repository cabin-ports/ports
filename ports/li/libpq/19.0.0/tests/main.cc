#include <cstdio>
#include <memory>
#include <string>

#include <libpq-fe.h>

int main() {
  const std::unique_ptr<PGresult, decltype(&PQclear)> result(
      PQmakeEmptyPGresult(nullptr, PGRES_FATAL_ERROR), &PQclear);
  if (!result || PQresultStatus(result.get()) != PGRES_FATAL_ERROR ||
      std::string(PQresStatus(PGRES_FATAL_ERROR)) != "PGRES_FATAL_ERROR") {
    std::fputs("the result does not hold its status\n", stderr);
    return 1;
  }

  const std::unique_ptr<PQconninfoOption, decltype(&PQconninfoFree)> defaults(
      PQconndefaults(), &PQconninfoFree);
  for (const PQconninfoOption *option = defaults.get();
       option && option->keyword; ++option)
    if (std::string(option->keyword) == "port")
      return option->compiled && std::string(option->compiled) == "5432" ? 0
                                                                         : 1;
  std::fputs("there is no default port\n", stderr);
  return 1;
}
