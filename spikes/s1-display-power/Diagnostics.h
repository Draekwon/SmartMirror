#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QString>

/*
 * Everything the QML side needs to display, plus the evidence for spike S2.
 *
 * Exposed as a QML singleton so Main.qml can just reference `Diag.*` without
 * any context-property plumbing. This is the modern Qt 6 pattern (QML_ELEMENT
 * + QML_SINGLETON, registered by qt_add_qml_module via the SOURCES argument).
 */
class Diagnostics : public QObject
{
    Q_OBJECT
    // NAMED, not plain QML_ELEMENT: QML_ELEMENT would expose this as
    // `Diagnostics` (the class name). We want the shorter `Diag` in QML.
    QML_NAMED_ELEMENT(Diag)
    QML_SINGLETON

    // --- environment / platform -------------------------------------------
    Q_PROPERTY(QString platformName      MEMBER m_platformName      CONSTANT)
    Q_PROPERTY(QString screenName        MEMBER m_screenName        CONSTANT)
    Q_PROPERTY(QString screenGeometry    MEMBER m_screenGeometry    CONSTANT)
    Q_PROPERTY(QString physicalSize      MEMBER m_physicalSize      CONSTANT)
    Q_PROPERTY(qreal   devicePixelRatio  MEMBER m_devicePixelRatio  CONSTANT)

    // The S2 smoking gun: what we asked the environment for, vs what Qt did.
    Q_PROPERTY(QString eglfsRotationEnv  MEMBER m_eglfsRotationEnv  CONSTANT)
    Q_PROPERTY(bool    screenIsPortrait  MEMBER m_screenIsPortrait  CONSTANT)

    // --- canvas / rotation -------------------------------------------------
    Q_PROPERTY(int  canvasWidth   MEMBER m_canvasWidth   CONSTANT)
    Q_PROPERTY(int  canvasHeight  MEMBER m_canvasHeight  CONSTANT)
    Q_PROPERTY(int  windowWidth   MEMBER m_windowWidth   CONSTANT)
    Q_PROPERTY(int  windowHeight  MEMBER m_windowHeight  CONSTANT)

    // Live-adjustable from the keyboard, so you can compare orientations
    // without restarting -- hence NOTIFY rather than CONSTANT.
    Q_PROPERTY(int  rotateDeg   READ rotateDeg   NOTIFY viewChanged)
    Q_PROPERTY(bool fitToWindow READ fitToWindow NOTIFY viewChanged)

    /*
     * Orientation verdict, computed in C++.
     *
     * This exists because the "does the canvas fit" test is only meaningful on
     * a 1920x1080 target. On a 4K screen a 1080x1920 canvas fits in BOTH
     * orientations, so nothing clips and fit tells you nothing. Comparing the
     * two aspect ratios directly works at any resolution.
     */
    Q_PROPERTY(bool screenIsLandscape MEMBER m_screenIsLandscape CONSTANT)
    Q_PROPERTY(bool canvasIsPortrait  MEMBER m_canvasIsPortrait  CONSTANT)
    Q_PROPERTY(bool orientationMatches READ orientationMatches NOTIFY viewChanged)

    // --- power backend -----------------------------------------------------
    Q_PROPERTY(QString backendName   MEMBER m_backendName   CONSTANT)
    Q_PROPERTY(QString backendDetail MEMBER m_backendDetail CONSTANT)

    // --- live cycle state --------------------------------------------------
    Q_PROPERTY(QString phase      READ phase      NOTIFY stateChanged)
    Q_PROPERTY(int secondsLeft    READ secondsLeft    NOTIFY stateChanged)
    Q_PROPERTY(int cycleIndex     READ cycleIndex     NOTIFY stateChanged)
    Q_PROPERTY(int cycleCount     READ cycleCount     NOTIFY stateChanged)
    Q_PROPERTY(QString lastReadBack READ lastReadBack NOTIFY stateChanged)

