#pragma once

#include <vector>

namespace rtc_console {

struct StereoMeasurement {
  int matches = 0;
  bool reliable() const { return matches >= 8; }
  // 屏幕像素，左减右，向右、向下为正。
  double median_dx = 0;
  double median_dy = 0;
  double p90_abs_dy = 0;
};

// 输入为 OpenGL 自底向上读取的 RGBA 交错帧，偶数列来自左眼。
StereoMeasurement MeasureStereo(const std::vector<unsigned char>& rgba,
                                int width, int height);

}  // 命名空间 rtc_console
