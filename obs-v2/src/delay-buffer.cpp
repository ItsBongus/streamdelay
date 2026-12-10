// SPDX-License-Identifier: GPL-2.0-or-later
#include "delay-buffer.hpp"

#include <QBuffer>
#include <QByteArray>
#include <deque>
#include <utility>

namespace {
constexpr qsizetype maxCompressedBytes = 256 * 1024 * 1024;

struct CompressedFrame {
  QByteArray jpeg;
  uint64_t capturedAt;
};
}

DelayBuffer::DelayBuffer(uint64_t delayNs, int quality)
  : delayNs_(delayNs),
    quality_(quality),
    worker_([this] {
      try {
        process();
      } catch (...) {
        std::lock_guard lock(mutex_);
        state_.fault = Fault::Storage;
      }
    })
{}

DelayBuffer::~DelayBuffer()
{
  {
    std::lock_guard lock(mutex_);
    stopping_ = true;
    pending_ = {};
    state_ = {};
  }
  wake_.notify_one();
  worker_.join();
}

void DelayBuffer::enqueue(QImage image, uint64_t capturedAt)
{
  {
    std::lock_guard lock(mutex_);
    if (stopping_ || state_.fault != Fault::None)
      return;
    if (image.isNull()) {
      state_.fault = Fault::Storage;
      return;
    }
    if (!state_.firstCapture)
      state_.firstCapture = capturedAt;
    state_.lastCapture = capturedAt;
    pending_ = std::move(image);
    pendingTime_ = capturedAt;
  }
  wake_.notify_one();
}

DelayBuffer::Snapshot DelayBuffer::snapshot()
{
  std::lock_guard lock(mutex_);
  return state_;
}

void DelayBuffer::process()
{
  std::deque<CompressedFrame> frames;
  qsizetype bytes = 0;

  while (true) {
    QImage captured;
    uint64_t capturedAt = 0;
    {
      std::unique_lock lock(mutex_);
      wake_.wait(lock, [this] { return stopping_ || !pending_.isNull(); });
      if (stopping_)
        return;
      captured = std::move(pending_);
      capturedAt = pendingTime_;
    }

    QByteArray jpeg;
    QBuffer target(&jpeg);
    if (!target.open(QIODevice::WriteOnly) || !captured.save(&target, "JPEG", quality_)) {
      std::lock_guard lock(mutex_);
      state_.fault = Fault::Codec;
      return;
    }

    CompressedFrame next;
    while (!frames.empty() && capturedAt - frames.front().capturedAt >= delayNs_) {
      bytes -= frames.front().jpeg.size();
      next = std::move(frames.front());
      frames.pop_front();
    }
    if (jpeg.size() > maxCompressedBytes - bytes) {
      std::lock_guard lock(mutex_);
      state_.fault = Fault::Storage;
      return;
    }
    bytes += jpeg.size();
    frames.push_back({std::move(jpeg), capturedAt});

    if (!next.jpeg.isEmpty()) {
      QImage decoded = QImage::fromData(next.jpeg, "JPEG").convertToFormat(QImage::Format_RGB32);
      std::lock_guard lock(mutex_);
      if (stopping_)
        return;
      if (decoded.isNull()) {
        state_.fault = Fault::Codec;
        return;
      }
      state_.image = std::move(decoded);
      state_.playbackCapture = next.capturedAt;
    }
  }
}
