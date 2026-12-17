#include <dbng.hpp>
#include <sqlite.hpp>
#include <string>

struct book {
  int id;
  std::string title;
};
YLT_REFL(book, id, title)

int main() {
  ormpp::dbng<ormpp::sqlite> db;
  if (!db.connect(":memory:") || !db.create_datatable<book>() ||
      db.insert(book{1, "Dune"}) != 1 ||
      db.insert(book{2, "Ender's Game"}) != 1)
    return 1;

  const auto books = db.query_s<book>("id = ?", 2);
  return books.size() != 1 || books[0].id != 2 ||
         books[0].title != "Ender's Game";
}
