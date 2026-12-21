#pragma once

#include <cstdint>
#include <map>
#include <mutex>
#include <vector>

namespace rtc_console {

class YoloTargets {
 public:
  void Clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    peers_.clear();
    selected_ = 0;
    auto_select_ = true;
  }

  void SetP2PConnected(uint32_t id, bool connected) {
    if (id == 0) {
      return;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    if (connected) {
      peers_[id].connected = true;
    } else {
      peers_.erase(id);
      DeselectIfCurrent(id);
    }
  }

  void SetChannelOpen(uint32_t id, bool open) {
    if (id == 0) {
      return;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    peers_[id].open = open;
    if (!open) {
      DeselectIfCurrent(id);
    }
  }

  std::vector<uint32_t> AvailableTargets() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<uint32_t> targets;
    for (const auto& peer : peers_) {
      if (peer.second.ready()) {
        targets.push_back(peer.first);
      }
    }
    return targets;
  }

  bool SelectTarget(uint32_t id) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = peers_.find(id);
    if (id != 0 && (it == peers_.end() || !it->second.ready())) {
      return false;
    }
    selected_ = id;
    // 手动清空选择后，不在下一帧重新选中设备。
    auto_select_ = false;
    return true;
  }

  uint32_t SelectFirstReadyTarget() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (auto_select_) {
      for (const auto& peer : peers_) {
        if (peer.second.ready()) {
          selected_ = peer.first;
          auto_select_ = false;
          return selected_;
        }
      }
    }
    return 0;
  }

  uint32_t selected_target() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return selected_;
  }

 private:
  // P2P 和 YOLO 通道的就绪回调可能以任意顺序到达。
  struct Peer {
    bool connected = false;
    bool open = false;
    bool ready() const { return connected && open; }
  };

  void DeselectIfCurrent(uint32_t id) {
    if (selected_ == id) {
      selected_ = 0;
      auto_select_ = true;
    }
  }

  mutable std::mutex mutex_;
  std::map<uint32_t, Peer> peers_;
  uint32_t selected_ = 0;
  bool auto_select_ = true;
};

}  // 命名空间 rtc_console
