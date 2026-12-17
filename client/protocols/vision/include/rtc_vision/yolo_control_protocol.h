#pragma once

#include <stddef.h>
#include <stdint.h>

#include <string>
#include <vector>

namespace vts_rtc {
namespace vision {

constexpr const char* kYoloControlChannelLabel = "vision.yolo_control.v1";
constexpr uint32_t kYoloControlMagic = 0x31435956u;
constexpr uint16_t kYoloControlProtocolMajor = 1;
constexpr uint16_t kYoloControlProtocolMinor = 0;

enum class YoloControlType : uint32_t {
  Unknown = 0,
  QueryStatus = 1,
  SetEnabled = 2,
  Status = 3,
  Rejected = 4,
};

struct YoloControlEnvelope {
  uint64_t seq = 0;
  YoloControlType type = YoloControlType::Unknown;
  bool enabled = false;
};

struct YoloControlEncodeResult {
  std::vector<uint8_t> payload;
  std::string error_message;
  explicit operator bool() const { return error_message.empty(); }
};

struct YoloControlDecodeResult {
  bool ok = false;
  YoloControlEnvelope envelope;
  std::string error_message;
  explicit operator bool() const { return ok; }
};

YoloControlEncodeResult EncodeYoloControl(uint64_t seq,
                                          YoloControlType type,
                                          bool enabled);
YoloControlDecodeResult DecodeYoloControl(const uint8_t* data, size_t size);

inline YoloControlDecodeResult DecodeYoloControl(
    const std::vector<uint8_t>& payload) {
  return DecodeYoloControl(payload.data(), payload.size());
}

}  // namespace vision
}  // namespace vts_rtc
