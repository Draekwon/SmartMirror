# CLAUDE.md — SmartMirror project context

Context for Claude Code working in this repo. Covers hardware decisions, physical
build constraints, and environment setup that aren't visible from the source tree.
Architecture, milestones and risks live in `PLAN.md` — this file is the hardware
and environment companion to it.

---

## What this is

A smart mirror: a 15.6" portable monitor mounted **in portrait** behind two-way
mirror film, driven by a Raspberry Pi 4B (2 GB), running a Qt 6 / C++ / QML
application on Raspberry Pi OS Lite (Trixie).

Displays clock, indoor climate, outdoor weather, BVG departures for four stops,
and a warnings area. Blanks the display when nobody is present, waking on a PIR
sensor. The same data is served to a Flutter web app (`web_monitor/`).

### Code layout (decided 2026-11-03, revised 2026-11-14, details in `PLAN.md` §4)

**Libraries are only for data sources** (providers: `ClimateSensorLib`,
`PresenceLib`, `WeatherLib`, `TransitLib`, …), under `libraries/`. They know
nothing of the app and deliver their own plain results.

**Everything else is the app** (`Application/`), and **`CMainController`
controls everything**: it owns the `CMirrorState`, the providers and their
timers, config, sleep/wake, and it creates, starts and connects the UI.
`main.cpp` only creates the application and `CMainController`. Inside the app:

- `src/SettingsHandler.h/.cpp` (Sven's): reads `settings.json`, which sits **next
  to the executable** (Sven, 2026-12-27; not `/etc`, not `~/.config`), reloads it
  live, and hands the result to `CMainController`. `PLAN.md` §4, "Settings".
- `src/Types/`: `MirrorTypes.h` (plain structs; `MirrorTypes.cpp` converts the
  settings to and from JSON) and `MirrorState.h/.cpp` (latest
  snapshot + freshness per domain). Helper data structures of the app, not
  libraries (Sven, 2026-11-14). `CMainController` converts provider results
  into these and writes `MirrorState`.
- `src/UI/`: the QML UI; the executable is the QML module's backing target.
  `UiController.h/.cpp` sit directly in `src/UI/`, one level above the rest:
  it's the UI's entry point, the one class `CMainController` uses, not one of
  the models. `models/` holds the C++ adapters QML binds to, then `qml/` and
  `fonts/`. Not a library — Sven's call over a `QmlUiLib`,
  don't re-litigate it.
- The web API is a **stretch goal**: main functionality first (Sven,
  2026-11-14). His leaning: the app itself hosts the API and serves the Flutter
  build. Not decided (`PLAN.md` Open items).

When reviewing or suggesting code, hold to the rules in `PLAN.md` §4: providers
never depend on the app, libraries never read the settings file, consumers only
read `MirrorState` / `MirrorTypes`. For the UI that last rule is a convention the
linker can't check: nothing under `Application/src/UI/` includes a provider
header, or any app class other than `MirrorState` / `MirrorTypes`.

`libraries/ClimateSensorLib` is **done** — don't suggest changes to it unless a
bug turns up on the hardware.

**`CMainController` is Sven's.** Don't edit it. When something needs wiring
there (a new provider, the UI, MirrorState), describe what to add and why, and
let him integrate it.

**The UI in `Application/src/UI/` is Claude's** (`TODO.md` item 3, built
2026-11-14). Claude also wrote `src/Types/` at Sven's request; it is part of the
app. The UI reads `MirrorState` through C++ adapters (`CMirrorAdapter` and the
models next to it, `PLAN.md` §4, "How the UI gets its data").
Since 2026-11-14 `CMainController` owns `CMirrorState` and `CUiController`;
`main.cpp` parses the command line and constructs `CMainController`.

**No dummy data on screen** (Sven, 2026-11-14). An area with no data shows
nothing; every area can show an error instead of its data or next to it. No
placeholder values, no preview or sample data in the UI. Missing values reach
QML as NaN / -1 / empty / invalid date, and the zones hide them.

