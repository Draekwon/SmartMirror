# s3-climate-sensor

**Question:** does `ClimateSensorLib` read the Grove SHT31 reliably on the
Pi, and do the numbers make sense?

This covers the SHT31 half of PLAN.md's Milestone S3, one step further than the
`i2cdetect` smoke test: the real library, the real bus and a real EGLFS screen,
measuring every 5 s. The PIR half is not part of this spike.

## Running it

On the Pi, after `git pull`:

```bash
spikes/s3-climate-sensor/run.sh
```

| Flag | Effect |
|---|---|
| `--interval 2` | measure every 2 s instead of 5 |
| `--rotate 90` | if the text is upside down. Default is 270 on eglfs, which was right for the test monitor in S2 |
| `--bus /dev/i2c-N` | I²C bus node. Default `/dev/i2c-1`, the controller on GPIO2/3 |
| `--address 0x45` | for a breakout with the ADDR pin tied high. Default `0x44`, which is what the Grove board uses |
| `--no-build` / `--clean` | skip the build / delete the build dir first |

Ctrl-C quits, and `run.sh` then switches the panel off (it asks for `sudo`
if your user needs a password for it). Every reading and error is also printed
to the SSH session.

Before launching, `run.sh` checks that the bus node exists and is accessible,
then probes **only the chosen address**. These checks only warn; the app runs
either way so you can also see how it reports a failure. `UU` from the probe
means a kernel driver has claimed the address, typically
`dtoverlay=i2c-sensor,sht3x`. Raw I²C can't work alongside that driver, and the
app reports it as `EBUSY` from `ConnectToSensor()`.

If `ConnectToSensor()` fails (missing node, permissions, `EBUSY`), the app
shows the error and **doesn't poll**, so the real cause stays on screen. Note
that a successful connect doesn't prove the sensor is there: nothing goes over
the wire until the first measurement, so wiring faults show up as a write
error on reading #1.

## What to check

1. **Plausible values.** Compare against any room thermometer. The Grove wiki
   gives ±0.3 °C / ±2 % RH, so a few tenths of a degree off is normal and 2 °C
   off is not.
2. **It's live.** Breathe on the sensor. Humidity should jump sharply within one
   or two readings, then fall back over a minute or so. A value that never moves
   points to a stuck or cached reading, not a working sensor.
3. **It's reliable.** Leave it running for an hour. The error count should stay
   at 0. Occasional CRC failures point to the cable or electrical noise, and the
   app will need a retry policy.
4. **Self-heating (the frame question).** Note the temperature with the sensor
   hanging at the end of its cable, then with it lying near the Pi's heatsinks.
   The difference shows how far outside the frame the sensor needs to be (see
   CLAUDE.md → "The climate sensor must be outside the frame").

## Off the Pi

The app checks `/proc/device-tree/model` and **refuses to construct the
sensor** unless it says Raspberry Pi, whatever `--bus` says. The default
`/dev/i2c-1` exists on a desktop too but is a different bus. On the dev desktop it's
one of the NVIDIA card's display (DDC) buses, and the user has access to it
through an ACL. Off the Pi the screen shows an amber "not a Raspberry Pi"
message, which is enough to check the layout from Qt Creator.

## Files

| File | |
|---|---|
| `main.cpp` | options, the Pi guard, the interval `QTimer`, connecting the sensor's signals to the readout |
| `ClimateReadout.h/.cpp` | adapts the driver's signals into Q_PROPERTYs QML can bind to, and tracks staleness |
| `Main.qml` | portrait 1080×1920 canvas inside the S2 rotation wrapper: header with clock and status, both values, the humidity gauge, 10-minute charts, errors |
| `Theme.qml` | singleton with the colours from `designs/ui-sketch` and `designs/icons`, and the Barlow font loaders |
| `MirrorText.qml` | `Text` with the theme's font and colour |
| `ThermometerIcon.qml`, `DropletIcon.qml`, `WarningIcon.qml` | icons drawn with `Canvas`; the first two fill up to the current value |
| `HumidityGauge.qml`, `Sparkline.qml`, `StatusPill.qml` | the comfort bar, one chart series, the live/stale dot that pulses on every reading |
| `fonts/` | Barlow 500/600 as woff2, copied from `designs/ui-sketch/fonts`, with its OFL licence |
| `run.sh` | build, display + sensor preflight, DRM node selection, launch |

The icons are drawn with `Canvas` instead of loaded as SVG because their fill
follows the live value, which a static SVG can't do.

The fonts are woff2, which needs FreeType built with brotli. Trixie's
`libfreetype6` depends on `libbrotli1`, so they should load on the Pi. If they
don't, the text falls back to DejaVu Sans, whose digits are wider.

The library is built from source through `add_subdirectory`, so edits to it are
picked up by the next `./run.sh`.
