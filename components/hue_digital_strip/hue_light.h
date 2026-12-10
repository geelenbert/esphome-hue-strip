// SPDX-License-Identifier: MIT
// Whole-strip Hue light output for ESPHome (EXPERIMENTAL, not yet run on hardware).
// All colour math and protocol encoding live in hue-digital-strip.
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "esphome/components/light/light_output.h"
#include "esphome/core/component.h"
#include "hue_strip/esp32_rmt_transport.h"
#include "hue_strip/strip.h"

namespace esphome {
namespace hue_digital_strip {

class HueLightOutput : public light::LightOutput, public Component {
 public:
  void set_pin(int pin) { pin_ = pin; }
  void set_profile(const std::string &id) { profile_id_ = id; }
  void set_color_profile(const std::string &id) { color_profile_id_ = id; }
  void set_num_segments(uint16_t n) { units_ = n; }
  void set_refresh_interval_ms(uint32_t ms) { refresh_ms_ = ms; }
  void set_inverted(bool inv) { inverted_ = inv; }
  void set_mired_range(uint16_t lo, uint16_t hi) { min_mireds_ = lo; max_mireds_ = hi; }
  void set_rmt_symbols(uint16_t n) { rmt_symbols_ = n; }
  void set_tail(const std::vector<uint8_t> &tail) { tail_ = tail; }
  // Test/diagnostics: rebuild transport and strip with other line parameters at runtime
  // (polarity, bit timing, unit count <= the configured num_segments, refresh period).
  bool reconfigure(bool inverted, uint32_t slot_ns, uint32_t t0h_ns, uint32_t t1h_ns, uint16_t units,
                   uint32_t refresh_ms);

  void setup() override;
  void loop() override;
  float get_setup_priority() const override { return setup_priority::HARDWARE; }
  light::LightTraits get_traits() override;
  void write_state(light::LightState *state) override;
  void dump_config() override;

 protected:
  int pin_{-1};
  std::string profile_id_;
  std::string color_profile_id_;
  uint16_t units_{0};
  uint32_t refresh_ms_{20};
  bool inverted_{false};
  uint16_t min_mireds_{153};
  uint16_t max_mireds_{500};
  uint16_t rmt_symbols_{0};
  std::vector<uint8_t> tail_;
  hue_strip::ProtocolProfile protocol_copy_{};
  hue_strip::StripProfile strip_copy_{};
  hue_strip::ColorRequest last_req_{};
  uint16_t max_units_{0};
  size_t frame_cap_{0};
  bool build_(bool log_errors);
  uint32_t last_show_ms_{0};
  bool ready_{false};
  std::unique_ptr<hue_strip::RawPixel[]> pixels_;
  std::unique_ptr<uint8_t[]> frame_;
  std::unique_ptr<hue_strip::Esp32RmtTransport> transport_;
  std::unique_ptr<hue_strip::HueStrip> strip_;
};

}  // namespace hue_digital_strip
}  // namespace esphome
