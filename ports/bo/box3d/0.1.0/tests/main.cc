// Upstream builds its tests with -ffp-contract=off too: the determinism
// scene must not fuse its multiply-adds.
#if defined(__clang__)
#pragma STDC FP_CONTRACT OFF
#elif defined(__GNUC__)
#pragma GCC optimize("fp-contract=off")
#endif

#include <box3d/box3d.h>
#include <box3d/collision.h>
#include <box3d/math_functions.h>

#include <cstdint>
#include <cstdio>

#define CHECK(cond)                                                         \
  do {                                                                      \
    if (!(cond)) {                                                          \
      std::fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, \
                   #cond);                                                  \
      return 1;                                                             \
    }                                                                       \
  } while (0)

// Upstream's HelloWorld (test/test_world.c, whose notice follows): a box
// dropped onto the ground comes to rest on it.
// SPDX-FileCopyrightText: 2026 Erin Catto
// SPDX-License-Identifier: MIT
static int hello_world() {
  b3WorldDef worldDef = b3DefaultWorldDef();
  worldDef.gravity = b3Vec3{0.0f, -10.0f, 0.0f};
  b3WorldId worldId = b3CreateWorld(&worldDef);
  CHECK(b3World_IsValid(worldId));

  b3BodyDef groundBodyDef = b3DefaultBodyDef();
  groundBodyDef.position = b3Pos{0.0f, -10.0f, 0.0f};
  b3BodyId groundId = b3CreateBody(worldId, &groundBodyDef);
  CHECK(b3Body_IsValid(groundId));
  b3BoxHull groundBox = b3MakeBoxHull(50.0f, 10.0f, 50.0f);
  b3ShapeDef groundShapeDef = b3DefaultShapeDef();
  b3CreateHullShape(groundId, &groundShapeDef, &groundBox.base);

  b3BodyDef bodyDef = b3DefaultBodyDef();
  bodyDef.type = b3_dynamicBody;
  bodyDef.position = b3Pos{0.0f, 4.0f, 0.0f};
  b3BodyId bodyId = b3CreateBody(worldId, &bodyDef);
  b3BoxHull dynamicBox = b3MakeCubeHull(1.0f);
  b3ShapeDef shapeDef = b3DefaultShapeDef();
  shapeDef.density = 1.0f;
  shapeDef.baseMaterial.friction = 0.3f;
  b3CreateHullShape(bodyId, &shapeDef, &dynamicBox.base);

  for (int i = 0; i < 90; ++i) {
    b3World_Step(worldId, 1.0f / 60.0f, 4);
  }

  b3Pos position = b3Body_GetPosition(bodyId);
  b3Quat rotation = b3Body_GetRotation(bodyId);
  b3DestroyWorld(worldId);
  CHECK(!b3World_IsValid(worldId));

  CHECK(b3AbsFloat(position.y - 1.0f) < 0.01f);
  CHECK(b3AbsFloat(rotation.v.x) < 0.01f);
  CHECK(b3AbsFloat(rotation.v.z) < 0.01f);
  return 0;
}

// The falling ragdolls of shared/determinism.c and shared/human.c, as
// test/test_determinism.c runs them (notices follow): upstream expects the
// same sleep step and transform hash on every platform and worker count
// (single precision).  CreateHuman's bones are restated as a table, created
// in upstream's order; userData stays NULL and colorize false.
// SPDX-FileCopyrightText: 2022 Erin Catto
// SPDX-FileCopyrightText: 2025 Erin Catto
// SPDX-FileCopyrightText: 2026 Erin Catto
// SPDX-License-Identifier: MIT
enum { BONE_COUNT = 14, GROUP_SIZE = 2, GRID_COUNT = 2 };
#define GRID_SIZE 15.0f

struct Bone {
  int parent;
  bool groupFiltered;  // shape filter groupIndex -groupIndex rather than 0
  b3Transform reference;
  b3Capsule capsule;
  b3JointType jointType;
  b3Transform frameA, frameB;
  float swingLimit;
  float lowerTwist, upperTwist;
  float friction;
};

