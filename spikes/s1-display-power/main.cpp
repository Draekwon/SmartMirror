#include "Diagnostics.h"
#include "DisplayPower.h"
#include "Keyboard.h"

#include <QCommandLineParser>
#include <QDateTime>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QScreen>
#include <QTextStream>
#include <QTimer>

#include <atomic>
#include <csignal>
#include <memory>

// ---------------------------------------------------------------------------
// Output helper. Everything the spike reports goes to stdout in one stream so
// it reads cleanly over SSH; Qt's own warnings still go to stderr.
// ---------------------------------------------------------------------------
static void line(const QString &s = QString())
{
    QTextStream out(stdout);
    out << s << Qt::endl;
}

static QString stamp()
{
    return QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz"));
}

// ---------------------------------------------------------------------------
// Signal handling.
//
// WHY THIS MATTERS MORE THAN USUAL: if this process dies while the display is
// blanked, the display STAYS blanked. Under EGLFS there is then no compositor
// and no other DRM master to turn it back on, so a Ctrl-C at the wrong moment
// leaves you looking at a dark panel wondering whether you broke the monitor.
//
// A signal handler may only touch async-signal-safe things, so it just sets a
// flag; a QTimer polls it and asks Qt to quit properly, which runs the
// aboutToQuit handler that restores power.
// ---------------------------------------------------------------------------
static std::atomic_bool g_interrupted{false};

extern "C" void handleSignal(int) { g_interrupted = true; }

// ---------------------------------------------------------------------------
// The blank/wake cycle.
// ---------------------------------------------------------------------------
class CycleRunner
{
public:
    CycleRunner(IDisplayPower *power, Diagnostics *diag,
                int onSeconds, int offSeconds, int cycles, bool exitAfter)
        : m_power(power), m_diag(diag),
          m_onSeconds(onSeconds), m_offSeconds(offSeconds),
          m_cycles(cycles), m_exitAfter(exitAfter)
    {
        m_tick.setInterval(1000);
        m_tick.setTimerType(Qt::PreciseTimer);
        QObject::connect(&m_tick, &QTimer::timeout, [this] { onTick(); });
    }

    void start()
    {
        m_cycleIndex = 1;
        m_diag->setCycle(m_cycleIndex, m_cycles);
        enterVisible();
        m_tick.start();
    }

private:
    enum class Phase { Visible, Blanked, Done };

    void enterVisible()
    {
        m_phase = Phase::Visible;
        m_secondsLeft = m_onSeconds;
        m_diag->setPhase(QStringLiteral("DISPLAY ON"));
        m_diag->setSecondsLeft(m_secondsLeft);
        line(QStringLiteral("[%1] cycle %2/%3 — display on, blanking in %4 s")
                 .arg(stamp()).arg(m_cycleIndex).arg(m_cycles).arg(m_onSeconds));
    }

    void blank()
    {
        line();
        line(QStringLiteral("[%1] >>> requesting POWER OFF").arg(stamp()));

        QElapsedTimer t;
        t.start();
        const bool ok = m_power->setPowerOn(false);
        const qint64 callMs = t.elapsed();

        const QString readBack = m_power->readBackState();
        m_diag->setLastReadBack(readBack);

        line(QStringLiteral("      request issued: %1   (call took %2 ms)")
                 .arg(ok ? QStringLiteral("ok") : QStringLiteral("FAILED")).arg(callMs));
        line(QStringLiteral("      state read back: %1").arg(readBack));
        line(QStringLiteral("      >>> LOOK AT THE PANEL NOW. Dark, or black-but-backlit?"));

        // A backend can report success and change nothing -- see the comment on
        // QtPrivateDisplayPower::readBackState().
        if (ok && readBack == QLatin1String("On")) {
            line(QStringLiteral("      !! read-back still says On. This backend is very "
                                "likely a no-op on this platform."));
        }

        m_phase = Phase::Blanked;
        m_secondsLeft = m_offSeconds;
        m_diag->setPhase(QStringLiteral("DISPLAY OFF"));
        m_diag->setSecondsLeft(m_secondsLeft);
    }

