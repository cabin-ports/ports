#include <flecs.h>

#include <cstdio>
#include <cstring>

struct Position {
  float x, y;
};

struct Velocity {
  float x, y;
};

#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);     \
      return 1;                                                                \
    }                                                                          \
  } while (0)

static bool at(flecs::entity e, float x, float y) {
  const Position *p = e.try_get<Position>();
  return p != nullptr && p->x == x && p->y == y;
}

int main() {
  flecs::world ecs;

  flecs::entity bob =
      ecs.entity("Bob").set(Position{10, 20}).set(Velocity{1, 2});
  flecs::entity alice =
      ecs.entity("Alice").set(Position{0, 0}).set(Velocity{-1, 3});

  ecs.system<Position, const Velocity>().multi_threaded().each(
      [](Position &p, const Velocity &v) {
        p.x += v.x;
        p.y += v.y;
      });

  CHECK(ecs.progress());
  CHECK(at(bob, 11, 22));
  CHECK(at(alice, -1, 3));

  // With two stages the worker thread runs the system on one of the two rows.
  ecs.set_threads(2);
  CHECK(ecs.get_stage_count() == 2);
  CHECK(ecs.progress());
  CHECK(at(bob, 12, 24));
  CHECK(at(alice, -2, 6));

  CHECK(ecs.lookup("Bob") == bob);
  CHECK(ecs.lookup("Alice") == alice);
  CHECK(std::strcmp(bob.name().c_str(), "Bob") == 0);
  CHECK(ecs.count<Position>() == 2);

  CHECK(bob.has<Velocity>());
  bob.remove<Velocity>();
  CHECK(!bob.has<Velocity>());
  CHECK(bob.has<Position>());

  // The system no longer matches Bob.
  CHECK(ecs.progress());
  CHECK(at(bob, 12, 24));
  CHECK(at(alice, -3, 9));

  std::puts("flecs C++ consumer: OK");
  return 0;
}
