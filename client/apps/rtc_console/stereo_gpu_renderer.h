#ifndef RTC_CONSOLE_STEREO_GPU_RENDERER_H_
#define RTC_CONSOLE_STEREO_GPU_RENDERER_H_

#include <imgui.h>
#include "fisheye_rectification.h"

#include <memory>
#include <string>

namespace rtc_console {

enum class StereoTestPattern {
  kNormal = 0,
  kLeftWhite = 1,
  kRightWhite = 2,
  kGrid = 3,
  kBothLeft = 4,
  kBothRight = 5,
};

class StereoGpuRenderer {
 public:
  StereoGpuRenderer();
  ~StereoGpuRenderer();

  bool Initialize();
  void BeginFrame();
  void Shutdown();
  bool available() const;
  const std::string& error_message() const;
  void AddStereoImage(ImDrawList* draw_list,
                      unsigned int texture,
                      int source_width,
                      int source_height,
                      const ImVec2& image_min,
                      const ImVec2& image_max,
                      int framebuffer_width,
                      int framebuffer_height,
                      const ImVec2& display_pos,
                      const ImVec2& framebuffer_scale,
                      StereoTestPattern pattern,
                      bool interleave,
                      const FisheyeRectification* calibration,
                      const RectifiedView& view);

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace rtc_console

#endif  // RTC_CONSOLE_STEREO_GPU_RENDERER_H_
