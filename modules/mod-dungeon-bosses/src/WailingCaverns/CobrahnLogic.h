/*
 * mod-dungeon-bosses, Wailing Caverns D3: Lord Cobrahn (3669) and the Dream Serpent, the pure rules (no engine
 * headers; host-tested by tests/wailing_caverns_cobrahn_test.cpp). The fight is boss_lord_cobrahn_rework.cpp; the data
 * (spells, the two helpers, texts) apps/dbc-tools source/npcs/wailing_caverns/lord_cobrahn.py and the rev
 * data/sql/updates/pending_db_world/rev_lord_cobrahn_wailing_caverns.sql.
 *
 * Spec: docs/dungeons/wailing-caverns-rework.md "## Lord Cobrahn" (Build spec), "## The Shared Dream"; handoff section
 * 3.5 D3 digest, rules 76-84, the kick table (Healing Touch kickable, the druid body only, before 30% on normal;
 * Druid's Slumber and the Serpent Strike rear never; Venom Poison, a dispel reward; the terrors not dispellable),
 * section 3.6 (health, reference rows), 3.8 (his cavern), 3.9 rows 1 and 4; s10 / s7 #20 A (the portal and the heroic
 * Waking Light at (-136.1, 414.4, -71.9), the tank east or west of him, short south lanes accepted), #28 A, #29 A,
 * #30 (d) (normal one pool, heroic the 10 s rise), #12 A (bots never attack the Fragment).
 *
 *   CB1 Two bodies       Lord Cobrahn awake, the Dream Serpent rooted on his spawn in the dream (phase 2), each hit
 *                        only from its own world. Normal: one pool (the kit's SharedHealthPool). Heroic: 200,000 each.
 *   CB2 Serpent Strike   every 10 s the serpent rears and strikes an 8 yd lane from itself through a random player of
 *                        either world, to the cavern's wall: the dream lane drawn the whole 3 s rear, the awake lane
 *                        (the shimmer) only the last 1.5 s; one strike, both land together: 30% / 60% + Weakened in
 *                        either world (heroic: + Venom 5% a second for 10 s, Poison).
 *   CB3 The stagger      100 / 3,750 damage to the serpent inside the rear cancels the strike: both bodies Recoil
 *                        (+25% damage taken, 6 s).
 *   CB4 Druid's Slumber  normal: a 2.5 s bar (never kickable, rule 83), the Dream Portal (1 place, from 15 s, every
 *                        30 s, the dream 20 s: two strikes). Heroic: the open door (the portal and the Waking Light,
 *                        both at the pull, never closed, no place limit: the kit's DreamCrossing).
 *   CB5 The merge        normal at 30%: the portal shut, every dreamer woken, the serpent gone; Cobrahn is the
 *                        serpent: plain lanes from him (2 s, 40% + Weakened) and his bites stack Venom on the tank (1%
 *                        of the tank row a second a stack, 10 s, cap 5, Poison).
 *   CB6 Healing Touch    a 2.5 s kickable bar from 12 s every 20 s (the druid body; normal before the merge): heals
 *                        5% (heroic: the lower body 10%).
 *   CB7 Lightning Bolt   a 3 s bar at his victim (the druid body), 8% / 16% of the tank row; melee between.
 *   Heroic: CB8 Twin Death (a body that dies holds at 1 health 10 s; the other dies inside it or the first rises at
 *   30%), CB9 One Soul (+10% damage and strike speed per 5% gap, no cap), CB10 the terrors (a stack of the world's
 *   terror every 5 s, 1% a second a stack, no cap), CB11 Shudder (each crossing: 5% to everyone, both worlds).
 */

#ifndef MOD_DUNGEON_BOSSES_WAILING_CAVERNS_COBRAHN_LOGIC_H
#define MOD_DUNGEON_BOSSES_WAILING_CAVERNS_COBRAHN_LOGIC_H

#include "DungeonKitDreamLogic.h"
#include "DungeonKitLogic.h"
#include "DungeonKitMath.h"
#include "WailingCavernsRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>

