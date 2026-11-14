#include "UiController.h"

#include <QImage>
#include <QQuickWindow>
#include <QVariantMap>

CUiController::CUiController(QObject* parent)
    : QObject(parent)
{
}

bool CUiController::Start(const SOptions& oOptions)
{
    // Required properties rather than context properties or registered
    // singletons: Main.qml declares exactly what it needs, typed, and fails to
    // load if something is missing.
    QVariantMap oInitialProperties{
        { QStringLiteral("rotationDeg"), oOptions.nRotationDeg },
        { QStringLiteral("previewScenario"), oOptions.sPreviewScenario },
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
    return m_pWindow != nullptr;
}

void CUiController::SetAwake(bool bAwake)
{
    if (m_pWindow)
    {
        m_pWindow->setProperty("awake", bAwake);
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
