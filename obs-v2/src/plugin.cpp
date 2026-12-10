// SPDX-License-Identifier: GPL-2.0-or-later
#include "delay-buffer.hpp"

#include <obs-module.h>
#include <obs-frontend-api.h>
#include <media-io/video-frame.h>
#include <util/platform.h>

#include <QApplication>
#include <QImageWriter>
#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QSlider>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <memory>
#include <thread>

OBS_DECLARE_MODULE()

namespace {
constexpr auto dockId = "streamdelay-v2";
constexpr auto virtualCameraId = "virtualcam_output";
constexpr uint64_t captureTimeoutNs = 2'000'000'000;

class StreamdelayDock final : public QWidget {
public:
  StreamdelayDock()
  {
    setObjectName("streamdelayV2");
    auto *layout = new QVBoxLayout(this);
    status_.setObjectName("streamdelayStatus");
    status_.setWordWrap(true);
    layout->addWidget(&status_);

    cut_.setObjectName("streamdelayCut");
    cut_.setMinimumHeight(66);
    cut_.setStyleSheet(
      "QPushButton#streamdelayCut { background: #b51e2c; color: white; "
      "font-size: 22px; font-weight: bold; border-radius: 6px; padding: 10px; }"
      "QPushButton#streamdelayCut:hover { background: #cf2637; }"
      "QPushButton#streamdelayCut:pressed { background: #8d1620; }"
      "QPushButton#streamdelayCut:focus { border: 2px solid white; }");
    layout->addWidget(&cut_);

    arm_.setObjectName("streamdelayArm");
    pixelate_.setObjectName("streamdelayPixelate");
    pixelate_.setCheckable(true);
    auto *controls = new QHBoxLayout;
    controls->addWidget(&arm_, 1);
    controls->addWidget(&pixelate_, 1);
    layout->addLayout(controls);

    settings_.setText("Pixelation settings");
    settings_.setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    settings_.setArrowType(Qt::RightArrow);
    settings_.setCheckable(true);
    layout->addWidget(&settings_);
    auto *options = new QVBoxLayout(&options_);
    strength_.setObjectName("streamdelayStrength");
    strength_.setRange(4, 64);
    strength_.setValue(20);
    strength_.setAccessibleName("Pixelation strength");
    options->addWidget(&strengthLabel_);
    options->addWidget(&strength_);
    options_.hide();
    layout->addWidget(&options_);
    layout->addStretch();

    timer_.setTimerType(Qt::PreciseTimer);
    connect(&timer_, &QTimer::timeout, this, [this] { updateCamera(); });
    connect(&arm_, &QPushButton::clicked, this, [this] { armCamera(); });
    connect(&cut_, &QPushButton::clicked, this, [this] { cutCamera("Cut. Buffer empty."); });
    connect(&pixelate_, &QPushButton::toggled, this, [this](bool enabled) {
      pixelate_.setText(enabled ? "Pixelation on" : "Pixelation off");
    });
    connect(&settings_, &QToolButton::toggled, this, [this](bool open) {
      settings_.setArrowType(open ? Qt::DownArrow : Qt::RightArrow);
      options_.setVisible(open);
    });
    connect(&strength_, &QSlider::valueChanged, this, [this](int size) {
      strengthLabel_.setText(QString("Strength   %1 px").arg(size));
    });
  }

