#include <PlayRho/PlayRho.hpp>

int main() {
  using namespace playrho;
  using namespace playrho::d2;

#ifdef PLAYRHO_INT128
  // The product needs a 128-bit intermediate before rescaling.
  if (Fixed64{1'000'000u} * Fixed64{1.5} != Fixed64{1'500'000}) {
    return 2;
  }
#endif

  World world;
  BodyConf body;
  body.UseType(BodyType::Dynamic);
  const auto target = CreateBody(world, body);
  const auto velocity = LinearVelocity2{2_mps, 0_mps};
  body.UseLocation({-2_m, 0_m}).UseLinearVelocity(velocity);
  const auto striker = CreateBody(world, body);

  const auto disk = DiskShapeConf{0.5_m}.UseDensity(1_kgpm2).UseRestitution(1);
  CreateFixture(world, target, disk);
  CreateFixture(world, striker, disk);
  for (int i = 0; i < 60; ++i) {
    Step(world, 1_s / 60);
  }

  // Equal masses exchange velocities in a head-on elastic collision.
  const auto speed = GetMagnitude(GetLinearVelocity(world, striker));
  const auto error = GetMagnitude(GetLinearVelocity(world, target) - velocity);
  return speed < 0.001_mps && error < 0.001_mps ? 0 : 1;
}
