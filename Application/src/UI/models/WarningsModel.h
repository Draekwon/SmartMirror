#pragma once

#include <QAbstractListModel>
#include <QDateTime>
#include <QList>
#include <QString>

class CMirrorState;

/*!
    \brief Everything the warnings region shows, most severe first.

    Merges the three sources in MirrorState (DWD, transit remarks, the mirror
    itself) and drops warnings that have ended. A source whose last update
    failed gets an entry of its own ("DWD · UPDATE FAILED" + the message),
    shown in addition to the warnings it delivered earlier -- so a dead DWD
    feed never looks like "no warnings".

    Roles: tag, text, severity (0 info, 1 warn, 2 critical). See
    WarningList.qml.
 */
class CWarningsModel final : public QAbstractListModel
{
    Q_OBJECT

public:
    enum ERole
    {
        eTagRole = Qt::UserRole + 1,
        eTextRole,
        eSeverityRole
    };

    struct SRow
    {
        QString sTag;
        QString sText;
        int nSeverity = 0;

        bool operator==(const SRow&) const = default;
    };

public:
    explicit CWarningsModel(QObject* parent = nullptr);

    void Update(const CMirrorState& oMirrorState, const QDateTime& oNow);

    // QAbstractListModel
    int rowCount(const QModelIndex& oParent = QModelIndex()) const override;
    QVariant data(const QModelIndex& oIndex, int nRole) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    QList<SRow> m_aRows;
};
