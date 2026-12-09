/*
 * mod-dungeon-bosses, Wailing Caverns D7: Lord Serpentis (3673) and the Stable, the pure rules (no engine headers;
 * host-tested by tests/wailing_caverns_serpentis_test.cpp). The fight is boss_lord_serpentis_rework.cpp; the data
 * (spells, the three pets and their dream twins) apps/dbc-tools source/npcs/wailing_caverns/lord_serpentis.py and the
 * rev data/sql/updates/pending_db_world/rev_lord_serpentis_wailing_caverns.sql (texts, the twins' spellclick rows).
 *
 * Spec: docs/dungeons/wailing-caverns-rework.md "## Lord Serpentis" (Build spec), "## The Shared Dream"; rulings 23,
 * 46-48; handoff section 3.5 D7 digest, rules 76-84, the kick table (Healing Touch kickable; Druid's Slumber and Kill
 * Command must land), section 3.6 (health: 220,000 and three 40,000 pets on heroic are a guess, gap 10), 3.8 (the
 * island), 3.9 row 7; s7 #8 A (Soothe: a 2 s cast through the kit's click job), #12 A, #23 A, #28 A, #29 A, #30 (e) A.
 *
 *   LS1 The Stable       Zephyra at the pull, Ripclaw at 70%, Old Coil at 40% of his health; a pet still alive when
 *                        the next is called stays out. No melee: they circle him and act only on Kill Command. They
 *                        die with him. Each has a dream twin (phase 2, the ghost look).
 *   LS2 Kill Command     from 8 s every 12 s (heroic 10 s): he points at a random awake player within 30 yd of his
 *                        spawn (the tank included); each living, awake pet answers on a 2 s warning: Zephyra a 60
 *                        degree 20 yd cone from where she stands, Ripclaw a 6 yd circle on the player's spot, Old Coil
 *                        a 6 yd wide 25 yd lane from him through the player. 20% / 50% + Weakened each (heroic x(1 +
 *                        20% a Kingsblood stack)). Heroic: in both worlds (the dream bites back).
 *   LS3 Soothe the Beast Druid's Slumber (2.5 s, never kickable, rule 83) opens the Dream Portal (1 / 2 places, from
 *                        20 s every 30 s, dream 12 s). The dreamer walks to a pet's twin and soothes it (a 2 s cast,
 *                        the kit's click job; bots a 2 s held Soak): the pet sleeps 20 s (no Kill Command, +50%
 *                        damage taken) and the dreamer wakes clean. Stake: a place nobody took, or a dreamer who wakes
 *                        without a soothe, makes the pets feral: the next 2 Kill Commands name 2 players (heroic:
 *                        every player, 2 more Kill Commands for each failure).
 *   LS4 Healing Touch    from 12 s every 20 s, 2.5 s kickable: 10% / 25% of his most wounded pet (himself with no pet
 *                        up); heroic: a heal that lands wakes every sleeping pet.
 *   LS5 Lightning Bolt   a 3 s bar at his victim, 8% / 16% of the tank row (s7 #29 A).
 *   LS6 His side         he and his pets stay within 30 yd of his spawn (the leash polygon below: the 30 yd circle
 *                        clipped to his half of the cavern); Kill Command never names a player beyond it.
 *   Heroic               a killed pet lies still 20 s, then he raises it at full health with his stock yell and a
 *                        stack of Kingsblood (+20% damage, no cap); King's Guard: -25% damage taken per awake, living
 *                        pet (a quarter with all three up).
 */

#ifndef MOD_DUNGEON_BOSSES_WAILING_CAVERNS_SERPENTIS_LOGIC_H
#define MOD_DUNGEON_BOSSES_WAILING_CAVERNS_SERPENTIS_LOGIC_H

