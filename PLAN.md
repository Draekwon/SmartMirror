# SmartMirror — Implementation Plan

## Context

Build a smart-mirror application: a 15–16" panel in **portrait** behind two-way mirror glass, driven by a **Raspberry Pi 4B (2 GB)**, written in **Qt 6 / C++ / QML** running on **Raspberry Pi OS Lite + EGLFS** (no desktop). It must show clock, indoor climate (Grove SHT31 over I2C), outdoor weather + today's forecast, next departures for four nearby stops, and a warnings area; and it must blank the display when nobody is there, waking on a Grove PIR (BISS0001) motion sensor.

The repo is currently empty (one `.gitignore`). Everything below is greenfield. **Sven is implementing this himself as a learning exercise** — this plan defines architecture, decisions, sequencing and known footguns, not code.

### The content budget

Transit is capped at **2 departure rows per stop, total** — including both directions. The rule generalises without special cases:

> Each stop gets 2 rows, split evenly across however many directions are active for that stop in the current mode. One active direction → 2 departures of it. Two active directions → 1 departure each.

Three stops run one direction; the fourth runs both. That's **8 departure rows + 4 stop headers**, not 16 rows — comfortable on 1080×1920 even with mirror film eating ~60% of the light, and it leaves enough slack to spend on type size and a permanently reserved warnings area (see §2).

The destination modes still do the heavy lifting: they decide *which* direction is the active one per stop, so the cap never has to discard something you wanted.

---

## 1. Design decisions

| Decision | Choice | Why |
|---|---|---|
| Process model | **Single Qt process**, sensors behind interfaces on the event loop | The app must hold DRM master to control display power, so it must own the display anyway. A separate daemon doubles the IPC surface and buys nothing here. |
| Transit API | `https://v6.bvg.transport.rest` | Free, keyless, live delays, 100 req/min. Covers Berlin bus + U-Bahn + S-Bahn in one API. |
| Weather API | `https://api.open-meteo.com/v1/forecast` | Free, keyless, DWD ICON model for Germany, WMO weather codes, `current`/`hourly`/`daily` in one call. |
| Warnings | DWD warnings feed + **BVG `remarks` from the departure fetches** | There is **no standalone disruption endpoint** on transport.rest v6. Remarks ride along on the departures responses you already make — zero extra requests, and pre-filtered to your lines, which is exactly what you want. |
| Walk time | Static per-stop `walkSeconds` in config + per-departure reachability state machine | Zero API cost, no failure modes, accurate enough. |
| Config | `/etc/smartmirror/config.json`, hot-reloaded via `QFileSystemWatcher` | Display-only device; no on-screen input to build. |
| GPIO | **libgpiod v2**, chip located **by label** (`pinctrl-bcm2711` on Pi 4), edge-event fd wrapped in `QSocketNotifier` | Interrupt-driven, no polling; label lookup keeps it portable if the Pi is ever swapped. |
| Graphics platform | **EGLFS** — decided 2026-09-12 by Spikes S1 + S2 | Both blanking and portrait rotation work under EGLFS on the Pi, so the only reasons to add a wlroots compositor are gone. Fewest moving parts. See §3a. |
| Portrait | **Rotate the scene in QML** — confirmed working | One wrapper Item in `Main.qml`. Direction is 90 or 270 depending on how the panel is physically mounted; keep it in config. |
| OS / Qt | **Pi OS Trixie (Qt 6.8.2 from apt)** | Bookworm ships Qt **6.4.2** — old for QML tooling, and you want the Pi's Qt version close to your desktop's since the DPMS path uses version-pinned private headers. |
| Climate | Raw I2C on `/dev/i2c-1` (`SHT3x` single-shot, CRC-8 checked) | Sven's stated preference for the learning value. Kernel `sht3x` hwmon driver (`dtoverlay=i2c-sensor,sht3x`) kept as a `HwmonClimateSensor` fallback. |
| Display power | `QPlatformScreen::setPowerState()` (Qt **private** API) | `vcgencmd display_power` is dead under KMS, and no external tool can touch DRM while Qt is master. This is the only working path — see Risk 1 for the fallback ladder. |
| Hardware | **Pi 4B 2 GB** — fine at runtime | See §3. Runtime is easy (static scene, ~150–250 MB RSS). The constraints are *compiling* on 2 GB and *heat* in a sealed frame, not rendering. |

### Destination modes

Three modes, resolved from the wall clock by an ordered rule list; each mode maps *stop → which direction(s) to expand*:

- `work` — weekdays, morning window
- `friend` — weekends
- `home` — the fallback outside any window: show the **inbound** directions (getting back)

The `home` fallback is what keeps the mirror useful at 19:00 on a Tuesday. One mode is active at a time, so only ~8 departure rows are ever candidates for display.

---

## 2. Layout (portrait 1080×1920)

Vertical zones, top to bottom. Heights are a starting budget — final values get tuned **on device, behind the actual glass**.

