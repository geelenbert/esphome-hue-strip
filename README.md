# esphome-hue-strip

[![ci](https://github.com/geelenbert/esphome-hue-strip/actions/workflows/ci.yml/badge.svg)](https://github.com/geelenbert/esphome-hue-strip/actions/workflows/ci.yml)

ESPHome component that drives **Philips Hue OmniGlow and Flux lightstrips** without the
Hue controller. A Hue strip on any ESP32 then shows the colours and brightness of the
genuine controller, plus everything ESPHome and Home Assistant can do on top.

> Independent community project, not affiliated with or endorsed by Philips Hue or
> Signify. Experimental, but verified on hardware (see [Verification](#verification)).

## In short

- **Real Hue colours.** Every colour, colour temperature and brightness goes through the
  calibration **measured on genuine Hue controllers** for that strip type. That means
  about 45 000 measured states, the per-channel dimming curves and the brightness clamp.
  - Frames are bit-identical to what the Hue calibration produces.
  - The power draw per colour matches the genuine controller.
- **Per segment.** Each cuttable strip segment is one ESPHome pixel (12.5 cm OmniGlow,
  16.6 cm Flux). That enables all ESPHome effects, partitions and external pixel sources.
- **Hue gradient scenes.** All 75 built-in Hue scenes ("blossom", "tokyo", ...) as
  captured from the genuine controllers.
- **Group light and presets.** One light for several strips, with a fixed brightness
  balance, staggered switching and Hue-like presets.
- **Power animation.** Segments light up one after another when switched on, and go dark
  in sequence when switched off.

## How it works

```mermaid
flowchart LR
  HA[Home Assistant<br/>light / select] -- ESPHome API --> LS[ESPHome LightState<br/>transitions, effects]
  LS --> C[hue_digital_strip<br/>this component]
  C --> L[hue-digital-strip library<br/>calibration table + protocol]
  L --> RMT[ESP32 RMT<br/>1.25 µs per bit]
  RMT --> LVL[5 V level shifter<br/>e.g. Gledopto output]
  LVL --> S[Hue strip<br/>1 unit = 1 segment]
```

Every frame holds one 10-byte unit per segment, with five 16-bit channels (R, G, B and two
whites), followed by a 6-byte tail. The colour maths lives in the shared library
[hue-digital-strip](https://github.com/geelenbert/hue-digital-strip). This component
connects it to ESPHome.

### Three ways a colour reaches the strip

```mermaid
flowchart TD
  A[light state changes] --> B{what is active?}
  B -- one colour, no effect --> E[exact path<br/>xy / colour temperature + brightness<br/>16-bit, measured table]
  B -- hue_gradient effect --> G[gradient path<br/>measured scene frames, resampled<br/>to the segment count, 16-bit]
  B -- other effect / partition / group pixels --> P[per-segment path<br/>8-bit RGB per segment<br/>→ xy → measured table]
  E --> F[frame → RMT]
  G --> F
  P --> F
```

The exact path is what you get in daily use: a colour or colour temperature from Home
Assistant, including transitions. ESPHome effects work with 8 bits per colour per
segment. Each segment still goes through the Hue calibration, but at very low brightness
the colours are slightly less precise.

### What the calibration looks like

Measured on genuine controllers
([details and more figures](https://github.com/geelenbert/hue-strip-research/blob/main/docs/colour-model.md)):

![dimming curves](https://raw.githubusercontent.com/geelenbert/hue-strip-research/main/docs/figures/dimming-curves.svg)

- **Brightness:** each channel has a fixed dimming curve, roughly (b/254)².
- **Clamp:** when a channel would exceed its maximum, the whole frame freezes instead of
  clipping one channel.
- **Colour temperature:** has its own table.
- **Colour (CIE xy):** comes from a table on a 0.005 grid.

There is no simple formula: the overall level per colour is factory calibration, which
is why the data ships as tables.

## Quick start

```yaml
esp32:
  board: esp32dev
  framework:
    type: esp-idf                  # required

external_components:
  - source: github://geelenbert/esphome-hue-strip@<commit>   # pin a commit
    components: [hue_digital_strip]

light:
  - platform: hue_digital_strip
    name: "Lightstrip"
    pin: GPIO16
    profile: hue-flux              # or hue-omniglow
    num_segments: 18               # strip length / segment length
    gamma_correct: 1.0             # required
```

| Strip | Segment | Example lengths |
|---|---|---|
| `hue-omniglow` | 12.5 cm | 112.5 cm = 9, 237.5 cm = 19, 3 m = 24 |
| `hue-flux` | 16.6 cm | 3 m = 18, 4 m = 24 |

Examples:
- [`examples/basic-single-strip.yaml`](examples/basic-single-strip.yaml): one strip.
- [`examples/kitchen-gledopto-4-omniglow.yaml`](examples/kitchen-gledopto-4-omniglow.yaml):
  a real installation with every feature (four OmniGlow strips, group, presets,
  animation).

## Features

### Effects

The usual ESPHome effects all work:
- **Whole strip:** `pulse`, `flicker`, `strobe`, `random`, `lambda`.
- **Per segment:** `addressable_rainbow`, `addressable_color_wipe`, `addressable_scan`,
  `addressable_twinkle`, `addressable_random_twinkle`, `addressable_fireworks`,
  `addressable_flicker`, `addressable_lambda`.
- **External sources:** `e131` and `wled` (for LedFx, Hyperion, xLights and the like).

### Hue gradient scenes

```yaml
    effects:
      - hue_gradient:
          name: "Hue: Blossom"
          scene: blossom        # one of the 75 Hue scenes
```

- **Source:** the scenes are the frames the genuine controllers sent (24 segments, per
  strip type). They are resampled to your segment count and dimmed per channel with the
  measured curves.
- **Accuracy:** at 24 segments the frames are exact. At other lengths they follow the
  same profile evenly spread over the strip.

### Hue default colour

```yaml
    initial_state:
      color_mode: color_temperature
      color_temperature: 366 mireds   # 2700 K
      brightness: 100%
```

### Power animation

```yaml
    power_animation: wipe
    power_animation_length: 1s
    power_off_direction: from_controller   # or from_end (default)
```

![power animation](docs/figures/power-animation.svg)

### Group light and presets

`hue_strip_group` is one light that drives several strips:
- Each strip keeps its own **balance**: its brightness relative to the brightest strip
  at full group brightness.
- Dimming the group scales them all in the same ratio.
- Colour and colour temperature go to all strips at once.
- With `stagger` the strips switch one after another.

```yaml
external_components:
  - source: github://geelenbert/esphome-hue-strip@<commit>
    components: [hue_digital_strip, hue_strip_group]

light:
  - platform: hue_strip_group
    id: kitchen
    name: "Kitchen"
    members:
      - {id: kk_top, balance: 73%}
      - {id: kk_mid_top, balance: 24%}
      - {id: kk_mid, balance: 38%}
      - {id: kk_bottom, balance: 100%}
    stagger: 150ms
    off_order: same          # switch off top to bottom too (default: reverse)
```

```mermaid
gantt
  title Switching the group on (stagger 150 ms, wipe 1 s per strip)
  dateFormat x
  axisFormat %L ms
  section Top
  wipe :0, 1000
  section Mid Top
  wipe :150, 1150
  section Mid
  wipe :300, 1300
  section Bottom
  wipe :450, 1450
```

Presets work best as a template `select`. Use `set_action`, not `on_value`: `on_value`
also runs at boot, before the lights are ready.

```yaml
select:
  - platform: template
    name: "Kitchen preset"
    optimistic: true
    options: ["Balance", "Hue default", "Bright", "Relax", "Night light"]
    set_action:
      - lambda: |-
          static const char *const NAMES[] = {"Balance", "Hue default", "Bright", "Relax", "Night light"};
          static const float MIRED[] = {500, 366, 233, 447, 500};
          static const float BRI[]   = {0.37f, 1.0f, 1.0f, 0.56f, 0.02f};
          for (int i = 0; i < 5; i++) if (x == NAMES[i]) {
            auto call = id(kitchen).turn_on();
            call.set_color_mode(ColorMode::COLOR_TEMPERATURE);
            call.set_color_temperature(MIRED[i]);
            call.set_brightness(BRI[i]);
            call.set_transition_length(1000);
            call.perform();
          }
```

## Options

**`platform: hue_digital_strip`**

| Option | Default | Meaning |
|---|---|---|
| `pin` | required | data output GPIO |
| `profile` | required | `hue-omniglow` or `hue-flux` |
| `num_segments` | required | segments on the strip; must match the strip |
| `gamma_correct` | (set `1.0`) | required, the table applies the Hue curve |
| `tail` | profile | 6-byte frame tail as hex; controller-specific, e.g. `034d34dd7408` |
| `power_animation` | `none` | `wipe` = segment-by-segment on/off animation |
| `power_animation_length` | `1s` | duration of the animation |
| `power_off_direction` | `from_end` | `from_controller`: switch-off runs the same way as switch-on |
| `min_mireds` / `max_mireds` | 153 / 500 | colour temperature range offered (table: 50–1000) |
| `rmt_symbols` | chip minimum | RMT memory per channel; 128 for several strips on a classic ESP32 |
| `refresh_interval` | `20ms` | frame repeat (the genuine controller sends ~50 frames/s) |
| `inverted` | `false` | only for an inverting level shifter |

**`platform: hue_strip_group`**

| Option | Default | Meaning |
|---|---|---|
| `members` | required | list of `{id, balance}`; balance = relative brightness |
| `stagger` | `0ms` | delay between members when switching on/off |
| `off_order` | `reverse` | `same` = switch off in the same order as on |
| `min_mireds` / `max_mireds` | 153 / 500 | colour temperature range |

## Hardware

- **DATA:** 5 V logic, not inverted (idle low), with a common ground. Never connect a
  strip to the Hue controller and to this ESP at the same time.
- **Gledopto GL-C-017WL-D** (ESP32, 4 outputs):
  - Data on GPIO16, 12, 4 and 2.
  - **GPIO18 switches the supply of all outputs (high = on).** Add a GPIO switch with
    `restore_mode: ALWAYS_ON`, or the strips stay dark.
- **Power supply:** Hue strips run on 24 V. Measured at most ~1.7 W per segment (mains
  side, OmniGlow at neutral white and full brightness). Example: 46 segments → ~80 W,
  so use a 24 V supply of 100 W. Effects cannot exceed this, because every colour goes
  through the table.

## Troubleshooting

| Symptom | Cause / fix |
|---|---|
| Strip stays dark, frames are fine | The board switches the strip supply (Gledopto: GPIO18 high) |
| One extra segment stays lit | `num_segments` is smaller than the strip: the tail lands in the next segment |
| New options "not allowed" | ESPHome is building a cached old version; pin `@<commit>` |
| Lights are off after an update | Stored states reset with new firmware; pick a preset |
| Device restarts in a loop after an edit | Do not control lights from `on_boot` or `on_value` during setup; use `set_action` |

## Verification

On a Gledopto GL-C-017WL-D with a sniffer on the data line and a power meter
([docs/hardware-tests.md](docs/hardware-tests.md)):

| Test | Result |
|---|---|
| Frames vs calibration table (8 colours) | bit-identical |
| Power vs genuine Flux controller (per colour) | within the meter's resolution (~0.5 W) |
| Per-segment effects | 9 distinct moving segment colours |
| Gradient scene "blossom", 100 % and 50 % | within 1 count; ends equal the genuine frame |
| Group, presets, balance | balance reproduced exactly in Home Assistant |

CI compiles a 4-strip ESP32 configuration with effects, gradient scenes, a partition,
the group and the animation on every push.

## Background

- Research, measurements and the full colour model:
  [hue-strip-research](https://github.com/geelenbert/hue-strip-research).
- Shared library: [hue-digital-strip](https://github.com/geelenbert/hue-digital-strip).
- Design notes: [docs/design.md](docs/design.md).

License: MIT.
