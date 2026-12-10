# Hardware tests

## 2026-12-10 — Gledopto GL-C-017WL-D + 3 m Hue Flux strip (first light)

Setup: Gledopto GL-C-017WL-D (ESP32, ESPHome 2026.11.2, ESP-IDF), 3 m Flux strip on
the GPIO16 output, the Hue 24 V supply behind a Shelly plug (power measurement), the
hue-strip-research sniffer on the DATA line to the strip.

- **Power switch:** the board switches the supply of all strip outputs with GPIO18
  (high = on). With GPIO18 low the strip stays dark whatever the data (0 W).
- **Line:** non-inverted (idle low), 1250 ns bit, highs 225–250 / 925–950 ns; frames are
  bit-identical to what the Flux calibration table predicts (`hue-flux-table`).
- **Output power vs the genuine Flux controller** (4 m values scaled to 3 m):
  red 11.7 vs 12.1 W, green 11.7 vs 12.5, blue 11.7 vs 12.1, 2700 K 14.6 vs 14.6,
  6500 K 14.6 vs 14.6, red 50 % 3.9 vs 4.2, RGB white 15.0 vs 14.7 W — within the
  Shelly's resolution (~0.5 W).
- **Tail:** lighting verified with the Flux controller tail (`tail: "034d34dd7408"`).
- **Long frames:** with 80 units per frame the sniffer occasionally saw corrupted frames
  (RMT refill without DMA on the classic ESP32); 18/24-unit frames were always clean.
  Keep frames short until the transport is fixed.

Test tools: hue-strip-research `tools/test_esphome_output.py`, `tools/check_output.py`.

## 2026-12-10 — addressable mode on the Gledopto

Component commit 2877ca5 (AddressableLight). Sniffer on output 1 (9 segments):
`addressable_rainbow` and `addressable_color_wipe` give 9 distinct, moving segment
colours (power 8.5–13.7 W); with the effect stopped and a uniform red the frame is
exactly `64848, 188, 0, 517, 0` on every segment (the exact 16-bit table path).

## 2026-12-10 — Hue gradient scenes (`hue_gradient` effect)

75 scenes per strip type, measured frames from genuine controllers (OmniGlow: S1/S8,
Flux: F1), resampled to the configured segment count, dimmed per channel with the
measured dimming curve. Sniffer on output 1 (9 segments, `blossom`): frames match the
reference render within 1 count at 100 % and 50 %; the end units equal the genuine
controller's 24-unit frame (unit 0 `0,15055,15628,0,19217`, far end
`59664,14329,0,21609,0`).
