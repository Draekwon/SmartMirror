#pragma once

#include "MirrorAdapter.h"

#include <QObject>
#include <QQmlApplicationEngine>
#include <QSize>
#include <QString>
#include <QTimer>

class CMirrorState;
class QQuickWindow;

/*!
    \brief Owns the QML scene on the panel: the UI consumer of PLAN.md §4.

    The one class the app talks to for everything on screen. It reads
    MirrorState through a CMirrorAdapter, hands that adapter to Main.qml, and
    drives the UI's 1 Hz tick -- only while MirrorState says awake, so nothing
    runs behind a dark panel (PLAN.md §3).

    Rule for everything under src/UI/: include Qt, MirrorState and MirrorTypes,
    nothing else from the app and no provider header. The linker can't check
    this here because the UI is compiled into the executable (PLAN.md §4,
    "The UI inside the app").
 */
class CUiController final : public QObject
{
    Q_OBJECT

public:
    struct SOptions
    {
        //! Rotation of the portrait canvas in degrees: 0, 90, 180 or 270.
        //! 90 or 270 on the panel, depending on how it is mounted; 0 on a desktop.
        int nRotationDeg = 0;
        //! Initial window size on a desktop. Invalid: Main.qml's default
        //! (half size). Ignored on eglfs, which always fills the screen.
        QSize oWindowSize;
    };

public:
    //! Only reads oMirrorState, which must outlive this object.
    explicit CUiController(const CMirrorState& oMirrorState, QObject* parent = nullptr);

    //! Loads Main.qml, shows the window and starts the tick.
    //! \return False if the QML failed to load; the QML engine has already
    //!         printed why.
    bool Start(const SOptions& oOptions);

    //! Renders the current frame into an image file (format from the suffix).
    //! For screenshots and layout checks.
    bool SaveScreenshot(const QString& sFilePath) const;

signals:
    //! Space was pressed in the window. The UI never writes MirrorState, so
    //! whoever owns it decides what to do (main.cpp toggles awake).
    void AwakeToggleRequested();

private slots:
    void OnTick();
    void OnAwakeChanged(bool bAwake);

private:
    const CMirrorState& m_oMirrorState;
    CMirrorAdapter m_oAdapter;
    QTimer m_oTickTimer;
    // Declared after the adapter so it is destroyed first: the QML scene goes
    // away before the object its bindings point at.
    QQmlApplicationEngine m_oEngine;
    //! Owned by m_oEngine. Null until Start() succeeded.
    QQuickWindow* m_pWindow = nullptr;
};
