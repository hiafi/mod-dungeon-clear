/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "TestRun/DcRaidTestProfile.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>

namespace DcRaidTestProfile
{
    namespace
    {
        namespace Z = DcZulGurub;

        // BossRosterRegistry::ObjectiveEntry, spelled here so this file stays engine-free (pinned equal by the
        // roster test).
        constexpr std::uint32_t Objective(std::uint32_t seq) { return 0x4F000000u | seq; }

        constexpr std::array<Z::Encounter, 10> kZulGurubEncounters{ {
            { "jeklik",    Z::SLOT_JEKLIK,    Z::NPC_JEKLIK,   0, { Z::NPC_JEKLIK, 0, 0, 0 } },
            { "venoxis",   Z::SLOT_VENOXIS,   Z::NPC_VENOXIS,  0, { Z::NPC_VENOXIS, 0, 0, 0 } },
            { "marli",     Z::SLOT_MARLI,     Z::NPC_MARLI,    0, { Z::NPC_MARLI, 0, 0, 0 } },
            { "arlokk",    Z::SLOT_ARLOKK,    Z::NPC_ARLOKK,   0, { Z::NPC_ARLOKK, 0, 0, 0 } },
            { "thekal",    Z::SLOT_THEKAL,    Z::NPC_THEKAL,   0, { Z::NPC_THEKAL, 0, 0, 0 } },
            { "hakkar",    Z::SLOT_HAKKAR,    Z::NPC_HAKKAR,   0, { Z::NPC_HAKKAR, 0, 0, 0 } },
            { "mandokir",  Z::SLOT_MANDOKIR,  Z::NPC_MANDOKIR, 0, { Z::NPC_MANDOKIR, 0, 0, 0 } },
            { "jindo",     Z::SLOT_JINDO,     Z::NPC_JINDO,    0, { Z::NPC_JINDO, 0, 0, 0 } },
            { "gahzranka", Z::SLOT_GAHZRANKA, Objective(Z::OBJ_GAHZRANKA), Z::SUMMON_GAHZRANKA,
              { Z::NPC_GAHZRANKA, 0, 0, 0 } },
            { "edge",      Z::SLOT_EDGE,      Objective(Z::OBJ_EDGE), Z::SUMMON_EDGE,
              { Z::NPC_GRILEK, Z::NPC_HAZZARAH, Z::NPC_RENATAKI, Z::NPC_WUSHOOLAY } },
        } };

        Profile const kZulGurub = [] {
            Profile p;
            p.mapId = Z::MAP_ID;
            p.defaultSize = 20;
            p.gearIlvlNormal = 66;
            p.gearIlvlHeroic = 76;
            p.gearQuality = 4;
            p.resetHourUtc = 4;
            p.wipeCap = 0;              // the deferral below replaces the cap (user 2026-12-06)
            p.deferOnWipe = true;
            p.attemptsPerBoss = 2;      // the first pull plus one retry
            p.finalBossEntry = Z::NPC_HAKKAR;
            p.killTailMs = 3000;
            p.testHealthDataId = Z::DATA_TEST_HEALTH;
            p.summonDataId = Z::DATA_SUMMON;
            p.summonByGm = Z::SUMMON_BY_GM;
            p.summonNearYd = 80.f;
            p.healthConfKey = "DungeonClear.TestRun.ZulGurub.TestHealth";
            p.encounters = kZulGurubEncounters.data();
            p.encounterCount = kZulGurubEncounters.size();
            return p;
        }();

        constexpr std::uint64_t kDay = 24 * 3600;
    }

    Profile const* Find(std::uint32_t mapId)
    {
        return mapId == kZulGurub.mapId ? &kZulGurub : nullptr;
    }

    DcZulGurub::Encounter const* EncounterOf(Profile const& p, std::uint32_t entry)
    {
        if (entry == 0)
            return nullptr;
        for (std::size_t i = 0; i < p.encounterCount; ++i)
        {
            DcZulGurub::Encounter const& e = p.encounters[i];
            if (e.entry == entry)
                return &e;
            for (std::uint32_t body : e.bodies)
                if (body && body == entry)
                    return &e;
        }
        return nullptr;
    }

    DcZulGurub::Encounter const* EncounterByKey(Profile const& p, std::string_view key)
    {
        for (std::size_t i = 0; i < p.encounterCount; ++i)
            if (p.encounters[i].key == key)
                return &p.encounters[i];
        return nullptr;
    }

