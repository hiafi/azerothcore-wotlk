/*
 * mod-dungeon-bosses, the shared dungeon kit (Wailing Caverns WP-KT-WC, handoff sections 3.11 and 3.5 rules 77-79; F14
 * to F17, F21, F35; s10 #8 A, #9 A, #12 A, #30 a and b): pure rules of the Shared Dream, a second world a player enters
 * by choice through a portal (a phase aura) and leaves by a job, a timer or any end of the fight. No engine headers;
 * host-tested by tests/kit_dream_test.cpp. The engine half is DungeonKitDream.h (DreamWorld, DreamPortal, ClickJobs,
 * DreamCrossing, CarriedUnit, DreamFight).
 *
 *   DreamWake, DreamEnter     why a dreamer woke, what an entry did, and their log names
 *   DreamLeftMs               a dreamer's time left (no limit: kNoDreamLimit)
 *   DreamerStep               the 250 ms poll of one dreamer: keep, or the release path (left, died, lost, timer)
 *   HoldsEvade                rule 77, s10 #9 A: the owner never evades while a living group member dreams (it holds)
 *   DreamSide, SidePhaseMask  rule 78: a shape's world (awake, dream, both) as a phase mask
 *   PortalBotOrder            rule 77: the portal's bot places: ranged DPS first, never the tank, never the group's
 *                             only awake healer; humans get the first 3 s (PortalBotsMayTake)
 *   PlacesLeft, PortalExpired the portal's places (0: no limit) and its life
 *   PlanCrossings             F35 (Cobrahn heroic): which bots cross through the doors now (two DPS dream, a bot
 *                             crosses at 4 stacks, the healer alternates every 15 s, the tank comes back at once)
 *   Carried*                  F21, rule 79 (the Fragment): a unit whose health carries from one dream to the next
 *
 * Sunken Temple KT-ST (handoff section 3.11 P13, rule 146; F49, F50; WC LESSONS 7.1):
 *   SideOf, Present, ...      "side" and "present", defined once: a player's world (awake or dream) and whether the
 *                             fight counts them on either side (alive, in the world on the owner's map, no GM);
 *                             SideTakes (a shape of a world hits a side), HealCrosses (heals and sight never cross
 *                             worlds: the heal and LOS phase rule), SideCount / NobodyAwake (every present player
 *                             dreams: Morphaz's "nobody awake" and Hazzas's hold)
 *   BothWorldsReach           F49: the reach of a both-world hit measured from its owner (Cobrahn's Shudder,
 *                             Anacondra's Volley, Hazzas's breath on the sleepers, the heroic Slumber burst)
 *   StandIn*                  F50: a dreamer's phase-1 stand-in (the sleeping body an awake player touches to wake
 *                             them): who may touch it, and when it snaps back to its dreamer
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_DREAM_LOGIC_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_DREAM_LOGIC_H

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <tuple>
#include <vector>

namespace DungeonKit
{
    // ----------------------------------------------------------------------------------------------------------------
    // Entering and waking
    // ----------------------------------------------------------------------------------------------------------------

    // Why a dreamer stopped dreaming (rule 77: every end path wakes).
    enum class DreamWake : std::uint8_t
    {
        Job,            // the dream's job is done: a clean wake (the boss script calls Wake)
        Door,           // back through a door (Cobrahn heroic's Waking Light): a clean wake
        Timer,          // the dream's time limit ran out
        Died,           // the dreamer died (the core drops the phase aura at death; s10 #30 b)
        Left,           // logged out, changed map or is no longer found (s10 #30 c)
        Lost,           // the aura went by other means (a GM, a dispel the data forbids): the kit only noticed it
        Evade,          // the owner evaded
        Reset,          // the owner reset
        OwnerDied,      // the owner died (the fight's end)
        FightEnd,       // the fight ended another way (a wipe, a despawn)
        WakeAll,        // the script woke everyone (Cobrahn's merge at 30%)
        Script          // the script woke this one dreamer for its own reason
    };
    inline std::array<char const*, 12> constexpr kDreamWakeNames{ { "job", "door", "timer", "died", "left", "lost",
        "evade", "reset", "owner-died", "fight-end", "wake-all", "script" } };

    inline char const* DreamWakeName(DreamWake w)
    {
        return kDreamWakeNames[static_cast<std::uint8_t>(w)];
    }

    // A clean wake plays the wake look (SV 58); every other end is a plain wake.
    constexpr bool CleanWake(DreamWake w)
    {
        return w == DreamWake::Job || w == DreamWake::Door;
    }

    // What Enter did.
    enum class DreamEnter : std::uint8_t
    {
        Entered,            // the Dreaming aura is on the player now
        AlreadyDreaming,    // nothing changed
        NotAlive,           // dead, gone, a GM, another map: nothing changed
        NoSpell,            // the aura has no spell row (data not generated): logged, nothing changed
        Failed,             // cast, but the aura did not land: logged
        NotArmed            // the world was never armed (no aura id): logged
    };
    inline std::array<char const*, 6> constexpr kDreamEnterNames{ { "entered", "already-dreaming", "not-alive",
        "no-spell", "failed", "not-armed" } };

    inline char const* DreamEnterName(DreamEnter e)
    {
        return kDreamEnterNames[static_cast<std::uint8_t>(e)];
    }

    // A dream with no time limit has this much left.
    inline constexpr std::uint32_t kNoDreamLimit = std::numeric_limits<std::uint32_t>::max();

    // Milliseconds left of a dream entered at `enteredMs` with `limitMs` (0: no limit, kNoDreamLimit) at `nowMs`.
    constexpr std::uint32_t DreamLeftMs(std::uint64_t enteredMs, std::uint64_t nowMs, std::uint32_t limitMs)
    {
        if (!limitMs)
            return kNoDreamLimit;
        std::uint64_t const age = nowMs > enteredMs ? nowMs - enteredMs : 0;
        return age >= limitMs ? 0u : std::uint32_t(limitMs - age);
    }

    // What the poll saw of one dreamer.
    struct DreamerSeen
    {
        bool found = true;          // the player object exists
        bool sameMap = true;        // and is on the owner's map, in the world
        bool alive = true;
        bool hasAura = true;        // still carries the Dreaming aura
        std::uint32_t leftMs = kNoDreamLimit;
    };

    // The poll's step for one dreamer: nothing (still dreaming) or the release path, in this order: gone first (no
    // aura can be read), then death (the core already dropped the aura), then a lost aura, then the timer.
    constexpr std::optional<DreamWake> DreamerStep(DreamerSeen const& s)
    {
        if (!s.found || !s.sameMap)
            return DreamWake::Left;
        if (!s.alive)
            return DreamWake::Died;
        if (!s.hasAura)
            return DreamWake::Lost;
        if (s.leftMs == 0)
            return DreamWake::Timer;
        return std::nullopt;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The hold (rule 77, s10 #9 A)
    // ----------------------------------------------------------------------------------------------------------------

    // CreatureAI::EvadeReason, mirrored (DungeonKitDream.cpp pins the values with static_asserts).
    enum class EvadeKind : std::uint8_t
    {
        NoHostiles = 0,     // EVADE_REASON_NO_HOSTILES
        Boundary = 1,       // EVADE_REASON_BOUNDARY (an arena guard's leash)
        SequenceBreak = 2,  // EVADE_REASON_SEQUENCE_BREAK
        NoPath = 3,         // EVADE_REASON_NO_PATH
        Other = 4           // EVADE_REASON_OTHER (Creature::SelectVictim's evade when no target is left)
    };
    inline std::array<char const*, 5> constexpr kEvadeKindNames{ { "no-hostiles", "boundary", "sequence-break",
        "no-path", "other" } };

    // The owner refuses an evade for "nobody to fight" while a living group member dreams: a dreamer is out of its
    // phase, so the threat list goes offline and Creature::SelectVictim evades with EVADE_REASON_OTHER, or a script
    // calls NO_HOSTILES. A leash (Boundary), a missing path or a sequence break still evade (and the evade's release
    // sweep wakes the dreamers).
    constexpr bool HoldsEvade(EvadeKind why, std::uint32_t livingDreamers, bool ownerAlive)
    {
        return ownerAlive && livingDreamers > 0 && (why == EvadeKind::NoHostiles || why == EvadeKind::Other);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Shapes per world (rule 78)
    // ----------------------------------------------------------------------------------------------------------------

    enum class DreamSide : std::uint8_t
    {
        Awake,      // excludeAuras {DREAMING}, drawn in phase 1
        Dream,      // auraSpell DREAMING minStacks 1, drawn in the dream phase
        Both        // no aura rule, drawn in both (a hit lands across worlds only where the spec says)
    };

    inline constexpr std::uint32_t kAwakePhase = 1;     // PHASEMASK_NORMAL
    inline constexpr std::uint32_t kDreamPhase = 2;     // Fitful Dream 57413's aura 261 misc value; free on map 43

    constexpr std::uint32_t SidePhaseMask(DreamSide side, std::uint32_t dreamPhase = kDreamPhase)
    {
        switch (side)
        {
            case DreamSide::Awake:
                return kAwakePhase;
            case DreamSide::Dream:
                return dreamPhase;
            default:
                return kAwakePhase | dreamPhase;
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The portal (rule 77, s10 #8 A)
    // ----------------------------------------------------------------------------------------------------------------

    // The bots' order through the portal: ranked by this, then nearest, then the lowest guid.
    enum class PortalRole : std::uint8_t
    {
        Ranged,
        Melee,
        Healer,
        Tank
    };

    struct PortalCandidate
    {
        std::uint64_t guid = 0;
        PortalRole role = PortalRole::Ranged;
        bool bot = true;
        bool alive = true;
        bool dreaming = false;
        bool victim = false;        // the owner's current victim (the tank, whatever the role provider says)
        float distYd = 0.f;         // to the portal
    };

    struct PortalRules
    {
        bool excludeTank = true;            // never the tank (rule 77)
        bool excludeVictim = true;          // never the owner's current victim
        bool excludeOnlyHealer = true;      // never the group's only awake healer (rule 77)
        // Rank by PortalRole (lower first): ranged DPS, melee DPS, a healer (one of two or more), the tank.
        std::array<std::uint8_t, 4> rank{ { 0, 1, 2, 3 } };
    };

    // 0 places: no limit (Cobrahn heroic's open door).
    inline constexpr std::uint32_t kNoPlaceLimit = 0;

    constexpr std::uint32_t PlacesLeft(std::uint32_t places, std::uint32_t taken)
    {
        if (places == kNoPlaceLimit)
            return std::numeric_limits<std::uint32_t>::max();
        return places > taken ? places - taken : 0u;
    }

    // Humans have the portal to themselves for the first `humansFirstMs` (3 s; rule 77).
    constexpr bool PortalBotsMayTake(std::uint32_t msOpen, std::uint32_t humansFirstMs)
    {
        return msOpen >= humansFirstMs;
    }

    // The portal closes after `openMs` (10 s; 0: until the script closes it).
    constexpr bool PortalExpired(std::uint32_t msOpen, std::uint32_t openMs)
    {
        return openMs != 0 && msOpen >= openMs;
    }

    // Living, awake healers among the candidates (humans included).
    inline std::uint32_t AwakeHealers(std::vector<PortalCandidate> const& all)
    {
        std::uint32_t n = 0;
        for (PortalCandidate const& c : all)
            if (c.alive && !c.dreaming && c.role == PortalRole::Healer)
                ++n;
        return n;
    }

    // One bot may take a place: alive, awake, a bot, not the tank or the victim, not the only awake healer.
    constexpr bool PortalBotEligible(PortalCandidate const& c, PortalRules const& rules, std::uint32_t awakeHealers)
    {
        if (!c.bot || !c.alive || c.dreaming)
            return false;
        if (rules.excludeTank && c.role == PortalRole::Tank)
            return false;
        if (rules.excludeVictim && c.victim)
            return false;
        if (rules.excludeOnlyHealer && c.role == PortalRole::Healer && awakeHealers < 2)
            return false;
        return true;
    }

    // The bots the portal names now, best first, at most `count` (the places left). Deterministic.
    inline std::vector<std::uint64_t> PortalBotOrder(std::vector<PortalCandidate> const& all, PortalRules const& rules,
        std::uint32_t count)
    {
        std::uint32_t const healers = AwakeHealers(all);
        std::vector<PortalCandidate> pool;
        for (PortalCandidate const& c : all)
            if (PortalBotEligible(c, rules, healers))
                pool.push_back(c);
        std::sort(pool.begin(), pool.end(), [&rules](PortalCandidate const& a, PortalCandidate const& b)
        {
            return std::make_tuple(rules.rank[std::size_t(a.role)], a.distYd, a.guid)
                < std::make_tuple(rules.rank[std::size_t(b.role)], b.distYd, b.guid);
        });
        std::vector<std::uint64_t> out;
        // A second healer stays out once one goes: the one left behind is the group's only awake healer then.
        std::uint32_t healersLeft = healers;
        for (PortalCandidate const& c : pool)
        {
            if (out.size() >= count)
                break;
            if (c.role == PortalRole::Healer)
            {
                if (rules.excludeOnlyHealer && healersLeft < 2)
                    continue;
                --healersLeft;
            }
            out.push_back(c.guid);
        }
        return out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The crossing (F35, Cobrahn heroic: two doors, terror stacks by world)
    // ----------------------------------------------------------------------------------------------------------------

    struct Crosser
    {
        std::uint64_t guid = 0;
        PortalRole role = PortalRole::Ranged;
        bool bot = true;
        bool alive = true;
        bool dreaming = false;
        std::uint32_t stacks = 0;           // the terror of the world they are in
        std::uint32_t msSinceCross = 0;     // since they last crossed (or the pull)
    };

    struct CrossingRules
    {
        std::uint32_t dpsInDream = 2;           // the script's split: two DPS in the dream, the rest awake
        std::uint32_t crossAtStacks = 4;        // a bot crosses at this many stacks of its world's terror
        std::uint32_t healerPeriodMs = 15000;   // the healer alternates worlds this often
        std::uint32_t minStayMs = 3000;         // no bot crosses again sooner (the tank's return excepted)
        bool tankBounces = true;                // the tank crosses at the stacks and comes straight back
    };

    constexpr bool IsDps(PortalRole r)
    {
        return r == PortalRole::Ranged || r == PortalRole::Melee;
    }

    // The bots that cross now (the script names each the door of its world). Humans are counted, never planned.
    inline std::vector<std::uint64_t> PlanCrossings(std::vector<Crosser> const& all, CrossingRules const& rules)
    {
        std::vector<std::uint64_t> out;
        auto crossing = [&out](std::uint64_t g)
        {
            return std::find(out.begin(), out.end(), g) != out.end();
        };
        auto settled = [&rules](Crosser const& c)
        {
            return c.msSinceCross >= rules.minStayMs;
        };

        for (Crosser const& c : all)
        {
            if (!c.alive || !c.bot)
                continue;
            switch (c.role)
            {
                case PortalRole::Tank:
                    if (c.dreaming)
                        out.push_back(c.guid);          // the tank's home is awake: back at once
                    else if (rules.tankBounces && c.stacks >= rules.crossAtStacks)
                        out.push_back(c.guid);
                    break;
                case PortalRole::Healer:
                    if (c.msSinceCross >= rules.healerPeriodMs || (settled(c) && c.stacks >= rules.crossAtStacks))
                        out.push_back(c.guid);
                    break;
                default:
                    if (settled(c) && c.stacks >= rules.crossAtStacks)
                        out.push_back(c.guid);
                    break;
            }
        }

        // The DPS split: count the dream's DPS after the crossings above, then fill or thin it.
        std::uint32_t dreamDps = 0;
        for (Crosser const& c : all)
            if (c.alive && IsDps(c.role) && (c.dreaming != crossing(c.guid)))
                ++dreamDps;
        auto byNeed = [](Crosser const& a, Crosser const& b)
        {
            // Most stacks first (they need the cleanse), ranged before melee, then the lowest guid.
            return std::make_tuple(-std::int64_t(a.stacks), std::uint8_t(a.role), a.guid)
                < std::make_tuple(-std::int64_t(b.stacks), std::uint8_t(b.role), b.guid);
        };
        std::vector<Crosser> in;
        std::vector<Crosser> outOfDream;
        for (Crosser const& c : all)
        {
            if (!c.alive || !c.bot || !IsDps(c.role) || crossing(c.guid) || !settled(c))
                continue;
            (c.dreaming ? outOfDream : in).push_back(c);
        }
        std::sort(in.begin(), in.end(), byNeed);
        std::sort(outOfDream.begin(), outOfDream.end(), byNeed);
        for (Crosser const& c : in)
        {
            if (dreamDps >= rules.dpsInDream)
                break;
            out.push_back(c.guid);
            ++dreamDps;
        }
        for (Crosser const& c : outOfDream)
        {
            if (dreamDps <= rules.dpsInDream)
                break;
            out.push_back(c.guid);
            --dreamDps;
        }
        return out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // A carried unit (F21, rule 79: the Fragment of Nightmare)
    // ----------------------------------------------------------------------------------------------------------------

    // Why a carried unit stopped (each reports to the instance).
    enum class CarriedEnd : std::uint8_t
    {
        Report,     // a wake or the portal's close: its health reported, it stays
        Killed,     // the group killed it (the count goes up)
        Lost,       // its lord died first (the lost bit; s10 #30 a)
        Stood       // the fight ended without a kill or a loss (a wipe, an evade): its health reported, despawned
    };
    inline std::array<char const*, 4> constexpr kCarriedEndNames{ { "report", "killed", "lost", "stood" } };

    // Spawned only on heroic, never once killed or lost, never at 0 health.
    constexpr bool ShouldSpawnCarried(bool heroic, std::uint32_t carried, bool killed, bool lost)
    {
        return heroic && !killed && !lost && carried > 0;
    }

    // The health it spawns with: the carried value, at most its max.
    constexpr std::uint32_t CarriedSpawnHealth(std::uint32_t carried, std::uint32_t maxHealth)
    {
        return std::min(carried, maxHealth);
    }

    // Health never comes back between reports (no regeneration, no evade refill): the lower of the two.
    constexpr std::uint32_t CarriedClamp(std::uint32_t current, std::uint32_t carried)
    {
        return std::min(current, carried);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // "Side" and "present", defined once (Sunken Temple KT-ST, rule 146; WC LESSONS 7.1)
    // ----------------------------------------------------------------------------------------------------------------

    // A player's side: the dream when they carry a registered Dreaming aura (any dream: DungeonKit::IsDreaming), else
    // awake. A pet or guardian takes its owner's. Never Both (only a shape is in both worlds).
    constexpr DreamSide SideOf(bool dreaming)
    {
        return dreaming ? DreamSide::Dream : DreamSide::Awake;
    }

    // What the engine saw of one player for "present".
    struct PresenceSeen
    {
        bool found = true;          // the player object exists
        bool sameMap = true;        // in the world, on the owner's map
        bool alive = true;
        bool gameMaster = false;
    };

    // Present: the fight counts the player on either side (a dreamer is present; the dead, the gone and GMs are not).
    // Every "nobody inside", "everyone", leash and hold count of a two-world fight reads this, never the phase.
    constexpr bool Present(PresenceSeen const& s)
    {
        return s.found && s.sameMap && s.alive && !s.gameMaster;
    }

    // A shape of world `shape` takes a player on `player`'s side (Both takes either).
    constexpr bool SideTakes(DreamSide shape, DreamSide player)
    {
        return shape == DreamSide::Both || player == DreamSide::Both || shape == player;
    }

    // The heal and sight phase rule (MC1, RB-154): a heal, a dispel or a line of sight from `from` reaches `to` only
    // on the same side. A healer in the other world has no sight of the tank by construction: a heal spot or a
    // sight solve picks among same-side targets only.
    constexpr bool HealCrosses(DreamSide from, DreamSide to)
    {
        return SideTakes(from, to);
    }

    // The present players of a fight by side.
    struct SideCount
    {
        std::uint32_t awake = 0;
        std::uint32_t dream = 0;

        constexpr std::uint32_t Present() const { return awake + dream; }
        constexpr void Add(DreamSide side)
        {
            if (side == DreamSide::Dream)
                ++dream;
            else
                ++awake;
        }
    };

    // Every present player dreams (at least one present): the fight's "nobody awake" (Morphaz's 10% a 2 s to each
    // dreamer, Hazzas's hold). Nobody present is not "nobody awake" (a wipe is a wipe).
    constexpr bool NobodyAwake(SideCount const& c)
    {
        return c.dream > 0 && c.awake == 0;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // F49: a both-world hit's reach (a RunOut measured from the owner on exact players, both phases)
    // ----------------------------------------------------------------------------------------------------------------

    inline constexpr float kBothWorldsMarginYd = 10.f;      // added to the farthest target, 2D and in height

    struct BothWorldsReach
    {
        float radiusYd = 0.f;       // the RunOut's radius: the farthest target's 2D distance plus the margin
        float zToleranceYd = 0.f;   // the farthest target's |dz| plus the margin
        std::uint32_t targets = 0;  // targets counted (0: no hit)

        // One target at `dist2d` from the owner and `dz` above or below.
        constexpr void Add(float dist2d, float dz)
        {
            float const adz = dz < 0.f ? -dz : dz;
            float const r = dist2d + kBothWorldsMarginYd;
            float const z = adz + kBothWorldsMarginYd;
            radiusYd = targets == 0 || r > radiusYd ? r : radiusYd;
            zToleranceYd = targets == 0 || z > zToleranceYd ? z : zToleranceYd;
            ++targets;
        }
    };

    // ----------------------------------------------------------------------------------------------------------------
    // F50: a dreamer's phase-1 stand-in (waking by touch)
    // ----------------------------------------------------------------------------------------------------------------

    // Who may touch a stand-in: a present awake player, never the dreamer themself, and with humansOnly never a bot
    // (the spec's rule, S:919: bots never wake a dreamer).
    struct StandInToucher
    {
        bool present = true;
        bool dreaming = false;
        bool bot = false;
        bool isTheDreamer = false;
    };

    constexpr bool StandInMayTouch(StandInToucher const& t, bool humansOnly)
    {
        return t.present && !t.dreaming && !t.isTheDreamer && !(humansOnly && t.bot);
    }

    // The stand-in follows its dreamer: it snaps to them once they are more than `snapYd` away (2D or in height).
    constexpr bool StandInShouldSnap(float dist2d, float dz, float snapYd)
    {
        float const adz = dz < 0.f ? -dz : dz;
        return dist2d > snapYd || adz > snapYd;
    }

    // A stand-in stays while its dreamer still dreams in this world and is present; otherwise it goes (despawned).
    constexpr bool StandInKeeps(bool dreamerPresent, bool dreamerDreaming)
    {
        return dreamerPresent && dreamerDreaming;
    }
}

#endif
