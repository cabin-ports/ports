#include <MultiSense/MultiSenseChannel.hh>
#include <MultiSense/MultiSenseTypes.hh>
#include <MultiSense/MultiSenseUtilities.hh>

#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

static int failures = 0;
#define CHECK(cond)                                                          \
  do {                                                                       \
    if (!(cond)) {                                                           \
      std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);   \
      ++failures;                                                            \
    }                                                                        \
  } while (0)

static bool approx(double a, double b) { return std::fabs(a - b) < 1e-4; }

using multisense::CameraCalibration;
using multisense::DataSource;
using multisense::Image;
using multisense::ImageFrame;

template <typename T>
static Image make_image(const std::vector<T> &pixels, Image::PixelFormat format,
                        int width, int height, DataSource source) {
  auto bytes = std::make_shared<std::vector<uint8_t>>(pixels.size() * sizeof(T));
  std::memcpy(bytes->data(), pixels.data(), bytes->size());
  Image image;
  image.raw_data = bytes;
  image.image_data_offset = 0;
  image.image_data_length = bytes->size();
  image.format = format;
  image.width = width;
  image.height = height;
  image.source = source;
  return image;
}

// A rectified pair 0.5 m apart with focal length 500 px and the principal
// point at the origin.
static CameraCalibration rectified(float tx_times_fx) {
  CameraCalibration cal;
  cal.P[0][0] = 500.0f;
  cal.P[1][1] = 500.0f;
  cal.P[2][2] = 1.0f;
  cal.P[0][3] = tx_times_fx;
  return cal;
}

static ImageFrame disparity_frame() {
  ImageFrame frame;
  frame.calibration.left = rectified(0.0f);
  frame.calibration.right = rectified(-250.0f);
  // Disparities are 1/16 px: 10, invalid, 25 and 125 px, so depths are
  // 500 * 0.5 / d = 25 m, none, 10 m and 2 m.
  Image disparity = make_image<uint16_t>({160, 0, 400, 2000}, Image::PixelFormat::MONO16,
                                         2, 2, DataSource::LEFT_DISPARITY_RAW);
  disparity.calibration = frame.calibration.left;
  frame.add_image(disparity);
  return frame;
}

static void strings() {
  CHECK(multisense::to_string(multisense::Status::OK) == "OK");
  CHECK(multisense::to_string(multisense::Status::INTERNAL_ERROR) == "ERROR");
  CHECK(multisense::to_string(multisense::Status::INCOMPLETE_APPLICATION) ==
        "INCOMPLETE_APPLICATION");
  CHECK(multisense::to_string(DataSource::LEFT_MONO_RAW) == "LEFT");
  CHECK(multisense::to_string(DataSource::LEFT_DISPARITY_RAW) == "DISPARITY");
  CHECK(multisense::to_string(DataSource::AUX_LUMA_RECTIFIED_RAW) == "AUX_LUMA_RECTIFIED");
  CHECK(multisense::to_string(DataSource::AUX_RECTIFIED_ORB_FEATURES) == "AUX_RECTIFIED_ORB");
}

static void types() {
  multisense::MultiSenseInfo::Version version{7, 9, 0};
  CHECK(version.to_string() == "7.9.0");
  CHECK((version < multisense::MultiSenseInfo::Version{7, 10, 0}));
  CHECK((version >= multisense::MultiSenseInfo::Version{7, 8, 3}));

  multisense::MultiSenseConfig a;
  multisense::MultiSenseConfig b;
  CHECK(a.stereo_config.postfilter_strength == 0.85f);
  CHECK(a == b);
  b.stereo_config.postfilter_strength = 0.5f;
  CHECK(!(a == b));

  multisense::MultiSenseStatus::TimeStatus time;
  time.camera_time = std::chrono::nanoseconds{300};
  time.client_host_time = std::chrono::nanoseconds{1000};
  time.network_delay = std::chrono::nanoseconds{50};
  CHECK(time.offset_to_host().count() == 750);

  multisense::Channel::Config config;
  CHECK(config.receive_buffer_configuration.small_buffer_size == 1500);
  CHECK(config.receive_buffer_configuration.large_buffer_size == 1920 * 1200 * 3);
}

