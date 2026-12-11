/*
 * mod-dungeon-bosses, Razorfen Kraul D5: Earthcaller Halmgar's pure rules and numbers (the 30% rare). Build spec
 * docs/dungeons/razorfen-kraul-rework.md "Earthcaller Halmgar (rare)" (S:721-780); handoff section 3.5 D5 digest, 3.6,
 * 3.8, section 7 #12 A (his own Stone Rumbler and Earthbind Totem), #17 A (the saved roll is the instance's), #21 A
 * (the heroic wind-up is 4 s) and #33 A (placeholder numbers). No engine headers
 * (tests/razorfen_kraul_halmgar_test.cpp).
 *
 *   Spells     the WP's ids, inside kSpellsHalmgar (220650-220669), declared in apps/dbc-tools
 *              source/npcs/razorfen_kraul/earthcaller_halmgar.py
 *   Tune       every percent and cadence (rule 24), the teaching ladder and the walk-out sums asserted
 *   SlamStep   one totem's slam on the Rumbler's clock: its bar's start, length and spell, and the circle's warning
 *   Growth     heroic: a slam that lands on a living totem makes the Rumbler 15% stronger (no design cap; a kill
 *              resets it, R-1-B Q1 C) and bigger up to a visual cap that keeps its melee reach nominal
 *   Clock      the totem volley's next due time (RB-17: a late beat never starves the next one)
 *
 * The mechanic (S:739-750): every 12 s from 6 s Halmgar sets an Earthbind Totem at a random player's feet (the tank
 * included; heroic two totems under two players). The totem slows everyone within 8 yd by 50% (heroic 70%). The Stone
 * Rumbler turns to it and winds up 3 s (heroic 4 s: s7 #21 A), then slams an 8 yd circle around it for 40% (heroic 60%)
 * of the reference row and Weakened. Heroic slams the second totem 2 s after the first. Players walk out or kill the
 * totem first (the reward: they leave at full speed). Kill Halmgar and the Rumbler crumbles; kill the Rumbler and he
 * calls another after 5 s.
 *
 * The rare's roll (30% up, once per instance) is the instance's: this fight consumes RazorfenKraulRework.h
 * RareDespawnNow (his Reset() and the instance's watch both read it) and never rolls.
 *
 * Frame as RazorfenKraulRework.h: +x north, +y west; the room is its HalmgarArena (647 sq yd, rim drops 5 to 22 yd).
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_HALMGAR_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_HALMGAR_LOGIC_H

#include "RazorfenKraulRework.h"
#include <algorithm>
#include <cstdint>

namespace RazorfenKraulHalmgar
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    // Every spell of this WP sits in this slice (RazorfenKraulRework.h; ids.yaml reservation `razorfen_kraul`).
    inline constexpr RazorfenKraulRework::IdSlice kSpellSlice = RazorfenKraulRework::kSpellsHalmgar;
    inline constexpr std::uint32_t kSlot = RazorfenKraulRework::BOSS_HALMGAR;

    enum HalmgarSpells : std::uint32_t
    {
        SPELL_LIGHTNING_BOLT        = kSpellSlice.first + 0,    // 220650 the 3 s bar at his victim (a copy of 9532)
        SPELL_LIGHTNING_BOLT_HIT    = kSpellSlice.first + 1,    // 220651 the landed bolt (resolve copy, Nature)
        SPELL_TOTEM_LAND            = kSpellSlice.first + 2,    // 220652 the totem set down (a dust poof, SV 12200)
        SPELL_SLOW                  = kSpellSlice.first + 3,    // 220653 the totem's slow, normal: 50% for 1 s
        SPELL_SLOW_HEROIC           = kSpellSlice.first + 4,    // 220654 the same, heroic: 70%
        SPELL_SLAM_WINDUP           = kSpellSlice.first + 5,    // 220655 the Rumbler's bar, normal: 3 s (SV 858)
        SPELL_SLAM_WINDUP_HEROIC    = kSpellSlice.first + 6,    // 220656 heroic, the first slam: 4 s (s7 #21 A)
        SPELL_SLAM_WINDUP_SECOND    = kSpellSlice.first + 7,    // 220657 heroic, the second slam: 2 s after the first
        SPELL_GROUND_SLAM_HIT       = kSpellSlice.first + 8,    // 220658 the slam's hit (resolve copy, Physical)
        SPELL_SUMMON_RUMBLER        = kSpellSlice.first + 9,    // 220659 the Rumbler called up (a look; 8270's copy)
        SPELL_SLAM_LOOK             = kSpellSlice.first + 10,   // 220660 the impact on the totem's spot (SV 94051)
        SPELL_SLOW_LOOK             = kSpellSlice.first + 11,   // 220661 the slow area's pulse on the totem (SV 145)
        // 220662-220669 spare
    };
    static_assert(SPELL_SLOW_LOOK <= kSpellSlice.last, "Halmgar's spells must stay in his slice");
    inline constexpr std::uint32_t kSpellsUsed = 12;

    // His two creatures (RazorfenKraulRework.h NPC_STONE_RUMBLER 301889, NPC_EARTHBIND_TOTEM 301890, in 301870-301919).
    static_assert(RazorfenKraulRework::kCreaturesReservation.Contains(RazorfenKraulRework::NPC_STONE_RUMBLER)
        && RazorfenKraulRework::kCreaturesReservation.Contains(RazorfenKraulRework::NPC_EARTHBIND_TOTEM),
        "Halmgar's creatures must stay in the Razorfen Kraul reservation");

    // Registry tags (D5's block 800-809, handoff 3.9 row 6; a tag is read inside one owner's encounter only). 800 and
    // 801 are the drill's own (G1 row 6: the afflict reporter and the totem MissedSoak): the live fight never posts
    // them, the numbers stay reserved here so no later tag takes them.
    enum HalmgarTags : std::uint32_t
    {
        TAG_AFFLICT_DRILL   = 800,  // drill only: the slow's reporter (G1 row 6)
        TAG_TOTEM_DRILL     = 801,  // drill only: the totem left standing is a MissedSoak
        TAG_SLAM            = 802,  // the Ground Slam circle (posted live; G1 row 6 judges it)
        TAG_SLOW_AREA       = 803,  // the totem's slow area: a telegraph-only yellow zone (posted live)
        TAG_BOLT            = 804,  // the landed Lightning Bolt (posted live)
    };

    // The bars' ids (BarLatch's `tag`).
    enum HalmgarBars : std::uint32_t
    {
        BAR_BOLT = 1,
        BAR_SLAM = 2,
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune (SP Build spec; percents of the reference row, the tank row on the tank)
    // ----------------------------------------------------------------------------------------------------------------

    namespace Tune
    {
        // The totem volley: first at 6 s, then every 12 s (start to start); heroic two totems under two players.
        inline constexpr std::uint32_t kFirstTotemMs = 6000;
        inline constexpr std::uint32_t kTotemEveryMs = 12000;
        inline constexpr NH<std::uint32_t> kTotems{ 1, 2 };

        // The slam: an 8 yd circle on the totem, a 3 s wind-up (heroic 4 s: s7 #21 A), 40% (heroic 60%), Weakened.
        inline constexpr float kSlamRadiusYd = 8.f;
        inline constexpr NH<std::uint32_t> kWindupMs{ 3000, 4000 };
        inline constexpr NH<float> kSlamPct{ 40.f, 60.f };
        // Heroic: the second totem's slam comes 2 s after the first (the Rumbler's second bar is 2 s long).
        inline constexpr std::uint32_t kSlamApartMs = 2000;

        // The totem's slow area: 8 yd around it, 50% (heroic 70%). The script re-applies a short slow to each player
        // inside (the kit's PuddleField tick), so the slow ends a moment after a player leaves, never before.
        inline constexpr float kSlowRadiusYd = 8.f;
        inline constexpr NH<float> kSlowPct{ 50.f, 70.f };
        inline constexpr std::uint32_t kSlowTickMs = 500;
        inline constexpr std::uint32_t kSlowRiderMs = 1000;     // the rider's duration (two ticks: never a gap)
        inline constexpr std::uint32_t kSlowArmMs = 500;        // the area marker shows, then counts
        inline constexpr std::uint32_t kSlowPulseMs = 3000;     // the totem's look pulse (SV 145)

        // Heroic growth: a slam that lands on a living totem makes the Rumbler 15% stronger, no design cap; a Rumbler
        // kill resets it (user ruling R-1-B Q1 C, 2026-12-10). Rule 48: the technical ceiling below holds the count
        // (logged once when reached) so the float and the client never see a runaway number.
        inline constexpr float kGrowPct = 15.f;
        inline constexpr std::uint32_t kGrowCeiling = 40;       // 1.15^40 is about 268x: far past any live fight
        // Its look grows with it only up to this multiple of its base scale (R-1-B Q1 C "keep a visual scale cap").
        // The engine scales the combat reach and the bounding radius with the scale (Creature::SetObjectScale), so
        // the cap keeps its melee range at the nominal 5 yd: 1.05 x 2.0 + 1.5 + 4/3 = 4.93 yd (static_assert below).
        inline constexpr float kScaleCapMult = 2.f;
        inline constexpr float kRumblerCombatReachYd = 1.05f;   // CDI 9589's combat reach (live SELECT, R-1-B M1)
        inline constexpr float kPlayerCombatReachYd = 1.5f;     // a player's combat reach (the engine's default)
        inline constexpr float kNominalMeleeYd = 5.f;           // NOMINAL_MELEE_RANGE

        // The Rumbler: out of combat, as today (S:735); resummoned 5 s after its own death (S:748).
        inline constexpr std::uint32_t kResummonMs = 5000;
        inline constexpr float kSummonDistYd = 4.f;             // where it appears, from Halmgar
        inline constexpr std::uint32_t kWatchMs = 1000;         // the out-of-combat check that keeps one Rumbler up

        // Lightning Bolt (stock: on the tank, every 3 to 3.5 s; the cast is 3 s). Placeholder percents (s7 #33 A:
        // "heroic fillers 8% of the tank row"; normal 5%), tuned after the clears.
        inline constexpr std::uint32_t kBoltCastMs = 3000;
        inline constexpr std::uint32_t kBoltEveryMinMs = 3000;  // start to start
        inline constexpr std::uint32_t kBoltEveryMaxMs = 3500;
        inline constexpr std::uint32_t kFirstBoltMs = 1500;
        inline constexpr NH<float> kBoltPct{ 5.f, 8.f };

        // The adds' bodies (RazorfenKraulRework.h Health: the spec's 12,000 / 150,000 and the totem's placeholder 100 /
        // 4,000). The script sets them on every summon: the heroic template is WP-H's, the numbers do not wait for it.
        inline constexpr NH<std::uint32_t> kRumblerHealth = RazorfenKraulRework::Health::kStoneRumbler;
        inline constexpr NH<std::uint32_t> kTotemHealth = RazorfenKraulRework::Health::kEarthbindTotem;

        // Unruled switch constants (rule 24)
        inline constexpr std::uint32_t kRetryMs = 250;          // a busy or refused bar tries again (BarLatch's floor)
        inline constexpr float kPlayerRunYdS = 7.f;             // a player's run speed (the walk-out sum)

        // Rule 81 (teaching tier): the normal warning clears the 1.5 s floor; the second bar is a warning too.
        static_assert(kWindupMs.normal >= RazorfenKraulRework::kWarnFloorMs, "rule 81: the slam's warning");
        static_assert(kSlamApartMs >= RazorfenKraulRework::kWarnFloorMs, "the second bar is a warning too");
        static_assert(kBoltEveryMinMs <= kBoltEveryMaxMs && kBoltCastMs <= kBoltEveryMinMs, "the bolt cadence");
        static_assert(kSlowRiderMs >= 2 * kSlowTickMs, "the rider outlasts a tick: no flicker inside the area");
    }

    // The teaching ladder (rule 81, SYS 6-7): the most a hit may take for its warning.
    constexpr float LadderMaxPct(std::uint32_t warnMs)
    {
        if (warnMs >= 3000)
            return 50.f;
        if (warnMs >= 2000)
            return 40.f;
        if (warnMs >= 1500)
            return 30.f;
        if (warnMs >= 1000)
            return 20.f;
        return 0.f;
    }
    static_assert(Tune::kSlamPct.normal <= LadderMaxPct(Tune::kWindupMs.normal), "the normal slam is on the ladder");

    // ----------------------------------------------------------------------------------------------------------------
    // The walk-out (S:742-743; handoff #21 A): from the middle of the circle to its edge at a player's run speed under
    // the slow. "At half speed the edge is just reachable from the middle."
    // ----------------------------------------------------------------------------------------------------------------

    // Ms to cover `distYd` at `runYdS` slowed by `slowPct` percent (a slow of 100% or more never arrives). Rounded up.
    constexpr std::uint32_t WalkMs(float distYd, float runYdS, float slowPct)
    {
        float const speed = runYdS * (1.f - slowPct / 100.f);
        if (speed <= 0.f)
            return 0xFFFFFFFFu;
        float const ms = distYd / speed * 1000.f;
        std::uint32_t const whole = std::uint32_t(ms);
        return float(whole) < ms ? whole + 1 : whole;
    }

    // The walk out of the circle from its middle, slowed.
    constexpr std::uint32_t WalkOutMs(bool heroic)
    {
        return WalkMs(Tune::kSlamRadiusYd, Tune::kPlayerRunYdS, Tune::kSlowPct(heroic));
    }
    static_assert(WalkOutMs(false) < Tune::kWindupMs.normal, "normal: the edge is reachable inside the wind-up");
    static_assert(WalkOutMs(true) < Tune::kWindupMs.heroic, "heroic: the edge is reachable inside the 4 s wind-up");
    // The 3 s wind-up it replaces was not (S:66, handoff #21): the reason for the ruling.
    static_assert(WalkOutMs(true) > Tune::kWindupMs.normal, "heroic: 3 s would not have been enough");

    // ----------------------------------------------------------------------------------------------------------------
    // One totem's slam on the Rumbler's clock (rule 11: one beat at a time on its clock)
    // ----------------------------------------------------------------------------------------------------------------

    struct SlamStep
    {
        std::uint32_t index;        // 0 the first totem of the volley, 1 the second (heroic)
        std::uint32_t barStartMs;   // from the volley: when the Rumbler's bar starts
        std::uint32_t castMs;       // the bar's length
        std::uint32_t warnMs;       // from the volley: the circle's warning (the slam lands at barStartMs + castMs)
        std::uint32_t spell;        // the bar's spell
    };

    constexpr std::uint32_t WindupSpell(bool heroic, std::uint32_t index)
    {
        return !heroic ? std::uint32_t(SPELL_SLAM_WINDUP)
            : index == 0 ? std::uint32_t(SPELL_SLAM_WINDUP_HEROIC) : std::uint32_t(SPELL_SLAM_WINDUP_SECOND);
    }

    // Normal: one slam, a 3 s bar from the totem's landing. Heroic: the first a 4 s bar from the landing, the second a
    // 2 s bar that starts when the first slam lands (the slams are 2 s apart: S:746).
    constexpr SlamStep StepOf(bool heroic, std::uint32_t index)
    {
        std::uint32_t const first = Tune::kWindupMs(heroic);
        std::uint32_t const start = index == 0 ? 0u : first;
        std::uint32_t const cast = index == 0 ? first : Tune::kSlamApartMs;
        return SlamStep{ index, start, cast, start + cast, WindupSpell(heroic, index) };
    }
    static_assert(StepOf(false, 0).warnMs == 3000 && StepOf(false, 0).castMs == 3000, "normal: 3 s");
    static_assert(StepOf(true, 0).warnMs == 4000 && StepOf(true, 0).castMs == 4000, "heroic: the first slam at 4 s");
    static_assert(StepOf(true, 1).warnMs == 6000 && StepOf(true, 1).castMs == 2000, "heroic: the second 2 s later");
    static_assert(StepOf(true, 1).warnMs - StepOf(true, 0).warnMs == Tune::kSlamApartMs, "slammed 2 s apart");

    // The last slam of a volley lands this long after its totems.
    constexpr std::uint32_t VolleyBusyMs(bool heroic)
    {
        return StepOf(heroic, Tune::kTotems(heroic) - 1).warnMs;
    }
    static_assert(VolleyBusyMs(false) < Tune::kTotemEveryMs && VolleyBusyMs(true) < Tune::kTotemEveryMs,
        "a volley's slams end before the next volley's totems land");

    // How many totems a volley sets: the spec's count, never more than the players to put them under.
    constexpr std::uint32_t TotemCount(bool heroic, std::uint32_t players)
    {
        return std::min(Tune::kTotems(heroic), players);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Growth (heroic): the Rumbler's melee 15% a slam that landed on a living totem (no design cap, a kill resets it),
    // its scale up to the visual cap
    // ----------------------------------------------------------------------------------------------------------------

    constexpr bool GrowsOnSlam(bool heroic, bool totemAlive)
    {
        return heroic && totemAlive;
    }

    // The growth count after one more living-totem slam, held at the technical ceiling (rule 48: logged by the
    // script when reached, never a design cap).
    constexpr std::uint32_t GrownAfterSlam(std::uint32_t grown)
    {
        return grown >= Tune::kGrowCeiling ? Tune::kGrowCeiling : grown + 1;
    }

    // The growth after the Rumbler dies (R-1-B Q1 C): a kill resets it, the next Rumbler starts at its base.
    constexpr std::uint32_t GrownAfterRumblerDeath(std::uint32_t /*grown*/)
    {
        return 0;
    }

    // 1.15 ^ grown: the damage multiplier (a plain loop, held at the technical ceiling).
    constexpr float GrowthMult(std::uint32_t grown)
    {
        std::uint32_t const n = grown > Tune::kGrowCeiling ? Tune::kGrowCeiling : grown;
        float m = 1.f;
        for (std::uint32_t i = 0; i < n; ++i)
            m *= 1.f + Tune::kGrowPct / 100.f;
        return m;
    }
    static_assert(GrowthMult(0) == 1.f && GrowthMult(1) > 1.149f && GrowthMult(1) < 1.151f, "15% a step");
    static_assert(GrowthMult(2) > GrowthMult(1), "it compounds");
    static_assert(GrowthMult(Tune::kGrowCeiling + 5) == GrowthMult(Tune::kGrowCeiling), "held at the ceiling");

    // The look: the growth multiple of the base scale, held at the visual cap.
    constexpr float ScaleMult(std::uint32_t grown)
    {
        float const m = GrowthMult(grown);
        return m < Tune::kScaleCapMult ? m : Tune::kScaleCapMult;
    }

    // The Rumbler's melee range on a player at a scale multiple (Unit::GetMeleeRange: both reaches + 4/3, at least
    // the nominal 5 yd).
    constexpr float RumblerMeleeYd(float scaleMult)
    {
        float const range = Tune::kRumblerCombatReachYd * scaleMult + Tune::kPlayerCombatReachYd + 4.f / 3.f;
        return range > Tune::kNominalMeleeYd ? range : Tune::kNominalMeleeYd;
    }
    static_assert(RumblerMeleeYd(Tune::kScaleCapMult) == Tune::kNominalMeleeYd,
        "the visual cap keeps the Rumbler's melee range at the nominal 5 yd");

    // The main hand's TOTAL_PCT the Rumbler should carry (R-1-B m1): the engine's own factor from the physical
    // damage-done auras (Unit::UpdateDamagePctDoneMods writes only that) times the growth. The script re-derives it
    // every tick, so an aura applied or removed never erases the growth and the growth never erases an aura.
    constexpr float GrownDamageFactor(float auraFactor, std::uint32_t grown)
    {
        return auraFactor * GrowthMult(grown);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The clock
    // ----------------------------------------------------------------------------------------------------------------

    // The next due time of a beat that fired at `nowMs` while due at `dueMs`: max(due + period, now + period / 2).
    constexpr std::uint64_t NextDue(std::uint64_t dueMs, std::uint64_t nowMs, std::uint32_t periodMs)
    {
        std::uint64_t const regular = dueMs + periodMs;
        std::uint64_t const floor = nowMs + periodMs / 2;
        return regular > floor ? regular : floor;
    }

    // The Rumbler's resummon: 5 s after its own death.
    constexpr std::uint64_t ResummonDue(std::uint64_t diedAtMs)
    {
        return diedAtMs + Tune::kResummonMs;
    }

    // A bolt's next start: `roll` in [0, 1] between 3 and 3.5 s from the last start.
    constexpr std::uint32_t BoltDelayMs(float roll)
    {
        float const r = roll < 0.f ? 0.f : roll > 1.f ? 1.f : roll;
        return Tune::kBoltEveryMinMs + std::uint32_t(r * float(Tune::kBoltEveryMaxMs - Tune::kBoltEveryMinMs));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rule 18 / 20 numbers (the fight's own arithmetic; the report quotes them)
    // ----------------------------------------------------------------------------------------------------------------

    // Seconds for `players` players of `dpsEach` to kill the totem (health / (dps x players)).
    constexpr float TotemKillSeconds(bool heroic, float dpsEach, std::uint32_t players)
    {
        return players == 0 || dpsEach <= 0.f ? 0.f : float(Tune::kTotemHealth(heroic)) / (dpsEach * float(players));
    }

    // Whether a lone victim can kill the totem under them and still walk the edge at full speed inside the wind-up
    // (handoff #21 C asked this; A keeps the slowed walk-out reachable, so the kill is a reward, never a need).
    constexpr bool KillThenLeave(bool heroic, float dpsEach, std::uint32_t players)
    {
        float const killS = TotemKillSeconds(heroic, dpsEach, players);
        float const leaveS = Tune::kSlamRadiusYd / Tune::kPlayerRunYdS;
        return killS + leaveS <= float(Tune::kWindupMs(heroic)) / 1000.f;
    }
}

#endif
