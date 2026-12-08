/*
 * mod-dungeon-bosses, Dire Maul D11: Stomper Kreeg (14322), "The Drunkard", pure half (no engine headers;
 * tests/dire_maul_kreeg_test.cpp). Build spec docs/dungeons/dire-maul-3-north.md "Stomper Kreeg" (SK1-SK7, Build spec
 * 429-476), the favor frame (north doc 45-84), Da Court's round 2 and final round (HM12, north doc 1426-1570), hub
 * rulings 69-74, 104, 108, 121, 124, 128 and 130; handoff .agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md
 * section 3.5 D11 digest, 3.6, 3.8, 3.9 row 11 (G1-N's tags), section 7 #16, #18, #33 (b), section 10.
 *
 * What lives here: his spell ids (inside DireMaulRework::kSpellsKreeg; apps/dbc-tools source/npcs/dire_maul/
 * stomper_kreeg.py declares the same ids), his helpers (301695-301696), the five mugs (GO 301512-301516), his text
 * groups, G1-N's drill tags, every percent and timer (`namespace Tune`, rule 24), the round's mug count and drinks, the
 * tally and its verdict at 10%, the hall's floor (NAVMESH North 2), the mug ring (s7 #33 (b): anchored on his tank spot
 * in the hall, 12 to 18 yd, widened to 10 to 22 yd when the round's mugs do not fit), the stomp's throw and the
 * Stagger's lurch kept on the floor (rule 44), and Da Court's round (HenchmanMoves.h MOVE_KREEG_ROUND: the throw from
 * the middle, five mugs, the Whirlwind along a shown path).
 *
 * Frame: +x north, +y west (WoW's own). The hall runs along y; his alcove is the east bulge x 486.5 to 497.5 at y 76.5
 * to 103.5 (he spawns in it at (491.2, 97.4)); the tank spot is 15 yd out of the alcove mouth at (472.0, 97.4)
 * (NAVMESH: clearance 18.2).
 */

#ifndef MOD_DUNGEON_BOSSES_DIRE_MAUL_KREEG_LOGIC_H
#define MOD_DUNGEON_BOSSES_DIRE_MAUL_KREEG_LOGIC_H

#include "DireMaulRework.h"
#include "DungeonKitArena.h"
#include "DungeonKitMath.h"
#include "DungeonKitRingLogic.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <vector>

namespace DireMaulKreeg
{
    using DireMaulRework::IdSlice;
    using DungeonKit::Vec2;

    // A random index in [0, n) (the engine's urand in the script, a fixed walk in the host test).
    using RandomIndexFn = std::function<std::size_t(std::size_t)>;

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (218020-218040; stomper_kreeg.py). 218041-218079 spare.
    // ----------------------------------------------------------------------------------------------------------------
    IdSlice constexpr kSpellSlice = DireMaulRework::kSpellsKreeg;

    enum KreegSpells : std::uint32_t
    {
        SPELL_STOMP_HIT         = 218020,   // SK1 a player within the stomp's reach (Physical, the script's amount)
        SPELL_STOMP_LOOK        = 218021,   // SK1 the stomp on him (SV 8083)
        SPELL_DRUNK             = 218022,   // SK2 a player's stack: -10% damage and healing done each, 40 s
        SPELL_SLOSHED           = 218023,   // SK2 his stack: +15% damage each (melee by the aura, scripted hits by
                                            // DamageMult), the fight long; the Whirlwind 1 yd wider each
        SPELL_STAGGER_LOOK      = 218024,   // SK6 the dust at a lurch (SV 12200)
        SPELL_BOOZE_SPIT        = 218025,   // SK4 the 2 s bar (must land; SV 94009)
        SPELL_BOOZE_SPIT_HIT    = 218026,   // SK4 the 15 yd cone's hit (resolve copy, Nature)
        SPELL_WHIRLWIND         = 218027,   // SK5 the 3 s bar (must land; SV 8377)
        SPELL_WHIRLWIND_HIT     = 218028,   // SK5 the circle's hit (resolve copy, Physical)
        SPELL_RUM_BURST         = 218029,   // SK3 H the Rum drinker's 8 yd burst on the others (resolve copy, Fire)
        SPELL_RUM_FUSE          = 218030,   // SK3 H the drinker's 4 s fuse (a debuff mark, not dispellable)
        SPELL_RUM_BURST_LOOK    = 218031,   // SK3 H the burst on the drinker (SV 1463)
        SPELL_FIREWATER_BURN    = 218032,   // SK3 H the 6 yd puddle's tick (resolve copy, Fire)
        SPELL_FIREWATER_LOOK    = 218033,   // SK3 H the puddle's fire on its stalker (SV 90900, 20 s)
        SPELL_LIT_SPIT_HIT      = 218034,   // SK3 H the lit Spit's hit (resolve copy, Fire)
        SPELL_LIT_SPIT_BURN     = 218035,   // SK3 H the lit cone's burn, a tick a second for 10 s (resolve copy, Fire)
        SPELL_LIT_SPIT_LOOK     = 218036,   // SK3 H the lit Spit's breath on him (SV 94004)
        SPELL_EVERMURKY         = 218037,   // SK3 H a player: -50% healing taken, 15 s (SV 90506)
        SPELL_EVERMURKY_HEAL    = 218038,   // SK3 H he heals 5% of his health (the script's amount)
        SPELL_COURT_WHIRL_HIT   = 218039,   // HM12 Da Court: the Whirlwind along the path (resolve copy, Physical)
        SPELL_COURT_WHIRL_LOOK  = 218040,   // HM12 Da Court: the spin on the owner while he walks the path (SV 8377)
    };
    std::uint32_t constexpr kSpellCount = 21;

