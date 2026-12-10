// SPDX-License-Identifier: MIT
#include "hue_light.h"

#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace esphome {
namespace hue_digital_strip {

static const char *const TAG = "hue_digital_strip";

void HueLightOutput::setup() {
  const hue_strip::StripProfile *profile = hue_strip::find_strip_profile(profile_id_.c_str());
  if (profile == nullptr) {
    ESP_LOGE(TAG, "Unknown strip profile '%s'", profile_id_.c_str());
    this->mark_failed();
    return;
  }
  if (!tail_.empty()) {
    // Controller-specific tail: private copies of the protocol and strip profile.
    protocol_copy_ = *profile->protocol;
    protocol_copy_.tail = tail_.data();
    protocol_copy_.tail_len = static_cast<uint8_t>(tail_.size());
    strip_copy_ = *profile;
    strip_copy_.protocol = &protocol_copy_;
    profile = &strip_copy_;
  }
  const size_t frame_len = hue_strip::frame_size(*profile->protocol, units_);
  if (frame_len == 0) {
    ESP_LOGE(TAG, "Unsupported number of segments %u", units_);
    this->mark_failed();
    return;
  }
  // Allocated once at setup; no allocation while rendering.
  pixels_.reset(new hue_strip::RawPixel[units_]);
  frame_.reset(new uint8_t[frame_len]);
  hue_strip::Esp32RmtTransport::Config cfg{static_cast<gpio_num_t>(pin_)};
  cfg.invert_out = inverted_;
  if (rmt_symbols_ > 0) cfg.mem_block_symbols = rmt_symbols_;
  transport_.reset(new hue_strip::Esp32RmtTransport(cfg));
  strip_.reset(new hue_strip::HueStrip(*profile, *transport_, units_, pixels_.get(), frame_.get(), frame_len));
  const hue_strip::ColorProfile *cp =
      color_profile_id_.empty() ? profile->color : hue_strip::find_color_profile(color_profile_id_.c_str());
  if (cp != nullptr) color_profile_id_ = cp->id;
  if (cp == nullptr) {
    ESP_LOGE(TAG, "Unknown colour profile '%s'", color_profile_id_.c_str());
    this->mark_failed();
    return;
  }
  strip_->setColorEngine(cp->engine);
  if (!strip_->begin()) {
    ESP_LOGE(TAG, "Transport init failed on GPIO%d", pin_);
    this->mark_failed();
    return;
  }
  ready_ = true;
}

light::LightTraits HueLightOutput::get_traits() {
  auto traits = light::LightTraits();
  traits.set_supported_color_modes({light::ColorMode::RGB, light::ColorMode::COLOR_TEMPERATURE});
  // The calibration table covers 50..1000 mired (hue-strip-research); configurable.
  traits.set_min_mireds(min_mireds_);
  traits.set_max_mireds(max_mireds_);
  return traits;
}

void HueLightOutput::write_state(light::LightState *state) {
  if (!ready_) return;
  const auto &v = state->current_values;
  hue_strip::ColorRequest req;
  if (!v.is_on() || v.get_state() <= 0.0f) {
    req = hue_strip::ColorRequest::Raw(hue_strip::RawPixel{});
  } else if (v.get_color_mode() & light::ColorCapability::COLOR_TEMPERATURE) {
    req = hue_strip::ColorRequest::Mired(static_cast<uint16_t>(v.get_color_temperature() + 0.5f),
                                         v.get_brightness() * v.get_state());
  } else {
    // ESPHome gamma must be disabled (gamma_correct: 1.0): RGB is converted to xy like
    // Home Assistant does, and the measured Hue dimming curve is applied by the engine.
    req = hue_strip::ColorRequest::RGB(static_cast<uint16_t>(v.get_red() * 65535.0f),
                                       static_cast<uint16_t>(v.get_green() * 65535.0f),
                                       static_cast<uint16_t>(v.get_blue() * 65535.0f),
                                       v.get_brightness() * v.get_state());
  }
  bool ok = true;
  for (size_t i = 0; i < strip_->size(); i++) ok = strip_->setColor(i, req) && ok;
  if (!ok) ESP_LOGW(TAG, "Colour profile '%s' does not support the requested mode", color_profile_id_.c_str());
  strip_->show();
  last_show_ms_ = millis();
}

void HueLightOutput::loop() {
  // The original controller refreshes continuously (~50 frames/s observed).
  if (ready_ && millis() - last_show_ms_ >= refresh_ms_) {
    strip_->show();
    last_show_ms_ = millis();
  }
}

void HueLightOutput::dump_config() {
  ESP_LOGCONFIG(TAG, "Hue digital strip (EXPERIMENTAL):");
  ESP_LOGCONFIG(TAG, "  Pin: GPIO%d%s", pin_, inverted_ ? " (inverted)" : "");
  ESP_LOGCONFIG(TAG, "  Profile: %s, colour profile: %s", profile_id_.c_str(), color_profile_id_.c_str());
  ESP_LOGCONFIG(TAG, "  Segments: %u, refresh: %u ms, mired %u-%u", units_, refresh_ms_, min_mireds_, max_mireds_);
  if (!tail_.empty()) ESP_LOGCONFIG(TAG, "  Tail override: %u bytes", static_cast<unsigned>(tail_.size()));
}

}  // namespace hue_digital_strip
}  // namespace esphome
