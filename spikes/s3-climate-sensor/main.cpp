#include "ClimateReadout.h"
#include "ClimateController.h"

#include <QCommandLineParser>
#include <QDateTime>
#include <QFile>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QScreen>
#include <QTextStream>
#include <QTimer>

#include <memory>
#include <optional>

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
// The bus defaults to /dev/i2c-1, and on a desktop that node exists too but is
// some other bus entirely -- on an NVIDIA machine it is one of the card's
// display (DDC) buses. Sending SHT3x commands to whatever answers at 0x44 on
// an unknown bus is a gamble, so off the Pi the sensor is never constructed,
// whatever --bus says, and the screen says why.
//
// The kernel publishes the board name from the device tree; on a Pi it reads
// e.g. "Raspberry Pi 4 Model B Rev 1.5". x86 desktops have no device tree.
// ---------------------------------------------------------------------------
static bool runningOnRaspberryPi()
{
    QFile model(QStringLiteral("/proc/device-tree/model"));
    return model.open(QIODevice::ReadOnly) && model.readAll().startsWith("Raspberry Pi");
}

// Accepts 0x44 / 0x45 (or 68 / 69): base 0 lets toUInt read the 0x prefix.
// Anything else is rejected rather than cast, since the enum only has the two
// values the ADDR pin can produce.
static std::optional<CClimateController::ESensorAddress> parseAddress(const QString &text)
{
    bool ok = false;
    switch (text.toUInt(&ok, 0)) {
    case 0x44: return CClimateController::ESensorAddress::eAddressPinLow;
    case 0x45: return CClimateController::ESensorAddress::eAddressPinHigh;
    default:   return std::nullopt;
    }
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
    QCommandLineOption busOpt({"b", "bus"},
        "I2C bus device node.", "path", "/dev/i2c-1");
    QCommandLineOption addressOpt({"a", "address"},
        "SHT3x address: 0x44 (ADDR pin low, the Grove board) or 0x45 (ADDR pin high).",
        "addr", "0x44");

    parser.addOptions({intervalOpt, rotateOpt, busOpt, addressOpt});
    parser.process(app);

    const QString busPath = parser.value(busOpt);
    const auto address = parseAddress(parser.value(addressOpt));
    if (!address) {
        line(QStringLiteral("FATAL: --address must be 0x44 or 0x45, got '%1'.")
                 .arg(parser.value(addressOpt)));
        return 1;
    }
    const QString addressText = QStringLiteral("0x%1")
        .arg(static_cast<quint8>(*address), 2, 16, QLatin1Char('0'));
    const QString sensorText = QStringLiteral("SHT3x  ·  %1  ·  %2").arg(busPath, addressText);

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
             .arg(onPi ? QStringLiteral("SHT3x on %1 @ %2").arg(busPath, addressText)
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

        // After the connects, so a failure here reaches the screen and the log.
        // The bus isn't touched yet -- only the first measurement does that --
        // so this catches a missing node, permissions and EBUSY, not wiring.
        if (sensor->ConnectToSensor(busPath, *address)) {
            poll.setInterval(intervalSeconds * 1000);
            QObject::connect(&poll, &QTimer::timeout,
                             sensor.get(), &CClimateController::StartSingleMeasurement);
        } else {
            // Polling a closed sensor would only repeat "not connected" every
            // interval and bury the real cause, so leave that one error up.
            line(QStringLiteral("[%1] Not polling; fix the error above and restart.").arg(stamp()));
            sensor.reset();
        }
    } else {
        const QString why = QStringLiteral(
            "Not a Raspberry Pi: the I2C buses here are something else, so the "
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
        { QStringLiteral("sensorText"), sensorText },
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
