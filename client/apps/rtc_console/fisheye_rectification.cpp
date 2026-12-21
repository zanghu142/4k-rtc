#include "fisheye_rectification.h"

#include <yaml-cpp/yaml.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <stdexcept>

namespace rtc_console {
namespace {

template <size_t N>
std::array<double, N> Matrix(const YAML::Node& root, const char* name,
                             int rows, int cols) {
  const auto node = root[name];
  const auto data = node["data"];
  if (node["rows"].as<int>() != rows || node["cols"].as<int>() != cols ||
      !data.IsSequence() || data.size() != N) {
    throw std::runtime_error(std::string("invalid matrix: ") + name);
  }
  std::array<double, N> values;
  for (size_t i = 0; i < N; ++i) {
    values[i] = data[i].as<double>();
    if (!std::isfinite(values[i])) {
      throw std::runtime_error(std::string("non-finite matrix: ") + name);
    }
  }
  return values;
}

double Distort(double angle, const std::array<double, 4>& d) {
  const double t = angle * angle;
  return angle * (1 + t * (d[0] + t * (d[1] + t * (d[2] + t * d[3]))));
}

void Require(bool valid, const char* message) {
  if (!valid) {
    throw std::runtime_error(message);
  }
}

}  // 匿名命名空间

ImagePoint FisheyeEye::ToSource(ImagePoint ray) const {
  const auto& r = rotation;
  // 逆向采样使用 R 的转置。平移只影响视差，不参与图像去畸变。
  const double x = r[0] * ray.x + r[3] * ray.y + r[6];
  const double y = r[1] * ray.x + r[4] * ray.y + r[7];
  const double z = r[2] * ray.x + r[5] * ray.y + r[8];
  if (z <= 0) {
    return {-1, -1};
  }
  const double radius = std::sqrt(x * x + y * y);
  const double scale = radius > 1e-12
      ? Distort(std::atan2(radius, z), distortion) / radius : 1.0 / z;
  return {intrinsics[2] + intrinsics[0] * x * scale,
          intrinsics[3] + intrinsics[1] * y * scale};
}

ImagePoint FisheyeEye::ToRectified(ImagePoint source) const {
  const double x = (source.x - intrinsics[2]) / intrinsics[0];
  const double y = (source.y - intrinsics[3]) / intrinsics[1];
  const double radius = std::sqrt(x * x + y * y);
  double angle = radius;
  const auto& d = distortion;
  for (int i = 0; i < 12; ++i) {
    const double t = angle * angle;
    const double derivative = 1 + t * (3 * d[0] + t * (5 * d[1] +
                              t * (7 * d[2] + t * 9 * d[3])));
    Require(derivative > 1e-8, "non-invertible fisheye model");
    const double delta = (Distort(angle, d) - radius) / derivative;
    angle -= delta;
    if (std::abs(delta) < 1e-12) {
      break;
    }
  }
  Require(angle >= 0 && angle < 1.57079632679 &&
          std::abs(Distort(angle, d) - radius) < 1e-8,
          "invalid fisheye angle");
  const double scale = radius > 1e-12 ? std::tan(angle) / radius : 1;
  const auto& r = rotation;
  const double z = r[6] * x * scale + r[7] * y * scale + r[8];
  Require(z > 1e-6, "rectified point behind camera");
  return {((r[0] * x + r[1] * y) * scale + r[2]) / z,
          ((r[3] * x + r[4] * y) * scale + r[5]) / z};
}

bool FisheyeRectification::Load(const std::string& path, std::string* error) {
  view_ = {};
  try {
    std::ifstream file(path);
    Require(file.good(), "fisheye calibration file missing");
    // OpenCV 的 %YAML:1.0 头不属于标准 YAML 指令。
    if (file.peek() == '%') {
      std::string header;
      std::getline(file, header);
      Require(header.find("%YAML:1.0") == 0, "unsupported YAML version");
    }
    const auto root = YAML::Load(file);
    Require(root["camera_model"].as<std::string>() == "opencv_fisheye_4",
            "expected opencv_fisheye_4");
    const int w = root["image_width"].as<int>();
    const int h = root["image_height"].as<int>();
    Require(w >= 16 && h >= 16 && w <= 16384 && h <= 16384,
            "invalid calibration dimensions");

    double left = -1e9, right = 1e9, top = -1e9, bottom = 1e9;
    for (int i = 0; i < 2; ++i) {
      auto& eye = eyes_[i];
      const auto k = Matrix<9>(root, i ? "right_camera_matrix" :
                                        "left_camera_matrix", 3, 3);
      Require(k[0] > 0 && k[4] > 0 && k[1] == 0 && k[8] == 1,
              "invalid camera intrinsics");
      eye.intrinsics = {{k[0] / w, k[4] / h, (k[2] + 0.5) / w, (k[5] + 0.5) / h}};
      eye.distortion = Matrix<4>(root, i ? "right_dist_coeffs" :
                                           "left_dist_coeffs", 4, 1);
      eye.rotation = Matrix<9>(root, i ? "R2" : "R1", 3, 3);
      const auto& r = eye.rotation;
      for (int j = 0; j < 3; ++j) {
        for (int k = 0; k < 3; ++k) {
          double dot = 0;
          for (int n = 0; n < 3; ++n) {
            dot += r[3 * j + n] * r[3 * k + n];
          }
          Require(std::abs(dot - (j == k ? 1 : 0)) < 1e-5,
                  "invalid rectification rotation");
        }
      }

      // 以原始像素中心为有效边界，取双眼四条边向内的极值。
      // 在共同单位焦平面上求交，不受原 P1/P2 输出画布截断。
      for (int j = 0; j <= w; ++j) {
        const double x = (0.5 + (w - 1.0) * j / w) / w;
        top = std::max(top, eye.ToRectified({x, 0.5 / h}).y);
        bottom = std::min(bottom, eye.ToRectified({x, 1 - 0.5 / h}).y);
      }
      for (int j = 0; j <= h; ++j) {
        const double y = (0.5 + (h - 1.0) * j / h) / h;
        left = std::max(left, eye.ToRectified({0.5 / w, y}).x);
        right = std::min(right, eye.ToRectified({1 - 0.5 / w, y}).x);
      }
    }
    // 校正后相对旋转应为单位阵，基线只能沿水平方向。
    const auto rotation = Matrix<9>(root, "R", 3, 3);
    const auto translation = Matrix<3>(root, "T", 3, 1);
    const auto& r2 = eyes_[1].rotation;
    for (int row = 0; row < 3; ++row) {
      double offset = 0;
      for (int col = 0; col < 3; ++col) {
        double value = 0;
        for (int n = 0; n < 3; ++n) {
          value += r2[row * 3 + n] * rotation[n * 3 + col];
        }
        Require(std::abs(value - eyes_[0].rotation[row * 3 + col]) < 1e-5,
                "stereo rotation mismatch");
        offset += r2[row * 3 + col] * translation[col];
      }
      Require(row == 0 ? std::abs(offset) > 1e-6 : std::abs(offset) < 1e-4,
              "expected horizontal stereo baseline");
    }
    Require(left < 0 && right > 0 && top < 0 && bottom > 0,
            "no common stereo field of view");
    RectifiedView common{left, top, right - left, bottom - top};
    Measure(&common);
    view_ = common;
    return true;
  } catch (const std::exception& ex) {
    if (error) {
      *error = ex.what();
    }
    return false;
  }
}

StereoAlignment StereoAlignment::FromPixels(const RectifiedView& view,
                                            double center_px, double rise_px,
                                            double disparity_px) {
  constexpr double kPanelWidth = 2236.0;
  constexpr double kPanelHeight = 1204.0;
  const double y_unit = view.height / kPanelHeight;
  // rise_px 表示屏幕左右边缘之间的垂直像素差。
  const double slope = rise_px * y_unit / view.width;
  return {center_px * y_unit - slope * (view.left + view.width * 0.5),
          slope, disparity_px * view.width / kPanelWidth};
}

ImagePoint RectifiedView::SampleRay(ImagePoint ray, int eye) const {
  const double sign = eye == 0 ? 0.5 : -0.5;
  ray.x += sign * alignment.disparity;
  ray.y += sign * (alignment.center + alignment.rise * ray.x);
  return ray;
}

ImagePoint RectifiedView::DisplayRay(ImagePoint ray, int eye) const {
  const double sign = eye == 0 ? 0.5 : -0.5;
  ray.y -= sign * (alignment.center + alignment.rise * ray.x);
  ray.x -= sign * alignment.disparity;
  return ray;
}

RectifiedView FisheyeRectification::Fill(double aspect,
                                        StereoAlignment alignment) const {
  if (!valid() || !(aspect > 0) || !std::isfinite(aspect)) {
    return view_;
  }
  // 在两个眼位的反投影都落在公共视场内的前提下，二分求最大等比矩形。
  const double available_width = view_.width - std::abs(alignment.disparity);
  if (!(available_width > 0)) return Fill(aspect);
  const double center_x = view_.left + view_.width * 0.5;
  const double center_y = view_.top + view_.height * 0.5;
  const double available_half_height = std::min(
      center_y - view_.top, view_.top + view_.height - center_y);
  double low = 0;
  double high = std::min(view_.height, available_width / aspect);
  for (int i = 0; i < 64; ++i) {
    const double candidate_height = (low + high) * 0.5;
    const double candidate_width = candidate_height * aspect;
    const double left = center_x - candidate_width * 0.5;
    const double right = center_x + candidate_width * 0.5;
    double max_vertical_shift = 0;
    for (int eye = 0; eye < 2; ++eye) {
      for (double x : {left, right}) {
        const double sample_x = x + (eye == 0 ? 0.5 : -0.5) *
                                      alignment.disparity;
        max_vertical_shift = std::max(
            max_vertical_shift,
            std::abs(alignment.center + alignment.rise * sample_x));
      }
    }
    if (candidate_height * 0.5 + max_vertical_shift <=
        available_half_height) {
      low = candidate_height;
    } else {
      high = candidate_height;
    }
  }
  if (!(low > 0)) return Fill(aspect);
  RectifiedView result = view_;
  result.alignment = alignment;
  result.height = low;
  result.width = low * aspect;
  result.left = center_x - result.width * 0.5;
  result.top = center_y - result.height * 0.5;
  Measure(&result);
  return result;
}

void FisheyeRectification::Measure(RectifiedView* view) const {
  // 将裁切框的四条边反投影回归一化原图，用多边形面积统计保留比例。
  constexpr int steps = 2048;
  const double x = view->left, y = view->top;
  const double w = view->width, h = view->height;
  const ImagePoint corners[] = {
      {x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}, {x, y}};
  for (int i = 0; i < 2; ++i) {
    double twice_area = 0;
    auto prev = eyes_[i].ToSource(view->SampleRay(corners[0], i));
    for (int edge = 0; edge < 4; ++edge) {
      const auto& a = corners[edge];
      const auto& b = corners[edge + 1];
      for (int j = 1; j <= steps; ++j) {
        const double t = static_cast<double>(j) / steps;
        const auto p = eyes_[i].ToSource(view->SampleRay(
            {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t}, i));
        Require(p.x >= 0 && p.x <= 1 && p.y >= 0 && p.y <= 1,
                "rectification outside image");
        twice_area += prev.x * p.y - prev.y * p.x;
        prev = p;
      }
    }
    view->loss[i] = 100 * (1 - std::abs(twice_area) * 0.5);
  }
}

}  // 命名空间 rtc_console
