#pragma once
// Прилад малює свій екран ще раз, пакує його в PNG і надсилає частинами точкою даних 200.
// Тут частини складаються в пам'яті й віддаються Home Assistant як знімок камери.
#include <memory>
#include <vector>
#include "esphome/components/camera/camera.h"
#include "esphome/components/tuya/tuya.h"
#include "esphome/components/uart/uart.h"
#include "esphome/core/component.h"

namespace esphome::atorch_screen {

class ScreenImage : public camera::CameraImage {
 public:
  explicit ScreenImage(std::vector<uint8_t> &&data) : data_(std::move(data)) {}
  uint8_t *get_data_buffer() override { return this->data_.data(); }
  size_t get_data_length() override { return this->data_.size(); }
  bool was_requested_by(camera::CameraRequester requester) const override { return true; }

 protected:
  std::vector<uint8_t> data_;
};

class ScreenReader : public camera::CameraImageReader {
 public:
  void set_image(std::shared_ptr<camera::CameraImage> image) override {
    this->image_ = std::move(image);
    this->offset_ = 0;
  }
  size_t available() const override { return this->image_ ? this->image_->get_data_length() - this->offset_ : 0; }
  uint8_t *peek_data_buffer() override { return this->image_->get_data_buffer() + this->offset_; }
  void consume_data(size_t consumed) override { this->offset_ += consumed; }
  void return_image() override { this->image_.reset(); }

 protected:
  std::shared_ptr<camera::CameraImage> image_;
  size_t offset_{0};
};

class AtorchScreen : public camera::Camera, public uart::UARTDevice {
 public:
  void setup() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::DATA; }
  void set_tuya(tuya::Tuya *tuya) { this->tuya_ = tuya; }

  /// Зробити знімок: кнопка викликає саме це.
  void capture();

  void add_listener(camera::CameraListener *listener) override { this->listeners_.push_back(listener); }
  camera::CameraImageReader *create_image_reader() override { return new ScreenReader(); }  // NOLINT
  void request_image(camera::CameraRequester requester) override { this->send_ = true; }
  // Під час живого перегляду HA просить наступний кадр одразу після попереднього: те саме двічі не надсилаємо, далі лише нові знімки
  void start_stream(camera::CameraRequester requester) override {
    if (!this->streaming_)
      this->send_ = true;
    this->streaming_ = true;
  }
  void stop_stream(camera::CameraRequester requester) override { this->streaming_ = false; }

 protected:
  enum class State : uint8_t { IDLE, ASKED, RECEIVING };
  void ask_();
  void frame_(const uint8_t *data, uint8_t len);
  void on_part_(const std::vector<uint8_t> &part);
  void stop_(const char *why);

  tuya::Tuya *tuya_{nullptr};
  std::vector<camera::CameraListener *> listeners_;
  std::shared_ptr<ScreenImage> image_;
  std::vector<uint8_t> buffer_;
  uint32_t last_{0};
  uint8_t tries_{0};
  State state_{State::IDLE};
  bool send_{false};
  bool streaming_{false};
};

}  // namespace esphome::atorch_screen
