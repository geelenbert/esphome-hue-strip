# esphome-hue-strip

ESPHome external component for digitally addressable Philips Hue LED strips
(OmniGlow, Flux), built on the shared library
[hue-digital-strip](https://github.com/geelenbert/hue-digital-strip).

> **Independent community project**, not affiliated with or endorsed by
> Philips Hue or Signify. **Status: EXPERIMENTAL and UNTESTED** — not yet
> compiled with ESPHome, never run on hardware, and Hue colour profiles do not
> exist yet.

```yaml
external_components:
  - source: { type: git, url: https://github.com/geelenbert/esphome-hue-strip, ref: main }
light:
  - platform: hue_digital_strip
    name: "Hue OmniGlow"
    pin: GPIO2
    profile: hue-omniglow
    num_segments: 24
    gamma_correct: 1.0
```

See [docs/design.md](docs/design.md) and `examples/`. Electrical: 5 V logic on
DATA via a level shifter; never drive DATA together with an original controller.

License: MIT.