| Zone | ≈ Height | Content |
|---|---|---|
| Status bar | 40 | Health dots (transit / weather / DWD / sensors), last-update age, **SoC temperature**. Dim, top-right. |
| Clock block | 260 | Time at ~180 px glyphs; date + active mode ("Mon 14 Sep · Work") beneath. |
| Climate strip | 160 | Two cells: **INSIDE** temp big + humidity small · **OUTSIDE** temp big + humidity + condition icon. |
| Forecast strip | 210 | Header line "Max 14° / Min 6° · Sunset 19:42", then 6–7 columns: hour, icon, temp, precip %. Next ~12 h in 2 h steps. |
| **Next Best bar** | 80 | **The answer.** One line: `U7 → Rudow · leave in 4 min`, accent-coloured. |
| **Departure board** | 780 | 4 stop cards, **stable config order**. |
| Warnings | 200 | **Fixed and permanently reserved** — see below. |
| Zone gaps + page padding | ~190 | 6 × ~24 gaps, 24 top/bottom. |

Total ≈ 1920. The 2-rows-per-stop cap is what buys this: the board only needs 780 px, so warnings get a **permanently reserved fixed-height region instead of a collapsing one**. That removes the whole class of mid-glance reflow bugs — the board never moves, whether there are zero warnings or five. When empty the region shows nothing; when there are more warnings than fit, it **cross-fades between pages every ~8 s** (paged, not a scrolling marquee — see the animation rules below).

**SoC temperature lives in the status bar and costs zero pixels.** It's diagnostics, not glanceable content, so it does not get a card — it sits dim in the top strip (`48°`) alongside the health dots, and only earns attention by changing colour: normal → amber above `warnTempC` → red above `critTempC` or if the throttle flag is ever set. Above the warn threshold it *also* escalates into the warnings region, reusing the machinery that's already there. Display format `48° (max 61° today)`, since the maximum is the number that tells you whether the enclosure works.

**Stop card** (≈180 px): header row ~44 px (mode icon + stop label + `7 min walk` badge) · **2 departure rows @ ~66 px**. 4 × 180 + 3 × 20 gaps = 780 px. No collapsed opposite-direction line is needed any more — the one stop that cares about both directions simply spends its two rows one-per-direction.

**Departure row** (≈66 px), left → right: line badge (BVG colours — U blue, S green, bus purple) · headsign (elided) · platform (small) · countdown right-aligned, large (`in 7′`) with delay suffix (`+3`) in amber.

Reachability colouring, driven by `departure.when − now − walkSeconds`:
`reachable` normal · `hurry` (< 2 min slack) amber · `missed` hidden (roll to the next departure).

**Rejected:** rotating/paged cards — you glance at a mirror for three seconds and rotation guarantees you miss what you needed. **Rejected:** sorting cards by urgency — cards reshuffling under your eyes is visual noise; the Next Best bar delivers the urgency signal instead, against a stable board.

**Mirror-film constraints, non-negotiable:** pure black background, near-white text, **no mid-greys, no thin fonts** (weight ≥ 400, prefer 500), no hairline borders, no subtle opacity. Contrast that reads fine on your laptop will vanish behind the glass.

### Animation language

Performance is not the constraint here (§3) — the display is off ~99 % of the time, so animation is essentially free. **Glance legibility** is the constraint: you look at this for about three seconds, so transitions must help you parse a change, never make you wait to read something. Ambient animation is allowed as well (animated weather icons, see below). Keep a shared `Theme.durationFast` (~150 ms) / `Theme.durationMedium` (~300 ms) and one easing curve (`Easing.OutCubic` for entrances) so the whole UI moves as one system.

Where animation earns its place, roughly in order of how often you'll see it:

| Moment | Treatment |
| --- | --- |
| **Wake reveal** | The one you see every single visit, so it deserves the most care. Zones fade + rise ~12 px, staggered top-to-bottom by ~40 ms, ~300 ms each. Clock and Next Best bar first — the answer lands before the detail. |
| **Sleep** | Fade the whole scene to black over ~600 ms, *then* DPMS off. Prevents the abrupt "power cut" feel and hides the panel's own backlight decay. |
| **Countdown tick** | Minute changes slide the digits up and cross-fade (~150 ms). Never a hard swap — a silent digit change is easy to misread. |
| **Departure roll-off** | When a departure becomes unreachable it animates out and the next slides up, via `ListView` `remove` / `displaced` transitions. This is the payoff for choosing `QAbstractListModel`: incremental row signals drive these for free, whereas a wholesale list rebuild can only flicker. |
| **Reachability state** | `Behavior on color` tweens reachable → hurry → missed. A colour easing into amber reads as a change; an instant swap reads as a redraw. |
| **Value updates** | Temperature, humidity, weather icon: short cross-fade so a refresh is visibly a refresh. |
| **Warnings paging** | Cross-fade between pages. |
| **Weather icons (ambient)** | Animated Meteocons icons loop while awake. Purely decorative, and allowed by choice (2026-10-18). If they get annoying: play once on wake and when the weather condition changes, then rest on a still frame. |

Avoid, on legibility grounds rather than cost:

- ~~**Perpetual decorative motion**~~ — **lifted 2026-10-18.** Ambient animation is allowed, starting with animated weather icons. Revisit if it turns out to be distracting during the three-second glance (fallback: play-once, see the table above). Soft glows and blur effects stay out, but that's a mirror-film rule (the film smears soft gradients into haze), not a motion rule.
- **Motion on content you're currently reading.** The departure board must not reflow mid-glance; this is why the warnings region is fixed-height and the card order is stable.
- **Long transitions.** Anything over ~350 ms means you're waiting on your own data during a three-second glance. (Applies to transitions that carry information; ambient loops don't hold up reading.)