    // ----------------------------------------------------------------------------------------------------------------
    // Creatures (D11's 301695-301699; stomper_kreeg.py) and objects (GO 301512-301516, this WP's rev)
    // ----------------------------------------------------------------------------------------------------------------
    enum KreegCreatures : std::uint32_t
    {
        NPC_FIREWATER_PUDDLE    = 301695,   // SK3 H the puddle's look (wears SPELL_FIREWATER_LOOK; the zone is his)
        NPC_MUG_DISC            = 301696,   // SK2 the colored disc under a mug (display by drink, scaled by script)
    };

    // The five drinks (SK3; the heroic table's order). A normal mug, and every heroic mug of the first round, is Grog.
    enum Drink : std::uint8_t
    {
        DRINK_GROG          = 0,    // Gordok Green Grog: nothing more
        DRINK_STOUT         = 1,    // Kreeg's Stout Beatdown: a second stack either way (one mug in the tally)
        DRINK_RUM           = 2,    // Volatile Rum: the drinker bursts in 4 s / his next stomp 16 yd, 50%
        DRINK_FIREWATER     = 3,    // Molasses Firewater: a 6 yd burning puddle / his next Spit lit
        DRINK_EVERMURKY     = 4,    // Evermurky: -50% healing taken 15 s / he heals 5%
    };
    std::uint32_t constexpr kDrinkCount = 5;

    std::uint32_t constexpr GO_MUG_FIRST = DireMaulRework::GO_KREEG_MUG_FIRST;     // 301512 + drink
    constexpr std::uint32_t MugEntry(Drink d)
    {
        return GO_MUG_FIRST + std::uint32_t(d);
    }

    inline std::array<char const*, kDrinkCount> constexpr kDrinkNames{ {
        "Gordok Green Grog", "Kreeg's Stout Beatdown", "Volatile Rum", "Molasses Firewater", "Evermurky" } };
    inline std::array<char const*, kDrinkCount> constexpr kDrinkKeys{ { "grog", "stout", "rum", "firewater",
        "evermurky" } };
    // The disc under each mug (WP-V's school discs, _visuals.py DISPLAY_MUG_DISC_*: CreatureDisplayInfo ids).
    inline std::array<std::uint32_t, kDrinkCount> constexpr kDrinkDiscDisplays{ { 90850, 90872, 90870, 90874,
        90927 } };
    float constexpr kDiscQuadRadiusYd = 4.8f;      // _visuals.py DISC_QUAD_RADIUS (a 9.6 yd quad at scale 1)

