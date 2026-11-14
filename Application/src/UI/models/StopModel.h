#pragma once

#include "MirrorTypes.h"

#include <QAbstractListModel>
#include <QDateTime>
#include <QList>
#include <QString>

class CDepartureModel;
class CMirrorState;

/*!
    \brief The configured stops in config order, one row per stop card.

    Each row owns a CDepartureModel. The stop list itself only changes with
    the config, so that is the one case that resets; everything else is a
    dataChanged for the row.

    Roles: label, product, walkSeconds, departures (a CDepartureModel),
    freshness (0 ok, 1 stale, 2 failing), error (empty when none). See
    StopCard.qml.
 */
class CStopModel final : public QAbstractListModel
{
    Q_OBJECT

public:
    enum ERole
    {
        eLabelRole = Qt::UserRole + 1,
        eProductRole,
        eWalkSecondsRole,
        eDeparturesRole,
        eFreshnessRole,
        eErrorRole
    };

    struct SRow
    {
        QString sKey;
        QString sLabel;
        ETransitProduct eProduct = ETransitProduct::eUnknown;
        int nWalkSeconds = 0;
        CDepartureModel* pDepartures = nullptr;     //!< owned by this model
        SFreshness oFreshness;
        int nViewState = 0;
        QString sError;
    };

public:
    explicit CStopModel(QObject* parent = nullptr);

    void Update(const CMirrorState& oMirrorState, const QDateTime& oNow);

    const QList<SRow>& GetRows() const;

    // QAbstractListModel
    int rowCount(const QModelIndex& oParent = QModelIndex()) const override;
    QVariant data(const QModelIndex& oIndex, int nRole) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    QList<SRow> m_lRows;
};
