#pragma once

#include <QString>
#include <functional>
#include <memory>

/*
 * Display power control.
 *
 * WHY THIS NEEDS AN ABSTRACTION AT ALL
 *
 * Blanking a display on Linux means asking whoever owns the DRM/KMS output to
 * change its power state. "Whoever owns it" is the whole story, and it differs
 * per graphics platform:
 *
 *   EGLFS    The Qt app *is* DRM master -- it renders straight to KMS with no
 *            compositor. Because DRM allows only one master, no external tool
 *            (modetest, wlopm, xset) can touch the output while we run. We must
 *            do it ourselves, and Qt exposes DPMS only through the *private*
 *            QPlatformScreen API. This is why `vcgencmd display_power` returns
 *            -1 under KMS: the firmware isn't driving the display any more.
 *
 *   Wayland  The compositor is DRM master; we're just a client. A client cannot
 *            blank an output on its own -- and shouldn't be able to. We ask the
 *            compositor over the wlr-output-power-management-unstable-v1
 *            protocol, for which `wlopm` is the CLI front end. labwc implements
 *            this protocol.
 *
 * So the same feature is a private-API call in one world and a subprocess in
 * the other. See PLAN.md 3a.
 */
class IDisplayPower
{
public:
    virtual ~IDisplayPower() = default;

    /*
     * Request a power state change.
     *
     * Returns false only if the request could not be *issued*. A true return
     * does NOT mean the panel went dark -- see verifiedOff(). For this monitor
     * the only authority is your eyes, behind the mirror film: a black but
     * still-backlit LCD glows grey through 30% transmission film and is a
     * FAILURE, even though every call here will have returned true.
     */
    virtual bool setPowerOn(bool on) = 0;

    /*
     * Whether the backend can independently confirm the state took effect.
     * The EGLFS backend can read the state back; the wlopm backend can query
     * the compositor. Neither proves the backlight is off, only that the
     * software stack believes it is.
     */
    virtual QString readBackState() { return QStringLiteral("unsupported"); }

    virtual QString name() const = 0;
    virtual QString detail() const = 0;
};

/*
 * Backend selection. "auto" picks from QGuiApplication::platformName().
 * Force a specific one to test a route deliberately -- e.g. running the "qt"
 * backend under Wayland to watch it silently do nothing, which is itself a
 * useful demonstration.
 *
 * IMPORTANT: real blanking is only possible on the device.
 *
 *   eglfs              -> QtPrivate works (we are DRM master)
 *   wlroots compositor -> Wlopm works (labwc, cage, sway)
 *   GNOME / KDE        -> NOTHING WORKS. wlr-output-power-management is a
 *                         wlroots protocol; Mutter and KWin don't implement it,
 *                         and Wayland deliberately gives ordinary clients no
 *                         way to power down a monitor. Use Overlay instead.
 *
 * Overlay fakes it by painting the scene black, so the cycle logic, timings and
 * (later) the wake animation can all be exercised on a desktop. It does not
 * test the hardware -- that is what the Pi is for.
 */
enum class DisplayPowerBackend { Auto, QtPrivate, Wlopm, Overlay, Null };

/*
 * onSimulatedOff is invoked by the Overlay backend only, and is what makes the
 * QML scene go black. Pass a no-op if you don't care.
 */
std::unique_ptr<IDisplayPower> createDisplayPower(
    DisplayPowerBackend requested,
    std::function<void(bool)> onSimulatedOff);