**Sven is implementing this himself as a learning exercise.** He has solid Qt and
C++ experience; the new territory is embedded Linux. Explain embedded concepts,
don't hand over finished code unless asked.

---

## Hardware — purchased and confirmed

| Component | Detail |
|---|---|
| Raspberry Pi 4 Model B | 2 GB, €57.90 from BerryBase |
| Power supply | Official Raspberry Pi USB-C, 5.1 V / 3 A, white |
| Storage | 256 GB A2 microSD (Amazon) |
| Case | Acrylic layer case (open sandwich, GPIO exposed) + 4-piece adhesive heatsink set |
| Video | Official micro-HDMI (D) → HDMI (A socket) adapter cable, 23.5 cm |
| Climate sensor | Seeed **Grove SHT31** — I²C, ±0.3 °C / ±2 % RH |
| Presence sensor | Seeed **Grove PIR** (BISS0001) — digital, 3–5 V. **Not available at the moment:** used in another project. Sven will buy a new Grove one later; presence and sleep are postponed until then (2026-12-27) |
| Sensor cabling | Grove adapter cable, 4-pin Dupont female → Grove male, pack of 5 |
| Display | **Xyvolve PM1561**, 15.6" 1920×1080 IPS matte, claimed 350 cd/m², includes EU PSU. Ordered, not yet delivered |
| Frame | IKEA SANNAHED 50×50 (6 cm deep, €18.99) — not yet purchased |
| Mirror | Self-adhesive mirror film, ~30 % transmission grade — not yet purchased |

### Deliberately rejected

- **Laptop panel + eDP driver board** — cheaper and brighter, but more assembly
  effort than wanted. Revisit only if the portable monitor fails S1.
- **Waveshare mmWave presence sensor** — better sensing (presence vs motion) but
  needs test-clip cabling that was judged too fiddly. Drop-in `IPresenceSource`
  replacement later if the PIR's stillness blindness becomes annoying.
- **DHT22** — same price bracket as SHT31 but uses a bit-banged single-wire
  protocol that's unreliable under non-realtime Linux. Don't suggest it.
- **Cross-compilation toolchain** (cross-compiler + sysroot) — not needed. Builds
  for the Pi run on the desktop in an emulated arm64 container instead, see
  "Building for the Pi" (changed 2026-12-27; before that: build natively on the Pi).

---

## Physical constraints that drive software decisions

### Brightness is the binding constraint

Two-way mirror film transmits roughly **30 %** of light. A 350 cd/m² panel
therefore delivers about **105 nits** to the viewer — and the 350 figure is an
unverified manufacturer claim from an unknown brand.

Non-negotiable UI rules follow from this:

- Pure black background, near-white text
- No mid-greys, no thin fonts (weight ≥ 400, prefer 500)
- No hairline borders, no subtle opacity, no soft gradients (film smears them)
- Start the type scale **larger** than instinct suggests
- Final legibility tuning happens on the device, behind the actual glass

### Portrait layout, 1080×1920

The monitor is mounted rotated. A bare 15.6" panel is roughly 36 × 21.5 cm, so
in portrait it occupies ~21.5 cm of the frame's 50 cm width, leaving a ~28.5 cm
full-height clear mirror strip beside it.

This matters because a plane mirror shows you **twice its own size**, independent
of viewing distance. A 50 cm tall mirror covers 1 m of body; a 28.5 cm wide strip
covers shoulder width. When the display is off the whole 50 × 50 is mirror —
the screen costs no mirror area.

All QML is authored in **1080×1920 portrait coordinates** regardless of which
graphics platform wins.

### The cavity must be matte black

Every surface visible through the mirror film. Otherwise the empty area around
the panel reads as a lighter rectangle and the illusion collapses. Black felt for
flat areas, matte spray for the frame's inner rebate.

### Sensor placement

- **PIR cannot see through the mirror.** Infrared doesn't pass through glass, and
  certainly not through metallised film. The dome must poke through a hole in the
  frame's bottom edge.
