# esphome-hue-strip

ESPHome external component for digitally addressable Philips Hue LED strips
(OmniGlow, Flux), built on the shared library
[hue-digital-strip](https://github.com/geelenbert/hue-digital-strip).

> **Independent community project**, not affiliated with or endorsed by Philips Hue or
> Signify. **Experimental, verified on hardware:** a Gledopto GL-C-017WL-D drives a Hue
> Flux strip with frames bit-identical to the genuine controller's calibration. Its power
> draw matches the genuine controller per colour within the meter's resolution
> ([docs/hardware-tests.md](docs/hardware-tests.md)).

## What you get

- **Hue colours:** xy and RGB from Home Assistant, plus colour temperature, go through
  the **calibration table measured on genuine Hue controllers** for the strip type. The
  dimming curve and the brightness clamp are applied exactly as the original controller
  does it, at 16-bit precision.
- **Addressable:** one ESPHome pixel per strip segment. All ESPHome effects work, both
  the whole-strip ones (`pulse`, `flicker`, `strobe`, `random`) and the per-segment
  ones (`addressable_rainbow`, `addressable_color_wipe`, `addressable_scan`,
  `addressable_twinkle`, `addressable_fireworks`, `addressable_flicker`, ...). So do
  `partition` lights and external pixel sources (`e131`, `wled`).
- **Hue gradient scenes:** the `hue_gradient` effect replays the 75 built-in Hue scenes
  ("blossom", "tokyo", ...), as captured from genuine controllers, scaled to your strip
  length.
- With a single colour and no effect, the exact 16-bit path is used. Effects and
  partitions run per segment at ESPHome's 8 bits per colour.

## Configuration

```yaml
external_components:
  - source: github://geelenbert/esphome-hue-strip@<commit or tag>   # pin it
    components: [hue_digital_strip]

esp32:
  board: esp32dev
  framework:
    type: esp-idf          # required (RMT driver)

light:
  - platform: hue_digital_strip
    name: "OmniGlow"
    pin: GPIO16
    profile: hue-omniglow  # or hue-flux
    num_segments: 9        # strip length / segment length (OmniGlow 12.5 cm, Flux 16.6 cm)
    gamma_correct: 1.0     # required: the Hue dimming curve is applied by the table
    default_transition_length: 400ms   # Hue default
    effects:
      - pulse:
      - addressable_rainbow:
      - hue_gradient:
          name: "Hue: Blossom"
          scene: blossom
```

| Option | Default | Meaning |
|---|---|---|
| `profile` | required | `hue-omniglow` or `hue-flux` (calibration table + segment length) |
| `num_segments` | required | number of cuttable segments on the strip |
| `tail` | profile tail | 6-byte frame tail as hex. Controller-specific; for example `034d34dd7408` (Flux controller) |
| `min_mireds` / `max_mireds` | 153 / 500 | colour temperature range offered (the table covers 50–1000) |
| `rmt_symbols` | chip minimum | RMT memory per channel; use 128 for several strips on a classic ESP32 |
| `refresh_interval` | 20ms | frame repeat interval (the genuine controller sends ~50 frames/s) |
| `inverted` | false | invert the output (only for an inverting level shifter) |
| `color_profile` | from profile | override the colour table (for experiments) |

**Pin the component to a commit.** It pins the library to an exact commit itself, so a
pinned component gives a reproducible build. With `@main` and the default cache, ESPHome
may keep building an older version.

## Group light, presets, power animation

- **`power_animation: wipe`** (on a strip): on switch-on, the segments light up one after
  another from the controller end; on switch-off they go dark from the far end back.
  Length: `power_animation_length` (default 1 s). Keep `default_transition_length` at or
  below it.
- **Hue default colour:** use `initial_state` (2700 K = 366 mireds, 100 %) to start like a
  Hue light when no state is restored.
- **`hue_strip_group`** (a separate component in this repo) is one light that drives
  several strips:
  - Every change (on/off, brightness, colour, colour temperature) goes to all members.
  - Each member has a `balance`: its relative brightness at full group brightness.
  - `stagger` switches the members on first-to-last and off last-to-first.
  - Presets can be a template `select` whose `set_action` sets the group. Do not use
    `on_value`: it would also run at boot.

```yaml
external_components:
  - source: github://geelenbert/esphome-hue-strip@<commit>
    components: [hue_digital_strip, hue_strip_group]
light:
  - platform: hue_digital_strip
    id: top
    name: "Top"
    pin: GPIO16
    profile: hue-omniglow
    num_segments: 9
    gamma_correct: 1.0
    power_animation: wipe
    initial_state: {color_mode: color_temperature, color_temperature: 366 mireds, brightness: 100%}
  # ... more strips ...
  - platform: hue_strip_group
    name: "All strips"
    members:
      - {id: top, balance: 73%}
      - {id: bottom, balance: 100%}
    stagger: 150ms
    default_transition_length: 800ms
```

## Hardware notes

- **DATA:** 5 V logic, non-inverted (idle low), common ground. Never drive DATA together
  with an original Hue controller.
- **Segment count must match the strip.** A strip longer than `num_segments` takes the
  6-byte tail as colour data for the next segment, which then stays lit.
- **Gledopto GL-C-017WL-D:**
  - Outputs on GPIO16, 12, 4 and 2.
  - The strip supply is switched by **GPIO18 (high = on)**. Add a GPIO switch with
    `restore_mode: ALWAYS_ON`, or the strips stay dark.
  - Full example: [examples/gledopto-gl-c-017wl-d-omniglow.yaml](examples/gledopto-gl-c-017wl-d-omniglow.yaml).
- **Long frames:** without DMA, very long frames (80 units) occasionally glitch on a
  classic ESP32. Strips up to 24 segments were clean.

## How the colours are made

See [hue-strip-research / docs/colour-model.md](https://github.com/geelenbert/hue-strip-research/blob/main/docs/colour-model.md):
the measured tables, dimming curves, brightness clamp, colour temperature and
gradients, with figures.

Design notes: [docs/design.md](docs/design.md). License: MIT.
