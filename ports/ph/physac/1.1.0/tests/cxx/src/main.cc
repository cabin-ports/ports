#define _STDBOOL_H  // keeps physac.h from declaring its own "enum bool"
#define PHYSAC_STANDALONE
#include <physac.h>

#include <cstdio>
#include <ctime>

#define CHECK(cond)                                                   \
  do {                                                                \
    if (!(cond)) {                                                    \
      std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #cond); \
      return 1;                                                       \
    }                                                                 \
  } while (0)

int main() {
  InitPhysics();
  CHECK(GetPhysicsBodiesCount() == 0);

  Vector2 floor_at = {100.0f, 200.0f};
  Vector2 circle_at = {100.0f, 10.0f};
  PhysicsBody floor = CreatePhysicsBodyRectangle(floor_at, 400.0f, 20.0f, 1.0f);
  floor->enabled = false;  // static: no dynamics, still collides
  PhysicsBody circle = CreatePhysicsBodyCircle(circle_at, 5.0f, 1.0f);

  CHECK(GetPhysicsBodiesCount() == 2);
  CHECK(GetPhysicsBody(0) == floor && GetPhysicsBody(1) == circle);
  CHECK(GetPhysicsShapeType(0) == PHYSICS_POLYGON);
  CHECK(GetPhysicsShapeType(1) == PHYSICS_CIRCLE);
  CHECK(GetPhysicsShapeVerticesCount(0) == 4);
  CHECK(GetPhysicsShapeVerticesCount(1) == PHYSAC_CIRCLE_VERTICES);
  CHECK(circle->enabled && !floor->enabled);  // the C source and this one agree on bool
  CHECK(circle->position.x == 100.0f && circle->position.y == 10.0f);

  // RunPhysicsStep() advances by elapsed wall-clock time, so spin until the
  // circle has fallen under gravity (+y), with a deadline.
  SetPhysicsGravity(0.0f, 9.81f);
  std::clock_t deadline = std::clock() + 5 * CLOCKS_PER_SEC;
  while (circle->position.y == 10.0f && std::clock() < deadline) RunPhysicsStep();
  CHECK(circle->position.y > 10.0f);
  CHECK(circle->position.x == 100.0f);  // gravity has no x component
  CHECK(floor->position.y == 200.0f);   // static body stays put

  DestroyPhysicsBody(circle);
  CHECK(GetPhysicsBodiesCount() == 1);
  DestroyPhysicsBody(floor);
  CHECK(GetPhysicsBodiesCount() == 0);

  ClosePhysics();
  std::puts("physac (C++ over a C implementation): ok");
  return 0;
}