- **The climate sensor must be outside the frame.** The Pi and the backlight warm
  the cavity by several degrees; mounted inside it would report the frame's
  temperature, not the room's. Mount it on a cable outside, or in a ventilated
  housing on the frame's exterior.

---

## GPIO wiring

### Rules that matter

**GPIO is 3.3 V and is not 5 V tolerant.** 5 V on an input can destroy the pin or
the SoC. Standing rule: **power Grove sensors from 3.3 V, never 5 V.** A module's
digital output swings to its own VCC, so a module at 3.3 V is safe by
construction, with no level shifting needed.

Note: Seeed's wiki documents the Grove PIR's 3–5 V operating range but **does not
state its SIG output voltage**. Powering at 3.3 V sidesteps the question.

**Three numbering schemes exist and disagree.** libgpiod uses BCM numbers.
`PLAN.md` specifies `"line": 17`, which is **BCM GPIO17 = physical pin 11**. Not
physical pin 17 — that's a 3.3 V power pin. This is the most common source of
"correct code reads nothing."

**I²C pins are not a free choice.** The SoC's I²C-1 controller is hardwired to
GPIO2/GPIO3 = physical pins 3 and 5. The Pi has 1.8 kΩ pull-ups built in on those
pins, so no external resistors are needed.

### Planned wiring

Grove cable colours are standard: yellow = signal 1 (SCL on I²C), white =
signal 2 (SDA on I²C), red = VCC, black = GND.

**Grove SHT31 (I²C, address 0x44):**

| Grove wire | Pi physical pin | Function |
|---|---|---|
| Yellow (SCL) | 5 | GPIO3 / SCL1 |
| White (SDA) | 3 | GPIO2 / SDA1 |
| Red (VCC) | 1 | 3.3 V |
| Black (GND) | 6 | GND |

Why 0x44: the SHT3x has an **ADDR pin** that sets the lowest address bit —
tied to GND → `0x44`, tied to VDD → `0x45`. The board decides, not the chip;
Seeed's wiki lists only 0x44 for the Grove board and documents no jumper. Other
breakouts can be at 0x45, which is why `ClimateSensorLib` takes the address as a
parameter. Addresses here are the **7-bit** form, which `i2cdetect` and the
`I2C_SLAVE` ioctl use; datasheets and Arduino code sometimes quote the shifted
8-bit form (`0x88`/`0x89`) — same device.

**Grove PIR (digital):**

| Grove wire | Pi physical pin | Function |
|---|---|---|
| Yellow (SIG) | 11 | GPIO17 |
| White (NC) | — | leave unconnected |
| Red (VCC) | 17 | 3.3 V |
| Black (GND) | 9 | GND |

**Nothing is wired yet.** Sensors are unconnected pending hands-on verification
against Seeed's documentation.

### Bench habits

- Power the Pi down before changing wiring
- Verify red/black before applying power — reversed polarity kills the module
- Confirm with `i2cdetect` and `gpiomon` before writing any code

---

## Development environment

### Desktop (Sven's machine)

- **Bazzite** (Fedora-based, immutable/rpm-ostree). Package layering is
  discouraged — containers are the sanctioned route for dev tooling.
- Qt from the **official online installer** in `~/Qt`, with its bundled CMake and
  Ninja in `~/Qt/Tools`. gcc/g++ are present on the base image.
