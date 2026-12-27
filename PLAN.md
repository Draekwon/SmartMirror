# SmartMirror — Implementation Plan

## Context

Build a smart-mirror application: a 15–16" panel in **portrait** behind two-way mirror glass, driven by a **Raspberry Pi 4B (2 GB)**, written in **Qt 6 / C++ / QML** running on **Raspberry Pi OS Lite + EGLFS** (no desktop). It must show clock, indoor climate (Grove SHT31 over I2C), outdoor weather + today's forecast, next departures for four nearby stops, and a warnings area; and it must blank the display when nobody is there, waking on a Grove PIR (BISS0001) motion sensor.

The same data is also served to a **Flutter web app** (`web_monitor/`), so the mirror's content can be viewed from a browser at home or over VPN. The QML UI and the web API are two consumers of one data layer (§4); which of them run is configurable.

**Sven is implementing this himself as a learning exercise** — this plan defines architecture, decisions, sequencing and known footguns, not code.

**State (2026-11-03):** Spikes S1 + S2 passed (EGLFS decided, §3a). `ClimateSensorLib` is done and exercised by `spikes/s3-climate-sensor/`, pending a run on wired hardware. Everything else is still to build.

**State (2026-11-14):** The QML UI exists in `Application/src/UI/` (written by Claude), with every §2 zone, the wake reveal / sleep fade behind the `awake` gate, countdown ticks and the departure roll-off. Checked on the desktop only, not on the Pi or behind the film.

