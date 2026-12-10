// SPDX-License-Identifier: GPL-2.0-or-later
#include "delay-buffer.hpp"

#include <obs-module.h>
#include <obs-frontend-api.h>
#include <media-io/video-frame.h>
#include <util/config-file.h>
#include <util/platform.h>

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QImageWriter>
#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QSettings>
#include <QSlider>
#include <QSpinBox>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <memory>
#include <thread>

OBS_DECLARE_MODULE()

namespace {
constexpr auto dockId = "streamdelay-v2";
constexpr auto cutHotkeyName = "Streamdelay.CutFeed";
constexpr auto virtualCameraId = "virtualcam_output";
constexpr uint64_t secondNs = 1'000'000'000;
constexpr uint64_t captureTimeoutNs = 2 * secondNs;
constexpr auto blankStatus = " ";

QString settingsPath()
{
  char *path = obs_module_config_path("settings.ini");
  const auto name = QString::fromUtf8(path);
  bfree(path);
  return name;
}

struct BufferSettings {
  int delaySeconds = 30;
  QSize resolution = {1280, 720};
  int quality = 72;
};

enum class CameraState { Idle, Started, Stopping, Stopped };

class StreamdelayDock final : public QWidget {
public:
  StreamdelayDock()
  {
    setObjectName("streamdelayV2");
    auto *layout = new QVBoxLayout(this);
    status_.setObjectName("streamdelayStatus");
    status_.setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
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
    cameraGear_.setObjectName("streamdelayCameraSettings");
    pixelationGear_.setObjectName("streamdelayPixelationSettings");
    const auto setupGear = [this](QToolButton &gear, QDialog &dialog, const QString &title) {
      gear.setProperty("class", "icon-gear");
      gear.setIcon(QIcon(":/settings/images/settings/general.svg"));
      gear.setToolTip(title);
      gear.setAccessibleName(title);
      dialog.setWindowTitle(title);
      connect(&gear, &QToolButton::clicked, &dialog, [&dialog] {
        dialog.show();
        dialog.raise();
        dialog.activateWindow();
      });
    };
    setupGear(cameraGear_, cameraSettings_, "Camera settings");
    setupGear(pixelationGear_, pixelationSettings_, "Pixelation settings");

    auto *controls = new QHBoxLayout;
    controls->addWidget(&arm_, 1);
    controls->addWidget(&cameraGear_);
    controls->addWidget(&pixelate_, 1);
    controls->addWidget(&pixelationGear_);
    layout->addLayout(controls);
    layout->addStretch();

    cameraSettings_.setObjectName("streamdelayCameraDialog");
    auto *cameraOptions = new QVBoxLayout(&cameraSettings_);
    cameraOptions->setSizeConstraint(QLayout::SetFixedSize);

    delay_.setObjectName("streamdelayDelaySeconds");
    delay_.setAccessibleName("Delay in seconds");
    delay_.setRange(1, 120);
    delay_.setSuffix(" s");
    delay_.setKeyboardTracking(false);
    delaySlider_.setMinimumWidth(160);
    delaySlider_.setAccessibleName("Delay in seconds");
    delaySlider_.setRange(delay_.minimum(), delay_.maximum());
    delaySlider_.setTracking(false);
    auto *delayRow = new QHBoxLayout;
    delayRow->addWidget(&delaySlider_, 1);
    delayRow->addWidget(&delay_);
    cameraOptions->addWidget(new QLabel("Delay"));
    cameraOptions->addLayout(delayRow);

    resolution_.setObjectName("streamdelayResolution");
    resolution_.setAccessibleName("Buffer resolution");
    resolution_.addItem("720p", QSize(1280, 720));
    resolution_.addItem("480p", QSize(854, 480));
    resolution_.addItem("360p", QSize(640, 360));
    resolution_.setToolTip("A lower resolution uses less buffer memory.");
    cameraOptions->addWidget(new QLabel("Buffer resolution"));
    cameraOptions->addWidget(&resolution_);

    quality_.setObjectName("streamdelayQuality");
    quality_.setAccessibleName("Buffer quality");
    quality_.setRange(35, 90);
    quality_.setToolTip("Lower JPEG quality uses less buffer memory.");
    cameraOptions->addWidget(&qualityLabel_);
    cameraOptions->addWidget(&quality_);
    cameraOptions->addWidget(new QLabel("Applies on next arm"));
    auto *cameraButtons = new QDialogButtonBox(QDialogButtonBox::Close);
    cameraOptions->addWidget(cameraButtons);
    connect(cameraButtons, &QDialogButtonBox::rejected, &cameraSettings_, &QDialog::reject);

    pixelationSettings_.setObjectName("streamdelayPixelationDialog");
    auto *pixelationOptions = new QVBoxLayout(&pixelationSettings_);
    pixelationOptions->setSizeConstraint(QLayout::SetFixedSize);
    strength_.setObjectName("streamdelayStrength");
    strength_.setMinimumWidth(160);
    strength_.setRange(4, 64);
    strength_.setAccessibleName("Pixelation strength");
    pixelationOptions->addWidget(&strengthLabel_);
    pixelationOptions->addWidget(&strength_);
    auto *pixelationButtons = new QDialogButtonBox(QDialogButtonBox::Close);
    pixelationOptions->addWidget(pixelationButtons);
    connect(pixelationButtons, &QDialogButtonBox::rejected, &pixelationSettings_, &QDialog::reject);

    timer_.setTimerType(Qt::PreciseTimer);
    connect(&timer_, &QTimer::timeout, this, [this] { updateCamera(); });
    connect(&arm_, &QPushButton::clicked, this, [this] { armCamera(); });
    connect(&cut_, &QPushButton::clicked, this, [this] { cutCamera(blankStatus); });
    restoreSettings();
    connect(&delaySlider_, &QSlider::valueChanged, &delay_, &QSpinBox::setValue);
    connect(&delay_, &QSpinBox::valueChanged, &delaySlider_, &QSlider::setValue);
    const auto changed = [this] {
      refreshSettings();
      saveSettings();
    };
    connect(&delay_, &QSpinBox::valueChanged, this, changed);
    connect(&resolution_, &QComboBox::currentIndexChanged, this, changed);
    connect(&quality_, &QSlider::valueChanged, this, changed);
    connect(&strength_, &QSlider::valueChanged, this, changed);
    connect(&pixelate_, &QPushButton::toggled, this, changed);
    cutHotkey_ = obs_hotkey_register_frontend(
      cutHotkeyName, "Streamdelay CUT FEED", cutHotkeyPressed, this);
    loadCutHotkey();
  }

