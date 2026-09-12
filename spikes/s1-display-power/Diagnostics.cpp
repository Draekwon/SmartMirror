#include "Diagnostics.h"

void Diagnostics::setPlatformInfo(const QString &platformName, const QString &screenName,
                                  const QString &screenGeometry, const QString &physicalSize,
                                  qreal dpr, bool screenIsLandscape)
{
    m_platformName = platformName;
    m_screenName = screenName;
    m_screenGeometry = screenGeometry;
    m_physicalSize = physicalSize;
    m_devicePixelRatio = dpr;
    m_screenIsLandscape = screenIsLandscape;
}

void Diagnostics::setEglfsRotationEnv(const QString &v)
{
    m_eglfsRotationEnv = v;
}

void Diagnostics::setCanvas(int w, int h, int rotateDeg, bool fitToWindow)
{
    m_canvasWidth = w;
    m_canvasHeight = h;
    m_rotateDeg = rotateDeg;
    m_fitToWindow = fitToWindow;
    m_canvasIsPortrait = h > w;
    Q_EMIT viewChanged();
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

void Diagnostics::setRotateDeg(int deg)
{
    const int d = ((deg % 360) + 360) % 360; // normalise to 0/90/180/270
    if (m_rotateDeg == d)
        return;
    m_rotateDeg = d;
    Q_EMIT viewChanged();
}

void Diagnostics::setFitToWindow(bool fit)
{
    if (m_fitToWindow == fit)
        return;
    m_fitToWindow = fit;
    Q_EMIT viewChanged();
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
