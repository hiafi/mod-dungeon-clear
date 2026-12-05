/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#ifndef _PLAYERBOT_DCINSTANCERESET_H
#define _PLAYERBOT_DCINSTANCERESET_H

#include <cstdint>
#include <string>
#include <string_view>

// The core's global instance reset (Instance.ResetTimeHour, per map and
// difficulty in InstanceSaveMgr) runs InstanceMap::Reset(INSTANCE_RESET_GLOBAL),
// which repops every player still inside to the graveyard. A heroic or raid
// test run that crosses it ends as "Left the dungeon" with nothing wrong in the
// run itself (gnomer-s1 heroic, tr-20261203-034248-7, 04:00:00 UTC).
//
// Pure rule half, no engine types: the job reads the reset time from the core
// (sInstanceSaveMgr->GetResetTimeFor) and the clock, these decide.
namespace DcInstanceReset
{
    // How long after the reset second a "left the instance" end still counts
    // as the reset's doing: the repop is instant, the run notices it on its
    // next monitor step or two.
    constexpr std::int64_t kExitWindowS = 60;

    // Would a run started at nowS with an overall budget of budgetS still be
    // going when the next reset fires at resetS? resetS 0 = the map and
    // difficulty have no reset (normal 5-man): never.
    inline bool BudgetCrossesReset(std::int64_t nowS, std::int64_t budgetS, std::int64_t resetS)
    {
        return resetS > 0 && budgetS > 0 && resetS > nowS && nowS + budgetS > resetS;
    }

    // Did a run that ended at endS end inside the reset's exit window?
    inline bool IsResetExit(std::int64_t endS, std::int64_t resetS, std::int64_t windowS = kExitWindowS)
    {
        return resetS > 0 && endS >= resetS && endS - resetS <= windowS;
    }

    // The disable reason DcStrategyGate gives when a bot leaves the dungeon map.
    inline bool IsLeftDungeonReason(std::string_view reason)
    {
        return reason.find("Left the dungeon") != std::string_view::npos;
    }

    // "1h 05m" / "12m" / "45s": the start warning's countdown.
    inline std::string FormatSpan(std::int64_t s)
    {
        if (s < 0)
            s = 0;
        if (s < 60)
            return std::to_string(s) + "s";
        std::int64_t const h = s / 3600;
        std::int64_t const m = (s % 3600) / 60;
        std::string const mm = (m < 10 && h ? "0" : "") + std::to_string(m) + "m";
        return h ? std::to_string(h) + "h " + mm : mm;
    }

    // The `.dc test start` warning, or "" when the budget ends first. A warning,
    // never a refusal: a short scenario can finish well inside the window.
    inline std::string StartWarning(std::int64_t nowS, std::int64_t budgetS, std::int64_t resetS)
    {
        if (!BudgetCrossesReset(nowS, budgetS, resetS))
            return "";
        return "WARNING: the instance reset for this map and difficulty fires in " + FormatSpan(resetS - nowS) +
               ", inside this run's " + FormatSpan(budgetS) +
               " budget; the reset sends the party to the graveyard and ends the run as 'instance reset'.";
    }
}

#endif  // _PLAYERBOT_DCINSTANCERESET_H