Two Qt specifics that matter on a Pi 4:

- Prefer the **`Animator` types** (`OpacityAnimator`, `ScaleAnimator`, `XAnimator`) where they fit — they run on the **render thread**, so a JSON response landing mid-animation can't stutter it. Directly relevant here, since fetches complete at unpredictable moments. They need the threaded render loop, so don't reach for `QSG_RENDER_LOOP=basic` unless tearing forces it, and know that it costs you this.
- **Animate `opacity`, `scale`, `x`/`y` and `color` — not `width`, `height` or anchors.** The latter re-run layout every frame, which is the one genuinely expensive animation pattern in Qt Quick.

**Animated icons on the Pi's Qt 6.8 (checked 2026-10-18; details in `designs/icons/README.md`).** No route is drop-in, so test on the device first:

- **Lottie via `LottieAnimation`** (`import Qt.labs.lottieqt`) is the most realistic route. The Meteocons Lottie files use only shape layers (supported) and loop in 6 s at 60 fps. But Qt Lottie lists layer **masks as unsupported**, and Meteocons uses them wherever a sun or moon sits behind a cloud: 14 of the 22 WMO icons in the line style, 7 in fill. Gradient fills (fill style) aren't mentioned in Qt's docs either way. Licence is GPLv3/commercial, not LGPL. Debian package probably `qml6-module-qt-labs-lottieqt` (unverified; `apt search lottie`).
- **Animated SVG via `QSvgRenderer`** plays SMIL, but per Qt only transforms and colours. Meteocons' opacity fades (the most common effect) and stroke-dash animations likely won't play. A plain `Image` never animates an SVG.
- **`VectorImage` / `svgtoqml`** play SMIL and CSS animations only from **Qt 6.10**, which would mean leaving the apt Qt and the 6.8-pinned private display-power header.
- Whatever the route, the icons sit behind the same `awake` gate as everything else (§3).

---

## 3. Raspberry Pi 4B 2 GB — is it enough?

**Yes for running it. The 2 GB matters for building, and heat matters for the enclosure.**

**Rendering (fine).** A 1080×1920 UI scene with no video is nothing for VideoCore VI, animations included — see the duty-cycle argument below. Expect ~150–250 MB RSS, leaving well over a gigabyte spare. Qt Quick on the Pi 4 is a well-trodden path. Use the **HDMI0** port (the one next to USB-C) — it has the least driver weirdness. If you see tearing, `QSG_RENDER_LOOP=basic` is the lever, but note it costs you the render-thread `Animator` types (§2).

**Portrait: see §3a — this is an open decision, not a settled constraint.**

**Building on 2 GB (plan around it).** A Qt Quick app is ~25 translation units plus moc and `qmlcachegen`; the risk is the **link step OOM-ing** at high parallelism. Use `-j2`, add a 2 GB swapfile, and expect minutes not seconds. This only bites during M5/M6 — everything before that builds on your laptop. Only invest in a cross-toolchain + sysroot if on-device builds actually become the bottleneck; don't do it up front.

**Thermals — and the mirror monitors itself.** A Pi 4 in an open case inside a sealed mirror frame is the right hardware call, but the frame is still the thermal boundary, and the failure mode is silent: you wouldn't notice throttling until the UI started stuttering months later. So the app reads its own temperature and puts it on screen.

Two plain sysfs files, no `vcgencmd` subprocess, no root, no `video` group:

| File | Meaning |
| --- | --- |
| `/sys/class/thermal/thermal_zone0/temp` | SoC temperature in **milli**degrees C (`48312` → 48.3 °C) |
| `/sys/devices/platform/soc/soc:firmware/get_throttled` | Hex bitmask, kernel ≥ 4.14. **`0x0` = healthy**; the upper bits latch "this happened since boot" — so a non-zero value is proof of a past throttle even if the current temperature looks fine |

Reading two small files every 15 s (your 4×/min) costs microseconds — this is by far the cheapest provider in the app, and needs no network, no retry logic and no cache. `PiHealthProvider` keeps a **24 h ring buffer of samples so it can report today's maximum**, and it is the one provider that **keeps sampling while the display is asleep** — which is most of the day, and exactly when you can't see the screen. The throttle bitmask latching past events is what makes this trustworthy: a glance at the mirror tells you whether the enclosure has ever been in trouble, not just whether it is right now.

**Stay at 60 Hz and animate freely — the duty cycle makes this a non-issue.** The display is off for the overwhelming majority of the day. If the mirror is awake 15 minutes across all visits, that's a **~1 % duty cycle**; even pinning the GPU flat-out during that window contributes essentially nothing to the frame's steady-state temperature, which is set by the 99 % of the time spent idle with the panel dark. Capping to 30 Hz would trade away animation smoothness to save a rounding error. Don't.

There is exactly one animation rule worth enforcing, and it's about correctness rather than budget:

> **Nothing animates while the display is asleep.** An animation left running behind a dark screen is 100 % waste, and it's the one case where the duty-cycle argument stops protecting you.

Enforce this **structurally, not by discipline**: expose a single `awake` property and gate every animation's `running` on it, so it is impossible to leave an animator spinning behind a blank panel. This also matters for wake latency — the scene should be settled and idle at the moment DPMS brings the panel back.