  ~StreamdelayDock() override
  {
    if (cutHotkey_ != OBS_INVALID_HOTKEY_ID)
      obs_hotkey_unregister(cutHotkey_);
    cutIfArmed(blankStatus);
    // The Windows output finishes a stop on the next frame it receives.
    for (int attempt = 0; camera_ && obs_output_active(camera_) && attempt < 40; ++attempt) {
      sendFrame({});
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    if (camera_ && obs_output_active(camera_))
      obs_output_end_data_capture(camera_);
    releaseCamera();
  }

  void cutIfArmed(const char *message)
  {
    if (buffer_)
      cutCamera(message);
  }

  void loadCutHotkey()
  {
    if (cutHotkey_ == OBS_INVALID_HOTKEY_ID)
      return;
    auto *profile = obs_frontend_get_profile_config();
    const char *json = profile ? config_get_string(profile, "Hotkeys", cutHotkeyName) : nullptr;
    auto *bindingData = json ? obs_data_create_from_json(json) : nullptr;
    auto *bindings = bindingData ? obs_data_get_array(bindingData, "bindings") : nullptr;
    obs_hotkey_load(cutHotkey_, bindings);
    obs_data_array_release(bindings);
    obs_data_release(bindingData);
  }

private:
  template<CameraState state>
  static void cameraSignal(void *data, calldata_t *)
  {
    static_cast<StreamdelayDock *>(data)->cameraState_.store(state);
  }

  static void cutHotkeyPressed(void *data, obs_hotkey_id, obs_hotkey_t *, bool pressed)
  {
    if (pressed) {
      auto *dock = static_cast<StreamdelayDock *>(data);
      QMetaObject::invokeMethod(&dock->cut_, [dock] { dock->cut_.click(); }, Qt::QueuedConnection);
    }
  }

  BufferSettings selectedBuffer() const
  {
    return {delay_.value(), resolution_.currentData().toSize(), quality_.value()};
  }

  void restoreSettings()
  {
    const BufferSettings defaults;
    delay_.setValue(preferences_.value("delaySeconds", defaults.delaySeconds).toInt());
    delaySlider_.setValue(delay_.value());
    const int match = resolution_.findData(preferences_.value("resolution", defaults.resolution));
    resolution_.setCurrentIndex(std::max(match, 0));
    quality_.setValue(preferences_.value("bufferQuality", defaults.quality).toInt());
    strength_.setValue(preferences_.value("pixelationStrength", 20).toInt());
    pixelate_.setChecked(preferences_.value("pixelationEnabled", false).toBool());
    refreshSettings();
  }

  void saveSettings()
  {
    const auto selected = selectedBuffer();
    preferences_.setValue("delaySeconds", selected.delaySeconds);
    preferences_.setValue("resolution", selected.resolution);
    preferences_.setValue("bufferQuality", selected.quality);
    preferences_.setValue("pixelationStrength", strength_.value());
    preferences_.setValue("pixelationEnabled", pixelate_.isChecked());
  }

  void refreshSettings()
  {
    pixelate_.setText(pixelate_.isChecked() ? "Pixelation on" : "Pixelation off");
    qualityLabel_.setText(QString("Buffer quality · %1").arg(quality_.value()));
    strengthLabel_.setText(QString("Pixelation strength · %1 px").arg(strength_.value()));
  }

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
    if (obs_frontend_virtualcam_active()) {
      status_.setText("Stop OBS Virtual Camera");
      return;
    }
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

    armedSettings_ = selectedBuffer();
    const auto scale = std::min(
      {1.0, double(armedSettings_.resolution.width()) / program.output_width,
       double(armedSettings_.resolution.height()) / program.output_height});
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
    auto *handler = obs_output_get_signal_handler(camera_);
    signal_handler_connect(handler, "start", cameraSignal<CameraState::Started>, this);
    signal_handler_connect(handler, "stopping", cameraSignal<CameraState::Stopping>, this);
    signal_handler_connect(handler, "stop", cameraSignal<CameraState::Stopped>, this);
    try {
      buffer_ = std::make_unique<DelayBuffer>(armedSettings_.delaySeconds * secondNs, armedSettings_.quality);
    } catch (...) {
      releaseCamera();
      status_.setText("Could not start the video buffer.");
      return;
    }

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
    status_.setText(QString("Buffering %1 s").arg(armedSettings_.delaySeconds));
    timer_.start(std::clamp(static_cast<int>(1000.0 / fps), 1, 100));
    blog(LOG_INFO, "[streamdelay-v2] Armed %dx%d, %d-second video buffer, quality %d", width_, height_,
         armedSettings_.delaySeconds, armedSettings_.quality);
  }

