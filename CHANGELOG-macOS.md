# Changelog of the macOS port

What changed in this fork (`macos` branch), day by day, newest first. The port started on 28 November 2026 on top of
SpaceAnimalsRecomp 1.2.0; the changes of the original project are in [CHANGELOG.md](CHANGELOG.md).

Dates are the days the changes were committed. Figures come from the one computer the port is tested on (i9-10900KF,
Radeon RX 6950 XT, 3440×1440). How each thing was checked, and what was not, is in the [README](README.md).

## 2026-12-14

**Added**
- **HD rumble** with [RenHDrum](https://github.com/trzz1214/RenHDrum): optional, a library built with
  `python3 recomp/renhdrum_mac.py`. F1 → Controls → Vibration → HD rumble: All (default), Auto or Off. Tried on one
  two-motor pad; DualSense, Switch Pro and Xbox with simulated controllers only. See
  [HD rumble](README.md#hd-rumble-macos-optional).

## 2026-12-08

**Added**
- **A notice when a newer version is out:** under the start screen, in F1 → Game, and with a link to what changed.
  Nothing is downloaded or installed; the check can be turned off. See [Updating](README.md#updating).

## 2026-12-07

**Added**
- **HDR tone mapping** in F1 → Graphics: Game (the original, still the default), PsychoV35 (from
  [RenoDX](https://github.com/clshortfuse/renodx)), Hable or Reinhard. Applies at once, in menus and in missions.
- **HDR contrast** slider, 50 to 150%.
- **Frame rate limit up to 360, or Unlimited** (before: 120 at most).

**Changed**
- Every live setting you judge on the picture now hides the F1 menu down to that one row, so you can see the result.

**Fixed**
- The game stopped at exactly 250 fps because of a limit of the port's own.

## 2026-12-06

**Added**
- F1 → Controls → **Keys · Mouse** draws the keyboard and mouse with the action on each key and button.
- A one-line-per-second performance record, a page that graphs up to three sessions, and a gamepad recorder and
  replayer ([docs/performance](docs/performance/README.md)).
- `vertex_buffers_vram` now works on macOS (experimental, off by default).
- README: performance charts, settings table and screenshots of the Controls screen.

**Changed**
- Game constants in video memory: turned on by default in the morning, **off again** in the evening. It helped in
  scripted runs but made real play slower. `RECOMP_UBO_VRAM=1` turns it on.
- Less processor time spent waiting between threads in the Corneria city.

**Fixed**
- At high refresh rates, a frame ready just after a screen refresh could take two refreshes (seen on Meteo at 165 Hz).
- A texture dropped from the cache could stay missing until a restart. This may be the cause of black squares on
  explosions; the squares themselves could not be reproduced.
- Ultrawide: the planets of the opening scenes keep their proportions.

## 2026-12-05

**Added**
- **AMD FSR 3.1** upscaling, built with an optional script (no AMD file is in the repository).
- A **resolution scaling** menu: None, MetalFX or FSR 3.1, quality presets and the render resolution they give, and a
  **Texture detail** setting.
- **Screen peak brightness** for HDR, read from the screen by default.
- **Gamepad shortcuts** to change settings while playing, and the name of each action on the controller drawing.

**Changed**
- F1 menu restyled with a flight-HUD look, grouped rows, two colour schemes (Mint and Cockpit) and a quit question that
  can also restart the game.
- Frame rate limit, upscaling quality and render resolution apply without restarting.
- While you adjust a picture setting, the menu hides down to that row.
- The Fog setting is no longer shown on macOS.
- **Much faster loading after a rebuild:** the saved shaders are compiled in parallel (that build step went from about
  7 and a half minutes to 74–80 s).

**Fixed**
- The end credits ran slow (about 28 steps per second instead of 30). Whether the music now ends with them has not been
  checked by ear.
- Scanline sync: the tear line position had no effect on the start screen.

## 2026-12-04

**Added**
- A **visual controls screen** in F1: button remapping, stick response curves (including one you draw), deadzones,
  trigger points and a controller test.
- **Mouse and keyboard play**, including steering the ship with the mouse (on by default).
- **Button prompts** in the game that match your keyboard, mouse or gamepad and switch as you go.
- **MetalFX** upscaling and a render resolution slider.
- **Frame rate limit**, **Scanline sync** (experimental) and a **start screen** with Play, Settings and Quit.

**Changed**
- F1 menu sliders can be dragged with the mouse.

**Fixed**
- Ultrawide: the sub-menus' Back / Select bar, the pause menu, the title screen planets, the credits sunset and the
  crew portraits of the mission report.

## 2026-12-03

**Added**
- **Flight HUD at the screen edges** on ultrawide screens (`hud_edges`, off by default).
- **Background shader compiling** (`async_shaders`): objects may appear late instead of the game freezing. On by
  default on macOS.
- **Shaders prepared when the game is built**, from a list recorded in play.
- The Arwing from your own copy drawn live as lines on the loading screen.
- README rewritten around the macOS port, with performance figures from recorded play.

**Changed**
- **HDR follows the screen** by default, with Auto, On and Off in the F1 menu.
- Loading bar centred at the bottom; the loading screen follows the window size.

**Fixed**
- Ultrawide: the loading screen and the mission report are centred.

## 2026-12-02

**Added**
- **HDR10 output**, adapted from [#52](https://github.com/SerenityG4K/SpaceAnimalsRecomp/pull/52) by sKuhLight.
- A **loading screen with a progress bar** while the shaders are prepared.
- macOS section in the README.

**Fixed**
- A random slowdown that depended on the launch (seen at Andross). Gone in the tests of that day; it showed up again in
  hidden test runs on 6 December, so it is not considered solved.
- With a large saved shader cache, the game could close itself during startup.

## 2026-11-30

**Changed**
- Less processor work to send each frame to the graphics card (at Andross, 4.9 → 2.8 ms on one thread; fps unchanged).

## 2026-11-29

**Added**
- **Ultrawide** support (`aspect_ratio`).
- Option to remove the black bars of cutscenes (`cutscene_bars`).
- The port's own patched MoltenVK, built from source.

**Fixed**
- **Meteo went from 37–66 fps to 117–120 fps** with the patched MoltenVK.
- Meteo looked white and volumetric fog did not work: the graphics driver crashed on some of the game's shaders.
- The F1 volume slider had no effect on macOS and Linux.

## 2026-11-28

**Added**
- **First version running on macOS:** build tools, Vulkan through MoltenVK and an app bundle script.
- Shaders seen in earlier play are prepared in the background at startup.

**Fixed**
- Black window at startup, and the changes to shadows and vertex data that AMD graphics needed (60 fps).
- Early performance work: one rendering thread went from 13.5 to 3.4 ms per frame in training.
