#include "DepartureModel.h"
#include "ViewHelpers.h"

#include <QMap>
#include <QSet>

#include <algorithm>

CDepartureModel::CDepartureModel(QObject* parent)
    : QAbstractListModel(parent)
{
}

const QList<CDepartureModel::SRow>& CDepartureModel::GetRows() const
{
    return m_aRows;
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

void CDepartureModel::Update(const QList<SDeparture>& aDepartures,
                             int nWalkSeconds,
                             const SPresentationSettings& oSettings,
                             const QDateTime& oNow)
{
    QList<SRow> aNewRows;
    for (const SDeparture& oDeparture : aDepartures)
    {
        const SReachability oReachability =
            CalculateReachability(oDeparture, nWalkSeconds, oSettings.nHurrySeconds, oNow);
        if (!oReachability.bMissed)
        {
            aNewRows.append({ KeyOf(oDeparture), oDeparture, oReachability });
        }
    }

    std::stable_sort(aNewRows.begin(), aNewRows.end(), [](const SRow& oA, const SRow& oB) {
        return oA.oReachability.oEffectiveWhen < oB.oReachability.oEffectiveWhen;
    });

    // Two platforms are two directions: one row each, always in platform order,
    // so a row never changes its direction. Cancelled departures are skipped
    // here; with a single row they would hide the next one that does run.
    QMap<QString, SRow> mNextByPlatform;
    for (const SRow& oRow : aNewRows)
    {
        if (!oRow.oDeparture.bCancelled && !mNextByPlatform.contains(oRow.oDeparture.sPlatformId))
        {
            mNextByPlatform.insert(oRow.oDeparture.sPlatformId, oRow);
        }
    }
    if (mNextByPlatform.size() == VISIBLE_ROWS)
    {
        aNewRows = mNextByPlatform.values();
    }

    constexpr qsizetype nKeep = VISIBLE_ROWS + 1;
    if (aNewRows.size() > nKeep)
    {
        aNewRows.resize(nKeep);
    }

    // Keys must be unique for the diff below. Two entries for the same trip
    // would be bad data, but shouldn't break the board.
    QSet<QString> setSeen;
    for (SRow& oRow : aNewRows)
    {
        while (setSeen.contains(oRow.sKey))
        {
            oRow.sKey += QLatin1Char('+');
        }
        setSeen.insert(oRow.sKey);
    }

    ApplyRows(aNewRows);
}

void CDepartureModel::ApplyRows(const QList<SRow>& aNewRows)
{
    QSet<QString> setNewKeys;
    for (const SRow& oRow : aNewRows)
    {
        setNewKeys.insert(oRow.sKey);
    }

    // 1. Rows that are gone (rolled off, or no longer delivered). Bottom-up,
    //    so the indices of the rows still to check don't move.
    for (qsizetype nIndex = m_aRows.size() - 1; nIndex >= 0; --nIndex)
    {
        if (!setNewKeys.contains(m_aRows.at(nIndex).sKey))
        {
            beginRemoveRows(QModelIndex(), static_cast<int>(nIndex), static_cast<int>(nIndex));
            m_aRows.removeAt(nIndex);
            endRemoveRows();
        }
    }

    // 2. Walk the new order. A known key in place is updated; an unknown one
    //    is inserted there. A known key further down means two departures
    //    swapped order, which inserts and removes can't express: reset.
    for (qsizetype nIndex = 0; nIndex < aNewRows.size(); ++nIndex)
    {
        const SRow& oNew = aNewRows.at(nIndex);
        if (nIndex < m_aRows.size() && m_aRows.at(nIndex).sKey == oNew.sKey)
        {
            m_aRows[nIndex] = oNew;
            continue;
        }

        const bool bFurtherDown = std::any_of(m_aRows.cbegin() + nIndex, m_aRows.cend(),
                                              [&oNew](const SRow& oRow) { return oRow.sKey == oNew.sKey; });
        if (bFurtherDown)
        {
            beginResetModel();
            m_aRows = aNewRows;
            endResetModel();
            return;
        }

        beginInsertRows(QModelIndex(), static_cast<int>(nIndex), static_cast<int>(nIndex));
        m_aRows.insert(nIndex, oNew);
        endInsertRows();
    }

    // 3. Minutes and hurry move every tick. Delegates only redraw what
    //    actually changed, and RollingText only animates a new text.
    if (!m_aRows.isEmpty())
    {
        emit dataChanged(index(0), index(static_cast<int>(m_aRows.size() - 1)));
    }
}

int CDepartureModel::rowCount(const QModelIndex& oParent) const
{
    return oParent.isValid() ? 0 : static_cast<int>(m_aRows.size());
}

QVariant CDepartureModel::data(const QModelIndex& oIndex, int nRole) const
{
    if (!oIndex.isValid() || oIndex.row() >= m_aRows.size())
    {
        return QVariant();
    }
    const SRow& oRow = m_aRows.at(oIndex.row());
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
