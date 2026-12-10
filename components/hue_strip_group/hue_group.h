// SPDX-License-Identifier: MIT
// One light that drives several lights (e.g. hue_digital_strip strips) together.
// Every change of the group's target state (on/off, brightness, colour, colour temperature)
// is forwarded to the members with the group's transition length. Each member keeps a
// relative brightness ("balance"); members switch on first-to-last and off last-to-first
// with an optional stagger. The group itself has no hardware.
#pragma once

#include <vector>

#include "esphome/components/light/light_output.h"
#include "esphome/components/light/light_state.h"
#include "esphome/core/component.h"

namespace esphome {
namespace hue_strip_group {

class HueStripGroup : public light::LightOutput, public Component, public light::LightRemoteValuesListener {
 public:
  void add_member(light::LightState *member, float balance) { members_.push_back({member, balance}); }
  void set_stagger_ms(uint32_t ms) { stagger_ms_ = ms; }
  void set_off_same_order(bool v) { off_same_order_ = v; }
  void set_mired_range(uint16_t lo, uint16_t hi) { min_mireds_ = lo; max_mireds_ = hi; }

  light::LightTraits get_traits() override;
  void setup_state(light::LightState *state) override;
  void write_state(light::LightState *state) override {}
  void on_light_remote_values_update() override;
  void dump_config() override;
  void loop() override;
  float get_setup_priority() const override { return setup_priority::DATA; }

 protected:
  struct Member {
    light::LightState *light;
    float balance;
  };
  void forward_(size_t index, const light::LightColorValues &v, uint32_t transition_ms);

  light::LightState *state_{nullptr};
  std::vector<Member> members_;
  uint32_t stagger_ms_{0};
  bool off_same_order_{false};
  uint16_t min_mireds_{153};
  uint16_t max_mireds_{500};
  bool last_on_{false};
  bool running_{false};   // forward only once the main loop runs (members fully set up)
  bool pending_{false};
};

}  // namespace hue_strip_group
}  // namespace esphome
