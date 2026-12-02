#include <cstdio>
#include <type_traits>

#include "entityx/entityx.h"
#include "entityx/help/Timer.h"

struct Position {
  Position(int x, int y) : x(x), y(y) {}
  int x, y;
};
struct Velocity {
  Velocity(int dx, int dy) : dx(dx), dy(dy) {}
  int dx, dy;
};
struct Ping {
  explicit Ping(int n) : n(n) {}
  int n;
};
struct Counter : entityx::Receiver<Counter> {
  int total = 0;
  void receive(const Ping &p) { total += p.n; }
};

struct Movement : entityx::System<Movement> {
  void update(entityx::EntityManager &es, entityx::EventManager &,
              entityx::TimeDelta dt) override {
    es.each<Position, Velocity>(
        [dt](entityx::Entity, Position &p, Velocity &v) {
          p.x += static_cast<int>(v.dx * dt);
        });
  }
};

static int failures = 0;
#define CHECK(c)                                                    \
  do {                                                              \
    if (!(c)) {                                                     \
      std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c);     \
      ++failures;                                                   \
    }                                                               \
  } while (0)

int main() {
  entityx::EventManager events;
  entityx::EntityManager entities(events);

  entityx::Entity a = entities.create();
  entityx::Entity b = entities.create();
  a.assign<Position>(1, 2);
  a.assign<Velocity>(10, 20);
  b.assign<Position>(5, 6);
  CHECK(entities.size() == 2);
  CHECK(a.has_component<Velocity>());
  CHECK(!b.has_component<Velocity>());

  int visited = 0;
  entities.each<Position, Velocity>(
      [&](entityx::Entity, Position &p, Velocity &v) {
        ++visited;
        p.x += v.dx;
        p.y += v.dy;
      });
  CHECK(visited == 1);
  CHECK(a.component<Position>()->x == 11);
  CHECK(a.component<Position>()->y == 22);
  CHECK(b.component<Position>()->x == 5);

  int sum = 0;
  entities.each<Position>([&](entityx::Entity, Position &p) { sum += p.x; });
  CHECK(sum == 16);

  entityx::SystemManager systems(entities, events);
  systems.add<Movement>();
  systems.configure();
  systems.update_all(0.5);
  CHECK(a.component<Position>()->x == 16);
  systems.update<Movement>(1.0);
  CHECK(a.component<Position>()->x == 26);

  entityx::help::Timer timer;
  timer.restart();
  (void)timer.elapsed();  // system_clock: no monotonic value to assert

  Counter counter;
  events.subscribe<Ping>(counter);
  events.emit<Ping>(3);
  events.emit<Ping>(4);
  CHECK(counter.total == 7);

  entityx::Entity::Id bid = b.id();
  CHECK(entities.valid(bid));
  b.destroy();
  CHECK(!b.valid());
  CHECK(!entities.valid(bid));
  CHECK(a.valid());
  CHECK(entities.size() == 1);

  CHECK(entityx::MAX_COMPONENTS == 64);
  CHECK((std::is_same<entityx::TimeDelta, double>::value));

  if (failures == 0) std::puts("entityx ok");
  return failures != 0;
}
