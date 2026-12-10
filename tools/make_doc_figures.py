#!/usr/bin/env python3
"""docs/figures/power-animation.svg: the wipe power animation (same algorithm as
HueLightOutput::render_animation_), for a 9-segment strip, switching on and off."""
from pathlib import Path

N, W = 9, 3.0
STEPS = [0.0, 0.2, 0.4, 0.6, 0.8, 1.0]


def level(p, k, on, off_from_controller=True):
    pos = k if (on or off_from_controller) else N - 1 - k
    lv = max(0.0, min(1.0, (p * (N + W) - pos) / W))
    return lv if on else 1.0 - lv


STYLE = """<style>
svg{--surface:#ffffff;--text:#191919;--muted:#666666;--off:#e6e6e6;--lit:#f2a600;font-family:-apple-system,Segoe UI,Helvetica,Arial,sans-serif}
@media (prefers-color-scheme: dark){svg{--surface:#191919;--text:#efefef;--muted:#9c9c9c;--off:#2e2e2e;--lit:#d28e05}}
.bg{fill:var(--surface)} .t{fill:var(--text)} .m{fill:var(--muted)} .lab{font-size:11px} .title{font-size:15px;font-weight:600}
</style>"""


def main():
    cw, ch, gap = 30, 18, 3
    W_, H_ = 760, 300
    out = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W_}" height="{H_}" viewBox="0 0 {W_} {H_}" role="img" '
           f'aria-label="Power animation">{STYLE}<rect class="bg" width="{W_}" height="{H_}" rx="8"/>',
           '<text x="20" y="28" class="t title">Power animation "wipe" (9 segments, 1 s)</text>',
           '<text x="20" y="46" class="m lab">Each row is a moment in time; each block a strip segment. '
           'Segment 0 sits at the controller.</text>']
    for col, (on, title) in enumerate(((True, "switch on"), (False, "switch off (power_off_direction: from_controller)"))):
        x0 = 70 + col * 360
        out.append(f'<text x="{x0}" y="76" class="t lab" font-weight="600">{title}</text>')
        for r, p in enumerate(STEPS):
            y = 88 + r * (ch + 10)
            out.append(f'<text x="{x0 - 8}" y="{y + 13}" class="m lab" text-anchor="end">{p:.1f} s</text>')
            for k in range(N):
                lv = level(p, k, on)
                out.append(f'<rect x="{x0 + k * (cw + gap)}" y="{y}" width="{cw}" height="{ch}" rx="3" fill="var(--off)"/>')
                if lv > 0:
                    out.append(f'<rect x="{x0 + k * (cw + gap)}" y="{y}" width="{cw}" height="{ch}" rx="3" '
                               f'fill="var(--lit)" fill-opacity="{lv:.2f}"/>')
        yl = 88 + len(STEPS) * (ch + 10) + 4
        out.append(f'<text x="{x0}" y="{yl}" class="m lab">controller</text>')
        out.append(f'<text x="{x0 + N * (cw + gap) - gap}" y="{yl}" class="m lab" text-anchor="end">far end</text>')
    out.append("</svg>")
    p = Path(__file__).resolve().parents[1] / "docs/figures/power-animation.svg"
    p.write_text("".join(out))
    print("wrote", p)


if __name__ == "__main__":
    main()
