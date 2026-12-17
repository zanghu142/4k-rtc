#include "rtc_vision/yolo_control_protocol.h"

#include <iostream>

namespace {

int failures = 0;

void Check(bool value, const char* description) {
  if (!value) {
    ++failures;
    std::cerr << "FAIL: " << description << std::endl;
  }
}

void TestRoundTrip() {
  const auto encoded = vts_rtc::vision::EncodeYoloControl(
      42, vts_rtc::vision::YoloControlType::SetEnabled, true);
  Check(static_cast<bool>(encoded), "encode set enabled");
  const auto decoded = vts_rtc::vision::DecodeYoloControl(encoded.payload);
  Check(static_cast<bool>(decoded), "decode set enabled");
  Check(decoded.envelope.seq == 42, "preserve sequence");
  Check(decoded.envelope.type == vts_rtc::vision::YoloControlType::SetEnabled,
        "preserve message type");
  Check(decoded.envelope.enabled, "preserve enabled state");
}

void TestRejectsInvalidPayloads() {
  Check(!vts_rtc::vision::DecodeYoloControl(nullptr, 0), "reject empty payload");
  const auto encoded = vts_rtc::vision::EncodeYoloControl(
      1, vts_rtc::vision::YoloControlType::Status, false);
  std::vector<uint8_t> invalid = encoded.payload;
  invalid[20] = 2;
  Check(!vts_rtc::vision::DecodeYoloControl(invalid), "reject invalid boolean");
  Check(!vts_rtc::vision::EncodeYoloControl(
             1, vts_rtc::vision::YoloControlType::Unknown, false),
        "reject unknown type");
}

}  // namespace

int main() {
  TestRoundTrip();
  TestRejectsInvalidPayloads();
  if (failures != 0) {
    return 1;
  }
  std::cout << "rtc vision YOLO control protocol tests passed" << std::endl;
  return 0;
}
