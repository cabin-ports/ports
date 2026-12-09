// The implementation is C only, so this translation unit takes the header's
// declarations alone; tests/cxx calls them, linked with a C source.
#define _STDBOOL_H  // keeps physac.h from declaring its own "enum bool"
#define PHYSAC_STANDALONE
#include <physac.h>

#include <type_traits>

static_assert(sizeof(Vector2) == 2 * sizeof(float), "Vector2 is two floats");
static_assert(std::is_same<decltype(PhysicsBodyData::position), Vector2>::value, "body position");
static_assert(std::is_same<decltype(PhysicsBodyData::enabled), bool>::value, "the C++ bool");
static_assert(std::is_same<decltype(CreatePhysicsBodyCircle(Vector2(), 0.0f, 0.0f)), PhysicsBody>::value,
              "CreatePhysicsBodyCircle");
static_assert(std::is_same<decltype(GetPhysicsBodiesCount()), int>::value, "GetPhysicsBodiesCount");
static_assert(PHYSICS_CIRCLE == 0 && PHYSICS_POLYGON == 1, "shape types");
static_assert(PHYSAC_MAX_BODIES == 64 && PHYSAC_CIRCLE_VERTICES == 24, "limits");

int main() { return 0; }
