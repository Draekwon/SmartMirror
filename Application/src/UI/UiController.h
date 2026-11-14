#pragma once

#include <QObject>
#include <QQmlApplicationEngine>
#include <QSize>
#include <QString>

class QQuickWindow;

/*!
    \brief Owns the QML scene on the panel: the UI consumer of PLAN.md §4.

    The one class the app talks to for everything on screen. It creates the
    window, and later the adapters that turn MirrorState into something QML
    can bind to (DepartureModel, WarningsModel, ...).

    Until MirrorState exists (TODO item 2) the scene runs on PreviewData.qml,
    so this class only takes display parameters. When MirrorState lands, the
    constructor gains a `const CMirrorState&`, and Start() hands the adapters to
    Main.qml as required properties in place of PreviewData.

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
        //! Which PreviewData scenario to start with: "work" or "home".
        QString sPreviewScenario = QStringLiteral("work");
    };

public:
    explicit CUiController(QObject* parent = nullptr);

    //! Loads Main.qml and shows the window.
    //! \return False if the QML failed to load; the QML engine has already
    //!         printed why.
    bool Start(const SOptions& oOptions);

    //! The single awake gate of PLAN.md §3. False fades the scene to black and
    //! stops every timer and animation; true runs the staggered wake reveal.
    //! The future PresenceController drives this.
    void SetAwake(bool bAwake);

    //! Renders the current frame into an image file (format from the suffix).
    //! For screenshots and layout checks.
    bool SaveScreenshot(const QString& sFilePath) const;

private:
    QQmlApplicationEngine m_oEngine;
    //! Owned by m_oEngine. Null until Start() succeeded.
    QQuickWindow* m_pWindow = nullptr;
};
