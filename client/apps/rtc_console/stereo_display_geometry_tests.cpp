#include "stereo_display_geometry.h"

#include <cstdlib>
#include <iostream>

namespace {

void Expect(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAILED: " << message << std::endl;
    std::exit(1);
  }
}

}  // namespace

int main() {
  const rtc_console::StereoDisplayRect rect =
      rtc_console::FitStereoDisplayRect(0, 0, 2236, 1204, 1920, 1080);
  Expect(rect.width == 2140 && rect.height == 1204,
         "fit 16:9 video inside 2236x1204 display");
  Expect(rect.x == 48 && rect.y == 0,
         "center the uncropped video with side bars");

  const rtc_console::StereoDisplayRect offset =
      rtc_console::FitStereoDisplayRect(32, 18, 1118, 1180, 3840, 2160);
  Expect(offset.width == 1118 && offset.height == 629,
         "fit 16:9 video inside a tall preview panel");
  Expect(offset.x == 32 && offset.y == 293,
         "center the full video inside the requested area");

  const rtc_console::StereoDisplayRect invalid =
      rtc_console::FitStereoDisplayRect(0, 0, 0, 1204, 3840, 2160);
  Expect(invalid.width == 0 && invalid.height == 0,
         "reject an empty display area");
  return 0;
}
