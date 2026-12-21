#include "fisheye_rectification.h"

#include <cmath>
#include <cstdlib>
#include <iostream>

namespace {

void Check(bool ok, const std::string& message) {
  if (!ok) {
    std::cerr << "FAILED: " << message << std::endl;
    std::exit(1);
  }
}

void CheckView(const rtc_console::FisheyeRectification& calibration,
               const rtc_console::RectifiedView& view) {
  std::cout << "view " << view.left << " " << view.top << " "
            << view.width << " x " << view.height << " lost L "
            << view.loss[0] << " R " << view.loss[1] << " avg "
            << view.average_loss() << std::endl;
  for (int i = 0; i < 2; ++i) {
    const auto& eye = calibration.eye(i);
    for (int y = 0; y <= 120; ++y) {
      for (int x = 0; x <= 240; ++x) {
        const rtc_console::ImagePoint p{view.left + x * view.width / 240,
                                        view.top + y * view.height / 120};
        const auto sample = view.SampleRay(p, i);
        const auto source = eye.ToSource(sample);
        Check(source.x > 0 && source.x < 1 && source.y > 0 && source.y < 1,
              "out of bounds");
        const auto back = eye.ToRectified(source);
        Check(std::abs(back.x - sample.x) < 1e-8 &&
                  std::abs(back.y - sample.y) < 1e-8,
              "round trip");
        const auto displayed = view.DisplayRay(sample, i);
        Check(std::abs(displayed.x - p.x) < 1e-12 &&
                  std::abs(displayed.y - p.y) < 1e-12,
              "alignment round trip");
      }
    }
  }
}

}  // 匿名命名空间

int main() {
  rtc_console::FisheyeRectification calibration;
  std::string error;
  if (!calibration.Load("config/stereo_fisheye_extrinsics.yml", &error)) {
    Check(false, error);
  }
  const auto& view = calibration.view();
  CheckView(calibration, view);
  const auto full = calibration.Fill(16.0 / 9);
  CheckView(calibration, full);
  Check(std::abs(full.width / full.height - 16.0 / 9) < 1e-8 &&
        full.average_loss() > view.average_loss(), "fullscreen crop");
  // 与 OpenCV 逐像素统计的原图覆盖率比较，允许边界离散化误差。
  Check(std::abs(view.loss[0] - 19.32) < 0.01 &&
        std::abs(view.loss[1] - 19.57) < 0.01 &&
        std::abs(full.average_loss() - 27.09) < 0.01, "source area");
  Check(std::abs(view.width - 2.873166) < 1e-5 &&
        std::abs(view.height - 1.277611) < 1e-5, "common field of view");
  const double panel_aspect = 2236.0 / 1204.0;
  const auto panel = calibration.Fill(panel_aspect);
  const auto alignment = rtc_console::StereoAlignment::FromPixels(
      panel, 0.56, 4.26, 80);
  const auto aligned = calibration.Fill(panel_aspect, alignment);
  Check(aligned.alignment.disparity > 0 && aligned.width < panel.width &&
            aligned.height < panel.height,
        "reserve room for panel alignment");
  Check(std::abs(alignment.disparity - 80.0 * panel.width / 2236.0) < 1e-12,
        "convert horizontal disparity to rectified units");
  CheckView(calibration, aligned);
  // 使用 OpenCV 按标定外参投影四个不同深度的空间点。
  const double pairs[][4] = {
      {925.27912683, 700.97051281, 1195.24913526, 708.15581075},
      {1930.54013015, 1320.54850597, 2144.14574921, 1329.72866737},
      {2773.27900907, 1549.70259990, 3034.51625571, 1583.69278446},
      {2568.89875230, 485.23827412, 2713.35375232, 472.79970205}};
  for (const auto& pair : pairs) {
    const auto left = calibration.eye(0).ToRectified(
        {(pair[0] + 0.5) / 3840, (pair[1] + 0.5) / 2160});
    const auto right = calibration.eye(1).ToRectified(
        {(pair[2] + 0.5) / 3840, (pair[3] + 0.5) / 2160});
    Check(std::abs(left.y - right.y) * 2160 / view.height < 1e-5,
          "corresponding points must stay on one scanline");
    Check(left.x > right.x, "horizontal disparity");
  }
  Check(!calibration.Load("config/rtc.cfg", &error) && !calibration.valid(),
        "reject invalid calibration");
  Check(!calibration.Load("nonexistent_calibration.yml", &error),
        "missing calibration");
  return 0;
}
