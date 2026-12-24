#include <cstdio>
#include <memory>
#include <string>

#include <google/protobuf/any.pb.h>
#include <google/protobuf/compiler/parser.h>
#include <google/protobuf/descriptor.h>
#include <google/protobuf/dynamic_message.h>
#include <google/protobuf/io/gzip_stream.h>
#include <google/protobuf/io/tokenizer.h>
#include <google/protobuf/io/zero_copy_stream_impl_lite.h>
#include <google/protobuf/struct.pb.h>
#include <google/protobuf/text_format.h>
#include <google/protobuf/timestamp.pb.h>
#include <google/protobuf/util/json_util.h>
#include <google/protobuf/wrappers.pb.h>
#include <upb/mem/arena.hpp>

#define CHECK(condition)                                                       \
  do {                                                                         \
    if (!(condition)) {                                                        \
      std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition);             \
      return 1;                                                                \
    }                                                                          \
  } while (0)

namespace proto = google::protobuf;

// Parses a schema with the compiler's library and uses it without generated
// code.
static int dynamic() {
  const std::string schema = "syntax = 'proto3'; package test;"
                             "message Person {"
                             "  string name = 1; repeated int32 scores = 2;"
                             "}";
  proto::io::ArrayInputStream input(schema.data(),
                                    static_cast<int>(schema.size()));
  proto::io::Tokenizer tokenizer(&input, nullptr);
  proto::compiler::Parser parser;
  proto::FileDescriptorProto file;
  CHECK(parser.Parse(&tokenizer, &file));
  file.set_name("person.proto");

  proto::DescriptorPool pool;
  CHECK(pool.BuildFile(file));
  const proto::Descriptor *type = pool.FindMessageTypeByName("test.Person");
  CHECK(type);
  proto::DynamicMessageFactory factory(&pool);
  std::unique_ptr<proto::Message> person(factory.GetPrototype(type)->New());
  CHECK(proto::TextFormat::ParseFromString("name: 'Ada' scores: [1, -2]",
                                           person.get()));
  // Field 1: length 3, "Ada".  Field 2: packed, 1 and the ten bytes of -2.
  const std::string wire = person->SerializeAsString();
  CHECK(wire == std::string("\x0a\x03"
                            "Ada\x12\x0b\x01\xfe\xff\xff\xff\xff\xff\xff\xff"
                            "\xff\x01",
                            18));
  // A string field holds only valid UTF-8.
  CHECK(!person->ParseFromString("\x0a\x01\xff"));
  CHECK(!person->ParseFromString(wire.substr(0, 4)));
  return 0;
}

static int well_known() {
  proto::Timestamp time;
  time.set_seconds(1);
  proto::Any any;
  CHECK(any.PackFrom(time));
  std::string json;
  CHECK(proto::util::MessageToJsonString(any, &json).ok());
  CHECK(json == "{\"@type\":\"type.googleapis.com/google.protobuf.Timestamp\","
                "\"value\":\"1970-01-01T00:00:01Z\"}");

  proto::Struct object;
  CHECK(proto::util::JsonStringToMessage("{\"a\": [1.5, null]}", &object).ok());
  CHECK(object.fields().at("a").list_value().values(0).number_value() == 1.5);
  CHECK(!proto::util::JsonStringToMessage("{\"a\": ", &object).ok());
  return 0;
}

static int gzip() {
  const std::string text(10000, 'x');
  std::string packed;
  proto::StringValue out, in;
  out.set_value(text);
  {
    proto::io::StringOutputStream sink(&packed);
    proto::io::GzipOutputStream stream(&sink);
    CHECK(out.SerializeToZeroCopyStream(&stream));
  }
  CHECK(packed.size() < 200);
  proto::io::ArrayInputStream source(packed.data(),
                                     static_cast<int>(packed.size()));
  proto::io::GzipInputStream stream(&source);
  CHECK(in.ParseFromZeroCopyStream(&stream));
  CHECK(in.value() == text);
  return 0;
}

int main() {
  GOOGLE_PROTOBUF_VERIFY_VERSION;
  upb::Arena arena;
  CHECK(upb_Arena_Malloc(arena.ptr(), 100));
  if (dynamic() || well_known() || gzip())
    return 1;
  proto::ShutdownProtobufLibrary();
  return 0;
}