    DcTestComp::Quota RaidQuota(std::size_t size)
    {
        if (size < DcTestComp::kMinPartySize)
            size = DcTestComp::kMinPartySize;
        if (size > DcTestComp::kMaxPartySize)
            size = DcTestComp::kMaxPartySize;

        DcTestComp::Quota q{};
        q.tanks = size < 10 ? 1 : size < 30 ? 2 : 3;
        q.healers = (size + 2) / 5;
        if (q.healers == 0)
            q.healers = 1;
        while (q.tanks + q.healers > size)
            q.healers > 1 ? --q.healers : --q.tanks;
        q.dps = size - q.tanks - q.healers;
        return q;
    }

    DcTestGearTiers::Spec DefaultGear(Profile const& p, bool heroic, DcTestGearTiers::Spec requested)
    {
        if (requested.ilvl == 0)
            requested.ilvl = static_cast<std::int32_t>(heroic ? p.gearIlvlHeroic : p.gearIlvlNormal);
        if (requested.quality == 0)
            requested.quality = p.gearQuality;
        return requested;
    }

    std::uint64_t NextDailyResetS(std::uint64_t nowS, std::uint32_t hourUtc)
    {
        std::uint64_t const offset = static_cast<std::uint64_t>(hourUtc % 24) * 3600;
        std::uint64_t const today = nowS / kDay * kDay + offset;
        return today > nowS ? today : today + kDay;
    }

    bool IsWeeklyReset(std::uint64_t resetS)
    {
        return (resetS / kDay) % 7 == 2;  // 1970-01-01 was a Thursday: day 2 is a Saturday
    }

    namespace
    {
        std::string Span(std::uint64_t s)
        {
            std::uint64_t const h = s / 3600;
            std::uint64_t const m = (s % 3600) / 60;
            if (h == 0)
                return std::to_string(m) + "m";
            return std::to_string(h) + "h " + (m < 10 ? "0" : "") + std::to_string(m) + "m";
        }
    }

    std::string ResetRefusal(std::uint64_t nowS, std::uint64_t budgetS, std::uint32_t hourUtc)
    {
        std::uint64_t const next = NextDailyResetS(nowS, hourUtc);
        if (budgetS == 0 || nowS + budgetS <= next)
            return "";
        std::string const which = IsWeeklyReset(next) ? "the weekly reset (Saturday " : "the daily reset (";
        return "its " + Span(budgetS) + " budget would cross " + which + std::to_string(hourUtc % 24) +
               ":00 UTC) in " + Span(next - nowS) + " (Df-33: runs never span a reset); start after it";
    }

    std::map<std::string, std::uint32_t> ParseHealthTable(Profile const& p, std::string_view text,
                                                          std::string* err)
    {
        std::map<std::string, std::uint32_t> out;
        auto isSep = [](char c) { return c == ' ' || c == ',' || c == ';' || c == '\t'; };
        std::size_t i = 0;
        while (i < text.size())
        {
            while (i < text.size() && isSep(text[i]))
                ++i;
            std::size_t const start = i;
            while (i < text.size() && !isSep(text[i]))
                ++i;
            if (start == i)
                break;
            std::string_view const pair = text.substr(start, i - start);
            std::size_t const eq = pair.find_first_of("=:");
            std::string key(pair.substr(0, eq == std::string_view::npos ? pair.size() : eq));
            for (char& c : key)
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            std::uint32_t pct = 0;
            bool ok = eq != std::string_view::npos && eq + 1 < pair.size();
            if (ok)
            {
                std::string const num(pair.substr(eq + 1));
                char* end = nullptr;
                unsigned long const v = std::strtoul(num.c_str(), &end, 10);
                ok = end && *end == '\0' && v >= 1 && v <= 100;
                pct = static_cast<std::uint32_t>(v);
            }
            if (ok && !EncounterByKey(p, key))
                ok = false;
            if (!ok)
            {
                if (err)
                    *err += (err->empty() ? "" : ", ") + std::string(pair);
                continue;
            }
            out[key] = pct;
        }
        return out;
    }

    std::uint32_t HealthFor(std::map<std::string, std::uint32_t> const& table, std::string_view key,
                            std::uint32_t runOverride)
    {
        std::uint32_t pct = runOverride;
        if (pct == 0)
            if (auto const it = table.find(std::string(key)); it != table.end())
                pct = it->second;
        return pct >= 1 && pct <= 99 ? pct : 0;
    }

