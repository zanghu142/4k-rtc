#include "rtc_vision/yolo_control_protocol.h"

namespace vts_rtc {
namespace vision {
namespace {

constexpr size_t kPayloadSize = 24;

void WriteU16(std::vector<uint8_t>* out, uint16_t value) {
  out->push_back(static_cast<uint8_t>(value));
  out->push_back(static_cast<uint8_t>(value >> 8));
}

void WriteU32(std::vector<uint8_t>* out, uint32_t value) {
  for (int shift = 0; shift < 32; shift += 8) {
    out->push_back(static_cast<uint8_t>(value >> shift));
  }
}

void WriteU64(std::vector<uint8_t>* out, uint64_t value) {
  for (int shift = 0; shift < 64; shift += 8) {
    out->push_back(static_cast<uint8_t>(value >> shift));
  }
}

uint16_t ReadU16(const uint8_t* data) {
  return static_cast<uint16_t>(data[0]) |
         static_cast<uint16_t>(static_cast<uint16_t>(data[1]) << 8);
}

uint32_t ReadU32(const uint8_t* data) {
  uint32_t value = 0;
  for (int i = 0; i < 4; ++i) {
    value |= static_cast<uint32_t>(data[i]) << (i * 8);
  }
  return value;
}

uint64_t ReadU64(const uint8_t* data) {
  uint64_t value = 0;
  for (int i = 0; i < 8; ++i) {
    value |= static_cast<uint64_t>(data[i]) << (i * 8);
  }
  return value;
}

bool IsKnownType(YoloControlType type) {
  return type == YoloControlType::QueryStatus ||
         type == YoloControlType::SetEnabled ||
         type == YoloControlType::Status ||
         type == YoloControlType::Rejected;
}

}  // namespace

YoloControlEncodeResult EncodeYoloControl(uint64_t seq,
                                          YoloControlType type,
                                          bool enabled) {
  if (!IsKnownType(type)) {
    return {{}, "unknown YOLO control type"};
  }
  YoloControlEncodeResult result;
  result.payload.reserve(kPayloadSize);
  WriteU32(&result.payload, kYoloControlMagic);
  WriteU16(&result.payload, kYoloControlProtocolMajor);
  WriteU16(&result.payload, kYoloControlProtocolMinor);
  WriteU64(&result.payload, seq);
  WriteU32(&result.payload, static_cast<uint32_t>(type));
  WriteU32(&result.payload, enabled ? 1u : 0u);
  return result;
}

YoloControlDecodeResult DecodeYoloControl(const uint8_t* data, size_t size) {
  if (!data || size != kPayloadSize) {
    return {false, {}, "invalid YOLO control payload size"};
  }
  if (ReadU32(data) != kYoloControlMagic) {
    return {false, {}, "invalid YOLO control magic"};
  }
  if (ReadU16(data + 4) != kYoloControlProtocolMajor) {
    return {false, {}, "unsupported YOLO control protocol"};
  }

  const YoloControlType type =
      static_cast<YoloControlType>(ReadU32(data + 16));
  const uint32_t enabled = ReadU32(data + 20);
  if (!IsKnownType(type) || enabled > 1) {
    return {false, {}, "invalid YOLO control fields"};
  }

  YoloControlDecodeResult result;
  result.ok = true;
  result.envelope.seq = ReadU64(data + 8);
  result.envelope.type = type;
  result.envelope.enabled = enabled != 0;
  return result;
}

}  // namespace vision
}  // namespace vts_rtc
