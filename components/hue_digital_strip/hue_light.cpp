// SPDX-License-Identifier: MIT
#include "hue_light.h"

#include "hue_strip/table_engine.h"

#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"

#include <algorithm>

namespace esphome {
namespace hue_digital_strip {

static const char *const TAG = "hue_digital_strip";

std::vector<HueLightOutput *> HueLightOutput::instances_;

HueLightOutput *HueLightOutput::find(light::AddressableLight *light) {
  for (auto *o : instances_)
    if (static_cast<light::AddressableLight *>(o) == light) return o;
  return nullptr;
}

void HueGradientEffect::start() {
  out_ = HueLightOutput::find(this->get_addressable_());
  if (out_ == nullptr) {
    ESP_LOGW(TAG, "hue_gradient '%s' only works on hue_digital_strip lights", scene_);
    return;
  }
  const hue_strip::ColorProfile *cp = out_->color_profile();
  const hue_strip::GradientScene *sc = cp != nullptr ? hue_strip::find_gradient_scene(*cp, scene_) : nullptr;
  if (sc == nullptr) ESP_LOGW(TAG, "No measured gradient scene '%s' for this strip type", scene_);
  out_->set_gradient(sc);
}

void HueGradientEffect::stop() {
  if (out_ != nullptr) out_->set_gradient(nullptr);
  AddressableLightEffect::stop();
}

void HueLightOutput::setup() {
  const hue_strip::StripProfile *profile = hue_strip::find_strip_profile(profile_id_.c_str());
  if (profile == nullptr) {
    ESP_LOGE(TAG, "Unknown strip profile '%s'", profile_id_.c_str());
    this->mark_failed();
    return;
  }
  // Private copies so tail and timing can be overridden per output.
  protocol_copy_ = *profile->protocol;
  if (!tail_.empty()) {
    protocol_copy_.tail = tail_.data();
    protocol_copy_.tail_len = static_cast<uint8_t>(tail_.size());
  }
  strip_copy_ = *profile;
  strip_copy_.protocol = &protocol_copy_;
  const hue_strip::ColorProfile *cp =
      color_profile_id_.empty() ? profile->color : hue_strip::find_color_profile(color_profile_id_.c_str());
  if (cp == nullptr) {
    ESP_LOGE(TAG, "Unknown colour profile '%s'", color_profile_id_.c_str());
    this->mark_failed();
    return;
  }
  color_profile_id_ = cp->id;
  strip_copy_.color = cp;
  max_units_ = units_;
  frame_cap_ = hue_strip::frame_size(protocol_copy_, max_units_);
  if (frame_cap_ == 0) {
    ESP_LOGE(TAG, "Unsupported number of segments %u", units_);
    this->mark_failed();
    return;
  }
  // Allocated once at setup; no allocation while rendering.
  pixels_.reset(new hue_strip::RawPixel[max_units_]);
  frame_.reset(new uint8_t[frame_cap_]);
  RAMAllocator<uint8_t> allocator(RAMAllocator<uint8_t>::ALLOC_INTERNAL);
  if (!accessor_obj_.allocate(allocator, max_units_)) {
    ESP_LOGE(TAG, "Pixel buffer allocation failed");
    this->mark_failed();
    return;
  }
  this->accessor_ = &accessor_obj_;
  instances_.push_back(this);
  last_req_ = hue_strip::ColorRequest::Raw(hue_strip::RawPixel{});
  if (!build_(true)) {
    this->mark_failed();
    return;
  }
  ready_ = true;
}

bool HueLightOutput::build_(bool log_errors) {
  strip_.reset();
  transport_.reset();
  hue_strip::Esp32RmtTransport::Config cfg{static_cast<gpio_num_t>(pin_)};
  cfg.invert_out = inverted_;
  if (rmt_symbols_ > 0) cfg.mem_block_symbols = rmt_symbols_;
  transport_.reset(new hue_strip::Esp32RmtTransport(cfg));
  strip_.reset(new hue_strip::HueStrip(strip_copy_, *transport_, units_, pixels_.get(), frame_.get(), frame_cap_));
  strip_->setColorEngine(strip_copy_.color->engine);
  if (!strip_->begin()) {
    if (log_errors) ESP_LOGE(TAG, "Transport init failed on GPIO%d", pin_);
    return false;
  }
  for (size_t i = 0; i < strip_->size(); i++) strip_->setColor(i, last_req_);
  return true;
}

bool HueLightOutput::reconfigure(bool inverted, uint32_t slot_ns, uint32_t t0h_ns, uint32_t t1h_ns, uint16_t units,
                                 uint32_t refresh_ms) {
  if (!ready_) return false;
  if (units == 0 || units > max_units_ || !(t0h_ns < t1h_ns && t1h_ns < slot_ns)) return false;
  inverted_ = inverted;
  protocol_copy_.timing.slot_ns = slot_ns;
  protocol_copy_.timing.t0h_ns = t0h_ns;
  protocol_copy_.timing.t1h_ns = t1h_ns;
  units_ = units;
  refresh_ms_ = refresh_ms;
  const bool ok = build_(true);
  ESP_LOGI(TAG, "reconfigure GPIO%d: inverted=%d slot=%u t0h=%u t1h=%u units=%u refresh=%u ms -> %s", pin_, inverted ? 1 : 0,
           (unsigned) slot_ns, (unsigned) t0h_ns, (unsigned) t1h_ns, (unsigned) units, (unsigned) refresh_ms,
           ok ? "ok" : "FAILED");
  return ok;
}

light::LightTraits HueLightOutput::get_traits() {
  auto traits = light::LightTraits();
  traits.set_supported_color_modes({light::ColorMode::RGB, light::ColorMode::COLOR_TEMPERATURE});
  // The calibration table covers 50..1000 mired (hue-strip-research); configurable.
  traits.set_min_mireds(min_mireds_);
  traits.set_max_mireds(max_mireds_);
  return traits;
}

void HueLightOutput::update_state(light::LightState *state) {
  light::AddressableLight::update_state(state);
  if (!this->is_effect_active() && this->size() > 0) {
    own_raw_ = (*this)[0].get_raw();
    own_raw_valid_ = true;
  }
}

void HueLightOutput::render_animation_() {
  const uint32_t now = millis();
  float p = anim_len_ms_ > 0 ? static_cast<float>(now - anim_start_ms_) / anim_len_ms_ : 1.0f;
  if (p >= 1.0f) {
    p = 1.0f;
    anim_active_ = false;
  }
  const int n = static_cast<int>(units_);
  const float w = 3.0f;  // soft edge, in segments
  for (int k = 0; k < n; k++) {
    // on : a front moves from the controller (k = 0) to the far end, lighting segments;
    // off: a front darkens segments, from the far end back (default) or from the controller.
    const int pos = (anim_on_ || off_from_controller_) ? k : (n - 1 - k);
    float lv = (p * (n + w) - pos) / w;
    lv = lv < 0 ? 0 : (lv > 1 ? 1 : lv);
    const float level = anim_on_ ? lv : 1.0f - lv;
    hue_strip::ColorRequest r = anim_req_;
    if (level <= 0.0f) {
      r = hue_strip::ColorRequest::Raw(hue_strip::RawPixel{});
    } else {
      r.brightness = anim_req_.brightness * level;
    }
    strip_->setColor(static_cast<size_t>(k), r);
  }
  strip_->show();
  last_show_ms_ = now;
}

void HueLightOutput::write_state(light::LightState *state) {
  if (!ready_) return;
  if (gradient_ != nullptr && this->is_effect_active() && strip_copy_.color != nullptr &&
      strip_copy_.color->gradients != nullptr) {
    // Measured Hue gradient scene, exact 16-bit path.
    const auto &v = state->current_values;
    const float bri = v.is_on() ? v.get_brightness() * v.get_state() : 0.0f;
    const auto *engine = static_cast<const hue_strip::HueTableEngine *>(strip_copy_.color->engine);
    engine->renderGradient(*strip_copy_.color->gradients, *gradient_, bri, pixels_.get(), units_);
    strip_->show();
    last_show_ms_ = millis();
    this->mark_shown_();
    return;
  }
  // Exact path only when the pixels hold what this light's own state wrote; otherwise the
  // pixels came from an effect, a partition, a group or an external source.
  bool uniform = !this->is_effect_active() && own_raw_valid_;
  for (int32_t i = 0; i < this->size() && uniform; i++) uniform = (*this)[i].get_raw() == own_raw_;
  per_pixel_ = !uniform;
  if (per_pixel_) {
    for (int32_t i = 0; i < this->size(); i++) {
      const Color c = (*this)[i].get_raw();  // colour-corrected: includes the light brightness
      const uint8_t m = std::max(c.r, std::max(c.g, c.b));
      hue_strip::ColorRequest r;
      if (m == 0) {
        r = hue_strip::ColorRequest::Raw(hue_strip::RawPixel{});
      } else {
        r = hue_strip::ColorRequest::RGB(static_cast<uint16_t>(c.r * 65535u / m), static_cast<uint16_t>(c.g * 65535u / m),
                                         static_cast<uint16_t>(c.b * 65535u / m), m / 255.0f);
      }
      strip_->setColor(static_cast<size_t>(i), r);
    }
    strip_->show();
    last_show_ms_ = millis();
    this->mark_shown_();
    return;
  }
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
  // Power animation, triggered by the TARGET state (remote values): on -> segments light up
  // one after another from the controller end; off -> they go dark from the far end back.
  // During the animation the light's own fade is not shown (use a transition <= the animation).
  const bool on_now = v.is_on() && v.get_state() > 0.0f;
  const bool on_target = state->remote_values.is_on();
  if (anim_len_ms_ > 0) {
    if (on_now && req.mode != hue_strip::ColorMode::kRaw && !(anim_active_ && !anim_on_)) {
      anim_req_ = req;  // latest colour while on (used by the off animation)
      if (on_target) {
        const auto &t = state->remote_values;
        anim_req_.brightness = t.get_brightness();  // animate to the target brightness
      }
    }
    if (on_target != was_on_) {
      anim_on_ = on_target;
      anim_active_ = true;
      anim_start_ms_ = millis();
      if (on_target && req.mode == hue_strip::ColorMode::kRaw) {
        // switched on from off: current values are still dark, take colour from the target
        const auto &t = state->remote_values;
        if (t.get_color_mode() & light::ColorCapability::COLOR_TEMPERATURE) {
          anim_req_ = hue_strip::ColorRequest::Mired(static_cast<uint16_t>(t.get_color_temperature() + 0.5f), t.get_brightness());
        } else {
          anim_req_ = hue_strip::ColorRequest::RGB(static_cast<uint16_t>(t.get_red() * 65535.0f),
                                                   static_cast<uint16_t>(t.get_green() * 65535.0f),
                                                   static_cast<uint16_t>(t.get_blue() * 65535.0f), t.get_brightness());
        }
      }
    }
    was_on_ = on_target;
  }
  if (anim_active_) {
    render_animation_();
    this->mark_shown_();
    return;
  }
  last_req_ = req;
  bool ok = true;
  for (size_t i = 0; i < strip_->size(); i++) ok = strip_->setColor(i, req) && ok;
  if (!ok) ESP_LOGW(TAG, "Colour profile '%s' does not support the requested mode", color_profile_id_.c_str());
  strip_->show();
  last_show_ms_ = millis();
  this->mark_shown_();
}

void HueLightOutput::loop() {
  if (ready_ && anim_active_) {
    render_animation_();
    return;
  }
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