**State (2026-11-14, later):** `MirrorTypes` and `MirrorState` exist in `Application/src/Types/` (written by Claude at Sven's request, the first part of item 2; part of the app, not libraries), and the UI reads them through C++ adapters; `PreviewData.qml` is gone. **No dummy data** (Sven, 2026-11-14): an area with no data shows nothing, and every area can show an error instead of its data or next to it. Only the climate sensor feeds `MirrorState` so far, so on the desktop the screen shows the clock and a climate error, and nothing else.

**State (2026-12-27):** Settings are loaded from `settings.json` by `CSettingsHandler` (Sven), so far `SPresentationSettings` and the location for the weather (§4, "Settings"). `pi-build.sh` builds the app for the Pi on the desktop and packs a `.tar.gz` (`CLAUDE.md`, "Building for the Pi"); it runs on the Pi. **Presence is postponed:** the PIR sensor went into another project and a new one will be bought later. Until then nothing calls `SetAwake(false)`, so the display stays on.

### The content budget

Transit is capped at **2 departure rows per stop, total** — including both directions. The rule generalises without special cases:

> Each stop gets 2 rows, split evenly across however many directions are active for that stop in the current mode. One active direction → 2 departures of it. Two active directions → 1 departure each.

Three stops run one direction; the fourth runs both. That's **8 departure rows + 4 stop headers**, not 16 rows — comfortable on 1080×1920 even with mirror film eating ~60% of the light, and it leaves enough slack to spend on type size and a permanently reserved warnings area (see §2).

The destination modes still do the heavy lifting: they decide *which* direction is the active one per stop, so the cap never has to discard something you wanted. (Modes aren't used for now, see "Destination modes".)

---

## 1. Design decisions

| Decision | Choice | Why |
|---|---|---|
| Process model | **Single Qt process**, sensors behind interfaces on the event loop | The app must hold DRM master to control display power, so it must own the display anyway. A separate daemon doubles the IPC surface and buys nothing here. The web API runs in the same process as a second consumer. |
| Code structure | **One static library per data source; everything else is the app.** `CMainController` controls everything; `MirrorTypes` / `MirrorState` (`src/Types/`) and the QML UI (`src/UI/`) are part of the executable (decided 2026-11-03; UI moved into the app and the types made part of it 2026-11-14, §4) | The linker enforces the provider boundaries: a provider library can't reach the app at all, so it delivers plain results and `CMainController` converts them. Consumers read one central state object, so adding a calendar provider touches no consumer. Inside the app the boundaries are conventions, not link lines (§4). |
| Consumers | **QML UI** on the panel + **web API** for the Flutter app, each optional via config | A web-only setup never starts the QML engine. Transport for the web API (Qt HttpServer, Qt WebSockets) depends on what Trixie's apt ships — see Open items. |
| Transit API | [Transitous](https://transitous.org/api/), `https://api.transitous.org/api/v6/stoptimes` (Sven, 2026-12-27; before that `v6.vbb.transport.rest`) | Free, keyless, live delays, VBB's own stop IDs, about 0.15 s per reply. Replaced transport.rest because both its VBB and BVG instances answered every departure request with 503 that day, which GitHub issues report regularly; a transport.rest maintainer recommends Transitous for projects like this. Conditions: public code under an open-source licence (the whole app, not just `TransitLib`), non-commercial, a User-Agent with app name, version and contact, and a visible link to <https://transitous.org/sources/> (README). |
| Weather API | `https://api.open-meteo.com/v1/forecast` | Free, keyless, DWD ICON model for Germany, WMO weather codes, `current`/`hourly`/`daily` in one call. |
| Warnings | DWD warnings feed. Transit disruptions: **no source yet** | Transitous has a field for alerts (`alerts`), but none of about 250 departures at large Berlin stations carried one (2026-12-27), so `TransitLib` doesn't read it. transport.rest had them as `remarks`. |
| Walk time | Static per-stop `walkSeconds` in config + per-departure reachability state machine | Zero API cost, no failure modes, accurate enough. |
| Config | `settings.json` **next to the executable** (Sven, 2026-12-27), reloaded live via `QFileSystemWatcher`, created with defaults if missing | Display-only device; no on-screen input to build. The path doesn't depend on which user the service runs as, and a deploy that unpacks over the old folder keeps the file. Only the app reads it; libraries take plain parameters. |
| Build for the Pi | **On the desktop**, in an emulated arm64 Debian Trixie container, deployed as a `.tar.gz` (Sven, 2026-12-27) | The setup already exists for Sven's MitoApp and is reused (`CLAUDE.md`, "Building for the Pi"). Same compiler and Qt packages as the Pi, no cross-toolchain or sysroot, and no heavy builds on 2 GB. |
| GPIO | **libgpiod v2**, chip located **by label** (`pinctrl-bcm2711` on Pi 4), edge-event fd wrapped in `QSocketNotifier` | Interrupt-driven, no polling; label lookup keeps it portable if the Pi is ever swapped. |
| Graphics platform | **EGLFS** — decided 2026-09-12 by Spikes S1 + S2 | Both blanking and portrait rotation work under EGLFS on the Pi, so the only reasons to add a wlroots compositor are gone. Fewest moving parts. See §3a. |
| Portrait | **Rotate the scene in QML** — confirmed working | One wrapper Item in `Main.qml`. Direction is 90 or 270 depending on how the panel is physically mounted; keep it in config. |
| OS / Qt | **Pi OS Trixie (Qt 6.8.2 from apt)** | Bookworm ships Qt **6.4.2** — old for QML tooling, and you want the Pi's Qt version close to your desktop's since the DPMS path uses version-pinned private headers. |
| Climate | Raw I2C (`SHT3x` single-shot, CRC-8 checked) — **implemented** as `ClimateSensorLib` | Sven's stated preference for the learning value. Bus path and address (0x44 / 0x45, set by the board's ADDR pin) are parameters, not probed: I²C has no enumeration, and auto-picking an address would be ambiguous with two sensors and would hide wiring faults. Kernel `sht3x` hwmon driver (`dtoverlay=i2c-sensor,sht3x`) kept as a `HwmonClimateSensor` fallback; the two can't share the device. |
| Display power | `QPlatformScreen::setPowerState()` (Qt **private** API) | `vcgencmd display_power` is dead under KMS, and no external tool can touch DRM while Qt is master. This is the only working path — see Risk 1 for the fallback ladder. |
| Hardware | **Pi 4B 2 GB** — fine at runtime | See §3. Runtime is easy (static scene, ~150–250 MB RSS). The constraints are *compiling* on 2 GB and *heat* in a sealed frame, not rendering. |

### Destination modes

Three modes, resolved from the wall clock by an ordered rule list; each mode maps *stop → which direction(s) to expand*:

- `work` — weekdays, morning window
- `friend` — weekends
- `home` — the fallback outside any window: show the **inbound** directions (getting back)

**Not used for now:** Sven named one fixed direction per stop, and both for the S-Bahn (2026-12-27), so the stops are configured without modes.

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

**Portrait: see §3a — decided, QML wrapper under EGLFS.**

**Building on 2 GB (plan around it).** A Qt Quick app is ~25 translation units plus moc and `qmlcachegen`; the risk is the **link step OOM-ing** at high parallelism. Use `-j2`, add a 2 GB swapfile, and expect minutes not seconds. **This only applies to native builds.** Since 2026-12-27 `pi-build.sh` builds for the Pi on the desktop in an arm64 container (`CLAUDE.md`, "Building for the Pi"); building on the Pi with `Application/run.sh` stays possible.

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

Note also that **Qt 6.8.2 is a patch release of the 6.8 LTS**: patch releases carry bug fixes, not behavioural changes, so a hypothetical fix in a later feature release could not arrive there anyway.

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

**Decided 2026-11-03:** one static library per data source (*providers*); the outputs (*consumers*) are the QML UI and the web API. The executable owns config, timers and sleep/wake, and wires providers to consumers. The libraries are static because everything links into one executable — a shared object would only add a runtime dependency to deploy.

**Changed 2026-11-14:** the QML UI is not a library. It lives in `Application/src/UI/`, and the executable itself is the QML module's backing target. What this trades away, and the convention that replaces the link-time check, is under "The UI inside the app" below.

**Changed 2026-11-14, later (Sven):** `MirrorTypes` and `MirrorState` are not libraries either. They are helper data structures of the main application, in `Application/src/Types/`. And **`CMainController` controls everything**: it owns the `CMirrorState`, the providers and their timers, and creates, starts and connects the UI (`CUiController`). `main.cpp` only creates the application and `CMainController`. `CMainController` is Sven's; others describe what it needs rather than editing it.

Two consequences, worth knowing before the next provider or the web API:

- **Provider libraries can't see `MirrorTypes`**: a library can't include the app's headers. Each provider delivers its own plain results (values or its own small structs) and `CMainController` converts them into `MirrorTypes` before writing `MirrorState`. That is how `ClimateSensorLib` already works: it emits two doubles.
- **`WebApiLib` can't be a library that reads `MirrorState`** any more, for the same reason. The web API is a stretch goal now (Open items).

```text
                          ┌────────────── MirrorTypes ───────────────┐   plain structs, no logic
                          │                                          │
  providers ──signals──▶  CMainController ──writes──▶  MirrorState  ──signals──▶  consumers
  (libraries, own         owns everything:            latest snapshot +       QML UI (panel)
  plain results)          config, timers,             freshness per domain,   web API (stretch goal)
  Climate, Presence,      sleep/wake, display         awake flag
  PiHealth, Weather…      power, the consumers
                          └──────────────── all inside the executable ─────────────────┘
```

```text
CMakeLists.txt                     # root: qt_standard_project_setup(), add_subdirectory per library + app
pi-build.sh                        # builds for the Pi on the desktop, packs the .tar.gz
deploy/smartmirror-run.sh          # start script: checks, eglfs setup, then the app
deploy/smartmirror.service         # planned: Restart=always, WatchdogSec
fixtures/                          # recorded API JSON — the offline dev loop
libraries/           # only providers and their transport; none of them sees the app
  # shared
  (NetLib/)         deferred (Sven, 2026-12-27): split shared network code out
                    only if TransitLib really needs the same as WeatherLib
  # providers
  ClimateSensorLib/ CClimateController — SHT3x over raw I2C. DONE      → QtCore
  PresenceLib/      IPresenceSource, GpiodPresenceSource (libgpiod v2 + QSocketNotifier)
  PiHealthLib/      PiHealthProvider (sysfs temp + throttle bitmask, 24 h ring buffer)
  WeatherLib/       CWeatherController — one Open-Meteo request, parsed. DONE
                                                                        → QtNetwork
  TransitLib/       CTransitController — next departures of one stop from
                    Transitous, only the wanted platforms                → QtNetwork
  WarningsLib/      DwdWarningProvider                                  → NetLib
  (CalendarLib/)    later; source not chosen yet
  # actuator
  DisplayPowerLib/  IDisplayPower, QtScreenDisplayPower — the ONLY target that
                    links Qt6::GuiPrivate, so the version-pinned private header
                    is contained in one place
  # consumer
  (WebApiLib/)      HTTP/WebSocket server, JSON converters, full snapshot on
                    connect, then changes. Stretch goal; needs MirrorState, so
                    probably inside the app rather than here (Open items)
Application/        the executable — also the backing target of the QML module
  src/
    main.cpp        QGuiApplication, command line, CMainController.
                    CLI flags: --window WxH --rotate --screenshot (later --mode
                    --fail-* --no-ui --no-web)
    GlobalFunctions RunningOnRaspberryPi(), RunningOnEglfs()
    SettingsHandler Sven's. Reads settings.json, watches it, emits
                    PresentationSettingsChanged() /
                    LocationSettingsChanged() when a value really changed
    MainController  Sven's. Controls everything: owns CMirrorState, the
                    providers and their timers, config, presence / sleep, and
                    creates, starts and connects CUiController
    Types/          MirrorTypes.h: plain structs (SClimateReading, SPiHealth,
                      SWeather, STransitStop + SDeparture, SWarning, SFreshness,
                      SPresentationSettings); MirrorTypes.cpp converts the
                      settings to and from JSON. MirrorState.h/.cpp: CMirrorState,
                      latest snapshot + SFreshness per domain, Set…() /
                      Set…Error(), one change signal per domain, awake flag,
                      destination mode, settings. DONE
    UI/             the QML consumer — reads MirrorState and MirrorTypes, nothing else
                    UiController: the UI's entry point; owns the QML engine,
                      the adapter and the 1 Hz tick
      models/       C++ adapters: MirrorAdapter (all scalar properties, Next Best),
                      StopModel → DepartureModel (incremental rows: the roll-off),
                      ForecastModel, WarningsModel, Reachability (pure),
                      ViewHelpers (freshness → ok / stale / failing + error text)
      qml/          Main.qml: window, rotation wrapper, wake/sleep
                    zones: StatusBar, ClockBlock, ClimateStrip, ForecastStrip, NextBestBar,
                      DepartureBoard → StopCard → DepartureRow, WarningList
                    blocks: Zone (wake reveal), Theme, MirrorText, RollingText, LineIcon,
                      WeatherIcon, LineBadge, ProductPictogram, StaleBadge
                    Format.js, WeatherCodes.js (WMO → text + icon)
      fonts/        Barlow (woff2), compiled in
tests/              Qt Test, fixture-driven, one test target per library
                    + one for the app's MirrorState and UI adapters, compiled
                    from Application/src/Types/ and src/UI/models/
web_monitor/        Flutter web app — talks to the web API, never to the providers
```

### Dependency rules

These are what the split is for. For the provider libraries they are enforced by what a target links: a library simply can't reach the app. Inside the app (`Types/`, `UI/`) the same rules hold by convention — see "The UI inside the app" below.

- **Providers depend on Qt and their transport only** (NetLib, libgpiod, raw I2C) — never on the app, so never on `MirrorTypes`, `MirrorState` or a consumer. They deliver their own plain results; `CMainController` converts them into `MirrorTypes`. `ClimateSensorLib` is the model: it emits two doubles, `CMainController` writes an `SClimateReading`.
- **Consumers depend on `MirrorState` and `MirrorTypes` only** — never on a provider. Swapping `GpiodPresenceSource` for an mmWave source, or adding `CalendarLib`, touches neither consumer.
- **`CMainController` is the only class that sees both sides, and it controls everything.** It gets the settings from `CSettingsHandler`, constructs providers with plain parameters, owns `MirrorState` and writes their results into it, and creates and connects the consumers.
- **Libraries never read the settings file.** They take parameters (`ConnectToSensor(path, address)` is the model), so they're testable with fixtures and reusable from spikes.
- **The library speaks the protocol; the app owns the cadence.** Providers offer "fetch / measure now" plus result and error signals; every poll timer lives in the app. Sleep back-off and wake refresh (data-flow rules below) are then implemented once, not per provider.
- **Presentation lives in the consumer.** `QAbstractListModel`s, WMO-code → icon mapping and countdown formatting are QML concerns, so they're in the UI (`Application/src/UI/`); the Flutter app does its own presentation. Providers deliver data, not display state.
- **What changes every second is computed in the consumer; what changes rarely is state.** Reachability (`when − now − walkSeconds`) moves every second, so `MirrorState` holds all fetched departures plus `walkSeconds` and the hurry threshold, and each consumer filters and colours on its own tick — `ReachabilityCalculator` therefore sits in the UI, and the Flutter app reimplements the same few lines against the same numbers. The destination mode changes a few times a day, so the app resolves it and writes it into `MirrorState`.

### The UI inside the app

**Decided 2026-11-14.** The UI is used by exactly one executable, so it is a subfolder of the app rather than a library: `qt_add_qml_module` is called on the executable target, which makes the app itself the QML module. There is then no plugin library at all (Qt docs, "Executable as a QML module"), which removes the static-plugin footgun a `QmlUiLib` would have had.

What that gives up, and what replaces it:

- **The link-time fence is gone.** Everything compiled into the app target can `#include` every provider header. The rule is now a convention: **nothing under `Application/src/UI/` includes a provider header, or any app class other than `MirrorState` / `MirrorTypes`.** `grep -rn '#include' Application/src/UI` is the check.
- **One entry class keeps the seam.** `CUiController` (`UI/`) owns the `QQmlApplicationEngine`, the adapters and the 1 Hz tick, and takes a `const CMirrorState&` plus plain parameters (rotation, window size). `CMainController` owns it, constructs it only when `consumers.ui` is true, calls `Start()`, connects its signals, and touches no QML otherwise. If the UI ever has to become a library after all, it is then a folder move plus a `CMakeLists.txt`.
- **Tests compile the sources directly.** A test executable can't link another executable, so the test for the UI adapters lists `MirrorState.cpp`, `DepartureModel.cpp`, `Reachability.cpp` … in its own sources, with no provider library on its link line. That doubles as the dependency check: an adapter that reaches for a provider header stops that test target from building.

**How the UI gets its data (2026-11-14).** `CMainController` writes `MirrorState` (`SetClimate()`, `SetDeparturesError()` …); `CMirrorAdapter` reads it and exposes one property per thing on screen; `CUiController::Start()` hands the adapter to `Main.qml` as the required property `mirror`, and the zones bind to it. The adapter also does the per-second work on `CUiController`'s 1 Hz tick, which runs only while awake: staleness, countdowns, roll-off, Next Best, the forecast's 2-hour columns. Each zone's header comment lists the properties or roles it reads.

**No dummy data, and errors everywhere (Sven, 2026-11-14).** Missing values reach QML as NaN / -1 / empty / invalid date, and the zones hide them; a domain that never reported is invisible, health dot included. Per area:

| | no error | last attempt failed |
|---|---|---|
| **no data** | nothing | the error, in red, where the data would be |
| **data** | the data; amber once stale | the data in amber, plus the error in red (after the caption, in the header line, or in the stop card's header) |

Warning sources are the exception: a failed source becomes an entry of its own in the warnings list ("DWD · UPDATE FAILED"), so a dead feed never looks like "no warnings". An error disappears with the next success.

Choices made in the UI that the plan didn't specify, open to change:

- **Next Best rule:** of the visible rows, the departure you can catch *without hurrying* (slack ≥ the hurry threshold) that has you leave soonest. "Leave in N min" is that slack. If nothing qualifies, the bar says "Nothing to catch right now".
- **Health / freshness states** are 0 ok · 1 stale · 2 failing (the most recent attempt failed), coloured text · amber · red everywhere. Stale means older than the domain's threshold in `SPresentationSettings` (two or more missed polls). The Next Best bar adds an amber "6 MIN OLD" badge once transit is stale.
- **Cancelled departures** stay on the board with "cancelled" in red instead of the countdown, and never count for Next Best. Exception: a stop with two platforms has one row per direction, so there the next departure that runs is shown instead.
- **Weather icons** are simple line icons drawn with Qt Quick Shapes from the sketch's SVG paths. They are placeholders until the icon set is chosen behind the film (`designs/icons/README.md`).
- **SoC escalation into the warnings region** is expected to arrive as a warning in the data (`SetWarnings(EWarningSource::eMirror, …)` from the app). The UI doesn't create warnings itself.

### Adapters vs. converters

Consumers contain two kinds of glue, worth keeping apart:

- A **converter** is stateless: `Departure → QJsonObject`. A free function is enough; this is most of the web API.
- An **adapter** is an object with state and a lifetime that makes one interface look like another. `DepartureModel` must remember the previous list to emit `beginInsertRows` / `beginRemoveRows` rather than resetting, because that is what drives the `ListView` roll-off animation (§2). `ClimateReadout` in the S3 spike is a small example: it holds what the provider deliberately doesn't (count, time of last reading, failing) and exposes it as properties QML can bind to.

### Why a central `MirrorState`

Instead of consumers connecting to provider signals directly:

- **Clients that join late.** A Flutter client that connects at 14:03 needs everything *now*; a stream of change signals can't give it that. Holding the current state once beats every consumer caching its own copy.
- **Freshness in one place.** Each domain's `Freshness` (last success, last error) replaces the old `HealthRegistry`. Both consumers derive stale badges from the same facts, and the status-bar health dots read from it.
- **Mocking is one class.** `--mock` doesn't need a mock per provider interface: `MockFeeder` writes fixture snapshots into `MirrorState` and no provider is constructed. `--fail-transit` marks that domain's freshness as failing. Provider *parsing* is still tested per library against recorded fixtures.

Last-good on disk (deferred together with `NetLib`, so after a restart an area stays empty until its first fetch): `NetLib`'s `JsonCache` keeps the raw API responses, and providers re-parse them at boot. That avoids writing a serialiser for every `MirrorTypes` struct just for persistence.

### Settings

**`settings.json`, next to the executable** (Sven, 2026-12-27). `CSettingsHandler` creates it with the defaults if it's missing, loads it at startup and reloads it when it changes; `CMainController` passes the presentation settings to `CMirrorState::SetSettings()`, the location to `CWeatherController`, and the stops to `CMirrorState::SetTransitStops()` and `CTransitController`. A missing key falls back to its own default. A file that isn't valid JSON is ignored with a warning and the current settings stay. If the file is deleted while the app runs, live reload ends until the next start.

Today it holds `SPresentationSettings` (`MirrorTypes.h`) plus `SettingTypes::SLocation` and a list of `SettingTypes::STransitStop` (`SettingTypes.h`). Without `transit_stops` there are no stop cards; only a newly created file gets the default stop. A file from before the split (all keys at the top level) still loads, but its values are ignored and the defaults apply: delete it once while the app is stopped.

```json
{
    "location_settings": {
        "location_latitude": 52.52,
        "location_longitude": 13.40
    },
    "presentation_settings": {
        "climateStaleSeconds": 300,
        "hurrySeconds": 120,
        "piHealthStaleSeconds": 60,
        "socCriticalC": 78,
        "socWarnC": 70,
        "transitStaleSeconds": 120,
        "warningsStaleSeconds": 1800,
        "weatherStaleSeconds": 2700,
        "windyGustKmh": 50
    },
    "transit_stops": [
        {
            "transit_stop_label": "S+U Alexanderplatz",
            "transit_product": 2,
            "transit_walk_minutes": 0,
            "transit_platform_ids": ["de-VBB_de:11000:900100003::3", "de-VBB_de:11000:900100003::4"]
        }
    ]
}
```

One entry per stop card, in display order. A platform id is one platform or bus stop pole, i.e. one direction; two platforms get one row each. `transit_product` is the number of `CTransitController::EProduct` (1 S-Bahn, 2 U-Bahn, 3 tram, 4 bus). The label is also the stop's `sKey` in `MirrorState`, so it must be unique.

**Still a sketch:** what the providers and the display will need on top of that. Add each part together with the feature that reads it. The comments are for this document only: `QJsonDocument` rejects them, so the real file can't have any.

```jsonc
{
  // rotate: 90 or 270 — depends which way the panel is physically turned.
  // 270 was correct on the test monitor; confirm once the Xyvolve is mounted.
  "display": { "rotate": 270, "wakeSeconds": 90, "nightMode": { "from": "00:30", "to": "06:00" } },
  // Only matters once there is a web API (stretch goal). ui: false never starts the QML engine (headless, web only).
  // Port and bind address are placeholders until the web transport is chosen.
  "consumers": { "ui": true, "web": { "enabled": true, "port": 8080, "bind": "0.0.0.0" } },
  "location_settings": { "dwdWarncellId": "..." },   // next to latitude / longitude
  "sensors": {
    "pir":     { "chipLabel": "pinctrl-bcm2711", "line": 17, "activeHigh": true },
    "climate": { "bus": "/dev/i2c-1", "address": "0x44", "pollSeconds": 60 }
  },
  "piHealth": { "pollSeconds": 15 },
  "destinations": {
    "rules": [
      { "days": ["mon","tue","wed","thu","fri"], "from": "05:30", "to": "10:30", "mode": "work" },
      { "days": ["sat","sun"], "from": "10:00", "to": "22:00", "mode": "friend" }
    ],
    "default": "home"
  }
}
```

A stop card always shows 2 rows. That is fixed by the layout (`CDepartureModel::VISIBLE_ROWS`), not a setting. If a stop's departures come from two platforms, the card shows the next one of each instead of the next two (`CDepartureModel::Update()`). `TransitLib` delivers at least an hour of departures, and the consumer trims them after reachability filtering, so a departure you can no longer catch is replaced rather than leaving a gap.

**Finding a platform id** (once, by hand): search the stop with `https://api.transitous.org/api/v1/geocode?text=<name>&type=STOP`, open `https://api.transitous.org/api/v6/stoptimes?stopId=<id>&n=20`, and take the `place.stopId` of a departure that goes the right way. Selecting by platform also does the job of a line whitelist: the U-Bahn at an S-Bahn stop has its own platforms. Weak spot: if a train or bus leaves from another platform during construction work, it's missing here.

### Data-flow rules

- **Fetch and tick are separate.** Poll transit every 60 s; recompute countdowns **every second** from absolute `QDateTime`s against the local clock. Never decrement a stored counter.
- **UTC internally**, `Europe/Berlin` only at format time.
- **Last-good on disk** (`/var/lib/smartmirror/`): a boot with no network shows stale data explicitly badged, never an empty screen.
- **Staleness is a first-class UI state.** A mirror silently showing 20-minute-old departures is worse than one showing nothing.
- On sleep, back polls off to ~5 min and stop the 1 Hz tick; **on wake, refresh everything immediately** — the display takes a moment to come up, which hides the fetch. Both live in the app, since it owns every poll timer (§4).
- **Consumers get absolute times, never countdowns.** `MirrorState` holds `when` / `plannedWhen` as `QDateTime`; the QML adapter recomputes countdowns and reachability on its 1 Hz tick, and the Flutter app does the same on its own clock. Pushing a countdown to web clients every second would be wasted traffic and still drift.
- **Web clients and sleep.** Whether a connected web client should count as "someone is looking" (and keep polls at full rate while the panel is dark) is open — see Open items.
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
Two things have been settled since this spike was written, both by primary sources: Qt's **6.11** docs still document that `QT_QPA_EGLFS_ROTATION` doesn't apply to Qt Quick (so no Qt version, 6.8.2 included, changes this), and the reason is architectural rather than a missing feature — the QML wrapper *is* the render-to-texture rotation. See §3a. **Conclusion: rotation is a solved one-liner under EGLFS and free under Wayland, so let S1 (blanking) drive the platform choice, not this.**

What's still genuinely open and worth your time, in descending order of value:

- Does your panel's **driver board** have rotation in its own OSD/firmware? Cheap 15.6" boards sometimes do. Costs nothing to check, and it would be the cleanest answer of all — free, invisible to software, works under either platform.
- `modetest -c` / `kmsprint`: does the HDMI connector expose a `rotation` property with 90/270 bits, or only `rotate-0` / `rotate-180` / reflect? This is the direct test of my VC4 claim, which is the weakest thing I asserted.
- `wlr-randr --output HDMI-A-1 --transform 90` under `labwc` — confirm a Qt Wayland app then reports a 1080×1920 screen. Mostly a sanity check on the Wayland route rather than a discovery.
- Does Qt's `eglfs_kms` honour the connector's `panel_orientation` property? I don't believe it does, but I didn't read the source. `qeglfskmsscreen.cpp` in qtbase is the place to look — primary source beats forum threads.

Deliverable: the `--rotate` default set, and any finding recorded in §3a. **If a display-stack route does work, say so — I'd rather be wrong here than have you carry a wrapper you don't need.**

**S3 — Sensor smoke tests.** Start with no code at all: `i2cdetect -y 1` shows the SHT31 at `0x44`; `gpiomon` on the PIR line shows edges when you wave at it; note whether it latches HIGH while you keep moving and how long it stays HIGH after you stop (that behaviour drives the `PresenceController` design and confirms the Risk 7 stillness problem on *your* unit). Also read the two sysfs health files by hand to confirm the paths from §3 exist on your kernel. Then the SHT31 half with code: `spikes/s3-climate-sensor/` runs the real `ClimateSensorLib` on EGLFS (plausibility, liveness, an hour's reliability, self-heating near the Pi — see its README).

**S4 — Qt 6 + EGLFS/Wayland hello-world on the Pi.** Confirm a trivial Qt Quick app fills the screen, and that **fonts render** (Risk 3 — the classic Lite-image trap). Cheap, and it de-risks M5 entirely.

S1 and S2 are answered (2026-09-12), which is what settled the graphics-platform row in §1.

### Application milestones

**M0 — Skeleton + layout on your laptop (no hardware).** The §4 skeleton first: `MirrorTypes`, `MirrorState`, an `Application/` that constructs them, and `MockFeeder` writing hardcoded snapshots into the state. Then the UI in `Application/src/UI/` against it: `qt_add_qml_module` on the executable target, `Theme.qml`, 1080×1920 desktop window, the rotation wrapper in place (`--rotate 0` on desktop, `90` or `270` on device from `display.rotate`), every zone built. *The layout is the riskiest open question and needs zero hardware; building it against `MirrorState` from day one means no zone is ever wired to a provider directly.* Deliverable: it looks right, with mock data only.

**M1 — Config, clock, health.** JSON settings + live reload (done 2026-12-27 for `SPresentationSettings`), 1 Hz clock, `Freshness` per domain in `MirrorState` with stale badges wired through, and **`PiHealthLib`** — it needs no network and no I2C, so it's the first thing that produces real data from real hardware and a cheap early win. Mock it on the desktop by pointing the two paths at fixture files. Also wire in `ClimateSensorLib` here (already done): the app wraps its signal into a `ClimateReading`.

**M2 — Weather.** `WeatherLib` (written by Claude at Sven's request, 2026-12-27): request with a 10 s timeout and parsing, kept minimal; no `NetLib`, cache or retry in it. Coordinates in `settings.json` and the wiring in `CMainController` are done and run on the Pi (Sven, 2026-12-27). The WMO-code → icon map goes in the UI.

**M3 — Transit.** `TransitLib` (written by Claude at Sven's request, 2026-12-27): one request per stop, 10 s timeout, parsing and the platform filter, kept as small as `WeatherLib`. The UI side (`ReachabilityCalculator`, `DepartureModel`) exists. The stops in `settings.json` and the wiring in `CMainController` are done and run on the Pi (Sven, 2026-12-27).

**M4 — DWD warnings.** `WarningsLib`, feeding the shared warnings list in `MirrorState`; `WarningsModel` in the UI shows both feeds.

**M5 — On the Pi.** Now cheap, because Milestone S already answered the hard questions. The presence part waits for a new PIR sensor (2026-12-27). In this order: build on the desktop and deploy the `.tar.gz` → boot fullscreen in portrait via the QML wrapper + systemd unit → `DisplayPowerLib` with the private-API route S1 proved → SHT31 over I2C (run the S3 spike first) → `PresenceLib` (libgpiod + `QSocketNotifier`) → `PresenceController` state machine in the app (Awake / Asleep, `wakeSeconds` timeout).

**M6 — Motion + robustness.** The animation language from §2 — staged wake reveal, sleep fade, countdown and reachability transitions, `ListView` roll-off — plus systemd watchdog via `sd_notify` from a `QTimer`, night mode, and **legibility tuning behind the real glass** (expect to redo the type scale here).

Two notes on sequencing the motion work: build the `awake` gate *before* the first animation, so the discipline is structural from the start rather than retrofitted; and do the wake reveal on the device early, since it's the animation you'll see every visit and the one most sensitive to the Pi 4's slower startup.

**M7 — Web consumer (stretch goal, 2026-11-14).** After the main functionality. First the apt check from Open items, which decides the transport. Then the web API — a `WebApiLib` library or code inside the app, open (Open items) — (full snapshot on connect, then changes; JSON converters), the Flutter app in `web_monitor/` against it, `consumers` config wired so the UI and the web side can each be switched off, and the systemd unit keeping it reachable at home / over VPN. It depends only on `MirrorState`. The providers come first (`TODO.md`). Providers added later then show up in the web app with no web-side changes beyond converters and Flutter presentation.

**M8 — Calendar (optional).** `CalendarLib` once a source is chosen. By this point it should be a pure plug-in: a new provider, a new `MirrorTypes` struct, and a zone in each consumer.

---

## 6. Risks and footguns

1. ~~**Display power is the single biggest hardware risk.**~~ **RESOLVED 2026-09-12 — EGLFS blanking works on the Pi** (see §3a). Kept below for the mechanism and because the *monitor-side* questions are still open until the Xyvolve arrives.

   Original text: **it's mostly a consequence of choosing EGLFS.** Under EGLFS the app is DRM master, so `vcgencmd display_power` returns `-1` and nothing external can touch DRM; the only path left is Qt's **private** `QPlatformScreen::setPowerState(PowerStateOff)`, needing a version-pinned private include dir (`${QT_INCLUDE}/QtGui/<ver>/QtGui`), breakable by an apt Qt upgrade — guard with `#if QT_VERSION`. Expect to need `QT_QPA_EGLFS_ALWAYS_SET_MODE=1` to get the panel back. Under a wlroots compositor this risk largely disappears (`wlopm --off`). **Spike S1 resolves it before any app code depends on it.** Fallback ladder either way: `ddcutil` DDC/CI → CEC standby → MOSFET on the panel's 12 V line → render black (worst: a lit black LCD glows visibly grey through mirror film).
2. **Portrait — downgraded from risk to detail (§3a).** Confirmed against **Qt 6.11** docs that `QT_QPA_EGLFS_ROTATION` does not apply to Qt Quick, and that this is architectural rather than an unfixed bug, so no Qt version (6.8.2 included) changes it. Under EGLFS rotation is a one-line QML wrapper that *is* the correct render-to-texture rotation; under Wayland the compositor does it. Author all QML portrait-first from M0 and keep the wrapper behind one `--rotate` flag. The still-untested claim is whether VC4's HDMI connector exposes a 90° plane rotation — that's Spike S2, and it's a nice-to-have, not a blocker.
3. **EGLFS with no fontconfig fonts = invisible text.** Classic Lite-image trap. Bundle the font in the qrc.
4. **Resolve the gpiochip by label, never by index** (`pinctrl-bcm2711` on the Pi 4; a Pi 5 would be `pinctrl-rp1` and renumbered). Costs one helper function and makes the sensor code hardware-independent.
5. **Heat is the silent failure.** Heatsinks + open case help, but the frame is still the thermal boundary. Mitigated by design now: the app reads its own SoC temperature and the latching throttle bitmask and surfaces both (§3). Mount the Pi away from the panel's driver board, which is its own heat source.
6. **`-j4` can OOM the linker on 2 GB.** Use `-j2` plus a swapfile for on-device builds. Doesn't apply to `pi-build.sh` on the desktop (`CLAUDE.md`, "Building for the Pi").
7. **PIR is blind to stillness.** BISS0001 only fires on motion, so a 30 s timeout *will* blank the screen while you stand there brushing your teeth. Default `wakeSeconds` to 90 and keep it in config. Set the sensor's own time potentiometer to minimum and do the timeout in software. If it still annoys you, an LD2410 mmWave module is a drop-in `IPresenceSource`.
8. **The Pi has no RTC.** Countdowns are garbage until NTP syncs. Gate the departure board on a sane-clock check.
9. **Look up platform ids once** and put them into `settings.json` (§4, "Settings"). Don't look stops up by name at runtime — fragile and wasteful.
10. **Transitous is run by volunteers: be light on it.** 4 stops every 60 s are 4 requests a minute. Never retry-storm on failure. It can stop or change at any time; the platform ids start with the name of its VBB feed (`de-VBB_`), so a renamed feed would mean new ids in `settings.json`.
    Response details (2026-12-27): asking for one platform still returns the whole stop, so the provider filters by `place.stopId`. `n` is a minimum and `window` a time span; the larger result wins. `realTime: false` means `departure` just repeats the plan.
11. **DST.** Berlin flips 25 Oct 2026. Test the destination rules and countdowns across the transition.
12. ~~**`precipitation_probability`** might return no values.~~ Checked 2026-12-27: `/v1/forecast` returned one for each of the 48 hours for Berlin.
13. **Don't let the departure board reflow while you're reading it.** This is a legibility rule, not a performance one — animate departures rolling *within* a stable board, but never let the board itself move. The fixed-height warnings region (§2) is what makes this easy to honour.
14. **An animation left running while the display is asleep is pure waste.** Gate every animator on one `awake` property (§3) rather than trusting yourself to remember.
15. **The web API has no authentication planned.** Fine on the home LAN and over VPN; **never port-forward it to the internet** — it would publish when you're home (presence) and your daily routes (transit modes).
16. **A QML module on the executable, with its files in a subfolder, has path footguns.** (a) The generated type-registration code includes `QML_ELEMENT` headers by bare file name, so the folder holding them (`src/UI/models`) must be on the target's include path, or the build fails with a missing header inside a generated `*_qmltyperegistrations.cpp`. It's on the path, and `CMirrorAdapter` (`QML_NAMED_ELEMENT`) builds; I haven't tried removing it to see the failure. (b) QML files keep their subfolder in the resource path (`qrc:/qt/qml/MirrorUi/src/UI/qml/Main.qml`), so the root is loaded with `loadFromModule("MirrorUi", "Main")` — confirmed working 2026-11-14 — and relative URLs inside QML follow the folders: `Theme.qml` in `qml/` loads the fonts as `../fonts/…`. A wrong one fails silently here: `FontLoader` just falls back to the default font. (c) The executable is `smartmirror`, the URI `MirrorUi`: the module's build output directory is named after the URI, and an executable of the same name would collide with it. (d) A `.js` file in the module needs `.pragma library` as its **very first line**, before any comment, or CMake warns and the file is re-evaluated in every QML document that imports it. (e) Custom properties must not reuse an `Item` property name: `baseline` fails with "Cannot override FINAL property"; `state` silently shadows the states machinery. (This entry used to describe the static-library plugin problem; that no longer applies, because an executable-backed module has no plugin.)
17. **Emit after the object is consistent, not before.** Slots run synchronously inside `emit`, so a slot that reacts to an error (say, by retrying) runs *before* the next line of the emitting function. Clean up, save `errno` if needed, then emit — `ClimateSensorLib`'s `ConnectToSensor()` is the worked example. Applies to every provider.
18. **Render-thread animators only move while frames are rendered.** `OpacityAnimator` / `YAnimator` advance with the render loop and write their end value back to the QML property only when they finish. Seen on the desktop 2026-11-14: a window KDE kept in the background got 2 frames in 2 s, the wake reveal froze half-way, and `grabWindow()` showed the zones' start values (invisible). On the panel this means: call `SetAwake(true)` *after* DPMS is back on, and if eglfs stops page-flipping while the panel is off, expect the reveal to start with the first real frame — which is what you want anyway.

---

## 7. Verification

**Desktop (where 90% of the work happens):**
- Today (2026-11-14): `Application/run.sh` builds and runs the app, half size; on the Pi the same script does the eglfs setup from the spikes (DRM node, hidden cursor, `ALWAYS_SET_MODE`) and probes the SHT3x. Only real data is shown, so on the desktop that's the clock and "No sensor on this machine". `--window 1080x1920` for 1:1, `--screenshot out.png` saves a frame after 2 s and quits. Q quits.
- `./smartmirror --mock --window 1080x1920 --fixtures ./fixtures` — fully offline, deterministic.
- `--mode work|friend|home` forces each destination mode without waiting for Tuesday morning.
- `--fail-transit`, `--fail-weather`, and pulling the network cable → stale badges appear, cached last-good renders, nothing crashes.

- `--no-ui` runs headless with only the web API; `--no-web` only the panel UI.

**Tests (`ctest`, one test target per library):**
- **Dependency check:** provider libraries link nothing of the app — they can't, the app is an executable; `cmake --graphviz=deps.dot` shows it at a glance. Inside the app, the UI's check is the adapter test building with no provider on its link line, plus a grep of the includes under `Application/src/UI/` (§4).
- Reachability boundaries: departure exactly at `now + walkSeconds`, one second either side.
- Destination rules at 10:29 / 10:31, Friday 23:00, Sunday 09:59, and across the DST flip.
- Transit parsing against saved replies for: cancelled departure, delayed, **no realtime data** (`realTime: false`), missing `track`, and the 404 error body.
- Web API: a client connecting mid-run receives the full current snapshot first, then only changes; a domain going stale shows up in the snapshot's freshness.

**On device:**
- `i2cdetect -y 1` shows `0x44`, and `gpiomon` confirms PIR wiring **before** the app is involved.
- `journalctl -fu smartmirror` for provider/health logging.
- Walk out of the room and confirm the panel actually goes **dark behind the glass**, not just black-and-lit.
- **72 h soak, mirror assembled and mounted:** watch RSS via `ps` for leaks, confirm the systemd watchdog never fired, and confirm countdowns are still correct after many wake cycles. For thermals the mirror now reports on itself — read **today's max** off the status bar and check `get_throttled` is still `0x0`. Cross-check once against `vcgencmd measure_temp` to confirm you're reading the sysfs value correctly, then trust the UI.
- **Confirm nothing animates while asleep.** With `QSG_RENDER_TIMING=1`, frames should be logged freely while awake (that's the point) and stop within a second of the sleep transition. Frames still arriving after the panel goes dark means an animator escaped the `awake` gate.
- **Watch the wake reveal on the device, not the laptop.** Staggered fades are the most timing-sensitive thing in the UI and the Pi 4 is slower than your desktop; check the stagger still reads as deliberate rather than sluggish, and that the first frame after DPMS-on is already the settled scene rather than a half-built one.

---

## Open items

- ~~**Graphics platform: EGLFS vs. wlroots compositor**~~ — **resolved 2026-09-12: EGLFS** (§3a).
- **Web API transport.** Check on the Pi: `apt search qt6-httpserver` and `apt search qt6-websockets`. I believe Qt WebSockets is packaged for Trixie; Qt HttpServer is unverified. The answer picks between a Qt HttpServer REST + WebSocket API, a WebSocket-only API, or a third-party HTTP library.
- **Who serves the built Flutter bundle?** `flutter build web` produces static files, but the app runs in the browser and still needs the data API — two separate jobs. Either the web API also serves the bundle from a directory passed in as a parameter (one port, same origin, no CORS), or a separate static server does (a second daemon, plus CORS headers on the API). Claude's recommendation (2026-11-14) is the first; not decided.
- **Does a connected web client keep the mirror "awake"?** If not, data seen in the web app is up to ~5 min old while nobody is in front of the mirror (sleep back-off). Options: count web clients as presence for *polling* only (panel stays dark), or accept the staleness and let the freshness badge say so.
- **Does the web app ever write?** Currently assumed read-only. Editing config from the browser would need authentication first (Risk 15).
- **Where the web consumer lives — stretch goal, not urgent.** Sven, 2026-11-14: main functionality first. `WebApiLib` was planned as a library reading `MirrorState`; with `MirrorState` inside the app a library can't. Sven's leaning: the app itself hosts the API *and* serves the built Flutter app (one process, one port), i.e. web code inside the app next to the UI, owned and started by `CMainController` like `CUiController`. The alternative is a library that knows nothing of `MirrorState` and is fed by `CMainController` through its own types. He may also revisit where `MirrorTypes` / `MirrorState` live. Decide when the web work starts.
- **`--mock` / `MockFeeder` versus "no dummy data".** Nice to have, not planned for now (Sven, 2026-12-27). The `--mock` of §4 (fixture snapshots written into `MirrorState`, for layout work on the desktop) isn't built: Sven ruled out dummy data on screen (2026-11-14). Recorded API responses replayed through the real providers would be real data, just old; decide whether that counts. Without either, the weather and transit zones can only be checked once their providers exist.
- **Next Best rule.** The UI picks the visible departure you can catch without hurrying that has you leave soonest (§4, "The UI inside the app"). Claude's choice, not yet confirmed; a per-mode preferred line would be the alternative.
- **Calendar source** (CalDAV, Google, ICS URL…) — not chosen; decides `CalendarLib`'s transport.
- **DWD Warncell ID** for your Landkreis must be looked up once and put in config.
- **Transit disruptions** have no source since the switch to Transitous. Candidates to check when the warnings are built: VBB's own API (needs a key) or transport.rest's `remarks`, for the warnings only.
