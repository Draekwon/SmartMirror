# TODO

1. [x] Fix the temp sensor library and rename it to `Climate…`.
2. [ ] Implement the basic framework of the SmartMirror app. Structure decided
   2026-11-03, see `PLAN.md` §4: `MirrorTypes`, `MirrorState`, the `app/`
   wiring (config, timers, sleep/wake) and `MockFeeder`, with
   `ClimateSensorLib` as the first real provider.
3. [ ] Have Claude implement the UI (`QmlUiLib`, against `MirrorState`).
4. [ ] Test it (only the climate display works so far).
5. [ ] Implement the Flutter web app. First check the web transport on the Pi
   (`apt search qt6-httpserver` / `qt6-websockets`), then `WebApiLib`.
6. [ ] Integrate it into the SmartMirror app: which display to use (LCD,
   web browser or both) is configurable (`consumers` in the config, `PLAN.md` §4).
7. [ ] Set up the systemd service, so the web app is always reachable at home
   (or via VPN; never port-forwarded, since the API has no auth).
8. [ ] Implement data providers for the other features: motion sensor, weather,
   public transport, calendar, … one library each under `libraries/`. By then
   they should be easy to plug in.
