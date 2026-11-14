#include "MainController.h"
#include "UiController.h"

#include <QCommandLineParser>
#include <QFile>
#include <QGuiApplication>
#include <QTimer>

#include <memory>

// ---------------------------------------------------------------------------
// STAND-IN until the app wiring of TODO item 2 exists.
//
// It only does what is needed to see the UI: a few command-line options, the
// Pi guard for the climate sensor, and the UI running on PreviewData.qml.
// CMainController and CUiController don't know each other yet -- the link
// between them is MirrorState. Once that exists, CMainController should own
// the CUiController and construct it only when `consumers.ui` is true in the
// config (PLAN.md §4).
// ---------------------------------------------------------------------------

// Only touch I2C on the Pi.
//
// CMainController's constructor connects to /dev/i2c-1 and starts a
// measurement straight away. On the desktop that node exists too, but it's
// one of the NVIDIA card's display (DDC) buses, and sending SHT3x commands to
// whatever answers at 0x44 there is a gamble (CLAUDE.md, "Gotchas"). The
// kernel publishes the board name from the device tree; x86 has none.
static bool RunningOnRaspberryPi()
{
    QFile oModel(QStringLiteral("/proc/device-tree/model"));
    return oModel.open(QIODevice::ReadOnly) && oModel.readAll().startsWith("Raspberry Pi");
}

int main(int argc, char* argv[])
{
    QGuiApplication oApp(argc, argv);
    oApp.setApplicationName(QStringLiteral("smartmirror"));

    QCommandLineParser oParser;
    oParser.setApplicationDescription(QStringLiteral("SmartMirror"));
    oParser.addHelpOption();

    const QCommandLineOption oRotateOption(QStringLiteral("rotate"),
        QStringLiteral("Rotate the portrait canvas: auto, 0, 90, 180, 270. 'auto' is 270 "
                       "on eglfs (right for the S2 test monitor) and 0 elsewhere."),
        QStringLiteral("deg"), QStringLiteral("auto"));
    const QCommandLineOption oWindowOption(QStringLiteral("window"),
        QStringLiteral("Initial window size on a desktop, e.g. 1080x1920. "
                       "Default: half size. Ignored on eglfs."),
        QStringLiteral("WxH"));
    const QCommandLineOption oScenarioOption(QStringLiteral("scenario"),
        QStringLiteral("Preview data to start with: work or home (home is the degraded "
                       "one: stale transit, warm SoC, two pages of warnings)."),
        QStringLiteral("name"), QStringLiteral("work"));
    const QCommandLineOption oScreenshotOption(QStringLiteral("screenshot"),
        QStringLiteral("Save a frame to <file> two seconds after start, then quit."),
        QStringLiteral("file"));
    oParser.addOptions({ oRotateOption, oWindowOption, oScenarioOption, oScreenshotOption });
    oParser.process(oApp);

    const bool bOnEglfs = (oApp.platformName() == QLatin1String("eglfs"));

    CUiController::SOptions oUiOptions;

    const QString sRotate = oParser.value(oRotateOption);
    oUiOptions.nRotationDeg = sRotate.compare(QLatin1String("auto"), Qt::CaseInsensitive) == 0
                                  ? (bOnEglfs ? 270 : 0)
                                  : sRotate.toInt();

    if (oParser.isSet(oWindowOption))
    {
        const QStringList lParts = oParser.value(oWindowOption).split(QLatin1Char('x'));
        if (lParts.size() == 2)
        {
            oUiOptions.oWindowSize = QSize(lParts.at(0).toInt(), lParts.at(1).toInt());
        }
        if (!oUiOptions.oWindowSize.isValid() || oUiOptions.oWindowSize.isEmpty())
        {
            qCritical("--window expects WxH, e.g. 1080x1920");
            return 1;
        }
    }

    oUiOptions.sPreviewScenario = oParser.value(oScenarioOption);

    std::unique_ptr<CMainController> pMainController;
    if (RunningOnRaspberryPi())
    {
        pMainController = std::make_unique<CMainController>();
    }
    else
    {
        qInfo("Not a Raspberry Pi: the climate sensor is left alone, /dev/i2c-1 is "
              "a different bus here.");
    }

    CUiController oUi;
    if (!oUi.Start(oUiOptions))
    {
        qCritical("The QML scene failed to load, see the errors above.");
        return 1;
    }

    if (oParser.isSet(oScreenshotOption))
    {
        // Two seconds: long enough for the staggered wake reveal to finish.
        const QString sScreenshotPath = oParser.value(oScreenshotOption);
        QTimer::singleShot(2000, &oApp, [&oApp, &oUi, sScreenshotPath]() {
            const bool bSaved = oUi.SaveScreenshot(sScreenshotPath);
            if (!bSaved)
            {
                qCritical("Could not save the screenshot to %s", qPrintable(sScreenshotPath));
            }
            oApp.exit(bSaved ? 0 : 1);
        });
    }

    return oApp.exec();
}
