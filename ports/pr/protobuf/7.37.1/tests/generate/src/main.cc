#include <cstdio>
#include <string>

#include "schema/library.pb.h"

#define CHECK(condition)                                                       \
  do {                                                                         \
    if (!(condition)) {                                                        \
      std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition);             \
      return 1;                                                                \
    }                                                                          \
  } while (0)

int main() {
  library::Shelf out;
  library::Book *book = out.add_books();
  book->set_title("Fr\xc3\xa9"
                  "d\xc3\xa9ric");
  book->set_format(library::Book::FORMAT_AUDIO);
  book->add_ratings(-1);
  book->add_ratings(300);
  out.add_books()->set_title("Second");
  (*out.mutable_loans())["Ada"] = 1LL << 40;
  out.set_stamp(std::string("a\0b", 3));

  const std::string wire = out.SerializeAsString();
  library::Shelf in;
  CHECK(in.ParseFromString(wire));
  CHECK(in.books_size() == 2 && in.books(0).title() == book->title());
  CHECK(in.books(0).format() == library::Book::FORMAT_AUDIO);
  CHECK(in.books(0).ratings_size() == 2);
  CHECK(in.books(0).ratings(0) == -1 && in.books(0).ratings(1) == 300);
  CHECK(in.books(1).title() == "Second" && in.books(1).ratings().empty());
  CHECK(in.loans().at("Ada") == 1LL << 40);
  CHECK(in.stamp() == std::string("a\0b", 3));

  // Cut inside its last field.
  CHECK(!in.ParseFromString(wire.substr(0, wire.size() - 1)));
  // Generated code registers its descriptor.
  const google::protobuf::Descriptor *type =
      google::protobuf::DescriptorPool::generated_pool()->FindMessageTypeByName(
          "library.Book");
  CHECK(type == library::Book::descriptor());
  CHECK(type->FindFieldByName("ratings")->is_packed());
  google::protobuf::ShutdownProtobufLibrary();
  return 0;
}
