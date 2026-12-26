# Spike S1 / S2 — display blanking + portrait rotation

Answers two questions from `PLAN.md` §3a that can't be settled by reading docs:

1. **S1 — can we actually blank this monitor, and does it come back?**
2. **S2 — does portrait rotation need a QML wrapper, or can the display stack do it?**

It runs one blank/wake cycle (10 s on → off → 10 s → on) and renders a rotation
test pattern you read off the physical panel.

---

## On the Pi: just use the script

```bash
./run.sh                 # build, then run with the right Pi settings
./run.sh --manual        # ...and drive the display with the keyboard
./run.sh --cycles 20     # ...and run the re-sync reliability test
./run.sh --no-build      # skip the build, just run
./run.sh --clean         # delete the build dir first
```

Unrecognised arguments pass straight through to the app, so `./run.sh --help`
lists the app's own options.

It handles the things that are easy to get wrong:

- **Picks the right DRM device.** The Pi 4 exposes the GPU as *two* `/dev/dri`
  nodes — one for 3D (v3d), one for display (vc4) — and the kernel makes no
  promise about which is `card0` and which is `card1`. If Qt opens the
  render-only node you get a **silent black screen with no error**. The script
  finds the display node by looking for connector entries in
  `/sys/class/drm/<card>-*` (only the display node has them, so no `modetest`
  needed) and pins it via a generated `QT_QPA_EGLFS_KMS_CONFIG`. It also prints
  each connector's status, which tells you at a glance which HDMI port your
  monitor is on.
- Sets `QT_QPA_EGLFS_ALWAYS_SET_MODE=1`, which you are likely to need to get the
  panel back *after* a DPMS off.
- Builds with `-j2` (higher can OOM the linker on 2 GB) and uses `ccache` if
  present.
- Names the build dir `build-$(uname -m)`, so a host build dir and a Pi build
  dir can never be confused — CMake bakes absolute compiler paths into
  `CMakeCache.txt` and they don't travel.
- Warns if you're missing the `video`/`render` groups, which otherwise surfaces
  as a cryptic EGL failure.

`QT_QPA_PLATFORM` is only defaulted, not forced, so
`QT_QPA_PLATFORM=wayland ./run.sh` works for sanity-checking on the desktop.

---

## Manual build

### Desktop (Bazzite, Qt 6.8.2 from the online installer)

```bash
cmake -B build -S . -DCMAKE_PREFIX_PATH=$HOME/Qt/6.8.2/gcc_64 -G Ninja
cmake --build build
```

### Raspberry Pi (Pi OS Lite Trixie, Qt 6.8.2 from apt)

```bash
sudo apt install qt6-base-dev qt6-declarative-dev qt6-base-private-dev
cmake -B build -S . -G Ninja
cmake --build build -j2          # -j2 on 2 GB: -j4 can OOM the linker
```

`qt6-base-private-dev` is what provides `Qt6::GuiPrivate`, i.e.
`<qpa/qplatformscreen.h>`. CMake fails with an explicit message if it's missing.

> Note on the private header: forum posts tell you to hand-add an include path
> like `.../QtGui/6.8.2/QtGui`. Don't — linking `Qt6::GuiPrivate` sets the paths
> for you and doesn't break when the Qt patch version changes.

---

## Run

```bash
./build/s1-display-power --help
```

| Flag | Default | Purpose |
| --- | --- | --- |
| `--rotate <deg>` | `auto` | `auto` rotates a portrait canvas onto a landscape surface — what the real app does. Pass `0` to reproduce the *failure* case |
| `--on-seconds <s>` | `10` | Visible time before blanking |
| `--off-seconds <s>` | `10` | Blanked time |
| `--cycles <n>` | `1` | Blank/wake cycles. **`--cycles 20`** runs the re-sync reliability test |
| `--backend <name>` | `auto` | `auto`, `qt`, `wlopm`, `overlay`, `null` |
| `--window <WxH>` | `1280x720` | Window size off-device (ignored on eglfs) |
| `--fit` / `--no-fit` | on off-device, off on eglfs | Scale canvas to fit. Off on the device so a canvas that doesn't fit is *visibly clipped* — that's the finding |
| `--exit-after` | off | Quit when cycles finish instead of staying up |
| `--manual` / `-m` | off | Skip the automatic cycle; drive the display from the keyboard |

### Keyboard control

Type these **in the SSH session**, each followed by Enter:

| Key | Action |
| --- | --- |
| `5` | Toggle display power |
| `r` | Rotate the canvas by 90° — compare orientations without restarting |
| `f` | Toggle fit-to-screen (scales up as well as down) |
| `q` | Quit, restoring power |

Qt's own key handling doesn't see these. Under EGLFS Qt reads keyboards from
`/dev/input` — hardware plugged into the Pi — whereas keys typed over SSH arrive
as bytes on the process's stdin. A single `QSocketNotifier` on stdin in `main()`
folds that fd into Qt's event loop, so reading never blocks the UI. That's the
whole implementation: no extra class, no terminal-mode fiddling.

**For the standby question, use `--manual`:**

```bash
./build/s1-display-power -platform eglfs --manual
```

Press `5`, then **leave it off for a minute or two**. DPMS only removes the
video signal; the monitor then decides on *its own* internal timer whether a
dead signal means standby, typically several seconds, and some cheap panels
never blank at all. A 10 s window is too short to conclude anything.

## ⚠️ Read this before running it on your desktop

**Real blanking cannot work on GNOME or KDE, and that is not a bug in this spike.**

Powering down an output requires being whoever owns the DRM device:

| Environment | Blanking | Why |
| --- | --- | --- |
| `eglfs` on the Pi | ✅ `qt` backend | The app *is* DRM master |
| labwc / cage / sway | ✅ `wlopm` backend | wlroots implements `wlr-output-power-management-unstable-v1` |
| **GNOME (Mutter)** | ❌ impossible | That protocol is wlroots-specific; Mutter doesn't implement it |
| **KDE (KWin)** | ❌ impossible | Same |

Wayland deliberately gives ordinary clients no way to switch your monitor off.
So on a GNOME/KDE desktop `auto` selects the **`overlay`** backend, which
simulates blanking by painting the scene black, and the report says so
explicitly. That still exercises the cycle logic, the timings and the sleep
fade — but **S1 is a device-only test.**

Usefully, the overlay also demonstrates the failure mode S1 has to rule out: a
black-but-still-backlit panel. On your desktop it just looks black; behind 30 %
transmission mirror film it would read as a visible grey rectangle.

**Safety net:** the display is restored to ON via `aboutToQuit`, including on
Ctrl-C (SIGINT/SIGTERM are caught). This matters because under EGLFS there is no
compositor — if the process died with the panel blanked, nothing else holds DRM
master to turn it back on, and you'd be staring at a dark monitor assuming the
hardware failed.

---

## S1 — the blanking test

```bash
# On the Pi, over SSH. EGLFS route (app is DRM master):
./build/s1-display-power
```

The console tells you when it issues each request. **The pass/fail criterion is
your eyes, not the exit code:**

> A black-but-still-backlit LCD glows grey through 30 %-transmission mirror film
> and is a **FAILURE**, even though every call will have reported success.

Watch for `state read back:`. If you asked for off and it still says `On`, the
backend is a no-op on that platform — `QPlatformScreen::setPowerState()` is a
virtual with an *empty* base implementation, so it compiles, runs, reports
success and does nothing unless the backend overrides it (eglfs_kms does). The
spike flags this automatically.

If EGLFS blanking fails, try the Wayland route — both tools are packaged for
arm64 in Trixie:

```bash
sudo apt install labwc wlopm wlr-randr qt6-wayland
labwc &
QT_QPA_PLATFORM=wayland ./build/s1-display-power --backend wlopm
```

If that works, the fork in `PLAN.md` §3a is settled in Wayland's favour and
Risk 1 disappears — no private API, no version pinning, no fallback ladder.

Expect `ddcutil` to be a dead end on this monitor class (see CLAUDE.md), so the
remaining fallbacks are CEC or a MOSFET on the panel's 12 V line.

### Also answer these while you're here

These are the CLAUDE.md open questions with the 30-day return deadline:

- **Re-sync reliability** — `--cycles 20`. Does it come back every single time?
- **Recovery after mains loss** — pull the monitor's power mid-run, restore it.
  Does a picture return **without a button press**? Undocumented by every vendor
  and unrecoverable once the mirror is assembled.
- **Wake latency** — the console prints a timestamp when the on-request is
  issued; stopwatch how long until a readable image. The API call returns in
  ~0 ms, so all real latency is the monitor's own re-sync. If it's multiple
  seconds, both the PIR timeout and the wake-reveal animation need rethinking.

