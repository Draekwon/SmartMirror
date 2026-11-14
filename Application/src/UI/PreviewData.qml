import QtQuick
import MirrorUi
import "Format.js" as Format

// ---------------------------------------------------------------------------
// TEMPORARY: stands in for MirrorState and the UI's C++ adapters until those
// exist (TODO item 2, then the adapters of PLAN.md §4). Delete this file then.
//
// It produces exactly what the zones bind to, already in the shape the
// adapters will provide: departures with `minutes` and `hurry` recomputed on
// every tick, missed ones removed so the board rolls, a Next Best pick, and
// freshness states. That doubles as the contract for the adapters -- the
// role and property names here are what Main.qml and the zones expect.
//
// Two scenarios from designs/ui-sketch, with times relative to start-up so
// countdowns run: "work" (everything fresh) and "home" (transit 6 min stale,
// SoC above the warn threshold, two pages of warnings).
// ---------------------------------------------------------------------------
QtObject {
    id: preview

    property string scenario: "work"
    property date now: new Date()

    // --- what the real app takes from config.json ---------------------------
    readonly property int hurrySeconds: 120          // "hurry" below 2 min of slack
    readonly property int rowsPerStop: 2
    readonly property int transitPollSeconds: 45
    readonly property int transitStaleSeconds: 120
    readonly property real socWarnC: 70
    readonly property real socCriticalC: 78

    // --- outputs: what the zones bind to -------------------------------------
    property string modeLabel

    // States: 0 ok, 1 stale, 2 failing.
    property var health: []
    property int transitAgeSeconds: 0
    property int transitState: 0

    property real socTemperature: NaN
    property real socMaxToday: NaN
    readonly property int socState: socTemperature >= socCriticalC ? 2
                                  : socTemperature >= socWarnC ? 1 : 0

    property real insideTemperature: NaN
    property real insideHumidity: NaN
    property int insideState: 0

    property real outsideTemperature: NaN
    property real outsideHumidity: NaN
    property int weatherCode: -1
    property bool windy: false
    property int weatherState: 0
    property real todayMax: NaN
    property real todayMin: NaN
    property date sunrise
    property date sunset
    // Day while the next sun event is the sunset.
    readonly property bool isDay: sunset.getTime() < sunrise.getTime()

    property bool nextBestValid: false
    property string nextBestLine
    property string nextBestProduct
    property string nextBestDirection
    property int nextBestLeaveMinutes: 0

    // Roles: see ForecastStrip, DepartureBoard / StopCard / DepartureRow and
    // WarningList.
    readonly property ListModel forecast: ListModel {}
    readonly property ListModel stops: ListModel {}
    readonly property ListModel warnings: ListModel {}

    // --- internals -----------------------------------------------------------
    property bool ready: false
    property double loadedAt: 0
    property int transitAgeAtLoad: 0
    property bool transitPolling: true

    onScenarioChanged: if (ready) load()
    onNowChanged: if (ready) update()
    Component.onCompleted: {
        ready = true;
        load();
    }

    // The next time the clock reads hh:mm, today or tomorrow.
    function nextAt(hours: int, minutes: int): date {
        const result = new Date(now.getTime());
        result.setHours(hours, minutes, 0, 0);
        if (result.getTime() <= now.getTime()) {
            result.setDate(result.getDate() + 1);
        }
        return result;
    }

    function load() {
        const work = scenario !== "home";
        loadedAt = now.getTime();

        modeLabel = work ? "Work" : "Home";

        insideTemperature = work ? 21.4 : 22.8;
        insideHumidity = work ? 47 : 44;
        insideState = 0;

        outsideTemperature = work ? 7 : 9;
        outsideHumidity = work ? 88 : 76;
        weatherCode = 3;
        windy = !work;
        weatherState = 0;
        todayMax = work ? 12 : 13;
        todayMin = work ? 6 : 8;
        sunrise = nextAt(7, 35);      // Berlin in mid-November
        sunset = nextAt(16, 15);

        socTemperature = work ? 46 : 71;
        socMaxToday = work ? 52 : 73;

        // work: polls keep succeeding, the last one 12 s ago.
        // home: the last success was 6 min before start-up, none since.
        transitAgeAtLoad = work ? 12 : 360;
        transitPolling = work;

        loadForecast(work);
        loadStops(work);
        loadWarnings(work);
        update();
    }

    function loadForecast(work: bool) {
        const codes = work ? [3, 3, 2, 2, 61, 61, 3] : [3, 61, 61, 3, 3, 0, 2];
        const temperatures = work ? [7, 9, 11, 12, 11, 9, 8] : [9, 9, 8, 8, 8, 7, 9];
        const precipitation = work ? [10, 10, 5, 15, 60, 70, 30] : [20, 60, 70, 40, 20, 10, 10];

        // Next ~12 h in 2 h steps, starting at the next even hour.
        let hour = now.getHours() + 1;
        if (hour % 2 !== 0) {
            hour += 1;
        }
        forecast.clear();
        for (let i = 0; i < 7; ++i) {
            const h = (hour + 2 * i) % 24;
            forecast.append({
                hour: h,
                weatherCode: codes[i],
                isDay: h >= 8 && h < 16,
                temperature: temperatures[i],
                precipitation: precipitation[i]
            });
        }
    }

    function loadStops(work: bool) {
        const t0 = now.getTime();
        // inMinutes may be fractional, so a row starts mid-minute.
        const dep = (line, product, direction, platform, inMinutes, delay) => ({
            line: line, product: product, direction: direction, platform: platform,
            whenMs: t0 + inMinutes * 60000,
            delayMinutes: delay || 0,
            minutes: 0,
            hurry: false
        });

        const data = work ? [
            { label: "Hauptstr.", product: "bus", walkSeconds: 180, headwaySeconds: 600, departures: [
                dep("M29", "bus", "Roseneck", "", 4.85),
                dep("M29", "bus", "Roseneck", "", 14.5, 2),
                dep("M29", "bus", "Roseneck", "", 24.5) ] },
            { label: "S Neukölln", product: "suburban", walkSeconds: 360, headwaySeconds: 1200, departures: [
                dep("S46", "suburban", "Königs Wusterhausen", "Gl. 2", 9.5),
                dep("S46", "suburban", "Königs Wusterhausen", "Gl. 2", 29.5),
                dep("S46", "suburban", "Königs Wusterhausen", "Gl. 2", 49.5) ] },
            { label: "U Karl-Marx-Str.", product: "subway", walkSeconds: 420, headwaySeconds: 300, departures: [
                dep("U7", "subway", "Rudow", "Gl. 1", 11.5),
                dep("U7", "subway", "Rudow", "Gl. 1", 16.5, 1),
                dep("U7", "subway", "Rudow", "Gl. 1", 21.5) ] },
            { label: "Sonnenallee", product: "bus", walkSeconds: 120, headwaySeconds: 600, departures: [
                dep("M41", "bus", "Hauptbahnhof", "", 5.5),
                dep("M41", "bus", "Sonnenallee/Baumschulenstr.", "", 8.5),
                dep("M41", "bus", "Hauptbahnhof", "", 15.5) ] }
        ] : [
            { label: "Hauptstr.", product: "bus", walkSeconds: 180, headwaySeconds: 600, departures: [
                dep("M29", "bus", "Hermannplatz", "", 4.85, 4),
                dep("M29", "bus", "Hermannplatz", "", 15.5),
                dep("M29", "bus", "Hermannplatz", "", 25.5) ] },
            { label: "S Neukölln", product: "suburban", walkSeconds: 360, headwaySeconds: 1200, departures: [
                dep("S46", "suburban", "Westend", "Gl. 1", 8.5),
                dep("S46", "suburban", "Westend", "Gl. 1", 28.5),
                dep("S46", "suburban", "Westend", "Gl. 1", 48.5) ] },
            { label: "U Karl-Marx-Str.", product: "subway", walkSeconds: 420, headwaySeconds: 300, departures: [
                dep("U7", "subway", "Rathaus Spandau", "Gl. 2", 9.5),
                dep("U7", "subway", "Rathaus Spandau", "Gl. 2", 14.5),
                dep("U7", "subway", "Rathaus Spandau", "Gl. 2", 19.5) ] },
            { label: "Sonnenallee", product: "bus", walkSeconds: 120, headwaySeconds: 600, departures: [
                dep("M41", "bus", "Hauptbahnhof", "", 6.5),
                dep("M41", "bus", "Sonnenallee/Baumschulenstr.", "", 12.5),
                dep("M41", "bus", "Hauptbahnhof", "", 16.5) ] }
        ];

        stops.clear();
        for (const stop of data) {
            stops.append(stop);
        }
    }

    function loadWarnings(work: bool) {
        warnings.clear();
        if (work) {
            warnings.append({ tag: "BVG · U7", text: "Aufzug U Karl-Marx-Str. außer Betrieb", severity: 0 });
            return;
        }
        const until = new Date(now.getTime() + 2 * 3600 * 1000);
        until.setMinutes(0);
        warnings.append({ tag: "DWD · UNTIL " + Format.clock(until),
                          text: "Sturmböen bis 70 km/h aus West", severity: 1 });
        warnings.append({ tag: "MIRROR · SOC",
                          text: "71 °C, above the 70° warn threshold", severity: 1 });
        warnings.append({ tag: "BVG · M41",
                          text: "Umleitung zwischen Hermannplatz und Sonnenallee", severity: 0 });
    }

    // A follow-up departure one headway after the stop's last one.
    function appendNext(stop, departures) {
        const last = departures.get(departures.count - 1);
        departures.append({
            line: last.line, product: last.product, direction: last.direction,
            platform: last.platform,
            whenMs: last.whenMs + stop.headwaySeconds * 1000,
            delayMinutes: 0, minutes: 0, hurry: false
        });
    }

    // The adapters' 1 Hz job.
    function update() {
        const nowMs = now.getTime();
        const elapsed = (nowMs - loadedAt) / 1000;

        const age = transitAgeAtLoad + elapsed;
        transitAgeSeconds = Math.floor(transitPolling ? age % transitPollSeconds : age);
        transitState = transitAgeSeconds > transitStaleSeconds ? 1 : 0;

        // Reassign only on change: a new array rebuilds the Repeater.
        const newHealth = [
            { label: "Transit", state: transitState },
            { label: "Weather", state: weatherState },
            { label: "DWD", state: 0 },
            { label: "Sensors", state: insideState }
        ];
        if (JSON.stringify(newHealth) !== JSON.stringify(health)) {
            health = newHealth;
        }

        let best = { line: "", product: "", direction: "" };
        let bestSlack = Infinity;
        for (let i = 0; i < stops.count; ++i) {
            const stop = stops.get(i);
            const departures = stop.departures;
            const walkMs = stop.walkSeconds * 1000;

            // Roll off what can no longer be reached. Removing (not resetting)
            // is what lets the ListView animate it out.
            while (departures.get(0).whenMs - walkMs < nowMs) {
                if (departures.count < 2) {
                    appendNext(stop, departures);
                }
                departures.remove(0);
            }
            // One spare row below the visible two, so the next one has
            // something to slide up from.
            while (departures.count < rowsPerStop + 1) {
                appendNext(stop, departures);
            }

            for (let j = 0; j < departures.count; ++j) {
                const d = departures.get(j);
                const slackSeconds = (d.whenMs - walkMs - nowMs) / 1000;
                const minutes = Math.floor((d.whenMs - nowMs) / 60000);
                const hurry = slackSeconds < hurrySeconds;
                if (d.minutes !== minutes) {
                    departures.setProperty(j, "minutes", minutes);
                }
                if (d.hurry !== hurry) {
                    departures.setProperty(j, "hurry", hurry);
                }

                // Next Best: of the visible rows, the one you can catch
                // without hurrying that has you leave soonest.
                if (j < rowsPerStop && !hurry && slackSeconds < bestSlack) {
                    bestSlack = slackSeconds;
                    best = { line: d.line, product: d.product, direction: d.direction };
                }
            }
        }

        nextBestValid = bestSlack !== Infinity;
        if (nextBestValid) {
            nextBestLine = best.line;
            nextBestProduct = best.product;
            nextBestDirection = best.direction;
            nextBestLeaveMinutes = Math.floor(bestSlack / 60);
        }
    }
}
