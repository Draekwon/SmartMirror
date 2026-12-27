#pragma once

#include "MirrorTypes.h"
#include "Reachability.h"

#include <QAbstractListModel>
#include <QDateTime>
#include <QList>
#include <QString>

/*!
    \brief One stop's departures as the board shows them: sorted, unreachable
           ones dropped, at most VISIBLE_ROWS + 1 rows (one spare below the
           visible ones, so the next departure has something to slide up from).

    A stop with departures from exactly two platforms, such as an S-Bahn stop
    with both directions, shows the next departure of each platform instead.

    The point of this class is *how* it changes: Update() works out which rows
    disappeared and which are new, and reports them with beginRemoveRows /
    beginInsertRows. That is what lets the ListView animate a departure out
    and the next one up (PLAN.md §2, "Departure roll-off"). A model reset can
    only make the rows flicker. Only when two departures swap order -- a delay
    overtaking -- does it fall back to a reset.

    Roles: line, product, direction, platform, minutes, delayMinutes, hurry,
    cancelled. See DepartureRow.qml.
 */
class CDepartureModel final : public QAbstractListModel
{
    Q_OBJECT

public:
    //! Rows a stop card shows. Fixed by the layout, not a setting: StopCard.qml
    //! has the height for exactly this many.
    static constexpr int VISIBLE_ROWS = 2;

    enum ERole
    {
        eLineRole = Qt::UserRole + 1,
        eProductRole,
        eDirectionRole,
        ePlatformRole,
        eMinutesRole,
        eDelayMinutesRole,
        eHurryRole,
        eCancelledRole
    };

    struct SRow
    {
        QString sKey;                   //!< identifies the departure across updates
        SDeparture oDeparture;
        SReachability oReachability;
    };

public:
    explicit CDepartureModel(QObject* parent = nullptr);

    //! Recomputes the rows from a stop's departures at oNow.
    void Update(const QList<SDeparture>& aDepartures,
                int nWalkSeconds,
                const SPresentationSettings& oSettings,
                const QDateTime& oNow);

    const QList<SRow>& GetRows() const;

    // QAbstractListModel
    int rowCount(const QModelIndex& oParent = QModelIndex()) const override;
    QVariant data(const QModelIndex& oIndex, int nRole) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    static QString KeyOf(const SDeparture& oDeparture);
    void ApplyRows(const QList<SRow>& aNewRows);

private:
    QList<SRow> m_aRows;
};
