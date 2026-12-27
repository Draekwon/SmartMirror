#include "GlobalFunctions.h"
#include "MainController.h"
#include "UiController.h"

#include <QCommandLineParser>
#include <QFile>
#include <QGuiApplication>
#include <QTimer>


int main(int argc, char* argv[])
{
    QGuiApplication oApp(argc, argv);
    oApp.setApplicationName(QStringLiteral("SmartMirror"));
    oApp.setApplicationVersion(QStringLiteral(SMARTMIRROR_VERSION));

    QCommandLineParser oParser;
    oParser.setApplicationDescription(QStringLiteral("SmartMirror"));
    oParser.addHelpOption();
    oParser.addVersionOption();

    const QCommandLineOption oRotateOption(QStringLiteral("rotate"),
        QStringLiteral("Rotate the portrait canvas: auto, 0, 90, 180, 270. 'auto' is 270 "
                       "on eglfs (right for the S2 test monitor) and 0 elsewhere."),
        QStringLiteral("deg"), QStringLiteral("auto"));
    const QCommandLineOption oWindowOption(QStringLiteral("window"),
        QStringLiteral("Initial window size on a desktop, e.g. 1080x1920. "
                       "Default: half size. Ignored on eglfs."),
        QStringLiteral("WxH"));
    const QCommandLineOption oScreenshotOption(QStringLiteral("screenshot"),
        QStringLiteral("Save a frame to <file> two seconds after start, then quit."),
        QStringLiteral("file"));
    oParser.addOptions({ oRotateOption, oWindowOption, oScreenshotOption });
    oParser.process(oApp);

    const bool bOnEglfs = RunningOnEglfs();

    CUiController::SOptions oUiOptions;

    const QString sRotate = oParser.value(oRotateOption);
    oUiOptions.nRotationDeg = sRotate.compare(QLatin1String("auto"), Qt::CaseInsensitive) == 0
                                  ? (bOnEglfs ? 270 : 0)
                                  : sRotate.toInt();

    if (oParser.isSet(oWindowOption))
    {
        const QStringList aParts = oParser.value(oWindowOption).split(QLatin1Char('x'));
        if (aParts.size() == 2)
        {
            oUiOptions.oWindowSize = QSize(aParts.at(0).toInt(), aParts.at(1).toInt());
        }
        if (!oUiOptions.oWindowSize.isValid() || oUiOptions.oWindowSize.isEmpty())
        {
            qCritical("--window expects WxH, e.g. 1080x1920");
            return 1;
        }
    }

    CMainController oMainController(oUiOptions, &oApp);

    if (oParser.isSet(oScreenshotOption))
    {
        // Two seconds: long enough for the staggered wake reveal to finish.
        const QString sScreenshotPath = oParser.value(oScreenshotOption);
        QTimer::singleShot(2000, &oApp, [&oApp, &oMainController, sScreenshotPath]() {
            const bool bSaved = oMainController.TakeScreenshot(sScreenshotPath);
            if (!bSaved)
            {
                qCritical("Could not save the screenshot to %s", qPrintable(sScreenshotPath));
            }
            oApp.exit(bSaved ? 0 : 1);
        });
    }

    return oApp.exec();
}
