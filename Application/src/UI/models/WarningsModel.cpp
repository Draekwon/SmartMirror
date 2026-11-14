#include "WarningsModel.h"
#include "MirrorState.h"
#include "ViewHelpers.h"

#include <QLocale>

#include <algorithm>

namespace
{
QString SourceTag(EWarningSource eSource)
{
    switch (eSource)
    {
    case EWarningSource::eDwd:     return QStringLiteral("DWD");
    case EWarningSource::eTransit: return QStringLiteral("BVG");
    case EWarningSource::eMirror:  return QStringLiteral("MIRROR");
    }
    return QString();
}

int SeverityLevel(EWarningSeverity eSeverity)
{
    switch (eSeverity)
    {
    case EWarningSeverity::eInfo:     return 0;
    case EWarningSeverity::eWarning:  return 1;
    case EWarningSeverity::eCritical: return 2;
    }
    return 0;
}

// "UNTIL 21:00" today, "UNTIL TUE 06:00" on another day. English and
// upper-case like the rest of the tags.
QString UntilText(const QDateTime& oEnd, const QDateTime& oNow)
{
    const QDateTime oLocalEnd = oEnd.toLocalTime();
    const QLocale oEnglish(QLocale::English);
    const QString sFormat = oLocalEnd.date() == oNow.toLocalTime().date()
                          ? QStringLiteral("HH:mm") : QStringLiteral("ddd HH:mm");
    return QStringLiteral("UNTIL ") + oEnglish.toString(oLocalEnd, sFormat).toUpper();
}
} // namespace

CWarningsModel::CWarningsModel(QObject* parent)
    : QAbstractListModel(parent)
{
}

void CWarningsModel::Update(const CMirrorState& oMirrorState, const QDateTime& oNow)
{
    static const EWarningSource SOURCES[] = {
        EWarningSource::eDwd, EWarningSource::eTransit, EWarningSource::eMirror
    };
    const QString sSeparator = QStringLiteral(" · ");

    QList<SRow> lRows;
    for (const EWarningSource eSource : SOURCES)
    {
        const SFreshness oFreshness = oMirrorState.GetWarningsFreshness(eSource);
        if (IsFailing(oFreshness))
        {
            lRows.append({ SourceTag(eSource) + sSeparator + QStringLiteral("UPDATE FAILED"),
                           ViewError(oFreshness), 2 });
        }

        for (const SWarning& oWarning : oMirrorState.GetWarnings(eSource))
        {
            if (oWarning.oEnd.isValid() && oWarning.oEnd <= oNow)
            {
                continue;
            }
            QString sTag = SourceTag(eSource);
            if (!oWarning.sSubject.isEmpty())
            {
                sTag += sSeparator + oWarning.sSubject.toUpper();
            }
            if (oWarning.oEnd.isValid())
            {
                sTag += sSeparator + UntilText(oWarning.oEnd, oNow);
            }
            lRows.append({ sTag, oWarning.sText, SeverityLevel(oWarning.eSeverity) });
        }
    }

    // Most severe first; within a level, the source order above.
    std::stable_sort(lRows.begin(), lRows.end(), [](const SRow& oA, const SRow& oB) {
        return oA.nSeverity > oB.nSeverity;
    });

    if (lRows == m_lRows)
    {
        return;
    }
    beginResetModel();
    m_lRows = lRows;
    endResetModel();
}

int CWarningsModel::rowCount(const QModelIndex& oParent) const
{
    return oParent.isValid() ? 0 : static_cast<int>(m_lRows.size());
}

QVariant CWarningsModel::data(const QModelIndex& oIndex, int nRole) const
{
    if (!oIndex.isValid() || oIndex.row() >= m_lRows.size())
    {
        return QVariant();
    }
    const SRow& oRow = m_lRows.at(oIndex.row());

    switch (nRole)
    {
    case eTagRole:      return oRow.sTag;
    case eTextRole:     return oRow.sText;
    case eSeverityRole: return oRow.nSeverity;
    default:            return QVariant();
    }
}

QHash<int, QByteArray> CWarningsModel::roleNames() const
{
    return {
        { eTagRole, "tag" },
        { eTextRole, "text" },
        { eSeverityRole, "severity" },
    };
}