#include "DungeonKitArena.h"
#include "DungeonKitDreamLogic.h"
#include "DungeonKitMath.h"
#include "WailingCavernsRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace WailingCavernsSerpentis
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;
    using WailingCavernsRework::IdSlice;

    // ----------------------------------------------------------------------------------------------------------------
    // Ids (section 3.3: spells 219730-219789, creatures 301790-301804)
    // ----------------------------------------------------------------------------------------------------------------
    IdSlice constexpr kSpellSlice = WailingCavernsRework::kSpellsSerpentis;
    IdSlice constexpr kCreatureSlice{ 301790, 301804 };

    enum SerpentisSpells : std::uint32_t
    {
        SPELL_KILL_COMMAND          = 219730,   // LS2 the mark on the named player, 2 s (SV 3239); triggered: lands
        SPELL_LIGHTNING_BREATH      = 219731,   // LS2 Zephyra's cone (resolve copy, Nature)
        SPELL_POUNCE                = 219732,   // LS2 Ripclaw's circle (resolve copy, Nature: it grows per stack)
        SPELL_LUNGE                 = 219733,   // LS2 Old Coil's lane (resolve copy, Nature)
        SPELL_DRUIDS_SLUMBER        = 219734,   // LS3 the 2.5 s portal bar (Shadow, InterruptFlags 0: rule 83)
        SPELL_HEALING_TOUCH         = 219735,   // LS4 the 2.5 s kickable heal (a copy of 6778; the amount by script)
        SPELL_LIGHTNING_BOLT        = 219736,   // LS5 the 3 s bar (a copy of 9532)
        SPELL_LIGHTNING_BOLT_HIT    = 219737,   // LS5 its hit (resolve copy, Nature)
        SPELL_SOOTHED               = 219738,   // LS3 the pet's 20 s sleep: +50% damage taken, the Zzz (SV 3379)
        SPELL_FERAL                 = 219739,   // LS3 the stake's look on the pets (SV 870), stacks = charges left
        SPELL_KINGS_GUARD           = 219740,   // heroic: -25% damage taken a stack (SV 8024), stacks = awake pets
        SPELL_KINGSBLOOD            = 219741,   // heroic: a raised pet's stacks (SV 6682); the script scales its hit
        SPELL_RAISE_LOOK            = 219742,   // heroic: the raise (SV 344) on the pet
        SPELL_BREATH_LOOK           = 219743,   // look: Zephyra breathes (SV 4200)
        SPELL_POUNCE_LOOK           = 219744,   // look: Ripclaw lands (SV 12500, never Pounce's SV 3942)
        SPELL_LUNGE_LOOK            = 219745,   // look: Old Coil lunges (SV 867)
        SPELL_DREAM_SELF            = 219746,   // a twin's ghost look (SV 14991), the whole fight
    };
    std::uint32_t constexpr kSpellCount = 17;       // 219747-219789 spare

    enum SerpentisCreatures : std::uint32_t
    {
        NPC_ZEPHYRA         = 301790,   // the wind serpent (CDI 2703)
        NPC_RIPCLAW         = 301791,   // the raptor (CDI 2573); not the gear's look-only Ripclaw 301360
        NPC_OLD_COIL        = 301792,   // the great snake (CDI 25164)
        NPC_ZEPHYRA_DREAM   = 301793,   // the twins: phase 2, friendly, the Soothe click target
        NPC_RIPCLAW_DREAM   = 301794,
        NPC_OLD_COIL_DREAM  = 301795,
    };
    // 301796-301804 spare. The gear's look-only Ripclaw (301360, Ripclaw's Collar) is another unit: never this one.
    std::uint32_t constexpr kGearRipclaw = 301360;

    // creature_text 3673: group 0 is the instance's (said at Cobrahn's DONE, S0), group 1 the stock aggro yell (also
    // the heroic raise, the spec's "stock line"); the rev adds 2-6. The pets' group 0 is their soothe emote.
    enum SerpentisTexts : std::uint8_t
    {
        SAY_ON_COBRAHN      = 0,    // the instance's (stock): never said here
        SAY_AGGRO           = 1,    // stock: "I am the serpent king! I can do anything!" (the raise too)
        EMOTE_KILL_COMMAND  = 2,    // "%s points at $n. Kill!"
        SAY_CALL_RIPCLAW    = 3,    // "Ripclaw! To your king!"
        SAY_CALL_OLD_COIL   = 4,    // "Old Coil! To your king!"
        EMOTE_SLUMBER       = 5,    // "%s opens a door into the dream. His beasts prowl there."
        EMOTE_FERAL         = 6,    // "Nobody calms the beasts. They go feral!"
        SAY_DEATH           = 7,    // "A king... does not..."
    };
    std::uint8_t constexpr EMOTE_PET_SOOTHED = 0;  // on each pet: "%s curls up and sleeps."

    // Registry tags: drill row 7's block 700-709 (G1-B; row 1's 640-649 are G1-A's).
    enum SerpentisTags : std::uint32_t
    {
        TAG_BREATH          = 700,  // LS2 Zephyra's cone
        TAG_POUNCE          = 701,  // LS2 Ripclaw's circle
        TAG_LUNGE           = 702,  // LS2 Old Coil's lane
        TAG_SOOTHE          = 703,  // LS3 the held 2 s Soak on a twin (dream only, the assigned dreaming bots)
        TAG_PORTAL          = 704,  // LS3 the portal's bot Soak (the kit's DreamPortal)
        TAG_BOLT            = 705,  // LS5
    };

    struct DrillTag
    {
        std::uint32_t tag;
        char const* name;
    };
    inline std::array<DrillTag, 6> constexpr kDrillTags{ {
        { TAG_BREATH, "breath" }, { TAG_POUNCE, "pounce" }, { TAG_LUNGE, "lunge" }, { TAG_SOOTHE, "soothe" },
        { TAG_PORTAL, "portal" }, { TAG_BOLT, "bolt" },
    } };

    // ----------------------------------------------------------------------------------------------------------------
    // The Stable
    // ----------------------------------------------------------------------------------------------------------------
    enum class PetKind : std::uint8_t
    {
        Zephyra = 0,
        Ripclaw = 1,
        OldCoil = 2,
    };
    std::size_t constexpr kPetCount = 3;

    enum class PetShape : std::uint8_t
    {
        Cone,       // from the pet toward the named player
        Circle,     // on the named player's spot
        Lane,       // from the pet through the named player
    };

    struct PetInfo
    {
        PetKind kind;
        std::uint32_t entry;
        std::uint32_t twinEntry;
        float callPct;              // called when his health falls to this (100: at the pull)
        PetShape shape;
        std::uint32_t hitSpell;
        std::uint32_t lookSpell;
        std::uint32_t tag;
        float followYd;             // circling him: MoveFollow distance and angle (radians)
        float followAngle;
        char const* key;
    };

    inline std::array<PetInfo, kPetCount> constexpr kPets{ {
        { PetKind::Zephyra, NPC_ZEPHYRA, NPC_ZEPHYRA_DREAM, 100.f, PetShape::Cone, SPELL_LIGHTNING_BREATH,
            SPELL_BREATH_LOOK, TAG_BREATH, 5.f, DungeonKit::kPi / 2.f, "zephyra" },
        { PetKind::Ripclaw, NPC_RIPCLAW, NPC_RIPCLAW_DREAM, 70.f, PetShape::Circle, SPELL_POUNCE, SPELL_POUNCE_LOOK,
            TAG_POUNCE, 5.f, DungeonKit::kPi * 1.5f, "ripclaw" },
        { PetKind::OldCoil, NPC_OLD_COIL, NPC_OLD_COIL_DREAM, 40.f, PetShape::Lane, SPELL_LUNGE, SPELL_LUNGE_LOOK,
            TAG_LUNGE, 8.f, DungeonKit::kPi, "old-coil" },
    } };

    inline PetInfo const& PetInfoOf(PetKind kind)
    {
        return kPets[static_cast<std::size_t>(kind)];
    }

    inline std::optional<PetKind> PetOfEntry(std::uint32_t entry)
    {
        for (PetInfo const& p : kPets)
            if (p.entry == entry)
                return p.kind;
        return std::nullopt;
    }

    inline std::optional<PetKind> PetOfTwin(std::uint32_t entry)
    {
        for (PetInfo const& p : kPets)
            if (p.twinEntry == entry)
                return p.kind;
        return std::nullopt;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Numbers (Build spec; section 3.6 reference rows 1,300 / 1,290 normal, 4,120 / 4,110 heroic; s7 #29 A guesses)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // LS2 Kill Command
        std::uint32_t constexpr kKillCommandFirstMs = 8000;
        NH<std::uint32_t> constexpr kKillCommandEveryMs{ 12000, 10000 };
        std::uint32_t constexpr kKillCommandWarnMs = 2000;
        NH<float> constexpr kKillCommandPct{ 20.f, 50.f };
        float constexpr kKingsbloodPct = 20.f;              // per stack, on that pet's hit (no cap)
        float constexpr kConeDeg = 60.f;
        float constexpr kConeYd = 20.f;
        float constexpr kPounceYd = 6.f;
        float constexpr kLaneWidthYd = 6.f;
        float constexpr kLaneYd = 25.f;
        float constexpr kPounceJumpSpeedXY = 20.f;
        float constexpr kPounceJumpSpeedZ = 6.f;
        std::uint32_t constexpr kPounceReturnMs = 1500;     // back to circling him after the landing

        // LS3 the dream (the portal's places, window, limit and timers are WailingCavernsRework.h
        // kDreamPlans[LORD_SERPENTIS], read through FangLordDream.h DreamPlanFor)
        std::uint32_t constexpr kSlumberCastMs = 2500;
        std::uint32_t constexpr kSootheCastMs = 2000;       // the kit's SootheJob (s10 #8 A)
        std::uint32_t constexpr kSleepMs = 20000;
        float constexpr kSleepDamageTakenPct = 50.f;
        std::uint32_t constexpr kFeralCommands = 2;         // per failure (heroic adds; normal caps at this)
        std::uint32_t constexpr kFeralNamedNormal = 2;
        std::uint32_t constexpr kFeralCeiling = 20;         // heroic: no cap; a technical ceiling, logged

        // LS4 Healing Touch
        std::uint32_t constexpr kHealCastMs = 2500;
        std::uint32_t constexpr kHealFirstMs = 12000;
        std::uint32_t constexpr kHealEveryMs = 20000;
        NH<float> constexpr kHealPct{ 10.f, 25.f };         // of the target's max health
        std::uint8_t constexpr kHealKickPriority = 1;

        // LS5 Lightning Bolt
        std::uint32_t constexpr kBoltCastMs = 3000;
        std::uint32_t constexpr kBoltFirstMs = 2000;
        std::uint32_t constexpr kBoltEveryMs = 6000;        // from a cast's start: 3 s bar, 3 s melee
        NH<float> constexpr kBoltPct{ 8.f, 16.f };          // of the tank row (s7 #29 A)
        float constexpr kBoltRangeYd = 40.f;

        std::uint32_t constexpr kBarRetryMs = 1000;

        // Heroic: the raise and King's Guard
        std::uint32_t constexpr kRaiseDelayMs = 20000;
        float constexpr kKingsGuardPctPerPet = 25.f;
        std::uint8_t constexpr kHeroicHolds = 255;          // raises: no cap; the latch's ceiling, logged
        std::uint32_t constexpr kKingsbloodCeiling = 200;   // the aura's counter (the client caps at 255), logged

        // LS6 his side (ruling 23, the digest)
        float constexpr kLeashYd = 30.f;
        std::uint32_t constexpr kLeashBearings = 36;
        float constexpr kLeashInsetYd = 0.5f;               // short of the half's edge

        // The portal (s7 #21 A): the plan's spot while he stands 10-20 yd from it, else the floor point 15 yd from
        // him nearest the plan's spot, inside his leash.
        float constexpr kPortalFromHimYd = 15.f;
        float constexpr kPortalPlanMinYd = 10.f;
        float constexpr kPortalPlanMaxYd = 20.f;
        std::uint32_t constexpr kPortalBearings = 36;

        // Rule 80: the west rim (NM: drops of 6-76 yd at x -160, y -6..12, 47 yd from him); no landing within 3 yd.
        Vec2 constexpr kRimFrom{ -160.f, -6.f };
        Vec2 constexpr kRimTo{ -160.f, 12.f };
        float constexpr kRimMarginYd = 3.f;

        std::uint32_t constexpr kPollMs = 500;              // pets, King's Guard, the kill order
    }

    // Rule 81 (the teaching tier): no normal hit under 1.5 s of warning; the ladder: 20% at 2 s.
    static_assert(Tune::kKillCommandWarnMs >= WailingCavernsRework::kWarningFloorMs);
    static_assert(Tune::kBoltCastMs >= WailingCavernsRework::kWarningFloorMs);
    static_assert(Tune::kKillCommandPct.normal <= 40.f);
    static_assert(Tune::kSootheCastMs == 2000);
    static_assert(SPELL_DREAM_SELF - SPELL_KILL_COMMAND + 1 == kSpellCount);
    static_assert(kSpellSlice.first == SPELL_KILL_COMMAND && kSpellCount <= kSpellSlice.Size());

    // ----------------------------------------------------------------------------------------------------------------
    // LS1 the calls
    // ----------------------------------------------------------------------------------------------------------------

    // The pets due now at `healthPct` that are not yet called (`calledMask`: bit per PetKind). The pull calls Zephyra.
    constexpr std::uint32_t PetsToCall(float healthPct, std::uint32_t calledMask)
    {
        std::uint32_t due = 0;
        for (PetInfo const& p : kPets)
        {
            std::uint32_t const bit = 1u << static_cast<std::uint32_t>(p.kind);
            if (!(calledMask & bit) && healthPct <= p.callPct)
                due |= bit;
        }
        return due;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The pets' state as the rules see it
    // ----------------------------------------------------------------------------------------------------------------
    struct PetState
    {
        bool out = false;           // called and alive (a heroic body lying still is out, not up)
        bool up = false;            // out and standing
        bool asleep = false;        // soothed
        std::uint32_t kingsblood = 0;
        float healthPct = 100.f;
        std::uint32_t callOrder = 0;    // 1 first called; 0 never
    };
    using PetStates = std::array<PetState, kPetCount>;

    // Awake: up and not asleep. Only these answer Kill Command and guard him.
    constexpr bool Awake(PetState const& p)
    {
        return p.up && !p.asleep;
    }

    inline std::uint32_t AwakeCount(PetStates const& pets)
    {
        return std::uint32_t(std::count_if(pets.begin(), pets.end(), [](PetState const& p) { return Awake(p); }));
    }

    // LS2: one pet's hit now (heroic x(1 + 20% a Kingsblood stack)).
    constexpr float KillCommandPct(bool heroic, std::uint32_t kingsblood)
    {
        return Tune::kKillCommandPct(heroic) * (1.f + Tune::kKingsbloodPct / 100.f * float(heroic ? kingsblood : 0));
    }

    // Heroic King's Guard: the stacks (one per awake, living pet) and the damage he takes (1 - 25% a stack).
    constexpr std::uint32_t KingsGuardStacks(bool heroic, std::uint32_t awake)
    {
        return heroic ? std::min<std::uint32_t>(awake, std::uint32_t(kPetCount)) : 0u;
    }

    constexpr float KingsGuardTakenFactor(std::uint32_t stacks)
    {
        float const f = 1.f - Tune::kKingsGuardPctPerPet / 100.f * float(stacks);
        return f > 0.f ? f : 0.f;
    }

    // LS2: how many players a Kill Command names (`eligible` awake players within his leash): 1; feral: normal 2,
    // heroic every one.
    constexpr std::uint32_t NamedCount(bool heroic, bool feral, std::uint32_t eligible)
    {
        std::uint32_t const want = !feral ? 1u : (heroic ? eligible : Tune::kFeralNamedNormal);
        return std::min(want, eligible);
    }

    // LS3 the stake: the feral Kill Commands left after `failures` more (an empty place or an unfinished dreamer
    // each). Normal: the next 2, capped (rule 81: group failures capped on normal). Heroic: 2 more each, no cap but
    // the technical ceiling.
    constexpr std::uint32_t FeralAfter(bool heroic, std::uint32_t charges, std::uint32_t failures)
    {
        if (!failures)
            return charges;
        if (!heroic)
            return std::max(charges, Tune::kFeralCommands);
        std::uint32_t const next = charges + failures * Tune::kFeralCommands;
        return next < Tune::kFeralCeiling ? next : Tune::kFeralCeiling;
    }

    // A dreamer woke: is it the stake (no soothe)? The job wakes clean; the timer, a death, a logout or a lost aura
    // left the job undone; the fight's end (evade, reset, his death, a wipe) and a wake-all are no stake.
    constexpr bool StakeOnWake(DungeonKit::DreamWake why)
    {
        switch (why)
        {
            case DungeonKit::DreamWake::Timer:
            case DungeonKit::DreamWake::Died:
            case DungeonKit::DreamWake::Left:
            case DungeonKit::DreamWake::Lost:
            case DungeonKit::DreamWake::Script:
                return true;
            default:
                return false;
        }
    }

    // LS4: his heal's target: the most wounded pet standing (the lowest health percent; ties to the newest), else
    // himself (nullopt).
    inline std::optional<std::size_t> HealTarget(PetStates const& pets)
    {
        std::optional<std::size_t> best;
        for (std::size_t i = 0; i < kPetCount; ++i)
        {
            PetState const& p = pets[i];
            if (!p.up)
                continue;
            if (!best || p.healthPct < pets[*best].healthPct
                || (p.healthPct == pets[*best].healthPct && p.callOrder > pets[*best].callOrder))
                best = i;
        }
        return best;
    }

    constexpr std::uint32_t HealAmount(bool heroic, std::uint32_t targetMaxHealth)
    {
        return std::uint32_t(float(targetMaxHealth) * Tune::kHealPct(heroic) / 100.f + 0.5f);
    }

    // The bots' kill order (Build spec "Bots"): normal the newest pet standing, then him; heroic a pet only while two
    // or more are awake, the one with the least Kingsblood (ties: the lowest health, then the newest). nullopt: him.
    inline std::optional<std::size_t> KillPick(bool heroic, PetStates const& pets)
    {
        std::optional<std::size_t> best;
        if (!heroic)
        {
            for (std::size_t i = 0; i < kPetCount; ++i)
                if (pets[i].up && (!best || pets[i].callOrder > pets[*best].callOrder))
                    best = i;
            return best;
        }
        if (AwakeCount(pets) < 2)
            return std::nullopt;
        for (std::size_t i = 0; i < kPetCount; ++i)
        {
            PetState const& p = pets[i];
            if (!Awake(p))
                continue;
            if (!best)
            {
                best = i;
                continue;
            }
            PetState const& b = pets[*best];
            if (p.kingsblood != b.kingsblood ? p.kingsblood < b.kingsblood
                : p.healthPct != b.healthPct ? p.healthPct < b.healthPct : p.callOrder > b.callOrder)
                best = i;
        }
        return best;
    }

    // Which pets the dreaming bots soothe, best first (pets standing): heroic the most Kingsblood first; then awake
    // before asleep (a soothe on a sleeping pet only renews it); then the newest.
    inline std::vector<std::size_t> SootheOrder(bool heroic, PetStates const& pets)
    {
        std::vector<std::size_t> out;
        for (std::size_t i = 0; i < kPetCount; ++i)
            if (pets[i].up)
                out.push_back(i);
        std::stable_sort(out.begin(), out.end(), [&pets, heroic](std::size_t a, std::size_t b)
        {
            PetState const& pa = pets[a];
            PetState const& pb = pets[b];
            if (heroic && pa.kingsblood != pb.kingsblood)
                return pa.kingsblood > pb.kingsblood;
            if (pa.asleep != pb.asleep)
                return !pa.asleep;
            return pa.callOrder > pb.callOrder;
        });
        return out;
    }

    // The `bot`th dreaming bot (in guid order) soothes this pet of `order` (more bots than pets: round again).
    inline std::optional<std::size_t> SootherPet(std::vector<std::size_t> const& order, std::size_t bot)
    {
        if (order.empty())
            return std::nullopt;
        return order[bot % order.size()];
    }

    // ----------------------------------------------------------------------------------------------------------------
    // LS6 his side: the leash polygon (the 30 yd circle round his spawn clipped to his half of the cavern, a point a
    // bearing, inset 0.5 yd), and rule 80's west rim
    // ----------------------------------------------------------------------------------------------------------------
    inline Vec2 SpawnXY()
    {
        return { WailingCavernsRework::kSerpentisSpawn.x, WailingCavernsRework::kSerpentisSpawn.y };
    }

    inline std::vector<Vec2> LeashPolygon()
    {
        DungeonKit::Arena const half = WailingCavernsRework::SerpentisArena();
        Vec2 const c = SpawnXY();
        float const z = WailingCavernsRework::kSerpentisSpawn.z;
        std::vector<Vec2> out;
        out.reserve(Tune::kLeashBearings);
        for (std::uint32_t i = 0; i < Tune::kLeashBearings; ++i)
        {
            float const o = float(i) * DungeonKit::kTwoPi / float(Tune::kLeashBearings);
            float r = Tune::kLeashYd;
            if (std::optional<float> const edge = half.RayToEdge(c, z, o))
                r = std::min(r, std::max(0.f, *edge - Tune::kLeashInsetYd));
            out.push_back(DungeonKit::Advance(c, o, r));
        }
        return out;
    }

    // His arena guard: the leash polygon in his half's z band (he holds at its edge; the evade is the half's).
    inline DungeonKit::Arena LeashArena()
    {
        DungeonKit::Arena const half = WailingCavernsRework::SerpentisArena();
        return DungeonKit::Arena(DungeonKit::ArenaRegion::Polygon(LeashPolygon(), half.ZMin(), half.ZMax()));
    }

    // Kill Command's candidates and every pet landing: within 30 yd of his spawn (2D) and inside his half.
    inline bool InLeash(Vec2 p, float z)
    {
        return DungeonKit::Distance(p, SpawnXY()) <= Tune::kLeashYd
            && WailingCavernsRework::SerpentisArena().Contains(p, z);
    }

    inline float RimDistance(Vec2 p)
    {
        return DungeonKit::SegmentDistance(Tune::kRimFrom, Tune::kRimTo, p);
    }

    // Rule 80: a landing (Ripclaw's pounce) inside his leash and 3 yd off the west rim.
    inline bool LandingOk(Vec2 p, float z)
    {
        return InLeash(p, z) && RimDistance(p) >= Tune::kRimMarginYd;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The portal spot (s7 #21 A): the plan's spot (-122.8, -9.8), bearing 100 and 15 yd from his spawn, while he
    // stands 10-20 yd from it; else the 36 points 15 yd round him, the nearest to the plan's spot first.
    // ----------------------------------------------------------------------------------------------------------------
    constexpr bool PlanSpotFits(float himToPlanYd)
    {
        return himToPlanYd >= Tune::kPortalPlanMinYd && himToPlanYd <= Tune::kPortalPlanMaxYd;
    }

    inline std::vector<Vec2> PortalRing(Vec2 him, Vec2 plan)
    {
        std::vector<Vec2> out;
        out.reserve(Tune::kPortalBearings);
        for (std::uint32_t i = 0; i < Tune::kPortalBearings; ++i)
            out.push_back(DungeonKit::Advance(him, float(i) * DungeonKit::kTwoPi / float(Tune::kPortalBearings),
                Tune::kPortalFromHimYd));
        std::stable_sort(out.begin(), out.end(), [plan](Vec2 a, Vec2 b)
        {
            return DungeonKit::Distance(a, plan) < DungeonKit::Distance(b, plan);
        });
        return out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Bars: the portal first (a set piece on a timer), then the heal, then the bolt
    // ----------------------------------------------------------------------------------------------------------------
    enum class Bar : std::uint8_t
    {
        None,
        Slumber,
        Heal,
        Bolt,
    };

    constexpr Bar NextBar(bool slumberDue, bool healDue, bool boltDue)
    {
        if (slumberDue)
            return Bar::Slumber;
        if (healDue)
            return Bar::Heal;
        if (boltDue)
            return Bar::Bolt;
        return Bar::None;
    }

    inline char const* BarName(Bar bar)
    {
        switch (bar)
        {
            case Bar::Slumber:
                return "slumber";
            case Bar::Heal:
                return "heal";
            case Bar::Bolt:
                return "bolt";
            default:
                return "none";
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rule 18 numbers (the report's table)
    // ----------------------------------------------------------------------------------------------------------------
    float constexpr kGroupDpsNormal = 222.f;        // s3.6: 3 DPS at 60 + the tank at 70%
    float constexpr kGroupDpsHeroic = 4625.f;

    // Seconds to kill one pet at `groupDps` (asleep: +50% damage taken).
    constexpr float PetKillSeconds(float petHealth, float groupDps, bool asleep)
    {
        return petHealth / (groupDps * (asleep ? 1.f + Tune::kSleepDamageTakenPct / 100.f : 1.f));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The hard mode's echo (MutanusFight.h, D9H layer 1 at 40%): Serpentis's Kill Command, a shade pet attacks a named
    // player with the cone, the circle or the lane in turn, 2 s, 50% plus Weakened (S:1689). D9H registers its own
    // zones from this; the spells are this slice's hits.
    // ----------------------------------------------------------------------------------------------------------------
    struct KillCommandEcho
    {
        std::array<PetShape, kPetCount> order;     // in turn
        float coneDeg;
        float coneYd;
        float circleYd;
        float laneWidthYd;
        float laneYd;
        std::uint32_t warnMs;
        float pct;
        bool weakened;
        std::array<std::uint32_t, kPetCount> spellIds;
        std::array<std::uint32_t, kPetCount> tags;
    };
    KillCommandEcho constexpr kKillCommandEcho{ { { PetShape::Cone, PetShape::Circle, PetShape::Lane } },
        Tune::kConeDeg, Tune::kConeYd, Tune::kPounceYd, Tune::kLaneWidthYd, Tune::kLaneYd, Tune::kKillCommandWarnMs,
        50.f, true, { { SPELL_LIGHTNING_BREATH, SPELL_POUNCE, SPELL_LUNGE } },
        { { TAG_BREATH, TAG_POUNCE, TAG_LUNGE } } };
}

#endif
