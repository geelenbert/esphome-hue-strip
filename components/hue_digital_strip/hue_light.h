// SPDX-License-Identifier: MIT
// Hue light output for ESPHome (EXPERIMENTAL). Addressable: one ESPHome pixel per strip
// segment, so addressable effects, partitions and external pixel sources work.
//   - whole strip one colour, no effect: exact path from the light state (16-bit,
//     RGB or colour temperature through the measured Hue calibration table);
//   - otherwise (effects, partitions): per segment, the 8-bit RGB pixel is converted to
//     xy + brightness and mapped through the same table.
// All colour math and protocol encoding live in hue-digital-strip.
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "esphome/components/light/addressable_light.h"
#include "esphome/components/light/addressable_light_effect.h"
#include "esphome/components/light/transformers.h"
#include "esphome/core/component.h"
#include "esphome/core/helpers.h"
#include "hue_strip/esp32_rmt_transport.h"
#include "hue_strip/strip.h"

namespace esphome {
namespace hue_digital_strip {

class HueLightOutput : public light::AddressableLight {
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
  void set_power_animation(uint32_t length_ms) { anim_len_ms_ = length_ms; }
  void set_power_off_from_controller(bool v) { off_from_controller_ = v; }
  // Records the colour the light state itself wrote, to tell it apart from pixels set by
  // partitions, groups or external sources.
  void update_state(light::LightState *state) override;
  // Test/diagnostics: rebuild transport and strip with other line parameters at runtime
  // (polarity, bit timing, unit count <= the configured num_segments, refresh period).
  // Measured Hue gradient scene to render (nullptr = none); used by HueGradientEffect.
  void set_gradient(const hue_strip::GradientScene *scene) { gradient_ = scene; }
  const hue_strip::ColorProfile *color_profile() const { return strip_copy_.color; }
  // The HueLightOutput behind an addressable light, or nullptr if it is another light type.
  static HueLightOutput *find(light::AddressableLight *light);
  bool reconfigure(bool inverted, uint32_t slot_ns, uint32_t t0h_ns, uint32_t t1h_ns, uint16_t units,
                   uint32_t refresh_ms);

  void setup() override;
  void loop() override;
  float get_setup_priority() const override { return setup_priority::HARDWARE; }
  light::LightTraits get_traits() override;
  void write_state(light::LightState *state) override;
  void dump_config() override;
  int32_t size() const override { return units_; }
  void clear_effect_data() override { accessor_obj_.clear_effect_data(max_units_); }
  // Whole-strip transitions run on the light values (exact path), not on 8-bit pixels.
  std::unique_ptr<light::LightTransformer> create_default_transition() override {
    return make_unique<light::LightTransitionTransformer>();
  }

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
  light::CorrectedBufferColorAccessor accessor_obj_{nullptr, nullptr, {0, 1, 2}, &this->correction_};
  bool per_pixel_{false};
  const hue_strip::GradientScene *gradient_{nullptr};
  Color own_raw_{};
  bool own_raw_valid_{false};
  // power on/off animation ("wipe")
  uint32_t anim_len_ms_{0};
  uint32_t anim_start_ms_{0};
  bool anim_active_{false};
  bool anim_on_{false};
  bool off_from_controller_{false};
  bool was_on_{false};
  hue_strip::ColorRequest anim_req_{};
  void render_animation_();
  static std::vector<HueLightOutput *> instances_;
};

// Renders a measured Hue gradient scene (exact 16-bit path, scaled by the light brightness).
class HueGradientEffect : public light::AddressableLightEffect {
 public:
  explicit HueGradientEffect(const char *name) : AddressableLightEffect(name) {}
  void set_scene(const char *scene) { scene_ = scene; }
  void start() override;
  void stop() override;
  void apply(light::AddressableLight &it, const Color &current_color) override { it.schedule_show(); }

 protected:
  const char *scene_{""};
  HueLightOutput *out_{nullptr};
};

}  // namespace hue_digital_strip
}  // namespace esphome
