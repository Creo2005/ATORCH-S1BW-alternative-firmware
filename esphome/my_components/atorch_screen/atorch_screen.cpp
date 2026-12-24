#include "atorch_screen.h"
#include "esphome/core/application.h"
#include "esphome/core/log.h"

namespace esphome::atorch_screen {

static const char *const TAG = "atorch_screen";
static constexpr uint8_t DATAPOINT = 200;      // частини знімка від приладу
static constexpr uint8_t COMMAND = 0x60;       // наші кадри до приладу: 1 = зроби знімок, 2 = частину отримано
static constexpr size_t MAX_SIZE = 40000;      // звичайний знімок має 5..13 КБ
enum Kind : uint8_t { KIND_BEGIN, KIND_DATA, KIND_END, KIND_ABORT };

void AtorchScreen::setup() {
  this->tuya_->register_listener(DATAPOINT, [this](const tuya::TuyaDatapoint &dp) { this->on_part_(dp.value_raw); });
}

void AtorchScreen::dump_config() {
  ESP_LOGCONFIG(TAG, "ATORCH screen: datapoint %u", DATAPOINT);
}

void AtorchScreen::frame_(const uint8_t *data, uint8_t len) {
  uint8_t f[16] = {0x55, 0xAA, 0x00, COMMAND, 0x00, len};
  uint8_t sum = 0;
  for (uint8_t i = 0; i < len; i++)
    f[6 + i] = data[i];
  for (uint8_t i = 0; i < 6 + len; i++)
    sum += f[i];
  f[6 + len] = sum;
  this->write_array(f, 7 + len);
}

void AtorchScreen::ask_() {
  const uint8_t ask = 1;
  this->frame_(&ask, 1);
  this->last_ = App.get_loop_component_start_time();
  this->state_ = State::ASKED;
}

void AtorchScreen::capture() {
  if (this->state_ != State::IDLE)
    return;
  ESP_LOGD(TAG, "Asking for a screenshot");
  this->tries_ = 1;
  this->ask_();
}

void AtorchScreen::stop_(const char *why) {
  ESP_LOGW(TAG, "No screenshot: %s", why);
  this->state_ = State::IDLE;
  std::vector<uint8_t>().swap(this->buffer_);
}

void AtorchScreen::on_part_(const std::vector<uint8_t> &part) {
  if (part.size() < 3)
    return;
  const uint8_t kind = part[0];
  const size_t at = part[1] << 8 | part[2], len = part.size() - 3;
  if (this->state_ == State::IDLE && kind != KIND_END)
    return;  // знімок уже не чекаємо, прилад сам припинить
  this->last_ = App.get_loop_component_start_time();
  switch (kind) {
    case KIND_BEGIN:
      this->state_ = State::RECEIVING;
      this->image_.reset();  // у пам'яті лише один знімок
      this->buffer_.clear();
      this->buffer_.reserve(14000);
      break;
    case KIND_DATA:
      if (at + len > MAX_SIZE) {
        this->stop_("too large");
        return;
      }
      if (this->buffer_.size() < at + len)
        this->buffer_.resize(at + len);
      std::copy(part.begin() + 3, part.end(), this->buffer_.begin() + at);
      break;
    case KIND_END:
      if (this->state_ == State::RECEIVING) {
        if (this->buffer_.size() != at) {
          this->stop_("wrong size");
          return;
        }
        this->image_ = std::make_shared<ScreenImage>(std::move(this->buffer_));
        this->buffer_ = {};
        this->state_ = State::IDLE;
        this->send_ = true;
        ESP_LOGI(TAG, "Screenshot received: %u bytes", (unsigned) at);
      }
      break;
    default:
      this->stop_("stopped by the device (a key, protection or a lost connection)");
      return;
  }
  const uint8_t answer[4] = {2, kind, part[1], part[2]};
  this->frame_(answer, 4);
}

void AtorchScreen::loop() {
  const uint32_t passed = App.get_loop_component_start_time() - this->last_;
  if (this->state_ == State::ASKED && passed > 1500) {
    if (++this->tries_ > 3) {
      this->stop_("the device does not answer, firmware test12 or newer is needed");
    } else {
      this->ask_();
    }
  } else if (this->state_ == State::RECEIVING && passed > 4000) {
    this->stop_("the device went silent");
  }
  if (this->send_ && this->image_) {
    this->send_ = false;
    for (auto *listener : this->listeners_)
      listener->on_camera_image(this->image_);
  }
}

}  // namespace esphome::atorch_screen
