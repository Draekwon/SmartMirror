#include "Diagnostics.h"

namespace {
Diagnostics *g_instance = nullptr;
}

Diagnostics::Diagnostics(QObject *parent) : QObject(parent)
{
    if (!g_instance)
        g_instance = this;
}

Diagnostics *Diagnostics::instance()
{
    if (!g_instance)
        g_instance = new Diagnostics;
    return g_instance;
}

/*
 * QML_SINGLETON with a create() function lets us hand QML the *same* instance
 * that main.cpp already populated, instead of QML constructing a second, empty
 * one. QJSEngine::setObjectOwnership keeps the engine from deleting it.
 */
Diagnostics *Diagnostics::create(QQmlEngine *, QJSEngine *)
{
    Diagnostics *d = instance();
    QJSEngine::setObjectOwnership(d, QJSEngine::CppOwnership);
    return d;
}

void Diagnostics::setPlatformInfo(const QString &platformName, const QString &screenName,
                                  const QString &screenGeometry, const QString &physicalSize,
                                  qreal dpr, bool screenIsPortrait)
{
    m_platformName = platformName;
    m_screenName = screenName;
    m_screenGeometry = screenGeometry;
    m_physicalSize = physicalSize;
    m_devicePixelRatio = dpr;
    m_screenIsPortrait = screenIsPortrait;
}

void Diagnostics::setEglfsRotationEnv(const QString &v) { m_eglfsRotationEnv = v; }

void Diagnostics::setCanvas(int w, int h, int rotateDeg, bool fitToWindow)
{
    m_canvasWidth = w;
    m_canvasHeight = h;
    m_rotateDeg = rotateDeg;
    m_fitToWindow = fitToWindow;
}

void Diagnostics::setWindowSize(int w, int h)
{
    m_windowWidth = w;
    m_windowHeight = h;
}

void Diagnostics::setBackend(const QString &name, const QString &detail)
{
    m_backendName = name;
    m_backendDetail = detail;
}

void Diagnostics::setPhase(const QString &phase)
{
    if (m_phase == phase)
        return;
    m_phase = phase;
    Q_EMIT stateChanged();
}

void Diagnostics::setSecondsLeft(int s)
{
    if (m_secondsLeft == s)
        return;
    m_secondsLeft = s;
    Q_EMIT stateChanged();
}

void Diagnostics::setCycle(int index, int count)
{
    m_cycleIndex = index;
    m_cycleCount = count;
    Q_EMIT stateChanged();
}

void Diagnostics::setLastReadBack(const QString &s)
{
    if (m_lastReadBack == s)
        return;
    m_lastReadBack = s;
    Q_EMIT stateChanged();
}

void Diagnostics::setSimulatedOff(bool off)
{
    if (m_simulatedOff == off)
        return;
    m_simulatedOff = off;
    Q_EMIT stateChanged();
}
