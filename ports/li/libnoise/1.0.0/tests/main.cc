#include <noise/noise.h>
#include <noise/noiseutils.h>

#include <cmath>
#include <cstdio>

static int failures = 0;

#define CHECK(cond)                                                    \
  do {                                                                 \
    if (!(cond)) {                                                     \
      std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__,      \
                   __LINE__, #cond);                                   \
      ++failures;                                                      \
    }                                                                  \
  } while (0)

// The reference values come from the library itself; the tolerance leaves
// room for the floating-point contraction that differs between compilers.
#define NEAR(a, b) (std::fabs((a) - (b)) < 1e-9)
#define NEARF(a, b) (std::fabs((a) - (b)) < 1e-6)

int main() {
  using namespace noise::module;

  Perlin perlin;
  perlin.SetSeed(42);
  perlin.SetFrequency(2.0);
  perlin.SetOctaveCount(4);
  CHECK(NEAR(perlin.GetValue(0.37, 1.21, 2.53), -0.61916538056695869));
  CHECK(NEAR(perlin.GetValue(-3.3, 0.8, 5.1), 0.17766295304285795));
  CHECK(perlin.GetValue(0.0, 0.0, 0.0) == 0.0);  // an integer lattice point

  RidgedMulti ridged;
  ridged.SetSeed(7);
  ridged.SetFrequency(1.5);
  ridged.SetOctaveCount(5);
  CHECK(NEAR(ridged.GetValue(0.37, 1.21, 2.53), 0.37510278084958082));
  CHECK(NEAR(ridged.GetValue(-3.3, 0.8, 5.1), 0.13187425651141191));

  // Perlin is the control: the first point falls outside [0, 1000] and takes
  // source 0 (Perlin), the second inside it and takes source 1 (RidgedMulti).
  Select select;
  select.SetSourceModule(0, perlin);
  select.SetSourceModule(1, ridged);
  select.SetControlModule(perlin);
  select.SetBounds(0.0, 1000.0);
  select.SetEdgeFalloff(0.0);
  CHECK(NEAR(select.GetValue(0.37, 1.21, 2.53), -0.61916538056695869));
  CHECK(NEAR(select.GetValue(-3.3, 0.8, 5.1), 0.13187425651141191));

  bool threw = false;
  try {
    perlin.SetOctaveCount(31);
  } catch (noise::ExceptionInvalidParam&) {
    threw = true;
  }
  CHECK(threw);

  Const half;
  half.SetConstValue(0.5);
  utils::NoiseMap flat;
  utils::NoiseMapBuilderPlane flatBuilder;
  flatBuilder.SetSourceModule(half);
  flatBuilder.SetDestNoiseMap(flat);
  flatBuilder.SetDestSize(4, 2);
  flatBuilder.SetBounds(0.0, 1.0, 0.0, 1.0);
  flatBuilder.Build();
  CHECK(flat.GetWidth() == 4);
  CHECK(flat.GetHeight() == 2);
  CHECK(flat.GetValue(0, 0) == 0.5f);
  CHECK(flat.GetValue(3, 1) == 0.5f);

  // Cell (x, z) samples the module at (0.4x, 0, 1 + 2z/3).
  utils::NoiseMap map;
  utils::NoiseMapBuilderPlane builder;
  builder.SetSourceModule(perlin);
  builder.SetDestNoiseMap(map);
  builder.SetDestSize(5, 3);
  builder.SetBounds(0.0, 2.0, 1.0, 3.0);
  builder.Build();
  CHECK(map.GetWidth() == 5);
  CHECK(map.GetHeight() == 3);
  CHECK(NEARF(map.GetValue(4, 2), 0.475439101));
  CHECK(NEARF(map.GetValue(2, 1), perlin.GetValue(0.8, 0.0, 1.0 + 2.0 / 3.0)));

  return failures == 0 ? 0 : 1;
}
