// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QImage>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <thread>

class DelayBuffer {
public:
  enum class Fault { None, Storage, Codec };

  struct Snapshot {
    QImage image;
    uint64_t firstCapture = 0;
    uint64_t lastCapture = 0;
    uint64_t playbackCapture = 0;
    Fault fault = Fault::None;
  };

  DelayBuffer(uint64_t delayNs, int quality);
  ~DelayBuffer();
  uint64_t delayNs() const { return delayNs_; }
  void enqueue(QImage image, uint64_t capturedAt);
  Snapshot snapshot();

private:
  void process();

  const uint64_t delayNs_;
  const int quality_;
  std::mutex mutex_;
  std::condition_variable wake_;
  bool stopping_ = false;
  QImage pending_;
  uint64_t pendingTime_ = 0;
  Snapshot state_;
  std::thread worker_;
};
