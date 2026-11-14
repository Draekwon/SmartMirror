#pragma once

#include "MirrorTypes.h"

#include <QDateTime>

/*!
    \brief What a departure means right now for someone who still has to walk
           to the stop (PLAN.md §2, "Reachability colouring").

    Recomputed on every 1 Hz tick from absolute times; nothing here is ever
    decremented (PLAN.md §4, data-flow rules). Pure, so it can be tested with
    hand-built SDepartures.
 */
struct SReachability
{
    QDateTime oEffectiveWhen;   //!< realtime if known, else planned
    int nMinutes = 0;           //!< whole minutes until it leaves
    int nSlackSeconds = 0;      //!< what's left after walking there
    int nDelayMinutes = 0;      //!< realtime minus planned, rounded; 0 without realtime
    bool bHurry = false;        //!< reachable, but with less slack than the hurry threshold
    bool bMissed = false;       //!< can't be reached any more, or has no time at all
};

SReachability CalculateReachability(const SDeparture& oDeparture,
                                    int nWalkSeconds,
                                    int nHurrySeconds,
                                    const QDateTime& oNow);