#define DEG B3_DEG_TO_RAD
static const Bone kBones[BONE_COUNT] = {
    // pelvis
    {-1, false, {{0.0f, 0.932087f, -0.051708f}, {{0.739169f, 0.0f, 0.0f}, 0.673520f}},
     {{0.07f, 0.0f, -0.08f}, {-0.07f, 0.0f, -0.08f}, 0.13f},
     b3_sphericalJoint, {{0}}, {{0}}, 0.0f, 0.0f, 0.0f, 1.0f},
    // spine_01
    {0, true, {{0.0f, 1.113505f, -0.03481f}, {{0.739973f, 0.0f, 0.0f}, 0.672637f}},
     {{0.06f, -0.0f, -0.052264f}, {-0.06f, 0.0f, -0.052264f}, 0.12f},
     b3_sphericalJoint,
     {{0.000000, 0.000000, -0.182204}, {{-0.999999, 0.000000, -0.000000}, 0.001194}},
     {{0.000000, 0.000000, -0.007736}, {{-1.000000, 0.000000, -0.000000}, 0.000000}},
     25.0f * DEG, -15.0f * DEG, 15.0f * DEG, 1.0f},
    // spine_02
    {1, false, {{0.0f, 1.194336f, -0.027087f}, {{0.703611f, 0.0f, 0.0f}, 0.710586f}},
     {{0.08f, -0.015133f, -0.091801f}, {-0.08f, -0.015133f, -0.091801f}, 0.10f},
     b3_sphericalJoint,
     {{0.000000, -0.000000, -0.088935}, {{-0.998619, -0.000000, 0.000000}, -0.052540}},
     {{-0.000000, 0.000000, -0.008199}, {{-1.000000, 0.000000, -0.000000}, 0.000000}},
     25.0f * DEG, -15.0f * DEG, 15.0f * DEG, 1.0f},
    // spine_03
    {2, false, {{-0.0f, 1.31043f, -0.028232f}, {{0.669856f, 0.000001f, -0.000001f}, 0.742491f}},
     {{0.11f, -0.039753f, -0.13f}, {-0.11f, -0.039753f, -0.13f}, 0.145f},
     b3_sphericalJoint,
     {{-0.000000, 0.000000, -0.124298}, {{-0.998921, 0.000001, -0.000001}, -0.046434}},
     {{0.000000, 0.000000, 0.000000}, {{-1.000000, 0.000000, -0.000001}, 0.000000}},
     15.0f * DEG, -10.0f * DEG, 10.0f * DEG, 1.0f},
    // neck
    {3, false, {{0.0f, 1.575582f, -0.055837f}, {{0.879922f, 0.0f, 0.0f}, 0.475118f}},
     {{-0.000001f, -0.0f, -0.02f}, {0.0f, -0.005f, -0.08f}, 0.07f},
     b3_sphericalJoint,
     {{0.000001, -0.000259, -0.266585}, {{-0.942192, -0.000001, 0.000000}, 0.335074}},
     {{0.000000, 0.000000, 0.000000}, {{-1.000000, 0.000000, -0.000001}, 0.000000}},
     45.0f * DEG, -15.0f * DEG, 15.0f * DEG, 0.8f},
    // head
    {4, false, {{0.0f, 1.653348f, -0.003241f}, {{0.750288f, 0.0f, 0.0f}, 0.661111f}},
     {{-0.000001f, 0.016892f, -0.05869f}, {0.0f, -0.003629f, -0.115072f}, 0.0975f},
     b3_sphericalJoint,
     {{0.000000, 0.001321, -0.093873}, {{-0.974301, -0.000000, -0.000000}, -0.225251}},
     {{0.000000, 0.001268, -0.005104}, {{-1.000000, 0.000000, -0.00000}, 0.000000}},
     15.0f * DEG, -15.0f * DEG, 15.0f * DEG, 0.4f},
    // thigh_l
    {0, true, {{0.090416f, 0.986104f, -0.035090f}, {{-0.703287f, -0.070715f, 0.053866f}, 0.705327f}},
     {{0.023719f, 0.006008f, -0.039068f}, {-0.064492f, -0.004664f, -0.424718f}, 0.09f},
     b3_sphericalJoint,
     {{0.05f, 0.011537f, -0.055325f}, {{-0.714896, -0.022305, -0.698361}, -0.026790}},
     {{0.0f, 0.0f, 0.0f}, {{-0.002064, 0.758987, 0.017046}, 0.650880}},
     10.0f * DEG, -60.0f * DEG, 40.0f * DEG, 1.0f},
    // calf_l
    {6, false, {{0.101198f, 0.527027f, -0.037374f}, {{-0.653328f, -0.066860f, 0.058582f}, 0.751838f}},
     {{0.001778f, 0.0f, 0.009841f}, {-0.078577f, 0.014707f, -0.41816f}, 0.075f},
     b3_revoluteJoint,
     {{-0.069989, 0.000253, -0.453844}, {{-0.000677, 0.760087, 0.105674}, 0.641171}},
     {{0.0f, 0.0f, 0.0f}, {{-0.044589, 0.765540, 0.053368}, 0.639619}},
     0.0f, -5.0f * DEG, 45.0f * DEG, 1.0f},
    // thigh_r
    {0, true, {{-0.090416f, 0.986104f, -0.03509f}, {{-0.703287f, 0.070715f, -0.053865f}, 0.705326f}},
     {{-0.023719f, 0.006008f, -0.039068f}, {0.064492f, -0.004664f, -0.424718f}, 0.09f},
     b3_sphericalJoint,
     {{-0.05, 0.011537, -0.055326}, {{-0.039089, -0.714094, 0.043177}, 0.697623}},
     {{0.0f, 0.0f, 0.0f}, {{0.758805, -0.019886, -0.651012}, -0.001759}},
     10.0f * DEG, -30.0f * DEG, 60.0f * DEG, 1.0f},
    // calf_r
    {8, false, {{-0.101198f, 0.527027f, -0.037373f}, {{-0.653327f, 0.06686f, -0.058582f}, 0.751839f}},
     {{-0.001820f, 0.0f, 0.010071f}, {0.077883f, 0.014825f, -0.418047f}, 0.075f},
     b3_revoluteJoint,
     {{0.069988, 0.000253, -0.453844}, {{0.760086, -0.000675, -0.641171}, -0.105676}},
     {{0.0f, 0.0f, 0.0f}, {{0.765540, -0.044589, -0.639619}, -0.053368}},
     0.0f, -45.0f * DEG, 5.0f * DEG, 1.0f},
    // upper_arm_l
    {3, false, {{0.20378f, 1.484275f, -0.115897f}, {{0.143082f, 0.695980f, -0.690130f}, 0.13733f}},
     {{0.0f, 0.0f, 0.0f}, {-0.091118f, 0.037775f, 0.229719f}, 0.075f},
     b3_sphericalJoint,
     {{0.203780, -0.069369, -0.181921}, {{-0.278486, 0.445600, -0.097014}, 0.845266}},
     {{0.000000, 0.000000, 0.000000}, {{-0.201396, -0.001586, 0.901850}, 0.382234}},
     60.0f * DEG, -5.0f * DEG, 5.0f * DEG, 1.0f},
    // lower_arm_l
    {10, false, {{0.305614f, 1.242908f, -0.117599f}, {{0.165048f, 0.563437f, -0.802002f}, 0.109959f}},
     {{0.0f, 0.0f, 0.0f}, {-0.142406f, 0.039392f, 0.261092f}, 0.05f},
     b3_revoluteJoint,
     {{-0.095482, 0.039584, 0.240723}, {{0.512487, -0.180629, 0.839474}, 0.003742}},
     {{0.0f, 0.0f, 0.0f}, {{0.503803, -0.029831, 0.858168}, 0.094017}},
     0.0f, -5.0f * DEG, 60.0f * DEG, 1.0f},
    // upper_arm_r
    {3, false, {{-0.20378f, 1.484276f, -0.115899f}, {{0.143083f, -0.695978f, 0.690132f}, 0.137329f}},
     {{0.0f, 0.0f, 0.0f}, {0.091118f, 0.037775f, 0.229718f}, 0.075f},
     b3_sphericalJoint,
     {{-0.203779, -0.069371, -0.181922}, {{-0.253621, -0.414842, 0.106962}, 0.867261}},
     {{0.000000, 0.000000, 0.000000}, {{-0.201397, 0.001587, -0.901850}, 0.382233}},
     60.0f * DEG, -5.0f * DEG, 5.0f * DEG, 1.0f},
    // lower_arm_r
    {12, false, {{-0.305614f, 1.242907f, -0.117599f}, {{0.165048f, -0.563437f, 0.802002f}, 0.109959f}},
     {{0.0f, 0.0f, 0.0f}, {0.142406f, 0.039392f, 0.261092f}, 0.05f},
     b3_revoluteJoint,
     {{0.095484, 0.039585, 0.240723}, {{-0.180627, 0.512487, -0.003744}, -0.839474}},
     {{0.0f, 0.0f, 0.0f}, {{-0.029831, 0.503803, -0.094017}, -0.858169}},
     0.0f, -60.0f * DEG, 5.0f * DEG, 1.0f},
};