    // Set only by the "overlay" backend: blanking simulated in-process by
    // painting the scene black, for platforms where a client is not allowed to
    // touch display power at all (GNOME, KDE). Also a rehearsal of the real
    // dimming mechanism -- per CLAUDE.md, DDC/CI brightness is a dead end on
    // this monitor class, so the app must dim with a black overlay anyway.
    Q_PROPERTY(bool simulatedOff READ simulatedOff NOTIFY stateChanged)

public:
    explicit Diagnostics(QObject *parent = nullptr);

    // Singleton accessor used by main.cpp so C++ and QML share one instance.
    static Diagnostics *instance();
    static Diagnostics *create(QQmlEngine *, QJSEngine *);

    void setPlatformInfo(const QString &platformName, const QString &screenName,
                         const QString &screenGeometry, const QString &physicalSize,
                         qreal dpr, bool screenIsPortrait);
    void setEglfsRotationEnv(const QString &v);
    void setCanvas(int w, int h, int rotateDeg, bool fitToWindow);
    void setWindowSize(int w, int h);
    void setBackend(const QString &name, const QString &detail);

    int rotateDeg() const { return m_rotateDeg; }
    bool fitToWindow() const { return m_fitToWindow; }

    /*
     * True when the rotated canvas ends up the same way round as the screen.
     * A portrait canvas on a landscape screen needs a quarter turn; a portrait
     * canvas on a portrait screen needs none.
     */
    bool orientationMatches() const
    {
        const bool quarterTurn = (m_rotateDeg % 180) != 0;
        const bool effectivelyPortrait = quarterTurn ? !m_canvasIsPortrait : m_canvasIsPortrait;
        return effectivelyPortrait != m_screenIsLandscape;
    }

    void setRotateDeg(int deg);
    void setFitToWindow(bool fit);

    /*
     * Actions QML can request, for the case where a real keyboard is plugged
     * into the Pi. main.cpp connects these to the same handlers as the stdin
     * keys, so both input routes behave identically.
     */
    Q_INVOKABLE void requestTogglePower() { Q_EMIT togglePowerRequested(); }
    Q_INVOKABLE void requestRotate()      { Q_EMIT rotateRequested(); }
    Q_INVOKABLE void requestToggleFit()   { Q_EMIT toggleFitRequested(); }

    QString phase() const { return m_phase; }
    int secondsLeft() const { return m_secondsLeft; }
    int cycleIndex() const { return m_cycleIndex; }
    int cycleCount() const { return m_cycleCount; }
    QString lastReadBack() const { return m_lastReadBack; }
    bool simulatedOff() const { return m_simulatedOff; }

    void setPhase(const QString &phase);
    void setSecondsLeft(int s);
    void setCycle(int index, int count);
    void setLastReadBack(const QString &s);
    void setSimulatedOff(bool off);

Q_SIGNALS:
    void stateChanged();
    void viewChanged();
    void togglePowerRequested();
    void rotateRequested();
    void toggleFitRequested();

private:
    QString m_platformName;
    QString m_screenName;
    QString m_screenGeometry;
    QString m_physicalSize;
    qreal   m_devicePixelRatio = 1.0;
    QString m_eglfsRotationEnv;
    bool    m_screenIsPortrait = false;
    bool    m_screenIsLandscape = true;
    bool    m_canvasIsPortrait = true;

    int  m_canvasWidth  = 1080;
    int  m_canvasHeight = 1920;
    int  m_rotateDeg    = 0;
    bool m_fitToWindow  = false;
    int  m_windowWidth  = 1280;
    int  m_windowHeight = 720;

    QString m_backendName;
    QString m_backendDetail;

    QString m_phase = QStringLiteral("starting");
    int m_secondsLeft = 0;
    int m_cycleIndex = 0;
    int m_cycleCount = 1;
    QString m_lastReadBack = QStringLiteral("-");
    bool m_simulatedOff = false;
};
