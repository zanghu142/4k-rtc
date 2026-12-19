#ifndef RTC_CONSOLE_STEREO_DISPLAY_GEOMETRY_H_
#define RTC_CONSOLE_STEREO_DISPLAY_GEOMETRY_H_

#include <algorithm>
#include <cmath>

namespace rtc_console {

struct StereoDisplayRect {
  int x = 0;
  int y = 0;
  int width = 0;
  int height = 0;
};

inline StereoDisplayRect FitStereoDisplayRect(int area_x,
                                              int area_y,
                                              int area_width,
                                              int area_height,
                                              int source_width,
                                              int source_height) {
  StereoDisplayRect result;
  if (area_width <= 0 || area_height <= 0 || source_width <= 0 ||
      source_height <= 0) {
    return result;
  }

  const double scale = std::min(
      static_cast<double>(area_width) / source_width,
      static_cast<double>(area_height) / source_height);
  result.width = std::min(
      area_width, std::max(1, static_cast<int>(std::lround(source_width * scale))));
  result.height = std::min(
      area_height, std::max(1, static_cast<int>(std::lround(source_height * scale))));
  result.x = area_x + (area_width - result.width) / 2;
  result.y = area_y + (area_height - result.height) / 2;
  return result;
}

}  // namespace rtc_console

#endif  // RTC_CONSOLE_STEREO_DISPLAY_GEOMETRY_H_
