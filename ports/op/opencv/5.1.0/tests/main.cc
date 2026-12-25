// Runs one or more functions of each library on synthetic images.

#include <opencv2/core/ocl.hpp>
#include <opencv2/opencv.hpp>

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#define CHECK(condition)                                                       \
  do {                                                                         \
    if (!(condition)) {                                                        \
      std::fprintf(stderr, "line %d: check failed: %s\n", __LINE__,            \
                   #condition);                                                \
      return false;                                                            \
    }                                                                          \
  } while (0)

namespace {

double max_diff(const cv::Mat &a, const cv::Mat &b) {
  return cv::norm(a, b, cv::NORM_INF);
}

// Smooth random texture, which features can be found and tracked in.
cv::Mat texture(cv::Size size) {
  cv::Mat noise(size, CV_8UC1), image;
  cv::RNG rng(42);
  rng.fill(noise, cv::RNG::UNIFORM, 0, 256);
  cv::GaussianBlur(noise, image, cv::Size(0, 0), 2);
  cv::normalize(image, image, 0, 255, cv::NORM_MINMAX);
  return image;
}

bool test_core() {
  // LAPACK solves these.
  cv::RNG rng(1);
  cv::Mat a(150, 150, CV_64F), b(150, 3, CV_64F), x, w, u, vt;
  rng.fill(a, cv::RNG::UNIFORM, -1, 1);
  rng.fill(b, cv::RNG::UNIFORM, -1, 1);
  CHECK(cv::solve(a, b, x, cv::DECOMP_LU));
  CHECK(max_diff(a * x, b) < 1e-8);
  cv::SVD::compute(a, w, u, vt);
  CHECK(max_diff(u * cv::Mat::diag(w) * vt, a) < 1e-8);

  // Each depth goes through the vector code picked for this processor.
  for (int depth : {CV_8U, CV_16S, CV_32F}) {
    cv::Mat m(37, 101, depth), t, back;
    rng.fill(m, cv::RNG::UNIFORM, 0, 100);
    double sum = 0, low, high;
    cv::Mat d;
    m.convertTo(d, CV_64F);
    for (int i = 0; i < d.rows; i++)
      for (int j = 0; j < d.cols; j++)
        sum += d.at<double>(i, j);
    CHECK(std::fabs(cv::sum(m)[0] - sum) < 1e-2);
    CHECK(std::fabs(cv::mean(m)[0] - sum / double(m.total())) < 1e-6);
    cv::transpose(m, t);
    cv::transpose(t, back);
    CHECK(max_diff(m, back) == 0);
    cv::minMaxLoc(m, &low, &high);
    CHECK(low >= 0 && high <= 100 && low < high);
  }

  std::vector<int> squares(1000);
  cv::parallel_for_(cv::Range(0, 1000), [&](const cv::Range &r) {
    for (int i = r.start; i < r.end; i++)
      squares[size_t(i)] = i * i;
  });
  CHECK(squares[999] == 998001);

  // A gzip-compressed file goes through zlib.
  cv::FileStorage out("m.yml.gz", cv::FileStorage::WRITE);
  CHECK(out.isOpened());
  out << "a" << a;
  out.release();
  cv::Mat read;
  cv::FileStorage("m.yml.gz", cv::FileStorage::READ)["a"] >> read;
  std::remove("m.yml.gz");
  CHECK(max_diff(read, a) == 0);
  return true;
}

// Where OpenCL finds a device, its kernels agree with the C++ code.
bool test_opencl() {
  if (!cv::ocl::haveOpenCL() || !cv::ocl::useOpenCL())
    return true;
  cv::Mat image = texture(cv::Size(320, 240)), expected;
  cv::UMat input, output;
  image.copyTo(input);
  cv::ocl::setUseOpenCL(false);
  cv::GaussianBlur(image, expected, cv::Size(5, 5), 1.5);
  cv::ocl::setUseOpenCL(true);
  cv::GaussianBlur(input, output, cv::Size(5, 5), 1.5);
  CHECK(max_diff(output.getMat(cv::ACCESS_READ), expected) <= 1);
  return true;
}

bool test_flann() {
  cv::Mat points(500, 8, CV_32F), indices, distances;
  cv::RNG(3).fill(points, cv::RNG::UNIFORM, 0, 1);
  cv::flann::Index index(points, cv::flann::KDTreeIndexParams(4));
  index.knnSearch(points.rowRange(100, 110), indices, distances, 2);
  for (int i = 0; i < 10; i++)
    CHECK(indices.at<int>(i, 0) == 100 + i && distances.at<float>(i, 0) == 0);
  return true;
}

bool test_geometry() {
  const cv::Matx33d h(1.1, 0.05, 20, -0.04, 0.95, 10, 1e-4, -5e-5, 1);
  std::vector<cv::Point2f> from, to;
  cv::RNG rng(5);
  for (int i = 0; i < 100; i++)
    from.emplace_back(rng.uniform(0.f, 640.f), rng.uniform(0.f, 480.f));
  cv::perspectiveTransform(from, to, h);
  for (int i = 0; i < 100; i += 5) // outliers
    to[size_t(i)] += cv::Point2f(50, -70);
  cv::Mat mask, found = cv::findHomography(from, to, cv::USAC_MAGSAC, 1, mask);
  CHECK(!found.empty() && max_diff(found, cv::Mat(h)) < 0.05);
  CHECK(cv::countNonZero(mask) == 80);

  const std::vector<cv::Point2f> square = {{0, 0}, {4, 0}, {4, 4}, {0, 4}};
  const std::vector<cv::Point2f> moved = {{2, 2}, {6, 2}, {6, 6}, {2, 6}};
  std::vector<cv::Point2f> common;
  CHECK(cv::contourArea(square) == 16);
  CHECK(std::fabs(cv::intersectConvexConvex(square, moved, common) - 4) < 1e-5);
  return true;
}

bool test_imgproc() {
  cv::Mat bgr(120, 160, CV_8UC3), hsv, back, edges;
  for (int i = 0; i < bgr.rows; i++)
    for (int j = 0; j < bgr.cols; j++)
      bgr.at<cv::Vec3b>(i, j) = cv::Vec3b(uchar(i), uchar(j), uchar(i + j));
  cv::cvtColor(bgr, hsv, cv::COLOR_BGR2HSV_FULL);
  cv::cvtColor(hsv, back, cv::COLOR_HSV2BGR_FULL);
  CHECK(max_diff(bgr, back) <= 6);

  // Turning twice by 90 degrees is turning by 180.
  cv::Mat once, twice, half;
  const cv::Mat turn =
      cv::getRotationMatrix2D(cv::Point2f(79.5f, 59.5f), 180, 1);
  cv::warpAffine(bgr, half, turn, bgr.size(), cv::INTER_NEAREST);
  cv::rotate(bgr, once, cv::ROTATE_90_CLOCKWISE);
  cv::rotate(once, twice, cv::ROTATE_90_CLOCKWISE);
  CHECK(max_diff(half, twice) == 0);

  cv::Mat shapes = cv::Mat::zeros(200, 200, CV_8UC1);
  cv::rectangle(shapes, cv::Rect(20, 30, 50, 40), 255, cv::FILLED);
  cv::circle(shapes, cv::Point(140, 140), 30, 255, cv::FILLED);
  std::vector<std::vector<cv::Point>> contours;
  cv::findContours(shapes, contours, cv::RETR_EXTERNAL,
                   cv::CHAIN_APPROX_SIMPLE);
  CHECK(contours.size() == 2);
  CHECK(cv::boundingRect(contours[1]) == cv::Rect(20, 30, 50, 40));
  cv::Canny(shapes, edges, 50, 150);
  CHECK(edges.at<uchar>(100, 100) == 0 && cv::countNonZero(edges) > 200);

  // Text comes from the built-in font.
  cv::Mat text = cv::Mat::zeros(60, 300, CV_8UC1);
  cv::FontFace font;
  const cv::Point end =
      cv::putText(text, "Cabin", cv::Point(10, 40), 255, font, 32);
  const cv::Rect box = cv::boundingRect(text);
  CHECK(end.x > 60 && end.x < 200);
  CHECK(box.height > 18 && box.height < 32 && box.width > 50);
  return true;
}

bool test_imgcodecs() {
  cv::Mat image;
  cv::merge(std::vector<cv::Mat>{texture(cv::Size(97, 65)),
                                 cv::Mat(65, 97, CV_8UC1, 90),
                                 cv::Mat(65, 97, CV_8UC1, 200)},
            image);
  std::vector<uchar> file;
  for (const char *extension :
       {".png", ".bmp", ".tiff", ".jp2", ".ppm", ".ras"}) {
    CHECK(cv::imencode(extension, image, file));
    CHECK(max_diff(cv::imdecode(file, cv::IMREAD_COLOR), image) == 0);
  }
  CHECK(cv::imencode(".webp", image, file, {cv::IMWRITE_WEBP_QUALITY, 101}));
  CHECK(max_diff(cv::imdecode(file, cv::IMREAD_COLOR), image) == 0);
  CHECK(cv::imencode(".jpg", image, file, {cv::IMWRITE_JPEG_QUALITY, 98}));
  CHECK(cv::norm(cv::imdecode(file, cv::IMREAD_COLOR), image, cv::NORM_L1) /
            double(image.total()) <
        12);
  CHECK(cv::imencode(".gif", image, file));
  CHECK(cv::imdecode(file, cv::IMREAD_COLOR).size() == image.size());

  cv::Mat real;
  image.convertTo(real, CV_32F, 1 / 255.0);
  CHECK(cv::imencode(".pfm", real, file));
  CHECK(max_diff(cv::imdecode(file, cv::IMREAD_UNCHANGED), real) == 0);
  CHECK(cv::imencode(".hdr", real, file));
  CHECK(max_diff(cv::imdecode(file, cv::IMREAD_UNCHANGED), real) < 0.01);
  return true;
}

bool test_features() {
  const cv::Mat scene = texture(cv::Size(400, 300));
  const cv::Mat part = scene(cv::Rect(60, 40, 300, 220));
  const std::vector<cv::Ptr<cv::Feature2D>> detectors = {cv::SIFT::create(300),
                                                         cv::ORB::create(300)};
  for (const cv::Ptr<cv::Feature2D> &detector : detectors) {
    std::vector<cv::KeyPoint> a, b;
    cv::Mat da, db;
    detector->detectAndCompute(scene, cv::noArray(), a, da);
    detector->detectAndCompute(part, cv::noArray(), b, db);
    std::vector<cv::DMatch> matches;
    cv::BFMatcher(detector->defaultNorm(), true).match(db, da, matches);
    int good = 0;
    for (const cv::DMatch &m : matches)
      good += cv::norm(a[size_t(m.trainIdx)].pt - b[size_t(m.queryIdx)].pt -
                       cv::Point2f(60, 40)) < 2;
    CHECK(good > 50 && good > int(matches.size()) / 2);
  }
  return true;
}

bool test_stereo() {
  const cv::Mat scene = texture(cv::Size(360, 200));
  cv::Mat disparity;
  cv::StereoBM::create(32, 15)->compute(scene(cv::Rect(0, 0, 340, 200)),
                                        scene(cv::Rect(12, 0, 340, 200)),
                                        disparity);
  const cv::Mat inner = disparity(cv::Rect(60, 20, 240, 160));
  cv::Mat right = cv::abs(inner - 12 * 16) <= 8;
  CHECK(cv::countNonZero(right) > int(inner.total()) * 9 / 10);
  return true;
}

bool test_video() {
  const cv::Mat scene = texture(cv::Size(360, 280));
  const cv::Mat first = scene(cv::Rect(0, 0, 340, 260));
  const cv::Mat second = scene(cv::Rect(5, 3, 340, 260));
  std::vector<cv::Point2f> before, after;
  std::vector<uchar> status;
  cv::goodFeaturesToTrack(first(cv::Rect(40, 40, 240, 180)), before, 50, 0.01,
                          10);
  CHECK(before.size() > 20);
  for (cv::Point2f &p : before)
    p += cv::Point2f(40, 40);
  cv::calcOpticalFlowPyrLK(first, second, before, after, status, cv::noArray());
  for (size_t i = 0; i < before.size(); i++)
    CHECK(status[i] &&
          cv::norm(after[i] - before[i] + cv::Point2f(5, 3)) < 0.2);
  return true;
}

bool test_photo() {
  cv::Mat clean(100, 100, CV_8UC1, 120), noise(100, 100, CV_8SC1), noisy, fixed;
  cv::rectangle(clean, cv::Rect(30, 30, 40, 40), 200, cv::FILLED);
  cv::RNG(7).fill(noise, cv::RNG::NORMAL, 0, 10);
  cv::add(clean, noise, noisy, cv::noArray(), CV_8U);
  cv::fastNlMeansDenoising(noisy, fixed, 15);
  CHECK(cv::norm(fixed, clean) < cv::norm(noisy, clean) / 2);

  cv::Mat mask = cv::Mat::zeros(100, 100, CV_8UC1), hole = clean.clone();
  cv::rectangle(mask, cv::Rect(45, 45, 5, 5), 255, cv::FILLED);
  hole.setTo(0, mask);
  cv::inpaint(hole, mask, fixed, 3, cv::INPAINT_TELEA);
  CHECK(max_diff(fixed, clean) <= 4);
  return true;
}

bool test_objdetect() {
  const std::string text = "https://cabinpkg.com/";
  cv::Mat code, image;
  cv::QRCodeEncoder::create()->encode(text, code);
  cv::resize(code, image, cv::Size(), 8, 8, cv::INTER_NEAREST);
  cv::copyMakeBorder(image, image, 40, 40, 40, 40, cv::BORDER_CONSTANT, 255);
  CHECK(cv::QRCodeDetector().detectAndDecode(image) == text);

  const cv::aruco::Dictionary dictionary =
      cv::aruco::getPredefinedDictionary(cv::aruco::DICT_4X4_50);
  std::vector<std::vector<cv::Point2f>> corners;
  std::vector<int> ids;
  cv::aruco::generateImageMarker(dictionary, 17, 120, image);
  cv::copyMakeBorder(image, image, 40, 40, 40, 40, cv::BORDER_CONSTANT, 255);
  cv::aruco::ArucoDetector(dictionary).detectMarkers(image, corners, ids);
  CHECK(ids == std::vector<int>{17});
  CHECK(cv::norm(corners[0][0] - cv::Point2f(40, 40)) < 2);
  return true;
}

bool test_calib() {
  const cv::Matx33d camera(800, 0, 320, 0, 780, 240, 0, 0, 1);
  std::vector<cv::Point3f> board;
  for (int i = 0; i < 6; i++)
    for (int j = 0; j < 8; j++)
      board.emplace_back(float(j), float(i), 0.f);
  std::vector<std::vector<cv::Point3f>> objects;
  std::vector<std::vector<cv::Point2f>> images;
  for (int view = 0; view < 6; view++) {
    const cv::Vec3d rotation(0.1 * view - 0.2, 0.3 - 0.12 * view, 0.05 * view);
    std::vector<cv::Point2f> points;
    cv::projectPoints(board, rotation, cv::Vec3d(-3.5, -2.5, 15 + view), camera,
                      cv::noArray(), points);
    objects.push_back(board);
    images.push_back(points);
  }
  cv::Mat found, distortion, rotation, translation;
  std::vector<cv::Mat> rotations, translations;
  const double error =
      cv::calibrateCamera(objects, images, cv::Size(640, 480), found,
                          distortion, rotations, translations);
  CHECK(error < 0.01 && max_diff(found, cv::Mat(camera)) < 1);
  CHECK(cv::solvePnP(objects[2], images[2], camera, cv::noArray(), rotation,
                     translation));
  CHECK(cv::norm(translation, cv::Mat(cv::Vec3d(-3.5, -2.5, 17))) < 1e-2);
  return true;
}

bool test_stitching() {
  cv::Mat scene, panorama;
  cv::cvtColor(texture(cv::Size(700, 300)), scene, cv::COLOR_GRAY2BGR);
  const std::vector<cv::Mat> parts = {scene(cv::Rect(0, 0, 400, 300)),
                                      scene(cv::Rect(300, 0, 400, 300))};
  const cv::Ptr<cv::Stitcher> stitcher =
      cv::Stitcher::create(cv::Stitcher::SCANS);
  CHECK(stitcher->stitch(parts, panorama) == cv::Stitcher::OK);
  CHECK(std::abs(panorama.cols - 700) < 10 &&
        std::abs(panorama.rows - 300) < 10);
  return true;
}

} // namespace

int main() {
  const bool ok = test_core() & test_opencl() & test_flann() & test_geometry() &
                  test_imgproc() & test_imgcodecs() & test_features() &
                  test_stereo() & test_video() & test_photo() &
                  test_objdetect() & test_calib() & test_stitching();
  return ok ? 0 : 1;
}
