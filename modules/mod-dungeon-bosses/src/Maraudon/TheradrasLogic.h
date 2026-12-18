/*
 * mod-dungeon-bosses, Maraudon D9: Princess Theradras (12201), pure half (no engine headers;
 * tests/mara_theradras_test.cpp). Build spec docs/dungeons/maraudon-rework.md "Princess Theradras" (S:1600-1883, Build
 * spec 1832), decisions 35-37, ruling 8; handoff section 3.5 D9 digest, 3.6, 3.8 (NAVMESH 5.9), 3.9 (G1-TAGS-READY row
 * 9), 3.11 (P1, P2, P6, P9) and section 10 (#7 B, #24 B). The engine half is boss_princess_theradras_rework.cpp; the
 * hard mode's hooks are TheradrasFight.h (D9H raises Numbers in its OnEngage).
 *
 *   Spells    kSpellsTheradras (222830-222909), declared in apps/dbc-tools source/npcs/maraudon/princess_theradras.py
 *   Tags      kDrillTagsTheradras (1360-1379): 1360-1369 are G1's numbers for the same mechanics (G1-TAGS-READY.txt,
 *             FINAL); 1370-1372 are this WP's bar latch ids (never a shape)
 *   Tune      every percent and cadence (rule 24); NH pairs are { normal, heroic }; Numbers is the per-pull set
 *   Creatures kCreaturesTheradras 302092-302099: the Bonds of Stone, Dust and Sight 302092-302094, the Dust Devil
 *             302095; 302096-302099 spare
 *   Visuals   the VISUALS-REPORT picks (section 3.10; V has not run): kVisual* below, a Shared-file request for V's
 *             _visuals.py (princess_theradras.py names the same numbers)
 *
 * Frame as MaraudonRework.h: +x north, +y west; a bearing is the angle from +x toward +y (NAVMESH 5.9's "0 north, 90
 * west"). The bonds sit 20 yd from the Remains at bearings 0, 120 and 240 (section 10 #24 B; NAVMESH 5.9 offset 0: all
 * three on dry floor, 18.8 yd from the dry edge). The dry platform's outline (PlatformPolygon) is NAVMESH 5.9's dry
 * edge by bearing less a 3 yd margin; every knockback landing and every devil leg stays inside it (rule 133).
 */

#ifndef MOD_DUNGEON_BOSSES_MARAUDON_THERADRAS_LOGIC_H
#define MOD_DUNGEON_BOSSES_MARAUDON_THERADRAS_LOGIC_H

#include "MaraudonRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