// A channel created without connecting refuses commands and has no data.
static void channel() {
  multisense::Channel::Config config;
  config.connect_on_initialization = false;
  config.receive_buffer_configuration = {1, 64, 1, 4096};
  const auto channel = multisense::Channel::create(config);
  CHECK(channel != nullptr);
  if (channel) {
    CHECK(channel->start_streams({DataSource::LEFT_MONO_RAW}) ==
          multisense::Status::UNINITIALIZED);
    CHECK(channel->stop_streams({DataSource::ALL}) == multisense::Status::UNINITIALIZED);
    CHECK(channel->set_config(multisense::MultiSenseConfig{}) ==
          multisense::Status::UNINITIALIZED);
    CHECK(!channel->get_next_image_frame());
    CHECK(!channel->get_system_status());
  }
}

static void calibration() {
  CameraCalibration cal = rectified(-250.0f);
  cal.K[0][0] = 600.0f;
  cal.K[0][2] = 480.0f;
  cal.K[1][1] = 600.0f;
  cal.K[1][2] = 300.0f;
  cal.K[2][2] = 1.0f;
  cal.P[0][2] = 480.0f;
  cal.D = {0.1f, 0.2f};

  const CameraCalibration half = multisense::scale_calibration(cal, 0.5);
  CHECK(half.K[0][0] == 300.0f && half.K[0][2] == 240.0f);
  CHECK(half.K[1][1] == 300.0f && half.K[1][2] == 150.0f);
  CHECK(half.K[2][2] == 1.0f);
  CHECK(half.P[0][0] == 250.0f && half.P[0][2] == 240.0f && half.P[0][3] == -125.0f);
  CHECK(half.P[1][1] == 250.0f && half.P[2][2] == 1.0f);
  CHECK(half.D == cal.D);
  CHECK(half.rectified_translation()[0] == -0.5f);
}

static void depth() {
  const ImageFrame frame = disparity_frame();

  const auto metres = multisense::create_depth_image(frame, Image::PixelFormat::FLOAT32,
                                                     DataSource::LEFT_DISPARITY_RAW, false, -1.0f);
  CHECK(metres.has_value());
  if (metres) {
    CHECK(metres->format == Image::PixelFormat::FLOAT32);
    CHECK(metres->width == 2 && metres->height == 2);
    CHECK(metres->image_data_length == 4 * sizeof(float));
    CHECK(metres->source == DataSource::LEFT_DISPARITY_RAW);
    CHECK(approx(*metres->at<float>(0, 0), 25.0));
    CHECK(*metres->at<float>(1, 0) == -1.0f);
    CHECK(approx(*metres->at<float>(0, 1), 10.0));
    CHECK(approx(*metres->at<float>(1, 1), 2.0));
  }

  const auto millimetres = multisense::create_depth_image(frame, Image::PixelFormat::MONO16);
  CHECK(millimetres.has_value());
  if (millimetres) {
    CHECK(*millimetres->at<uint16_t>(0, 0) == 25000);
    CHECK(*millimetres->at<uint16_t>(1, 0) == 0);
    CHECK(*millimetres->at<uint16_t>(0, 1) == 10000);
    CHECK(*millimetres->at<uint16_t>(1, 1) == 2000);
  }

  CHECK(!multisense::create_depth_image(frame, Image::PixelFormat::MONO8));
  CHECK(!multisense::create_depth_image(ImageFrame{}, Image::PixelFormat::FLOAT32));
}

