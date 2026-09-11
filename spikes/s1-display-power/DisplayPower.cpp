#include "DisplayPower.h"

#include <QGuiApplication>
#include <QProcess>
#include <QScreen>
#include <QStandardPaths>
#include <QLoggingCategory>

// The private header. Available via the Qt6::GuiPrivate CMake target.
#include <qpa/qplatformscreen.h>

Q_LOGGING_CATEGORY(lcPower, "spike.power")

namespace {

QString powerStateName(QPlatformScreen::PowerState s)
{
    switch (s) {
    case QPlatformScreen::PowerStateOn:      return QStringLiteral("On");
    case QPlatformScreen::PowerStateStandby: return QStringLiteral("Standby");
    case QPlatformScreen::PowerStateSuspend: return QStringLiteral("Suspend");
    case QPlatformScreen::PowerStateOff:     return QStringLiteral("Off");
    }
    return QStringLiteral("?");
}

// -------------------------------------------------------------------------
// EGLFS route: Qt's private QPlatformScreen API.
// -------------------------------------------------------------------------
class QtPrivateDisplayPower : public IDisplayPower
{
public:
    bool setPowerOn(bool on) override
    {
        QPlatformScreen *ps = platformScreen();
        if (!ps) {
            qCWarning(lcPower) << "no platform screen available";
            return false;
        }

        ps->setPowerState(on ? QPlatformScreen::PowerStateOn
                             : QPlatformScreen::PowerStateOff);
        return true;
    }

    /*
     * IMPORTANT GOTCHA, and the main reason this method exists.
     *
     * QPlatformScreen::setPowerState() is a virtual with an EMPTY base
     * implementation, and powerState() returns PowerStateOn unconditionally in
     * the base class. Only some backends (eglfs_kms among them) override them.
     *
     * That means on xcb, wayland, or offscreen, setPowerOn() above returns
     * true and does absolutely nothing -- it compiles, runs, reports success,
     * and your screen stays on. Reading the state back is the cheapest way to
     * catch that: if we asked for Off and it still says On, the override isn't
     * there and this backend is a no-op on this platform.
     */
    QString readBackState() override
    {
        QPlatformScreen *ps = platformScreen();
        if (!ps)
            return QStringLiteral("no platform screen");
        return powerStateName(ps->powerState());
    }

    QString name() const override { return QStringLiteral("qt-private (QPlatformScreen)"); }

    QString detail() const override
    {
        const QString platform = QGuiApplication::platformName();
        QString d = QStringLiteral("platform=%1").arg(platform);
        if (platform != QLatin1String("eglfs"))
            d += QStringLiteral("  [WARNING: DPMS is only implemented by eglfs_kms; "
                                "expect this backend to silently do nothing here]");
        return d;
    }

private:
    static QPlatformScreen *platformScreen()
    {
        QScreen *screen = QGuiApplication::primaryScreen();
        return screen ? screen->handle() : nullptr;
    }
};

// -------------------------------------------------------------------------
// Wayland route: ask the compositor via wlopm.
// -------------------------------------------------------------------------
class WlopmDisplayPower : public IDisplayPower
{
public:
    explicit WlopmDisplayPower(QString exe, QString output)
        : m_exe(std::move(exe)), m_output(std::move(output)) {}

    bool setPowerOn(bool on) override
    {
        // wlopm --on <output> / --off <output>
        const QStringList args{ on ? QStringLiteral("--on") : QStringLiteral("--off"),
                                m_output };

        QProcess p;
        p.start(m_exe, args);
        if (!p.waitForStarted(2000)) {
            qCWarning(lcPower) << "could not start" << m_exe;
            return false;
        }
        if (!p.waitForFinished(5000)) {
            qCWarning(lcPower) << m_exe << "did not finish; killing";
            p.kill();
            return false;
        }
        if (p.exitCode() != 0) {
            qCWarning(lcPower) << m_exe << "failed, exit" << p.exitCode()
                               << "stderr:" << p.readAllStandardError().trimmed();
            return false;
        }
        return true;
    }

    QString readBackState() override
    {
        // `wlopm` with no arguments prints "<output> on|off" per output.
        QProcess p;
        p.start(m_exe, {});
        if (!p.waitForFinished(3000))
            return QStringLiteral("query timed out");

        const QString out = QString::fromUtf8(p.readAllStandardOutput());
        for (const QString &line : out.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
            if (line.contains(m_output))
                return line.trimmed();
        }
        return QStringLiteral("output %1 not listed").arg(m_output);
    }

    QString name() const override { return QStringLiteral("wlopm (wlr-output-power-management)"); }
    QString detail() const override
    {
        return QStringLiteral("exe=%1  output=%2").arg(m_exe, m_output);
    }

private:
    QString m_exe;
    QString m_output;
};

// -------------------------------------------------------------------------
// Overlay route: simulate blanking by painting the scene black.
//
// For GNOME and KDE this is the *only* option: Wayland gives ordinary clients
// no way to power down an output, and the wlroots power-management protocol
// that wlopm speaks is not implemented by Mutter or KWin. So on a desktop we
// can exercise the cycle logic and (later) the wake animation, but the real
// hardware question can only be answered on the Pi.
//
// This is not purely a test crutch: CLAUDE.md concluded DDC/CI brightness
// control is a dead end on this monitor class, so the shipping app has to dim
// with a black overlay regardless. This rehearses that mechanism.
// -------------------------------------------------------------------------
class OverlayDisplayPower : public IDisplayPower
{
public:
    OverlayDisplayPower(std::function<void(bool)> setOff, QString why)
        : m_setOff(std::move(setOff)), m_why(std::move(why)) {}

