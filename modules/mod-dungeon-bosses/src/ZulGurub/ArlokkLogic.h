/*
 * mod-dungeon-bosses, Zul'Gurub D5: High Priestess Arlokk (14515), the pure, host-testable part (no engine headers;
 * tests/zg_arlokk_test.cpp). WP-D5 owns this file: the spell ids of its slice, its creatures, its texts, its registry
 * tags, the plaza's geometry (NAVMESH 5), every number of the fight (rule 12: health per player and every percent as
 * `constexpr` here) and the rules the engine side calls (the cycle, the counts, where she hides, the search points, the
 * strikes' shapes and shares, the gongs).
 *
 * Build spec: docs/dungeons/zul-gurub-rework.md "## High Priestess Arlokk" (AR1-AR12, AR18, Tuning starting points,
 * Heroic; rulings 16, 99-107); HANDOFF section 3.7.5, sections 3.5 rules 1-40, 3.6, 3.8 (NM 5: the plaza), section 7
 * #8 A (the honest sweep), #18 A (the floor gong) and section 10. The hard mode (D5H, Bethekk: AR13-AR17) keeps its own
 * numbers in ArlokkHardModeLogic.h and fights on this boss through ArlokkFight.h.
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_ARLOKK_LOGIC_H
#define MOD_DUNGEON_BOSSES_ZG_ARLOKK_LOGIC_H

#include "ZulGurubRework.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace ZgArlokk
{
    using ZulGurubRework::IdRange;

    std::uint32_t constexpr kSlot = ZulGurubRework::DATA_ARLOKK;
    std::uint32_t constexpr kEntry = ZulGurubRework::NPC_ARLOKK;
    char constexpr kKey[] = "arlokk";
    // The raid frame is bound in wave 1 (ZulGurubRework.h kSlotWave).
    std::uint32_t constexpr kWave = 1;

    // Every spell of this WP sits in this slice, every new creature in this range (ZulGurubRework.h; ids.yaml
    // reservation `zul_gurub`). D5 uses the bottom of the creature range; D5H takes the top (301452-301456).
    inline constexpr IdRange kSpellSlice = ZulGurubRework::kSpellsArlokk;
    inline constexpr IdRange kCreatureRange = ZulGurubRework::kCreaturesArlokk;
    // The hard mode (D5H, Bethekk) keeps its own slice and ids in ArlokkHardModeLogic.h.

    // ---- spells (apps/dbc-tools source/npcs/zul_gurub/arlokk.py declares the same ids; its test pins them) ----
    enum Spells : std::uint32_t
    {
        SPELL_MARK              = kSpellSlice.first + 0,    // AR1 Mark of Arlokk: the cycle's debuff (46 s, CatMark)
        SPELL_PANTHER_FORM      = kSpellSlice.first + 1,    // AR2 the panther (stock 24190's transform)
        SPELL_VANISH_LOOK       = kSpellSlice.first + 2,    // AR2 the vanish puff (SV 255, look only)
        SPELL_FOUND_LOOK        = kSpellSlice.first + 3,    // AR2 / AR6 the "found" flare (SV 192, look only)
        SPELL_POSE_RAVAGE       = kSpellSlice.first + 4,    // AR3 her pose while she readies Ravage (look only)
        SPELL_POSE_SCATTER      = kSpellSlice.first + 5,    // AR4 ... Scatter the Herd
        SPELL_POSE_POUNCE       = kSpellSlice.first + 6,    // AR5 ... Pounce
        SPELL_RAVAGE_HIT        = kSpellSlice.first + 7,    // AR3 a share of 15% a player (a custom value, Physical)
        SPELL_SCATTER_HIT       = kSpellSlice.first + 8,    // AR4 60% (H 100%) to everyone in it but the Mark
        SPELL_POUNCE_HIT        = kSpellSlice.first + 9,    // AR5 70% (H 100%) to everyone in the lane but the Mark
        SPELL_STRIKE_MARK_HIT   = kSpellSlice.first + 10,   // AR4 / AR5 the Mark's 30%
        SPELL_GOUGE             = kSpellSlice.first + 11,   // AR7 a 2 s stun on her tank (stock 12540, 4 s)
        SPELL_EXPOSED           = kSpellSlice.first + 12,   // AR7 armor -50% for 30 s
        SPELL_AMBUSH            = kSpellSlice.first + 13,   // AR6 an unseen prowler on the Mark: 50% (H 100%)
        SPELL_BITE              = kSpellSlice.first + 14,   // AR6 a seen prowler's bite: 10%
        SPELL_GONG_REVEAL       = kSpellSlice.first + 15,   // AR8 the reveal flare on everything the gong shows
        SPELL_HARD_ENRAGE       = kSpellSlice.first + 16,   // AR18 +300% damage done
        SPELL_SHADOW_POUNCE_HIT = kSpellSlice.first + 17,   // AR10 (H) a clone's lane: 100% Shadow
        SPELL_CLONE_LOOK        = kSpellSlice.first + 18,   // AR10 (H) the clone's shadow state (look only)
        SPELL_LEAP_HIT          = kSpellSlice.first + 19,   // AR11 (H) the landing: resolve copy, 70%
        SPELL_LEAP_BLEED        = kSpellSlice.first + 20,   // AR11 (H) the bleed on everyone the landing hits
        SPELL_LEAP_LOOK         = kSpellSlice.first + 21,   // AR11 (H) and the strikes: her leap (SV 29, look only)
        SPELL_BURST_SWELL       = kSpellSlice.first + 22,   // AR12 (H) the dead prowler swells (look only)
        SPELL_BURST_HIT         = kSpellSlice.first + 23,   // AR12 (H) the burst: resolve copy, Shadow, 40%
        SPELL_BURST_LOOK        = kSpellSlice.first + 24,   // AR12 (H) the burst (look only)
    };
    std::uint32_t constexpr kSpellCount = 25;
    // Stock spells kept as they are (rule 22 copies only what the spec rescales): AR9 Shadow Word: Pain ("Stock").
    std::uint32_t constexpr kStockShadowWordPain = 24212;
    // Her daggers (stock boss_arlokk WEAPON_DAGGER, both hands; off as the panther).
    std::uint32_t constexpr kStockDagger = 10616;

    // ---- creatures (arlokk.py; no heroic templates: flat health or none, the same on both difficulties) ----
    enum Creatures : std::uint32_t
    {
        NPC_PROWLER     = kCreatureRange.first + 0,     // 301445 Zulian Prowler (AR6; 8,000 flat, hunts the Mark)
        NPC_CLONE       = kCreatureRange.first + 1,     // 301446 Shadow of Arlokk (AR10, heroic; cannot be attacked)
        NPC_BURST       = kCreatureRange.first + 2,     // 301447 a Shadow Burst's stalker (AR12, heroic; look only)
    };
    std::uint32_t constexpr kCreatureCount = 3;
    // D5H takes the top of the range from here.
    std::uint32_t constexpr kHardModeCreatureFirst = kCreatureRange.first + 7;

    // The floor gong (section 7 #18 A; the D5 rev: template, spawn guid, ScriptName) and the stock gong's rebinding.
    std::uint32_t constexpr kGongFloorEntry = ZulGurubRework::GO_GONG_FLOOR;        // 301425
    std::uint32_t constexpr kGongStockEntry = ZulGurubRework::GO_GONG_OF_BETHEKK;   // 180526
    std::uint32_t constexpr kGongFloorGuid = 3014250;                               // S0's guid rule (entry x 10)
    char constexpr kGongScriptName[] = "go_zg_gong_of_bethekk";

    // ---- texts (creature_text 14515; the D5 rev). The stock groups 0-2 stay as they are (rule 35); the new groups
    // reuse their BroadcastTextIds (10461 with sound 8416, 10472, 10450 with sound 8412) at TextRange 3 (Df-27). D5H
    // adds its own after kLastText. ----
    enum Texts : std::uint8_t
    {
        TEXT_PULL           = 3,    // "Bethekk, your priestess calls upon your might!" (stock group 0's line)
        TEXT_MARK           = 4,    // "Feast on $n, my pretties!" (stock group 1's line)
        TEXT_VANISH         = 5,    // "%s slips into the shadows."
        TEXT_FOUND_RAVAGE   = 6,    // "%s is found! She readies to ravage."
        TEXT_FOUND_SCATTER  = 7,    // "%s is found! She readies to scatter."
        TEXT_FOUND_POUNCE   = 8,    // "%s is found! She readies to pounce."
        TEXT_STRIKE_DARK    = 9,    // "%s strikes from the dark!"
        TEXT_GONG           = 10,   // "The gong lays the shadows bare!"
        TEXT_CLONES         = 11,   // "The shadows around %s split." (heroic)
        TEXT_HARD_ENRAGE    = 12,   // "%s will wait no longer!"
        TEXT_DEATH          = 13,   // "At last, I am free of the Soulflayer!" (stock group 2's line)
    };
    std::uint8_t constexpr kLastText = TEXT_DEATH;

    // ---- registry tags (block 290-309 of mod-boss-mechanics ZulGurubDrillTags.h, kZgFirstArlokkTag; tag = 290 + the
    // AR number - 1, the JK block's rule; a shared-file request adds them to the BM header and its bar arrays). D5H
    // takes AR13-AR18 (302-307) and the spares 308-309. ----
    std::uint32_t constexpr kFirstTag = 290;
    std::uint32_t constexpr TAG_HUNT = 291;             // AR2 the search sweep (Search; NotFound key Search/291)
    std::uint32_t constexpr TAG_RAVAGE = 292;           // AR3 the Stack on the Mark (shown once found)
    std::uint32_t constexpr TAG_SCATTER = 293;          // AR4 the circle on the Mark (shown once found)
    std::uint32_t constexpr TAG_POUNCE = 294;           // AR5 her lane through the Mark (shown once found)
    std::uint32_t constexpr TAG_SCREEN = 295;           // AR6 the screen ring round the Mark (bots only)
    std::uint32_t constexpr TAG_SHADOW_POUNCE = 299;    // AR10 a clone's lane (heroic, shown once found)
    std::uint32_t constexpr TAG_LEAP = 300;             // AR11 the Leap to the Mark (heroic)
    std::uint32_t constexpr TAG_BURST = 301;            // AR12 a Shadow Burst (heroic)
    std::uint32_t constexpr kLastTag = 309;

    // ---- the plaza (NAVMESH 5 and navmesh/r_arl*.out [navmesh estimate]; the frame: +x north, +y west) ----
    struct Spot
    {
        float x = 0.f;
        float y = 0.f;
    };

    // The plaza's outline (the BM-Z2 test's polygon, its nook's west side widened to NM 5's rows x -11505 to -11495, y
    // to -1600; the altar of Bethekk, moved to -11492.9, -1600.3, stands 1 yd past it): the spur (home 8 yd from its
    // tip), the body x -11555 to -11505 by y -1657 to -1600 and the nook toward the door. Floor z 41.4 to 41.5; the
    // gallery above is z 49.5 to 50 (never inside), the ramp outside the door climbs from 42.2 to 46.2.
    std::size_t constexpr kPlazaVertexCount = 12;
    inline constexpr Spot kPlaza[kPlazaVertexCount] = {
        { -11570.f, -1636.f }, { -11555.f, -1636.f }, { -11555.f, -1657.f }, { -11505.f, -1657.f },
        { -11505.f, -1648.5f }, { -11490.f, -1635.5f }, { -11490.f, -1621.5f }, { -11494.f, -1612.f },
        { -11494.f, -1600.f }, { -11555.f, -1600.f }, { -11555.f, -1621.f }, { -11570.f, -1621.f },
    };
    float constexpr kFloorZ = 41.4f;
    float constexpr kPlazaZMin = 38.f;
    float constexpr kPlazaZMax = 45.f;
    float constexpr kFloorDz = 2.f;                    // a map height this close to kFloorZ is the plaza's floor

    // Where she and the clones hide (and so where the search points lie): the body and the spur, 3 yd in from their
    // walls (rule 19: every spot on the floor and clear of the walls); never the nook by the door, where the altar
    // stands. Boxes [minX, maxX] x [minY, maxY].
    struct Box
    {
        float minX = 0.f;
        float maxX = 0.f;
        float minY = 0.f;
        float maxY = 0.f;

        constexpr bool Contains(float x, float y) const { return x >= minX && x <= maxX && y >= minY && y <= maxY; }
    };

    inline constexpr Box kHideBody{ -11552.f, -11508.f, -1654.f, -1603.f };
    inline constexpr Box kHideSpur{ -11567.f, -11555.f, -1633.f, -1624.f };

    // The two pillars (mesh holes [navmesh estimate]: 4 sq yd and 3 sq yd); the second stands under the gallery gong
    // 180386 and beside the floor gong. Nothing hides, lands or is searched within kPillarClearYd of one.
    std::size_t constexpr kPillarCount = 2;
    inline constexpr Spot kPillars[kPillarCount] = { { -11525.5f, -1602.2f }, { -11516.0f, -1648.1f } };

    // The prowlers' entry points: the ten stock Zul'Gurub Panther Triggers 15091 [DB], five a side (east: y below
    // -1625, the stock side A; west: side B), on the floor (clearance 1.6 to 7.0 yd).
    std::size_t constexpr kEntryPointsPerSide = 5;
    inline constexpr Spot kEntryEast[kEntryPointsPerSide] = {
        { -11518.3f, -1650.0f }, { -11518.5f, -1649.3f }, { -11518.5f, -1651.5f }, { -11518.4f, -1650.7f },
        { -11518.5f, -1652.9f },
    };
    inline constexpr Spot kEntryWest[kEntryPointsPerSide] = {
        { -11516.9f, -1604.2f }, { -11517.1f, -1603.5f }, { -11519.5f, -1610.6f }, { -11516.8f, -1607.5f },
        { -11516.9f, -1606.0f },
    };

    // The gongs (AR8): the stock Gong of Bethekk 180526 at the spur's tip [DB] and the floor gong at the base of the
    // gallery pillar (section 7 #18 A; the stock gallery gong 180386 stays as scenery).
    inline constexpr ZulGurubRework::Point3 kGongFloor{ -11516.2f, -1648.1f, 41.5f, 1.66679f };

    enum class Phase : std::uint8_t
    {
        Troll,      // the cycle's first 30 s: tanked, the pack comes for the Mark
        Hunt,       // the last 15 s: hidden, the raid searches, the strike at the end
    };

    enum class Strike : std::uint8_t
    {
        Ravage,     // AR3 Soak: stand with the Mark
        Scatter,    // AR4 RunOut: leave the Mark
        Pounce,     // AR5 Zone, line: clear the lane from her through the Mark
    };
    std::uint32_t constexpr kStrikeCount = 3;

    inline char const* StrikeName(Strike s)
    {
        switch (s)
        {
            case Strike::Ravage: return "ravage";
            case Strike::Scatter: return "scatter";
            case Strike::Pounce: return "pounce";
        }
        return "?";
    }

    namespace Tune
    {
        // Health per player (Build spec): 225,000 normal (4.5 million at 20), 255,000 heroic (5.1 million).
        std::uint32_t constexpr kHealthPerPlayer = 225000;
        std::uint32_t constexpr kHeroicHealthPerPlayer = 255000;

        // The 45 s cycle: 30 s seen as the troll, then a 15 s hunt; the strike lands at the cycle's end, which is the
        // next cycle's start.
        std::uint32_t constexpr kCycleMs = 45000;
        std::uint32_t constexpr kHuntAtMs = 30000;
        std::uint32_t constexpr kHuntMs = kCycleMs - kHuntAtMs;

        // AR1 the Mark: 1 per 20 at every cycle's start, never her tank; it lasts the cycle (taken off at the next
        // cycle's start; the aura runs 1 s longer, rule 31).
        std::uint32_t constexpr kMarkPerK = 20;
        std::uint32_t constexpr kMarkAuraMs = kCycleMs + 1000;

        // AR2 the hunt: she hides at least 25 yd from every Mark, with no hint; found by any player within 8 yd,
        // checked every 0.5 s (and by the bots' sweep, BM-Z2). A spot at least 10 yd from every player is preferred
        // (a hunt that ends the moment it starts is no hunt; STAGE-D5 designer question 2). Clones (H) hide at least
        // 12 yd from her and each other.
        float constexpr kHideMinFromMarkYd = 25.f;
        float constexpr kHideMinFromPlayerYd = 10.f;
        float constexpr kHideSpacingYd = 12.f;
        float constexpr kHideGridYd = 2.f;              // the hiding spots' grid
        float constexpr kPillarClearYd = 3.f;
        float constexpr kFindYd = 8.f;
        float constexpr kFindZToleranceYd = 6.f;
        std::uint32_t constexpr kFindCheckMs = 500;
        // The search points (section 7 #8 A): a square grid over the hiding boxes, each cell's center, so every
        // hiding spot is within kSearchCoverYd of a point (the BM sweep finds within findYd 8 of a searcher who
        // passes within sweptYd 2 of a point: 8 - 2 = 6).
        float constexpr kSearchSpacingYd = 7.5f;
        float constexpr kSearchCoverYd = 6.f;
        // Her pose is played again this often while she readies a strike she has been found readying.
        std::uint32_t constexpr kPoseEveryMs = 2000;

        // AR3-AR5 the strikes (on every Mark; one strike a hunt, at random).
        float constexpr kRavageRadiusYd = 8.f;
        float constexpr kRavagePctPerPlayer = 15.f;     // x the clamped held count, split among those within 8 yd
        float constexpr kScatterRadiusYd = 10.f;
        float constexpr kScatterPct = 60.f;
        float constexpr kHeroicScatterPct = 100.f;
        float constexpr kStrikeMarkPct = 30.f;          // the Mark's share of Scatter and Pounce
        float constexpr kPounceWidthYd = 8.f;
        float constexpr kPouncePastYd = 10.f;
        float constexpr kPouncePct = 70.f;
        float constexpr kHeroicPouncePct = 100.f;
        float constexpr kStrikeZToleranceYd = 5.f;
        // The lanes (her Pounce, the clones' Shadow Pounces) follow their Mark until this long before the strike,
        // then lock (AR10; her own Pounce locks the same way: STAGE-D5 designer question 3).
        std::uint32_t constexpr kLockBeforeStrikeMs = 2000;
        // Her landing after a strike: this far inside the plaza's outline at least (rule 19).
        float constexpr kLandInsetYd = 2.f;

        // AR6 the pack: through her 30 s, 1 prowler per 4 players a cycle (H 1 per 3), one more each cycle (the soft
        // enrage), one at a time from the two sides at a walk; 8,000 flat. Rule 26: never more than kPackCap a cycle
        // (reached past 6:00 only at 40 heroic; the hard enrage comes first). GAP-1 (user ruling 2026-12-03, rule 20
        // B): the spec's 15,000 let the bots (about 3,267 a second on adds at 20) kill 6.5 a troll window, behind
        // from cycle 2 (H the pull); at 8,000 they kill 12.25: normal keeps up to cycle 7 (the enrage's cycle 8 is the
        // first behind), heroic to cycle 5 (the spec's six-cycle kill).
        std::uint32_t constexpr kPackPerK = 4;
        std::uint32_t constexpr kHeroicPackPerK = 3;
        std::uint32_t constexpr kPackGrowthPerCycle = 1;
        std::uint32_t constexpr kPackCap = 30;
        std::uint32_t constexpr kPackFirstMs = 2000;
        std::uint32_t constexpr kPackLastMs = 28000;    // the last of a cycle comes no later than this
        std::uint32_t constexpr kProwlerHealth = 8000;
        float constexpr kProwlerSeenYd = 3.f;
        float constexpr kAmbushPct = 50.f;
        float constexpr kHeroicAmbushPct = 100.f;
        float constexpr kBitePct = 10.f;
        std::uint32_t constexpr kBiteEveryMs = 2000;    // a seen prowler bites this often (STAGE-D5 question 4)
        std::uint32_t constexpr kProwlerRetargetMs = 500;

        // AR6 the screen (BM-Z2 Screen): 1 per 4 players, at least 3, round each Mark at 4 yd; damage dealers nearest
        // the Mark (BM-Z2 designer question 2's default). Split between the Marks; at most a ring's capacity.
        std::uint32_t constexpr kScreenPerK = 4;
        std::uint32_t constexpr kScreenMin = 3;
        std::uint32_t constexpr kScreenMax = 12;
        float constexpr kScreenRadiusYd = 4.f;

        // AR7 Gouge: 15 s into every cycle, her tank: 2 s stunned and Exposed (armor -50%) for 30 s; the other tank
        // takes her (the bots' taunt swap event).
        std::uint32_t constexpr kGougeAtMs = 15000;
        std::uint32_t constexpr kGougeStunMs = 2000;
        std::uint32_t constexpr kExposedMs = 30000;
        float constexpr kExposedArmorPct = 50.f;

        // AR9 Shadow Word: Pain on her tank every 6 s as the troll (the stock spell).
        std::uint32_t constexpr kPainFirstMs = 3000;
        std::uint32_t constexpr kPainEveryMs = 6000;

        // AR8 the gongs: each once every 2 min; everything unseen in the room is seen for 5 s. Bots ring one by
        // standing within reach of it for 3 s (ruling 100).
        std::uint32_t constexpr kGongCooldownMs = 120000;
        std::uint32_t constexpr kGongRevealMs = 5000;
        float constexpr kGongReachYd = 5.f;
        std::uint32_t constexpr kGongBotDwellMs = 3000;

        // AR10 (H) Shadow clones: 1 per 10 players a hunt; a lane 6 yd wide from the clone through its Mark to the
        // far wall (95 yd, NM 5's longest line across the floor), 100% Shadow; every Mark is immune.
        std::uint32_t constexpr kClonePerK = 10;
        float constexpr kShadowPounceWidthYd = 6.f;
        float constexpr kShadowPounceLengthYd = 95.f;
        float constexpr kShadowPouncePct = 100.f;

        // AR11 (H) Leap to the Mark: 10 and 25 s into every cycle she leaves her tank; 1.5 s warning, 8 yd on the
        // Mark, 70% to everyone but the Mark and a bleed (3% a second for 6 s: STAGE-D5 designer question 5).
        std::uint32_t constexpr kLeapFirstMs = 10000;
        std::uint32_t constexpr kLeapSecondMs = 25000;
        std::uint32_t constexpr kLeapWarnMs = 1500;
        std::uint32_t constexpr kLeapFlightMs = 500;    // she jumps this long before the landing
        float constexpr kLeapRadiusYd = 8.f;
        float constexpr kLeapPct = 70.f;
        float constexpr kLeapBleedTickPct = 3.f;
        std::uint32_t constexpr kLeapBleedTickMs = 1000;
        std::uint32_t constexpr kLeapBleedMs = 6000;

        // AR12 (H) Shadow Burst: a prowler that dies swells and bursts 2 s later, 6 yd round it, 40% Shadow (the hard
        // mode's hook raises it).
        std::uint32_t constexpr kBurstDelayMs = 2000;
        float constexpr kBurstRadiusYd = 6.f;
        float constexpr kBurstPct = 40.f;

        // AR18 the hard enrage at 6:30 (the hard mode's hook moves it to 8:00): +300% damage done.
        std::uint32_t constexpr kEnrageMs = 390000;
        float constexpr kEnragePct = 300.f;

        // Her leaps (the strike's landing, AR11): the jump's speeds.
        float constexpr kJumpSpeedXY = 30.f;
        float constexpr kJumpSpeedZ = 8.f;
    }

    // ---- pure rules ----

    // Rule 11: 1 per k of the clamped held count, round half up, minimum 1 (the frame's Targets()).
    inline std::uint32_t PerK(std::uint32_t clamped, std::uint32_t k)
    {
        if (!k)
            return 1;
        std::uint32_t const n = (clamped + k / 2) / k;
        return n ? n : 1;
    }

    inline std::uint32_t MarkCount(std::uint32_t clamped)
    {
        return PerK(clamped, Tune::kMarkPerK);
    }

    inline std::uint32_t CloneCount(std::uint32_t clamped)
    {
        return PerK(clamped, Tune::kClonePerK);
    }

    // AR2 / AR10: when the bots' sweep (BM-Z2 Search) stops. Normal: once she is found (the bots go to the strike).
    // Heroic: an unfound clone's Shadow Pounce lane is unseen but lands, and every lane crosses the Ravage stack at the
    // Mark, so the sweep runs on until every clone is found too (R-PRI-B M2); the lanes' lock ends it either way.
    inline bool SweepDone(bool heroic, bool herFound, std::uint32_t clonesUnfound, bool locked)
    {
        return locked || (herFound && (!heroic || clonesUnfound == 0));
    }

    // AR6: the cycle's pack (cycle 0 is the pull's): 1 per 4 (H 1 per 3) plus one a cycle, capped (rule 26).
    inline std::uint32_t PackCount(std::uint32_t clamped, bool heroic, std::uint32_t cycle)
    {
        std::uint32_t const base = PerK(clamped, heroic ? Tune::kHeroicPackPerK : Tune::kPackPerK);
        std::uint64_t const n = std::uint64_t(base) + std::uint64_t(cycle) * Tune::kPackGrowthPerCycle;
        return std::uint32_t(std::min<std::uint64_t>(Tune::kPackCap, n));
    }

    // The ms into the cycle of the pack's i-th prowler (of n): evenly from kPackFirstMs to kPackLastMs, one at a time.
    inline std::uint32_t PackSpawnMs(std::uint32_t i, std::uint32_t n)
    {
        if (n <= 1)
            return Tune::kPackFirstMs;
        std::uint32_t const span = Tune::kPackLastMs - Tune::kPackFirstMs;
        return Tune::kPackFirstMs + std::uint32_t(std::uint64_t(span) * i / (n - 1));
    }

    // AR6: the ring's holders round one Mark: 1 per 4 players split between the Marks, at least 3, at most a ring.
    inline std::uint32_t ScreenSlots(std::uint32_t clamped, std::uint32_t marks)
    {
        std::uint32_t const all = PerK(clamped, Tune::kScreenPerK);
        std::uint32_t const m = marks ? marks : 1;
        std::uint32_t const each = (all + m - 1) / m;
        return std::clamp(each, Tune::kScreenMin, Tune::kScreenMax);
    }

    inline float ScatterPct(bool heroic)
    {
        return heroic ? Tune::kHeroicScatterPct : Tune::kScatterPct;
    }

    inline float PouncePct(bool heroic)
    {
        return heroic ? Tune::kHeroicPouncePct : Tune::kPouncePct;
    }

    inline float AmbushPct(bool heroic)
    {
        return heroic ? Tune::kHeroicAmbushPct : Tune::kAmbushPct;
    }

    // AR3: the Ravage on one Mark: 15% for every player in the raid (the clamped held count), split among the players
    // within 8 yd of that Mark. With two Marks (30 and 40 players) the raid's total is split between them, so each soak
    // carries what one Mark carries at 20 (STAGE-D5 designer question 1). Returns each one's percent; 0 when nobody.
    inline float RavageTotalPct(std::uint32_t clamped, std::uint32_t marks)
    {
        return Tune::kRavagePctPerPlayer * float(clamped) / float(marks ? marks : 1);
    }

    inline float RavageSharePct(std::uint32_t clamped, std::uint32_t marks, std::uint32_t inside)
    {
        if (!inside)
            return 0.f;
        return RavageTotalPct(clamped, marks) / float(inside);
    }

    // ---- the cycle's beats (rule 30: the beat table in the report and the test) ----

    // The cycle a fight time falls in, and the ms into it (a fight with no hard mode phase change keeps this clock).
    inline std::uint32_t CycleAt(std::uint32_t fightMs)
    {
        return fightMs / Tune::kCycleMs;
    }

    inline std::uint32_t MsInCycle(std::uint32_t fightMs)
    {
        return fightMs % Tune::kCycleMs;
    }

    inline Phase PhaseAt(std::uint32_t msInCycle)
    {
        return msInCycle < Tune::kHuntAtMs ? Phase::Troll : Phase::Hunt;
    }

    // AR9: the Pain casts of a troll window (3, 9, 15, 21, 27 s).
    inline std::vector<std::uint32_t> PainTimes()
    {
        std::vector<std::uint32_t> out;
        for (std::uint32_t t = Tune::kPainFirstMs; t < Tune::kHuntAtMs; t += Tune::kPainEveryMs)
            out.push_back(t);
        return out;
    }

    // AR11 (H): the leaps' warning starts.
    inline std::vector<std::uint32_t> LeapTimes(bool heroic)
    {
        if (!heroic)
            return {};
        return { Tune::kLeapFirstMs, Tune::kLeapSecondMs };
    }

    // ---- geometry ----

    inline float Dist2d(float ax, float ay, float bx, float by)
    {
        return std::sqrt((ax - bx) * (ax - bx) + (ay - by) * (ay - by));
    }

    // Even-odd point in polygon.
    template <std::size_t N>
    bool InPolygon(Spot const (&poly)[N], float x, float y)
    {
        bool inside = false;
        for (std::size_t i = 0, j = N - 1; i < N; j = i++)
        {
            Spot const& a = poly[i];
            Spot const& b = poly[j];
            if ((a.y > y) != (b.y > y) && x < (b.x - a.x) * (y - a.y) / (b.y - a.y) + a.x)
                inside = !inside;
        }
        return inside;
    }

    inline bool InPlaza(float x, float y)
    {
        return InPolygon(kPlaza, x, y);
    }

    inline bool InPlaza(float x, float y, float z)
    {
        return z >= kPlazaZMin && z <= kPlazaZMax && InPlaza(x, y);
    }

    // The distance from (x, y) to the plaza's outline (inside or out).
    inline float PlazaEdgeDistance(float x, float y)
    {
        float best = 1e9f;
        for (std::size_t i = 0; i < kPlazaVertexCount; ++i)
        {
            Spot const& a = kPlaza[i];
            Spot const& b = kPlaza[(i + 1) % kPlazaVertexCount];
            float const dx = b.x - a.x;
            float const dy = b.y - a.y;
            float const len2 = dx * dx + dy * dy;
            float t = len2 > 0.f ? ((x - a.x) * dx + (y - a.y) * dy) / len2 : 0.f;
            t = std::clamp(t, 0.f, 1.f);
            best = std::min(best, Dist2d(x, y, a.x + t * dx, a.y + t * dy));
        }
        return best;
    }

    inline bool InHideRegion(float x, float y)
    {
        return kHideBody.Contains(x, y) || kHideSpur.Contains(x, y);
    }

    inline float PillarDistance(float x, float y)
    {
        float best = 1e9f;
        for (Spot const& p : kPillars)
            best = std::min(best, Dist2d(x, y, p.x, p.y));
        return best;
    }

    inline bool NearPillar(float x, float y)
    {
        return PillarDistance(x, y) < Tune::kPillarClearYd;
    }

    // Every spot she or a clone may hide on: a kHideGridYd grid over the hiding boxes, none near a pillar.
    inline std::vector<Spot> const& HideCandidates()
    {
        static std::vector<Spot> const spots = []
        {
            std::vector<Spot> out;
            auto fill = [&out](Box const& b)
            {
                std::uint32_t const nx = std::uint32_t((b.maxX - b.minX) / Tune::kHideGridYd + 0.01f);
                std::uint32_t const ny = std::uint32_t((b.maxY - b.minY) / Tune::kHideGridYd + 0.01f);
                for (std::uint32_t i = 0; i <= nx; ++i)
                    for (std::uint32_t j = 0; j <= ny; ++j)
                    {
                        float const x = b.minX + float(i) * Tune::kHideGridYd;
                        float const y = b.minY + float(j) * Tune::kHideGridYd;
                        bool dup = false;
                        for (Spot const& s : out)
                            if (std::fabs(s.x - x) < 0.01f && std::fabs(s.y - y) < 0.01f)
                            {
                                dup = true;
                                break;
                            }
                        if (!dup && !NearPillar(x, y))
                            out.push_back({ x, y });
                    }
            };
            fill(kHideBody);
            fill(kHideSpur);
            return out;
        }();
        return spots;
    }

    // The search points (section 7 #8 A): the center of every cell of a grid of about kSearchSpacingYd over each
    // hiding box (so every hiding spot is within half a cell's diagonal of one); a point that falls near a pillar is
    // moved off it to kPillarClearYd from its center (BM-Z2's default: no search point inside a pillar).
    inline std::vector<Spot> SearchPoints()
    {
        std::vector<Spot> out;
        auto fill = [&out](Box const& b)
        {
            float const w = b.maxX - b.minX;
            float const h = b.maxY - b.minY;
            std::uint32_t const nx = std::max<std::uint32_t>(1, std::uint32_t(std::ceil(w / Tune::kSearchSpacingYd)));
            std::uint32_t const ny = std::max<std::uint32_t>(1, std::uint32_t(std::ceil(h / Tune::kSearchSpacingYd)));
            for (std::uint32_t i = 0; i < nx; ++i)
                for (std::uint32_t j = 0; j < ny; ++j)
                    out.push_back({ b.minX + (float(i) + 0.5f) * w / float(nx),
                        b.minY + (float(j) + 0.5f) * h / float(ny) });
        };
        fill(kHideBody);
        fill(kHideSpur);
        for (Spot& s : out)
            for (Spot const& p : kPillars)
            {
                float const d = Dist2d(s.x, s.y, p.x, p.y);
                if (d >= Tune::kPillarClearYd)
                    continue;
                if (d < 0.01f)
                {
                    s.x = p.x - Tune::kPillarClearYd;   // straight south, toward the plaza's middle row
                    continue;
                }
                s.x = p.x + (s.x - p.x) * Tune::kPillarClearYd / d;
                s.y = p.y + (s.y - p.y) * Tune::kPillarClearYd / d;
            }
        return out;
    }

    // AR2: where she (or a clone) hides. Candidates: HideCandidates() at least kHideMinFromMarkYd from every Mark and
    // kHideSpacingYd from every spot already taken this hunt; among them the ones kHideMinFromPlayerYd from every
    // player are preferred. A random pick (`rand(n)` returns [0, n)) that `onFloor(x, y)` accepts, up to `tries`
    // draws from the preferred set, then the whole set; nothing at 25 yd (cannot happen on this plaza, NM 5: at least
    // 1,630 sq yd): the candidate farthest from the nearest Mark. nullopt only when no candidate is on the floor.
    template <class Rand, class OnFloor>
    std::optional<Spot> PickHideSpot(std::vector<Spot> const& marks, std::vector<Spot> const& taken,
        std::vector<Spot> const& players, Rand&& rand, OnFloor&& onFloor, std::uint32_t tries = 24)
    {
        auto minDist = [](Spot const& c, std::vector<Spot> const& set)
        {
            float best = 1e9f;
            for (Spot const& s : set)
                best = std::min(best, Dist2d(c.x, c.y, s.x, s.y));
            return best;
        };
        std::vector<Spot> fit;
        std::vector<Spot> preferred;
        for (Spot const& c : HideCandidates())
        {
            if (minDist(c, marks) < Tune::kHideMinFromMarkYd || minDist(c, taken) < Tune::kHideSpacingYd)
                continue;
            fit.push_back(c);
            if (minDist(c, players) >= Tune::kHideMinFromPlayerYd)
                preferred.push_back(c);
        }
        for (std::vector<Spot> const* set : { &preferred, &fit })
            for (std::uint32_t i = 0; i < tries && !set->empty(); ++i)
            {
                Spot const& c = (*set)[std::size_t(rand(std::uint32_t(set->size())))];
                if (onFloor(c.x, c.y))
                    return c;
            }
        // The fallback: the farthest from the nearest Mark that is on the floor.
        std::optional<Spot> best;
        float bestD = -1.f;
        for (Spot const& c : HideCandidates())
        {
            float const d = minDist(c, marks);
            if (d > bestD && onFloor(c.x, c.y))
            {
                bestD = d;
                best = c;
            }
        }
        return best;
    }

    // A circle on the plane (the strikes' circles).
    inline bool InCircle(Spot const& center, float radius, float x, float y)
    {
        return Dist2d(center.x, center.y, x, y) <= radius + 0.001f;
    }

    // A lane: from `from` toward `toward`, `length` long and `width` wide (the registry's Line: s from the source in
    // [0, length], |t| <= width / 2). A lane with no direction (toward == from) holds nothing.
    struct Lane
    {
        Spot from;
        Spot toward;
        float length = 0.f;
        float width = 0.f;
    };

    inline bool InLane(Lane const& lane, float x, float y)
    {
        float const dx = lane.toward.x - lane.from.x;
        float const dy = lane.toward.y - lane.from.y;
        float const d = std::sqrt(dx * dx + dy * dy);
        if (d < 0.001f)
            return false;
        float const ux = dx / d;
        float const uy = dy / d;
        float const px = x - lane.from.x;
        float const py = y - lane.from.y;
        float const s = px * ux + py * uy;
        float const t = -px * uy + py * ux;
        return s >= -0.001f && s <= lane.length + 0.001f && std::fabs(t) <= lane.width * 0.5f + 0.001f;
    }

    // AR5: her Pounce lane: from her through the Mark and 10 yd past.
    inline Lane PounceLane(Spot const& her, Spot const& mark)
    {
        return { her, mark, Dist2d(her.x, her.y, mark.x, mark.y) + Tune::kPouncePastYd, Tune::kPounceWidthYd };
    }

    // AR10: a clone's lane: from the clone through its Mark to the far wall (a fixed 95 yd).
    inline Lane ShadowPounceLane(Spot const& clone, Spot const& mark)
    {
        return { clone, mark, Tune::kShadowPounceLengthYd, Tune::kShadowPounceWidthYd };
    }

    // The point `length` along a lane.
    inline Spot LanePoint(Lane const& lane, float length)
    {
        float const dx = lane.toward.x - lane.from.x;
        float const dy = lane.toward.y - lane.from.y;
        float const d = std::sqrt(dx * dx + dy * dy);
        if (d < 0.001f)
            return lane.from;
        return { lane.from.x + dx / d * length, lane.from.y + dy / d * length };
    }

    // Rule 19: her landing at the end of a lane (the Pounce): the farthest point along it, up to the lane's end, that
    // stands at least kLandInsetYd inside the plaza's outline and off the pillars; else the Mark's spot.
    inline Spot PounceLanding(Lane const& lane)
    {
        float constexpr kStep = 0.5f;
        for (float s = lane.length; s >= 0.f; s -= kStep)
        {
            Spot const p = LanePoint(lane, s);
            if (InPlaza(p.x, p.y) && !NearPillar(p.x, p.y) && PlazaEdgeDistance(p.x, p.y) >= Tune::kLandInsetYd)
                return p;
        }
        return lane.toward;
    }

    // ---- the gongs ----

    // A gong may be rung (by a player's click or a bot's 3 s in reach) when it has never rung this fight or its 2 min
    // have passed. `lastRingMs` is the fight time of its last ring, nullopt for never.
    inline bool GongReady(std::optional<std::uint32_t> lastRingMs, std::uint32_t nowMs)
    {
        return !lastRingMs || nowMs >= *lastRingMs + Tune::kGongCooldownMs;
    }

    // ---- rule 26: the pack's growth against the bots' measured rate ----

    // The bots' add damage at a raid size (SK LESSONS, LS Z21: about 700 DPS on adds per 3 bot damage dealers at 60;
    // 14 damage dealers at 20).
    inline float BotAddDps(std::uint32_t damageDealers)
    {
        return 700.f * float(damageDealers) / 3.f;
    }

    // The first cycle whose pack outgrows what that rate kills in the troll window (the break-even; 64: never).
    inline std::uint32_t PackBreakEvenCycle(std::uint32_t clamped, bool heroic, std::uint32_t damageDealers)
    {
        float const killable = BotAddDps(damageDealers) * float(Tune::kHuntAtMs) / 1000.f
            / float(Tune::kProwlerHealth);
        for (std::uint32_t c = 0; c < 64; ++c)
            if (float(PackCount(clamped, heroic, c)) > killable)
                return c;
        return 64;
    }
}

#endif
