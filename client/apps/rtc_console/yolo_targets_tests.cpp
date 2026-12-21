#include "yolo_targets.h"

#include <cstdlib>
#include <iostream>

namespace {

void Check(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAILED: " << message << std::endl;
    std::exit(1);
  }
}

void TestYoloTargets() {
  rtc_console::YoloTargets targets;
  targets.SetChannelOpen(7, true);
  Check(targets.AvailableTargets().empty(), "wait for P2P");
  targets.SetP2PConnected(7, true);
  Check(targets.SelectFirstReadyTarget() == 7, "select first ready peer");
  targets.SetP2PConnected(8, true);
  Check(!targets.SelectTarget(8), "wait for YOLO data channel");
  targets.SetChannelOpen(8, true);
  Check(targets.AvailableTargets() == std::vector<uint32_t>({7, 8}),
        "list ready peers");
  Check(targets.SelectFirstReadyTarget() == 0 && targets.selected_target() == 7,
        "keep current peer when another connects");
  Check(targets.SelectTarget(8), "switch peers");
  targets.SetChannelOpen(7, false);
  Check(targets.selected_target() == 8, "ignore unrelated channel closure");
  targets.SetChannelOpen(8, false);
  Check(targets.selected_target() == 0, "drop closed channel");
  targets.SetChannelOpen(8, true);
  Check(targets.SelectFirstReadyTarget() == 8, "reselect after channel opens");
  targets.SetP2PConnected(8, false);
  targets.SetP2PConnected(8, true);
  Check(targets.SelectFirstReadyTarget() == 0, "discard old channel on reconnect");
  targets.SetChannelOpen(7, true);
  Check(targets.SelectFirstReadyTarget() == 7, "select available replacement");
  Check(targets.SelectTarget(0) && targets.SelectFirstReadyTarget() == 0,
        "respect manual deselection");
  targets.Clear();
  Check(targets.AvailableTargets().empty(), "clear peers on leave");
  targets.SetP2PConnected(9, true);
  targets.SetChannelOpen(9, true);
  Check(targets.SelectFirstReadyTarget() == 9, "select after rejoining");
}

}  // 匿名命名空间

int main() {
  TestYoloTargets();
  std::cout << "rtc_console_yolo_targets_tests passed" << std::endl;
  return 0;
}