    bool setPowerOn(bool on) override
    {
        m_off = !on;
        if (m_setOff)
            m_setOff(m_off);
        return true;
    }

    QString readBackState() override
    {
        return m_off ? QStringLiteral("Off (simulated — backlight still on)")
                     : QStringLiteral("On (simulated)");
    }

    QString name() const override { return QStringLiteral("overlay (simulated blank)"); }
    QString detail() const override { return m_why; }

private:
    std::function<void(bool)> m_setOff;
    QString m_why;
    bool m_off = false;
};

// -------------------------------------------------------------------------
// Null route: does nothing at all, and says so.
// -------------------------------------------------------------------------
class NullDisplayPower : public IDisplayPower
{
public:
    explicit NullDisplayPower(QString why) : m_why(std::move(why)) {}

    bool setPowerOn(bool on) override
    {
        qCInfo(lcPower).noquote()
            << QStringLiteral("[null backend] would turn display %1")
                   .arg(on ? QStringLiteral("ON") : QStringLiteral("OFF"));
        return true;
    }

    QString name() const override { return QStringLiteral("null (no-op)"); }
    QString detail() const override { return m_why; }

private:
    QString m_why;
};

// Best-effort identification of the desktop, purely for the diagnostic text.
QString desktopHint()
{
    const QString xdg = QString::fromLocal8Bit(qgetenv("XDG_CURRENT_DESKTOP"));
    return xdg.isEmpty() ? QStringLiteral("unknown") : xdg;
}

// Does this session look like a wlroots compositor, i.e. one that might
// actually implement wlr-output-power-management-unstable-v1?
bool looksLikeWlroots()
{
    const QString xdg = desktopHint().toLower();
    // GNOME (Mutter) and KDE (KWin) definitively do not implement it.
    if (xdg.contains(QLatin1String("gnome")) || xdg.contains(QLatin1String("kde"))
        || xdg.contains(QLatin1String("plasma"))) {
        return false;
    }
    return true; // labwc, cage, sway, wayfire, ... -- let wlopm decide
}

} // namespace

std::unique_ptr<IDisplayPower> createDisplayPower(
    DisplayPowerBackend requested,
    std::function<void(bool)> onSimulatedOff)
{
    const QString platform = QGuiApplication::platformName();

    auto makeOverlay = [&](const QString &why) -> std::unique_ptr<IDisplayPower> {
        return std::make_unique<OverlayDisplayPower>(onSimulatedOff, why);
    };

    auto makeWlopm = [&](bool fallBackToOverlay) -> std::unique_ptr<IDisplayPower> {
        const QString exe = QStandardPaths::findExecutable(QStringLiteral("wlopm"));
        if (exe.isEmpty()) {
            const QString why =
                QStringLiteral("wlopm not found in PATH (Debian/Pi OS: sudo apt install wlopm)");
            if (fallBackToOverlay)
                return makeOverlay(why + QStringLiteral(" — falling back to simulated blank"));
            return std::make_unique<NullDisplayPower>(why);
        }
        // Under Wayland, QScreen::name() is the compositor's output name,
        // which is exactly what wlopm expects (e.g. "HDMI-A-1").
        QScreen *screen = QGuiApplication::primaryScreen();
        const QString output = screen ? screen->name() : QString();
        if (output.isEmpty()) {
            return std::make_unique<NullDisplayPower>(
                QStringLiteral("could not determine output name from QScreen::name()"));
        }
        return std::make_unique<WlopmDisplayPower>(exe, output);
    };

    switch (requested) {
    case DisplayPowerBackend::QtPrivate:
        return std::make_unique<QtPrivateDisplayPower>();
    case DisplayPowerBackend::Wlopm:
        return makeWlopm(/*fallBackToOverlay=*/false);
    case DisplayPowerBackend::Overlay:
        return makeOverlay(QStringLiteral("forced with --backend overlay"));
    case DisplayPowerBackend::Null:
        return std::make_unique<NullDisplayPower>(QStringLiteral("forced with --backend null"));
    case DisplayPowerBackend::Auto:
        break;
    }

    // ---- auto selection -------------------------------------------------

    if (platform == QLatin1String("eglfs"))
        return std::make_unique<QtPrivateDisplayPower>();

    if (platform == QLatin1String("wayland")) {
        if (!looksLikeWlroots()) {
            return makeOverlay(QStringLiteral(
                "desktop is %1, whose compositor does not implement "
                "wlr-output-power-management-unstable-v1 (that is a wlroots protocol). "
                "Wayland gives ordinary clients no way to power down an output, so REAL "
                "blanking is impossible here — test it on the Pi. Simulating instead.")
                .arg(desktopHint()));
        }
        return makeWlopm(/*fallBackToOverlay=*/true);
    }

    return makeOverlay(QStringLiteral(
        "platform '%1' has no client-accessible blanking route; simulating instead")
        .arg(platform));
}