namespace WailingCavernsCobrahn
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;
    using WailingCavernsRework::IdSlice;

    // ----------------------------------------------------------------------------------------------------------------
    // Ids (section 3.3: spells 219560-219619, creatures 301770-301774, GOs 301547-301548)
    // ----------------------------------------------------------------------------------------------------------------
    IdSlice constexpr kSpellSlice = WailingCavernsRework::kSpellsCobrahn;
    IdSlice constexpr kCreatureSlice{ 301770, 301774 };
    IdSlice constexpr kGameObjectSlice{ 301547, 301548 };

    enum CobrahnSpells : std::uint32_t
    {
        SPELL_SERPENT_STRIKE        = 219560,   // CB2 every lane (dream, shimmer, merged): resolve copy, Nature
        SPELL_SERPENT_REAR          = 219561,   // CB2 the serpent's 3 s rear bar (InterruptFlags 0; look and bar only)
        SPELL_RECOIL                = 219562,   // CB3 both bodies +25% damage taken, 6 s (SV 90554)
        SPELL_SERPENT_FORM          = 219563,   // CB5 the merge's look on him (SV 813); the script sets the display
        SPELL_VENOM_BITE            = 219564,   // CB5 normal: his bites' Poison, 1% a second a stack, 10 s, cap 5
        SPELL_VENOM_STRIKE          = 219565,   // CB2 heroic: the strike's rider, Poison, 5% a second, 10 s
        SPELL_WAKING_NIGHTMARE      = 219566,   // CB10 heroic: the awake terror, 1% a second a stack (SV 90554)
        SPELL_DEEP_TERRORS          = 219567,   // CB10 heroic: the dream terror, 1% a second a stack (SV 94007)
        SPELL_SHUDDER               = 219568,   // CB11 heroic: 5% to everyone, both worlds: resolve copy, Shadow
        SPELL_SHUDDER_LOOK          = 219569,   // CB11 look: the shake (SV 8083) on both bodies
        SPELL_TWIN_RISE             = 219570,   // CB8 look: a body rises (SV 344)
        SPELL_ONE_SOUL              = 219571,   // CB9 heroic: +10% damage done a stack, both bodies (SV 90554)
        SPELL_HEALING_TOUCH         = 219572,   // CB6 the 2.5 s kickable bar (5187's copy: Nature, InterruptFlags 15)
        SPELL_HEALING_TOUCH_HEAL    = 219573,   // CB6 the heal itself (instant, the amount by script; SV 58)
        SPELL_LIGHTNING_BOLT        = 219574,   // CB7 the 3 s bar (a copy of 9532; InterruptFlags 0)
        SPELL_LIGHTNING_BOLT_HIT    = 219575,   // CB7 its hit: resolve copy, Nature
        SPELL_DRUIDS_SLUMBER        = 219576,   // CB4 the 2.5 s portal bar (Shadow, InterruptFlags 0, rule 83)
        SPELL_WAKING_LIGHT_LOOK     = 219577,   // CB4 heroic: the Waking Light's pillar on its stalker (SV 7402)
        SPELL_DREAM_SERPENT_LOOK    = 219578,   // CB1 the ghost on the Dream Serpent (SV 14991)
    };
    std::uint32_t constexpr kSpellCount = 19;       // 219579-219619 spare

    enum CobrahnCreatures : std::uint32_t
    {
        NPC_DREAM_SERPENT   = 301770,   // CB1 the second body: phase 2, rooted, no melee (CDI 4435), its own AI
        NPC_WAKING_LIGHT    = 301771,   // CB4 heroic: the Waking Light's look (an invisible stalker in phase 2)
    };

    enum CobrahnGameObjects : std::uint32_t
    {
        GO_WAKING_LIGHT     = 301547,   // CB4 heroic: the dream's door back (a kDwellObjectScript job object)
    };

    char constexpr kSerpentScriptName[] = "npc_wc_dream_serpent";

    // The looks the script sets (_visuals.py): the serpent's display (the merge transforms him into it too).
    std::uint32_t constexpr kDisplaySerpent = 4435;         // DISPLAY_SERPENT (Serpent green x1.5, 13.5 yd long)
    std::uint32_t constexpr kEmoteRear = 474;               // EMOTE_READY_SPELL_OMNI: the serpent's rear (anim 52)

    // creature_text 3669 (the stock aggro yell is group 0; the rev adds 1-6).
    enum CobrahnTexts : std::uint8_t
    {
        SAY_AGGRO       = 0,    // stock: "You will never wake the dreamer!"
        EMOTE_SLUMBER   = 1,    // "%s opens a door into the dream. Something vast is coiled inside!"
        EMOTE_SHIMMER   = 2,    // "The air shimmers as something strikes from the dream!"
        EMOTE_STAGGER   = 3,    // "The Dream Serpent reels, and %s recoils with it!"
        SAY_MERGE       = 4,    // "Enough! See what I truly am!"
        EMOTE_TWIN_RISE = 5,    // "One half of %s still lives. The other stirs again!"
        SAY_DEATH       = 6,    // "The dreamer... sleeps on..."
    };

    // Registry tags (drill row 4's block 670-679; row 1's 640-649 are G1-A's phased-bot drill). Every one is posted by
    // the live fight (rule 29); 676 is the kit crossing's door Soaks, 675 the normal portal's.
    enum CobrahnTags : std::uint32_t
    {
        TAG_STRIKE_DREAM    = 670,  // CB2 the dream lane (3 s, dream only)
        TAG_STRIKE_AWAKE    = 671,  // CB2 the shimmer (1.5 s, awake only)
        TAG_STRIKE_MERGED   = 672,  // CB5 normal: the merged plain lane (2 s, awake); also the D9H echo
        TAG_BOLT            = 673,  // CB7
        TAG_SHUDDER         = 674,  // CB11 heroic (both worlds)
        TAG_PORTAL          = 675,  // CB4 normal: the portal's bot Soak (the kit's DreamPortal)
        TAG_CROSSING        = 676,  // CB4 heroic: the doors' bot Soaks (the kit's DreamCrossing)
        TAG_PARK            = 677,  // the tank's spot east or west of him (s10 / s7 #20 A)
    };

    struct DrillTag
    {
        std::uint32_t tag;
        char const* name;
    };
    inline std::array<DrillTag, 8> constexpr kDrillTags{ {
        { TAG_STRIKE_DREAM, "strike-dream" }, { TAG_STRIKE_AWAKE, "strike-awake" },
        { TAG_STRIKE_MERGED, "strike-merged" }, { TAG_BOLT, "bolt" }, { TAG_SHUDDER, "shudder" },
        { TAG_PORTAL, "portal" }, { TAG_CROSSING, "crossing" }, { TAG_PARK, "park" },
    } };

    // ----------------------------------------------------------------------------------------------------------------
    // Numbers (Build spec; section 3.6 reference rows 1,300 / 1,290 normal, 4,120 / 4,110 heroic; s7 #29 A guesses)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // CB2 Serpent Strike
        std::uint32_t constexpr kStrikeEveryMs = 10000;
        std::uint32_t constexpr kStrikeFirstMs = 10000;     // the first strike lands at 10 s (its rear from 7 s)
        std::uint32_t constexpr kRearMs = 3000;             // the dream's warning: the whole rear
        std::uint32_t constexpr kShimmerMs = 1500;          // the awake warning: the last 1.5 s
        float constexpr kLaneWidthYd = 8.f;
        float constexpr kLaneOverrunYd = 40.f;              // through the player to the wall (clipped by the room)
        float constexpr kLaneInsetYd = 0.5f;
        float constexpr kLaneMinYd = 6.f;                   // a lane never shorter (a target on the serpent's spot)
        NH<float> constexpr kStrikePct{ 30.f, 60.f };
        // Heroic: with nobody in the dream the serpent strikes twice as often; One Soul 10% faster per stack. No cap
        // (rule 48): the technical floor keeps one strike in flight (the 3 s rear) and is logged when it binds.
        std::uint32_t constexpr kNoDreamerSpeedup = 2;
        std::uint32_t constexpr kStrikeFloorMs = 3500;

        // CB3 the stagger
        NH<std::uint32_t> constexpr kStaggerDamage{ 100, 3750 };     // U2 B amended: normal 100 (was 180)
        std::uint32_t constexpr kRecoilMs = 6000;
        std::uint32_t constexpr kRecoilPct = 25;

        // CB4 Druid's Slumber (the places, window, limit and timers: WailingCavernsRework.h
        // kDreamPlans[LORD_COBRAHN] through FangLordDream.h DreamPlanFor)
        std::uint32_t constexpr kSlumberCastMs = 2500;
        std::uint32_t constexpr kBarRetryMs = 1000;

        // CB5 the merge (normal)
        float constexpr kMergePct = 30.f;
        std::uint32_t constexpr kMergedWarnMs = 2000;
        float constexpr kMergedStrikePct = 40.f;
        std::uint32_t constexpr kMergedFirstMs = 6000;      // the first plain lane after the merge
        std::uint32_t constexpr kVenomBiteHundredths = 100; // 1% of the tank row a second a stack (DT pins it)
        std::uint32_t constexpr kVenomBiteMs = 10000;
        std::uint32_t constexpr kVenomBiteCap = 5;

        // CB6 Healing Touch
        std::uint32_t constexpr kHealCastMs = 2500;
        std::uint32_t constexpr kHealFirstMs = 12000;
        std::uint32_t constexpr kHealEveryMs = 20000;
        NH<float> constexpr kHealPct{ 5.f, 10.f };          // normal: of the pool (his max); heroic: the lower body's
        std::uint8_t constexpr kHealKickPriority = 1;

        // CB7 Lightning Bolt
        std::uint32_t constexpr kBoltCastMs = 3000;
        std::uint32_t constexpr kBoltFirstMs = 2000;
        std::uint32_t constexpr kBoltEveryMs = 6000;        // from a cast's start: 3 s bar, 3 s melee (D1's rule)
        NH<float> constexpr kBoltPct{ 8.f, 16.f };          // of the tank row (s7 #29 A)

        // CB8 Twin Death (heroic)
        std::uint32_t constexpr kTwinWindowMs = 10000;
        float constexpr kTwinRisePct = 30.f;
        std::uint8_t constexpr kTwinHolds = 255;            // "every time": the HeldBody's counter (rule 48 ceiling)

        // CB9 One Soul (heroic)
        float constexpr kSoulGapStepPct = 5.f;
        float constexpr kSoulStepMul = 0.10f;               // +10% damage and +10% strike speed a stack
        std::uint32_t constexpr kSoulCeiling = 20;          // a 100% gap: 20 stacks, the most two bodies can show
        std::uint32_t constexpr kSoulReassertMs = 1000;     // rule 25

        // CB10 the terrors (heroic)
        std::uint32_t constexpr kTerrorEveryMs = 5000;
        std::uint32_t constexpr kTerrorHundredths = 100;    // 1% a second a stack (DT pins it)
        std::uint32_t constexpr kTerrorCeiling = 255;       // no cap (spec); the client counter (rules 25, 48)
        std::uint32_t constexpr kCrossAtStacks = 4;         // the bots' crossing (KT-WC's CrossingRules default)

        // CB11 Shudder and the heroic Venom
        float constexpr kShudderPct = 5.f;
        std::uint32_t constexpr kVenomStrikeHundredths = 500;
        std::uint32_t constexpr kVenomStrikeMs = 10000;

        // The tank's spot (s7 #20 A): east or west of the serpent's spot, so the melee stand off the lanes' origin.
        // Frame +x north, +y west: bearing 90 degrees is west, 270 east.
        float constexpr kParkOffsetYd = 8.f;
        float constexpr kParkRadiusYd = 4.f;
        std::uint32_t constexpr kParkLifeMs = 30000;
        std::uint32_t constexpr kParkRenewMs = 25000;

        std::uint32_t constexpr kPollMs = 250;
        float constexpr kFloorProbeYd = 4.f;
    }

    // Rule 81 (the teaching tier): no normal hit under 1.5 s of warning, and the ladder (30% at 1.5 s, 40% at 2 s).
    static_assert(Tune::kShimmerMs >= WailingCavernsRework::kWarningFloorMs);
    static_assert(Tune::kRearMs >= WailingCavernsRework::kWarningFloorMs);
    static_assert(Tune::kMergedWarnMs >= WailingCavernsRework::kWarningFloorMs);
    static_assert(Tune::kBoltCastMs >= WailingCavernsRework::kWarningFloorMs);
    static_assert(Tune::kStrikePct.normal <= 30.f && Tune::kMergedStrikePct <= 40.f);
    static_assert(Tune::kShimmerMs < Tune::kRearMs);
    static_assert(Tune::kStrikeFloorMs > Tune::kRearMs);
    static_assert(SPELL_DREAM_SERPENT_LOOK - SPELL_SERPENT_STRIKE + 1 == kSpellCount);
    static_assert(kSpellSlice.first == SPELL_SERPENT_STRIKE && kSpellCount <= kSpellSlice.Size());

    // ----------------------------------------------------------------------------------------------------------------
    // CB2 Serpent Strike: timing and damage
    // ----------------------------------------------------------------------------------------------------------------

    // The awake lane is registered this long after the rear starts, so both lanes land in the same tick.
    constexpr std::uint32_t ShimmerDelayMs()
    {
        return Tune::kRearMs - Tune::kShimmerMs;
    }

    // The first rear starts here (so the first strike lands at kStrikeFirstMs).
    constexpr std::uint32_t FirstRearMs()
    {
        return Tune::kStrikeFirstMs - Tune::kRearMs;
    }

    // CB9 One Soul: stacks for a gap of the two bodies' health percents (5% a stack; the ceiling is a full gap).
    inline std::uint32_t OneSoulStacks(float pctA, float pctB)
    {
        float const gap = std::fabs(pctA - pctB);
        std::uint32_t const stacks = std::uint32_t(std::floor(gap / Tune::kSoulGapStepPct + 0.0001f));
        return std::min(stacks, Tune::kSoulCeiling);
    }

    constexpr float SoulMultiplier(std::uint32_t stacks)
    {
        return 1.f + Tune::kSoulStepMul * float(stacks);
    }

    struct StrikePeriod
    {
        std::uint32_t ms = Tune::kStrikeEveryMs;
        bool floored = false;   // the technical floor bound it (logged)
    };

    // The time from one rear to the next. Normal (and the merged lanes): 10 s. Heroic: 10 s, faster by One Soul
    // (10% a stack: the period over 1 + 0.1 x stacks), twice as often with nobody in the dream; never under the floor.
    inline StrikePeriod StrikePeriodFor(bool heroic, std::uint32_t soulStacks, bool anyDreamer)
    {
        StrikePeriod out;
        if (!heroic)
            return out;
        float ms = float(Tune::kStrikeEveryMs) / SoulMultiplier(soulStacks);
        if (!anyDreamer)
            ms /= float(Tune::kNoDreamerSpeedup);
        if (ms < float(Tune::kStrikeFloorMs))
        {
            out.ms = Tune::kStrikeFloorMs;
            out.floored = true;
            return out;
        }
        out.ms = std::uint32_t(ms + 0.5f);
        return out;
    }

    // A strike's damage (% of the reference row; the tank row on the tank): normal 30, merged 40, heroic 60 x One Soul.
    constexpr float StrikePct(bool heroic, bool merged, std::uint32_t soulStacks)
    {
        if (merged)
            return Tune::kMergedStrikePct;
        return heroic ? Tune::kStrikePct.heroic * SoulMultiplier(soulStacks) : Tune::kStrikePct.normal;
    }

    constexpr float BoltPct(bool heroic, std::uint32_t soulStacks)
    {
        return heroic ? Tune::kBoltPct.heroic * SoulMultiplier(soulStacks) : Tune::kBoltPct.normal;
    }

    // CB3: the rear's damage to the serpent cancels the strike.
    constexpr bool Staggered(std::uint64_t rearDamage, bool heroic)
    {
        return rearDamage >= Tune::kStaggerDamage(heroic);
    }

    // CB5: the normal merge at 30% (once).
    constexpr bool MergeDue(bool heroic, bool merged, float healthPct)
    {
        return !heroic && !merged && healthPct <= Tune::kMergePct;
    }

    // The lane from the serpent through the target to the cavern's wall (DungeonKitLogic.h LineStrikePath on his room):
    // a target on the serpent's spot keeps `fallbackFacing`; never shorter than kLaneMinYd.
    inline DungeonKit::LinePath StrikeLane(Vec2 from, float fromZ, Vec2 target, float fallbackFacing,
        DungeonKit::Arena const& room)
    {
        DungeonKit::LinePath path = DungeonKit::LineStrikePath(from, target, Tune::kLaneOverrunYd, fallbackFacing,
            &room, fromZ, Tune::kLaneInsetYd);
        if (path.length < Tune::kLaneMinYd)
        {
            path.length = Tune::kLaneMinYd;
            path.end = DungeonKit::Advance(from, path.facing, path.length);
        }
        return path;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // CB6 Healing Touch (heroic: the body with less health, among the bodies standing)
    // ----------------------------------------------------------------------------------------------------------------
    enum class Body : std::uint8_t
    {
        None,
        Cobrahn,
        Serpent,
    };

    inline char const* BodyName(Body b)
    {
        switch (b)
        {
            case Body::Cobrahn:
                return "cobrahn";
            case Body::Serpent:
                return "serpent";
            default:
                return "none";
        }
    }

    // Normal: always him (the pool). Heroic: the standing body with less health (a tie: him); a fallen one is never
    // healed (the twin death runs its own clock).
    constexpr Body HealTarget(bool heroic, float cobrahnPct, bool cobrahnUp, float serpentPct, bool serpentUp)
    {
        if (!heroic)
            return cobrahnUp ? Body::Cobrahn : Body::None;
        if (cobrahnUp && serpentUp)
            return serpentPct < cobrahnPct ? Body::Serpent : Body::Cobrahn;
        if (cobrahnUp)
            return Body::Cobrahn;
        return serpentUp ? Body::Serpent : Body::None;
    }

    constexpr std::uint32_t HealAmount(bool heroic, std::uint32_t maxHealth)
    {
        return std::uint32_t(float(maxHealth) * Tune::kHealPct(heroic) / 100.f + 0.5f);
    }

    // His next bar when he is free (the druid body; none after the merge): the portal first (a set piece on a timer),
    // then the heal, then the bolt.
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

    // F-1c (R-1-N M1, R-1-S M1): a bar that ended without OnSpellCast or OnSpellFailed. The engine fails a cast on
    // completion (CheckCast: the target dreaming, dead, out of line of sight or range) and calls neither hook, so the
    // bar state would gate every later bar and the melee for good. Checked every tick before the gate.
    constexpr bool BarLost(Bar bar, bool castRunning)
    {
        return bar != Bar::None && !castRunning;
    }

    // F-1c (R-1-N N1): a failed Healing Touch counts as a kick only while he stands. Heroic: his fall (HeldBody's
    // LieDown) interrupts the bar through OnSpellFailed with nobody kicking.
    constexpr bool HealFailCountsAsKick(Bar bar, bool fallen)
    {
        return bar == Bar::Heal && !fallen;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // CB8 Twin Death (heroic): one body down holds a 10 s window
    // ----------------------------------------------------------------------------------------------------------------

    // A lethal hit on one body: hold it (a fall) while the other stands; let it die when the other already lies.
    enum class LethalCall : std::uint8_t
    {
        Hold,       // the first body down: a held fall, the window opens
        BothDie,    // the second body inside the window: it dies, and the first is finished with it
    };

    constexpr LethalCall OnLethal(bool otherFallen)
    {
        return otherFallen ? LethalCall::BothDie : LethalCall::Hold;
    }

    // The window's clock: which body lies and for how long. Expired: it rises at 30%.
    class TwinDeathClock
    {
    public:
        // A body fell. False when one already lies (that is BothDie, not a new window).
        bool Fell(Body body)
        {
            if (_fallen != Body::None || body == Body::None)
                return false;
            _fallen = body;
            _ms = 0;
            return true;
        }

        // True once, the update the window runs out: the fallen body rises.
        bool Update(std::uint32_t diffMs)
        {
            if (_fallen == Body::None)
                return false;
            bool const before = _ms < Tune::kTwinWindowMs;
            _ms += diffMs;
            return before && _ms >= Tune::kTwinWindowMs;
        }

        // The rise or the double death closes it.
        void Close()
        {
            _fallen = Body::None;
            _ms = 0;
        }

        Body Fallen() const { return _fallen; }
        bool Open() const { return _fallen != Body::None; }
        std::uint32_t LeftMs() const { return _ms >= Tune::kTwinWindowMs ? 0u : Tune::kTwinWindowMs - _ms; }

    private:
        Body _fallen = Body::None;
        std::uint32_t _ms = 0;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // CB10 the terrors (heroic): a stack of the world's terror every 5 s a player stays in it
    // ----------------------------------------------------------------------------------------------------------------

    // A player's clock in its world: the stacks it gains now (0, 1 or more on a long tick); the clock keeps the rest.
    // Crossing (or death) resets the clock to 0.
    inline std::uint32_t TerrorTicks(std::uint32_t& clockMs, std::uint32_t diffMs)
    {
        clockMs += diffMs;
        std::uint32_t const n = clockMs / Tune::kTerrorEveryMs;
        clockMs %= Tune::kTerrorEveryMs;
        return n;
    }

    // The spec's terror pace (S:822): 20 s in one world is 4 stacks, about 30% taken; 30 s is 6 stacks, about 75%.
    // The percent of the reference row taken in `seconds` in one world (stacks grow every 5 s, 1% a second each).
    constexpr float TerrorTakenPct(std::uint32_t seconds)
    {
        float pct = 0.f;
        for (std::uint32_t s = 1; s <= seconds; ++s)
            pct += float(s / (Tune::kTerrorEveryMs / 1000)) * float(Tune::kTerrorHundredths) / 100.f;
        return pct;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The tank's spot (s7 #20 A): 8 yd east or west of the serpent's spot (the portal is north, the lanes south short)
    // ----------------------------------------------------------------------------------------------------------------
    inline std::array<Vec2, 2> ParkCandidates(Vec2 serpent)
    {
        float constexpr kHalfPi = DungeonKit::kTwoPi / 4.f;
        return { { DungeonKit::Advance(serpent, kHalfPi, Tune::kParkOffsetYd),
            DungeonKit::Advance(serpent, 3.f * kHalfPi, Tune::kParkOffsetYd) } };
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rule 18 numbers (the report's table)
    // ----------------------------------------------------------------------------------------------------------------
    float constexpr kSpecDpsPerPlayerNormal = 60.f;         // S:376: 60 per DPS at 20
    float constexpr kSpecDpsPerPlayerHeroic = 1250.f;

    // The dreamers' DPS the stagger needs in the 3 s rear.
    constexpr float StaggerDps(bool heroic)
    {
        return float(Tune::kStaggerDamage(heroic)) * 1000.f / float(Tune::kRearMs);
    }

    static_assert(StaggerDps(false) <= kSpecDpsPerPlayerNormal + 0.01f);    // one DPS, below the spec's normal target
    static_assert(StaggerDps(true) <= 2.f * kSpecDpsPerPlayerHeroic);       // two heroic dreamers

    // ----------------------------------------------------------------------------------------------------------------
    // The hard mode's echo (MutanusFight.h, D9H layer 1 at 20%): Cobrahn's serpent, Serpent Strike, an 8 yd lane at a
    // random player every 10 s, 2 s warning, 60% plus Weakened (S:1691). D9H registers its own lane from this; the
    // spell is this slice's strike hit.
    // ----------------------------------------------------------------------------------------------------------------
    struct SerpentEcho
    {
        float widthYd;
        std::uint32_t warnMs;
        float pct;
        bool weakened;
        std::uint32_t everyMs;
        float overrunYd;
        std::uint32_t spellId;
        std::uint32_t tag;
    };
    SerpentEcho constexpr kSerpentEcho{ Tune::kLaneWidthYd, 2000, 60.f, true, 10000, Tune::kLaneOverrunYd,
        SPELL_SERPENT_STRIKE, TAG_STRIKE_MERGED };
}

#endif
