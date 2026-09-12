#pragma once

#include <QObject>
#include <QString>

/*
 * Everything the QML side displays, plus the evidence for spike S2.
 *
 * This is a plain QObject with no QML macros. main() creates exactly one and
 * hands it to the engine with qmlRegisterSingletonInstance(), which is the
 * documented way to expose an object C++ already owns.
 *
 * It deliberately does NOT use QML_SINGLETON + a static create(): when the
 * class is publicly default-constructible the engine builds its own instance
 * instead of calling the factory, so C++ and QML end up looking at two
 * different objects and every value QML reads is a default. That bug is what
 * made rotation appear not to work.
 */
class Diagnostics : public QObject
{
    Q_OBJECT

    // --- fixed at startup --------------------------------------------------
    Q_PROPERTY(QString platformName     MEMBER m_platformName     CONSTANT)
    Q_PROPERTY(QString screenName       MEMBER m_screenName       CONSTANT)
    Q_PROPERTY(QString screenGeometry   MEMBER m_screenGeometry   CONSTANT)
    Q_PROPERTY(QString physicalSize     MEMBER m_physicalSize     CONSTANT)
    Q_PROPERTY(qreal   devicePixelRatio MEMBER m_devicePixelRatio CONSTANT)
    Q_PROPERTY(QString eglfsRotationEnv MEMBER m_eglfsRotationEnv CONSTANT)
    Q_PROPERTY(QString backendName      MEMBER m_backendName      CONSTANT)
    Q_PROPERTY(QString backendDetail    MEMBER m_backendDetail    CONSTANT)

    Q_PROPERTY(int  canvasWidth      MEMBER m_canvasWidth      CONSTANT)
    Q_PROPERTY(int  canvasHeight     MEMBER m_canvasHeight     CONSTANT)
    Q_PROPERTY(int  windowWidth      MEMBER m_windowWidth      CONSTANT)
    Q_PROPERTY(int  windowHeight     MEMBER m_windowHeight     CONSTANT)
    Q_PROPERTY(bool canvasIsPortrait  MEMBER m_canvasIsPortrait  CONSTANT)
    Q_PROPERTY(bool screenIsLandscape MEMBER m_screenIsLandscape CONSTANT)

    // --- view, changeable from the keyboard --------------------------------
    Q_PROPERTY(int  rotateDeg          READ rotateDeg          NOTIFY viewChanged)
    Q_PROPERTY(bool fitToWindow        READ fitToWindow        NOTIFY viewChanged)
    Q_PROPERTY(bool orientationMatches READ orientationMatches NOTIFY viewChanged)

    // --- live run state ----------------------------------------------------
    Q_PROPERTY(QString phase        READ phase        NOTIFY stateChanged)
    Q_PROPERTY(int     secondsLeft  READ secondsLeft  NOTIFY stateChanged)
    Q_PROPERTY(int     cycleIndex   READ cycleIndex   NOTIFY stateChanged)
    Q_PROPERTY(int     cycleCount   READ cycleCount   NOTIFY stateChanged)
    Q_PROPERTY(QString lastReadBack READ lastReadBack NOTIFY stateChanged)
    Q_PROPERTY(bool    simulatedOff READ simulatedOff NOTIFY stateChanged)

public:
    explicit Diagnostics(QObject *parent = nullptr) : QObject(parent) {}

    void setPlatformInfo(const QString &platformName, const QString &screenName,
                         const QString &screenGeometry, const QString &physicalSize,
                         qreal dpr, bool screenIsLandscape);
    void setEglfsRotationEnv(const QString &v);
    void setCanvas(int w, int h, int rotateDeg, bool fitToWindow);
    void setWindowSize(int w, int h);
    void setBackend(const QString &name, const QString &detail);

    int rotateDeg() const { return m_rotateDeg; }
    bool fitToWindow() const { return m_fitToWindow; }

    /*
     * True when the canvas, after rotation, is the same way round as the
     * screen. This is the orientation test rather than a "does it fit" test,
     * because on a screen larger than the canvas (a 4K monitor) a 1080x1920
     * canvas fits in BOTH orientations and fit proves nothing.
     */
    bool orientationMatches() const
    {
        const bool quarterTurn = (m_rotateDeg % 180) != 0;
        const bool effectivelyPortrait = quarterTurn ? !m_canvasIsPortrait : m_canvasIsPortrait;
        return effectivelyPortrait != m_screenIsLandscape;
    }

    QString phase() const { return m_phase; }
    int secondsLeft() const { return m_secondsLeft; }
    int cycleIndex() const { return m_cycleIndex; }
    int cycleCount() const { return m_cycleCount; }
    QString lastReadBack() const { return m_lastReadBack; }
    bool simulatedOff() const { return m_simulatedOff; }

    void setRotateDeg(int deg);
    void setFitToWindow(bool fit);
    void setPhase(const QString &phase);
    void setSecondsLeft(int s);
    void setCycle(int index, int count);
    void setLastReadBack(const QString &s);
    void setSimulatedOff(bool off);

Q_SIGNALS:
    void viewChanged();
    void stateChanged();

private:
    QString m_platformName;
    QString m_screenName;
    QString m_screenGeometry;
    QString m_physicalSize;
    qreal   m_devicePixelRatio = 1.0;
    QString m_eglfsRotationEnv;
    QString m_backendName;
    QString m_backendDetail;

    int  m_canvasWidth  = 1080;
    int  m_canvasHeight = 1920;
    int  m_windowWidth  = 1280;
    int  m_windowHeight = 720;
    bool m_canvasIsPortrait = true;
    bool m_screenIsLandscape = true;

    int  m_rotateDeg   = 0;
    bool m_fitToWindow = false;

    QString m_phase = QStringLiteral("starting");
    int m_secondsLeft = 0;
    int m_cycleIndex = 0;
    int m_cycleCount = 1;
    QString m_lastReadBack = QStringLiteral("-");
    bool m_simulatedOff = false;
};
