# Design

Targets ESPHome 2026.11 (ESP-IDF framework). Two external components live in this
repository:
- `hue_digital_strip`: the strip light;
- `hue_strip_group`: a group light that drives several strip lights.

## hue_digital_strip

`HueLightOutput : light::AddressableLight`. There is one ESPHome pixel per strip segment.
The pixel buffer is an 8-bit RGB `CorrectedBufferColorAccessor`, allocated once in
`setup()`.

`write_state()` picks one of three paths:

| Path | When | Source of the colour | Precision |
|---|---|---|---|
| exact | the pixels equal what the light's own state wrote (`update_state` records it) and no effect runs | `LightState::current_values`: RGB → xy, or colour temperature, plus brightness | 16-bit, measured table |
| gradient | `hue_gradient` effect active | measured scene frames (library `renderGradient`), resampled, dimmed per channel | 16-bit |
| per segment | any other effect, a partition, a group or an external source wrote the pixels | 8-bit RGB per segment → xy + brightness | 8-bit input, table output |

Other design points:
- **Transitions** of uniform colours use `LightTransitionTransformer`, interpolating the
  light values rather than 8-bit pixels. They therefore stay on the exact path.
- **Power animation** (`wipe`) is triggered by the *target* state (`remote_values`), not
  the current one. It is rendered in `loop()` until it finishes, and the light's own fade
  is not shown meanwhile.
- **Refresh:** the frame is re-sent every `refresh_interval` (20 ms), matching the genuine
  controller's ~50 frames/s.
- **Tail and timing:** each output has private copies of the protocol and strip profiles,
  so `tail` can be overridden. `reconfigure()` changes polarity, bit timing, unit count
  and refresh at runtime; it is meant for diagnostics.
- **Library version:** the library is pinned to an exact commit in `light.py`
  (`HUE_STRIP_LIB_REF`). Bump it together with profile updates.

## hue_strip_group

`HueStripGroup : light::LightOutput, Component, light::LightRemoteValuesListener`. The
group has no hardware of its own:
- **Forwarding:** every change of the group's *target* values is forwarded to the
  members, via `make_call()` with the group's default transition. Brightness is
  multiplied by each member's `balance`.
- **Stagger:** switching on/off is staggered by `stagger` (`off_order`: `reverse` or
  `same`). Colour and brightness changes go to all members at once.
- **Boot:** nothing is forwarded until the main loop runs. During setup the members are
  not ready, and controlling them then caused restart loops.
- **One direction only:** changing a member directly does not update the group's state.

## Limits

- **Effects** use ESPHome's 8 bits per colour per segment.
- **Long frames** (80 units) can glitch on a classic ESP32 without DMA. Strips up to 24
  segments are clean.
- **Gradient scenes** were measured on 24-segment strips. Other lengths are resampled;
  how the genuine controller fills other lengths has not been measured yet.
- **Licence:** the ESPHome C++ core is GPLv3 and its Python part is MIT. This component
  is MIT and links against ESPHome at build time, like any external component.
