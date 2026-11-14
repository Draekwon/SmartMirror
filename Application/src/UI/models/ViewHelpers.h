#pragma once

#include "MirrorTypes.h"

#include <QDateTime>
#include <QString>

// ---------------------------------------------------------------------------
// Small helpers shared by the UI's adapters: how a domain's SFreshness turns
// into what the screen shows. Presentation logic, so it lives here and not in
// MirrorTypes (PLAN.md §4: presentation lives in the consumer).
//
// View states, as the QML sees them:
//   0 ok      - data is fresh, or there is none and nothing failed
//   1 stale   - data is older than its domain's stale threshold
//   2 failing - the most recent attempt failed (data, if any, is last-good)
// ---------------------------------------------------------------------------

constexpr int VIEW_STATE_OK = 0;
constexpr int VIEW_STATE_STALE = 1;
constexpr int VIEW_STATE_FAILING = 2;

//! True once the domain has either delivered data or failed.
inline bool HasReported(const SFreshness& oFreshness)
{
    return oFreshness.oLastSuccess.isValid() || oFreshness.oLastError.isValid();
}

//! The most recent attempt failed: an error newer than the last success.
inline bool IsFailing(const SFreshness& oFreshness)
{
    return oFreshness.oLastError.isValid()
        && (!oFreshness.oLastSuccess.isValid() || oFreshness.oLastError >= oFreshness.oLastSuccess);
}

inline int ViewState(const SFreshness& oFreshness, int nStaleAfterSeconds, const QDateTime& oNow)
{
    if (IsFailing(oFreshness))
    {
        return VIEW_STATE_FAILING;
    }
    if (oFreshness.oLastSuccess.isValid() && nStaleAfterSeconds > 0
        && oFreshness.oLastSuccess.secsTo(oNow) > nStaleAfterSeconds)
    {
        return VIEW_STATE_STALE;
    }
    return VIEW_STATE_OK;
}

//! The error to show, or empty. Errors disappear as soon as the next attempt
//! succeeds; the health dot and stale colours carry what's left.
inline QString ViewError(const SFreshness& oFreshness)
{
    if (!IsFailing(oFreshness))
    {
        return QString();
    }
    return oFreshness.sLastError.isEmpty() ? QStringLiteral("Update failed") : oFreshness.sLastError;
}

//! transport.rest's name for a product, which is what Theme.lineColor() and
//! ProductPictogram.qml switch on. Empty for eUnknown: nothing is drawn.
inline QString ProductName(ETransitProduct eProduct)
{
    switch (eProduct)
    {
    case ETransitProduct::eSuburban: return QStringLiteral("suburban");
    case ETransitProduct::eSubway:   return QStringLiteral("subway");
    case ETransitProduct::eTram:     return QStringLiteral("tram");
    case ETransitProduct::eBus:      return QStringLiteral("bus");
    case ETransitProduct::eFerry:    return QStringLiteral("ferry");
    case ETransitProduct::eExpress:  return QStringLiteral("express");
    case ETransitProduct::eRegional: return QStringLiteral("regional");
    case ETransitProduct::eUnknown:  break;
    }
    return QString();
}