namespace Theradras
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    // Every spell of this WP sits in this slice (MaraudonRework.h; ids.yaml reservation `maraudon`).
    inline constexpr MaraudonRework::IdSlice kSpellSlice = MaraudonRework::kSpellsTheradras;
    inline constexpr MaraudonRework::IdSlice kTagBlock = MaraudonRework::kDrillTagsTheradras;
    inline constexpr MaraudonRework::IdSlice kCreatureSlice = MaraudonRework::kCreaturesTheradras;
    inline constexpr std::uint32_t kSlot = MaraudonRework::SLOT_THERADRAS;
    inline constexpr std::uint32_t kEntry = MaraudonRework::NPC_THERADRAS;
    inline constexpr char kKey[] = "theradras";             // the log key and `.dbtest mara theradras`

    // ----------------------------------------------------------------------------------------------------------------
    // The bonds
    // ----------------------------------------------------------------------------------------------------------------
    enum class Bond : std::uint8_t
    {
        Stone = 0,      // Stoneskin
        Dust = 1,       // Dust Field
        Sight = 2,      // Repulsive Gaze
    };
    inline constexpr std::uint32_t kBondCount = 3;
    // The bots' default order (Build spec "Bond order for bots: Stone, Dust, then (heroic) Sight").
    inline constexpr std::array<Bond, kBondCount> kBondOrder{ { Bond::Stone, Bond::Dust, Bond::Sight } };

    constexpr std::uint32_t Index(Bond b) { return std::uint32_t(b); }

    // The new units (creature_template in princess_theradras.py).
    inline constexpr std::uint32_t NPC_BOND_STONE = kCreatureSlice.first + 0;     // 302092
    inline constexpr std::uint32_t NPC_BOND_DUST = kCreatureSlice.first + 1;      // 302093
    inline constexpr std::uint32_t NPC_BOND_SIGHT = kCreatureSlice.first + 2;     // 302094
    inline constexpr std::uint32_t NPC_DUST_DEVIL = kCreatureSlice.first + 3;     // 302095 (heroic)
    static_assert(NPC_DUST_DEVIL <= kCreatureSlice.last, "Theradras's units stay in her creature slice");
    inline constexpr char kBondScriptName[] = "npc_mara_theradras_bond_rework";
    inline constexpr char kDevilScriptName[] = "npc_mara_theradras_dust_devil_rework";
    inline constexpr std::uint32_t GO_REMAINS = MaraudonRework::GO_ZAETARS_REMAINS;     // 301600 (this WP's rev)

    constexpr std::uint32_t BondEntry(Bond b)
    {
        return b == Bond::Stone ? NPC_BOND_STONE : b == Bond::Dust ? NPC_BOND_DUST : NPC_BOND_SIGHT;
    }

    constexpr char const* BondName(Bond b)
    {
        return b == Bond::Stone ? "stone" : b == Bond::Dust ? "dust" : "sight";
    }

    // The ring (section 10 #24 B): 20 yd from the Remains at bearings 0, 120, 240 (Stone north, Dust west-south-west
    // toward her spawn, Sight east-south-east at the approach corridor's edge). Precomputed (std::cos is not constexpr
    // on every compiler); the host test checks them against Advance.
    inline constexpr float kBondRingYd = 20.f;
    inline constexpr std::array<float, kBondCount> kBondBearingDeg{ { 0.f, 120.f, 240.f } };
    inline constexpr std::array<Vec2, kBondCount> kBondSpots{ {
        { 47.96f, 62.71f },             // Stone, bearing 0 (28.7 yd from her spawn, 27.3 from the lake edge)
        { 17.96f, 80.030508f },         // Dust, bearing 120 (10.4 yd from her spawn, 19.1 from the lake edge)
        { 17.96f, 45.389492f },         // Sight, bearing 240 (39.1 yd from her spawn, 35.0 from the lake edge)
    } };

    constexpr Vec2 BondSpot(Bond b) { return kBondSpots[Index(b)]; }

    // The VISUALS-REPORT picks (VR "Per-boss id constants" THERADRAS; section 3.10). V's _visuals.py takes them over;
    // 94185-94190 and the two pillar displays are V's new rows (they must exist before the deploy).
    inline constexpr std::uint32_t kVisualBodyDisplay = 12292;  // CDI, her stock body (anims 32/16/17 only)
    inline constexpr std::uint32_t kVisualBoulder = 94186;      // SV, copy of 10475 with anim 32 (never 1506)
    inline constexpr std::uint32_t kVisualMark = 94185;         // SV, the stone over the carrier's head (attach kit)
    inline constexpr std::uint32_t kVisualField = 94187;        // SV, the SandVortex State on her (never 6259)
    inline constexpr std::uint32_t kVisualGaze = 94190;         // SV, the gaze ring (never SV 247: Sunken Temple's)
    inline constexpr std::uint32_t kVisualDevil = 94188;        // SV, CycloneEarth State on the devil
    inline constexpr std::uint32_t kVisualCrust = 94189;        // SV, GrizzlyHills_Boulder01 State at 0.8 (crusted)
    inline constexpr std::uint32_t kVisualStoneskin = 90956;    // SV, the shipped gray tint (never 366)
    inline constexpr std::uint32_t kVisualChains = 90704;       // SV, the shipped white beam (never 11917)
    inline constexpr std::uint32_t kVisualGrief = 90554;        // SV, the shipped red State (never 11142)
    inline constexpr std::uint32_t kVisualBreak = 9731;         // SV, Break Bonds 59463 (verified)
    inline constexpr std::uint32_t kVisualPillarDisplay = 90420;    // CDI, ID_Pillar (V's new row)
    inline constexpr std::uint32_t kVisualStumpDisplay = 90421;     // CDI, ID_PillarBase (V's new row)
    inline constexpr std::uint32_t kVisualDevilDisplay = 11686;     // CDI, the invisible stalker (Landslide's)
    inline constexpr std::uint32_t kVisualRemainsDisplay = 3171;    // GODI, TombStoneMonument02 (GO 301600)

    // Her stock Thrash (Spell.dbc 8876; her stock SmartAI row 0, "On Reset - Cast Thrash", kept as the C++'s).
    inline constexpr std::uint32_t SPELL_STOCK_THRASH = 8876;

    enum TheradrasSpells : std::uint32_t
    {
        SPELL_BOULDER_MARK      = kSpellSlice.first + 0,    // 222830 the mark on a carrier (5.5 s, SV 94185)
        SPELL_BOULDER_LOOK      = kSpellSlice.first + 1,    // 222831 the boulder thrown at the lock (SV 94186)
        SPELL_BOULDER_HIT       = kSpellSlice.first + 2,    // 222832 the landing: resolve copy, Physical
        SPELL_BOULDER_STUN      = kSpellSlice.first + 3,    // 222833 the landing's 2 s stun rider
        SPELL_SHAKE             = kSpellSlice.first + 4,    // 222834 every landing: 3% (heroic 6%) to all
        SPELL_STONESKIN         = kSpellSlice.first + 5,    // 222835 Bond of Stone: damage taken -X% (script bp0)
        SPELL_DUST_FIELD        = kSpellSlice.first + 6,    // 222836 Dust Field: the 2 s bar
        SPELL_DUST_ROOT         = kSpellSlice.first + 7,    // 222837 Dust Field: 8 s rooted in the storm (SV 94187)
        SPELL_DUST_STORM_HIT    = kSpellSlice.first + 8,    // 222838 the inner storm: resolve copy, Nature
        SPELL_DUST_PULSE        = kSpellSlice.first + 9,    // 222839 the outer storm: script hit, Nature
        SPELL_GAZE_2000         = kSpellSlice.first + 10,   // 222840 Repulsive Gaze: the 2 s bar
        SPELL_GAZE_1500         = kSpellSlice.first + 11,   // 222841 Repulsive Gaze: the 1.5 s bar (heroic)
        SPELL_GAZE_1000         = kSpellSlice.first + 12,   // 222842 Repulsive Gaze: the 1 s bar (heroic)
        SPELL_GAZE_HIT          = kSpellSlice.first + 13,   // 222843 the Gaze: resolve copy, Shadow
        SPELL_GAZE_LOOK         = kSpellSlice.first + 14,   // 222844 the Gaze's ring on her (SV 94190)
        SPELL_GAZE_FEAR         = kSpellSlice.first + 15,   // 222845 the 2 s fear rider (Gaze and stump)
        SPELL_GRIEF             = kSpellSlice.first + 16,   // 222846 Grief: +20% damage and attack speed a stack
        SPELL_GRIEF_HEROIC      = kSpellSlice.first + 17,   // 222847 Grief: +25% a stack (heroic, hard mode)
        SPELL_BOND_CHAIN        = kSpellSlice.first + 18,   // 222848 a bond's chain to her (channel, SV 90704)
        SPELL_BOND_BREAK        = kSpellSlice.first + 19,   // 222849 a bond breaking (SV 9731)
        SPELL_STONE_CRUST       = kSpellSlice.first + 20,   // 222850 heroic Stone Crust: half speed and haste, 17 s
        SPELL_CRUST_HIT         = kSpellSlice.first + 21,   // 222851 the crust's burst: resolve copy, Physical
        SPELL_DEVIL_HIT         = kSpellSlice.first + 22,   // 222852 a dust devil's touch: resolve copy, Nature
        SPELL_DEVIL_LOOK        = kSpellSlice.first + 23,   // 222853 the devil's cyclone (SV 94188)
        SPELL_STUMP_GLOW        = kSpellSlice.first + 24,   // 222854 the stump's 2 s glow (SV 94190)
        SPELL_STUMP_HIT         = kSpellSlice.first + 25,   // 222855 Gaze of the Stump: resolve copy, Shadow
        // 222856-222909 spare
    };
    inline constexpr std::uint32_t kSpellsUsed = 26;
    static_assert(SPELL_STUMP_HIT == kSpellSlice.first + kSpellsUsed - 1, "the spell count matches the list");
    static_assert(SPELL_STUMP_HIT <= kSpellSlice.last, "Theradras's spells must stay in her slice");

    // Registry tags. 1360-1369 are G1's (G1-TAGS-READY.txt row 9, FINAL): the same number for the same mechanic on both
    // difficulties. Who posts what live (rule 29) is in each line.
    enum TheradrasTags : std::uint32_t
    {
        TAG_BOULDER         = kTagBlock.first + 0,  // 1360 the carried 6 yd mark (pct 0) and its 6 yd landing (live)
        TAG_BOULDER_JUDGE   = kTagBlock.first + 1,  // 1361 the carrier's lock off the named bond: log only
                                                    //      ("boulder-off-bond"); the drill's DropJudgeTag(1360)
        TAG_BOND_FOOT       = kTagBlock.first + 2,  // 1362 a bond's foot: the drill's goal circle only; live uses
                                                    //      DropSpotRule::Prefer on the pillar, no shape
        TAG_DUST_FIELD      = kTagBlock.first + 3,  // 1363 the inner storm, a lasting circle on her (live)
        TAG_GAZE            = kTagBlock.first + 4,  // 1364 Repulsive Gaze, a look-away within 40 yd (live)
        TAG_DUST_DEVIL      = kTagBlock.first + 5,  // 1365 H a dust devil's 5 yd circle (live)
        TAG_CRUST           = kTagBlock.first + 6,  // 1366 H the crusted ally: a 3 yd Decoy ring on them (live,
                                                    //      drawn, bots ignore it; their drop reads PreferUnit)
        TAG_CRUST_BURST     = kTagBlock.first + 7,  // 1367 H the crust's 10 yd burst nobody freed (live)
        TAG_STUMP_GAZE      = kTagBlock.first + 8,  // 1368 H Gaze of the Stump (live: the stump is the unit source)
        TAG_GRIEF           = kTagBlock.first + 9,  // 1369 Grief and Stoneskin: log only, no shape
        TAG_BAR_DUST        = kTagBlock.first + 10, // 1370 the Dust Field bar's latch id (BarSpec.tag, never a shape)
        TAG_BAR_GAZE        = kTagBlock.first + 11, // 1371 the Repulsive Gaze bar's latch id
        TAG_BAR_SPARE       = kTagBlock.first + 12, // 1372 reserved (a bar latch); 1373-1379 free
    };
    static_assert(TAG_BAR_SPARE <= kTagBlock.last, "Theradras's tags must stay in her block");

    // Text groups (creature_text 12201: new, she had none; the spec's text table). Groups 10-19 are D9H's (its own rev
    // writes them: "My sons! Your mother calls!" and the rest).
    enum TheradrasTexts : std::uint8_t
    {
        YELL_AGGRO          = 0,    // "You will not take him from me!"
        EMOTE_BOULDER       = 1,    // "%s raises a boulder over $n!"
        EMOTE_GAZE          = 2,    // "%s turns her gaze on you. Look away!"
        YELL_BOND_BREAKS    = 3,    // "No! He is mine. He is all I have!"
        YELL_LAST_BOND      = 4,    // heroic, the third bond: "Then there is nothing left. Nothing!"
        EMOTE_STUMP         = 5,    // heroic: the stump's gaze (this WP: designer question 3)
        EMOTE_CRUST         = 6,    // heroic: Stone Crust (this WP: designer question 3)
    };
    inline constexpr std::uint8_t kTextGroupHardModeFirst = 10;
    inline constexpr std::uint8_t kTextGroupHardModeLast = 19;

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = MaraudonRework::kWarnFloorMs;     // rule 7
        inline constexpr NH<std::uint32_t> kHealth = MaraudonRework::Health::kTheradras;

        // Boulder (S:1648-1653, Build spec): every 12 s, the first at 8 s; a 4 s mark that follows its carrier, then a
        // 6 yd circle locks where they stand and lands 1.5 s later: 40% (heroic 80%) and a 2 s stun (the stand-in for
        // Weakened), the carrier too; every landing shakes 3% (heroic 6%) to everyone. A bond inside is cracked.
        inline constexpr std::uint32_t kBoulderFirstMs = 8000;
        inline constexpr std::uint32_t kBoulderEveryMs = 12000;
        inline constexpr std::uint32_t kBoulderCarryMs = 4000;
        inline constexpr std::uint32_t kBoulderFallMs = 1500;
        inline constexpr std::uint32_t kBoulderMarkAuraMs = 5500;   // the carry and the fall; the landing takes it
        inline constexpr std::uint32_t kBoulderStunMs = 2000;
        inline constexpr float kBoulderYd = 6.f;
        // A bond is "inside the circle" when its centre is within the radius plus this (the pillar's half width, VR
        // 3.4 x 3.8 yd).
        inline constexpr float kBondHitPadYd = 1.5f;
        // The bots' drop goal: a preferred spot this far round the pillar (two carriers fit on opposite sides, each
        // circle still holding the pillar: landing <= 4 yd from it, 6 yd radius).
        inline constexpr float kBondPreferYd = 4.5f;
        inline constexpr float kCrustPreferYd = 3.f;                // the crusted ally's live spot (BM-MA1 F87)
        inline constexpr std::uint32_t kMaxMarks = 4;               // one plus three broken bonds

        // Dust Field (S:1657-1659): every 30 s, the first at 15 s: a 2 s bar, then 8 s rooted in a storm.
        inline constexpr std::uint32_t kDustFirstMs = 15000;
        inline constexpr std::uint32_t kDustEveryMs = 30000;
        inline constexpr std::uint32_t kDustCastMs = 2000;
        inline constexpr std::uint32_t kDustStormMs = 8000;
        inline constexpr std::uint32_t kDustTickMs = 1000;
        inline constexpr std::uint32_t kDustKnockEveryMs = 2000;
        inline constexpr float kDustKnockYd = 10.f;

        // Repulsive Gaze (S:1660-1662): every 20 s, the first at 16 s: an emote and a bar; 40 yd; a 2 s fear. Held up
        // to 3 s so it never ends in the 3 s before a Boulder lands (S:1690-1691).
        inline constexpr std::uint32_t kGazeFirstMs = 16000;
        inline constexpr std::uint32_t kGazeEveryMs = 20000;
        inline constexpr float kGazeRangeYd = 40.f;
        inline constexpr std::uint32_t kGazeFearMs = 2000;
        inline constexpr std::uint32_t kGazeClearMs = 3000;
        inline constexpr std::uint32_t kGazeMaxDelayMs = 3000;

        // Heroic Unbound (S:1716-1726).
        inline constexpr std::uint32_t kCrustFirstMs = 10000;       // after Stone breaks (designer question 5)
        inline constexpr std::uint32_t kCrustEveryMs = 20000;
        inline constexpr std::uint32_t kCrustMs = 15000;            // the burst's clock
        inline constexpr std::uint32_t kCrustAuraMs = 17000;        // 222850's duration (RF-1 MA1, RB-42)
        inline constexpr std::uint32_t kCrustBurstWarnMs = 2000;    // the burst circle shows 2 s before (rule 7)
        inline constexpr std::uint32_t kCrustBurstGraceMs = 1000;   // the boss clock's fallback (CrustBurstsOnClock)
        // The aura outlasts the burst and its grace: the player update (Map::Update step 1) would expire a
        // kCrustMs aura before the boss AI and the registry run, and UpdateCrust's crust-gone path would cancel it.
        static_assert(kCrustAuraMs > kCrustMs + kCrustBurstGraceMs, "the crust aura outlasts the burst");
        inline constexpr float kCrustMarkYd = 3.f;
        inline constexpr float kCrustSplashYd = 10.f;
        inline constexpr float kDevilYd = 5.f;
        inline constexpr float kDevilSpeed = 3.f;
        inline constexpr float kDevilKnockYd = 10.f;
        inline constexpr std::uint32_t kDevilWarnMs = 2000;
        inline constexpr std::uint32_t kDevilTickMs = 1000;
        inline constexpr float kDevilSpawnYd = 10.f;                // a devil forms this far from her
        inline constexpr std::uint32_t kStumpGlowMs = 2000;

        inline constexpr std::uint32_t kFightLongMs = 30 * 60 * 1000;   // a lasting shape's life (the fight's end
                                                                        // takes it first)
        inline constexpr std::uint32_t kRetryMs = 1000;             // a beat that found nobody, a refused bar
        inline constexpr std::uint32_t kUpkeepMs = 1000;            // rule 25: Stoneskin and Grief reasserted
        inline constexpr std::uint32_t kChainRefreshMs = 2000;      // the bonds' chains re-cast when dropped
        inline constexpr std::uint32_t kBondDespawnMs = 60000;      // the stumps stand this long after her death
        inline constexpr float kKnockSpeedZ = 7.f;                  // the throws' vertical speed (kRingPushSpeedZ)
        inline constexpr float kPlatformMarginYd = 3.f;             // NAVMESH 5.9's dry edge less this
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The per-pull numbers (Build spec, the Empowered table S:1727-1733). Columns: [0] no bond broken, [1] one, [2]
    // two. D9H (TheradrasFight::Numbers) raises them in its OnEngage: pinColumn, cracking, griefClockMs.
    // ----------------------------------------------------------------------------------------------------------------
    struct Numbers
    {
        float boulderPct = 40.f;
        float shakePct = 3.f;
        std::uint32_t cracksToBreak = 2;
        bool lastBondHolds = true;              // normal: the last standing bond cannot be cracked
        bool cracking = true;                   // false: Boulders crack nothing (D9H: "the sons hold the chains")
        std::array<float, 3> stoneskinPct{ { 30.f, 30.f, 30.f } };
        std::array<float, 3> dustOuterPct{ { 2.f, 2.f, 2.f } };     // a second, everyone outside the inner circle
        std::array<float, 3> dustInnerPct{ { 6.f, 6.f, 6.f } };     // a second, inside the inner circle
        std::array<float, 3> dustInnerYd{ { 20.f, 20.f, 20.f } };
        std::array<std::uint32_t, 3> gazeCastMs{ { 2000, 2000, 2000 } };
        std::array<float, 3> gazePct{ { 30.f, 30.f, 30.f } };
        float griefPct = 20.f;                  // damage and attack speed a stack (the aura's own numbers)
        std::uint32_t griefClockMs = 0;         // > 0: once every bond is broken, one more stack per this (heroic)
        std::uint32_t griefCeiling = 2;         // RB-121: the most stacks (normal: the two bonds that can break)
        bool unbound = false;                   // heroic: a broken bond's power turns loose
        float crustSelfPct = 0.f;
        float crustSplashPct = 0.f;
        float devilPct = 0.f;
        std::uint32_t devilCeiling = 0;         // RB-121: the most devils at once
        float stumpGazePct = 0.f;
        // -1: the column follows the broken bonds; 0-2: pinned (D9H: Stone 0, Dust 2, Sight 2 while the sons hold).
        std::array<std::int8_t, kBondCount> pinColumn{ { -1, -1, -1 } };
    };

    inline Numbers NumbersFor(bool heroic)
    {
        Numbers n;
        if (!heroic)
            return n;
        n.boulderPct = 80.f;
        n.shakePct = 6.f;
        n.cracksToBreak = 3;
        n.lastBondHolds = false;
        n.stoneskinPct = { { 40.f, 55.f, 70.f } };
        n.dustOuterPct = { { 4.f, 6.f, 8.f } };
        n.dustInnerPct = { { 12.f, 12.f, 12.f } };
        n.dustInnerYd = { { 20.f, 30.f, 40.f } };
        n.gazeCastMs = { { 2000, 1500, 1000 } };
        n.gazePct = { { 60.f, 80.f, 90.f } };
        n.griefPct = 25.f;
        n.griefClockMs = 10000;
        n.griefCeiling = 40;                    // RB-121: 37 clock stacks (370 s past the third break), logged
        n.unbound = true;
        n.crustSelfPct = 80.f;
        n.crustSplashPct = 30.f;
        n.devilPct = 20.f;
        n.devilCeiling = 12;                    // RB-121: six minutes of Dust slots, logged
        n.stumpGazePct = 60.f;
        return n;
    }

    // Rule 136 (the hard mode at least the heroic): every value of `a` at least `b`'s, harder way round (a cast time
    // no longer, a clock no slower), except Stoneskin (S:1760-1766: 40% on purpose).
    inline bool NumbersAtLeast(Numbers const& a, Numbers const& b)
    {
        bool ok = a.boulderPct >= b.boulderPct && a.shakePct >= b.shakePct && a.cracksToBreak >= b.cracksToBreak
            && a.griefPct >= b.griefPct && a.griefCeiling >= b.griefCeiling && a.unbound >= b.unbound
            && a.crustSelfPct >= b.crustSelfPct && a.crustSplashPct >= b.crustSplashPct && a.devilPct >= b.devilPct
            && a.devilCeiling >= b.devilCeiling && a.stumpGazePct >= b.stumpGazePct;
        if (b.griefClockMs > 0)
            ok = ok && a.griefClockMs > 0 && a.griefClockMs <= b.griefClockMs;
        for (std::size_t c = 0; c < 3; ++c)
            ok = ok && a.dustOuterPct[c] >= b.dustOuterPct[c] && a.dustInnerPct[c] >= b.dustInnerPct[c]
                && a.dustInnerYd[c] >= b.dustInnerYd[c] && a.gazeCastMs[c] <= b.gazeCastMs[c]
                && a.gazePct[c] >= b.gazePct[c];
        return ok;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Bond state and the pure rules (tests/mara_theradras_test.cpp)
    // ----------------------------------------------------------------------------------------------------------------
    struct BondState
    {
        std::uint32_t cracks = 0;
        bool broken = false;
        std::uint64_t brokenAtMs = 0;
    };
    using Bonds = std::array<BondState, kBondCount>;

    inline std::uint32_t BrokenCount(Bonds const& bonds)
    {
        std::uint32_t n = 0;
        for (BondState const& b : bonds)
            n += b.broken ? 1 : 0;
        return n;
    }

    // A Boulder may crack this bond now: standing, cracking on, and (normal) not the last one standing.
    inline bool Crackable(Bonds const& bonds, Numbers const& n, Bond b)
    {
        if (!n.cracking || bonds[Index(b)].broken)
            return false;
        if (n.lastBondHolds && BrokenCount(bonds) + 1 >= kBondCount)
            return false;
        return true;
    }

    inline std::uint32_t CracksLeft(Bonds const& bonds, Numbers const& n, Bond b)
    {
        std::uint32_t const done = bonds[Index(b)].cracks;
        return done >= n.cracksToBreak ? 0 : n.cracksToBreak - done;
    }

    // The bond the bots' Boulders go to: among the crackable ones, one already cracked first (the most cracks; "a bond
    // a human cracked goes first"), then the default order Stone, Dust, Sight. nullopt: none.
    inline std::optional<Bond> NamedBond(Bonds const& bonds, Numbers const& n)
    {
        std::optional<Bond> best;
        for (Bond b : kBondOrder)
        {
            if (!Crackable(bonds, n, b))
                continue;
            if (!best || bonds[Index(b)].cracks > bonds[Index(*best)].cracks)
                best = b;
        }
        return best;
    }

    // Each carrier's goal, in pick order: the named bond takes as many carriers as it has cracks left, then the next
    // named bond, and so on; the rest have none (they drop clear of the group). Normal's last bond stays out (a bond
    // that would break this Boulder already counts as broken for the next carrier).
    inline std::vector<std::optional<Bond>> AssignCarriers(Bonds const& bonds, Numbers const& n,
        std::uint32_t carriers)
    {
        std::vector<std::optional<Bond>> out(carriers);
        Bonds sim = bonds;
        for (std::uint32_t i = 0; i < carriers; ++i)
        {
            std::optional<Bond> const goal = NamedBond(sim, n);
            if (!goal)
                break;
            out[i] = goal;
            BondState& s = sim[Index(*goal)];
            ++s.cracks;
            if (s.cracks >= n.cracksToBreak)
                s.broken = true;
        }
        return out;
    }

    // The column a standing bond's power reads: the broken bonds, or D9H's pin.
    inline std::uint32_t Column(Bonds const& bonds, Numbers const& n, Bond b)
    {
        std::int8_t const pin = n.pinColumn[Index(b)];
        if (pin >= 0)
            return std::min<std::uint32_t>(std::uint32_t(pin), 2);
        return std::min<std::uint32_t>(BrokenCount(bonds), 2);
    }

    inline float StoneskinPct(Bonds const& bonds, Numbers const& n)
    {
        return n.stoneskinPct[Column(bonds, n, Bond::Stone)];
    }

    struct DustNumbers
    {
        float outerPct = 0.f;
        float innerPct = 0.f;
        float innerYd = 0.f;
    };

    inline DustNumbers DustFor(Bonds const& bonds, Numbers const& n)
    {
        std::uint32_t const c = Column(bonds, n, Bond::Dust);
        return { n.dustOuterPct[c], n.dustInnerPct[c], n.dustInnerYd[c] };
    }

    struct GazeNumbers
    {
        std::uint32_t castMs = 0;
        std::uint32_t warnMs = 0;       // the emote to the hit: the bar, never under the floor (rule 7)
        float pct = 0.f;
    };

    inline GazeNumbers GazeFor(Bonds const& bonds, Numbers const& n)
    {
        std::uint32_t const c = Column(bonds, n, Bond::Sight);
        std::uint32_t const cast = n.gazeCastMs[c];
        return { cast, std::max(cast, Tune::kWarnFloorMs), n.gazePct[c] };
    }

    // The bar spell for a cast time (the three bars of the Empowered table).
    constexpr std::uint32_t GazeBarSpell(std::uint32_t castMs)
    {
        return castMs <= 1000 ? SPELL_GAZE_1000 : castMs <= 1500 ? SPELL_GAZE_1500 : SPELL_GAZE_2000;
    }

    // Marked players per Boulder: one, plus one per broken bond (S:1665; heroic S:1729), at most the players.
    inline std::uint32_t MarksPerBoulder(Bonds const& bonds, std::uint32_t players)
    {
        std::uint32_t const want = std::min(1 + BrokenCount(bonds), Tune::kMaxMarks);
        return std::min(want, players);
    }

    // Grief stacks at `nowMs`: one per broken bond; with a clock, once every bond is broken, one more per clockMs
    // from the last break; never above the ceiling (RB-121).
    inline std::uint32_t GriefAt(Bonds const& bonds, Numbers const& n, std::uint64_t nowMs)
    {
        std::uint32_t stacks = BrokenCount(bonds);
        if (n.griefClockMs > 0 && stacks == kBondCount)
        {
            std::uint64_t last = 0;
            for (BondState const& b : bonds)
                last = std::max(last, b.brokenAtMs);
            if (nowMs > last)
                stacks += std::uint32_t((nowMs - last) / n.griefClockMs);
        }
        return std::min(stacks, std::max(n.griefCeiling, BrokenCount(bonds)));
    }

    // The Gaze's hold (S:1690-1691): the least delay that keeps every known landing out of (end, end + clear]; never
    // more than maxDelay (then maxDelay: logged by the caller).
    inline std::uint32_t GazeDelayMs(std::uint64_t gazeEndMs, std::vector<std::uint64_t> const& landingsMs,
        std::uint32_t clearMs = Tune::kGazeClearMs, std::uint32_t maxDelayMs = Tune::kGazeMaxDelayMs)
    {
        std::uint64_t end = gazeEndMs;
        for (std::uint32_t pass = 0; pass < 8; ++pass)
        {
            bool moved = false;
            for (std::uint64_t landing : landingsMs)
                if (landing > end && landing <= end + clearMs)
                {
                    end = landing;      // end with the landing: the feared players are not under one
                    moved = true;
                }
            if (!moved)
                break;
        }
        return std::uint32_t(std::min<std::uint64_t>(end - gazeEndMs, maxDelayMs));
    }

    // Stone Crust's burst order (R-1-B M1). Engine order: Map::Update runs the creature AI (UpdateNonPlayerObjects)
    // before sScriptMgr->OnMapUpdate, which runs BM's Registry::Tick, and the splash reads its eligibility (the crust
    // aura excluded) at resolve time. So the crust stays on until the splash resolves: the splash's OnResolve does the
    // self hit and takes the aura off. The boss clock bursts only as a fallback: no splash pending (refused or
    // dropped) once burstAt is reached, or one still pending kCrustBurstGraceMs past it (then it is canceled first).
    constexpr bool CrustBurstsOnClock(bool splashPending, std::uint64_t nowMs, std::uint64_t burstAtMs,
        std::uint32_t graceMs = Tune::kCrustBurstGraceMs)
    {
        if (!burstAtMs || nowMs < burstAtMs)
            return false;
        return !splashPending || nowMs >= burstAtMs + graceMs;
    }

    // The next beat: the old due plus the period, never sooner than half a period from now.
    constexpr std::uint64_t NextBeat(std::uint64_t due, std::uint64_t now, std::uint64_t period)
    {
        return std::max(due + period, now + period / 2);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The dry platform (NAVMESH 5.9, dry edge by bearing from the Remains; 270 is the approach corridor, capped)
    // ----------------------------------------------------------------------------------------------------------------
    inline constexpr std::uint32_t kPlatformSteps = 24;     // every 15 degrees
    inline constexpr std::array<float, kPlatformSteps> kDryEdgeYd{ {
        48.5f, 46.5f, 42.5f, 40.5f, 39.5f, 38.5f, 39.0f, 38.5f, 39.5f, 40.5f, 43.0f, 47.0f,
        48.5f, 51.0f, 53.5f, 54.5f, 55.5f, 57.5f, 58.0f, 60.0f, 57.0f, 54.5f, 53.0f, 50.5f,
    } };

    inline float PlatformRadius(std::uint32_t step)
    {
        return kDryEdgeYd[step % kPlatformSteps] - Tune::kPlatformMarginYd;
    }

    inline std::vector<Vec2> PlatformPolygon()
    {
        std::vector<Vec2> points;
        points.reserve(kPlatformSteps);
        Vec2 const c = MaraudonRework::kRemains.XY();
        for (std::uint32_t i = 0; i < kPlatformSteps; ++i)
            points.push_back(DungeonKit::Advance(c, DungeonKit::kTwoPi * float(i) / float(kPlatformSteps),
                PlatformRadius(i)));
        return points;
    }

    // The platform's floor band (NAVMESH 5.9: z -129.7..-123.4 dry), with the room box's margins.
    inline constexpr float kPlatformZMin = -131.7f;
    inline constexpr float kPlatformZMax = -120.4f;

    inline MaraudonRework::Arena PlatformArena()
    {
        return MaraudonRework::Arena(MaraudonRework::ArenaRegion::Polygon(PlatformPolygon(), kPlatformZMin,
            kPlatformZMax));
    }

    // A throw of up to `wantYd` from `center` through `at`, cut to the longest whole-yard length whose landing
    // `onFloor` accepts (rule 133); 0: no throw (nothing on the floor that way).
    template <typename OnFloor>
    float ThrowYd(Vec2 center, Vec2 at, float wantYd, OnFloor&& onFloor)
    {
        float const d = DungeonKit::Distance(center, at);
        float const bearing = d < 0.05f ? 0.f : DungeonKit::BearingTo(center, at);
        for (float yd = wantYd; yd >= 1.f; yd -= 1.f)
            if (onFloor(DungeonKit::Advance(at, bearing, yd)))
                return yd;
        return 0.f;
    }
}

#endif
