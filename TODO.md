# TODO

1. [x] Fix the temp sensor library and rename it to `Climate…`.
2. [ ] Implement the basic framework of the SmartMirror app. Structure decided
   2026-11-03, see `PLAN.md` §4: `MirrorTypes`, `MirrorState`, the
   `Application/` wiring (config, timers, sleep/wake) and `MockFeeder`, with
   `ClimateSensorLib` as the first real provider.
3. [ ] Have Claude implement the UI (in `Application/src/UI/`, against
   `MirrorState` only — it is part of the app, not a library, `PLAN.md` §4).
   - [x] All zones, wake reveal / sleep fade, countdown tick, roll-off, warning
     pages, on `PreviewData.qml` (2026-11-14). Checked on the desktop only.
   - [ ] After item 2: C++ adapters against `MirrorState`, wired in through
     `CUiController`, then delete `PreviewData.qml` and the preview keys/flags.
4. [ ] Test it (only the climate display works so far). On the Pi the app
   needs what `spikes/s3-climate-sensor/run.sh` sets up (DRM node,
   `QT_QPA_EGLFS_ALWAYS_SET_MODE`, hidden cursor): a run script or the systemd
   unit's environment.
5. [ ] Implement the Flutter web app. First check the web transport on the Pi
   (`apt search qt6-httpserver` / `qt6-websockets`), then `WebApiLib`.
6. [ ] Integrate it into the SmartMirror app: which display to use (LCD,
   web browser or both) is configurable (`consumers` in the config, `PLAN.md` §4).
7. [ ] Set up the systemd service, so the web app is always reachable at home
   (or via VPN; never port-forwarded, since the API has no auth).
8. [ ] Implement data providers for the other features: motion sensor, weather,
   public transport, calendar, … one library each under `libraries/`. By then
   they should be easy to plug in.
