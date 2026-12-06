#!/usr/bin/env python3
"""Draws the two charts used by README.md as plain SVG (no libraries needed).

    python3 docs/performance/make_charts.py

by-level.svg    : average fps per level in recorded play (numbers from docs/PERFORMANCE.md; Aquas, under a minute, is left out).
video-memory.svg: before / after of "game constants in video memory" (scripted runs, README "Performance").
Each chart carries its own light background so it reads the same on a light or a dark page.
"""
import pathlib

OUT = pathlib.Path(__file__).resolve().parent
INK, MUTED, GRID, BG = "#1f2933", "#5b6770", "#e3e7ea", "#ffffff"
BLUE, GREY = "#1f6fb2", "#9aa5ad"
FONT = "font-family=\"-apple-system,Helvetica,Arial,sans-serif\""


def text(x, y, s, size=13, fill=INK, anchor="start", weight="normal"):
    return (f'<text x="{x}" y="{y}" font-size="{size}" fill="{fill}" text-anchor="{anchor}" '
            f'font-weight="{weight}" {FONT}>{s}</text>')


# ---------------------------------------------------------------- by level
LEVELS = [  # name, average fps, % of seconds under 100 fps (docs/PERFORMANCE.md, "By level")
    ("Corneria", 116.7, 6.4), ("Sector Y", 117.8, 3.8), ("Katina", 117.8, 2.0), ("Sector X", 115.8, 8.0),
    ("Titania", 115.5, 7.0), ("Bolse", 113.4, 15.6), ("Venom", 116.5, 5.9), ("Andross Corridor", 116.4, 5.6),
    ("Meteo", 118.5, 2.1), ("Fichina", 117.5, 4.7), ("Solar", 119.6, 0.4), ("Macbeth", 117.3, 5.2),
    ("Area6", 119.8, 0.0), ("Venom 2", 111.9, 16.4), ("Andross", 113.1, 14.5),
]


def by_level():
    w, row, top, left, right = 760, 26, 78, 150, 150
    h = top + row * len(LEVELS) + 44
    x0, x1 = left, w - right          # 0 fps .. 120 fps
    sx = lambda v: x0 + (x1 - x0) * v / 120.0
    s = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" width="{w}" height="{h}" role="img" '
         f'aria-label="Average frames per second in each level, recorded play, 120 fps target">',
         f'<rect width="{w}" height="{h}" rx="10" fill="{BG}"/>',
         text(24, 32, "Average fps in each level (recorded play)", 17, INK, weight="bold"),
         text(24, 52, "127 min of normal play, 3440×1440, 100% render scale, target 120 fps. "
                      "Right: share of seconds under 100 fps.", 12, MUTED)]
    for v in (0, 30, 60, 90, 120):
        x = sx(v)
        s.append(f'<line x1="{x}" y1="{top - 8}" x2="{x}" y2="{top + row * len(LEVELS)}" stroke="{GRID}"/>')
        s.append(text(x, top + row * len(LEVELS) + 18, str(v), 11, MUTED, "middle"))
    for i, (name, fps, low) in enumerate(LEVELS):
        y = top + i * row
        s.append(text(left - 10, y + 15, name, 13, INK, "end"))
        s.append(f'<rect x="{x0}" y="{y + 3}" width="{sx(fps) - x0:.1f}" height="16" rx="3" fill="{BLUE}"/>')
        s.append(text(sx(fps) - 6, y + 15.5, f"{fps:.1f}", 11.5, "#ffffff", "end", "bold"))
        s.append(text(w - right + 14, y + 15, f"{low:.1f}% under 100", 12, MUTED))
    s.append(text(sx(120), top + row * len(LEVELS) + 36, "fps", 11, MUTED, "middle"))
    s.append("</svg>")
    (OUT / "by-level.svg").write_text("\n".join(s))


# ------------------------------------------------------------ video memory
def video_memory():
    w, h = 760, 270
    s = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" width="{w}" height="{h}" role="img" '
         f'aria-label="Before and after keeping the game constants in video memory">',
         f'<rect width="{w}" height="{h}" rx="10" fill="{BG}"/>',
         text(24, 32, "Game constants in video memory: before and after", 17, INK, weight="bold"),
         text(24, 52, "Scripted runs on the Radeon RX 6950 XT, 3440×1440. Each chart has its own scale.",
              12, MUTED)]

    def panel(px, title, unit_note, maxv, rows, pw, bar_h=34):
        s.append(text(px, 92, title, 14, INK, weight="bold"))
        s.append(text(px, 110, unit_note, 12, MUTED))
        for i, (label, lo, hi, shown, colour) in enumerate(rows):
            y = 132 + i * 74
            s.append(text(px, y + 14, label, 13, INK))
            bw = pw * hi / maxv
            s.append(f'<rect x="{px}" y="{y + 22}" width="{bw:.1f}" height="{bar_h}" rx="4" fill="{colour}"/>')
            s.append(text(px + bw + 8, y + 22 + bar_h / 2 + 5, shown, 14, INK, weight="bold"))

    panel(24, "Corneria city: card time per frame", "Lower is better (frame budget at 120 fps: 8.3 ms)", 16,
          [("Before", 13, 15, "13 to 15 ms", GREY), ("After", 4.3, 4.8, "4.3 to 4.8 ms", BLUE)], 250)
    panel(404, "Andross boss: frame rate", "Higher is better (3 launches each)", 150,
          [("Before: stuck in all 3", 24, 29, "24 to 29 fps", GREY), ("After: all 3", 120, 120, "120 fps", BLUE)], 330)
    s.append("</svg>")
    (OUT / "video-memory.svg").write_text("\n".join(s))


if __name__ == "__main__":
    by_level()
    video_memory()
    print("wrote", OUT / "by-level.svg", OUT / "video-memory.svg")
