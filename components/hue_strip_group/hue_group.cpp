// SPDX-License-Identifier: MIT
#include "hue_group.h"

#include "esphome/core/log.h"

namespace esphome {
namespace hue_strip_group {

static const char *const TAG = "hue_strip_group";

light::LightTraits HueStripGroup::get_traits() {
  auto traits = light::LightTraits();
  traits.set_supported_color_modes({light::ColorMode::RGB, light::ColorMode::COLOR_TEMPERATURE});
  traits.set_min_mireds(min_mireds_);
  traits.set_max_mireds(max_mireds_);
  return traits;
}

void HueStripGroup::setup_state(light::LightState *state) {
  state_ = state;
  state->add_remote_values_listener(this);
}

void HueStripGroup::loop() {
  if (!running_) {
    running_ = true;
    if (pending_) {
      pending_ = false;
      this->on_light_remote_values_update();
    }
  }
}

void HueStripGroup::on_light_remote_values_update() {
  if (state_ == nullptr) return;
  if (!running_) {
    pending_ = true;  // boot: members are not set up yet
    return;
  }
  const light::LightColorValues v = state_->remote_values;  // target state
  const uint32_t tl = state_->get_default_transition_length();
  const bool on = v.is_on();
  const bool switching = on != last_on_;
  last_on_ = on;
  const size_t n = members_.size();
  for (size_t i = 0; i < n; i++) {
    // stagger only when switching on/off; colour/brightness changes go to all at once
    const size_t order = (on || off_same_order_) ? i : (n - 1 - i);
    const uint32_t delay = (switching && stagger_ms_ > 0) ? order * stagger_ms_ : 0;
    if (delay == 0) {
      forward_(i, v, tl);
    } else {
      static const char *const NAMES[] = {"m0", "m1", "m2", "m3", "m4", "m5", "m6", "m7",
                                          "m8", "m9", "m10", "m11", "m12", "m13", "m14", "m15"};
      if (i < 16) {
        this->set_timeout(NAMES[i], delay, [this, i, v, tl]() { this->forward_(i, v, tl); });
      } else {
        forward_(i, v, tl);
      }
    }
  }
}

void HueStripGroup::forward_(size_t index, const light::LightColorValues &v, uint32_t transition_ms) {
  const Member &m = members_[index];
  auto call = m.light->make_call();
  call.set_state(v.is_on());
  call.set_transition_length(transition_ms);
  if (v.is_on()) {
    float b = v.get_brightness() * m.balance;
    call.set_brightness(b < 0.004f ? 0.004f : (b > 1.0f ? 1.0f : b));
    if (v.get_color_mode() & light::ColorCapability::COLOR_TEMPERATURE) {
      call.set_color_mode_if_supported(light::ColorMode::COLOR_TEMPERATURE);
      call.set_color_temperature(v.get_color_temperature());
    } else {
      call.set_color_mode_if_supported(light::ColorMode::RGB);
      call.set_red(v.get_red());
      call.set_green(v.get_green());
      call.set_blue(v.get_blue());
    }
  }
  call.perform();
}

void HueStripGroup::dump_config() {
  ESP_LOGCONFIG(TAG, "Hue strip group: %u members, stagger %u ms", static_cast<unsigned>(members_.size()),
                static_cast<unsigned>(stagger_ms_));
  for (const auto &m : members_) ESP_LOGCONFIG(TAG, "  member balance %.2f", m.balance);
}

}  // namespace hue_strip_group
}  // namespace esphome
