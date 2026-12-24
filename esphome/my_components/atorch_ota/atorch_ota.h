#pragma once
#include "esphome/core/component.h"
#include "esphome/core/helpers.h"
#include "esphome/components/uart/uart.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/components/socket/socket.h"
#include "esphome/components/sha256/sha256.h"

namespace esphome::atorch_ota {
class SilentBus final : public uart::UARTComponent {
 public:
  void write_array(const uint8_t *,size_t) override {}
  bool peek_byte(uint8_t *) override {return false;}
  bool read_array(uint8_t *,size_t) override {return false;}
  size_t available() override {return 0;}
  uart::UARTFlushResult flush() override {return uart::UARTFlushResult::UART_FLUSH_RESULT_FAILED;}
  void check_logger_conflict() override {}
#ifdef USE_UART_LOAD_SETTINGS
  void load_settings(bool) override {}
#endif
};
class AtorchOTA : public Component {
 public:
  void configure(uart::UARTComponent *bus,uart::UARTDevice *tuya,uart::UARTDevice *screen,
                 const char *host) {
    bus_=bus; tuya_=tuya; screen_=screen; host_=host;
  }
  void set_entities(sensor::Sensor *pct,text_sensor::TextSensor *state,text_sensor::TextSensor *result){
    pct_=pct; state_=state; result_=result;
  }
  void setup() override;
  void loop() override;
  void begin(const char *metadata);
  bool active() const {return phase_!=IDLE;}
 protected:
  static constexpr unsigned SIZE=528384, BLOCK=256, COUNT=2064;
  enum Phase { IDLE, CONNECTING, REQUEST, HEADERS, BODY, DRAIN, IDENTIFY, OFF_WAIT,
               OFF_QUERY, REBOOT_WAIT, LOADER, ERASE, ACK, FINAL_WAIT, CHECK, RELEASE };
  Phase phase_{IDLE};
  unsigned uart_count_{}, after_tx_{}, last_cmd_{}, last_tx_{}, frames_{};
  unsigned tx_len_{}, retries_{}, resent_total_{};

  uint32_t rx_at_{}, tx_at_{};
  uint32_t since_{}, last_{}, probe_{};
  unsigned pos_{}, ack_{}, have_{}, rxlen_{}, line_len_{}, total_headers_{}, sent_{}, req_len_{};
  int progress_{-1};
  unsigned hello_{};
  uint32_t hello_at_{};
  bool locked_{}, second_{}, length_{}, first_line_{}, off_{}, final_{}, mode_off_{};
  bool controlled_{}, no_timer_{};
  const char *host_{}; char path_[96]{}, hash_[65]{};
  uart::UARTComponent *bus_{};
  uart::UARTDevice *tuya_{}, *screen_{};
  SilentBus silent_;
  sensor::Sensor *pct_{};
  text_sensor::TextSensor *state_{}, *result_{};
  std::unique_ptr<socket::Socket> sock_;
  sha256::SHA256 digest_;
  HighFrequencyLoopRequester fast_;
  uint8_t tx_[267]{}, rx_[716]{};
  char line_[512]{};
  void step(Phase phase,const char *msg=nullptr);
  void done(const char *msg);
  void progress(unsigned pct);
  void open_file(bool second);
  void http();
  bool header();
  void send(uint8_t cmd,const uint8_t *payload=nullptr,unsigned size=0);
  void receive();
  void frame(uint8_t cmd,uint8_t *payload,unsigned size);
  void erase();
  void finish();
  void hello();
};
}
