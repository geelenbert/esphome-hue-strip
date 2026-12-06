# ESPHome integration design

Based on ESPHome `dev` at e469eb9 (2026-12-07): `light::LightOutput`
(`get_traits`, `write_state`) and `light::AddressableLight` (8-bit RGBW
`ESPColorAccessor`, `internal_accessor_`/`channel_colors` in esp32_rmt_led_strip).

## Phase 1 — whole-strip light (this repository, EXPERIMENTAL)

`HueLightOutput : LightOutput, Component`, colour modes RGB and
COLOR_TEMPERATURE. Every unit gets the same colour; colour mapping, brightness
curve and protocol encoding come from `hue-digital-strip`. ESPHome gamma must
be disabled (`gamma_correct: 1.0`) so the curve is applied exactly once.
Continuous refresh at 20 ms mirrors the original controller (~50 frames/s
observed); whether the strip needs refresh at all is not yet known.

## Phase 2 — addressable (effects, partitions)

ESPHome's addressable buffer is 8-bit RGBW per LED. Plan: a custom accessor
keeps 8-bit RGB(+W) per unit for effects, and `write_state` maps each unit
through the shared colour engine to 16-bit channels. 16-bit precision is then
only available for non-effect states; to be evaluated against measured low-
brightness behaviour.

## Limitations

- Not compiled with ESPHome yet; no hardware test.
- Hue colour profiles do not exist yet; `generic-rgbcct-experimental` is not Hue colour.
- Requires framework `esp-idf` (uses the library's ESP32 RMT transport).
- ESPHome C++ core is GPLv3, Python is MIT; this component is MIT and links
  against ESPHome at build time like any external component.
