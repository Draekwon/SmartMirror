# TODO

1. [ ] Fix the temp sensor library and rename it to `Climate…`
   (see `libraries/TempHumidSensorCtrlLib/TODO.md`).
2. [ ] Implement the basic framework of the SmartMirror app: data controller(s),
   data consumer(s), etc. Think the structure through myself first.
3. [ ] Have Claude implement the UI.
4. [ ] Test it (only the climate display works so far).
5. [ ] Implement the Flutter web app.
6. [ ] Integrate it into the SmartMirror app: which display to use (LCD,
   web browser or both) is configurable.
7. [ ] Set up the systemd service, so the web app is always reachable at home
   (or via VPN).
8. [ ] Implement data providers for the other features: motion sensor, weather,
   public transport, calendar, … By then they should be easy to plug in.
