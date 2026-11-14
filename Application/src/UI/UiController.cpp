#include "UiController.h"
#include "MirrorState.h"

#include <QDateTime>
#include <QImage>
#include <QQuickWindow>
#include <QVariantMap>

CUiController::CUiController(const CMirrorState& oMirrorState, QObject* parent)
    : QObject(parent)
    , m_oMirrorState(oMirrorState)
    , m_oAdapter(oMirrorState, this)
    , m_oTickTimer(this)
{
    // Single shot, re-armed by every tick: see OnTick().
    m_oTickTimer.setSingleShot(true);
    connect(&m_oTickTimer, &QTimer::timeout, this, &CUiController::OnTick);

    connect(&m_oMirrorState, &CMirrorState::AwakeChanged, this, &CUiController::OnAwakeChanged);
    connect(&m_oAdapter, &CMirrorAdapter::awakeToggleRequested, this, &CUiController::AwakeToggleRequested);
}

bool CUiController::Start(const SOptions& oOptions)
{
    // Required properties rather than context properties or registered
    // singletons: Main.qml declares exactly what it needs, typed, and fails to
    // load if something is missing.
    QVariantMap oInitialProperties{
        { QStringLiteral("mirror"), QVariant::fromValue(&m_oAdapter) },
        { QStringLiteral("rotationDeg"), oOptions.nRotationDeg },
    };
    if (oOptions.oWindowSize.isValid())
    {
        oInitialProperties.insert(QStringLiteral("width"), oOptions.oWindowSize.width());
        oInitialProperties.insert(QStringLiteral("height"), oOptions.oWindowSize.height());
    }
    m_oEngine.setInitialProperties(oInitialProperties);

    // By module and type name: the QML files sit under src/UI/ inside the
    // resource system, and loadFromModule() doesn't need to know that.
    m_oEngine.loadFromModule("MirrorUi", "Main");

    const QList<QObject*> lRootObjects = m_oEngine.rootObjects();
    if (lRootObjects.isEmpty())
    {
        return false;
    }
    m_pWindow = qobject_cast<QQuickWindow*>(lRootObjects.constFirst());
    if (!m_pWindow)
    {
        return false;
    }

    OnAwakeChanged(m_oMirrorState.IsAwake());
    return true;
}

void CUiController::OnTick()
{
    const QDateTime oNow = QDateTime::currentDateTimeUtc();
    m_oAdapter.Tick(oNow);

    if (m_oMirrorState.IsAwake())
    {
        // Re-armed every time to land just after the next full second, so the
        // clock turns over with the minute rather than up to a second late.
        m_oTickTimer.start(1000 - oNow.time().msec() + 20);
    }
}

void CUiController::OnAwakeChanged(bool bAwake)
{
    if (bAwake)
    {
        // Refresh at once on wake (PLAN.md §4, data-flow rules); the tick
        // re-arms itself from there.
        OnTick();
    }
    else
    {
        m_oTickTimer.stop();
    }
}

bool CUiController::SaveScreenshot(const QString& sFilePath) const
{
    if (!m_pWindow)
    {
        return false;
    }
    return m_pWindow->grabWindow().save(sFilePath);
}