  ~StreamdelayDock() override
  {
    cutCamera("Camera off");
    // The Windows output finishes a stop on the next frame it receives.
    for (int attempt = 0; camera_ && obs_output_active(camera_) && attempt < 40; ++attempt) {
      sendFrame({});
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    if (camera_ && obs_output_active(camera_))
      obs_output_end_data_capture(camera_);
    releaseCamera();
  }

private:
  static void captureVideo(void *data, video_data *frame)
  {
    auto &dock = *static_cast<StreamdelayDock *>(data);
    const auto capturedAt = os_gettime_ns();
    const QImage view(frame->data[0], dock.width_, dock.height_, frame->linesize[0],
                      QImage::Format_RGB32);
    dock.buffer_->enqueue(view.copy(), capturedAt);
  }

  void armCamera()
  {
    if (buffer_ || camera_)
      return;
    if (!QImageWriter::supportedImageFormats().contains("jpeg") &&
        !QImageWriter::supportedImageFormats().contains("jpg")) {
      status_.setText("OBS JPEG support is unavailable.");
      return;
    }

    obs_video_info program{};
    if (!obs_get_video_info(&program) || !program.output_width || !program.output_height ||
        !program.fps_num || !program.fps_den) {
      status_.setText("OBS video is unavailable.");
      return;
    }

    const auto scale = std::min({1.0, 1280.0 / program.output_width, 720.0 / program.output_height});
    width_ = std::max(2, static_cast<int>(program.output_width * scale) & ~1);
    height_ = std::max(2, static_cast<int>(program.output_height * scale) & ~1);
    const auto fps = static_cast<double>(program.fps_num) / program.fps_den;
    const auto frameDivisor = static_cast<uint32_t>(std::max(1.0, std::ceil(fps / 30.0)));

    video_output_info videoInfo{};
    videoInfo.name = "Streamdelay delayed video";
    videoInfo.format = VIDEO_FORMAT_BGRA;
    videoInfo.fps_num = program.fps_num;
    videoInfo.fps_den = program.fps_den;
    videoInfo.width = static_cast<uint32_t>(width_);
    videoInfo.height = static_cast<uint32_t>(height_);
    videoInfo.cache_size = 1;
    videoInfo.colorspace = VIDEO_CS_709;
    videoInfo.range = VIDEO_RANGE_FULL;

    if (video_output_open(&video_, &videoInfo) != VIDEO_OUTPUT_SUCCESS) {
      status_.setText("Could not open the delayed video output.");
      return;
    }
    camera_ = obs_output_create(virtualCameraId, "Streamdelay Virtual Camera", nullptr, nullptr);
    if (!camera_) {
      releaseCamera();
      status_.setText("OBS Virtual Camera is unavailable.");
      return;
    }
    obs_output_set_media(camera_, video_, nullptr);
    try {
      buffer_ = std::make_unique<DelayBuffer>();
    } catch (...) {
      releaseCamera();
      status_.setText("Could not start the video buffer.");
      return;
    }

    if (obs_frontend_virtualcam_active())
      obs_frontend_stop_virtualcam();
    lockBuiltInControls();

    video_scale_info conversion{};
    conversion.format = VIDEO_FORMAT_BGRA;
    conversion.width = static_cast<uint32_t>(width_);
    conversion.height = static_cast<uint32_t>(height_);
    conversion.colorspace = VIDEO_CS_709;
    conversion.range = VIDEO_RANGE_FULL;
    armedAt_ = os_gettime_ns();
    obs_add_raw_video_callback2(&conversion, frameDivisor, captureVideo, this);
    arm_.setEnabled(false);
    status_.setText("Buffering 30 s");
    timer_.start(std::clamp(static_cast<int>(1000.0 / fps), 1, 100));
    blog(LOG_INFO, "[streamdelay-v2] Armed %dx%d, 30-second video buffer", width_, height_);
  }

  void cutCamera(const char *message)
  {
    const bool wasArmed = static_cast<bool>(buffer_);
    status_.setText(message);
    if (camera_ && obs_output_active(camera_)) {
      obs_output_force_stop(camera_);
      sendFrame({});
    }
    if (obs_frontend_virtualcam_active())
      obs_frontend_stop_virtualcam();
    if (buffer_) {
      obs_remove_raw_video_callback(captureVideo, this);
      buffer_.reset();
    }
    if (wasArmed)
      blog(LOG_INFO, "[streamdelay-v2] Cut: delayed frames discarded (%s)", message);

    if (!camera_ || !obs_output_active(camera_))
      finishStop();
  }

  void finishStop()
  {
    releaseCamera();
    unlockBuiltInControls();
    timer_.stop();
    arm_.setEnabled(true);
  }

  void releaseCamera()
  {
    if (camera_) {
      obs_output_release(camera_);
      camera_ = nullptr;
    }
    if (video_) {
      video_output_close(video_);
      video_ = nullptr;
    }
    cameraStarted_ = false;
  }

  void updateCamera()
  {
    if (!buffer_) {
      if (camera_ && obs_output_active(camera_))
        sendFrame({});
      else
        finishStop();
      return;
    }
    if (obs_frontend_virtualcam_active()) {
      cutCamera("OBS camera was started separately. Feed cut.");
      return;
    }

    const auto now = os_gettime_ns();
    const auto state = buffer_->snapshot();
    if (state.fault != DelayBuffer::Fault::None) {
      cutCamera(state.fault == DelayBuffer::Fault::Storage ? "Video buffer limit reached. Feed cut."
                                                        : "Video buffer failed. Feed cut.");
      return;
    }
    const auto lastCapture = state.lastCapture ? state.lastCapture : armedAt_;
    if (now > lastCapture && now - lastCapture > captureTimeoutNs) {
      cutCamera("OBS video stopped. Feed cut.");
      return;
    }
    if (state.image.isNull()) {
      const auto age = state.firstCapture && now >= state.firstCapture ? now - state.firstCapture : 0;
      const auto remaining = age < DelayBuffer::delayNs ? DelayBuffer::delayNs - age : 0;
      status_.setText(QString("Buffering %1 s").arg((remaining + 999'999'999) / 1'000'000'000));
      return;
    }
    if (now > state.playbackCapture && now - state.playbackCapture > DelayBuffer::delayNs + captureTimeoutNs) {
      cutCamera("Delayed video stopped. Feed cut.");
      return;
    }

    if (!cameraStarted_) {
      if (!obs_output_start(camera_)) {
        cutCamera("Virtual camera could not start. Feed cut.");
        return;
      }
      cameraStarted_ = true;
      blog(LOG_INFO, "[streamdelay-v2] Virtual camera running from the 30-second buffer");
    } else if (!obs_output_active(camera_)) {
      cutCamera("Virtual camera stopped. Feed cut.");
      return;
    }

    QImage frame = state.image;
    if (pixelate_.isChecked()) {
      const int block = strength_.value();
      frame = frame.scaled(std::max(1, width_ / block), std::max(1, height_ / block),
                           Qt::IgnoreAspectRatio, Qt::FastTransformation)
                .scaled(width_, height_, Qt::IgnoreAspectRatio, Qt::FastTransformation);
      if (frame.isNull()) {
        cutCamera("Pixelation failed. Feed cut.");
        return;
      }
    }
    sendFrame(frame);
    status_.setText(pixelate_.isChecked() ? "Live · 30 s behind · Pixelated" : "Live · 30 s behind");
  }

  void sendFrame(const QImage &image)
  {
    video_frame frame{};
    if (!video_ || !video_output_lock_frame(video_, &frame, 1, os_gettime_ns()))
      return;
    const size_t bytes = static_cast<size_t>(width_) * 4;
    for (int y = 0; y < height_; ++y) {
      auto *line = frame.data[0] + static_cast<size_t>(y) * frame.linesize[0];
      if (image.isNull())
        std::memset(line, 0, bytes);
      else
        std::memcpy(line, image.constScanLine(y), bytes);
    }
    video_output_unlock_frame(video_);
  }

  void lockBuiltInControls()
  {
    auto *mainWindow = static_cast<QWidget *>(obs_frontend_get_main_window());
    const char *names[] = {"virtualCamButton", "virtualCamConfigButton"};
    for (size_t i = 0; i < std::size(names); ++i) {
      builtIn_[i] = mainWindow ? mainWindow->findChild<QWidget *>(names[i]) : nullptr;
      if (builtIn_[i]) {
        builtInEnabled_[i] = builtIn_[i]->isEnabled();
        builtIn_[i]->setEnabled(false);
      }
    }
  }

  void unlockBuiltInControls()
  {
    for (size_t i = 0; i < std::size(builtIn_); ++i) {
      if (builtIn_[i])
        builtIn_[i]->setEnabled(builtInEnabled_[i]);
      builtIn_[i].clear();
    }
  }

  QLabel status_{"Camera off · Buffer empty"};
  QPushButton cut_{"CUT FEED"};
  QPushButton arm_{"Arm camera"};
  QPushButton pixelate_{"Pixelation off"};
  QToolButton settings_;
  QWidget options_;
  QLabel strengthLabel_{"Strength   20 px"};
  QSlider strength_{Qt::Horizontal};
  QTimer timer_;
  QPointer<QWidget> builtIn_[2];
  bool builtInEnabled_[2]{};
  std::unique_ptr<DelayBuffer> buffer_;
  video_t *video_ = nullptr;
  obs_output_t *camera_ = nullptr;
  bool cameraStarted_ = false;
  int width_ = 0;
  int height_ = 0;
  uint64_t armedAt_ = 0;
};

QPointer<StreamdelayDock> dock;

void frontendEvent(obs_frontend_event event, void *)
{
  if (event == OBS_FRONTEND_EVENT_FINISHED_LOADING && !dock) {
    dock = new StreamdelayDock;
    if (!obs_frontend_add_dock_by_id(dockId, "Streamdelay", dock))
      delete dock.data();
  } else if (event == OBS_FRONTEND_EVENT_EXIT && dock) {
    obs_frontend_remove_dock(dockId);
    delete dock.data();
  }
}
}

bool obs_module_load()
{
  obs_frontend_add_event_callback(frontendEvent, nullptr);
  return true;
}

void obs_module_unload()
{
  obs_frontend_remove_event_callback(frontendEvent, nullptr);
  if (dock) {
    obs_frontend_remove_dock(dockId);
    delete dock.data();
  }
}

MODULE_EXPORT const char *obs_module_name()
{
  return "Streamdelay V2";
}

MODULE_EXPORT const char *obs_module_description()
{
  return "30-second delayed OBS Virtual Camera with an immediate feed cut.";
}
