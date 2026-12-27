# TODO

1. [x] Fix the temp sensor library and rename it to `Climate…`.
2. [ ] Implement the basic framework of the SmartMirror app. Structure decided
   2026-11-03, see `PLAN.md` §4: `MirrorTypes`, `MirrorState`, the
   `Application/` wiring (config, timers, sleep/wake) and `MockFeeder`, with
   `ClimateSensorLib` as the first real provider.
   - [x] `MirrorTypes`, `MirrorState` in `Application/src/Types/`; climate
     written into it by `CMainController` (2026-11-14).
   - [x] `CMainController` owns `CMirrorState` and `CUiController` and starts
     the UI; climate timer no longer spins on a failed connect (2026-11-14).
   - [x] `settings.json` next to the executable → `SPresentationSettings`, with
     live reload: `CSettingsHandler` (2026-12-27).
   - [ ] More settings, each together with the feature that reads it:
     coordinates (weather), stops (transit), poll intervals, sensor address.
   - [ ] Presence / sleep state machine. **Postponed** until there is a new PIR
     sensor (2026-12-27).
   - [ ] `MockFeeder`: open, see `PLAN.md` Open items ("no dummy data").
3. [ ] Have Claude implement the UI (in `Application/src/UI/`, against
   `MirrorState` only — it is part of the app, not a library, `PLAN.md` §4).
   - [x] All zones, wake reveal / sleep fade, countdown tick, roll-off, warning
     pages (2026-11-14). Checked on the desktop only.
   - [x] C++ adapters against `MirrorState`; empty and error states in every
     area; `PreviewData.qml` deleted (2026-11-14).
4. [ ] Test it (only the climate display works so far). `Application/run.sh`
   builds and runs it on the Pi (eglfs, DRM node, hidden cursor, sensor probe)
   and on the desktop.
   - [x] Build for the Pi on the desktop: `pi-build.sh` packs a `.tar.gz`
     (2026-12-27; `CLAUDE.md`, "Building for the Pi").
   - [x] First run on the Pi, from the archive (Sven, 2026-12-27).
   **5 and 6 are a stretch goal (2026-11-14): main functionality first, so
   item 8 comes before them.**
5. [ ] Implement the Flutter web app. First check the web transport on the Pi
   (`apt search qt6-httpserver` / `qt6-websockets`) and decide where the web
   API lives (`PLAN.md` Open items), then build it.
6. [ ] Integrate it into the SmartMirror app: which display to use (LCD,
   web browser or both) is configurable (`consumers` in the config, `PLAN.md` §4).
7. [ ] Set up the systemd service, so the web app is always reachable at home
   (or via VPN; never port-forwarded, since the API has no auth). The mirror
   itself needs the service too (start at boot, restart on crash), so that
   part isn't a stretch goal.
8. [ ] Implement data providers for the other features: weather, public
   transport, calendar, … one library each under `libraries/`. By then
   they should be easy to plug in. The motion sensor is postponed (item 2).
