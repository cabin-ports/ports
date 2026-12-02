// The C++ consumer: an OBJ and its MTL read from memory through
// fast_obj_read_with_callbacks, checking the counts, the values (index 0 of
// the position, texcoord and normal arrays is upstream's dummy entry) and a
// missing path.  Written for C++98, which the probe compiles at.
#include "fast_obj.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;

#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      printf("FAILED line %d: %s\n", __LINE__, #cond);                         \
      failures++;                                                              \
    }                                                                          \
  } while (0)

static const char kObj[] = "mtllib q.mtl\n"
                           "v 0 0 0\nv 1 0 0\nv 1 2.5 0\nv 0 1 -3\n"
                           "vt 0.25 0.5\nvt 1 1\n"
                           "vn 0 0 1\n"
                           "o quad\n"
                           "usemtl red\n"
                           "f 1/1/1 2/2/1 3/1/1 4/2/1\n"
                           "f 1//1 3//1 -1//1\n";
static const char kMtl[] = "newmtl red\nKd 1 0.5 0.25\nNs 32\nmap_Kd r.png\n";

struct MemFile {
  const char *data;
  size_t size;
  size_t pos;
};

static MemFile obj = {kObj, sizeof kObj - 1, 0};
static MemFile mtl = {kMtl, sizeof kMtl - 1, 0};

static void *mem_open(const char *path, void *user) {
  MemFile *f = strcmp(path, "q.obj") == 0   ? &obj
               : strcmp(path, "q.mtl") == 0 ? &mtl
                                                : NULL;
  (void)user;
  if (f)
    f->pos = 0;
  return f;
}

static void mem_close(void *file, void *user) {
  (void)file;
  (void)user;
}

static size_t mem_read(void *file, void *dst, size_t bytes, void *user) {
  MemFile *f = static_cast<MemFile *>(file);
  size_t n = f->size - f->pos < bytes ? f->size - f->pos : bytes;
  (void)user;
  memcpy(dst, f->data + f->pos, n);
  f->pos += n;
  return n;
}

static unsigned long mem_size(void *file, void *user) {
  (void)user;
  return static_cast<unsigned long>(static_cast<MemFile *>(file)->size);
}

int main(void) {
  fastObjCallbacks cb;
  fastObjMesh *m;

  cb.file_open = mem_open;
  cb.file_close = mem_close;
  cb.file_read = mem_read;
  cb.file_size = mem_size;

  CHECK(FAST_OBJ_VERSION == ((1 << 8) | 3));

  m = fast_obj_read_with_callbacks("q.obj", &cb, NULL);
  CHECK(m != NULL);
  if (m) {
    CHECK(m->position_count == 5);
    CHECK(m->texcoord_count == 3);
    CHECK(m->normal_count == 2);
    CHECK(m->face_count == 2);
    CHECK(m->index_count == 7);
    CHECK(m->face_vertices[0] == 4 && m->face_vertices[1] == 3);

    CHECK(m->positions[0] == 0.0f && m->positions[1] == 0.0f);
    CHECK(m->positions[3 * 3] == 1.0f && m->positions[3 * 3 + 1] == 2.5f);
    CHECK(m->positions[4 * 3 + 2] == -3.0f);
    CHECK(m->texcoords[1 * 2] == 0.25f && m->texcoords[1 * 2 + 1] == 0.5f);
    CHECK(m->normals[2] == 1.0f && m->normals[1 * 3 + 2] == 1.0f);

    CHECK(m->indices[0].p == 1 && m->indices[0].t == 1 && m->indices[0].n == 1);
    CHECK(m->indices[3].p == 4 && m->indices[3].t == 2 && m->indices[3].n == 1);
    CHECK(m->indices[4].p == 1 && m->indices[4].t == 0 && m->indices[4].n == 1);
    CHECK(m->indices[6].p == 4); // -1 is the last vertex

    // The material comes from q.mtl, not a fallback made for a missing one.
    CHECK(m->material_count == 1);
    CHECK(m->face_materials[0] == 0 && m->face_materials[1] == 0);
    CHECK(m->materials[0].fallback == 0);
    CHECK(strcmp(m->materials[0].name, "red") == 0);
    CHECK(m->materials[0].Kd[0] == 1.0f && m->materials[0].Kd[1] == 0.5f &&
          m->materials[0].Kd[2] == 0.25f);
    CHECK(m->materials[0].Ns == 32.0f);
    CHECK(strcmp(m->textures[m->materials[0].map_Kd].name, "r.png") == 0);
    CHECK(strcmp(m->textures[m->materials[0].map_Kd].path, "r.png") == 0);

    CHECK(m->object_count == 1);
    CHECK(strcmp(m->objects[0].name, "quad") == 0);
    CHECK(m->objects[0].face_count == 2);
    fast_obj_destroy(m);
  }

  CHECK(fast_obj_read("does-not-exist.obj") == NULL);

  if (failures == 0)
    printf("fast_obj C++ ok\n");
  return failures != 0;
}
