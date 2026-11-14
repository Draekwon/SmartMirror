#include "GlobalFunctions.h"

#include <QFile>
#include <QGuiApplication>

#include <optional>


// Only touch I2C on the Pi.
//
// CMainController's constructor connects to /dev/i2c-1 and starts a
// measurement straight away. On the desktop that node exists too, but it's
// one of the NVIDIA card's display (DDC) buses, and sending SHT3x commands to
// whatever answers at 0x44 there is a gamble (CLAUDE.md, "Gotchas"). The
// kernel publishes the board name from the device tree; x86 has none.
bool RunningOnRaspberryPi()
{
    static std::optional<bool> bIsRaspberryPi = std::nullopt;
    if (!bIsRaspberryPi.has_value())
    {
        QFile oModel(QStringLiteral("/proc/device-tree/model"));
        bIsRaspberryPi = oModel.open(QIODevice::ReadOnly) && oModel.readAll().startsWith("Raspberry Pi");
    }
    return bIsRaspberryPi.value();
}


bool RunningOnEglfs()
{
    if (!qApp)
    {
        qCritical("RunningOnEglfs() called before QGuiApplication was created");
        return false;
    }
    static std::optional<bool> bIsEglfs = std::nullopt;
    if (!bIsEglfs.has_value())
    {
        bIsEglfs = qApp->platformName() == QLatin1String("eglfs");
    }
    return bIsEglfs.value();
}