(For completeness, if you ever do want the cap: `QT_QPA_EGLFS_KMS_CONFIG` pointing at JSON with a per-output `"mode"`, matched against the modes Qt enumerates. Check with `kmsprint` or `modetest` that the EDID even offers `1920x1080@30` — many 15.6" panels only list 60 Hz.)

---

## 3a. The graphics-platform fork (EGLFS vs. Wayland compositor)

**This is the one genuinely undecided architectural question, and it is worth resolving before M0 finishes.** It looks like a detail about rotation. It isn't: the same choice determines how display blanking works, and blanking is the project's highest-risk feature.

### The actual question: is there a compositor in the stack at all?

Terminology first, because "Wayland" gets used for three different things. Wayland is a **protocol**, not a program — there is nothing named Wayland to install. Under Wayland the **compositor *is* the display server**: where X11 had a separate X server, window manager and compositor, Wayland collapses all three into one process. So you pick a concrete compositor — `labwc` (Pi OS's default since Bookworm), `cage` (single-app kiosk, ~5k lines, purpose-built for exactly this), `weston`. **`wlroots`** is the shared library underneath labwc/cage/sway that handles DRM/KMS, input and output management; `wlr-randr` and `wlopm` work across all wlroots compositors because they speak its extension protocols, which are not part of core Wayland.

```text
EGLFS:     Qt app  ──(is DRM master)──>  DRM/KMS  ──>  panel
Wayland:   Qt app  ──>  labwc/cage  ──(is DRM master)──>  DRM/KMS  ──>  panel
```

**EGLFS** means "EGL full screen": the app talks straight to DRM/KMS and becomes DRM master itself. There is **no compositor**. That is exactly why it appeals for embedded work — one less process, no extra dependencies, nothing between the app and the display — and exactly why rotation and blanking are hard under it. With the compositor removed, nobody is left to do those two jobs except the app, and Qt Quick's renderer offers no output-level rotation, only per-item QML transforms.

A compositor, by contrast, **already** owns the output and **already** composites every client buffer into a final framebuffer. Adding a transform to that step is nearly free and invisible to the app; toggling output power is likewise just its job. Both are the compositor's natural responsibilities.

So: **rotation was never a Wayland limitation — it is the cost of having deleted the compositor.** Same for blanking. Neither is a KMS flaw; both are consequences of the app owning the display itself. Framed that way, the question is simply whether this project wants a compositor's services badly enough to pay for an extra process in the boot path.

### What the evidence actually says

**EGLFS route — portrait must be done in the QML scene.** This is confirmed by Qt's own documentation, not just forum posts. `QT_QPA_EGLFS_ROTATION` does support 90 / 180 / -90, but the docs state it "does not apply to OpenGL-based windows, **including Qt Quick**", and direct Qt Quick apps to "apply transformations in their QML scene instead." Below Qt, the display stack offers nothing either: `display_rotate` is inert under `vc4-kms-v3d` (the firmware isn't driving the display), the `video=HDMI-A-1:...,rotate=` cmdline only honours 0 and 180, and VC4 on the Pi 4 has no 90° hardware plane rotation. So under EGLFS the answer is a one-line wrapper:

```qml
Item { width: 1080; height: 1920; rotation: 90; anchors.centerIn: parent }
```

A 1080×1920 item centred in a 1920×1080 window and rotated 90° lands exactly on the panel. GPU cost is a rotated blit — irrelevant.

**This is not an unfixed bug, and a newer Qt won't change it — checked against Qt 6.11 docs, which still state the limitation verbatim.** Worth understanding *why*, so you don't keep re-testing it: `QT_QPA_EGLFS_ROTATION` rotates the **raster backing store** used for QWidget software rendering. Qt Quick has no raster backing store — it renders through the RHI directly into the window surface. Rotating that would require either render-to-texture plus a rotated blit, or a KMS plane transform; the first *is* what the QML wrapper does, and the second is what VC4 can't do at 90°. So the wrapper is not a workaround for a missing feature — **it is the render-to-texture rotation, written in QML rather than hidden inside Qt**, and it's architecturally correct and stable.

Note also that **Qt 6.8.3 is a patch release of the 6.8 LTS**: patch releases carry bug fixes, not behavioural changes, so a hypothetical fix in a later feature release could not arrive there anyway.

**Wayland route — the compositor rotates the output, and the app never knows.** Run a wlroots-based compositor (`labwc`, now shipped with Pi OS, or `cage` for single-app kiosk) and set `wlr-randr --output HDMI-A-1 --transform 90`. The Qt app uses the `wayland` platform plugin and simply sees a native 1080×1920 portrait screen. No wrapper, no rotated coordinate space.

**The decisive part is blanking, not rotation.** Under EGLFS the app is DRM master, which is exactly why nothing outside it can touch display power and why the only route left is Qt's private `QPlatformScreen::setPowerState()` — version-pinned private headers and a four-deep fallback ladder (Risk 1). Under Wayland the app is *not* DRM master, the compositor is; `labwc` implements `wlr-output-power-management-unstable-v1`, so `wlopm --off HDMI-A-1` blanks the panel through a real, stable protocol. **Both of the plan's top two risks are artifacts of choosing EGLFS.**

### Trade-offs

| | EGLFS | wlroots compositor + Qt Wayland |
| --- | --- | --- |
| Portrait | QML scene wrapper | `wlr-randr --transform 90`, app sees portrait natively |
| Blanking | Qt **private** API, version-pinned, fallback ladder | `wlopm --off`, documented protocol |
| Moving parts | Fewest — app owns the display | Extra daemon in the boot path |
| "Embedded" feel | Maximal; the original appeal | A compositor is arguably *correct* for a kiosk |
| Extra packages | none | `labwc`/`cage`, `qt6-wayland`, `wlr-randr`, `wlopm` |
| RAM / compositing | Direct to GPU | One extra compositing pass — negligible for a static scene |
| Risk | Concentrated in the private-API hack | Spread across more components, but each is documented |

> ### ✅ S1 RESULT (2026-09-12): EGLFS blanking WORKS
>
> Confirmed on the Pi against a 4K test monitor: the private
> `QPlatformScreen::setPowerState()` route blanks the display and brings it
> back. **This resolves Risk 1** — the four-deep fallback ladder (ddcutil → CEC
> → MOSFET) is not needed, and the main argument for adding a compositor is
> gone. The remaining cost of EGLFS is the version-pinned private header, which
> is a build concern rather than a "does it work at all" risk.
>
> Not yet tested on the actual Xyvolve panel (still undelivered), so the
> *monitor-side* questions stay open: properly dark vs. black-but-backlit,
> 20-cycle re-sync, mains-loss recovery, wake latency.
>
> ### ✅ S2 RESULT (2026-09-12): the QML rotation wrapper WORKS
>
> Confirmed on the Pi under EGLFS. (The first attempt showed nothing rotating,
> but that was a bug in the spike, not a finding: `QML_SINGLETON` on a publicly
> default-constructible class made the QML engine build its *own* `Diagnostics`
> instance, so QML read defaults forever. Fixed with
> `qmlRegisterSingletonInstance()`.)
>
> ### ✅ §3a DECIDED: take EGLFS. No compositor.
>
> Both halves work under EGLFS — blanking via the private `QPlatformScreen` API,
> portrait via the QML wrapper. The only reason to add a wlroots compositor was
> to get those two things, so that argument is gone. **Sticking with EGLFS**
> keeps the boot path minimal and drops `labwc`/`wlopm`/`qt6-wayland` from the
> image. Residual cost: the version-pinned private header, a build concern.
>
> **Rotation direction is 90 vs 270 depending on which way the panel is
> physically turned** — 270 was right on the test monitor. Keep it as
> `display.rotate` in config and confirm once the Xyvolve is mounted (ports at
> the bottom, per CLAUDE.md).
>
> **Do not build scaling into the real app.** `fit` was only needed because the
> test screen is 4K. On the target 1920×1080 panel a 1080×1920 canvas rotated a
> quarter turn occupies exactly 1920×1080 — a pixel-perfect 1:1 map, no
> resampling, so text stays crisp. Scaling is a spike-only dev convenience.

**Earlier leaning (now weakened by the S1 result):** the Wayland route — but for **blanking alone**, not rotation. Rotation turned out to be a solved one-liner under EGLFS (see above) and free under Wayland, so it barely moves the needle. What does is that EGLFS forces blanking onto version-pinned *private* Qt API with a four-deep fallback ladder, while a wlroots compositor makes it `wlopm --off` against a documented protocol. **Let Spike S1 decide this; S2 is now mostly confirmation.**

### Why this doesn't block M0

Either way, **all QML is authored in 1080×1920 portrait coordinates**, and the rotation wrapper is a single item in `Main.qml` switched by one `--rotate` flag (`0` on the desktop mock and under Wayland, `90` under EGLFS). Likewise `IDisplayPower` already abstracts blanking, so the outcome picks an implementation — `QtScreenDisplayPower` or `WlopmDisplayPower` — and touches nothing else. Build M0 now; let the spikes run in parallel.

---

## 4. Structure

```
CMakeLists.txt                     # Qt6: qt_add_executable + qt_add_qml_module
config/config.example.json
deploy/smartmirror.service         # Restart=always, WatchdogSec
fixtures/                          # recorded API JSON — the offline dev loop
src/
  main.cpp                         # CLI flags: --mock --window WxH --mode --fixtures --fail-*
  app/        AppController, Config, Clock (1 Hz tick), HealthRegistry
  presence/   IPresenceSource, GpiodPresenceSource, MockPresenceSource, PresenceController
  display/    IDisplayPower, QtScreenDisplayPower | WlopmDisplayPower, MockDisplayPower
  climate/    IClimateSensor, Sht3xI2cSensor, HwmonClimateSensor, MockClimateSensor
  health/     PiHealthProvider (sysfs temp + throttle bitmask, 24 h ring buffer)
  net/        HttpClient (QNAM + timeout, jittered backoff, ETag), JsonCache
  weather/    WeatherProvider, WeatherModel
  transit/    TransitProvider, StopWatch, DepartureModel (QAbstractListModel),
              ReachabilityCalculator, DestinationResolver, DisruptionAggregator
  warnings/   DwdWarningProvider, WarningsModel
qml/
  Main.qml
  theme/Theme.qml                  # singleton: colours, type scale, spacing
  components/ ClockBlock, ClimateStrip, ForecastStrip, NextBestBar,
              StopCard, DepartureRow, WarningList, StatusBar, StaleBadge, SocTemp
tests/                             # Qt Test, fixture-driven
```

**Config sketch** (`config.json`):

```jsonc
{
  // rotate: 90 or 270 — depends which way the panel is physically turned.
  // 270 was correct on the test monitor; confirm once the Xyvolve is mounted.
  "display": { "rotate": 270, "wakeSeconds": 90, "nightMode": { "from": "00:30", "to": "06:00" } },
  "location": { "lat": 52.52, "lon": 13.40, "dwdWarncellId": "..." },
  "sensors": {
    "pir":     { "chipLabel": "pinctrl-bcm2711", "line": 17, "activeHigh": true },
    "climate": { "bus": "/dev/i2c-1", "address": "0x44", "pollSeconds": 30 }
  },
  "piHealth": { "pollSeconds": 15, "warnTempC": 70, "critTempC": 78 },
  "transit": {
    "baseUrl": "https://v6.bvg.transport.rest", "pollSeconds": 45,
    "rowsPerStop": 2,                    // split evenly across active directions
    "stops": [{
      "key": "bus_a", "stopId": "900000...", "label": "Hauptstr.",
      "lines": ["M29"],                  // line whitelist — this is how the far
      "walkSeconds": 150,                // U-Bahn is excluded at the S-Bahn stop
      // 1 direction here → 2 departures of it.
      // The one stop listing 2 directions for a mode → 1 departure each.
      "directions": { "work": ["Roseneck"], "friend": ["Hermannplatz"], "home": ["Hermannplatz"] }
    }]
  },
  "destinations": {
    "rules": [
      { "days": ["mon","tue","wed","thu","fri"], "from": "05:30", "to": "10:30", "mode": "work" },
      { "days": ["sat","sun"], "from": "10:00", "to": "22:00", "mode": "friend" }
    ],
    "default": "home"
  }
}
```

`rowsPerStop` divided by the number of active directions gives each direction's `results` — so a stop's row count is fixed no matter which mode is active. Fetch `duration` generously (e.g. 30–45 min) and do the trimming client-side after reachability filtering, so a departure you can no longer catch is replaced rather than leaving a gap.

The per-stop `lines` whitelist is what handles *"the S-Bahn stop also serves that U-Bahn line, but it's further so I'd never take it from there"* — whitelist `["S41","S42"]` there and the U-Bahn simply never appears.

### Data-flow rules

- **Fetch and tick are separate.** Poll transit every 45 s; recompute countdowns **every second** from absolute `QDateTime`s against the local clock. Never decrement a stored counter.
- **UTC internally**, `Europe/Berlin` only at format time.
- **Last-good on disk** (`/var/lib/smartmirror/`): a boot with no network shows stale data explicitly badged, never an empty screen.
- **Staleness is a first-class UI state.** A mirror silently showing 20-minute-old departures is worse than one showing nothing.
- On sleep, back polls off to ~5 min and stop the 1 Hz tick; **on wake, refresh everything immediately** — the display takes a moment to come up, which hides the fetch.
- **`PiHealthProvider` is the one exception to sleep back-off**: it keeps sampling at full rate while asleep, because that's when the enclosure is hottest and nobody is watching. It's two sysfs reads, so the cost is nil.

---

## 5. Milestones

### Milestone S — Hardware spikes (do these FIRST)

Throwaway code, deleted afterwards. **S1 and S2 are implemented in `spikes/s1-display-power/`** — see its README for how to run them and a table to record results in. These exist because M1–M4 are all pure software that assume the hardware cooperates; if blanking turns out to be impossible on your panel, the presence feature — the entire reason this is a *smart* mirror rather than a wall poster — changes shape, and you want to know that in week one, not after four milestones of app code. Nothing here depends on the app existing. Run them against a bare Pi + panel.

**S1 — Display blanking PoC. The single most important experiment in the project.**
Success criterion is not "the API returned without error" — it's **the panel visibly goes dark behind the mirror glass, and comes back**. A black-but-backlit LCD glows grey through the film and is a failure. Test in this order, stopping at the first that works:

1. **Wayland:** boot `labwc`, `wlopm --off HDMI-A-1` / `--on`. If this works, the fork in §3a is settled and Risk 1 evaporates.
2. **EGLFS + private Qt API:** ~20 lines — a bare `QGuiApplication`, grab `screen->handle()`, call `setPowerState(PowerStateOff)`, sleep, restore. Needs the private include dir; expect to also need `QT_QPA_EGLFS_ALWAYS_SET_MODE=1` to get the panel back.
3. **Fallbacks:** `ddcutil setvcp D6 04` (DDC/CI over HDMI) → `cec-ctl --standby` → MOSFET on the panel's 12 V line.

Record **wake latency** too — how long from "power on" to a readable image. If it's multiple seconds, the PIR timeout and wake-reveal animation both need rethinking, which is a §2 design input.

**S2 — Portrait rotation. Your research task — but note it is no longer the deciding factor.**
Two things have been settled since this spike was written, both by primary sources: Qt's **6.11** docs still document that `QT_QPA_EGLFS_ROTATION` doesn't apply to Qt Quick (so no Qt version, 6.8.3 included, changes this), and the reason is architectural rather than a missing feature — the QML wrapper *is* the render-to-texture rotation. See §3a. **Conclusion: rotation is a solved one-liner under EGLFS and free under Wayland, so let S1 (blanking) drive the platform choice, not this.**

What's still genuinely open and worth your time, in descending order of value:

- Does your panel's **driver board** have rotation in its own OSD/firmware? Cheap 15.6" boards sometimes do. Costs nothing to check, and it would be the cleanest answer of all — free, invisible to software, works under either platform.
- `modetest -c` / `kmsprint`: does the HDMI connector expose a `rotation` property with 90/270 bits, or only `rotate-0` / `rotate-180` / reflect? This is the direct test of my VC4 claim, which is the weakest thing I asserted.
- `wlr-randr --output HDMI-A-1 --transform 90` under `labwc` — confirm a Qt Wayland app then reports a 1080×1920 screen. Mostly a sanity check on the Wayland route rather than a discovery.
- Does Qt's `eglfs_kms` honour the connector's `panel_orientation` property? I don't believe it does, but I didn't read the source. `qeglfskmsscreen.cpp` in qtbase is the place to look — primary source beats forum threads.

Deliverable: the `--rotate` default set, and any finding recorded in §3a. **If a display-stack route does work, say so — I'd rather be wrong here than have you carry a wrapper you don't need.**

**S3 — Sensor smoke tests (no code at all).** `i2cdetect -y 1` shows the SHT31 at `0x44`; `gpiomon` on the PIR line shows edges when you wave at it; note whether it latches HIGH while you keep moving and how long it stays HIGH after you stop (that behaviour drives the `PresenceController` design and confirms the Risk 7 stillness problem on *your* unit). Also read the two sysfs health files by hand to confirm the paths from §3 exist on your kernel.

**S4 — Qt 6 + EGLFS/Wayland hello-world on the Pi.** Confirm a trivial Qt Quick app fills the screen, and that **fonts render** (Risk 3 — the classic Lite-image trap). Cheap, and it de-risks M5 entirely.

Only after S1 and S2 have answers does the graphics-platform row in §1 stop saying OPEN.

### Application milestones

**M0 — Layout on your laptop (no hardware).** CMake + `qt_add_qml_module`, `Theme.qml`, 1080×1920 desktop window, the rotation wrapper in place (`--rotate 0` on desktop, `90` on device), every zone built against hardcoded data and mock backends. *This is first because the layout is the riskiest open question and needs zero hardware.* Deliverable: it looks right.

**M1 — Config, clock, health.** JSON config + hot reload, 1 Hz clock, `HealthRegistry` and stale badges wired through, and **`PiHealthProvider`** — it needs no network and no I2C, so it's the first thing that produces real data from real hardware and a cheap early win. Mock it on the desktop by pointing the two paths at fixture files.

**M2 — Weather.** `HttpClient` (timeout, jittered backoff, ETag), `JsonCache`, Open-Meteo parsing, WMO-code → icon map, fixtures + first tests.

**M3 — Transit (the big one).** HAFAS response parsing, `StopWatch`, `ReachabilityCalculator`, `DestinationResolver`, `DisruptionAggregator` from `remarks`, `DepartureModel`. Drive this test-first off recorded fixtures — it's pure logic and deserves real tests.

**M4 — DWD warnings.** Second warning feed into the shared `WarningsModel`.

**M5 — On the Pi.** Now cheap, because Milestone S already answered the hard questions. In this order: boot fullscreen in portrait via whichever route S2 chose + systemd unit → wire up the `IDisplayPower` implementation S1 picked → SHT31 over I2C → PIR via libgpiod + `QSocketNotifier` → `PresenceController` state machine (Awake / Asleep, `wakeSeconds` timeout).

**M6 — Motion + robustness.** The animation language from §2 — staged wake reveal, sleep fade, countdown and reachability transitions, `ListView` roll-off — plus systemd watchdog via `sd_notify` from a `QTimer`, night mode, and **legibility tuning behind the real glass** (expect to redo the type scale here).

Two notes on sequencing the motion work: build the `awake` gate *before* the first animation, so the discipline is structural from the start rather than retrofitted; and do the wake reveal on the device early, since it's the animation you'll see every visit and the one most sensitive to the Pi 4's slower startup.

---

## 6. Risks and footguns

1. ~~**Display power is the single biggest hardware risk.**~~ **RESOLVED 2026-09-12 — EGLFS blanking works on the Pi** (see §3a). Kept below for the mechanism and because the *monitor-side* questions are still open until the Xyvolve arrives.

   Original text: **it's mostly a consequence of choosing EGLFS.** Under EGLFS the app is DRM master, so `vcgencmd display_power` returns `-1` and nothing external can touch DRM; the only path left is Qt's **private** `QPlatformScreen::setPowerState(PowerStateOff)`, needing a version-pinned private include dir (`${QT_INCLUDE}/QtGui/<ver>/QtGui`), breakable by an apt Qt upgrade — guard with `#if QT_VERSION`. Expect to need `QT_QPA_EGLFS_ALWAYS_SET_MODE=1` to get the panel back. Under a wlroots compositor this risk largely disappears (`wlopm --off`). **Spike S1 resolves it before any app code depends on it.** Fallback ladder either way: `ddcutil` DDC/CI → CEC standby → MOSFET on the panel's 12 V line → render black (worst: a lit black LCD glows visibly grey through mirror film).
2. **Portrait — downgraded from risk to detail (§3a).** Confirmed against **Qt 6.11** docs that `QT_QPA_EGLFS_ROTATION` does not apply to Qt Quick, and that this is architectural rather than an unfixed bug, so no Qt version (6.8.3 included) changes it. Under EGLFS rotation is a one-line QML wrapper that *is* the correct render-to-texture rotation; under Wayland the compositor does it. Author all QML portrait-first from M0 and keep the wrapper behind one `--rotate` flag. The still-untested claim is whether VC4's HDMI connector exposes a 90° plane rotation — that's Spike S2, and it's a nice-to-have, not a blocker.
3. **EGLFS with no fontconfig fonts = invisible text.** Classic Lite-image trap. Bundle the font in the qrc.
4. **Resolve the gpiochip by label, never by index** (`pinctrl-bcm2711` on the Pi 4; a Pi 5 would be `pinctrl-rp1` and renumbered). Costs one helper function and makes the sensor code hardware-independent.
5. **Heat is the silent failure.** Heatsinks + open case help, but the frame is still the thermal boundary. Mitigated by design now: the app reads its own SoC temperature and the latching throttle bitmask and surfaces both (§3). Mount the Pi away from the panel's driver board, which is its own heat source.
6. **`-j4` can OOM the linker on 2 GB.** Use `-j2` plus a swapfile for on-device builds.
7. **PIR is blind to stillness.** BISS0001 only fires on motion, so a 30 s timeout *will* blank the screen while you stand there brushing your teeth. Default `wakeSeconds` to 90 and keep it in config. Set the sensor's own time potentiometer to minimum and do the timeout in software. If it still annoys you, an LD2410 mmWave module is a drop-in `IPresenceSource`.
8. **The Pi has no RTC.** Countdowns are garbage until NTP syncs. Gate the departure board on a sane-clock check.
9. **Resolve HAFAS stop IDs once** via `/locations` and paste them into config. Don't look stops up by name at runtime — fragile and wasteful.
10. **Rate limit 100 req/min.** 4 stops every 45 s ≈ 5/min, fine — but add jitter and never retry-storm on failure.
11. **DST.** Berlin flips 25 Oct 2026. Test the destination rules and countdowns across the transition.
12. **`precipitation_probability`** is on the general `/v1/forecast` endpoint but documented as ensemble-derived on the DWD-specific one — verify it returns values before designing the forecast strip around it.
13. **Don't let the departure board reflow while you're reading it.** This is a legibility rule, not a performance one — animate departures rolling *within* a stable board, but never let the board itself move. The fixed-height warnings region (§2) is what makes this easy to honour.
14. **An animation left running while the display is asleep is pure waste.** Gate every animator on one `awake` property (§3) rather than trusting yourself to remember.

---

## 7. Verification

**Desktop (where 90% of the work happens):**
- `./smartmirror --mock --window 1080x1920 --fixtures ./fixtures` — fully offline, deterministic.
- `--mode work|friend|home` forces each destination mode without waiting for Tuesday morning.
- `--fail-transit`, `--fail-weather`, and pulling the network cable → stale badges appear, cached last-good renders, nothing crashes.

**Tests (`ctest`):**
- Reachability boundaries: departure exactly at `now + walkSeconds`, one second either side.
- Destination rules at 10:29 / 10:31, Friday 23:00, Sunday 09:59, and across the DST flip.
- HAFAS parsing against fixtures for: cancelled departure, delayed (`delay != null`), **no realtime data** (`when == null`, only `plannedWhen`), and a departure carrying `remarks`.

**On device:**
- `i2cdetect -y 1` shows `0x44`, and `gpiomon` confirms PIR wiring **before** the app is involved.
- `journalctl -fu smartmirror` for provider/health logging.
- Walk out of the room and confirm the panel actually goes **dark behind the glass**, not just black-and-lit.
- **72 h soak, mirror assembled and mounted:** watch RSS via `ps` for leaks, confirm the systemd watchdog never fired, and confirm countdowns are still correct after many wake cycles. For thermals the mirror now reports on itself — read **today's max** off the status bar and check `get_throttled` is still `0x0`. Cross-check once against `vcgencmd measure_temp` to confirm you're reading the sysfs value correctly, then trust the UI.
- **Confirm nothing animates while asleep.** With `QSG_RENDER_TIMING=1`, frames should be logged freely while awake (that's the point) and stop within a second of the sleep transition. Frames still arriving after the panel goes dark means an animator escaped the `awake` gate.
- **Watch the wake reveal on the device, not the laptop.** Staggered fades are the most timing-sensitive thing in the UI and the Pi 4 is slower than your desktop; check the stagger still reads as deliberate rather than sluggish, and that the first frame after DPMS-on is already the settled scene rather than a half-built one.

---

## Open items

- **Graphics platform: EGLFS vs. wlroots compositor** — the one open architectural decision. Resolved by Spikes S1 + S2; record the answer and the evidence back into §3a.
- **DWD Warncell ID** for your Landkreis must be looked up once and put in config.
- **Stop IDs, line whitelists, walk times and headsigns** are yours to fill in; the four stops are otherwise fully generic in this design.
