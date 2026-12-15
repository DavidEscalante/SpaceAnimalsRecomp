<a name="macos-port-this-fork-macos-branch"></a>

<p align="center">
  <img src="docs/header.png" alt="A fighter ship with blue wings flying above a planet" width="260"><br>
  <sub>Fan artwork. Star Fox and the Arwing are © Nintendo.</sub>
</p>

# Star Fox recompiled for macOS

Star Fox for Nintendo Switch 2, running natively on an Intel Mac with an AMD graphics card: no emulator. This is an
experimental macOS port of [SerenityG4K](https://github.com/SerenityG4K)'s
[SpaceAnimalsRecomp](https://github.com/SerenityG4K/SpaceAnimalsRecomp) 1.2.0, which recompiles the game's code on your
own computer from your own copy.

> **No game files are included.** You need your own legally obtained copy of Star Fox for Nintendo Switch 2, updated to
> version 2.0.0, dumped from your own console as a `.nup` file. This project does not provide game files, keys,
> firmware, dumping or decryption tools, or instructions on how to obtain them. Your copy is only read, never modified.

> **Made almost entirely with AI.** Both the original project and this port were written by Claude (Anthropic) through
> Claude Code, directed and tested by humans. As with anything from the internet, you run it at your own discretion.

This is not an official release. Whether it goes into the original project is being discussed in
[#94](https://github.com/SerenityG4K/SpaceAnimalsRecomp/issues/94). **For Windows or Linux, use the
[original project](https://github.com/SerenityG4K/SpaceAnimalsRecomp).**

What changed and when: [changelog of the macOS port](CHANGELOG-macOS.md).

## What you get

In short: the game runs natively on an Intel Mac with an AMD card, close to 120 fps in gameplay (cutscenes are less
even), and plays with a controller, a keyboard or a mouse. You build it yourself from your own copy.

- **Close to 120 fps** at the screen's own resolution (3440×1440 tested), with no upscaler: 116.8 fps on average over
  127 minutes of normal play, and 115.7 to 118.9 over twelve Challenge maps. Details and charts in
  [Performance](#performance). The [frame rate limit](#frame-rate-limit-and-vsync) can also go higher, up to 360 or
  Unlimited.
- **Ultrawide:** a full-width picture, an optional flight HUD at the screen edges, a centred loading screen and mission
  report, and planets that keep their proportions in the opening scenes.
- **Upscalers if you want them:** Apple's MetalFX and AMD's FSR 3.1, with a render resolution from 50% to 100%.
- **Fewer freezes** on new effects: shaders recorded in play are prepared when the game is built, and others are
  compiled in the background.
- **Performance tools:** a one-line-per-second record of every session (fps, frame-time spread, processor and card
  time per frame), a graph page that lays sessions on top of each other, and a gamepad recorder and replayer. See
  [docs/performance/README.md](docs/performance/README.md).
- **HDR** (tested on one 400-nit screen), switched on by itself when the screen is in HDR, with a choice of tone mapping
  curves and a contrast slider, and optional removal of the cutscene black bars.
- **A loading screen** with a progress bar while the shaders are prepared, and the Arwing from your own copy drawn live
  as lines.
- **An app** in your Applications folder to start the game.
- **A notice when a newer version** of the port is out.
- **HD rumble, if you want it**, with [RenHDrum](https://github.com/trzz1214/RenHDrum): the game's vibration rebuilt for
  the controller in your hands. It is an extra one-command build; see [HD rumble](#hd-rumble-macos-optional).
- The original's **in-game menu** (F1), with volume working on macOS, a visual controls screen for the gamepad, the
  keyboard and the mouse, and gamepad shortcuts for changing settings while you fly.
- **Mouse aiming** (upstream's is Windows only).

## Tested on

One computer: Intel Core i9-10900KF, AMD Radeon RX 6950 XT, 128 GB of memory, macOS 15.7.5, a 3440×1440 screen, a
PlayStation 4 controller.

**Not tested:** Apple silicon, Intel or NVIDIA graphics, other screen shapes, less memory. Reports are welcome.

## Performance

All figures come from the computer above, at 3440×1440, 100% render scale, a 120 Hz setting and HDR off.

![Average fps in each level of recorded play](docs/performance/by-level.svg)

| What | Result |
|---|---|
| **Normal play** (127 min, 16 levels) | Average 116.8 fps (levels 109 to 120); 5.9% of seconds under 100 fps, 0.4% under 60; the longest freeze was 8.6 s. |
| **Challenge mode** (12 maps, unattended) | Average 115.7 to 118.9 fps, except Venom 2 at 109.7, whose slowest parts are cutscenes. No freeze over half a second. Macbeth was only measured on its opening. |
| **A shader seen for the first time** | With `async_shaders = true` (the default on macOS): in the first 4 minutes of Sector Y with every shader treated as new, time frozen went from 79 s to 13 s and freezes over a second from 18 to 4 (measured once with each setting). |
| **With the shipped shader list** | The same stretch, with the list prepared before entering the level (`async_shaders` off): 1 s frozen in all and no freeze over 0.2 s, against 79 s without it. One run each, on a level already in the list, so this is the best case. |

The normal-play sessions predate both background shader compiling and the video-memory change below, and cutscenes are
less even than gameplay. Per level and per session, with the raw readings:
[docs/PERFORMANCE.md](docs/PERFORMANCE.md). The charts are drawn by
[docs/performance/make_charts.py](docs/performance/make_charts.py).

### Game constants in video memory (macOS, off by default)

Every drawn object has a small table of constants (position, lights, material). The card normally reads these tables
straight from the PC's memory. `RECOMP_UBO_VRAM=1` copies them into video memory first.

- **Scripted runs said it helps:** the card needed 4.3 to 4.8 ms per frame in the Corneria city instead of 13 to 15 ms,
  and the Andross boss started at 120 fps in 3 of 3 launches instead of 24 to 29 fps in 3 of 3.
- **Real play said it hurts (2026-12-06):** over the same 99 seconds of Corneria after the tutorial, one session with
  the copy averaged 101.6 fps (lowest second 56, 24 seconds with a frame over 30 ms), and one without averaged 117.6
  (lowest second 96, 2 such seconds). Earlier sessions with the copy, on builds from the same day, averaged 94.5 to
  98.8 fps; the build from before the copy averaged 112.2. In the session with the copy the card needed 9 to 12.6 ms
  per frame in the heavy stretch; without it, 3 to 5.6 ms.
- So it is **off by default again**. Scripted, hidden runs do not draw to a real screen and misled this measurement;
  visible runs (real window, ship flying on its own, Corneria, 2 runs each) reproduce real play and are the reference now.
- **The size of the ring is what costs (2026-12-06):** the copy lives in a 128 MB ring, but the game only needs about
  2 MB per submit. With that ring the copy averaged 114 fps (card 6.7 ms) against 117.8 (5.6 ms) without it, and a
  shared system-memory ring of the same size was just as slow, so it is not the managed-memory upload. With a ring of
  4, 8 or 16 MB the copy matched the run without it (117.9 fps, card 5.5 ms). Why a big ring is slower is not
  understood yet, and the small ring has no measured gain either, so the copy stays off.
- The slow Andross start without the copy did not show in six visible runs (about 119 fps each); it still has to be
  understood (see the limits below).
- `RECOMP_UBO_VRAM=1` turns the copy on (managed ring), `RECOMP_UBO_VRAM=2` puts it in a shared ring, and
  `RECOMP_UBO_RING_MB=n` sets the ring size (default 128 when the copy is on), to compare.

### Vertex buffers in video memory (experimental, off by default)

`vertex_buffers_vram = true` does the same for the game's vertex data. It works on macOS now: 20 to 35% less card time in
cutscenes and about 5 to 8% in heavy gameplay, but more processor work in the city (92 fps against 100 in the Corneria
city) and about 900 MB of video memory stay in use after a level ends. `vertex_buffers_vram_mb` caps what it may use
(default 2048). Ten-minute runs did not crash.

## What you need

- Your own `.nup` file of Star Fox, version 2.0.0 (title ID `0400E88025B1A000`).
- An Intel Mac with an AMD graphics card, macOS 14.4 or newer.
- [Homebrew](https://brew.sh) and Apple's command line tools.
- About 3 GB of disk space for the finished build, besides your copy.

## Build

There is no download: you build the game yourself. The paths below are those of Homebrew on an Intel Mac. **These steps
have not been tried from a fresh clone on a second Mac**: please report what is missing.

```bash
xcode-select --install
brew install llvm molten-vk vulkan-loader glslang sdl3 cmake ninja python@3.12
git clone https://github.com/DavidEscalante/SpaceAnimalsRecomp.git
cd SpaceAnimalsRecomp
git checkout macos
python3.12 -m venv .venv
.venv/bin/pip install zstandard lz4 capstone
```

First build the patched MoltenVK, which translates the game's graphics calls to Apple's Metal:

```bash
mkdir -p recomp/build/full
recomp/launcher/mac/moltenvk/build_moltenvk.sh
```

Optionally, build AMD's FSR 3.1 upscaler as well (MetalFX needs no extra step). AMD ships it only for Windows, so the
script downloads AMD's FidelityFX SDK 1.1.4 from its GitHub release (471 MB, MIT licence, checksum verified) and
compiles the upscaler for macOS. The SDK and the built files stay in `~/.cache/starfox-fsr` and the library goes in
`recomp/build/full/fsr/`. It can also be run later; F1 offers FSR from the next start of the game.

```bash
brew install spirv-cross
recomp/launcher/mac/fsr/build_fsr.sh
```

Then build the game from your copy (the code recompilation takes about 25 minutes on the i9-10900KF) and make the app,
which goes in `~/Applications`:

```bash
export RECOMP_OUTILS_DU_PC=1 VK_DRIVER_FILES=/usr/local/etc/vulkan/icd.d/MoltenVK_icd.json
.venv/bin/python -u recomp/launcher/preparer.py --copie "/full/path/to/your-copy.nup"
recomp/launcher/mac/make_app.sh "/full/path/to/your-copy.nup"
```

The build also prepares the shader combinations in `recomp/launcher/mac/pipelines_seen.bin`, recorded on the
computer above in play and in unattended runs without a window (shader fingerprints and drawing settings, no game
code). This takes about 5 minutes there.

The first start can take a few minutes while macOS compiles the shaders; the loading screen shows how far it is. The
patched MoltenVK reloads the saved shaders several at a time: after a rebuild of the game, 74 s for the whole
`--etapes lier,pipelines` run on that computer, about 7 and a half minutes before.

After any change to the shaders or MoltenVK, run `preparer.py` again with `--etapes pipelines`. Without it, the next
start compiles everything at once and the game's watchdog may close it.

## Updating

When a newer version of this port is published as a [release](https://github.com/DavidEscalante/SpaceAnimalsRecomp/releases),
the game says so: under the start screen (or in a corner at the start of the game if that screen is off), and in
**F1 → Game**, where **See the new version** opens its page. It only tells you: nothing is downloaded or installed.

To find out, the game asks GitHub for the latest release once at each launch. Nothing about you or your computer is
sent beyond what any web request carries. **F1 → Game → Check for new versions → Off** (`update_check = false`) stops it.

To update, close the game and run these in the `SpaceAnimalsRecomp` folder. Your copy, saves and settings are left
alone, and only the build steps whose code changed run again:

```bash
git pull
export RECOMP_OUTILS_DU_PC=1 VK_DRIVER_FILES=/usr/local/etc/vulkan/icd.d/MoltenVK_icd.json
.venv/bin/python -u recomp/launcher/preparer.py --copie "/full/path/to/your-copy.nup"
```

If `git pull` changed anything in `recomp/launcher/mac/moltenvk/`, run `recomp/launcher/mac/moltenvk/build_moltenvk.sh`
before the last command. An AI assistant can do all of this if you ask it to update the game.

## Settings

Settings are in `recomp/build/full/recomp.ini`, created at the first start. **F1** (or Insert) opens the in-game menu
for the common ones; those that need a restart of the game are marked "needs restart". The settings below, which matter most on this port, are edited in the file:

| Setting | What it does | Default |
|---|---|---|
| `refresh_rate = 120` | Target frame rate; any number from 30, or `unlimited` (`0`) | 60 |
| `aspect_ratio = auto` | Fill a wider screen (`16:9`, `auto`, `21:9`…) | `16:9` |
| `hud_edges = true` | Flight HUD out to the edges on a wider screen | `false` |
| `cutscene_bars = false` | Remove the black bars in cutscenes | `true` |
| `async_shaders = true` | Compile new shaders in the background | `true` on macOS |
| `hdr = auto` | HDR picture when the screen is in HDR (`auto`, `true`, `false`); also in the F1 menu | `auto` |
| `hdr_tone_mapping = game` | HDR curve (`game`, `psychov`, `hable`, `reinhard`); also in the F1 menu | `game` |
| `hdr_contrast = 100` | HDR contrast, 50 to 150 %; also in the F1 menu | 100 |
| `update_check = true` | Say when a newer version of the port is out (see [Updating](#updating)); also in the F1 menu | `true` |
| `menu_colors = mint` | Colours of the F1 menu (`mint`, `cockpit`); also in the F1 menu | `mint` |
| `vertex_buffers_vram = true` | Experimental: vertex data in video memory (see [Performance](#vertex-buffers-in-video-memory-experimental-off-by-default)); `vertex_buffers_vram_mb` caps it | `false`, 2048 |

### The F1 menu

The menu has a flight-HUD look, with the Graphics and Game settings sorted into groups. **F1 → Game → Menu colours**
switches between Mint (the default) and the orange Cockpit colours at once. **Quit the game** asks first: **No**,
**Restart** (closes the game and starts it again without the start screen, so that waiting changes apply) or **Yes**.

Changing a setting you judge on the picture hides the menu, leaving only that row at the bottom of the screen: display
mode, HDR tone mapping, HDR contrast, render resolution, upscaling quality, FSR sharpening, texture detail, frame rate
limit, VSync, scanline position, frame pacing, button prompts and the FPS counter. Left and right keep adjusting it; **Back** (or Enter, or a click on the game) brings the menu back.

**Gamepad shortcuts** change a setting while you play, without opening the menu. Select a setting that applies at once,
press **X** (Xbox layout; the footer names the button), then hold **X** (the bomb button), **View**, **LS** or **RS** (a
stick click) and tap the D-pad. Tapping up or down gives that shortcut up and down, left or right gives it left and
right, so each held button carries two settings. Press X alone in the shortcut window to remove the shortcut. Buttons
used for flying (A, B, Y, the shoulders and the triggers) cannot be held this way.

While playing, a quick tap on a button with a shortcut still does its usual action, when you let go of it. Held for more
than about 0.3 s it does not: a list at the bottom of the screen shows what the D-pad changes with it, with the current
values. Tapping the D-pad shows the setting's row for a moment, and the new value is saved. The game sees neither the
button while it is down nor the D-pad used with it, so a bomb or a view change comes on release rather than on press.
Buttons without a shortcut are unchanged. In recomp.ini these are the `shortcut_…` keys, for example
`shortcut_volume = west+updown`.

On macOS the HUD fonts are optional and are not included here. The menu uses them when they are installed in
`~/Library/Fonts` or `/Library/Fonts`, and other fonts when they are not: `Orbitron-Bold.ttf` for titles,
`Saira-SemiBold.ttf` and `Saira-Regular.ttf` for text and values, `UAV-OSD-Sans-Mono.ttf` for the small codes.

### Ultrawide

With `aspect_ratio = auto` the game fills the screen. By default the flight HUD stays in the central 16:9 area, as on the
console; with `hud_edges = true` its panels, radar, calls for help and boss gauge move out to the edges, and the frame
rate counter moves to the bottom left. The "Tactical Advice" loading screen and the mission report, which the game lays
out in 16:9 from the left edge, are always centred. The "Back / Select" bar of the sub-menus goes to the right edge, and
the flat planet pictures of the title screen and the Corneria intro are widened to fill the picture. The planet cards
of the opening scenes are scaled with the wider picture too, so planets keep their proportions instead of looking small
(the planets in the credits are not scaled yet).

### The Controls screen

**F1 → Controls** shows your controller (PlayStation, Xbox or Nintendo, detected or chosen) and lets you remap its
buttons, shape each stick and set where the triggers register. Each button shows what it does in the game (as on the
game's own Controls screen, for the Arwing) beside the Switch button it sends, and the line below gives the details
of the highlighted one.

<p align="center">
  <img src="docs/screenshots/controls-layout.png" alt="F1 Controls screen: the controller drawn with every button and what it does in the game" width="49%">
  <img src="docs/screenshots/controls-keys-mouse.png" alt="F1 Controls screen: keyboard and mouse layout" width="49%">
</p>
<p align="center">
  <img src="docs/screenshots/controls-sticks-custom.png" alt="F1 Controls screen: stick response set to Custom, with the curve drawn from three points" width="49%">
  <img src="docs/screenshots/controls-layout-xbox.png" alt="F1 Controls screen: the same layout for an Xbox controller" width="49%">
  <br><sub>The Controls screen, drawn by the port (nothing from the game): the layout for a PlayStation and an Xbox controller, the keyboard and mouse, and a custom stick curve.</sub>
</p>

Under **Keys · Mouse** the same screen draws your **keyboard** (every bound key lit and named by what it does, with the
default Shift / Space of the mouse steering mode) and your **mouse** (each button and wheel direction labelled).

The game's own button prompts show what you are using, and switch as you go: after a key or a click, the **keys and
mouse buttons** that do each action; after a gamepad button or a clear stick push, **your** PlayStation or Xbox buttons
(✕ ○ □ △, L1, LT…). Both follow your remapping, and the icons are drawn by the port. Stick pictures are not changed.
**F1 → Game → Button prompts** switches back to the Switch icons (`prompt_icons` in recomp.ini).

- Stick response: Original (as before), Precise, Linear, Quick or **Custom**, a curve you draw with three points (the
  game's input at a quarter, half and three quarters of the stick's travel), with an adjustable deadzone and outer limit.
- **Mouse** (F1 → Controls → Keys · Mouse; on macOS **Steer the ship** with a **Quick** return to centre is the default):
  - **Steer the ship** (takes effect at once): the mouse pushes the left stick, so you fly in every view. Left click
    fires, right click bombs, middle click changes view, the wheel somersaults (up) and U-turns (down), Left Shift
    boosts, Space brakes, Q / E tilt. Sensitivity and how the stick returns to the centre are set next to it. Up and down are inverted (mouse up, stick down), in the game's menus too; **Invert up/down** turns that off.
  - **Game's aiming** (from the next launch): the mouse stands in for a Joy-Con 2 laid on the table, and the game
    switches to its own mouse aiming, in first-person view, when it moves.

  In full screen the cursor is held while the game is in front (windowed: click in the picture); F9 or Cmd+Tab gives it
  back. The controller and keyboard keep working.
- **Testing a controller**: F1 → Controls → Test the controller (or press Share / View on that tab). Everything you press
  lights up on the drawing and nothing in the menu reacts; hold Back, or press Esc, to leave.

### Frame rate limit and VSync

**F1 → Graphics → Frame rate limit** sets the most frames per second the game runs at (60, 90 and 120 are the values
tested in play sessions; on Windows and Linux, from the next start). On macOS the slider goes up to 360, and its low end, one
step below 30, is **Unlimited** (`refresh_rate = unlimited` or `0` in `recomp.ini`). The game's speed does not change with the frame
rate: Corneria at 240 showed the same places and dialogue at the same times as at 120, and so did the title screen at
about 290 fps (Unlimited). On the computer above, at 3440×1440, 144 averaged 136.5 fps in Corneria (117.8 at 120).
The end credits above 120 are untested.

On macOS the frame rate limit, the upscaling quality and the **render resolution** apply without restarting; the last
two take effect half a second after the last change.

**VSync → Scanline** (experimental, off by default) follows the idea of
[RTSS Scanline Sync](https://forums.blurbusters.com/viewtopic.php?t=4916): vertical sync stays off, and each frame is
flipped at a fixed point of the screen's refresh so that the tear line can be pushed off the screen with **Tear line
position**. macOS does not report the line being drawn, so the timing is estimated from the screen's refresh times.
The frame rate becomes the screen's refresh divided by a whole number (72 fps on a 144 Hz screen with a 120 limit; 120
with the screen set to 120 Hz), and the main screen is the one followed.

### Start screen (macOS)

Before the game loads, a small screen offers **Play**, **Settings** (the same menu as F1) and **Quit**, so that settings
which need a restart can be chosen first. **Show this screen → Off** skips it; **F1 → Game → Start screen** brings it
back.

### Background shader compiling

The first time a material appears, the picture normally freezes while its shader compiles. What the shipped list holds is
prepared in advance, and your own game adds to it as you play. For the rest, with `async_shaders = true`
(the default on macOS) the game keeps running, so the object or effect appears a moment later instead. Full-screen
effects, 2D graphics and the first frames of a level are still compiled immediately. Set it to `false` to have everything
appear on time, with the freezes. A `recomp.ini` created by an earlier build still says `false`: change it there.

### HD rumble (macOS, optional)

[RenHDrum](https://github.com/trzz1214/RenHDrum) rebuilds the game's vibrations for the controller in your hands: a
DualSense gets them through its HD actuators (plus its speaker and triggers), a Switch Pro as HD rumble. It is a
separate library you build once, with [Rust](https://rustup.rs) installed:

```bash
python3 recomp/renhdrum_mac.py
```

Then rebuild the game if it was built before this was added (`preparer.py --etapes lier,pipelines`). **F1 → Controls →
Vibration → HD rumble** appears:

- **All** (default): every controller the library supports, including two- and four-motor ones (Xbox, DualShock 4).
  On those it drives the motors much lower than the port's own rumble (5 to 12% against 28 to 100% on a recording of
  Corneria). If your pad barely moves, choose Auto.
- **Auto**: DualSense, DualSense Edge, Switch Pro, Switch 2 Pro. Other controllers keep the port's own rumble.
- **Off**: the port's own rumble everywhere.

The **Rumble** slider sets the strength in every case. Without the library the row is hidden and nothing changes.

**Tried on one real controller**, a two-motor pad, where it felt good. DualSense, Switch Pro and Xbox have only been
checked with simulated controllers, fed with a recording of the game.


While the shaders are prepared, an Arwing does a slow barrel roll, drawn live as white lines. When the game is built,
its shape (no textures) is read from your copy and saved as `recomp/build/full/loading/arwing.mesh`; this repository
holds no model and no video. To show a film of your own instead, put it at `recomp/build/full/loading/loading.mp4`.
On a build made before this was added, update the sources and run `preparer.py` again with `--etapes lier,pipelines`.

### HDR

With an HDR screen and HDR turned on in macOS, the game renders its own HDR picture. The default, `hdr = auto`, checks
the screen when the game starts; **F1 → Graphics → HDR** chooses Auto, On or Off, from the next start. **Screen peak
brightness**, just below it, is your screen's maximum in nits: the game fits its highlights to it. **Auto** (default)
uses what the screen itself reports, or 400 if it reports nothing; otherwise set it from your screen's specifications.
`hdr_paper_white` (default 203) is changed in the file. It is adapted from
[pull request #52](https://github.com/SerenityG4K/SpaceAnimalsRecomp/pull/52) by
[sKuhLight](https://github.com/sKuhLight).

Two more rows change the picture at once, in menus and in missions:

- **HDR tone mapping** chooses how strong light is fitted to your screen. **Game** (default) is the original. **PsychoV35**
  (from [RenoDX](https://github.com/clshortfuse/renodx)) and **Reinhard** keep about the same brightness and handle bright
  colours differently; **Hable** gives punchier highlights.
- **HDR contrast**, 50 to 150 %. It is separate from the game's own contrast setting (Options → HDR Settings), which
  still applies on top.

They replace the game's own colour table with one computed here, which costs about 0.1 ms or less when it is computed.
With **Game** and 100 % the game's own shader runs, unchanged.

## Default controls

Controller buttons follow the position on the pad (the Switch's A is the Xbox B, PlayStation circle). These are the
defaults:

| Switch | Keyboard | Xbox controller |
|---|---|---|
| A | C or Enter | B |
| B | X or Backspace | A |
| X | V | Y |
| Y | Z | X |
| L / R | Q / E | LB / RB |
| ZL / ZR | R / T | LT / RT |
| + / − | M or Esc / N or Tab | Start / Back |
| Left stick (click) | W A S D (F) | Left stick |
| Right stick (click) | I J K L (H) | Right stick |
| D-pad | Arrow keys | D-pad |

## Saves and logs

- Saves: `~/Library/Application Support/SpaceAnimalsRecomp/save`. Copy the folder to back them up.
- Log of the last session: `recomp/build/full/recomp_run.log` (the one before: `recomp_run_precedent.log`). Attach it
  when reporting a problem, with your Mac, graphics card and macOS version.

## Known limits

- No launcher window and no automatic updates.
- No DLSS: it needs an NVIDIA card. F1 > Graphics > Resolution scaling method offers None (off by default), Apple's MetalFX (needs the
  patched MoltenVK) and AMD's FSR 3.1, once built with `recomp/launcher/mac/fsr/build_fsr.sh` (see Build). With an upscaler, a quality row (Native, Quality 67%, Balanced 59%,
  Performance 50%, Custom) picks the render resolution; with Custom, or with None, "Render resolution" takes any value
  from 50% to 100%. Below 100%, "Texture detail" can sharpen textures (they may shimmer). Changing the
  upscaler needs a restart. The FPS counter says what the upscaler is doing. Checked on one AMD card with
  scripted runs (Corneria, and Meteo with FSR), SDR and HDR; split screen was not tried, and nobody has yet judged
  shimmer or ghosting by eye with FSR.
- Other backgrounds made for 16:9 may remain: the title screen and the Corneria intro are fixed, other intros and
  cinematics were not checked.
- The ultrawide changes were checked on the title and main menus, Training, Corneria and the Challenge mode maps unlocked
  on the test save (pause menu on Corneria only); co-op and most later screens were not checked.
- The shader list covers what one Mac has played, with HDR off, including one campaign route and 12 Challenge levels run
  unattended. Other routes, training, multiplayer and probably HDR still compile shaders the first time.
- Constants in video memory are off because real play was faster without them (one session each, so not settled). The
  Andross boss may start in a slow state (24 to 29 fps) on some launches without them; relaunching fixes it. The busiest
  part of the Corneria city and the multiplayer Corneria map are limited by the processor work of preparing thousands
  of draw calls.
- Background shader compiling: how noticeable the late appearance is has not been judged over long play.
- The other HDR tone mapping curves were checked on the title and main menus and Corneria; other levels and split screen
  were not.
- HDR was tried on one 400-nit screen. The screen is only checked at start: turning HDR on or off in macOS, or moving
  the window to another screen, takes effect at the next start. See-through parts of the menu are blended only
  approximately.

## How the port works

- `recomp/launcher/mac/`: compiler wrapper, app script, the Arwing reader, and the patch applied to MoltenVK 1.4.2.
- `recomp/runtime/os/vk_render.cpp`: the Vulkan renderer, including the copy of game constants (`ubo_vram`) and of vertex
  data (`vbw_*`) into video memory.
- `recomp/runtime/os/loading_live.cpp`: the loading screen's line drawing, in Metal.
- `recomp/launcher/mac/pipelines_seen.bin`: the shader list prepared when the game is built.
- `recomp/plateforme.py` and `recomp/link.py`: the macOS platform layer and link step.
- Shader changes for AMD graphics on Metal, and render changes in `recomp/runtime/os/`.

How the engine itself works is described in the original project's developer notes
([English](docs/DEV-NOTES.md), [French](docs/DEV-NOTES-fr.md)).

## Respect copyright

- Star Fox is © Nintendo. This is a fan project. It is not affiliated with, endorsed by or sponsored by Nintendo.
  Nintendo Switch and Star Fox are trademarks of Nintendo.
- This repository contains no game files, no game code (also not the C++ code the recompiler generates from it) and no
  keys. It contains no game assets either; the one exception in artwork is the header image, which is fan art made with
  AI from images of the game.
- The game code you generate and the build made from it contain Nintendo's code, and `arwing.mesh` is Nintendo's
  model. They are for your own use only: don't share them, upload them or ship them.
- Issues or pull requests that contain game files, keys, generated code or links to pirated copies will be removed.
  Piracy is not supported in any way.
- Follow the copyright laws of your country. Dumping a game you own for personal use is legal in some countries and not
  in others; that is your responsibility.

## Credits

- **[SerenityG4K](https://github.com/SerenityG4K)**: creator and maintainer of
  [SpaceAnimalsRecomp](https://github.com/SerenityG4K/SpaceAnimalsRecomp). The recompiler, the runtime and nearly all of
  what makes the game run are their work.
- **[DavidEscalante](https://github.com/DavidEscalante)**: this macOS port: direction and testing.
- **Claude** (Anthropic), through Claude Code: code, tooling, reverse engineering and documentation, for both.
- Contributors to the original: **Elenedeath** (Linux version, which the macOS port builds on, faster shaders, smoother
  loading), **sKuhLight** (mouse mode, and the HDR work in #52, adapted here) and **razzamatazm** (in-game menu, after
  the one in MagicBeanDev's Switch 2 recompilations).
- The static recompilation approach of [N64Recomp](https://github.com/N64Recomp/N64Recomp) and
  [XenonRecomp](https://github.com/hedge-dev/XenonRecomp), which showed the way (no code from them is used).
- The Switch homebrew community's documentation ([Switchbrew](https://switchbrew.org)).
- Libraries and tools include [MoltenVK](https://github.com/KhronosGroup/MoltenVK) (Apache 2.0),
  [SDL](https://www.libsdl.org) (zlib), [glslang](https://github.com/KhronosGroup/glslang),
  [Capstone](https://www.capstone-engine.org), [Dear ImGui](https://github.com/ocornut/imgui) and
  [Python](https://www.python.org). The original project's full notices are in `recomp/licences/`.
- HD rumble is [RenHDrum](https://github.com/trzz1214/RenHDrum) by trzz1214 (MIT or Apache 2.0).
- The PsychoV35 curve is ported from [RenoDX](https://github.com/clshortfuse/renodx) by Carlos Lopez (MIT).

## License

This is a modified version of SpaceAnimalsRecomp, changed for macOS in 2026. Like the original, it is free software
under the **GNU General Public License v3.0** (see [LICENSE](LICENSE)), original code © 2026 SerenityG4K. You may use,
study, share and modify it. Anything you distribute that is based on it must stay under the same license, with its source
code, and keep the copyright notices and credit to SpaceAnimalsRecomp and SerenityG4K. Third-party components in
`recomp/runtime/third_party/` keep their own licenses. The license covers this project's code only: it grants nothing
for Nintendo's game, which you must supply yourself.