  void cutCamera(const char *message)
  {
    const bool wasArmed = static_cast<bool>(buffer_);
    stopStatus_ = message;
    if (camera_ && obs_output_active(camera_)) {
      if (cameraState_.load() == CameraState::Started)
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
      blog(LOG_INFO, "[streamdelay-v2] Cut: %s",
           message == blankStatus ? "delayed frames discarded" : message);

    if (cameraStopped())
      finishStop();
    else
      status_.setText("Stopping");
  }

  bool cameraStopped() const
  {
    return !obs_output_active(camera_) &&
           (!cameraStarted_ || cameraState_.load() == CameraState::Stopped);
  }

  void finishStop()
  {
    releaseCamera();
    unlockBuiltInControls();
    timer_.stop();
    arm_.setEnabled(true);
    status_.setText(stopStatus_);
  }

  void releaseCamera()
  {
    if (camera_) {
      auto *handler = obs_output_get_signal_handler(camera_);
      signal_handler_disconnect(handler, "start", cameraSignal<CameraState::Started>, this);
      signal_handler_disconnect(handler, "stopping", cameraSignal<CameraState::Stopping>, this);
      signal_handler_disconnect(handler, "stop", cameraSignal<CameraState::Stopped>, this);
      obs_output_release(camera_);
      camera_ = nullptr;
    }
    if (video_) {
      video_output_close(video_);
      video_ = nullptr;
    }
    cameraStarted_ = false;
    cameraState_ = CameraState::Idle;
  }

  void cutOnCameraError(const char *message)
  {
    if (const char *error = obs_output_get_last_error(camera_); error && *error)
      blog(LOG_WARNING, "[streamdelay-v2] %s: %s", message, error);
    cutCamera(message);
  }

  void updateCamera()
  {
    if (!buffer_) {
      if (cameraStopped())
        finishStop();
      else
        sendFrame({});
      return;
    }
    if (obs_frontend_virtualcam_active()) {
      cutCamera("OBS Virtual Camera conflict");
      return;
    }

    const auto now = os_gettime_ns();
    const auto state = buffer_->snapshot();
    if (state.fault != DelayBuffer::Fault::None) {
      cutCamera(state.fault == DelayBuffer::Fault::Storage ? "Buffer full" : "Buffer failed");
      return;
    }
    const auto lastCapture = state.lastCapture ? state.lastCapture : armedAt_;
    if (now > lastCapture && now - lastCapture > captureTimeoutNs) {
      cutCamera("OBS video stopped");
      return;
    }
    const auto delayNs = buffer_->delayNs();
    if (state.image.isNull()) {
      const auto age = state.firstCapture && now >= state.firstCapture ? now - state.firstCapture : 0;
      const auto remaining = age < delayNs ? delayNs - age : 0;
      status_.setText(QString("Buffering %1 s").arg((remaining + secondNs - 1) / secondNs));
      return;
    }
    if (now > state.playbackCapture && now - state.playbackCapture > delayNs + captureTimeoutNs) {
      cutCamera("Delayed video stopped");
      return;
    }

    if (!cameraStarted_) {
      if (!obs_output_start(camera_) || !obs_output_active(camera_)) {
        cutOnCameraError("Camera start failed");
        return;
      }
      cameraStarted_ = true;
      blog(LOG_INFO, "[streamdelay-v2] Virtual camera running from the %d-second buffer",
           armedSettings_.delaySeconds);
    }
    if (cameraState_.load() != CameraState::Started || !obs_output_active(camera_)) {
      cutOnCameraError("Camera stopped");
      return;
    }

    QImage frame = state.image;
    if (pixelate_.isChecked()) {
      const int block = strength_.value();
      frame = frame.scaled(std::max(1, width_ / block), std::max(1, height_ / block),
                           Qt::IgnoreAspectRatio, Qt::FastTransformation)
                .scaled(width_, height_, Qt::IgnoreAspectRatio, Qt::FastTransformation);
      if (frame.isNull()) {
        cutCamera("Pixelation failed");
        return;
      }
    }
    sendFrame(frame);
    status_.setText("Live");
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

  QLabel status_{blankStatus};
  QPushButton cut_{"CUT FEED"};
  QPushButton arm_{"Arm camera"};
  QPushButton pixelate_{"Pixelation off"};
  QToolButton cameraGear_;
  QToolButton pixelationGear_;
  QDialog cameraSettings_{this};
  QDialog pixelationSettings_{this};
  QSlider delaySlider_{Qt::Horizontal};
  QSpinBox delay_;
  QComboBox resolution_;
  QLabel qualityLabel_;
  QSlider quality_{Qt::Horizontal};
  QLabel strengthLabel_;
  QSlider strength_{Qt::Horizontal};
  QSettings preferences_{settingsPath(), QSettings::IniFormat};
  obs_hotkey_id cutHotkey_ = OBS_INVALID_HOTKEY_ID;
  BufferSettings armedSettings_;
  QTimer timer_;
  QPointer<QWidget> builtIn_[2];
  bool builtInEnabled_[2]{};
  std::unique_ptr<DelayBuffer> buffer_;
  video_t *video_ = nullptr;
  obs_output_t *camera_ = nullptr;
  std::atomic<CameraState> cameraState_{CameraState::Idle};
  bool cameraStarted_ = false;
  QString stopStatus_{blankStatus};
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
  } else if (event == OBS_FRONTEND_EVENT_PROFILE_CHANGED && dock) {
    dock->cutIfArmed("Profile changed");
    dock->loadCutHotkey();
  } else if (event == OBS_FRONTEND_EVENT_PROFILE_CHANGING && dock) {
    dock->cutIfArmed("Profile changed");
  } else if (event == OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGING && dock) {
    dock->cutIfArmed("Scene collection changed");
  } else if (event == OBS_FRONTEND_EVENT_VIRTUALCAM_STARTED && dock) {
    dock->cutIfArmed("OBS Virtual Camera conflict");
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
  return "Adjustable OBS Virtual Camera delay with an immediate feed cut.";
}