- **Qt 6.8.2** (6.8 LTS, from the installer's Archive section) in
  `~/Qt/6.8.2/gcc_64`, the same version as the Pi, to avoid drift between
  desktop and target.
- Project lives in `~/Development/` (`/var/home/Sven/...` on Bazzite — `/home`
  is a symlink to `/var/home`).
- IDE: **VS Code as a Flatpak** (`com.visualstudio.code`) with the Qt
  extensions; Qt Creator is the alternative. Configure from the repo root —
  `libraries/*/CMakeLists.txt` aren't standalone projects.
- **Builds run inside that Flatpak**, against its freedesktop SDK (25.08):
  `build/` was configured with the SDK's `/usr/bin/cmake` and `/usr/bin/c++`.
  This matters for anything using Qt Quick, see Gotchas. From a terminal:
  `flatpak run --command=bash com.visualstudio.code`, then the usual
  `cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=/home/Sven/Qt/6.8.2/gcc_64`.
- **`Application/run.sh` builds and runs the app**, here and on the Pi. Off the
  Pi it builds through the VS Code Flatpak by itself (into `build-x86_64/`,
  separate from VS Code's `build/`) and opens a window; extra options go to
  the app (`--window 1080x1920`; Q quits). Off the Pi
  there is no sensor, so it shows the clock and a climate error, nothing else.
  The binary runs fine on the host; only building needs the SDK.
- Debugger is **GDB** (`gdb`), not bundled by Qt on Linux.
- Flutter for `web_monitor/` — toolchain setup not documented yet.

Desktop builds need no distrobox: a matching Qt 6.8 is installed on the host. Only
the build for the Pi uses one, see the next section.

**Do not share a build directory between host and container** — CMake bakes
absolute compiler paths into `CMakeCache.txt`.

### Building for the Pi (decided 2026-12-27, not set up yet)

Sven builds for the Pi **on the desktop** and copies a `.tar.gz` over. Don't design
this from scratch: his MitoApp already does it, and it works. Model:
`~/Development/MitoApp/pi-build.sh`, explained in that repo's `README.md`,
"Raspberry Pi".

How it works there:

- The build runs in the distrobox **`pi-build`**: Debian Trixie **arm64**, run
  through `qemu-user-static`. This is emulation, not cross-compiling: the compiler
  itself is an ARM program, the same GCC and Qt 6.8.2 packages as on the Pi. No
  sysroot, no toolchain file. The box exists already (checked 2026-12-27) and can
  be shared by both projects.
- `sudo` doesn't work in that box, so packages are installed from outside with
  `podman exec --user root pi-build apt-get install …`.
- The script calls itself inside the box, sets a clean `PATH` (the desktop's has
  x86 tools), and uses one job per 1 GB of free memory.
- `cmake --install … --strip` fills a staging folder, which is then packed. Qt is
  not in the archive; it comes from apt on the Pi.
- It is several times slower than a native build. Mito's README says about 20
  minutes for a full build on this desktop; incremental builds are much shorter.

What SmartMirror needs differently:

- **An `install()` rule.** `Application/CMakeLists.txt` has none yet. QML, fonts
  and the provider libraries are compiled into the binary, so the binary is all
  there is to install.
- **Its own build directory** and its own packages: `qt6-base-private-dev` (display
  power, once `DisplayPowerLib` exists) and later `libsystemd-dev`; none of Mito's
  multimedia, keychain or on-screen keyboard packages.
- **EGLFS, not labwc.** Mito runs under a Wayland compositor and restarts itself
  with a shell loop. The mirror needs a start script with the display setup from
  `Application/run.sh` (DRM node, hidden cursor, `ALWAYS_SET_MODE`), started by
  systemd. `run.sh` itself can't start a deployed copy: it expects the repo and
  its build directory.
- **`settings.json` lives next to the executable.** Mito keeps its data in
  `~/.local/share`, so it can swap the whole app folder on an update. Here a
  deploy must **unpack over the existing folder** and the archive must **never
  contain a `settings.json`**, or the Pi's settings are lost. The folder must be
  writable by the user the app runs as.

### Raspberry Pi

Raspberry Pi OS **Lite** (Trixie, Qt 6.8.2 from apt). Headless, SSH, zsh.
Reachable as `ssh pi` via `~/.ssh/config` with `ForwardAgent yes`, so the Pi can
`git pull` using the laptop's keys — no private key on the device.

Installed (the toolchain and `-dev` packages are only needed for building on the
Pi itself, which `Application/run.sh` still can):

```bash
# toolchain
build-essential cmake ninja-build git ccache

# Qt (qt6-base-private-dev is for the EGLFS display-power route)
qt6-base-dev qt6-declarative-dev qt6-base-private-dev
qml6-module-qtquick-controls qml6-module-qtquick-layouts
# the UI's line icons (checked installed 2026-11-14)
qml6-module-qtquick-shapes

# fonts — Lite has none, and EGLFS renders text as nothing without them
fonts-dejavu-core

# hardware
libgpiod-dev gpiod i2c-tools

# later: sd_notify watchdog
libsystemd-dev
```

Not yet checked: whether apt has **Qt HttpServer** / **Qt WebSockets** for the
web API (`apt search qt6-httpserver`, `apt search qt6-websockets`). This decides
the web transport — see `PLAN.md` Open items.

Swap: Trixie replaced `dphys-swapfile` with **`rpi-swap`** (zram + writeback
file, config in `/etc/rpi/swap.conf`, changes need a full reboot). zram is
compressed RAM and can't rescue a single oversized process, so a conventional
2 GB `/swapfile` was added as the link-step backstop. Both are active: zram at
priority 100, the file at -2, so the kernel fills compressed RAM first.

Measured: **169 MB used at idle on a fresh Lite boot, 1.6 GB available.** The
plan's 150–250 MB app estimate leaves comfortable headroom — swap is a
build-time net only.

### Gotchas hit so far

- `i2cdetect` lives in `/usr/sbin`, which isn't on a non-root user's PATH on
  Debian. Use `sudo` or the full path.
- The Pi's microSD slot is friction-fit and the card protrudes; the acrylic case
  can unseat it. Symptom is **solid red LED, no green at all** — meaning the
  bootloader never read the card. Reseat before suspecting anything else. This
  failure looks alarming but is pre-kernel, so it rules out filesystem damage.
- I²C must be enabled via `raspi-config` → Interface Options, then reboot.
- **On the desktop, `/dev/i2c-1` exists too and is an NVIDIA display (DDC)
  bus** the user can write to. Never send sensor commands to it; the S3 spike
  refuses to touch I²C unless `/proc/device-tree/model` says Raspberry Pi.
- **VS Code's QML language server crash-loops** ("write EPIPE", exit 127, then
  "crashed 5 times… will not be restarted"). Cause: the `qmlls` the Qt QML
  extension downloads needs `libodbc.so.2`, which neither Bazzite nor the
  Flatpak sandbox has. Fix: point it at the Qt install's own binary, which has
  no missing libraries —
  `"qt-qml.qmlls.customExePath": "/home/Sven/Qt/6.8.2/gcc_64/bin/qmlls"` and
  `"qt-qml.doNotAskForQmllsDownload": true`.
- **Qt Quick doesn't configure on the bare Bazzite host.** `find_package(Qt6
  COMPONENTS Quick)` fails with "Qt6Gui could not be found because dependency
  WrapOpenGL could not be found": the base image has `libGL.so.1` but no GL
  headers or `libGL.so` link symlink. The VS Code Flatpak's SDK has them, so
  configure and build in there (see Desktop above). A Core-only target such as
  `ClimateSensorLib` builds anywhere.
- **`QT_QPA_PLATFORM=offscreen` has no OpenGL here**: Qt Quick falls back to the
  software renderer (`QSG_INFO=1` prints "Loading backend software"). Fine for
  layout screenshots; it doesn't exercise the GPU path (Shapes' curve renderer,
  render-thread animators).

---

## Open questions

### The display (highest priority)

The software side is now proven (see "Graphics platform" below): the Pi can blank
a display and render portrait. What is **not** proven is this specific monitor's
behaviour. Run `spikes/s1-display-power/run.sh --manual` the day it arrives.

**These tests must happen inside Amazon's 30-day return window:**

1. Does it go **properly dark** under DPMS — not black-but-backlit, which glows
   grey through mirror film?
2. Does it re-sync reliably, 20 blank/wake cycles in a row?
3. Does it come back to a picture after mains loss, **without a button press**?
   Neither this vendor nor any competitor documents this, and it's unrecoverable
   once the mirror is assembled.
4. Is 350 cd/m² credible?
5. Actual outline dimensions, and where the active area sits within them —
   portable monitors have asymmetric bezels, so centre the *active area*, not the
   panel outline.

Mount it so the **ports and OSD buttons end up at the bottom** after rotation —
cable routing is easier and a power button sealed at the top behind glass is a
problem if test 3 fails.

### Graphics platform: RESOLVED — EGLFS (2026-09-12)

Spikes S1 and S2 both passed on the Pi, so **EGLFS it is** and no compositor is
needed. Don't re-litigate this:

- **Blanking works** via the private `QPlatformScreen::setPowerState()` route
  (`qt6-base-private-dev` → `Qt6::GuiPrivate`). The fallback ladder in Risk 1 is
  not needed.
- **Portrait works** via a single rotated wrapper `Item` in QML.
  `QT_QPA_EGLFS_ROTATION` remains irrelevant — it does not apply to Qt Quick,
  confirmed against Qt 6.11 docs, and no Qt version changes that.
- Rotation is **90 or 270** depending on which way the panel is physically
  turned; 270 was right on the 4K test monitor. It lives in config.
- `QT_QPA_EGLFS_ALWAYS_SET_MODE=1` is needed to bring the panel back after a
  DPMS off (`run.sh` sets it).
- The Pi 4 exposes **two** `/dev/dri` nodes (v3d vs vc4) with no guaranteed
  numbering; opening the render-only one gives a silent black screen.
  `run.sh` picks the display node by looking for connectors under
  `/sys/class/drm/<card>-*`.

**No scaling in the app.** On the target 1920×1080 panel a 1080×1920 canvas
rotated a quarter turn maps exactly 1:1, so there is nothing to scale and text
stays crisp. The spike's `fit` option exists only because the test monitor is 4K.

Relevant finding from research: **DDC/CI brightness control is likely a dead end**
on cheap portable monitors. There's an open ddcutil issue for Arzopa units where
EDID reads fine but DDC/CI never responds. That shortens the blanking fallback
ladder in Risk 1 — expect to go straight from the private-Qt-API route to CEC or
a MOSFET, skipping `ddcutil`.

Consequently, **continuous brightness control should be assumed unavailable**.
Implement dimming as a black overlay with variable opacity in QML. Full on/off
via DPMS is a separate mechanism and works regardless of DDC/CI support.

### Also unresolved

- Panel aspect ratio confirmed 16:9, so 1080×1920 portrait holds. If a future
  panel is 16:10, the layout budget in `PLAN.md` §2 changes.
- DWD Warncell ID needs a one-time lookup.
- BVG stop IDs, line whitelists, walk times and headsigns need filling in.
- Web side: transport (apt check above), whether a web client keeps polls at
  full rate while the panel sleeps, and whether the web app ever writes. All in
  `PLAN.md` Open items. The web API has no auth: LAN / VPN only, never
  port-forwarded.

---

## Working preferences

- **Sven wants to understand, not be handed answers** — especially for hardware.
  Explain the mechanism.
- **Be explicit about confidence.** Distinguish what's verified against primary
  sources from what's inference. He checks, and has caught errors.
- Prefer primary sources for anything electrical:
  - [Raspberry Pi GPIO docs](https://www.raspberrypi.com/documentation/computers/raspberry-pi.html#gpio)
  - [pinout.xyz](https://pinout.xyz/)
  - [Grove PIR wiki](https://wiki.seeedstudio.com/Grove-PIR_Motion_Sensor/)
  - [Grove SHT31 wiki](https://wiki.seeedstudio.com/Grove-TempAndHumi_Sensor-SHT31/)
    (the older `Grove-Temperature-Humidity-Sensor-SHT3x/` URL is a 404)
  - [Sensirion SHT3x-DIS datasheet](https://sensirion.com/media/documents/213E6A3B/63A5A569/Datasheet_SHT3x_DIS.pdf)
    — commands, CRC, ADDR pin, timing
- Note that **libgpiod v1 and v2 differ substantially** and most tutorials online
  still show v1. This project uses v2.
- Getting a wiring answer wrong costs a board. Getting a Qt answer wrong costs a
  compile error. Calibrate caution accordingly.