    std::uint32_t ArmValue(std::uint32_t want, std::uint32_t slotState, bool anyFightLive, std::uint32_t armedNow)
    {
        if (anyFightLive || slotState == DcZulGurub::STATE_IN_PROGRESS || slotState == DcZulGurub::STATE_DONE)
            return 0;
        if (want >= 1 && want <= 99)
            return armedNow == want ? 0 : want;
        // Full health wanted: clear a knob a previous boss or a GM left armed.
        return armedNow != 0 ? 100 : 0;
    }

    bool SummonDue(std::uint32_t slotState, bool bodyAlive, bool tankNear, bool groundClear)
    {
        bool const idle = slotState == DcZulGurub::STATE_NOT_STARTED || slotState == DcZulGurub::STATE_FAIL;
        return idle && !bodyAlive && tankNear && groundClear;
    }

    bool AttemptEnded(std::uint32_t before, std::uint32_t after)
    {
        return before == DcZulGurub::STATE_IN_PROGRESS &&
               (after == DcZulGurub::STATE_NOT_STARTED || after == DcZulGurub::STATE_FAIL);
    }

    bool WipeCapHit(std::uint32_t wipes, std::uint32_t cap)
    {
        return cap != 0 && wipes >= cap;
    }

    bool IsFinal(Profile const& p, std::size_t i)
    {
        return p.finalBossEntry != 0 && i < p.encounterCount && p.encounters[i].entry == p.finalBossEntry;
    }

    Disposition DispositionOf(Profile const& p, std::vector<BossProgress> const& prog, std::size_t i)
    {
        if (i >= prog.size())
            return Disposition::Open;
        BossProgress const& me = prog[i];
        if (me.killed)
            return Disposition::Killed;
        if (me.skipped)
            return Disposition::Skipped;
        std::uint32_t const cap = p.attemptsPerBoss;
        if (cap != 0 && me.wipes >= cap)
            return Disposition::GivenUp;
        bool const isFinal = IsFinal(p, i);
        for (std::size_t j = 0; j < prog.size(); ++j)
        {
            if (j == i || IsFinal(p, j) || prog[j].killed || prog[j].skipped || (cap != 0 && prog[j].wipes >= cap))
                continue;
            // j is a non-final boss with an attempt left.
            if (isFinal)
                return Disposition::Held;
            if (prog[j].wipes < me.wipes)
                return Disposition::Deferred;
        }
        return Disposition::Open;
    }

    bool SkipNow(Disposition d)
    {
        return d == Disposition::Deferred || d == Disposition::Held || d == Disposition::GivenUp ||
               d == Disposition::Skipped;
    }

    bool DeferRunOver(Profile const& p, std::vector<BossProgress> const& prog)
    {
        bool everyResolved = true;
        for (std::size_t i = 0; i < prog.size(); ++i)
        {
            Disposition const d = DispositionOf(p, prog, i);
            if (IsFinal(p, i) && d == Disposition::GivenUp)
                return true;
            if (d != Disposition::Killed && d != Disposition::GivenUp && d != Disposition::Skipped)
                everyResolved = false;
        }
        return everyResolved;
    }

    bool AllKilled(std::vector<BossProgress> const& prog)
    {
        for (BossProgress const& b : prog)
            if (!b.killed && !b.skipped)
                return false;
        return true;
    }

    bool DeferEndNow(Profile const& p, std::vector<BossProgress> const& prog)
    {
        if (!DeferRunOver(p, prog))
            return false;
        for (std::size_t i = 0; i < prog.size(); ++i)
            if (IsFinal(p, i) && !prog[i].skipped)
                return !prog[i].killed;
        return !AllKilled(prog);
    }

    namespace
    {
        std::string Count(std::uint32_t n, char const* what)
        {
            return std::to_string(n) + " " + what + (n == 1 ? "" : "s");
        }
    }

    std::string NotKilledReason(Profile const& p, std::vector<BossProgress> const& prog)
    {
        std::string out;
        for (std::size_t i = 0; i < prog.size() && i < p.encounterCount; ++i)
        {
            if (prog[i].killed || prog[i].skipped)
                continue;
            out += (out.empty() ? "not killed: " : ", ") + std::string(p.encounters[i].key) + " (" +
                   (prog[i].wipes ? Count(prog[i].wipes, "wipe") : std::string("not tried")) + ")";
        }
        return out;
    }

