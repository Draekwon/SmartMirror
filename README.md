# SmartMirror

A smart mirror: a portrait display behind two-way mirror film, driven by a Raspberry
Pi 4. It shows the time, the indoor climate, the weather and the next departures from
nearby stops, including when to leave to catch them.

Written in C++20 and QML with Qt 6.8. It draws straight to the display through
EGLFS, without a desktop or compositor.

<img src="designs/ui-sketch/png/01-work-morning.png" width="320" alt="Design sketch of the mirror's display">

*Design sketch with made-up data.*

## Status

Work in progress.

- **Working on the Pi:** clock, indoor climate (SHT31 sensor), weather, departures,
  settings that reload while the app runs.
- **Planned:** weather warnings, Pi health, switching the display off when nobody is
  there.

[TODO.md](TODO.md) has the current list, [PLAN.md](PLAN.md) the design and the
reasons behind it.

## Code

| Folder | Contents |
|---|---|
| `Application/` | the app: main controller, settings, state and the QML UI |
| `libraries/` | one library per data source, independent of the app |
| `spikes/` | small programs that tested the hardware first |
| `designs/` | UI sketch and icon options |
| `web_monitor/` | placeholder for a later web version |

## Build and run

On a Linux desktop or on the Pi:

```bash
Application/run.sh
```

On a desktop, the script builds inside the VS Code Flatpak and expects Qt 6.8.2 in
`~/Qt`. The app then opens in a window. There is no climate sensor on a desktop, so
that area shows an error.

To build for the Pi on a desktop, in an emulated arm64 container (needs distrobox
and podman):

```bash
./pi-build.sh
```

The script prints how to copy the result to the Pi and start it.

## Settings

On its first start, the app creates a `settings.json` next to the executable. Set
your own coordinates and stops there; the defaults are the centre of Berlin and the
U5 at Alexanderplatz. Changes apply as soon as the file is saved.

Each stop needs the ids of its platforms, one per direction. [PLAN.md](PLAN.md)
explains how to find them (search for "Finding a platform id").
`transit_product` is 1 for S-Bahn, 2 for U-Bahn, 3 for tram and 4 for bus.

## Data sources

- **Public transport:** [Transitous](https://transitous.org/), run by volunteers. It
  combines data from many providers; **see the
  [list of sources and their licences](https://transitous.org/sources/)**. Data for
  Berlin and Brandenburg comes from [VBB](https://www.vbb.de/) (CC BY 4.0).
  Transitous also uses data © [OpenStreetMap
  contributors](https://www.openstreetmap.org/copyright).
- **Weather:** [Weather data by Open-Meteo.com](https://open-meteo.com/)
  ([CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)).

Neither needs an API key. Both have usage conditions, so read them before you run
your own mirror: [Transitous](https://transitous.org/api/),
[Open-Meteo](https://open-meteo.com/en/terms).

## Licence

[MIT](LICENSE). Third-party files keep their own licences:

- the Barlow font: [SIL Open Font License 1.1](Application/src/UI/fonts/OFL-Barlow.txt)
- the icon previews in `designs/icons/`: see the [list there](designs/icons/README.md)
