/*
 * mod-dungeon-bosses, Razorfen Kraul D3: Aggem Thorncurse (4424) and his Boar Spirits (6021), the pure, host-testable
 * part (no engine headers). Build spec docs/dungeons/razorfen-kraul-rework.md "Aggem Thorncurse" (S:413-548, Build spec
 * 527-548), rulings 13-16; handoff .agents/plans/razorfen-kraul-build/razorfen-kraul-build.HANDOFF.md section 3.5 D3
 * digest, 3.6, 3.8, 3.9 drill row 4 and section 10 (all s7 decisions A). Tested by
 * tests/razorfen_kraul_aggem_test.cpp; the DT side is apps/dbc-tools source/npcs/razorfen_kraul/aggem_thorncurse.py
 * (lib/test_razorfen_kraul_aggem.py pins the two together).
 *
 *   Spells          the WP's ids, inside kSpellsAggem (220550-220589)
 *   Tags            drill row 4's block (780-789): the same numbers G1's `razorfen-kraul-shapes` row 4 draws
 *   Tune            NH<> constants, one number per difficulty, straight from the Build spec
 *   ThornPctsFor    Thorncurse's percents by the carrier's gained stacks (heroic: a stack per 4 s, no cap)
 *   ResolveThorns   one 1 s thorn tick: the friends, the carriers themselves (heroic), the Boar Spirits, the lethal
 *                   thorn kills and the carriers each kill cleanses (heroic)
 *   StepContact     heroic spread: two ticks in a row of thorn damage curse a friend too
 *   BoarCycle       a boar's lane clock: mark, launch 2.5 s later, dazed 3 s at the end, next mark 8 s after the last
 *   BoarTaken       heroic: a boar takes 75% less from anything but thorns (the thorns' exact amount passes whole)
 *   PickStackBoar   the standing boar nearest the first carrier: the bots' Stack anchor
 *
 * Mirrored stock code (AGENTS.md credit rule): none (stock Aggem was one SmartAI row: Summon Boar Spirit 8286 every
 * 30 s; the Boar Spirit had no behavior).
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_AGGEM_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_AGGEM_LOGIC_H

#include "DungeonKitMath.h"
#include "RazorfenKraulRework.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <vector>

namespace RazorfenKraulAggem
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    // Every spell of this WP sits in this slice (RazorfenKraulRework.h; ids.yaml reservation `razorfen_kraul`).
    inline constexpr RazorfenKraulRework::IdSlice kSpellSlice = RazorfenKraulRework::kSpellsAggem;
    inline constexpr std::uint32_t kSlot = RazorfenKraulRework::BOSS_AGGEM;

    enum AggemSpells : std::uint32_t
    {
        SPELL_AG_THORNCURSE         = kSpellSlice.first + 0,    // 220550 the curse, 12 s (normal; Curse, SV 7460/855)
        SPELL_AG_THORNCURSE_H       = kSpellSlice.first + 1,    // 220551 heroic: never ends, a stack per 4 s (Curse)
        SPELL_AG_THORNS_FRIEND      = kSpellSlice.first + 2,    // 220552 a friend within 5 yd (script hit, Nature)
        SPELL_AG_THORNS_SELF        = kSpellSlice.first + 3,    // 220553 heroic: the carrier's own (script hit, Nature)
        SPELL_AG_THORNS_BOAR        = kSpellSlice.first + 4,    // 220554 a boar within 5 yd (script hit, Nature)
        SPELL_AG_SUMMON_CAST        = kSpellSlice.first + 5,    // 220555 Summon Boar Spirit, 1.5 s (8286's copy)
        SPELL_AG_WINDUP_LOOK        = kSpellSlice.first + 6,    // 220556 the boar's roar at its mark (SV 519, self)
        SPELL_AG_CHARGE_HIT         = kSpellSlice.first + 7,    // 220557 the lane's hit (resolve copy, Physical)
        SPELL_AG_CHARGE_LOOK        = kSpellSlice.first + 8,    // 220558 the charge streak on the boar (SV 867)
        SPELL_AG_DAZED              = kSpellSlice.first + 9,    // 220559 dazed 3 s at the lane's end (SV 399 state)
        SPELL_AG_HOOFBEATS          = kSpellSlice.first + 10,   // 220560 a charge's pulse (script hit, Nature)
        SPELL_AG_HOOF_LOOK          = kSpellSlice.first + 11,   // 220561 the ground shake at the end (SV 858)
        SPELL_AG_FREED_LOOK         = kSpellSlice.first + 12,   // 220562 a boar slain by thorns (SV 4343)
        SPELL_AG_SPIRIT_HIDE        = kSpellSlice.first + 13,   // 220563 heroic: the boar's 75% ward (shown, dummy)
        // 220564-220589 spare
    };
    inline constexpr std::uint32_t kSpellsUsed = 14;
    static_assert(SPELL_AG_SPIRIT_HIDE == kSpellSlice.first + kSpellsUsed - 1, "the spell count matches the list");
    static_assert(SPELL_AG_SPIRIT_HIDE <= kSpellSlice.last, "Aggem's spells must stay in his slice");

    // The carrier's curse per difficulty.
    constexpr std::uint32_t ThornSpell(bool heroic)
    {
        return heroic ? std::uint32_t(SPELL_AG_THORNCURSE_H) : std::uint32_t(SPELL_AG_THORNCURSE);
    }

    // Registry tags: drill row 4's block (handoff section 3.9, 780-789; G1's `razorfen-kraul-shapes` cycle 3 draws
    // 780-782 under the same numbers: kRfkTagAgThorns, kRfkTagAgLane, kRfkTagAgOnBoar in BM MechanicDrill.h).
    enum AggemTags : std::uint32_t
    {
        TAG_AG_THORNS       = 780,  // the bots' Spread on each carrier (SelfTrigger, no damage: the script ticks)
        TAG_AG_LANE         = 781,  // a boar's lane, 4 yd through a random player: 40% / 60% and Weakened
        TAG_AG_ON_BOAR      = 782,  // the carriers' Stack on the standing boar (eligibility: the curse)
        TAG_AG_SUMMON_BAR   = 783,  // the summon's cast-bar latch id (BarSpec.tag; never a registry shape)
    };
    inline constexpr std::uint32_t kTagFirst = 780;
    inline constexpr std::uint32_t kTagLast = 789;

    // Text groups (creature_text 4424, all new: he had none; S:519-521).
    enum AggemTexts : std::uint8_t
    {
        YELL_AG_AGGRO       = 0,    // "The thorns remember blood. Give them yours!"
        EMOTE_AG_CURSE      = 1,    // "%s curses $N with thorns!" (type 41)
        YELL_AG_THORN_KILL  = 2,    // "My thorns! On my own kin!"
        YELL_AG_DEATH       = 3,    // "Agamaggan... take me..."
    };
    inline constexpr std::uint8_t kTextCount = 4;

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (Build spec S:527-548; percents of the reference row: normal level 27 1,644 / 1,655, heroic 4,120 / 4,110)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarningFloorMs = 1500;     // rule 53: warnings at least 1.5 s

        // Thorncurse: first at 8 s, then every 20 s; one carrier, two from 50% (who also hurt each other). Normal:
        // 12 s, never the tank (the shared doc's one exemption). Heroic: anyone, never ends by itself.
        inline constexpr std::uint32_t kCurseFirstMs = 8000;
        inline constexpr std::uint32_t kCurseEveryMs = 20000;
        inline constexpr std::uint32_t kCurseNormalMs = 12000;     // the normal aura's duration (DT pins it)
        inline constexpr float kTwoCarriersBelowPct = 50.f;
        inline constexpr std::uint32_t kCurseRetryMs = 1000;       // rule 15: nobody to curse

        // The thorns: a 5 yd circle on each carrier, judged every second.
        inline constexpr float kThornYd = 5.f;
        inline constexpr float kThornZYd = 5.f;
        inline constexpr std::uint32_t kThornTickMs = 1000;
        inline constexpr NH<float> kFriendPct{ 8.f, 10.f };         // a friend in reach, per carrier per second
        inline constexpr NH<float> kBoarPct{ 20.f, 20.f };          // of the boar's own health, per carrier per second
        // Heroic stacks: one per 4 s from the curse (no cap: ruling 16); each adds these per second.
        inline constexpr std::uint32_t kStackEveryMs = 4000;
        inline constexpr float kFriendPerStackPct = 2.f;
        inline constexpr float kSelfPerStackPct = 1.f;
        inline constexpr float kBoarPerStackPct = 5.f;
        // The aura's counter shows 1 + the gained stacks (a debuff cannot show 0); the client caps it at 255 (rule 25),
        // a technical ceiling that is logged, never a design cap (rule 48).
        inline constexpr std::uint32_t kAuraStackCeiling = 255;
        // Heroic spread: a friend who takes thorn damage this many ticks in a row (2 s) is cursed too. No cap.
        inline constexpr std::uint32_t kSpreadTicks = 2;

        // Summon Boar Spirit: a 1.5 s bar (must land, not kickable), one at the pull and every 15 / 12 s; normal at
        // most 3 alive (retried each second at the cap), heroic no cap (a technical ceiling, logged).
        inline constexpr std::uint32_t kSummonCastMs = 1500;
        inline constexpr NH<std::uint32_t> kSummonEveryMs{ 15000, 12000 };
        inline constexpr std::uint32_t kBoarCapNormal = 3;
        inline constexpr std::uint32_t kBoarCeiling = 16;           // heroic: rule 48 (registry: 2 shapes a boar)
        inline constexpr std::uint32_t kSummonRetryMs = 1000;
        // "At the room's edge": a clean floor spot about this far from him (CleanSpot, W23), searched this far round.
        inline constexpr float kSummonRingYd = 18.f;
        inline constexpr float kSummonSearchYd = 10.f;

        // A boar's lane: first marked this long after it appears; 4 yd wide through a random player (the tank
        // included), 2.5 s, run to the lane's end (the room or the first wall: NAVMESH average 39 yd, p10 20 yd), then
        // dazed 3 s where it stopped; its next lane 8 s after the last one's mark.
        inline constexpr std::uint32_t kBoarFirstLaneMs = 2000;
        inline constexpr std::uint32_t kLaneWarnMs = 2500;
        inline constexpr std::uint32_t kLaneEveryMs = 8000;
        inline constexpr std::uint32_t kLaneRetryMs = 1000;
        inline constexpr std::uint32_t kDazeMs = 3000;
        inline constexpr float kLaneWidthYd = 4.f;
        inline constexpr float kLaneOverrunYd = 40.f;               // through the player to the wall
        inline constexpr float kLaneRayYd = 70.f;                   // the room's diagonal is 75 yd
        inline constexpr float kChargeSpeed = 24.f;                 // yd/s: a 39 yd lane takes 1.6 s
        inline constexpr NH<float> kLanePct{ 40.f, 60.f };          // plus Weakened
        // Hoofbeats: every charge's end, everyone in the fight, unavoidable, no Weakened.
        inline constexpr NH<float> kHoofPct{ 3.f, 5.f };

        // Heroic: a boar takes 75% less from anything but thorns.
        inline constexpr NH<float> kBoarOtherTakenPct{ 100.f, 25.f };

        // The bots: a Spread of 6 yd on each carrier (the thorns' 5 yd plus a step), re-registered every 2 s with a 4 s
        // warning (the Barthilas pattern: it never resolves, the script ticks the thorns); the carriers' Stack of 4 yd
        // on the standing boar (inside the 5 yd reach), from its arrival to its next mark.
        inline constexpr float kSpreadBotYd = kThornYd + 1.f;
        inline constexpr float kStackBotYd = kThornYd - 1.f;
        inline constexpr std::uint32_t kSpreadRefreshMs = 2000;
        inline constexpr std::uint32_t kSpreadWarnMs = 4000;

        // "My thorns! On my own kin!" at most once in this long.
        inline constexpr std::uint32_t kKillYellCooldownMs = 10000;

        static_assert(kLaneWarnMs >= kWarningFloorMs, "the lane's warning is at least 1.5 s (rule 53)");
        static_assert(kSummonCastMs >= kWarningFloorMs, "the summon's bar is at least 1.5 s (rule 53)");
        static_assert(kLaneEveryMs > kLaneWarnMs + kDazeMs, "a boar stands a while before its next lane");
        static_assert(kSpreadWarnMs > kSpreadRefreshMs, "the bots' Spread is replaced before it resolves");
        static_assert(kStackBotYd < kThornYd && kSpreadBotYd > kThornYd, "the bots' rings sit either side of 5 yd");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Thorncurse
    // ----------------------------------------------------------------------------------------------------------------

    // The stacks a heroic carrier has gained `elapsedMs` after its curse (0 on normal).
    constexpr std::uint32_t GainedStacks(bool heroic, std::uint64_t elapsedMs)
    {
        return heroic ? std::uint32_t(elapsedMs / Tune::kStackEveryMs) : 0u;
    }

    // The aura counter for `gained` stacks: 1 + gained, at most the client ceiling.
    constexpr std::uint32_t AuraCount(std::uint32_t gained)
    {
        return std::min<std::uint32_t>(gained + 1u, Tune::kAuraStackCeiling);
    }

    struct ThornPcts
    {
        float friendPct = 0.f;      // of the reference row, per second, to each friend in reach
        float selfPct = 0.f;        // of the reference row, per second, to the carrier (heroic)
        float boarPct = 0.f;        // of the boar's own maximum health, per second
    };

    constexpr ThornPcts ThornPctsFor(bool heroic, std::uint32_t gained)
    {
        ThornPcts p;
        p.friendPct = Tune::kFriendPct(heroic) + (heroic ? Tune::kFriendPerStackPct * float(gained) : 0.f);
        p.selfPct = heroic ? Tune::kSelfPerStackPct * float(gained) : 0.f;
        p.boarPct = Tune::kBoarPct(heroic) + (heroic ? Tune::kBoarPerStackPct * float(gained) : 0.f);
        return p;
    }

    // One carrier, two from 50% health.
    constexpr std::uint32_t CursesPerCast(float healthPct)
    {
        return healthPct < Tune::kTwoCarriersBelowPct ? 2u : 1u;
    }

    // A thorn tick's inputs: the fight's players (a carrier has `carrier` set) and the live boars.
    struct ThornPlayer
    {
        std::uint64_t id = 0;
        Vec2 at;
        float z = 0.f;
        bool carrier = false;
        std::uint32_t gained = 0;   // heroic stacks gained (carriers)
    };

    struct ThornBoar
    {
        std::uint64_t id = 0;
        Vec2 at;
        float z = 0.f;
        std::uint32_t health = 0;
        std::uint32_t maxHealth = 0;
    };

    enum class ThornKind : std::uint8_t
    {
        Friend,     // a friend (any other player, another carrier too) within 5 yd of a carrier
        Self,       // heroic: the carrier's own stacks
        Boar,       // a boar within 5 yd of a carrier
    };

    struct ThornHit
    {
        ThornKind kind = ThornKind::Friend;
        std::uint64_t target = 0;
        std::uint64_t carrier = 0;
        float pct = 0.f;            // Friend / Self: of the reference row (the script's RefFlatOn)
        std::uint32_t amount = 0;   // Boar: exact (pct of its maximum health, rounded up)
        bool lethal = false;        // Boar: this hit kills it (the tick's earlier hits counted)
    };

    struct ThornKill
    {
        std::uint64_t boar = 0;
        std::vector<std::uint64_t> carriers;    // every carrier whose thorns were on it this tick
    };

    struct ThornTick
    {
        std::vector<ThornHit> hits;
        std::vector<ThornKill> kills;           // boars the thorns killed this tick
        std::set<std::uint64_t> touched;        // non-carriers that took thorn damage this tick (heroic spread)
        std::set<std::uint64_t> cleansed;       // heroic: carriers a thorn kill cleanses
    };

    inline bool InThornReach(Vec2 a, float az, Vec2 b, float bz)
    {
        return DungeonKit::Distance(a, b) <= Tune::kThornYd && std::fabs(az - bz) <= Tune::kThornZYd;
    }

    // One tick (every kThornTickMs). Carriers in the order given; a boar already dead to this tick's earlier hits takes
    // no more. A thorn kill cleanses its carriers on heroic only (normal's curse ends on its own after 12 s).
    inline ThornTick ResolveThorns(bool heroic, std::vector<ThornPlayer> const& players,
        std::vector<ThornBoar> const& boars)
    {
        ThornTick out;
        std::vector<std::uint32_t> left;
        left.reserve(boars.size());
        for (ThornBoar const& b : boars)
            left.push_back(b.health);
        std::map<std::size_t, std::vector<std::uint64_t>> onBoar;

        for (ThornPlayer const& c : players)
        {
            if (!c.carrier)
                continue;
            ThornPcts const pcts = ThornPctsFor(heroic, c.gained);
            for (ThornPlayer const& p : players)
            {
                if (p.id == c.id || !InThornReach(c.at, c.z, p.at, p.z))
                    continue;
                out.hits.push_back({ ThornKind::Friend, p.id, c.id, pcts.friendPct, 0, false });
                if (!p.carrier)
                    out.touched.insert(p.id);
            }
            if (pcts.selfPct > 0.f)
                out.hits.push_back({ ThornKind::Self, c.id, c.id, pcts.selfPct, 0, false });
            for (std::size_t i = 0; i < boars.size(); ++i)
            {
                ThornBoar const& b = boars[i];
                if (left[i] == 0 || !InThornReach(c.at, c.z, b.at, b.z))
                    continue;
                auto const amount = std::uint32_t(std::ceil(double(b.maxHealth) * double(pcts.boarPct) / 100.0));
                bool const lethal = amount >= left[i];
                left[i] = lethal ? 0u : left[i] - amount;
                out.hits.push_back({ ThornKind::Boar, b.id, c.id, pcts.boarPct, amount, lethal });
                onBoar[i].push_back(c.id);
            }
        }
        for (std::size_t i = 0; i < boars.size(); ++i)
        {
            if (left[i] != 0 || boars[i].health == 0)
                continue;
            ThornKill kill{ boars[i].id, onBoar[i] };
            if (heroic)
                out.cleansed.insert(kill.carriers.begin(), kill.carriers.end());
            out.kills.push_back(std::move(kill));
        }
        return out;
    }

    // Heroic spread: the ticks in a row each non-carrier has taken thorn damage. Returns the players that reach
    // kSpreadTicks now (cursed by the caller); `inRow` keeps only this tick's touched players.
    inline std::vector<std::uint64_t> StepContact(std::map<std::uint64_t, std::uint32_t>& inRow,
        std::set<std::uint64_t> const& touched)
    {
        std::vector<std::uint64_t> spread;
        std::map<std::uint64_t, std::uint32_t> next;
        for (std::uint64_t id : touched)
        {
            auto const it = inRow.find(id);
            std::uint32_t const n = (it == inRow.end() ? 0u : it->second) + 1u;
            if (n >= Tune::kSpreadTicks)
                spread.push_back(id);
            else
                next[id] = n;
        }
        inRow = std::move(next);
        return spread;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Boar Spirits
    // ----------------------------------------------------------------------------------------------------------------

    // Normal: below the cap of 3; heroic: below the technical ceiling (logged when it holds a summon back).
    constexpr bool SummonAllowed(bool heroic, std::uint32_t alive)
    {
        return alive < (heroic ? Tune::kBoarCeiling : Tune::kBoarCapNormal);
    }

    // A boar's lane clock (ms on the boar's own clock).
    struct BoarCycle
    {
        static constexpr std::uint64_t FirstMark(std::uint64_t summonedAt)
        {
            return summonedAt + Tune::kBoarFirstLaneMs;
        }
        static constexpr std::uint64_t LaunchAt(std::uint64_t markAt)
        {
            return markAt + Tune::kLaneWarnMs;
        }
        static constexpr std::uint64_t DazeEnd(std::uint64_t arrivedAt)
        {
            return arrivedAt + Tune::kDazeMs;
        }
        // 8 s after the last mark, never inside the daze (a long run or a timed-out one).
        static constexpr std::uint64_t NextMark(std::uint64_t markAt, std::uint64_t arrivedAt)
        {
            return std::max(markAt + Tune::kLaneEveryMs, DazeEnd(arrivedAt));
        }
    };

    // Heroic: a boar takes 75% less from anything but thorns. `thornBudget` is the exact thorn damage the script has
    // announced and not yet seen land: that much of `damage` passes whole (and is used up), the rest is cut.
    inline std::uint32_t BoarTaken(bool heroic, std::uint32_t damage, std::uint32_t& thornBudget)
    {
        std::uint32_t const whole = std::min(damage, thornBudget);
        thornBudget -= whole;
        std::uint32_t const rest = damage - whole;
        float const pct = Tune::kBoarOtherTakenPct(heroic);
        auto const cut = std::uint32_t(std::lround(double(rest) * double(pct) / 100.0));
        return whole + cut;
    }

    // The bots' Stack anchor: the standing boar nearest the first carrier (none: nullopt).
    struct StackBoar
    {
        Vec2 at;
        bool standing = false;      // dazed or waiting for its next mark (not marking, not charging)
    };

    inline std::optional<std::size_t> PickStackBoar(std::vector<StackBoar> const& boars,
        std::vector<Vec2> const& carriers)
    {
        if (carriers.empty())
            return std::nullopt;
        std::optional<std::size_t> best;
        float bestYd = 0.f;
        for (std::size_t i = 0; i < boars.size(); ++i)
        {
            if (!boars[i].standing)
                continue;
            float const yd = DungeonKit::Distance(boars[i].at, carriers.front());
            if (!best || yd < bestYd)
            {
                best = i;
                bestYd = yd;
            }
        }
        return best;
    }

    // RB-17: a beat is never starved: max(due + period, now + period / 2).
    constexpr std::uint64_t NextBeat(std::uint64_t due, std::uint64_t now, std::uint64_t period)
    {
        return std::max(due + period, now + period / 2);
    }
}

#endif
