#include "DepartureModel.h"
#include "ViewHelpers.h"

#include <QSet>

#include <algorithm>

CDepartureModel::CDepartureModel(QObject* parent)
    : QAbstractListModel(parent)
{
}

const QList<CDepartureModel::SRow>& CDepartureModel::GetRows() const
{
    return m_lRows;
}

QString CDepartureModel::KeyOf(const SDeparture& oDeparture)
{
    if (!oDeparture.sTripId.isEmpty())
    {
        return oDeparture.sTripId;
    }
    // No trip id: line, direction and the planned time identify a departure
    // well enough, and none of them changes with a delay.
    return oDeparture.sLine + QLatin1Char('|') + oDeparture.sDirection + QLatin1Char('|')
         + QString::number(oDeparture.oPlannedWhen.toMSecsSinceEpoch());
}

void CDepartureModel::Update(const QList<SDeparture>& lDepartures,
                             int nWalkSeconds,
                             const SPresentationSettings& oSettings,
                             const QDateTime& oNow)
{
    QList<SRow> lNewRows;
    for (const SDeparture& oDeparture : lDepartures)
    {
        const SReachability oReachability =
            CalculateReachability(oDeparture, nWalkSeconds, oSettings.nHurrySeconds, oNow);
        if (!oReachability.bMissed)
        {
            lNewRows.append({ KeyOf(oDeparture), oDeparture, oReachability });
        }
    }

    std::stable_sort(lNewRows.begin(), lNewRows.end(), [](const SRow& oA, const SRow& oB) {
        return oA.oReachability.oEffectiveWhen < oB.oReachability.oEffectiveWhen;
    });

    const qsizetype nKeep = qMax(0, oSettings.nRowsPerStop) + 1;
    if (lNewRows.size() > nKeep)
    {
        lNewRows.resize(nKeep);
    }

    // Keys must be unique for the diff below. Two entries for the same trip
    // would be bad data, but shouldn't break the board.
    QSet<QString> setSeen;
    for (SRow& oRow : lNewRows)
    {
        while (setSeen.contains(oRow.sKey))
        {
            oRow.sKey += QLatin1Char('+');
        }
        setSeen.insert(oRow.sKey);
    }

    ApplyRows(lNewRows);
}

void CDepartureModel::ApplyRows(const QList<SRow>& lNewRows)
{
    QSet<QString> setNewKeys;
    for (const SRow& oRow : lNewRows)
    {
        setNewKeys.insert(oRow.sKey);
    }

    // 1. Rows that are gone (rolled off, or no longer delivered). Bottom-up,
    //    so the indices of the rows still to check don't move.
    for (qsizetype nIndex = m_lRows.size() - 1; nIndex >= 0; --nIndex)
    {
        if (!setNewKeys.contains(m_lRows.at(nIndex).sKey))
        {
            beginRemoveRows(QModelIndex(), static_cast<int>(nIndex), static_cast<int>(nIndex));
            m_lRows.removeAt(nIndex);
            endRemoveRows();
        }
    }

    // 2. Walk the new order. A known key in place is updated; an unknown one
    //    is inserted there. A known key further down means two departures
    //    swapped order, which inserts and removes can't express: reset.
    for (qsizetype nIndex = 0; nIndex < lNewRows.size(); ++nIndex)
    {
        const SRow& oNew = lNewRows.at(nIndex);
        if (nIndex < m_lRows.size() && m_lRows.at(nIndex).sKey == oNew.sKey)
        {
            m_lRows[nIndex] = oNew;
            continue;
        }

        const bool bFurtherDown = std::any_of(m_lRows.cbegin() + nIndex, m_lRows.cend(),
                                              [&oNew](const SRow& oRow) { return oRow.sKey == oNew.sKey; });
        if (bFurtherDown)
        {
            beginResetModel();
            m_lRows = lNewRows;
            endResetModel();
            return;
        }

        beginInsertRows(QModelIndex(), static_cast<int>(nIndex), static_cast<int>(nIndex));
        m_lRows.insert(nIndex, oNew);
        endInsertRows();
    }

    // 3. Minutes and hurry move every tick. Delegates only redraw what
    //    actually changed, and RollingText only animates a new text.
    if (!m_lRows.isEmpty())
    {
        emit dataChanged(index(0), index(static_cast<int>(m_lRows.size() - 1)));
    }
}

int CDepartureModel::rowCount(const QModelIndex& oParent) const
{
    return oParent.isValid() ? 0 : static_cast<int>(m_lRows.size());
}

QVariant CDepartureModel::data(const QModelIndex& oIndex, int nRole) const
{
    if (!oIndex.isValid() || oIndex.row() >= m_lRows.size())
    {
        return QVariant();
    }
    const SRow& oRow = m_lRows.at(oIndex.row());
    const SDeparture& oDeparture = oRow.oDeparture;

    switch (nRole)
    {
    case eLineRole:         return oDeparture.sLine;
    case eProductRole:      return ProductName(oDeparture.eProduct);
    case eDirectionRole:    return oDeparture.sDirection;
    case ePlatformRole:     return oDeparture.sPlatform;
    case eMinutesRole:      return oRow.oReachability.nMinutes;
    // Early departures don't get a "-1"; only lateness is news.
    case eDelayMinutesRole: return qMax(0, oRow.oReachability.nDelayMinutes);
    case eHurryRole:        return oRow.oReachability.bHurry;
    case eCancelledRole:    return oDeparture.bCancelled;
    default:                return QVariant();
    }
}

QHash<int, QByteArray> CDepartureModel::roleNames() const
{
    return {
        { eLineRole, "line" },
        { eProductRole, "product" },
        { eDirectionRole, "direction" },
        { ePlatformRole, "platform" },
        { eMinutesRole, "minutes" },
        { eDelayMinutesRole, "delayMinutes" },
        { eHurryRole, "hurry" },
        { eCancelledRole, "cancelled" },
    };
}
