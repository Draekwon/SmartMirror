#include "GlobalFunctions.h"

#include <QFile>
#include <QGuiApplication>


// Only touch I2C on the Pi.
//
// CMainController's constructor connects to /dev/i2c-1 and starts a
// measurement straight away. On the desktop that node exists too, but it's
// one of the NVIDIA card's display (DDC) buses, and sending SHT3x commands to
// whatever answers at 0x44 there is a gamble (CLAUDE.md, "Gotchas"). The
// kernel publishes the board name from the device tree; x86 has none.
bool RunningOnRaspberryPi()
{
    QFile oModel(QStringLiteral("/proc/device-tree/model"));
    return oModel.open(QIODevice::ReadOnly) && oModel.readAll().startsWith("Raspberry Pi");
}


bool RunningOnEglfs()
{
    return qApp->platformName() == QLatin1String("eglfs");
}