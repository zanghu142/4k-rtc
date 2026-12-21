#pragma once

#include <array>
#include <string>

namespace rtc_console {

struct ImagePoint {
  double x, y;
};

struct StereoAlignment {
  double center = 0;
  double rise = 0;
  double disparity = 0;
  static StereoAlignment FromPixels(const struct RectifiedView& view,
                                    double center_px, double rise_px,
                                    double disparity_px);
};

struct RectifiedView {
  double left = 0, top = 0, width = 0, height = 0;
  double loss[2] = {};
  StereoAlignment alignment;
  ImagePoint SampleRay(ImagePoint ray, int eye) const;
  ImagePoint DisplayRay(ImagePoint ray, int eye) const;
  double average_loss() const { return (loss[0] + loss[1]) * 0.5; }
};

struct FisheyeEye {
  std::array<double, 4> intrinsics;
  std::array<double, 4> distortion;
  std::array<double, 9> rotation;

  // 原图坐标按单眼宽高归一化，校正平面使用单位焦距。
  ImagePoint ToSource(ImagePoint ray) const;
  ImagePoint ToRectified(ImagePoint source) const;
};

class FisheyeRectification {
 public:
  bool Load(const std::string& path, std::string* error);
  bool valid() const { return view_.width > 0; }
  const FisheyeEye& eye(int index) const { return eyes_[index]; }
  const RectifiedView& view() const { return view_; }
  RectifiedView Fill(double aspect, StereoAlignment alignment = {}) const;

 private:
  void Measure(RectifiedView* view) const;
  FisheyeEye eyes_[2]{};
  RectifiedView view_;
};

}  // 命名空间 rtc_console