---

## S2 — the rotation test

This part **does** work on the desktop — rotation is pure Qt, no hardware
involved. Run it on Bazzite first.

```bash
# Deliberately set the env var Qt documents as not applying to Qt Quick:
QT_QPA_EGLFS_ROTATION=90 ./build/s1-display-power --rotate 0 --no-fit
```

Expected result, and the point of the exercise: the console reports
`QT_QPA_EGLFS_ROTATION : 90` and `Qt reports screen as : LANDSCAPE`, while the
`Orientation` line reads **MISMATCHED** and the frame border is red.
(`--no-fit` is needed off-device because fitting is the default there.)

> **On a screen larger than 1920×1080 — a 4K test monitor — do not judge
> rotation by clipping.** A 1080×1920 canvas fits inside 3840×2160 in *both*
> orientations, so nothing ever clips and the frame tells you nothing. Judge it
> by the `Orientation` line, by the border colour, and by whether the on-screen
> text reads sideways. Press `f` to scale the canvas up and fill the screen,
> which makes the orientation obvious. The app prints a warning when it detects
> this case.

Then just:

```bash
./build/s1-display-power
```

which defaults to `--rotate auto` and rotates 90° because the canvas is portrait
and your screen isn't. Or force it: `--rotate 90`.

The frame border turns green, all four edges and all four corner markers (TL/TR/
BL/BR) are visible, and `TOP EDGE` / `BOTTOM EDGE` read correctly along the
panel's physical top and bottom once the monitor is mounted rotated.

**Why the env var is ignored** (so you don't keep re-testing it): it rotates the
*raster backing store* used for QWidget software rendering. Qt Quick has no
backing store — it renders through the RHI straight into the window surface.
Rotating that needs either render-to-texture plus a rotated blit, or a KMS plane
transform. The first *is* what the QML wrapper does; the second is what VC4 can't
do at 90°. So the wrapper isn't a workaround for a missing feature — it **is**
the rotation, written in QML. Confirmed still documented in Qt 6.11, so no Qt
version changes it.

### Still genuinely unresolved — worth attacking here

In descending order of value:

1. **Does the Xyvolve's own OSD have a rotation setting?** Cheapest thing to
   check, and it would be the cleanest answer of all: free, invisible to
   software, works under either graphics platform.
2. `modetest -c` / `kmsprint` — does the HDMI connector expose a `rotation`
   property with 90/270 bits, or only `rotate-0` / `rotate-180` / reflect? This
   is the direct test of the VC4 claim, which is the weakest assertion in the
   plan.
3. `wlr-randr --output HDMI-A-1 --transform 90` under labwc — confirm a Qt
   Wayland app then reports a **1080×1920** screen (the console prints this).
   Mostly a sanity check on the Wayland route.
4. Does Qt's `eglfs_kms` honour the connector's `panel_orientation` property?
   Probably not, but `qeglfskmsscreen.cpp` in qtbase is the primary source.

### Bonus: the grey ramp

The test pattern includes a 10-step greyscale ramp. Photograph it through the
mirror film and count how many steps stay distinguishable. CLAUDE.md predicts the
dark end vanishes at ~30 % transmission — this is the measurement behind the
"no mid-greys" UI rule, and it also gives you a real number for question 4
(is 350 cd/m² credible?).

---

## Record results here

| # | Question | Result |
| --- | --- | --- |
| S1.1 | Panel goes properly dark (not black-but-backlit) | pending — needs the Xyvolve |
| S1.2 | Survives 20 blank/wake cycles | pending |
| S1.3 | Recovers after mains loss, no button press | pending |
| S1.4 | Wake latency (power-on → readable image) | pending |
| S1.5 | Winning backend | **qt-private (`QPlatformScreen`) — works** |
| S2.1 | `QT_QPA_EGLFS_ROTATION` ignored by Qt Quick | **yes, as documented** |
| S2.2 | QML rotation wrapper works under EGLFS | **YES** |
| S2.3 | Correct rotation value | **270°** on the test monitor; confirm on the real panel |
| S2.4 | Monitor OSD has rotation | not needed |
| — | Grey ramp steps visible through film (of 10) | pending — needs film |
| — | **Graphics platform decision** | **EGLFS. No compositor.** |

Both software questions are answered, so §3a is closed. What remains is
monitor-specific and waits on delivery.

Then write the outcome back into `PLAN.md` §3a and delete this spike.