static void create_human(b3BodyId bodies[BONE_COUNT], b3WorldId worldId,
                         b3Pos position, int groupIndex) {
  const float frictionTorque = 5.0f, hertz = 1.0f, dampingRatio = 0.7f;

  b3BodyDef bodyDef = b3DefaultBodyDef();
  bodyDef.type = b3_dynamicBody;
  b3ShapeDef shapeDef = b3DefaultShapeDef();
  shapeDef.baseMaterial.rollingResistance = 0.2f;

  for (int i = 0; i < BONE_COUNT; ++i) {
    const Bone* bone = &kBones[i];
    bodyDef.rotation = bone->reference.q;
    bodyDef.position = b3OffsetPos(position, bone->reference.p);
    bodies[i] = b3CreateBody(worldId, &bodyDef);
    shapeDef.filter.groupIndex = bone->groupFiltered ? -groupIndex : 0;
    b3CreateCapsuleShape(bodies[i], &shapeDef, &bone->capsule);
  }

  for (int i = 1; i < BONE_COUNT; ++i) {
    const Bone* bone = &kBones[i];
    b3Transform frameA = bone->frameA;
    b3Transform frameB = bone->frameB;
    frameA.q = b3NormalizeQuat(frameA.q);
    frameB.q = b3NormalizeQuat(frameB.q);

    if (bone->jointType == b3_revoluteJoint) {
      b3RevoluteJointDef jointDef = b3DefaultRevoluteJointDef();
      jointDef.base.bodyIdA = bodies[bone->parent];
      jointDef.base.bodyIdB = bodies[i];
      jointDef.base.localFrameA = frameA;
      jointDef.base.localFrameB = frameB;
      jointDef.enableLimit = true;
      jointDef.lowerAngle = bone->lowerTwist;
      jointDef.upperAngle = bone->upperTwist;
      jointDef.enableSpring = true;
      jointDef.hertz = hertz;
      jointDef.dampingRatio = dampingRatio;
      jointDef.enableMotor = true;
      jointDef.maxMotorTorque = bone->friction * frictionTorque;
      b3CreateRevoluteJoint(worldId, &jointDef);
    } else {
      b3SphericalJointDef jointDef = b3DefaultSphericalJointDef();
      jointDef.base.bodyIdA = bodies[bone->parent];
      jointDef.base.bodyIdB = bodies[i];
      jointDef.base.localFrameA = frameA;
      jointDef.base.localFrameB = frameB;
      jointDef.enableConeLimit = true;
      jointDef.coneAngle = bone->swingLimit;
      jointDef.enableTwistLimit = true;
      jointDef.lowerTwistAngle = bone->lowerTwist;
      jointDef.upperTwistAngle = bone->upperTwist;
      jointDef.enableSpring = true;
      jointDef.hertz = hertz;
      jointDef.dampingRatio = dampingRatio;
      jointDef.enableMotor = true;
      jointDef.maxMotorTorque = bone->friction * frictionTorque;
      b3CreateSphericalJoint(worldId, &jointDef);
    }
  }

  // The thighs do not collide (bones 6 and 8).
  b3FilterJointDef filterDef = b3DefaultFilterJointDef();
  filterDef.base.bodyIdA = bodies[6];
  filterDef.base.bodyIdB = bodies[8];
  b3CreateFilterJoint(worldId, &filterDef);
}

