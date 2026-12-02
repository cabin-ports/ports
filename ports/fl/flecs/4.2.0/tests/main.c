#include <flecs.h>

#include <stdio.h>
#include <string.h>

typedef struct {
  float x, y;
} Position, Velocity;

#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);          \
      return 1;                                                                \
    }                                                                          \
  } while (0)

int main(void) {
  ecs_world_t *world = ecs_init();
  CHECK(world != NULL);

  ECS_COMPONENT(world, Position);
  ECS_COMPONENT(world, Velocity);

  ecs_entity_t bob = ecs_entity(world, {.name = "Bob"});
  ecs_set(world, bob, Position, {10, 20});
  ecs_set(world, bob, Velocity, {1, 2});

  ecs_query_t *q = ecs_query(world, {.terms = {{ecs_id(Position)},
                                               {ecs_id(Velocity), .inout = EcsIn}}});
  CHECK(q != NULL);

  int rows = 0;
  ecs_iter_t it = ecs_query_iter(world, q);
  while (ecs_query_next(&it)) {
    Position *p = ecs_field(&it, Position, 0);
    const Velocity *v = ecs_field(&it, Velocity, 1);
    for (int i = 0; i < it.count; i++) {
      p[i].x += v[i].x;
      p[i].y += v[i].y;
      rows++;
    }
  }
  CHECK(rows == 1);

  const Position *p = ecs_get(world, bob, Position);
  CHECK(p != NULL);
  CHECK(p->x == 11.0f);
  CHECK(p->y == 22.0f);

  CHECK(ecs_lookup(world, "Bob") == bob);
  CHECK(strcmp(ecs_get_name(world, bob), "Bob") == 0);

  CHECK(ecs_has(world, bob, Velocity));
  ecs_remove(world, bob, Velocity);
  CHECK(!ecs_has(world, bob, Velocity));
  CHECK(ecs_has(world, bob, Position));

  ecs_query_fini(q);
  CHECK(ecs_fini(world) == 0);
  puts("flecs C consumer: OK");
  return 0;
}
