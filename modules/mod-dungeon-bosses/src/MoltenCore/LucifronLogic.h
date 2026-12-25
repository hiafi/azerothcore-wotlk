/*
 * mod-dungeon-bosses, Molten Core: Lucifron's pure rules and numbers (D1;
 * docs/dungeons/molten-core-lucifron-rework.md). No engine header: tests/mcore_lucifron_test.cpp includes it as it is.
 * The data twin is apps/dbc-tools/source/npcs/molten_core/lucifron.py (lib/test_mcore_lucifron.py pins both sides).
 *
 *   Curses      every 20 s, 1 per 4 players (heroic 1 per 3): Doom, Elements, Exhaustion, heroic Recklessness
 *   The party   a warrior, a mage, a priest (heroic: a rogue), kneeling until he sends them, every 60 s from 0:30
 *   Aiming      heroic: the warrior leaps at Exhaustion, the mage burns Elements, the rogue hunts Recklessness, the
 *               priest heals for more with every Doom ticking
 *
 * Numbers the design leaves open are marked "D1:" and listed as designer questions in the stage report.
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_LUCIFRON_LOGIC_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_LUCIFRON_LOGIC_H

#include "MoltenCoreRework.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <vector>

namespace McLucifron
{
    using namespace MoltenCoreRework;

    constexpr std::uint32_t kSlot = SLOT_LUCIFRON;

    // ----------------------------------------------------------------------------------------------------------------
    // Ids
    // ----------------------------------------------------------------------------------------------------------------

    enum Spell : std::uint32_t
    {
        SPELL_CURSE_OF_DOOM         = 224900,   // the 10 s fuse (Curse)
        SPELL_DOOM_HIT              = 224901,   // 80% when it ends
        SPELL_CURSE_OF_ELEMENTS     = 224902,   // every hit taken adds a Weakness stack (Curse)
        SPELL_CURSE_OF_ELEMENTS_TANK = 224903,  // the same on a tank: its own id for the bots' urgent dispel and swap
        SPELL_WEAKNESS              = 224904,   // +15% damage taken a stack, 5 at most; leaves with the curse
        SPELL_CURSE_OF_EXHAUSTION   = 224905,   // 60% slower (Curse)
        SPELL_CURSE_OF_RECKLESSNESS = 224906,   // heroic: +25% damage dealt and taken (Curse)
        SPELL_CURSE_ROUND           = 224907,   // his cast (look)
        SPELL_SHADOW_SHOCK          = 224908,   // 8% to the whole raid
        SPELL_BOUND                 = 224909,   // the captives kneel (look, and the bots' "leave it" mark)
        SPELL_EMPOWERED             = 224910,   // bound again while standing: +25% damage done
        SPELL_SENT                  = 224911,   // a captive is sent (look)
        SPELL_LEAP                  = 224912,   // the warrior's leap (look)
        SPELL_LEAP_HIT              = 224913,   // 60% within 8 yd (resolve copy)
        SPELL_KNOCKDOWN             = 224914,   // 2 s
        SPELL_THUNDER_CLAP          = 224915,   // the clap (look)
        SPELL_THUNDER_CLAP_HIT      = 224916,   // 15% and 20% slower attacks
        SPELL_FLAMESTRIKE           = 224917,   // the mage's 3 s bar (must land)
        SPELL_FLAMESTRIKE_HIT       = 224918,   // 50% within 8 yd (resolve copy)
        SPELL_FLAMESTRIKE_GROUND    = 224919,   // the burning ground (look, on a stalker)
        SPELL_FLAMESTRIKE_BURN      = 224920,   // 20% every 2 s (resolve copy)
        SPELL_HEAL                  = 224921,   // the priest's 2.5 s cast: the fight's one interrupt
        SPELL_HEAL_AMOUNT           = 224922,   // what it heals (script amount)
        SPELL_RENEW                 = 224923,   // on the warrior (Magic: a purge takes it)
        SPELL_HUNTED                = 224924,   // heroic: the player the rogue hunts
        SPELL_AMBUSH                = 224925,   // heroic: his opener, 60%
    };
    constexpr std::uint32_t kSpellFirst = 224900;
    constexpr std::uint32_t kSpellLast = 224925;

    enum Captive : std::uint32_t
    {
        NPC_CAPTIVE_WARRIOR         = 302265,
        NPC_CAPTIVE_MAGE            = 302266,
        NPC_CAPTIVE_PRIEST          = 302267,
        NPC_CAPTIVE_ROGUE           = 302268,   // heroic only
    };

    enum Tag : std::uint32_t
    {
        TAG_LEAP                    = 1620,
        TAG_FLAMESTRIKE             = 1621,
        TAG_FLAMESTRIKE_BURN        = 1622,
        TAG_EXHAUSTION              = 1623,     // bots: the others keep off a slowed player
        TAG_ROGUE                   = 1624,     // bots: the hunted player runs
        TAG_PARK                    = 1625,     // bots: the off tank holds the warrior apart
    };

    // creature_text groups of 12118 (rev_lucifron_molten_core.sql).
    enum Text : std::uint8_t
    {
        EMOTE_CURSES                = 0,
        EMOTE_SENT                  = 1,
        EMOTE_BOUND_ANEW            = 2,
        EMOTE_HUNTER                = 3,
    };

    inline constexpr char kCaptiveScript[] = "npc_mcore_lucifron_captive";

    // ----------------------------------------------------------------------------------------------------------------
    // Numbers (every percent is of the reference row)
    // ----------------------------------------------------------------------------------------------------------------

    struct Tune
    {
        // N3 Shadow Shock
        static constexpr std::uint32_t kShockFirstMs = 5000;
        static constexpr std::uint32_t kShockEveryMs = 5000;
        static constexpr float kShockPct = 8.f;
        static constexpr float kInspiredPct = 25.f;             // the brand of Koro (brands.py INSPIRE_DAMAGE_PCT)
        static constexpr float kRaidYd = 120.f;             // "the whole raid": the room and its doors
        // N1, H1 the curse round
        static constexpr std::uint32_t kCurseFirstMs = 15000;
        static constexpr std::uint32_t kCurseEveryMs = 20000;
        static constexpr std::uint32_t kCursePer = 4;
        static constexpr std::uint32_t kCursePerHeroic = 3;
        static constexpr std::uint32_t kDoomMs = 10000;
        static constexpr std::uint32_t kDoomSlackMs = 1000;     // the aura outlasts the fuse; the script's clock hits
        static constexpr float kDoomPct = 80.f;
        static constexpr std::uint32_t kCurseMs = 30000;        // Elements, Exhaustion, Recklessness
        static constexpr std::int32_t kWeaknessPct = 15;        // a stack
        static constexpr std::uint32_t kWeaknessMax = 5;
        static constexpr std::int32_t kExhaustionPct = 60;
        static constexpr std::int32_t kRecklessPct = 25;
        // N2 the bound party
        static constexpr std::uint32_t kWaveFirstMs = 30000;
        static constexpr std::uint32_t kWaveEveryMs = 60000;
        static constexpr float kEmpowerFactor = 1.25f;
        // N2a Heroic Leap (times from the moment he is sent)
        static constexpr std::uint32_t kLeapFirstMs = 6000;     // D1: the first uses are not in the design
        static constexpr std::uint32_t kLeapEveryMs = 12000;
        static constexpr std::uint32_t kLeapWarnMs = 3000;
        static constexpr std::uint32_t kLeapFlightMs = 1000;    // he leaves the ground this long before the landing
        static constexpr float kLeapYd = 8.f;
        static constexpr float kLeapPct = 60.f;
        static constexpr float kLeapSpeedZ = 14.f;
        static constexpr std::uint32_t kKnockdownMs = 2000;
        // N2b Thunder Clap
        static constexpr std::uint32_t kClapFirstMs = 4000;     // D1
        static constexpr std::uint32_t kClapEveryMs = 8000;
        static constexpr float kClapYd = 8.f;
        static constexpr float kClapPct = 15.f;
        static constexpr std::int32_t kClapSlowPct = 20;
        static constexpr std::uint32_t kClapSlowMs = 8000;      // D1: until the next clap
        // N2c Flamestrike
        static constexpr std::uint32_t kStrikeFirstMs = 3000;   // D1
        static constexpr std::uint32_t kStrikeEveryMs = 8000;
        static constexpr std::uint32_t kStrikeCastMs = 3000;
        static constexpr float kStrikeYd = 8.f;
        static constexpr float kStrikePct = 50.f;
        static constexpr std::uint32_t kBurnMs = 8000;
        static constexpr std::uint32_t kBurnTickMs = 2000;
        static constexpr std::uint32_t kBurnGraceMs = 1000;     // the ground burns this long after the hit
        static constexpr float kBurnPct = 20.f;
        // N2d Heal, Renew
        static constexpr std::uint32_t kHealFirstMs = 5000;     // D1
        static constexpr std::uint32_t kHealEveryMs = 8000;
        static constexpr std::uint32_t kHealCastMs = 2500;
        static constexpr std::uint32_t kHealPct = 5;
        static constexpr std::uint32_t kHealPctPerDoom = 5;     // heroic
        static constexpr std::uint32_t kRenewMs = 15000;        // D1: the design names no numbers for it
        static constexpr std::uint32_t kRenewTickMs = 3000;
        static constexpr std::uint32_t kRenewPct = 2;           // of the warrior's health a tick
        // H6 the rogue
        static constexpr std::uint32_t kHuntTellMs = 3000;      // D1: the ladder's time for a 60% hit
        static constexpr float kAmbushPct = 60.f;
        static constexpr std::uint32_t kAmbushGapMs = 10000;    // D1: never two openers closer than this
        static constexpr float kRogueSpeed = 6.f;               // D1: a player runs 7, an Exhausted one 2.8
        static constexpr float kRogueReachYd = 2.f;
        static constexpr float kRogueFleeYd = 8.f;
        static constexpr float kAmbushBehindYd = 2.f;
        // bots
        static constexpr std::uint32_t kDoomUrgentMs = 7000;
        static constexpr float kApartYd = 8.f;                  // the others keep this far off a slowed player
        static constexpr std::uint32_t kApartWindowMs = 2000;
        static constexpr float kParkYd = 5.f;
        static constexpr std::uint32_t kParkMs = 60000;
    };

    // The first due time after `now` on the grid due, due + every, ...
    constexpr std::uint32_t NextDue(std::uint32_t due, std::uint32_t every, std::uint32_t now)
    {
        if (!every || now < due)
            return due;
        return due + ((now - due) / every + 1) * every;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The captives
    // ----------------------------------------------------------------------------------------------------------------

    enum Kind : std::uint8_t
    {
        KIND_WARRIOR,
        KIND_MAGE,
        KIND_PRIEST,
        KIND_ROGUE,
        KIND_COUNT
    };

    struct CaptiveRow
    {
        char const* key;
        std::uint32_t entry;
        std::uint32_t healthPerPlayer;
        // The bots' kill order (Lucifron is 0; the highest goes first).
        std::int8_t priority;
        std::int8_t heroicPriority;
        // Where he kneels: along the walls of the pocket Lucifron looks out of, 12 to 34 yd from his spawn and 4 yd or
        // more off the rock (user 2026-12-24).
        float x;
        float y;
        bool heroicOnly;
        bool still;             // no threat table: he stands where he is and casts
    };

    inline constexpr std::array<CaptiveRow, KIND_COUNT> kCaptives{ {
        { "warrior", NPC_CAPTIVE_WARRIOR, 12000, 1, 1, 931.f, -918.f, false, false },
        { "mage", NPC_CAPTIVE_MAGE, 7000, 2, 2, 946.f, -926.5f, false, true },
        { "priest", NPC_CAPTIVE_PRIEST, 6000, 3, 4, 931.f, -938.f, false, true },
        { "rogue", NPC_CAPTIVE_ROGUE, 7000, 3, 3, 943.f, -945.f, true, false },
    } };

    // Where he stands: `creature` guid 56605 (rev_lucifron_spot_molten_core.sql), the end of a pocket, facing out.
    constexpr float kHomeX = 918.69f;
    constexpr float kHomeY = -922.56f;
    // The search for the floor starts 4 yd above this: over the highest captive's floor (-183.5), the lowest is -188.6.
    constexpr float kFloorZ = -183.f;

    // Where the bots' off tank holds the warrior: 34 yd from Lucifron, in the wide part of the room, out of a
    // Thunder Clap's reach of his melee.
    constexpr float kWarriorTankX = 949.f;
    constexpr float kWarriorTankY = -937.f;

    constexpr std::uint32_t CaptiveCount(bool heroic)
    {
        return heroic ? 4 : 3;
    }

    constexpr bool Joins(Kind k, bool heroic)
    {
        return k < KIND_COUNT && (heroic || !kCaptives[k].heroicOnly);
    }

    constexpr Kind KindOf(std::uint32_t entry)
    {
        for (std::uint8_t k = 0; k < KIND_COUNT; ++k)
            if (kCaptives[k].entry == entry)
                return Kind(k);
        return KIND_COUNT;
    }

    constexpr std::int8_t KillPriority(Kind k, bool heroic)
    {
        return heroic ? kCaptives[k].heroicPriority : kCaptives[k].priority;
    }

    constexpr std::uint32_t PartyHealthPerPlayer(bool heroic)
    {
        std::uint32_t sum = 0;
        for (std::uint8_t k = 0; k < KIND_COUNT; ++k)
            if (Joins(Kind(k), heroic))
                sum += kCaptives[k].healthPerPlayer;
        return sum;
    }

    // What he or a captive hits for: a captive who stood when the next wave was sent hits a quarter harder (once, never
    // stacking), and the brand of Koro Inspires whoever is near a standard.
    constexpr float HitPct(float pct, bool empowered, bool inspired)
    {
        return pct * (empowered ? Tune::kEmpowerFactor : 1.f) * (inspired ? 1.f + Tune::kInspiredPct / 100.f : 1.f);
    }

    // N2d, H5: the Heal's percent of its target's health.
    constexpr std::uint32_t HealPct(bool heroic, std::uint32_t dooms)
    {
        return Tune::kHealPct + (heroic ? Tune::kHealPctPerDoom * dooms : 0);
    }

    // The most hurt by percent; nullopt for an empty list. Ties go to the first.
    inline std::optional<std::size_t> MostHurt(std::vector<float> const& pcts)
    {
        if (pcts.empty())
            return std::nullopt;
        return std::size_t(std::min_element(pcts.begin(), pcts.end()) - pcts.begin());
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The curses
    // ----------------------------------------------------------------------------------------------------------------

    enum Curse : std::uint8_t
    {
        CURSE_DOOM,
        CURSE_ELEMENTS,
        CURSE_EXHAUSTION,
        CURSE_RECKLESSNESS,     // heroic
        CURSE_COUNT
    };

    inline constexpr std::array<char const*, CURSE_COUNT> kCurseKeys{ { "doom", "elements", "exhaustion",
        "recklessness" } };

    constexpr std::uint32_t CurseKinds(bool heroic)
    {
        return heroic ? 4 : 3;
    }

    constexpr std::uint32_t CursePer(bool heroic)
    {
        return heroic ? Tune::kCursePerHeroic : Tune::kCursePer;
    }

    // The curse a picked player gets: at random among those they do not carry (`carried`: bit per Curse); one who
    // carries them all gets any of them fresh. `rand(n)` returns [0, n).
    template <class Rand>
    Curse PickCurse(std::uint32_t carried, bool heroic, Rand&& rand)
    {
        std::vector<Curse> open;
        for (std::uint32_t c = 0; c < CurseKinds(heroic); ++c)
            if (!(carried & (1u << c)))
                open.push_back(Curse(c));
        if (open.empty())
            return Curse(rand(CurseKinds(heroic)) % CurseKinds(heroic));
        return open[rand(std::uint32_t(open.size())) % open.size()];
    }

    // Weakness after `hits` more hits.
    constexpr std::uint32_t WeaknessAfter(std::uint32_t stacks, std::uint32_t hits)
    {
        return std::min(Tune::kWeaknessMax, stacks + std::min(hits, Tune::kWeaknessMax));
    }

    // What a hit of `pct` does to a bearer with `weakness` stacks and (heroic) Recklessness, in percent.
    constexpr float TakenPct(float pct, std::uint32_t weakness, bool reckless)
    {
        float const weak = 1.f + float(Tune::kWeaknessPct * std::int32_t(weakness)) / 100.f;
        return pct * weak * (reckless ? 1.f + float(Tune::kRecklessPct) / 100.f : 1.f);
    }

    // One Doom: the script's clock owns the hit, the aura only shows it (and is what a curse removal takes).
    enum class DoomStep : std::uint8_t
    {
        Ticking,
        Lifted,         // gone before its time: removed, or the bearer died
        Lands
    };

    constexpr DoomStep StepDoom(bool auraThere, std::uint32_t nowMs, std::uint32_t dueMs)
    {
        if (nowMs >= dueMs)
            return DoomStep::Lands;
        return auraThere ? DoomStep::Ticking : DoomStep::Lifted;
    }

    // Hits taken by the bearers of Elements, noted by the damage hook and applied by the fight's update (rule 11).
    class HitQueue
    {
    public:
        void Note(std::uint64_t player) { ++_hits[player]; }

        std::map<std::uint64_t, std::uint32_t> Take()
        {
            std::map<std::uint64_t, std::uint32_t> out;
            out.swap(_hits);
            return out;
        }

        bool Empty() const { return _hits.empty(); }

    private:
        std::map<std::uint64_t, std::uint32_t> _hits;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // The bots' dispel order
    // ----------------------------------------------------------------------------------------------------------------

    constexpr std::uint32_t kNever = std::numeric_limits<std::uint32_t>::max();

    // Milliseconds until each hunter looks for its curse again (kNever: it is not out).
    struct HuntClocks
    {
        std::uint32_t elementsMs = kNever;          // the mage's next Flamestrike
        std::uint32_t exhaustionMs = kNever;        // the warrior's next Leap
        std::uint32_t recklessnessMs = kNever;      // the rogue: 0 while he hunts
    };

    using DispelRanks = std::array<std::uint8_t, CURSE_COUNT>;

    constexpr std::uint8_t kDoomRank = 5;

    // Priorities by Curse (higher first): Doom before all, then on heroic who is hunted next; those nobody hunts, and
    // every one of them on normal, share the last rank.
    inline DispelRanks RanksFor(bool heroic, HuntClocks const& clocks)
    {
        DispelRanks ranks{ { kDoomRank, 1, 1, 1 } };
        if (!heroic)
            return ranks;
        std::array<std::pair<std::uint32_t, Curse>, 3> order{ { { clocks.recklessnessMs, CURSE_RECKLESSNESS },
            { clocks.exhaustionMs, CURSE_EXHAUSTION }, { clocks.elementsMs, CURSE_ELEMENTS } } };
        std::stable_sort(order.begin(), order.end(), [](auto const& a, auto const& b) { return a.first < b.first; });
        std::uint8_t rank = 4;
        for (auto const& [ms, curse] : order)
            if (ms != kNever)
                ranks[curse] = rank--;
        return ranks;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The rogue's pick (H6, H7)
    // ----------------------------------------------------------------------------------------------------------------

    struct Prey
    {
        std::uint64_t id = 0;
        float healthPct = 100.f;
        bool reckless = false;
    };

    // The bearer of Recklessness with the least health, else anyone at random; 0: nobody.
    template <class Rand>
    std::uint64_t PickPrey(std::vector<Prey> const& prey, Rand&& rand)
    {
        Prey const* best = nullptr;
        for (Prey const& p : prey)
            if (p.reckless && (!best || p.healthPct < best->healthPct))
                best = &p;
        if (best)
            return best->id;
        return prey.empty() ? 0 : prey[rand(std::uint32_t(prey.size())) % prey.size()].id;
    }
}

#endif
