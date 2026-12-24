#include <google/protobuf/descriptor.upb.h>
#include <stdio.h>
#include <string.h>
#include <upb/mem/arena.h>
#include <upb/reflection/def.h>

#define CHECK(condition)                                                       \
  do {                                                                         \
    if (!(condition)) {                                                        \
      fprintf(stderr, "line %d: %s\n", __LINE__, #condition);                  \
      return 1;                                                                \
    }                                                                          \
  } while (0)

/* Describes a message type, sends the description through the wire format,
 * and looks the type up. */
int main(void) {
  upb_Arena *arena = upb_Arena_New();
  google_protobuf_FileDescriptorProto *file =
      google_protobuf_FileDescriptorProto_new(arena);
  google_protobuf_DescriptorProto *type;
  google_protobuf_FieldDescriptorProto *field;
  upb_DefPool *pool = upb_DefPool_New();
  const upb_MessageDef *message;
  const upb_FieldDef *id;
  upb_Status status;
  size_t size;
  char *wire;

  CHECK(arena && file && pool);
  google_protobuf_FileDescriptorProto_set_name(
      file, upb_StringView_FromString("id.proto"));
  type = google_protobuf_FileDescriptorProto_add_message_type(file, arena);
  google_protobuf_DescriptorProto_set_name(type,
                                           upb_StringView_FromString("Id"));
  field = google_protobuf_DescriptorProto_add_field(type, arena);
  google_protobuf_FieldDescriptorProto_set_name(
      field, upb_StringView_FromString("id"));
  google_protobuf_FieldDescriptorProto_set_number(field, 7);
  google_protobuf_FieldDescriptorProto_set_label(
      field, google_protobuf_FieldDescriptorProto_LABEL_OPTIONAL);
  google_protobuf_FieldDescriptorProto_set_type(
      field, google_protobuf_FieldDescriptorProto_TYPE_UINT64);

  wire = google_protobuf_FileDescriptorProto_serialize(file, arena, &size);
  CHECK(wire && size);
  CHECK(!google_protobuf_FileDescriptorProto_parse(wire, size - 1, arena));
  file = google_protobuf_FileDescriptorProto_parse(wire, size, arena);
  CHECK(file);

  upb_Status_Clear(&status);
  CHECK(upb_DefPool_AddFile(pool, file, &status));
  message = upb_DefPool_FindMessageByName(pool, "Id");
  CHECK(message);
  id = upb_MessageDef_FindFieldByNumber(message, 7);
  CHECK(id && strcmp(upb_FieldDef_Name(id), "id") == 0);
  CHECK(upb_FieldDef_CType(id) == kUpb_CType_UInt64);

  upb_DefPool_Free(pool);
  upb_Arena_Free(arena);
  return 0;
}