static void pointcloud() {
  // The 25 m point lies beyond the 20 m range and the invalid pixel is skipped.
  const auto cloud = multisense::create_pointcloud(disparity_frame(), 20.0);
  CHECK(cloud.has_value());
  if (cloud) {
    CHECK(cloud->cloud.size() == 2);
    if (cloud->cloud.size() == 2) {
      CHECK(approx(cloud->cloud[0].x, 0.0) && approx(cloud->cloud[0].y, 0.02) &&
            approx(cloud->cloud[0].z, 10.0));
      CHECK(approx(cloud->cloud[1].x, 0.004) && approx(cloud->cloud[1].y, 0.004) &&
            approx(cloud->cloud[1].z, 2.0));
    }
  }

  // The aux camera sits halfway between the pair, so a disparity of d px
  // lands d / 2 px to the right of its aux pixel.
  ImageFrame frame;
  frame.calibration.left = rectified(0.0f);
  frame.calibration.right = rectified(-250.0f);
  frame.calibration.aux = rectified(-125.0f);
  Image disparity = make_image<uint16_t>({0, 32, 0, 0}, Image::PixelFormat::MONO16, 4, 1,
                                         DataSource::LEFT_DISPARITY_RAW);
  disparity.calibration = frame.calibration.left;
  frame.add_image(disparity);

  const auto point = multisense::get_aux_3d_point(frame, multisense::Pixel{0, 0}, 3, 0.5);
  CHECK(point.has_value());
  if (point) {
    CHECK(approx(point->x, 0.25) && approx(point->y, 0.0) && approx(point->z, 125.0));
  }
  CHECK(!multisense::get_aux_3d_point(frame, multisense::Pixel{2, 0}, 1, 0.5));
}

static void colour() {
  // Luma 100, 150, 200 and 250 with Cb = 178 and Cr = 148 for the 2x2 block.
  ImageFrame frame;
  frame.aux_color_encoding = multisense::ColorImageEncoding::YCBCR420;
  frame.add_image(make_image<uint8_t>({100, 150, 200, 250}, Image::PixelFormat::MONO8, 2, 2,
                                      DataSource::AUX_LUMA_RAW));
  frame.add_image(make_image<uint8_t>({178, 148}, Image::PixelFormat::MONO16, 1, 1,
                                      DataSource::AUX_CHROMA_RAW));

  const auto bgr = multisense::create_bgr_image(frame, DataSource::AUX_RAW);
  CHECK(bgr.has_value());
  if (bgr) {
    using Bgr = std::array<uint8_t, 3>;
    CHECK(bgr->format == Image::PixelFormat::BGR8);
    CHECK(bgr->source == DataSource::AUX_RAW);
    CHECK(bgr->image_data_length == 12);
    CHECK((*bgr->at<Bgr>(0, 0) == Bgr{201, 68, 122}));
    CHECK((*bgr->at<Bgr>(1, 0) == Bgr{251, 118, 172}));
    CHECK((*bgr->at<Bgr>(0, 1) == Bgr{255, 168, 222}));
    CHECK((*bgr->at<Bgr>(1, 1) == Bgr{255, 218, 255}));
  }

  CHECK(!multisense::create_bgr_image(frame, DataSource::LEFT_MONO_RAW));
  frame.aux_color_encoding = multisense::ColorImageEncoding::NONE;
  CHECK(!multisense::create_bgr_image(frame, DataSource::AUX_RAW));
}

static std::string slurp(const std::filesystem::path &path) {
  std::ifstream in(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

// MONO16 PGMs are written big-endian.
static void files() {
  const auto dir = std::filesystem::temp_directory_path();
  const auto mono8 = dir / "libmultisense-probe-8.pgm";
  const auto mono16 = dir / "libmultisense-probe-16.pgm";

  CHECK(multisense::write_image(make_image<uint8_t>({7, 200}, Image::PixelFormat::MONO8, 2, 1,
                                                    DataSource::LEFT_MONO_RAW),
                                mono8));
  CHECK(slurp(mono8) == std::string("P5\n2 1\n255\n\x07\xc8", 13));

  CHECK(multisense::write_image(make_image<uint16_t>({0x0102, 0xa0b0},
                                                     Image::PixelFormat::MONO16, 2, 1,
                                                     DataSource::LEFT_MONO_RAW),
                                mono16));
  CHECK(slurp(mono16) == std::string("P5\n2 1\n65535\n\x01\x02\xa0\xb0", 17));

  CHECK(!multisense::write_image(make_image<uint8_t>({7, 200}, Image::PixelFormat::MONO8, 2, 1,
                                                     DataSource::LEFT_MONO_RAW),
                                 dir / "libmultisense-probe.png"));

  std::filesystem::remove(mono8);
  std::filesystem::remove(mono16);
}

// Offline checks: the sandbox and CI probe allow no sockets.
int main() {
  strings();
  types();
  channel();
  calibration();
  depth();
  pointcloud();
  colour();
  files();
  if (failures != 0) {
    std::fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  std::puts("libmultisense: all checks passed");
  return 0;
}
