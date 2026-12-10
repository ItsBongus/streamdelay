// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QImage>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <thread>

class DelayBuffer {
public:
  static constexpr uint64_t delayNs = 30'000'000'000;

  enum class Fault { None, Storage, Codec };

  struct Snapshot {
    QImage image;
    uint64_t firstCapture = 0;
    uint64_t lastCapture = 0;
    uint64_t playbackCapture = 0;
    Fault fault = Fault::None;
  };

  DelayBuffer();
  ~DelayBuffer();
  void enqueue(QImage image, uint64_t capturedAt);
  Snapshot snapshot();

private:
  void process();

  std::mutex mutex_;
  std::condition_variable wake_;
  bool stopping_ = false;
  QImage pending_;
  uint64_t pendingTime_ = 0;
  Snapshot state_;
  std::thread worker_;
};
