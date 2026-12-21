#include "stereo_diagnostics.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <random>

namespace {

void Check(bool ok, const char* message) {
  if (!ok) {
    std::cerr << "FAILED: " << message << std::endl;
    std::exit(1);
  }
}

constexpr int kWidth = 640, kHeight = 360;

rtc_console::StereoMeasurement Run(int dx, int dy, bool repeated = false) {
  std::mt19937 rng(100);
  const int w = kWidth / 2;
  std::vector<unsigned char> scene(w * kHeight);
  for (auto& v : scene) v = static_cast<unsigned char>(rng() % 200 + 20);
  std::vector<unsigned char> rgba(kWidth * kHeight * 4);
  for (int y = 0; y < kHeight; ++y) {
    for (int x = 0; x < kWidth; ++x) {
      const int eye = x % 2;
      int u = (x / 2 + eye * dx + w) % w;
      int v = (y + eye * dy + kHeight) % kHeight;
      if (repeated) u %= 16;
      const int value = scene[v * w + u] + eye * (10 + rng() % 6);
      auto* p = rgba.data() + ((kHeight - 1 - y) * kWidth + x) * 4;
      p[0] = p[1] = p[2] = static_cast<unsigned char>(value);
      p[3] = 255;
    }
  }
  return rtc_console::MeasureStereo(rgba, kWidth, kHeight);
}

void CheckShift(int dx, int dy) {
  const auto m = Run(dx, dy);
  std::cout << "matches=" << m.matches << " dx=" << m.median_dx
            << " dy=" << m.median_dy << " p90=" << m.p90_abs_dy << std::endl;
  Check(m.reliable(), "insufficient matches");
  Check(m.median_dx == dx * 2, "horizontal display pixels");
  Check(std::abs(m.median_dy - dy) < 0.1, "signed vertical pixels");
  Check(std::abs(m.p90_abs_dy - std::abs(dy)) < 0.2, "absolute p90");
}

}  // 匿名命名空间

int main() {
  CheckShift(0, 0);
  CheckShift(42, -3);
  CheckShift(-18, 5);
  CheckShift(55, 0);
  Check(!Run(8, 3, true).reliable(), "repeated pattern");
  std::vector<unsigned char> flat(kWidth * kHeight * 4, 144);
  Check(!rtc_console::MeasureStereo(flat, kWidth, kHeight).reliable(), "flat");
  flat.pop_back();
  Check(!rtc_console::MeasureStereo(flat, kWidth, kHeight).reliable(), "truncated");
  Check(!rtc_console::MeasureStereo({}, -1, 0).reliable(), "invalid size");
  return 0;
}
