#include "ClimateReadout.h"
#include "TempController.h"

#include <QCommandLineParser>
#include <QDateTime>
#include <QFile>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QScreen>
#include <QTextStream>
#include <QTimer>

#include <memory>

// ---------------------------------------------------------------------------
// Output helper, same as S1: everything goes to stdout in one stream so it
// reads cleanly over SSH; Qt's own warnings still go to stderr.
// ---------------------------------------------------------------------------
static void line(const QString &s = QString())
{
    QTextStream out(stdout);
    out << s << Qt::endl;
}

static QString stamp()
{
    return QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"));
}

// ---------------------------------------------------------------------------
// Only touch I2C on the Pi.
//
// CClimateController hardcodes /dev/i2c-1, and on a desktop that node exists too
// but is some other bus entirely -- on an NVIDIA machine it is one of the
// card's display (DDC) buses. Sending SHT31 commands to whatever answers at
// 0x44 on an unknown bus is a gamble, so off the Pi the sensor is never
// constructed and the screen says why.
//
// The kernel publishes the board name from the device tree; on a Pi it reads
// e.g. "Raspberry Pi 4 Model B Rev 1.5". x86 desktops have no device tree.
// ---------------------------------------------------------------------------
static bool runningOnRaspberryPi()
{
    QFile model(QStringLiteral("/proc/device-tree/model"));
    return model.open(QIODevice::ReadOnly) && model.readAll().startsWith("Raspberry Pi");
}

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("s3-climate-sensor"));
    app.setApplicationVersion(QStringLiteral("1.0"));

    QCommandLineParser parser;
    parser.setApplicationDescription(
        "SmartMirror spike S3 — reads the Grove SHT31 through "
        "ClimateSensorLib and shows temperature and humidity on screen.");
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption intervalOpt({"i", "interval"},
        "Seconds between measurements.", "s", "5");
    QCommandLineOption rotateOpt({"r", "rotate"},
        "Rotate the portrait canvas: auto, 0, 90, 180, 270. 'auto' is 270 on "
        "eglfs (what S2 found right for the test monitor) and 0 elsewhere, "
        "where the window is already portrait.", "deg", "auto");

    parser.addOptions({intervalOpt, rotateOpt});
    parser.process(app);

    const int intervalSeconds = qMax(1, parser.value(intervalOpt).toInt());
    const bool onDevice = (app.platformName() == QLatin1String("eglfs"));

    const QString rotStr = parser.value(rotateOpt);
    const int rotationDeg = rotStr.compare(QLatin1String("auto"), Qt::CaseInsensitive) == 0
                                ? (onDevice ? 270 : 0)
                                : rotStr.toInt();

    const bool onPi = runningOnRaspberryPi();

    QScreen *screen = app.primaryScreen();
    const QRect geo = screen ? screen->geometry() : QRect();

    line(QStringLiteral("================================================================"));
    line(QStringLiteral(" SmartMirror spike S3 — climate sensor"));
    line(QStringLiteral("================================================================"));
    line(QStringLiteral(" Qt runtime      : %1").arg(QLatin1String(qVersion())));
    line(QStringLiteral(" QPA platform    : %1").arg(app.platformName()));
    line(QStringLiteral(" Screen geometry : %1 x %2").arg(geo.width()).arg(geo.height()));
    line(QStringLiteral(" Canvas rotation : %1 deg").arg(rotationDeg));
    line(QStringLiteral(" Sensor          : %1")
             .arg(onPi ? QStringLiteral("SHT31 on /dev/i2c-1 @ 0x44 (fixed in the library)")
                       : QStringLiteral("DISABLED, not a Raspberry Pi")));
    line(QStringLiteral(" Interval        : %1 s").arg(intervalSeconds));
    line(QStringLiteral("================================================================"));
    line();

    // -----------------------------------------------------------------------
    // Wiring.
    //
    // The library owns the I2C protocol (command, 20 ms conversion wait, CRC);
    // the cadence is the caller's job, so the interval timer lives here. Both
    // run on this thread: the blocking write()/read() move a handful of bytes
    // at the Pi's default 100 kHz, about a millisecond, so a worker thread
    // would buy nothing.
    // -----------------------------------------------------------------------
    ClimateReadout readout(intervalSeconds);

    std::unique_ptr<CClimateController> sensor;
    QTimer poll;

    if (onPi) {
        sensor = std::make_unique<CClimateController>();

        QObject::connect(sensor.get(), &CClimateController::NewMeasurement,
                         &readout, &ClimateReadout::setReading);
        QObject::connect(sensor.get(), &CClimateController::ErrorOccurred,
                         &readout, &ClimateReadout::setError);

        // Connected after the readout on purpose: slots run in connection
        // order, so readingCount()/errorCount() already include the event
        // being logged.
        QObject::connect(sensor.get(), &CClimateController::NewMeasurement,
                         [&readout](double temperature, double humidity) {
            line(QStringLiteral("[%1] #%2   %3 °C   %4 %RH")
                     .arg(stamp())
                     .arg(readout.readingCount(), 4)
                     .arg(temperature, 6, 'f', 2)
                     .arg(humidity, 6, 'f', 2));
        });
        QObject::connect(sensor.get(), &CClimateController::ErrorOccurred,
                         [&readout](const QString &message) {
            line(QStringLiteral("[%1] ERROR %2: %3")
                     .arg(stamp(), QString::number(readout.errorCount()), message));
        });

        poll.setInterval(intervalSeconds * 1000);
        QObject::connect(&poll, &QTimer::timeout,
                         sensor.get(), &CClimateController::StartSingleMeasurement);
    } else {
        const QString why = QStringLiteral(
            "Not a Raspberry Pi: /dev/i2c-1 is a different bus here, so the "
            "sensor is left alone. Layout check only.");
        line(QStringLiteral("[%1] %2").arg(stamp(), why));
        readout.setError(why);
    }

    // -----------------------------------------------------------------------
    QQmlApplicationEngine engine;

    // Required properties rather than a context property or a registered
    // singleton instance: the QML declares exactly what it needs, typed, and
    // fails to load if main.cpp forgets to provide it.
    engine.setInitialProperties({
        { QStringLiteral("readout"), QVariant::fromValue(&readout) },
        { QStringLiteral("rotationDeg"), rotationDeg },
    });
    engine.loadFromModule("SpikeClimate", "Main");
    if (engine.rootObjects().isEmpty()) {
        line(QStringLiteral("FATAL: QML failed to load."));
        return 1;
    }

    // First reading straight away, rather than placeholders for a whole
    // interval. Any error it raises lands in the readout because the
    // connections above already exist.
    if (sensor) {
        sensor->StartSingleMeasurement();
        poll.start();
    }

    return app.exec();
}