    void wake()
    {
        line(QStringLiteral("[%1] <<< requesting POWER ON").arg(stamp()));

        QElapsedTimer t;
        t.start();
        const bool ok = m_power->setPowerOn(true);
        const qint64 callMs = t.elapsed();

        const QString readBack = m_power->readBackState();
        m_diag->setLastReadBack(readBack);

        line(QStringLiteral("      request issued: %1   (call took %2 ms)")
                 .arg(ok ? QStringLiteral("ok") : QStringLiteral("FAILED")).arg(callMs));
        line(QStringLiteral("      state read back: %1").arg(readBack));
        line(QStringLiteral("      >>> TIME THE PANEL: how long until a readable image?"));
        line(QStringLiteral("          (the call above returns immediately; the monitor's own "
                            "re-sync is the latency that matters for the wake animation)"));
        line();

        if (m_cycleIndex >= m_cycles) {
            finish();
            return;
        }

        ++m_cycleIndex;
        m_diag->setCycle(m_cycleIndex, m_cycles);
        enterVisible();
    }

    void finish()
    {
        m_phase = Phase::Done;
        m_tick.stop();
        m_diag->setPhase(QStringLiteral("CYCLE COMPLETE"));
        m_diag->setSecondsLeft(0);

        line(QStringLiteral("[%1] all %2 cycle(s) complete. Display left ON.")
                 .arg(stamp()).arg(m_cycles));

        if (m_exitAfter) {
            line(QStringLiteral("      --exit-after given, quitting."));
            QCoreApplication::quit();
        } else {
            line(QStringLiteral("      still running so you can study the rotation test on "
                                "screen. Ctrl-C to quit (power is restored on exit)."));
        }
    }

    void onTick()
    {
        if (m_secondsLeft > 0) {
            --m_secondsLeft;
            m_diag->setSecondsLeft(m_secondsLeft);
        }
        if (m_secondsLeft > 0)
            return;

        switch (m_phase) {
        case Phase::Visible: blank(); break;
        case Phase::Blanked: wake();  break;
        case Phase::Done:                 break;
        }
    }

    IDisplayPower *m_power;
    Diagnostics *m_diag;
    QTimer m_tick;
    int m_onSeconds;
    int m_offSeconds;
    int m_cycles;
    bool m_exitAfter;
    int m_cycleIndex = 0;
    int m_secondsLeft = 0;
    Phase m_phase = Phase::Visible;
};

