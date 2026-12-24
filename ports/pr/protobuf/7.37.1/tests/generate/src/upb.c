#include <stdio.h>
#include <upb/mem/arena.h>
#include <upb/reflection/def.h>

#include "schema/library.upb.h"
#include "schema/library.upbdefs.h"

#define CHECK(condition)                                                       \
  do {                                                                         \
    if (!(condition)) {                                                        \
      fprintf(stderr, "line %d: %s\n", __LINE__, #condition);                  \
      return 1;                                                                \
    }                                                                          \
  } while (0)

int main(void) {
  /* A shelf with one book: its title, its format, and two ratings. */
  static const char wire[] = "\x0a\x0d\x0a\x04"
                             "Dune"
                             "\x10\x02\x1a\x03\x01\xd8\x04";
  upb_Arena *arena = upb_Arena_New();
  upb_DefPool *pool = upb_DefPool_New();
  const library_Shelf *shelf;
  const library_Book *const *books;
  const upb_FieldDef *ratings;
  const int32_t *values;
  size_t size;

  CHECK(arena && pool);
  shelf = library_Shelf_parse(wire, sizeof wire - 1, arena);
  CHECK(shelf);
  books = library_Shelf_books(shelf, &size);
  CHECK(size == 1);
  CHECK(upb_StringView_IsEqual(library_Book_title(books[0]),
                               upb_StringView_FromString("Dune")));
  CHECK(library_Book_format(books[0]) == library_Book_FORMAT_AUDIO);
  values = library_Book_ratings(books[0], &size);
  CHECK(size == 2 && values[0] == -1 && values[1] == 300);
  CHECK(!library_Shelf_parse(wire, sizeof wire - 2, arena));

  ratings =
      upb_MessageDef_FindFieldByName(library_Book_getmsgdef(pool), "ratings");
  CHECK(ratings && upb_FieldDef_Number(ratings) == 3);
  CHECK(upb_FieldDef_IsPacked(ratings));

  upb_DefPool_Free(pool);
  upb_Arena_Free(arena);
  return 0;
}