    std::string Summary(Profile const& p, std::vector<BossProgress> const& prog)
    {
        std::string out;
        for (std::size_t i = 0; i < prog.size() && i < p.encounterCount; ++i)
        {
            std::uint32_t const attempts = prog[i].wipes + (prog[i].killed ? 1 : 0);
            if (prog[i].skipped && !prog[i].killed)
            {
                out += (out.empty() ? "" : ", ") + std::string(p.encounters[i].key) + " skipped";
                continue;
            }
            out += (out.empty() ? "" : ", ") + std::string(p.encounters[i].key) +
                   (prog[i].killed ? " killed (" : " not killed (") + Count(attempts, "attempt") + ")";
        }
        return out;
    }

    char const* DispositionName(Disposition d)
    {
        switch (d)
        {
            case Disposition::Open:     return "open";
            case Disposition::Deferred: return "deferred";
            case Disposition::Held:     return "held";
            case Disposition::GivenUp:  return "given up";
            case Disposition::Killed:   return "killed";
            case Disposition::Skipped:  return "skipped";
        }
        return "?";
    }

    bool MovesRaidAway(Disposition was, Disposition now)
    {
        return was != now && (now == Disposition::Deferred || now == Disposition::GivenUp);
    }

    std::uint32_t FullWipeRecoveryCap(Profile const& p)
    {
        return p.attemptsPerBoss * static_cast<std::uint32_t>(p.encounterCount);
    }

    bool FullWipeRecoverable(Profile const& p, std::vector<BossProgress> const& prog, std::uint32_t recoveries)
    {
        return p.deferOnWipe && prog.size() == p.encounterCount && recoveries < FullWipeRecoveryCap(p) &&
               !DeferRunOver(p, prog);
    }

    FullWipeAction FullWipeDecide(bool recoverable, bool anyFightLive, std::uint32_t wipedForMs,
                                  std::uint32_t maxWaitMs)
    {
        if (!recoverable)
            return FullWipeAction::None;
        if (anyFightLive && wipedForMs < maxWaitMs)
            return FullWipeAction::Wait;
        return FullWipeAction::Recover;
    }

    MoveOffAction MoveOffStep(PendingMove& m, std::string const& key, char const* why, bool anyFightLive)
    {
        if (!key.empty() && m.key.empty())
        {
            m.key = key;
            m.why = why ? why : "";
            m.waitLogged = false;
        }
        if (m.key.empty())
            return MoveOffAction::None;
        if (!anyFightLive)
            return MoveOffAction::Move;
        if (m.waitLogged)
            return MoveOffAction::Wait;
        m.waitLogged = true;
        return MoveOffAction::WaitFirst;
    }

    std::string ValidKeys(Profile const& p)
    {
        std::string out;
        for (std::size_t i = 0; i < p.encounterCount; ++i)
            out += (out.empty() ? "" : " ") + std::string(p.encounters[i].key);
        return out;
    }

    bool ParseSkipList(Profile const& p, std::string_view text, std::vector<std::size_t>* out, std::string* err)
    {
        std::vector<bool> picked(p.encounterCount, false);
        std::size_t i = 0;
        do
        {
            std::size_t const comma = text.find(',', i);
            std::string_view const part = text.substr(i, comma == std::string_view::npos ? text.size() - i : comma - i);
            std::string key(part);
            for (char& c : key)
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            std::size_t idx = p.encounterCount;
            for (std::size_t e = 0; e < p.encounterCount; ++e)
                if (p.encounters[e].key == key)
                    idx = e;
            if (idx == p.encounterCount)
            {
                if (err)
                    *err = (key.empty() ? std::string("an empty boss name") : "unknown boss '" + key + "'") +
                           " in skip= (valid: " + ValidKeys(p) + ")";
                return false;
            }
            picked[idx] = true;
            i = comma == std::string_view::npos ? text.size() + 1 : comma + 1;
        } while (i <= text.size());
        if (p.encounterCount && std::find(picked.begin(), picked.end(), false) == picked.end())
        {
            if (err)
                *err = "skip= lists every boss (" + ValidKeys(p) + "): nothing left to fight, leave at least one out";
            return false;
        }
        if (out)
        {
            out->clear();
            for (std::size_t e = 0; e < p.encounterCount; ++e)
                if (picked[e])
                    out->push_back(e);
        }
        return true;
    }
}
