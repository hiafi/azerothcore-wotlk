/*
 * mod-dungeon-bosses, Uldaman D8: the Stone Keepers (4857 x4) and the trial controller (301250), the pure,
 * host-testable part (no engine headers; tests/uldaman_keepers_test.cpp). Their spell ids (UldamanRework.h
 * kSpellsStoneKeepers, 215030-215069; 215030 the trial's credit), the creature and text ids, the registry tags (the
 * drill's block 100-109, LESSONS A.3 #4: G2 writes drill row 9 against this table), the tuning (`namespace Tune`, rule
 * 24) and the rules a host test pins: the powers by spawn, the heir (the nearest sleeper to the corpse, a tie within 1
 * yd to the stock chain order), the heir's powers and cores, the beats (one cast at a time, RB-17), the Boulder's
 * split, the Restless Ring's pedestal clocks, the respawn route and the trial's end.
 *
 * Build spec: SP 2142-2372 (SK0-SK6, Build spec 2309), rulings 4, 27, 28, 29, 36; handoff section 3.5 row D8, rules
 * 1-47 and the kick and dispel table (no kick, no dispel), sections 3.6, 3.8 (the upper hall within 33 yd), 3.9 row 9,
 * 3.10, s7 #5 A, #10 A, #11 A, #17 A, #25 A, #26 (j) A, #29 A, section 10. Health is UldamanRework.h Health: never
 * restated here.
 *
 * No stock code is mirrored: the four per-guid SmartAI blocks (Trample 5568, Self Destruct 9874, the chain of SetData
 * (1, 1), the door and data id 1 at every death) are dropped by rev_stone_keepers_uldaman.sql; the stock altar spell
 * script 11568 (FindNearestCreature(4857) -> AI()->SetData(1, 1)) and Stoned's AuraScript are kept and called as they
 * are (rule 41).
 */

#ifndef MOD_DUNGEON_BOSSES_ULDAMAN_STONEKEEPERS_LOGIC_H
#define MOD_DUNGEON_BOSSES_ULDAMAN_STONEKEEPERS_LOGIC_H

