# Performance in recorded play

Frame rates recorded while the game was played normally through the app, 2026-12-02 to 2026-12-03
(6 sessions). One reading per second. These are not benchmark runs: each session took its own route, and
the port changed between sessions.

**Computer:** Intel Core i9-10900KF, AMD Radeon RX 6950 XT, 128 GB of memory, macOS 15.7.5.
**Settings:** 3440×1440, 100% render scale, 120 Hz, borderless fullscreen, HDR off.

These sessions were all recorded **before background shader compiling (`async_shaders`) was added**, so they show the
freezes without it.

## All levels together

|  | Time | Average fps | 1% low fps | Under 100 | Under 60 | Over 50 ms | Over 0.5 s | Longest freeze |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Levels | 127 min 25 s | 116.8 | 79.4 | 5.9% | 0.4% | 173 | 25 | 8.6 s |

Cutscenes are not in these tables: the record cannot tell them apart from a screen left waiting after one. In the
session that went through the most levels, where they could be counted (14 min 08 s), they averaged 102.0 fps with
45.2% of seconds under 100, less even than gameplay.

## By level

| Level | Time | Average fps | 1% low fps | Under 100 | Under 60 | Over 50 ms | Over 0.5 s | Longest freeze |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Corneria | 32 min 01 s | 116.7 | 80.9 | 6.4% | 0.1% | 22 | 1 | 0.9 s |
| Sector Y | 20 min 43 s | 117.8 | 82.0 | 3.8% | 0.6% | 38 | 7 | 1.9 s |
| Katina | 10 min 01 s | 117.8 | 84.4 | 2.0% | 0.8% | 17 | 5 | 4.0 s |
| Sector X | 5 min 48 s | 115.8 | 74.8 | 8.0% | 0.3% | 17 | 2 | 3.0 s |
| Titania | 5 min 41 s | 115.5 | 41.0 | 7.0% | 1.2% | 14 | 4 | 2.0 s |
| Bolse | 4 min 55 s | 113.4 | 72.2 | 15.6% | 0.7% | 6 | 2 | 1.9 s |
| Venom | 5 min 38 s | 116.5 | 86.6 | 5.9% | 0.6% | 7 | 2 | 1.7 s |
| Andross Corridor | 5 min 42 s | 116.4 | 83.6 | 5.6% | 0.0% | 15 | 0 | 0.2 s |
| Meteo | 7 min 01 s | 118.5 | 96.6 | 2.1% | 0.0% | 3 | 0 | 0.2 s |
| Fichina | 3 min 54 s | 117.5 | 89.2 | 4.7% | 0.0% | 3 | 0 | 0.1 s |
| Solar | 4 min 28 s | 119.6 | 102.4 | 0.4% | 0.0% | 4 | 0 | 0.1 s |
| Macbeth | 5 min 05 s | 117.3 | 76.7 | 5.2% | 0.3% | 3 | 0 | 0.1 s |
| Area6 | 6 min 20 s | 119.8 | 116.5 | 0.0% | 0.0% | 1 | 0 | 0.2 s |
| Venom 2 | 3 min 34 s | 111.9 | 52.1 | 16.4% | 3.3% | 2 | 0 | 0.2 s |
| Andross | 5 min 37 s | 113.1 | 74.9 | 14.5% | 0.0% | 10 | 0 | 0.2 s |
| Aquas | 0 min 57 s | 109.2 | 7.9 | 21.1% | 3.5% | 11 | 2 | 8.6 s |

## By session (levels only)

| Session | Date | Time | Average fps | 1% low fps | Under 100 | Under 60 | Over 50 ms | Over 0.5 s | Longest freeze |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 2026-12-02 | 6 min 13 s | 115.7 | 43.6 | 7.5% | 1.1% | 13 | 4 | 1.4 s |
| 2 | 2026-12-02 | 11 min 22 s | 116.7 | 78.8 | 5.9% | 0.4% | 17 | 3 | 1.9 s |
| 3 | 2026-12-02 | 92 min 38 s | 116.8 | 79.3 | 5.8% | 0.4% | 119 | 15 | 4.0 s |
| 4 | 2026-12-03 | 4 min 31 s | 116.1 | 80.9 | 7.4% | 0.4% | 3 | 1 | 0.9 s |
| 5 | 2026-12-03 | 5 min 52 s | 117.8 | 82.3 | 4.5% | 0.0% | 5 | 0 | 0.1 s |
| 6 | 2026-12-03 | 6 min 49 s | 117.1 | 78.7 | 5.9% | 0.5% | 16 | 2 | 8.6 s |

## How to read this

- **Left out:** menus, results screens, endings and credits, short transitions, and the first 10 seconds of each level
  (loading).
- **1% low:** one second in a hundred was slower than this. For a level played for less than 100 seconds, it is simply
  the slowest second.
- **Under 100 / under 60:** the share of seconds below that frame rate.
- **Over 50 ms / over 0.5 s:** the number of seconds that had a gap that long between two frames.
- Short rows say little: a few seconds weigh a lot in them.
- The end credits, left out above, are known to run much slower than the rest of the game.

## Data

[performance/recorded-play.csv](performance/recorded-play.csv) has every reading of these sessions, including the ones
left out above. Columns: session, second since the game started, level, frames per second, longest gap between two
frames in milliseconds, and `counted` (0 during start-up and loading). `Cutscene` rows include waiting screens.