// ---------------------------------------------------------------------------

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("s1-display-power"));
    app.setApplicationVersion(QStringLiteral("1.0"));

    QCommandLineParser parser;
    parser.setApplicationDescription(
        "SmartMirror spike S1/S2 — display blanking and portrait rotation.\n"
        "Runs one blank/wake cycle and renders a rotation test pattern.");
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption rotateOpt({"r", "rotate"},
        "Rotate the QML canvas: auto, 0, 90, 180, 270. 'auto' rotates whenever "
        "the canvas is portrait but the surface is landscape — i.e. what the real "
        "app would do. Pass 0 explicitly to see the unrotated failure case.",
        "deg", "auto");
    QCommandLineOption onOpt("on-seconds",  "Seconds to stay visible before blanking.", "s", "10");
    QCommandLineOption offOpt("off-seconds", "Seconds to stay blanked.", "s", "10");
    QCommandLineOption cyclesOpt({"c", "cycles"},
        "How many blank/wake cycles. Use 20 for the monitor re-sync reliability "
        "test in CLAUDE.md.", "n", "1");
    QCommandLineOption backendOpt({"b", "backend"},
        "Power backend: auto, qt, wlopm, overlay, null. Real blanking only works "
        "on eglfs or a wlroots compositor; on GNOME/KDE 'auto' picks overlay.",
        "name", "auto");
    QCommandLineOption windowOpt({"w", "window"},
        "Window size on desktop platforms, e.g. 1920x1080. Ignored on eglfs, "
        "where the window always fills the screen.", "WxH", "1280x720");
    QCommandLineOption canvasOpt("canvas", "Canvas size in portrait coords.", "WxH", "1080x1920");
    QCommandLineOption fitOpt("fit",
        "Scale the canvas down to fit the window. Default ON off-device (the "
        "window size is arbitrary there); default OFF on eglfs, where a canvas "
        "that does not fit should be visibly clipped, because that is the finding.");
    QCommandLineOption noFitOpt("no-fit", "Never scale the canvas. See --fit.");
    QCommandLineOption exitOpt("exit-after", "Quit as soon as the cycles finish.");
    QCommandLineOption manualOpt({"m", "manual"},
        "Skip the automatic cycle and drive the display with the keyboard. Best "
        "for letting a monitor reach its own standby timeout.");

    parser.addOptions({rotateOpt, onOpt, offOpt, cyclesOpt, backendOpt,
                       windowOpt, canvasOpt, fitOpt, noFitOpt, exitOpt, manualOpt});
    parser.process(app);

    auto parseSize = [](const QString &s, int dw, int dh, int *w, int *h) {
        const QStringList parts = s.split(QLatin1Char('x'), Qt::SkipEmptyParts);
        bool ok1 = false, ok2 = false;
        if (parts.size() == 2) {
            const int a = parts[0].toInt(&ok1);
            const int b = parts[1].toInt(&ok2);
            if (ok1 && ok2 && a > 0 && b > 0) { *w = a; *h = b; return; }
        }
        *w = dw; *h = dh;
    };

    const int onSeconds = qMax(1, parser.value(onOpt).toInt());
    const int offSeconds = qMax(1, parser.value(offOpt).toInt());
    const int cycles = qMax(1, parser.value(cyclesOpt).toInt());
    const bool exitAfter = parser.isSet(exitOpt);
    const bool manual = parser.isSet(manualOpt);

    int canvasW = 1080, canvasH = 1920;
    parseSize(parser.value(canvasOpt), 1080, 1920, &canvasW, &canvasH);

    DisplayPowerBackend backend = DisplayPowerBackend::Auto;
    const QString backendStr = parser.value(backendOpt);
    if (backendStr == QLatin1String("qt"))           backend = DisplayPowerBackend::QtPrivate;
    else if (backendStr == QLatin1String("wlopm"))   backend = DisplayPowerBackend::Wlopm;
    else if (backendStr == QLatin1String("overlay")) backend = DisplayPowerBackend::Overlay;
    else if (backendStr == QLatin1String("null"))    backend = DisplayPowerBackend::Null;

    // -----------------------------------------------------------------------
    // Gather platform facts. This block *is* the S2 result.
    // -----------------------------------------------------------------------
    QScreen *screen = app.primaryScreen();
    const QRect geo = screen ? screen->geometry() : QRect();
    const bool screenIsPortrait = geo.height() > geo.width();
    const bool onDevice = (app.platformName() == QLatin1String("eglfs"));

    // On eglfs the window always fills the screen; elsewhere honour --window.
    int winW = geo.width(), winH = geo.height();
    if (!onDevice)
        parseSize(parser.value(windowOpt), 1280, 720, &winW, &winH);

    // Rotation. 'auto' = rotate a portrait canvas onto a landscape surface,
    // which is what the real app does under eglfs. An explicit 0 is how you
    // reproduce the failure case.
    int rotateDeg = 0;
    const QString rotStr = parser.value(rotateOpt);
    if (rotStr.compare(QLatin1String("auto"), Qt::CaseInsensitive) == 0) {
        const bool surfaceLandscape = winW >= winH;
        const bool canvasPortrait = canvasH > canvasW;
        rotateDeg = (surfaceLandscape == canvasPortrait) ? 90 : 0;
    } else {
        rotateDeg = rotStr.toInt();
    }

    // Fit: default on off-device (window size is arbitrary there), off on the
    // device (clipping is the finding). Explicit flags win.
    bool fit = !onDevice;
    if (parser.isSet(fitOpt))   fit = true;
    if (parser.isSet(noFitOpt)) fit = false;

    // Read the env var ourselves. Qt will have already consumed it -- and,
    // per Qt's docs, ignored it for Qt Quick.
    const QByteArray rotEnv = qgetenv("QT_QPA_EGLFS_ROTATION");

    Diagnostics *diag = Diagnostics::instance();
    diag->setPlatformInfo(
        app.platformName(),
        screen ? screen->name() : QStringLiteral("(none)"),
        QStringLiteral("%1 x %2").arg(geo.width()).arg(geo.height()),
        screen ? QStringLiteral("%1 x %2 mm")
                     .arg(screen->physicalSize().width(), 0, 'f', 0)
                     .arg(screen->physicalSize().height(), 0, 'f', 0)
               : QStringLiteral("?"),
        screen ? screen->devicePixelRatio() : 1.0,
        screenIsPortrait);
    diag->setEglfsRotationEnv(rotEnv.isEmpty() ? QStringLiteral("(not set)")
                                               : QString::fromLatin1(rotEnv));
    diag->setCanvas(canvasW, canvasH, rotateDeg, fit);
    diag->setWindowSize(winW, winH);

    std::unique_ptr<IDisplayPower> power = createDisplayPower(
        backend, [diag](bool off) { diag->setSimulatedOff(off); });
    diag->setBackend(power->name(), power->detail());

    // -----------------------------------------------------------------------
    // Report
    // -----------------------------------------------------------------------
    line(QStringLiteral("================================================================"));
    line(QStringLiteral(" SmartMirror spike S1/S2"));
    line(QStringLiteral("================================================================"));
    line(QStringLiteral(" Qt runtime            : %1").arg(QLatin1String(qVersion())));
    line(QStringLiteral(" QPA platform          : %1").arg(app.platformName()));
    line(QStringLiteral(" Screen name           : %1").arg(diag->property("screenName").toString()));
    line(QStringLiteral(" Screen geometry       : %1").arg(diag->property("screenGeometry").toString()));
    line(QStringLiteral(" Physical size         : %1").arg(diag->property("physicalSize").toString()));
    line(QStringLiteral(" devicePixelRatio      : %1").arg(screen ? screen->devicePixelRatio() : 1.0));
    line();
    line(QStringLiteral(" -- rotation (spike S2) ----------------------------------------"));
    line(QStringLiteral(" QT_QPA_EGLFS_ROTATION : %1").arg(diag->property("eglfsRotationEnv").toString()));
    line(QStringLiteral(" Qt reports screen as  : %1").arg(screenIsPortrait
             ? QStringLiteral("PORTRAIT") : QStringLiteral("LANDSCAPE")));
    if (!rotEnv.isEmpty() && !screenIsPortrait) {
        line(QStringLiteral(" ==> QT_QPA_EGLFS_ROTATION=%1 was set, yet Qt still reports a")
                 .arg(QString::fromLatin1(rotEnv)));
        line(QStringLiteral("     LANDSCAPE screen. That is the documented behaviour: the"));
        line(QStringLiteral("     variable rotates the raster backing store for QWidget"));
        line(QStringLiteral("     software rendering, and Qt Quick has no backing store."));
        line(QStringLiteral("     Hence the QML wrapper. Re-run with --rotate 90."));
    }
    line(QStringLiteral(" QML canvas            : %1 x %2, rotation %3 deg%4")
             .arg(canvasW).arg(canvasH).arg(rotateDeg)
             .arg(fit ? QStringLiteral(", scaled to fit") : QString()));
    line(QStringLiteral(" Orientation           : %1 canvas on %2 screen -> %3")
             .arg(canvasH > canvasW ? QStringLiteral("portrait") : QStringLiteral("landscape"),
                  winW >= winH ? QStringLiteral("landscape") : QStringLiteral("portrait"),
                  diag->orientationMatches() ? QStringLiteral("MATCHED")
                                             : QStringLiteral("MISMATCHED")));
    if (winW > 1920 || winH > 1920) {
        line(QStringLiteral("     NOTE: this screen is bigger than 1920x1080, so a 1080x1920"));
        line(QStringLiteral("     canvas fits in BOTH orientations and nothing gets clipped."));
        line(QStringLiteral("     Judge rotation by the Orientation line above and by whether"));
        line(QStringLiteral("     the on-screen text reads sideways — not by clipping."));
    }
    line();
    line(QStringLiteral(" -- blanking (spike S1) ----------------------------------------"));
    line(QStringLiteral(" Desktop               : %1")
             .arg(QString::fromLocal8Bit(qgetenv("XDG_CURRENT_DESKTOP")).isEmpty()
                      ? QStringLiteral("(none / bare)")
                      : QString::fromLocal8Bit(qgetenv("XDG_CURRENT_DESKTOP"))));
    line(QStringLiteral(" Backend               : %1").arg(power->name()));
    line(QStringLiteral(" Backend detail        : %1").arg(power->detail()));
    line(QStringLiteral(" Initial state         : %1").arg(power->readBackState()));
    line(QStringLiteral(" Plan                  : on %1 s -> off %2 s -> on, x%3")
             .arg(onSeconds).arg(offSeconds).arg(cycles));
    if (!onDevice) {
        line();
        line(QStringLiteral(" ==> NOT on eglfs, so this is NOT the S1 hardware test."));
        line(QStringLiteral("     Real blanking needs either eglfs (app is DRM master) or a"));
        line(QStringLiteral("     wlroots compositor (labwc/cage/sway). GNOME's Mutter and"));
        line(QStringLiteral("     KDE's KWin do not implement wlr-output-power-management,"));
        line(QStringLiteral("     and Wayland deliberately gives ordinary clients no way to"));
        line(QStringLiteral("     power down a monitor. Off-device you are testing the cycle"));
        line(QStringLiteral("     logic and the rotation wrapper, nothing more."));
    }
    line(QStringLiteral("================================================================"));
    line();

    // -----------------------------------------------------------------------
    // Safety net: never exit leaving the panel dark.
    // -----------------------------------------------------------------------
    QObject::connect(&app, &QGuiApplication::aboutToQuit, [&power] {
        line(QStringLiteral("[%1] exiting — restoring display power").arg(stamp()));
        power->setPowerOn(true);
    });

    std::signal(SIGINT, handleSignal);
    std::signal(SIGTERM, handleSignal);
    QTimer signalPoll;
    signalPoll.setInterval(200);
    QObject::connect(&signalPoll, &QTimer::timeout, [&app] {
        if (g_interrupted) {
            line();
            line(QStringLiteral("[%1] interrupted").arg(stamp()));
            app.quit();
        }
    });
    signalPoll.start();

    // -----------------------------------------------------------------------
    QQmlApplicationEngine engine;
    engine.loadFromModule("SpikeDisplayPower", "Main");
    if (engine.rootObjects().isEmpty()) {
        line(QStringLiteral("FATAL: QML failed to load."));
        return 1;
    }

    // -----------------------------------------------------------------------
    // Keyboard control.
    // -----------------------------------------------------------------------
    KeyboardInput keyboard;
    bool displayOn = true;

    auto togglePower = [&] {
        displayOn = !displayOn;
        line();
        line(QStringLiteral("[%1] %2 requesting POWER %3")
                 .arg(stamp(),
                      displayOn ? QStringLiteral("<<<") : QStringLiteral(">>>"),
                      displayOn ? QStringLiteral("ON") : QStringLiteral("OFF")));
        const bool ok = power->setPowerOn(displayOn);
        const QString readBack = power->readBackState();
        diag->setLastReadBack(readBack);
        diag->setPhase(displayOn ? QStringLiteral("DISPLAY ON")
                                 : QStringLiteral("DISPLAY OFF"));
        line(QStringLiteral("      request issued: %1")
                 .arg(ok ? QStringLiteral("ok") : QStringLiteral("FAILED")));
        line(QStringLiteral("      state read back: %1").arg(readBack));
        if (!displayOn) {
            line(QStringLiteral("      Leave it off for a minute or two — a monitor decides"));
            line(QStringLiteral("      on its own timer whether a dead signal means standby."));
        }
    };

    auto rotate = [&] {
        diag->setRotateDeg(diag->rotateDeg() + 90);
        line(QStringLiteral("[%1] rotation -> %2 deg   (orientation %3)")
                 .arg(stamp())
                 .arg(diag->rotateDeg())
                 .arg(diag->orientationMatches() ? QStringLiteral("MATCHED")
                                                 : QStringLiteral("MISMATCHED")));
    };

    auto toggleFit = [&] {
        diag->setFitToWindow(!diag->fitToWindow());
        line(QStringLiteral("[%1] fit-to-screen -> %2")
                 .arg(stamp(), diag->fitToWindow() ? QStringLiteral("on")
                                                   : QStringLiteral("off")));
    };

    auto printKeyHelp = [&] {
        line(QStringLiteral(" keys:  5 = toggle display power     r = rotate 90 deg"));
        line(QStringLiteral("        f = toggle fit-to-screen     i = reprint state"));
        line(QStringLiteral("        q = quit (restores power)"));
    };

    // A keyboard attached to the Pi comes in via QML instead of stdin.
    QObject::connect(diag, &Diagnostics::togglePowerRequested, &app, [&] { togglePower(); });
    QObject::connect(diag, &Diagnostics::rotateRequested, &app, [&] { rotate(); });
    QObject::connect(diag, &Diagnostics::toggleFitRequested, &app, [&] { toggleFit(); });

    QObject::connect(&keyboard, &KeyboardInput::keyPressed, &app, [&](char key) {
        switch (key) {
        case '5':
            togglePower();
            break;
        case 'r':
        case 'R':
            rotate();
            break;
        case 'f':
        case 'F':
            toggleFit();
            break;
        case 'i':
        case 'I':
            line(QStringLiteral("[%1] rotation %2 deg, fit %3, power %4, read-back %5")
                     .arg(stamp())
                     .arg(diag->rotateDeg())
                     .arg(diag->fitToWindow() ? QStringLiteral("on") : QStringLiteral("off"),
                          displayOn ? QStringLiteral("on") : QStringLiteral("off"),
                          diag->lastReadBack()));
            break;
        case 'q':
        case 'Q':
            line();
            line(QStringLiteral("[%1] quit requested").arg(stamp()));
            app.quit();
            break;
        default:
            break;
        }
    });

    if (keyboard.isInteractive()) {
        printKeyHelp();
        line();
    } else {
        line(QStringLiteral(" stdin is not a terminal, so keyboard control is unavailable."));
        line(QStringLiteral(" Run it from an interactive shell (e.g. over ssh) to use keys."));
        line();
    }

    // -----------------------------------------------------------------------
    CycleRunner runner(power.get(), diag, onSeconds, offSeconds, cycles, exitAfter);
    if (manual) {
        diag->setPhase(QStringLiteral("MANUAL — press 5"));
        line(QStringLiteral("[%1] manual mode: no automatic cycle. Press 5 to toggle.")
                 .arg(stamp()));
    } else {
        // Give the scene one moment to appear before starting the clock.
        QTimer::singleShot(500, [&runner] { runner.start(); });
    }

    return app.exec();
}