#include "DungeonKitMath.h"
#include "UldamanRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace UldamanKeepers
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;
    using UldamanRework::kKeeperChainOrder;
    using UldamanRework::kKeeperCount;
    using UldamanRework::kKeeperSpawns;
    using UldamanRework::kSpellsStoneKeepers;
    using UldamanRework::kWarningFloorMs;

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (apps/dbc-tools source/npcs/uldaman/stone_keepers.py; lib/test_uldaman_keepers.py pins each id and name)
    // ----------------------------------------------------------------------------------------------------------------
    enum StoneKeepersSpells : std::uint32_t
    {
        SPELL_TRIAL_CREDIT          = 215030,   // encounter 1115 / 1123's credit: a DUMMY never cast (the instance)
        // 215031: spare (the sleepers' Stoned moved to the shared slice as 214721, F-2e: SPELL_DORMANT below)
        SPELL_TRAMPLE_BAR           = 215032,   // SK1 the 2 s bar (InterruptFlags 0)
        SPELL_TRAMPLE_HIT           = 215033,   // SK1 its registry hit (resolve copy, Nature)
        SPELL_TRAMPLE_LOOK          = 215034,   // SK1 the stomp on its caster (SV 8083)
        SPELL_FAULT_LINE_BAR        = 215035,   // SK2 the 2.5 s bar at a player (InterruptFlags 0)
        SPELL_FAULT_LINE_HIT        = 215036,   // SK2 its registry hit (resolve copy, Nature)
        SPELL_FAULT_LINE_LOOK       = 215037,   // SK2 the dust burst on its caster (SV 10703)
        SPELL_BOULDER_THROW         = 215038,   // SK3 the boulder flying to its spot (SV 90809, a dest missile)
        SPELL_BOULDER_SHARE         = 215039,   // SK3 each player's split share (script hit, Nature)
        SPELL_GRANITE_SHELL         = 215040,   // SK4 the absorb on a Keeper (every school; the amount by script)
        SPELL_SHELL_BURST           = 215041,   // SK4 the shell held 8 s: everyone (script hit, Nature)
        SPELL_CORE_BURST_HIT        = 215042,   // SK0 the Core Burst's registry hit (resolve copy, Fire)
        SPELL_CORE_BURST_LOOK       = 215043,   // SK0 the burst on the corpse's stalker (SV 1463)
        SPELL_CORE_FLIGHT           = 215044,   // SK0 the core flying to the heir (SV 90811, a dest missile)
        SPELL_INHERITED_CORE        = 215045,   // SK0 / SK6 the heir's cores, normal (a counter)
        SPELL_INHERITED_CORE_HEROIC = 215046,   // SK6 heroic: +15% damage done per core
        // 215047-215069: spare
    };
    static_assert(SPELL_TRIAL_CREDIT == UldamanRework::SPELL_KEEPERS_CREDIT, "the instance credits 215030");
    static_assert(kSpellsStoneKeepers.Contains(SPELL_TRIAL_CREDIT)
        && kSpellsStoneKeepers.Contains(SPELL_INHERITED_CORE_HEROIC), "D8's slice");
    // Never cast on a Keeper: its EffectMechanic is FREEZE (13), which the stun-immune set 1972 holds (RB-5), so the
    // aura would be refused and the sleeper left awake and attackable. SPELL_DORMANT is the copy (mechanic 0,
    // NO_IMMUNITIES), bound to the same stock AuraScript spell_uldaman_stoned_aura (passive and immune to all). It is
    // the shared slice's (UldamanRework.h SPELL_STONED_COPY, apps/dbc-tools source/npcs/uldaman/instance.py): Archaedas
    // wears the same copy for the same reason.
    std::uint32_t constexpr SPELL_STONED_STOCK = 10255;
    std::uint32_t constexpr SPELL_DORMANT = UldamanRework::SPELL_STONED_COPY;
    static_assert(UldamanRework::kSpellsShared.Contains(SPELL_DORMANT), "the shared slice");

    // The Keepers' pedestal stalker 301251 (an invisible helper): the Core Burst's caster at a corpse, and on heroic
    // each dead Keeper's pedestal for its echo (s7 #26 (j) A). UldamanRework.h's enum holds it.
    using UldamanRework::NPC_KEEPER_PEDESTAL;

    // The stock altar ritual 11568's spell script calls AI()->SetData(1, 1) on the Keeper nearest its caster.
    std::uint32_t constexpr kAltarDataId = 1;
    std::uint32_t constexpr kAltarDataValue = 1;

    // creature_text 4857 (rule 33: 0-based as SP prints them; no stock rows; shared by the four). Boss emotes, type 41.
    enum KeeperTexts : std::uint8_t
    {
        EMOTE_TRIAL_BEGINS          = 0,    // the first wake
        EMOTE_CORE                  = 1,    // SK0 the crack (a dying Keeper, not the last)
        EMOTE_FAULT_LINE            = 2,    // SK2 at its target ($n)
        EMOTE_BOULDER               = 3,    // SK3 at its target ($n)
        EMOTE_SHELL                 = 4,    // SK4
        EMOTE_LAST_KEEPER           = 5,    // the fourth death
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Registry tags: the drill's block for the Stone Keepers (STAGE-G1 tag blocks: 100-109; G2 writes row 9 against
    // this table, LESSONS A.3 #4: diffed at WP close). The restless and echo casts (heroic) carry their own tags so a
    // sweep can tell a pedestal's from the awake Keeper's.
    // ----------------------------------------------------------------------------------------------------------------
    enum KeeperTags : std::uint32_t
    {
        TAG_TRAMPLE                 = 100,  // Zone/100: SK1 on the awake Keeper
        TAG_FAULT_LINE              = 101,  // Zone/101: SK2 from the awake Keeper
        TAG_BOULDER                 = 102,  // Stack/102: SK3 from the awake Keeper (a player out of the split)
        TAG_CORE_BURST              = 103,  // Zone/103: SK0 on the corpse
        TAG_RESTLESS_TRAMPLE        = 104,  // Zone/104: SK5 a pedestal's Trample (heroic)
        TAG_RESTLESS_FAULT_LINE     = 105,  // Zone/105: SK5 a pedestal's Fault Line (heroic)
        TAG_RESTLESS_BOULDER        = 106,  // Stack/106: SK5 a pedestal's Boulder (heroic)
        TAG_SHELL_HELD              = 107,  // reserved for the drill's group bar (the Shell is not a registry shape)
    };
    inline std::array<std::uint32_t, 8> constexpr kDrillTags{ { TAG_TRAMPLE, TAG_FAULT_LINE, TAG_BOULDER,
        TAG_CORE_BURST, TAG_RESTLESS_TRAMPLE, TAG_RESTLESS_FAULT_LINE, TAG_RESTLESS_BOULDER, TAG_SHELL_HELD } };
    std::uint32_t constexpr kTagBlockFirst = 100;
    std::uint32_t constexpr kTagBlockLast = 109;

    // ----------------------------------------------------------------------------------------------------------------
    // The four powers, by spawn (s7 #17 A, SP gap 14; UldamanRework.h KeeperIndex: 0 north, 1 east, 2 west, 3 south)
    // ----------------------------------------------------------------------------------------------------------------
    enum class Power : std::uint8_t
    {
        Trample     = 0,    // SK1, the south Keeper 28368
        FaultLine   = 1,    // SK2, the east Keeper 27555
        Boulder     = 2,    // SK3, the west Keeper 27794
        Shell       = 3,    // SK4, the north Keeper 27554
    };
    std::size_t constexpr kPowerCount = 4;
    inline std::array<char const*, kPowerCount> constexpr kPowerNames{ { "trample", "fault-line", "boulder",
        "shell" } };

    inline std::array<Power, kKeeperCount> constexpr kPowerByIndex{ { Power::Shell, Power::FaultLine, Power::Boulder,
        Power::Trample } };

    constexpr Power PowerOf(std::uint32_t index)
    {
        return kPowerByIndex[index % kKeeperCount];
    }

    constexpr std::uint8_t PowerBit(Power p)
    {
        return std::uint8_t(1u << std::uint8_t(p));
    }

    constexpr char const* PowerName(Power p)
    {
        return kPowerNames[std::size_t(p)];
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (rule 24: every percent a constant, timers named, the 1.5 s warning floor asserted; percents are of the
    // reference row of the owner's level: N = level 40 normal (the controller is level 40), H = the 70h:60 pin; s3.6)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // SK1 Trample: an 8 yd circle on the Keeper after a 2 s bar (SP: first 4 s, every 10 s).
        std::uint32_t constexpr kTrampleFirstMs = 4000;
        std::uint32_t constexpr kTrampleEveryMs = 10000;
        std::uint32_t constexpr kTrampleCastMs = 2000;
        float constexpr kTrampleRadiusYd = 8.f;
        NH<float> constexpr kTramplePct{ 40.f, 60.f };

        // SK2 Fault Line: a 4 yd wide, 30 yd line from the Keeper through a random player, tank included, fixed at the
        // bar's start (first 6 s, every 12 s).
        std::uint32_t constexpr kFaultFirstMs = 6000;
        std::uint32_t constexpr kFaultEveryMs = 12000;
        std::uint32_t constexpr kFaultCastMs = 2500;
        float constexpr kFaultLengthYd = 30.f;
        float constexpr kFaultWidthYd = 4.f;
        NH<float> constexpr kFaultPct{ 40.f, 60.f };

        // SK3 Boulder: an 8 yd Stack at a random player's spot, tank included, for a 3 s flight (first 8 s, every
        // 15 s); everyone inside splits 100% (heroic 140%) evenly; one alone takes 75% on normal (the ceiling) and
        // 140% on heroic.
        std::uint32_t constexpr kBoulderFirstMs = 8000;
        std::uint32_t constexpr kBoulderEveryMs = 15000;
        std::uint32_t constexpr kBoulderFlightMs = 3000;
        float constexpr kBoulderRadiusYd = 8.f;
        NH<float> constexpr kBoulderTotalPct{ 100.f, 140.f };
        NH<float> constexpr kBoulderCapPct{ 75.f, 0.f };    // 0: no cap
        // The look's missile speed (stone_keepers.py BOULDER_SPEED): the throw leaves early enough to land at 3 s.
        float constexpr kBoulderMissileYdPerSec = 12.f;

        // SK4 Granite Shell: an absorb on the Keeper (UldamanRework.h Health::kGraniteShell, s3.6) for 8 s (first
        // 10 s, every 20 s); broken: gone; held 8 s: it bursts for 25% (heroic 35%) on everyone, once per shell.
        std::uint32_t constexpr kShellFirstMs = 10000;
        std::uint32_t constexpr kShellEveryMs = 20000;
        std::uint32_t constexpr kShellHoldMs = 8000;
        NH<float> constexpr kShellBurstPct{ 25.f, 35.f };

        // SK0 the Inheritance: a 3 s crack, the Core Burst (8 yd on the corpse, 40% / 60%), then a 3 s flight to the
        // heir, which wakes at its end (6 s from the death).
        std::uint32_t constexpr kCrackMs = 3000;
        std::uint32_t constexpr kCoreFlightMs = 3000;
        float constexpr kCoreBurstRadiusYd = 8.f;
        NH<float> constexpr kCoreBurstPct{ 40.f, 60.f };
        float constexpr kCoreMissileYdPerSec = 8.f;         // stone_keepers.py CORE_SPEED: 20 to 28 yd in 2.5 to 3.5 s
        // s7 #17 A: the heir is the nearest sleeper to the corpse; a tie within this goes to the stock chain order.
        float constexpr kHeirTieYd = 1.f;

        // SK6 (heroic, ruling 29): each Inherited Core adds 15% damage done; three at most (the fourth Keeper).
        float constexpr kCorePctPerStack = 15.f;
        std::uint32_t constexpr kMaxCores = kKeeperCount - 1;

        // SK5 the Restless Ring (heroic, rulings 28 and 29): each of the three other pedestals (a sleeper's, or a dead
        // Keeper's echo) casts its own power once every 20 s, the first at 7 s from the trial's start, staggered by
        // this (s7 #25 A: a placeholder; SP gives no stagger).
        std::uint32_t constexpr kRestlessFirstMs = 7000;
        std::uint32_t constexpr kRestlessEveryMs = 20000;
        std::uint32_t constexpr kRestlessStaggerMs = 6000;

        // Glue (switches, not in SP): a refused bar is tried again this much later (rule 15); a Boulder the registry
        // never answered resolves by the same geometry this long after it landed; the trial watch's beat; no living
        // player in the hall this long resets the trial (a wipe during a core's flight leaves nobody to evade); a
        // dormant Keeper restores its dead or missing kin this often; the heir's first target takes this threat.
        std::uint32_t constexpr kBarRetryMs = 1000;
        std::uint32_t constexpr kResolveGraceMs = 1000;
        std::uint32_t constexpr kWatchMs = 1000;
        std::uint32_t constexpr kNobodyResetMs = 10000;
        std::uint32_t constexpr kRestoreRingMs = 5000;
        float constexpr kWakeTankThreat = 100.f;

        // SYS 4: no hit under a 1.5 s warning; RB-29: a cadence at least its warning + 0.5 s.
        static_assert(kTrampleCastMs >= kWarningFloorMs && kFaultCastMs >= kWarningFloorMs
            && kBoulderFlightMs >= kWarningFloorMs && kCrackMs >= kWarningFloorMs, "SYS 4");
        static_assert(kTrampleEveryMs >= kTrampleCastMs + 500 && kFaultEveryMs >= kFaultCastMs + 500
            && kBoulderEveryMs >= kBoulderFlightMs + 500 && kShellEveryMs >= kShellHoldMs + 500, "RB-29");
        static_assert(kRestlessEveryMs >= kBoulderFlightMs + 500 && kRestlessStaggerMs * 3 <= kRestlessEveryMs,
            "the three pedestals fit one 20 s round");
    }

    // A power's first cast after a wake and its cadence.
    inline std::array<std::uint32_t, kPowerCount> constexpr kFirstMs{ { Tune::kTrampleFirstMs, Tune::kFaultFirstMs,
        Tune::kBoulderFirstMs, Tune::kShellFirstMs } };
    inline std::array<std::uint32_t, kPowerCount> constexpr kEveryMs{ { Tune::kTrampleEveryMs, Tune::kFaultEveryMs,
        Tune::kBoulderEveryMs, Tune::kShellEveryMs } };

    constexpr std::uint32_t FirstMs(Power p)
    {
        return kFirstMs[std::size_t(p)];
    }

    constexpr std::uint32_t EveryMs(Power p)
    {
        return kEveryMs[std::size_t(p)];
    }

    // RB-17: the next due time after a beat that was due at `due` and fired at `now`.
    constexpr std::uint32_t NextDue(std::uint32_t due, std::uint32_t period, std::uint32_t now)
    {
        return std::max(due + period, now + period / 2);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The chain, the heir, the powers
    // ----------------------------------------------------------------------------------------------------------------

    // A Keeper's place in the stock wake chain (27554 -> 28368 -> 27794 -> 27555 -> 27554).
    constexpr std::uint32_t ChainPos(std::uint32_t index)
    {
        for (std::uint32_t p = 0; p < kKeeperCount; ++p)
            if (kKeeperChainOrder[p] == kKeeperSpawns[index % kKeeperCount])
                return p;
        return 0;
    }

    // How far after `from` the chain reaches `to` (1 to 3; 0 for itself).
    constexpr std::uint32_t ChainSteps(std::uint32_t from, std::uint32_t to)
    {
        return (ChainPos(to) + kKeeperCount - ChainPos(from)) % kKeeperCount;
    }

    // The three other Keepers in chain order after `first` (the Restless Ring's stagger at the trial's start).
    inline std::array<std::uint32_t, kKeeperCount - 1> RingAfter(std::uint32_t first)
    {
        std::array<std::uint32_t, kKeeperCount - 1> out{};
        std::size_t n = 0;
        for (std::uint32_t step = 1; step < kKeeperCount; ++step)
            for (std::uint32_t i = 0; i < kKeeperCount; ++i)
                if (i != first && ChainSteps(first, i) == step && n < out.size())
                    out[n++] = i;
        return out;
    }

    constexpr std::uint32_t RestlessFirstMs(std::uint32_t slot)
    {
        return Tune::kRestlessFirstMs + slot * Tune::kRestlessStaggerMs;
    }

    // SK0 (s7 #17 A): the heir of the Keeper `dying` that fell at `corpse`, among the sleepers (alive, still stone, not
    // dead before; nullopt = not one): the nearest to the corpse in the plane; a tie within kHeirTieYd of the nearest
    // goes to the one the stock chain reaches first after the dying Keeper. nullopt when no sleeper is left.
    inline std::optional<std::uint32_t> PickHeir(Vec2 corpse, std::array<std::optional<Vec2>, kKeeperCount> const&
        sleepers, std::uint32_t dying)
    {
        float nearest = -1.f;
        for (std::uint32_t i = 0; i < kKeeperCount; ++i)
            if (i != dying && sleepers[i])
            {
                float const d = DungeonKit::Distance(corpse, *sleepers[i]);
                if (nearest < 0.f || d < nearest)
                    nearest = d;
            }
        if (nearest < 0.f)
            return std::nullopt;
        std::optional<std::uint32_t> best;
        for (std::uint32_t i = 0; i < kKeeperCount; ++i)
        {
            if (i == dying || !sleepers[i] || DungeonKit::Distance(corpse, *sleepers[i]) > nearest + Tune::kHeirTieYd)
                continue;
            if (!best || ChainSteps(dying, i) < ChainSteps(dying, *best))
                best = i;
        }
        return best;
    }

    constexpr std::uint32_t CountBits(std::uint8_t mask)
    {
        std::uint32_t n = 0;
        for (std::uint32_t i = 0; i < 8; ++i)
            n += (mask >> i) & 1u;
        return n;
    }

    // The heir's powers: its own and those of every Keeper dead before it (SP SK0).
    constexpr std::uint8_t PowersOf(std::uint32_t heir, std::uint8_t deadMask)
    {
        std::uint8_t out = PowerBit(PowerOf(heir));
        for (std::uint32_t i = 0; i < kKeeperCount; ++i)
            if (deadMask & (1u << i))
                out |= PowerBit(PowerOf(i));
        return out;
    }

    // An Inherited Core for every Keeper dead before the heir.
    constexpr std::uint32_t CoresOf(std::uint8_t deadMask)
    {
        return std::min(CountBits(deadMask & 0x0F), Tune::kMaxCores);
    }

    constexpr bool TrialComplete(std::uint8_t deadMask)
    {
        return (deadMask & 0x0F) == 0x0F;
    }

    // SK6 (ruling 29): the heir's own Trample and Fault Line on heroic hit 15% harder per core (SP's Build table names
    // them, its approval check "60% times 1.45"); the pedestals' casts, the Boulder, the Shell and the Core Burst do
    // not.
    constexpr float HeirHitPct(float pct, std::uint32_t cores, bool heroic)
    {
        return heroic ? pct * (1.f + Tune::kCorePctPerStack / 100.f * float(cores)) : pct;
    }

    // One cast at a time (SP "one cast bar"): of the heir's powers due now, the one due longest; a tie in power order.
    inline std::optional<Power> NextPower(std::uint8_t powers, std::array<std::uint32_t, kPowerCount> const& due,
        std::uint32_t now)
    {
        std::optional<Power> best;
        for (std::size_t i = 0; i < kPowerCount; ++i)
        {
            Power const p = Power(i);
            if (!(powers & PowerBit(p)) || due[i] > now)
                continue;
            if (!best || due[i] < due[std::size_t(*best)])
                best = p;
        }
        return best;
    }

    // SK3: each player's share of a Boulder with `inside` players in its circle: the total split evenly, capped on
    // normal (75%: one alone). Nobody inside: its target takes the share of one alone wherever it stands (a default:
    // SP leaves it open; designer question).
    constexpr float BoulderSharePct(std::uint32_t inside, bool heroic)
    {
        float const total = Tune::kBoulderTotalPct(heroic);
        float const each = total / float(inside ? inside : 1);
        float const cap = Tune::kBoulderCapPct(heroic);
        return cap > 0.f ? std::min(each, cap) : each;
    }

    // SK3: when the look's missile leaves (ms after the throw) so it lands as the Boulder resolves.
    constexpr std::uint32_t BoulderLaunchDelayMs(float distanceYd)
    {
        float const travel = distanceYd / Tune::kBoulderMissileYdPerSec * 1000.f;
        return travel >= float(Tune::kBoulderFlightMs) ? 0 : Tune::kBoulderFlightMs - std::uint32_t(travel);
    }

    // RB-36: the Boulder's inside rule (the registry Stack's radius and floor tolerance), the script's fallback.
    inline bool InCircle(Vec2 center, float centerZ, Vec2 p, float z, float radius)
    {
        return DungeonKit::Distance(center, p) <= radius && std::fabs(z - centerZ) <= UldamanRework::kSameFloorYd;
    }

    // SK4: the shell at a check: gone before its hold ran out is broken; still up at the hold's end bursts.
    enum class ShellEnd : std::uint8_t
    {
        Holding,
        Broken,
        Held,
    };

    constexpr ShellEnd ShellState(bool auraUp, std::uint32_t raisedAt, std::uint32_t now)
    {
        if (!auraUp)
            return ShellEnd::Broken;
        return now >= raisedAt + Tune::kShellHoldMs ? ShellEnd::Held : ShellEnd::Holding;
    }

    // RB-20 / RB-30: how a dead or missing Keeper comes back (every spawn runs in dynamic respawn mode: a corpse that
    // decayed, or was looted 30 s ago, has left the map; the respawn then goes by spawn id).
    enum class RespawnRoute : std::uint8_t
    {
        None,       // alive
        Object,     // Respawn(true) on the dead object
        SpawnId,    // Map::ForceCreatureRespawn(kKeeperSpawns[i])
    };

    constexpr RespawnRoute RouteFor(bool hasObject, bool alive)
    {
        if (hasObject && alive)
            return RespawnRoute::None;
        return hasObject ? RespawnRoute::Object : RespawnRoute::SpawnId;
    }

    // The Restless Ring's clocks (heroic, by pedestal): at the start the three others in chain order after the first
    // woken, staggered; at a death the dying Keeper's pedestal takes over its heir's clock (the heir stops being
    // restless as its core flies to it), so three pedestals keep casting every 20 s for the whole trial (ruling 29).
    struct RingClocks
    {
        std::array<std::uint32_t, kKeeperCount> at{};
        std::array<bool, kKeeperCount> on{};
    };

    inline RingClocks StartRing(std::uint32_t first)
    {
        RingClocks c;
        std::array<std::uint32_t, kKeeperCount - 1> const order = RingAfter(first);
        for (std::uint32_t slot = 0; slot < order.size(); ++slot)
        {
            c.at[order[slot]] = RestlessFirstMs(slot);
            c.on[order[slot]] = true;
        }
        return c;
    }

    inline void HandOverRing(RingClocks& c, std::uint32_t dying, std::uint32_t heir)
    {
        c.at[dying] = c.at[heir];
        c.on[dying] = c.on[heir];
        c.on[heir] = false;
    }

    constexpr std::uint32_t RingCount(RingClocks const& c)
    {
        std::uint32_t n = 0;
        for (bool on : c.on)
            n += on ? 1 : 0;
        return n;
    }
}

#endif
