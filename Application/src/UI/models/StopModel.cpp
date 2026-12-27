#include "StopModel.h"
#include "DepartureModel.h"
#include "MirrorState.h"
#include "ViewHelpers.h"

#include <QStringList>

CStopModel::CStopModel(QObject* parent)
    : QAbstractListModel(parent)
{
}

const QList<CStopModel::SRow>& CStopModel::GetRows() const
{
    return m_aRows;
}

void CStopModel::Update(const CMirrorState& oMirrorState, const QDateTime& oNow)
{
    const QList<STransitStop>& aStops = oMirrorState.GetTransitStops();
    const SPresentationSettings& oSettings = oMirrorState.GetSettings();

    QStringList aNewKeys;
    for (const STransitStop& oStop : aStops)
    {
        aNewKeys.append(oStop.sKey);
    }
    QStringList aOldKeys;
    for (const SRow& oRow : m_aRows)
    {
        aOldKeys.append(oRow.sKey);
    }

    // A different set of stops: the config changed. Rebuild the rows and give
    // each stop a fresh departure model.
    if (aNewKeys != aOldKeys)
    {
        beginResetModel();
        for (const SRow& oRow : m_aRows)
        {
            // Later, not now: the stop cards that bind to it go away with the
            // reset, but only once the event loop gets to it.
            oRow.pDepartures->deleteLater();
        }
        m_aRows.clear();
        for (const STransitStop& oStop : aStops)
        {
            SRow oRow;
            oRow.sKey = oStop.sKey;
            oRow.pDepartures = new CDepartureModel(this);
            m_aRows.append(oRow);
        }
        endResetModel();
    }

    for (qsizetype nIndex = 0; nIndex < aStops.size(); ++nIndex)
    {
        const STransitStop& oStop = aStops.at(nIndex);
        SRow& oRow = m_aRows[nIndex];

        oRow.pDepartures->Update(oStop.aDepartures, oStop.nWalkSeconds, oSettings, oNow);

        const SFreshness oFreshness = oMirrorState.GetTransitFreshness(oStop.sKey);
        const int nViewState = ViewState(oFreshness, oSettings.nTransitStaleSeconds, oNow);
        const QString sError = ViewError(oFreshness);

        const bool bChanged = oRow.sLabel != oStop.sLabel || oRow.eProduct != oStop.eProduct
                           || oRow.nWalkSeconds != oStop.nWalkSeconds
                           || oRow.nViewState != nViewState || oRow.sError != sError;

        oRow.sLabel = oStop.sLabel;
        oRow.eProduct = oStop.eProduct;
        oRow.nWalkSeconds = oStop.nWalkSeconds;
        oRow.oFreshness = oFreshness;
        oRow.nViewState = nViewState;
        oRow.sError = sError;

        if (bChanged)
        {
            emit dataChanged(index(static_cast<int>(nIndex)), index(static_cast<int>(nIndex)));
        }
    }
}

int CStopModel::rowCount(const QModelIndex& oParent) const
{
    return oParent.isValid() ? 0 : static_cast<int>(m_aRows.size());
}

QVariant CStopModel::data(const QModelIndex& oIndex, int nRole) const
{
    if (!oIndex.isValid() || oIndex.row() >= m_aRows.size())
    {
        return QVariant();
    }
    const SRow& oRow = m_aRows.at(oIndex.row());

    switch (nRole)
    {
    case eLabelRole:       return oRow.sLabel;
    case eProductRole:     return ProductName(oRow.eProduct);
    case eWalkSecondsRole: return oRow.nWalkSeconds;
    case eDeparturesRole:  return QVariant::fromValue(static_cast<QObject*>(oRow.pDepartures));
    case eFreshnessRole:   return oRow.nViewState;
    case eErrorRole:       return oRow.sError;
    default:               return QVariant();
    }
}

QHash<int, QByteArray> CStopModel::roleNames() const
{
    return {
        { eLabelRole, "label" },
        { eProductRole, "product" },
        { eWalkSecondsRole, "walkSeconds" },
        { eDeparturesRole, "departures" },
        { eFreshnessRole, "freshness" },
        { eErrorRole, "error" },
    };
}