static int falling_ragdolls(int workerCount) {
  b3WorldDef worldDef = b3DefaultWorldDef();
  worldDef.workerCount = workerCount;
  b3WorldId worldId = b3CreateWorld(&worldDef);

  static b3BodyId bodies[GRID_COUNT * GRID_COUNT][GROUP_SIZE][BONE_COUNT];

  int halfMeshGridRows = 4;
  float meshGridCellWidth = GRID_SIZE / (2.0f * halfMeshGridRows);
  b3MeshData* gridMesh = b3CreateGridMesh(
      2 * halfMeshGridRows, 2 * halfMeshGridRows, meshGridCellWidth, 0, true);
  b3MeshData* torusMesh = b3CreateTorusMesh(16, 16, 0.25f * GRID_SIZE, 1.0f);
  CHECK(gridMesh != nullptr && torusMesh != nullptr);

  float span = GRID_SIZE * GRID_COUNT;
  b3BodyDef bodyDef = b3DefaultBodyDef();
  b3ShapeDef shapeDef = b3DefaultShapeDef();
  bodyDef.position.x = -0.5f * span + 0.5f * GRID_SIZE;
  for (int i = 0; i < GRID_COUNT; ++i) {
    bodyDef.position.z = -0.5f * span + 0.5f * GRID_SIZE;
    for (int j = 0; j < GRID_COUNT; ++j) {
      b3BodyId body = b3CreateBody(worldId, &bodyDef);
      b3CreateMeshShape(body, &shapeDef, gridMesh, b3Vec3_one);
      b3CreateMeshShape(body, &shapeDef, torusMesh, b3Vec3_one);

      // CreateGroup( data, worldId, i, j )
      int groupIndex = i * GRID_COUNT + j;
      float groupDistance = 1.0f * span / GRID_COUNT;
      b3Pos position;
      position.x = -0.5f * span + groupDistance * (j + 0.5f);
      position.y = 15.0f;
      position.z = -0.5f * span + groupDistance * (i + 0.5f);
      for (int k = 0; k < GROUP_SIZE; ++k) {
        create_human(bodies[groupIndex][k], worldId, position, groupIndex);
        position.x += 0.75f;
      }

      bodyDef.position.z += GRID_SIZE;
    }
    bodyDef.position.x += GRID_SIZE;
  }

  int stepCount = 0;
  int sleepStep = -1;
  std::uint32_t hash = 0;
  while (hash == 0) {
    CHECK(stepCount < 1000);
    b3World_Step(worldId, 1.0f / 60.0f, 4);

    if (b3World_GetBodyEvents(worldId).moveCount == 0) {
      CHECK(b3World_GetAwakeBodyCount(worldId) == 0);
      hash = B3_HASH_INIT;
      for (int g = 0; g < GRID_COUNT * GRID_COUNT; ++g) {
        for (int k = 0; k < GROUP_SIZE; ++k) {
          for (int b = 0; b < BONE_COUNT; ++b) {
            b3WorldTransform xf = b3Body_GetTransform(bodies[g][k][b]);
            hash = b3Hash(hash, reinterpret_cast<std::uint8_t*>(&xf),
                          sizeof(b3WorldTransform));
          }
        }
      }
      sleepStep = stepCount;
    }
    stepCount += 1;
  }

  b3DestroyWorld(worldId);
  b3DestroyMesh(gridMesh);
  b3DestroyMesh(torusMesh);

  if (sleepStep != 269 || hash != 0x50313037u) {
    std::fprintf(stderr, "workers=%d sleepStep=%d hash=0x%08X\n", workerCount,
                 sleepStep, static_cast<unsigned>(hash));
  }
  CHECK(sleepStep == 269);
  CHECK(hash == 0x50313037u);
  return 0;
}

int main() {
  b3Version version = b3GetVersion();
  CHECK(version.major == 0 && version.minor == 1 && version.revision == 0);

  if (hello_world() != 0 || falling_ragdolls(0) != 0 ||
      falling_ragdolls(4) != 0) {
    return 1;
  }
  std::puts("box3d C++ consumer: ok");
  return 0;
}
