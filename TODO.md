# TODO

## Next: data providers

One library each under `libraries/`. Each brings its own settings along.

1. [ ] Public transport (Transitous).
   - [x] `TransitLib` (by Claude, 2026-12-27).
   - [ ] Stops in `settings.json`, wiring in `CMainController`.
   - [x] Licence (MIT) and README with a link to
     <https://transitous.org/sources/>.
   - [ ] Before regular use: make the repo public and use its URL as the contact
     in the User-Agent.
2. [ ] Weather warnings (DWD).
3. [ ] Pi health (temperature, throttling).
4. [ ] Calendar. Source not chosen yet.

## Later

- [ ] Presence and sleep: waits for a new PIR sensor.
- [ ] systemd service (start at boot, restart on crash), once the app is worth
  showing.
- [ ] UI (Claude): a REALLY SMALL credit line at the bottom of the screen, e.g.
  "Weather: Open-Meteo.com · Transit: Transitous". Open-Meteo's licence wants its
  link wherever the data is shown. It only has to be there, so the size rules for
  text behind the film don't apply.
- [ ] Test what couldn't be tested yet: every UI area that has no data so far,
  the wake / sleep animation on the Pi, legibility behind the mirror film.

## Stretch goals

- [ ] Flutter web app plus the web API it needs (`PLAN.md`, Open items). Never
  port-forwarded: the API has no login.
- [ ] Choose where the mirror is shown: display, web app or both.
- [ ] `MockFeeder`: made-up data to test the UI without real sources. Nice to
  have.

## Done

- [x] `ClimateSensorLib`, running on the Pi.
- [x] Weather: `WeatherLib` (by Claude), coordinates in `settings.json`, running on
  the Pi (2026-12-27).
- [x] App framework: `CMainController`, `MirrorState`, `settings.json` with live
  reload.
- [x] UI (by Claude): all areas, including empty and error states.
- [x] Build for the Pi on the desktop (`pi-build.sh`), first run on the Pi
  (2026-12-27).