    // ----------------------------------------------------------------------------------------------------------------
    // Texts (creature_text 14322; rule 33: 0-based as the spec prints them; line 0 is stock and unused)
    // ----------------------------------------------------------------------------------------------------------------
    enum KreegTexts : std::uint8_t
    {
        EMOTE_FRENZY_STOCK  = 0,    // "%s goes into a frenzy!" (stock, unused after the rework)
        SAY_AGGRO           = 1,
        SAY_ANOTHER_ROUND   = 2,    // SK1
        SAY_KREEGS          = 3,    // he drinks: "Dat one Kreeg's."
        SAY_HEY             = 4,    // a player drinks: "Hey! Dat Kreeg's!"
        EMOTE_TALLY         = 5,    // "Kreeg %d, strangers %d." (the row is the record; the script sends it formatted)
        SAY_KREEG_WINS      = 6,    // SK7 he wins the tally
        SAY_YIELD           = 7,    // SK7 the yield
        SAY_DEATH           = 8,
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Drill tags: G1-N's `dire-maul-north-shapes` row 11 and Da Court's HM12 (BM src/MechanicDrill.h kDmnTag*,
    // STAGE-G1-N-REPORT.md). 564 is D11's own live-only number (564-567 free for D11). The stomp (SK1) is unavoidable
    // and has no tag.
    // ----------------------------------------------------------------------------------------------------------------
    std::uint32_t constexpr TAG_MUG = 558;              // kDmnTagMug: a one-seat mug
    std::uint32_t constexpr TAG_SPIT = 559;             // kDmnTagSpit: Booze Spit, 15 yd cone at a random player
    std::uint32_t constexpr TAG_WHIRLWIND = 560;        // kDmnTagWhirlwind: on him, 8 yd + 1 a Sloshed
    std::uint32_t constexpr TAG_RUM = 561;              // kDmnTagRum: the Rum drinker's 8 yd RunOut
    std::uint32_t constexpr TAG_FIREWATER = 562;        // kDmnTagFirewater: the 6 yd puddle, 20 s
    std::uint32_t constexpr TAG_LIT_SPIT = 563;         // kDmnTagLitSpit: the lit cone burning 10 s
    std::uint32_t constexpr TAG_FIREWATER_CARRY = 564;  // D11 live only: the drinker's carried ring before it drops
    std::uint32_t constexpr TAG_COURT_MUG = 629;        // kDmnTagKreegMug: Da Court HM12 a one-seat mug
    std::uint32_t constexpr TAG_COURT_WHIRL = 630;      // kDmnTagKreegWhirl: Da Court HM12 the Whirlwind's path
    inline std::array<std::uint32_t, 9> constexpr kTags{ { TAG_MUG, TAG_SPIT, TAG_WHIRLWIND, TAG_RUM, TAG_FIREWATER,
        TAG_LIT_SPIT, TAG_FIREWATER_CARRY, TAG_COURT_MUG, TAG_COURT_WHIRL } };

    // `.dbtest diremaul kreeg <mechanic>` (DoAction ids) and the test command's GetData key.
    enum KreegActions : std::int32_t
    {
        ACTION_TEST_ROUND       = 1,    // SK1 + SK2 now (the round's mugs by its rule)
        ACTION_TEST_SPIT        = 2,
        ACTION_TEST_WHIRLWIND   = 3,
        ACTION_TEST_STAGGER     = 4,    // every player at 3+ Drunk lurches now
        ACTION_TEST_CONTEST     = 5,    // decide the tally now (as at 10%)
        ACTION_TEST_MUG_FIRST   = 10,   // 10 + drink: one mug of that drink now
    };
    std::uint32_t constexpr DATA_TEST_ENGAGED = 1;

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (rule 24: every percent a constexpr, every timer named, warnings checked against the 1.5 s floor)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        std::uint32_t constexpr kWarningFloorMs = 1500;    // rule 53
        std::uint32_t constexpr kRetryMs = 1000;           // rule 15: a refused bar tries again in 1 s

        // SK1 Another Round: first at 8 s, then every 12 s (heroic 15 s, Open Bar); none after the tally (10%).
        std::uint32_t constexpr kRoundFirstMs = 8000;
        std::uint32_t constexpr kRoundEveryMsNormal = 12000;
        std::uint32_t constexpr kRoundEveryMsHeroic = 15000;
        float constexpr kStompRadiusYd = 8.f;
        float constexpr kStompThrowYd = 10.f;
        float constexpr kStompSpeedZ = 7.f;                // the throw's arc (about 0.7 s in the air)
        float constexpr kStompPctNormal = 15.f;
        float constexpr kStompPctHeroic = 25.f;
        float constexpr kRumStompRadiusYd = 16.f;          // SK3 H: his next stomp after a Rum he drank
        float constexpr kRumStompPct = 50.f;
        float constexpr kThrowEdgeMarginYd = 1.f;          // a throw stops this far inside the floor's edge

        // SK2 the mug: 5 s on the floor, one player drinks (first within 2.5 yd), else he calls it and drinks.
        std::uint32_t constexpr kMugLifeMs = 5000;
        std::uint32_t constexpr kMugPollMs = 250;
        float constexpr kMugClaimYd = 2.5f;
        float constexpr kMugZBandYd = 3.f;
        float constexpr kMugRingMinYd = 12.f;
        float constexpr kMugRingMaxYd = 18.f;
        float constexpr kMugRingWideMinYd = 10.f;          // s7 #33 (b): widened when the round's mugs do not fit
        float constexpr kMugRingWideMaxYd = 22.f;
        float constexpr kMugSpacingYd = 5.f;               // mugs of one round at least this far apart
        float constexpr kMugEdgeInsetYd = 1.5f;            // a mug's center this far inside the hall's walls
        float constexpr kMugDiscRadiusYd = 2.5f;           // the colored disc's radius (its scale: radius / 4.8)
        std::uint32_t constexpr kMugCeiling = 12;          // rule 48: heroic rounds have no design cap; logged

        // Drunk and Sloshed (SK2; the stacks are the DBC amounts x the stack count: no script amount to reassert).
        std::uint32_t constexpr kDrunkMs = 40000;
        float constexpr kDrunkPctPerStack = 10.f;
        float constexpr kSloshedPctPerStack = 15.f;
        float constexpr kSloshedWhirlYdPerStack = 1.f;
        std::uint8_t constexpr kDrunkScreenPerStack = 20;  // Player::SetDrunkValue per stack (the stock screen)
        std::uint32_t constexpr kStackCeiling = 255;       // the client's aura counter

        // SK4 Booze Spit: first at 14 s, then every 18 s; a 2 s bar; a 15 yd cone at a random player.
        std::uint32_t constexpr kSpitFirstMs = 14000;
        std::uint32_t constexpr kSpitEveryMs = 18000;
        std::uint32_t constexpr kSpitCastMs = 2000;
        float constexpr kSpitLengthYd = 15.f;
        float constexpr kSpitAngleDeg = 60.f;              // the stock spit's cone; NAVMESH measured at 60
        float constexpr kSpitPctNormal = 50.f;
        float constexpr kSpitPctHeroic = 70.f;
        float constexpr kLitSpitPct = 90.f;                // SK3 H after a Firewater he drank
        std::uint32_t constexpr kLitBurnMs = 10000;
        std::uint32_t constexpr kLitBurnTickMs = 1000;
        std::uint32_t constexpr kLitBurnLeadMs = 500;      // the burn's first tick 0.5 s after the spit lands
        float constexpr kLitBurnPct = 20.f;                // unruled: the Firewater puddle's tick (designer Q)

        // SK5 Whirlwind: first at 20 s, then every 20 s; a 3 s bar; 8 yd + 1 yd per Sloshed.
        std::uint32_t constexpr kWhirlFirstMs = 20000;
        std::uint32_t constexpr kWhirlEveryMs = 20000;
        std::uint32_t constexpr kWhirlCastMs = 3000;
        float constexpr kWhirlBaseYd = 8.f;
        float constexpr kWhirlCeilingYd = 40.f;            // rule 48: technical (32 Sloshed), logged when reached
        float constexpr kWhirlPctNormal = 60.f;
        float constexpr kWhirlPctHeroic = 80.f;

        // SK6 Stagger: a player at 3+ Drunk lurches 5 yd in a random direction every 8 s, under a second.
        std::uint32_t constexpr kStaggerStacks = 3;
        std::uint32_t constexpr kStaggerEveryMs = 8000;
        float constexpr kStaggerYd = 5.f;
        float constexpr kStaggerSpeedZ = 4.f;              // about 0.4 s in the air

        // SK7 the tally at 10% health.
        float constexpr kContestPct = 10.f;

        // SK3 heroic drinks.
        std::uint32_t constexpr kRumFuseMs = 4000;
        float constexpr kRumRadiusYd = 8.f;
        float constexpr kRumPct = 70.f;
        std::uint32_t constexpr kFirewaterCarryMs = 2000;  // the drinker's ring before the puddle drops (warning)
        float constexpr kFirewaterRadiusYd = 6.f;
        std::uint32_t constexpr kFirewaterMs = 20000;
        std::uint32_t constexpr kFirewaterTickMs = 1000;
        float constexpr kFirewaterPct = 20.f;
        std::uint32_t constexpr kEvermurkyMs = 15000;
        float constexpr kEvermurkyHealingPct = 50.f;
        float constexpr kEvermurkyHealPct = 5.f;

        // Idle emotes out of combat (stock row 0: every 20 s one of the emote states 10, 12, 64).
        std::uint32_t constexpr kIdleEmoteEveryMs = 20000;
        inline std::array<std::uint32_t, 3> constexpr kIdleEmoteStates{ { 10, 12, 64 } };

        static_assert(kSpitCastMs >= kWarningFloorMs, "SK4: the Spit's warning");
        static_assert(kWhirlCastMs >= kWarningFloorMs, "SK5: the Whirlwind's warning");
        static_assert(kRumFuseMs >= kWarningFloorMs, "SK3: the Rum's fuse");
        static_assert(kFirewaterCarryMs >= kWarningFloorMs, "SK3: the Firewater ring before the drop");
        static_assert(kStaggerSpeedZ * 2000.f / DungeonKit::kRingGravity < 1000.f, "SK6: a lurch under a second");

        constexpr std::uint32_t RoundEveryMs(bool heroic) { return heroic ? kRoundEveryMsHeroic : kRoundEveryMsNormal; }
        constexpr float StompPct(bool heroic) { return heroic ? kStompPctHeroic : kStompPctNormal; }
        constexpr float SpitPct(bool heroic) { return heroic ? kSpitPctHeroic : kSpitPctNormal; }
        constexpr float WhirlPct(bool heroic) { return heroic ? kWhirlPctHeroic : kWhirlPctNormal; }

        // Da Court, round 2 (HM12) and the final round's beat 5. Beats are 2.5 s apart; the move starts at its beat 4
        // (the throw and the mugs), the Whirlwind walks beats 5 to 8, and the mugs left at beat 9 make the King
        // Sloshed. A final round call (args.beat == kCourtBeatThrowOnly) is the throw alone.
        std::uint32_t constexpr kCourtBeatMs = 2500;
        std::uint32_t constexpr kCourtBeatThrowOnly = 5;
        std::uint32_t constexpr kCourtMugs = 5;
        std::uint32_t constexpr kCourtPathLegs = 4;
        std::uint32_t constexpr kCourtPathStartMs = kCourtBeatMs;                          // beat 5
        std::uint32_t constexpr kCourtRoundMs = 5 * kCourtBeatMs;                          // beat 4 to beat 9
        std::uint32_t constexpr kCourtThrowOnlyMs = 1000;                                  // the throw's flight
        float constexpr kCourtRadiusYd = 35.f;             // the challenge circle (s7 #26, hub ruling 107)
        float constexpr kCourtBoundYd = 34.f;              // the bots' stay-inside bound (D15H's SpotBounds circle 34)
        float constexpr kCourtThrowYd = 10.f;
        float constexpr kCourtMugMaxYd = 28.f;             // mugs inside 28 yd of the middle
        float constexpr kCourtMugMinYd = 4.f;
        float constexpr kCourtMugSpacingYd = 6.f;
        float constexpr kCourtLegYd = 14.f;                // each leg walked in one beat (5.6 yd/s)
        float constexpr kCourtPathMaxYd = 26.f;            // path points inside 26 yd of the middle
        float constexpr kCourtWhirlYd = 8.f;               // "8 yd around him as he goes": the path is 16 yd wide
        float constexpr kCourtWhirlPctHardMode = 90.f;     // "a beat that hits is 90%"
        float constexpr kCourtWhirlPctOther = 80.f;        // a call with hardMode false: the heroic Whirlwind
        static_assert(kCourtPathStartMs + kCourtPathLegs * kCourtBeatMs == kCourtRoundMs, "beats 5-8, then beat 9");
        static_assert(kCourtPathStartMs >= kWarningFloorMs, "the path is shown a beat before he walks it");
        constexpr float CourtLegSpeed() { return kCourtLegYd * 1000.f / float(kCourtBeatMs); }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The numbers the fight runs on
    // ----------------------------------------------------------------------------------------------------------------

    // The Whirlwind's radius at `sloshed` stacks (8 + 1 each), at most the technical ceiling.
    constexpr float WhirlRadius(std::uint32_t sloshed)
    {
        float const r = Tune::kWhirlBaseYd + Tune::kSloshedWhirlYdPerStack * float(sloshed);
        return r < Tune::kWhirlCeilingYd ? r : Tune::kWhirlCeilingYd;
    }

    constexpr bool WhirlCeilingReached(std::uint32_t sloshed)
    {
        return Tune::kWhirlBaseYd + Tune::kSloshedWhirlYdPerStack * float(sloshed) >= Tune::kWhirlCeilingYd;
    }

    // His scripted hits ignore his modifiers (rule 2: the resolve copies carry IGNORE_CASTER_MODIFIERS), so Sloshed's
    // 15% a stack is multiplied into every percent he registers; the aura itself raises his melee.
    constexpr float DamageMult(std::uint32_t sloshed)
    {
        return 1.f + Tune::kSloshedPctPerStack * float(sloshed) / 100.f;
    }

    // A player's damage and healing done at `drunk` stacks (the aura's -10% a stack, never below zero).
    constexpr float DrunkOutput(std::uint32_t drunk)
    {
        float const left = 1.f - Tune::kDrunkPctPerStack * float(drunk) / 100.f;
        return left > 0.f ? left : 0.f;
    }

    // The round's mugs: one on normal; on heroic one more each round (1, 2, 3 ...), no design cap, a technical ceiling.
    constexpr std::uint32_t RoundMugCount(bool heroic, std::uint32_t roundIndex)
    {
        if (!heroic)
            return 1;
        std::uint32_t const n = roundIndex + 1;
        return n < Tune::kMugCeiling ? n : Tune::kMugCeiling;
    }

    constexpr bool MugCeilingReached(bool heroic, std::uint32_t roundIndex)
    {
        return heroic && roundIndex + 1 >= Tune::kMugCeiling;
    }

    // The Hard Stuff: from the second heroic round each mug is one of the five drinks.
    constexpr bool RoundIsTyped(bool heroic, std::uint32_t roundIndex)
    {
        return heroic && roundIndex >= 1;
    }

    inline Drink PickDrink(bool typed, RandomIndexFn const& pick)
    {
        return typed ? Drink(pick(kDrinkCount)) : DRINK_GROG;
    }

    // Stacks one mug gives: a Stout is two either way (and one mug in the tally).
    constexpr std::uint32_t StacksOf(Drink d)
    {
        return d == DRINK_STOUT ? 2u : 1u;
    }

    // The round's start: first at 8 s, then every 12 s (heroic 15 s).
    constexpr std::uint64_t RoundStartMs(bool heroic, std::uint32_t roundIndex)
    {
        return Tune::kRoundFirstMs + std::uint64_t(roundIndex) * Tune::RoundEveryMs(heroic);
    }

    // A periodic beat's next due time (rule 11: never starve another beat; a late beat waits at least half a period).
    constexpr std::uint64_t NextDue(std::uint64_t due, std::uint32_t period, std::uint64_t now)
    {
        std::uint64_t const next = due + period;
        std::uint64_t const floor = now + period / 2;
        return next > floor ? next : floor;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // SK7 the tally (hub ruling 73): decided at 10% health; the group must have drunk more mugs than he has (a tie is
    // his). A Stout counts as one mug; a spat stack is not a mug.
    // ----------------------------------------------------------------------------------------------------------------
    enum class ContestVerdict : std::uint8_t
    {
        Yield,          // the group out-drank him: he yields there and then
        KreegWins,      // a tie or worse: he roars and fights on to his death
    };

    constexpr ContestVerdict DecideContest(std::uint32_t players, std::uint32_t kreeg)
    {
        return players > kreeg ? ContestVerdict::Yield : ContestVerdict::KreegWins;
    }

    constexpr bool ContestDue(float healthPct)
    {
        return healthPct <= Tune::kContestPct;
    }

    struct Tally
    {
        std::uint32_t players = 0;  // mugs the group drank
        std::uint32_t kreeg = 0;    // mugs he drank

        void Count(bool player)
        {
            if (player)
                ++players;
            else
                ++kreeg;
        }
    };

    // ----------------------------------------------------------------------------------------------------------------
    // The hall (NAVMESH North 2, north_kreeg.out): the fight's floor is the hall from y 48 to 132 (x 450 to 486.5;
    // 34 to 41 wide) and his alcove (x 486.5 to 497.5, y 76.5 to 103.5). South of y 48 the hall narrows past the
    // next alcove; west of x 450 at y 93 to 149 lies the side branch with its open drops (never a landing). z -6 to 1.
    // ----------------------------------------------------------------------------------------------------------------
    float constexpr kFloorZMin = -6.f;
    float constexpr kFloorZMax = 1.f;
    float constexpr kAlcoveMouthX = 486.5f;
    inline std::array<Vec2, 8> constexpr kFloorPolygon{ {
        { 450.0f, 48.0f }, { 486.5f, 48.0f }, { 486.5f, 76.5f }, { 497.5f, 76.5f }, { 497.5f, 103.5f },
        { 486.5f, 103.5f }, { 486.5f, 132.0f }, { 450.0f, 132.0f },
    } };
    // The hall proper (the floor without his alcove): where the mugs land (the Build spec: "never in the alcove").
    inline std::array<Vec2, 4> constexpr kHallPolygon{ {
        { 450.0f, 48.0f }, { 486.5f, 48.0f }, { 486.5f, 132.0f }, { 450.0f, 132.0f },
    } };
    inline constexpr Vec2 kSpawn{ 491.2f, 97.4f };
    inline constexpr Vec2 kTankSpot{ 472.0f, 97.4f };      // 15 yd out of the alcove mouth (NAVMESH clearance 18.2)
    float constexpr kFloorFallbackZ = -2.5f;

    inline bool InFloor(Vec2 p)
    {
        return DungeonKit::PointInPolygon(kFloorPolygon, p);
    }

    inline bool InFloorBand(float z)
    {
        return z >= kFloorZMin && z <= kFloorZMax;
    }

    inline bool InHallProper(Vec2 p)
    {
        return DungeonKit::PointInPolygon(kHallPolygon, p);
    }

    // The hall proper with `inset` yd kept from its walls (a box: the hall is axis aligned in this stretch).
    inline bool InHallInset(Vec2 p, float inset)
    {
        return p.x >= kHallPolygon[0].x + inset && p.x <= kHallPolygon[1].x - inset && p.y >= kHallPolygon[0].y + inset
            && p.y <= kHallPolygon[2].y - inset;
    }

    // The fight's floor as an arena (the bots' hard bounds, `.Within(...)`; the throws' and the Stagger's floor).
    inline DungeonKit::Arena KreegFloorArena()
    {
        return DungeonKit::Arena(DungeonKit::ArenaRegion::Polygon(std::vector<Vec2>(kFloorPolygon.begin(),
            kFloorPolygon.end()), kFloorZMin, kFloorZMax));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // SK2 the mug ring (s7 #33 (b)): anchored on his tank spot in the hall. While he stands in the hall proper the
    // ring is around him (he is where the tank holds him); in his alcove or off the hall's floor it is around the fixed
    // tank spot (472.0, 97.4). 12 to 18 yd; widened to 10 to 22 yd when the round's mugs do not fit (logged).
    // ----------------------------------------------------------------------------------------------------------------
    inline Vec2 MugAnchor(Vec2 him)
    {
        return InHallInset(him, Tune::kMugEdgeInsetYd) ? him : kTankSpot;
    }

    struct MugPlan
    {
        std::vector<Vec2> spots;
        bool widened = false;       // the 10 to 22 yd ring was used
        std::uint32_t shortBy = 0;  // mugs that fit nowhere (logged; never on the fixed spots)
    };

    // The candidate spots of a ring: every 5 degrees, every yard from `minYd` to `maxYd`, inside the hall proper.
    inline std::vector<Vec2> RingCandidates(Vec2 anchor, float minYd, float maxYd)
    {
        std::vector<Vec2> out;
        for (float r = minYd; r <= maxYd + 0.01f; r += 1.f)
            for (std::uint32_t step = 0; step < 72; ++step)
            {
                Vec2 const p = DungeonKit::Advance(anchor, float(step) * DungeonKit::kTwoPi / 72.f, r);
                if (InHallInset(p, Tune::kMugEdgeInsetYd))
                    out.push_back(p);
            }
        return out;
    }

    // Picks `count` spots at random from `candidates`, each at least `spacing` from the others (and from `taken`).
    inline std::vector<Vec2> PickSpaced(std::vector<Vec2> candidates, std::uint32_t count, float spacing,
        RandomIndexFn const& pick, std::vector<Vec2> const& taken = {})
    {
        std::vector<Vec2> out;
        auto clear = [&](Vec2 p)
        {
            for (Vec2 const& q : taken)
                if (DungeonKit::Distance(p, q) < spacing)
                    return false;
            for (Vec2 const& q : out)
                if (DungeonKit::Distance(p, q) < spacing)
                    return false;
            return true;
        };
        candidates.erase(std::remove_if(candidates.begin(), candidates.end(), [&](Vec2 p) { return !clear(p); }),
            candidates.end());
        while (out.size() < count && !candidates.empty())
        {
            Vec2 const p = candidates[pick(candidates.size())];
            out.push_back(p);
            candidates.erase(std::remove_if(candidates.begin(), candidates.end(),
                [&](Vec2 q) { return DungeonKit::Distance(p, q) < spacing; }), candidates.end());
        }
        return out;
    }

    inline MugPlan PlaceMugs(Vec2 anchor, std::uint32_t count, RandomIndexFn const& pick)
    {
        MugPlan plan;
        plan.spots = PickSpaced(RingCandidates(anchor, Tune::kMugRingMinYd, Tune::kMugRingMaxYd), count,
            Tune::kMugSpacingYd, pick);
        if (plan.spots.size() < count)
        {
            plan.widened = true;
            std::vector<Vec2> const more = PickSpaced(RingCandidates(anchor, Tune::kMugRingWideMinYd,
                Tune::kMugRingWideMaxYd), count - std::uint32_t(plan.spots.size()), Tune::kMugSpacingYd, pick,
                plan.spots);
            plan.spots.insert(plan.spots.end(), more.begin(), more.end());
        }
        plan.shortBy = count > plan.spots.size() ? count - std::uint32_t(plan.spots.size()) : 0;
        return plan;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Throws on the floor (rule 44, NAVMESH: the stomp's 10 yd throw lands on floor 56% of the time; the rest meets the
    // alcove's walls, which stop it). A throw is shortened to the floor's edge less a margin; never negative.
    // ----------------------------------------------------------------------------------------------------------------
    inline float ThrowOnFloor(Vec2 from, float bearing, float want)
    {
        if (!InFloor(from))
            return 0.f;
        std::optional<float> const edge = DungeonKit::RayToPolygonEdge(std::span<Vec2 const>(kFloorPolygon), from,
            bearing);
        if (!edge)
            return want;
        float const room = *edge - Tune::kThrowEdgeMarginYd;
        return std::clamp(room, 0.f, want);
    }

    // SK6 the Stagger's lurch: a random bearing (one of 16) whose full 5 yd stays on the floor; with none, the bearing
    // with the most room (shortened). nullopt when the player stands off the floor (no lurch).
    struct Lurch
    {
        float bearing = 0.f;
        float distance = 0.f;
    };

    inline std::optional<Lurch> StaggerLurch(Vec2 at, RandomIndexFn const& pick)
    {
        if (!InFloor(at))
            return std::nullopt;
        std::uint32_t constexpr kBearings = 16;
        std::uint32_t const start = std::uint32_t(pick(kBearings));
        Lurch best;
        for (std::uint32_t i = 0; i < kBearings; ++i)
        {
            float const bearing = float((start + i * 7) % kBearings) * DungeonKit::kTwoPi / float(kBearings);
            float const d = ThrowOnFloor(at, bearing, Tune::kStaggerYd);
            if (d >= Tune::kStaggerYd - 0.01f)
                return Lurch{ bearing, d };
            if (d > best.distance)
                best = Lurch{ bearing, d };
        }
        return best;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Da Court (HM12; HenchmanMoves.h MOVE_KREEG_ROUND): the throw from the middle, five mugs, the Whirlwind's path.
    // `center` is args.anchor (the challenge circle's middle). Every point stays inside the bots' 34 yd bound.
    // ----------------------------------------------------------------------------------------------------------------

    // The throw: 10 yd straight out from the middle, shortened so nobody lands outside the 34 yd bound (rule 44).
    inline float CourtThrowYd(Vec2 center, Vec2 player)
    {
        float const d = DungeonKit::Distance(center, player);
        float const room = Tune::kCourtBoundYd - Tune::kThrowEdgeMarginYd - d;
        return std::clamp(room, 0.f, Tune::kCourtThrowYd);
    }

    // The five mugs: anywhere 4 to 28 yd from the middle, 6 yd apart.
    inline std::vector<Vec2> CourtMugSpots(Vec2 center, std::uint32_t count, RandomIndexFn const& pick)
    {
        std::vector<Vec2> candidates;
        for (float r = Tune::kCourtMugMinYd; r <= Tune::kCourtMugMaxYd + 0.01f; r += 2.f)
            for (std::uint32_t step = 0; step < 72; ++step)
                candidates.push_back(DungeonKit::Advance(center, float(step) * DungeonKit::kTwoPi / 72.f, r));
        return PickSpaced(std::move(candidates), count, Tune::kCourtMugSpacingYd, pick);
    }

    // The path: from `start` (the owner, pulled inside 26 yd of the middle when he stands at his post) four legs of
    // 14 yd, each point inside 26 yd of the middle, each leg turning by a random bearing that keeps it inside; a leg
    // with no such bearing heads for the middle (always inside). Returns kCourtPathLegs + 1 points.
    inline std::vector<Vec2> CourtPath(Vec2 center, Vec2 start, RandomIndexFn const& pick)
    {
        std::vector<Vec2> path;
        Vec2 p = start;
        float const d0 = DungeonKit::Distance(center, start);
        if (d0 > Tune::kCourtPathMaxYd)
            p = DungeonKit::Advance(center, DungeonKit::BearingTo(center, start), Tune::kCourtPathMaxYd);
        path.push_back(p);
        std::uint32_t constexpr kBearings = 24;
        for (std::uint32_t leg = 0; leg < Tune::kCourtPathLegs; ++leg)
        {
            std::uint32_t const first = std::uint32_t(pick(kBearings));
            std::optional<Vec2> next;
            for (std::uint32_t i = 0; i < kBearings && !next; ++i)
            {
                float const bearing = float((first + i * 5) % kBearings) * DungeonKit::kTwoPi / float(kBearings);
                Vec2 const q = DungeonKit::Advance(p, bearing, Tune::kCourtLegYd);
                if (DungeonKit::Distance(center, q) <= Tune::kCourtPathMaxYd)
                    next = q;
            }
            if (!next)
                next = DungeonKit::Advance(p, DungeonKit::BearingTo(p, center), Tune::kCourtLegYd);
            path.push_back(*next);
            p = *next;
        }
        return path;
    }

    // The path leg `k` (0-based) starts this long after the move's start (beat 5 + k).
    constexpr std::uint32_t CourtLegStartMs(std::uint32_t k)
    {
        return Tune::kCourtPathStartMs + k * Tune::kCourtBeatMs;
    }
}

#endif
