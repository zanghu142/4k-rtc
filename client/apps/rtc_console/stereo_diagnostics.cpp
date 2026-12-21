#include "stereo_diagnostics.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace rtc_console {
namespace {

struct Point {
  int x = 0, y = 0;
};

struct GrayImage {
  int width, height;
  std::vector<unsigned char> data;

  int at(int x, int y) const { return data[y * width + x]; }
};

// 每格只选一个二维梯度都足够强的角点，避免沿长直边滑动。
double CornerScore(const GrayImage& image, int x, int y) {
  double xx = 0, yy = 0, xy = 0;
  for (int j = y - 4; j <= y + 4; j += 2) {
    for (int i = x - 2; i <= x + 2; ++i) {
      const int dx = image.at(i + 1, j) - image.at(i - 1, j);
      const int dy = image.at(i, j + 2) - image.at(i, j - 2);
      xx += dx * dx;
      yy += dy * dy;
      xy += dx * dy;
    }
  }
  return (xx * yy - xy * xy) / (xx + yy + 1);
}

// 交错后的单眼水平采样间隔为两像素，竖向同样每两行取一点。
constexpr int kRadius = 4;
constexpr int kCount = (2 * kRadius + 1) * (2 * kRadius + 1);

struct Patch {
  int values[kCount];
  int sum = 0;
  double variance = 0;

  Patch(const GrayImage& image, Point p) {
    int n = 0, squares = 0;
    for (int y = -kRadius; y <= kRadius; ++y) {
      for (int x = -kRadius; x <= kRadius; ++x) {
        const int v = image.at(p.x + x, p.y + y * 2);
        values[n++] = v;
        sum += v;
        squares += v * v;
      }
    }
    variance = squares - double(sum) * sum / kCount;
  }

  double Correlation(const GrayImage& image, int x, int y) const {
    int n = 0, total = 0, squares = 0, product = 0;
    for (int j = -kRadius; j <= kRadius; ++j) {
      for (int i = -kRadius; i <= kRadius; ++i) {
        const int v = image.at(x + i, y + 2 * j);
        total += v;
        squares += v * v;
        product += values[n++] * v;
      }
    }
    const double var = squares - double(total) * total / kCount;
    if (var < 25 * kCount) return -1;
    return (product - double(sum) * total / kCount) / std::sqrt(variance * var);
  }
};

bool Match(const GrayImage& from, const GrayImage& to, Point p, Point* match,
           double* subpixel_y) {
  const Patch patch(from, p);
  if (patch.variance < 25 * kCount) return false;
  const int dx = to.width / 4;
  const int dy = std::min(32, std::max(12, to.height / 48));
  const int x0 = std::max(kRadius, p.x - dx);
  const int x1 = std::min(to.width - kRadius - 1, p.x + dx);
  const int y0 = std::max(2 * kRadius, p.y - dy);
  const int y1 = std::min(to.height - 2 * kRadius - 1, p.y + dy);
  const int stride = x1 - x0 + 1;
  std::vector<float> scores(stride * (y1 - y0 + 1));
  double best = -1;
  for (int y = y0; y <= y1; ++y) {
    for (int x = x0; x <= x1; ++x) {
      const double score = patch.Correlation(to, x, y);
      scores[(y - y0) * stride + x - x0] = static_cast<float>(score);
      if (score > best) {
        best = score;
        *match = {x, y};
      }
    }
  }
  if (best < 0.88 || match->y == y0 || match->y == y1 ||
      match->x == x0 || match->x == x1) return false;

  // 重复纹理可能有多个几乎一样的峰，不能据此判断对齐。
  for (int y = y0; y <= y1; ++y) {
    for (int x = x0; x <= x1; ++x) {
      if (std::abs(x - match->x) <= 2 && std::abs(y - match->y) <= 4) continue;
      if (scores[(y - y0) * stride + x - x0] > best - 0.045) return false;
    }
  }
  if (subpixel_y) {
    const int peak = (match->y - y0) * stride + match->x - x0;
    const double above = scores[peak - stride], below = scores[peak + stride];
    const double curvature = 2 * best - above - below;
    if (curvature < 0.005) return false;
    *subpixel_y = 0.5 * (below - above) / curvature;
  }
  return true;
}

double Median(std::vector<double>& values) {
  std::sort(values.begin(), values.end());
  return (values[values.size() / 2] + values[(values.size() - 1) / 2]) / 2;
}

}  // 匿名命名空间

StereoMeasurement MeasureStereo(const std::vector<unsigned char>& rgba,
                                int width, int height) {
  StereoMeasurement result;
  if (width < 128 || height < 96 || width > 16384 || height > 16384 ||
      rgba.size() != static_cast<size_t>(width) * height * 4) return result;

  const int w = width / 2;
  GrayImage eyes[2] = {{w, height, {}}, {w, height, {}}};
  for (auto& eye : eyes) eye.data.resize(w * height);
  for (int y = 0; y < height; ++y) {
    const auto* row = rgba.data() + (height - y - 1) * width * 4;
    for (int x = 0; x < 2 * w; ++x) {
      const auto* p = row + x * 4;
      eyes[x % 2].data[y * w + x / 2] =
          static_cast<unsigned char>((77 * p[0] + 150 * p[1] + 29 * p[2]) >> 8);
    }
  }

  std::vector<double> dx, dy, abs_dy;
  const int kCols = width >= 1600 ? 20 : 10;
  const int kRows = height >= 900 ? 12 : 6;
  for (int row = 0; row < kRows; ++row) {
    for (int col = 0; col < kCols; ++col) {
      Point left;
      double strongest = 1000;
      const int x0 = 6 + (w - 12) * col / kCols;
      const int x1 = 6 + (w - 12) * (col + 1) / kCols;
      const int y0 = 10 + (height - 20) * row / kRows;
      const int y1 = 10 + (height - 20) * (row + 1) / kRows;
      for (int y = y0; y < y1; y += 4) {
        for (int x = x0; x < x1; x += 2) {
          const double score = CornerScore(eyes[0], x, y);
          if (score > strongest) {
            strongest = score;
            left = {x, y};
          }
        }
      }
      if (!left.x) continue;
      Point right, back;
      double offset = 0;
      if (!Match(eyes[0], eyes[1], left, &right, &offset) ||
          !Match(eyes[1], eyes[0], right, &back, nullptr) ||
          std::abs(back.x - left.x) > 1 || std::abs(back.y - left.y) > 1) continue;
      dx.push_back(2 * (left.x - right.x));
      dy.push_back(left.y - right.y - offset);
      abs_dy.push_back(std::abs(dy.back()));
    }
  }
  result.matches = static_cast<int>(dy.size());
  if (result.reliable()) {
    result.median_dx = Median(dx);
    result.median_dy = Median(dy);
    std::sort(abs_dy.begin(), abs_dy.end());
    result.p90_abs_dy = abs_dy[(9 * abs_dy.size() - 1) / 10];
  }
  return result;
}

}  // 命名空间 rtc_console
