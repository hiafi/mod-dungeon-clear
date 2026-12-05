/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#include "TestRun/DcRaidTestProfile.h"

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
            p.wipeCap = 2;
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
}
