#include <ozz/animation/offline/animation_builder.h>
#include <ozz/animation/offline/raw_animation.h>
#include <ozz/animation/offline/raw_skeleton.h>
#include <ozz/animation/offline/skeleton_builder.h>
#include <ozz/animation/runtime/animation.h>
#include <ozz/animation/runtime/local_to_model_job.h>
#include <ozz/animation/runtime/sampling_job.h>
#include <ozz/animation/runtime/skeleton.h>
#include <ozz/base/maths/simd_math.h>
#include <ozz/base/maths/soa_transform.h>
#include <ozz/geometry/runtime/skinning_job.h>

#include <cmath>
#include <cstdint>

int main() {
  using namespace ozz::animation;
  offline::RawSkeleton rig;
  rig.roots.resize(1);
  rig.roots[0].name = "root";
  rig.roots[0].children.resize(1);
  rig.roots[0].children[0].name = "tip";
  auto skeleton = offline::SkeletonBuilder{}(rig);

  offline::RawAnimation clip;
  clip.duration = 2.f;
  clip.tracks.resize(2);
  clip.tracks[0].translations = {{0.f, {0.f, 0.f, 0.f}}, {2.f, {8.f, 0.f, 0.f}}};
  clip.tracks[1].translations = {{0.f, {0.f, 3.f, 0.f}}};
  auto animation = offline::AnimationBuilder{}(clip);
  if (!skeleton || !animation || animation->num_tracks() != skeleton->num_joints() ||
      animation->duration() != clip.duration) {
    return 1;
  }

  ozz::math::SoaTransform pose[1];
  SamplingJob::Context context(animation->num_tracks());
  SamplingJob sample;
  sample.animation = animation.get();
  sample.context = &context;
  sample.ratio = 0.25f;
  sample.output = pose;
  if (!sample.Run()) {
    return 2;
  }

  ozz::math::Float4x4 matrices[2];
  LocalToModelJob model;
  model.skeleton = skeleton.get();
  model.input = pose;
  model.output = matrices;
  if (!model.Run()) {
    return 3;
  }

  const std::uint16_t joint[] = {1};
  const float vertex[] = {1.f, 2.f, 3.f};
  float result[3] = {};
  ozz::geometry::SkinningJob skin;
  skin.vertex_count = 1;
  skin.influences_count = 1;
  skin.joint_matrices = matrices;
  skin.joint_indices = joint;
  skin.joint_indices_stride = sizeof joint;
  skin.in_positions = vertex;
  skin.in_positions_stride = sizeof vertex;
  skin.out_positions = result;
  skin.out_positions_stride = sizeof result;
  if (!skin.Run()) {
    return 4;
  }
  // Sampling uses 15-bit quantization for rotation components and a SIMD
  // reciprocal estimate for interpolation, so every coordinate can drift.
  const bool positioned = std::abs(result[0] - 3.f) < 0.001f &&
                          std::abs(result[1] - 5.f) < 0.001f &&
                          std::abs(result[2] - 3.f) < 0.001f;
  return positioned ? 0 : 5;
}
