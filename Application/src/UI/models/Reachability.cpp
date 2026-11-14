#include "Reachability.h"

#include <cmath>

SReachability CalculateReachability(const SDeparture& oDeparture,
                                    int nWalkSeconds,
                                    int nHurrySeconds,
                                    const QDateTime& oNow)
{
    SReachability oResult;

    // Realtime wins. Without it (no realtime data, or cancelled) the plan is
    // all there is.
    oResult.oEffectiveWhen = oDeparture.oWhen.isValid() ? oDeparture.oWhen : oDeparture.oPlannedWhen;
    if (!oResult.oEffectiveWhen.isValid())
    {
        oResult.bMissed = true;
        return oResult;
    }

    const qint64 nSecondsLeft = oNow.secsTo(oResult.oEffectiveWhen);
    oResult.nMinutes = static_cast<int>(std::floor(static_cast<double>(nSecondsLeft) / 60.0));
    oResult.nSlackSeconds = static_cast<int>(nSecondsLeft - nWalkSeconds);
    oResult.bMissed = oResult.nSlackSeconds < 0;
    oResult.bHurry = !oResult.bMissed && oResult.nSlackSeconds < nHurrySeconds;

    if (oDeparture.oWhen.isValid() && oDeparture.oPlannedWhen.isValid())
    {
        const double fDelaySeconds = static_cast<double>(oDeparture.oPlannedWhen.secsTo(oDeparture.oWhen));
        oResult.nDelayMinutes = static_cast<int>(std::lround(fDelaySeconds / 60.0));
    }
    return oResult;
}
