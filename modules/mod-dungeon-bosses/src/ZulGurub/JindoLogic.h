/*
 * mod-dungeon-bosses, Zul'Gurub D9: Jin'do the Hexxer (11380), the pure, host-testable part (no engine headers;
 * tests/zg_jindo_test.cpp). WP-D9 owns this file: the spell ids of its slice, its creatures, the Delusions item, its
 * texts, its registry tags, the plateau's geometry (NAVMESH 9), every number of the fight (rule 12: health per player
 * and every percent as `constexpr` here) and the rules the engine side calls (the 60 s program, the counts, the burn,
 * the Brain Wash clock and its pick order, the volunteers, the ward shuffle, where he may step when he vanishes).
 *
 * Build spec: docs/dungeons/zul-gurub-rework.md "## Jin'do the Hexxer" (JD1-JD8, Tuning starting points, Heroic;
 * rulings 120-127; Build spec gap 11: the Delusions passed as an item used on a friend); HANDOFF section 3.7.9,
 * sections 3.5 rules 1-40, 3.6, 3.8 (NM 9: the plateau), section 7 #21 A (the pit's copied landing at z 78, the walk
 * back of 74 yd, the Withered Mistress patrol 493590 removed) and section 10. No hard mode (ruling 4).
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_JINDO_LOGIC_H
#define MOD_DUNGEON_BOSSES_ZG_JINDO_LOGIC_H

#include "DungeonKitRaidLogic.h"
#include "ZulGurubRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace ZgJindo
{
    using ZulGurubRework::IdRange;

    std::uint32_t constexpr kSlot = ZulGurubRework::DATA_JINDO;
    std::uint32_t constexpr kEntry = ZulGurubRework::NPC_JINDO;
    char constexpr kKey[] = "jindo";
    // The raid frame is bound in wave 2 (ZulGurubRework.h kSlotWave, behind kWave2Bound).
    std::uint32_t constexpr kWave = 2;

    // Every spell of this WP sits in this slice, every new creature in this range (ZulGurubRework.h; ids.yaml
    // reservation `zul_gurub`).
    inline constexpr IdRange kSpellSlice = ZulGurubRework::kSpellsJindo;
    inline constexpr IdRange kCreatureRange = ZulGurubRework::kCreaturesJindo;

    // ---- spells (apps/dbc-tools source/npcs/zul_gurub/jindo.py declares the same ids; its test pins them) ----
    enum Spells : std::uint32_t
    {
        SPELL_DELUSIONS         = kSpellSlice.first + 0,    // JD1 the carrier's curse: sees the unseen (detect type 2)
        SPELL_PASS              = kSpellSlice.first + 1,    // JD1 the item's use: the curse to a friend within 30 yd
        SPELL_BURN              = kSpellSlice.first + 2,    // JD1 the carrier's burn, each second (a custom value)
        SPELL_UNSEEN            = kSpellSlice.first + 3,    // the unseen (invisibility type 2: what the curse detects)
        SPELL_SHOWN_LOOK        = kSpellSlice.first + 4,    // shown to everyone (SV 9343, look only)
        SPELL_SHADOW_SHOCK      = kSpellSlice.first + 5,    // JD2 a Shade's shock: 15%
        SPELL_WARD_PLANT_LOOK   = kSpellSlice.first + 6,    // JD3 a ward rises (SV 135, look only)
        SPELL_WARD_HEAL         = kSpellSlice.first + 7,    // JD3 the real ward heals him (a custom value)
        SPELL_WARD_GLOW         = kSpellSlice.first + 8,    // JD3 the real ward's glow on its unseen stalker (SV 4381)
        SPELL_WARD_SWELL        = kSpellSlice.first + 9,    // JD3 a dying false ward swells (scale +50%)
        SPELL_WARD_BURST_HIT    = kSpellSlice.first + 10,   // JD3 the false ward's burst: resolve copy, 30% (H 60%)
        SPELL_WARD_BURST_LOOK   = kSpellSlice.first + 11,   // JD3 the burst (SV 713, look only)
        SPELL_WARD_SHUFFLE_LOOK = kSpellSlice.first + 12,   // JD3 (H) the wards change places (SV 255, look only)
        SPELL_HEX               = kSpellSlice.first + 13,   // JD4 a frog until the Delusions arrive
        SPELL_BANISH_LOOK       = kSpellSlice.first + 14,   // JD5 a volunteer is sent to the pit (SV 681, look only)
        SPELL_BLOOD_RITUAL      = kSpellSlice.first + 15,   // JD5 4% (H 6%) a second to the raid while a troll lives
        SPELL_RITUAL_BEAM       = kSpellSlice.first + 16,   // JD5 the blood chain from the pit to him (SV 7270, look)
        SPELL_VANISH_LOOK       = kSpellSlice.first + 17,   // JD6 the vanish puff (SV 255, look only)
        SPELL_WHAMMY_HIT        = kSpellSlice.first + 18,   // JD7 a whammy: resolve copy, 40% (H 60%)
        SPELL_SHRUNK            = kSpellSlice.first + 19,   // JD7 damage dealt -50% for 10 s
        SPELL_BRAIN_WASH        = kSpellSlice.first + 20,   // JD8 the charm, for the rest of the fight
        SPELL_BRAIN_WASH_LOOK   = kSpellSlice.first + 21,   // JD8 the totem's hold on its victim (SV 177, look only)
        SPELL_TOTEM_LOOK        = kSpellSlice.first + 22,   // JD8 the totem rises (SV 368, look only)
    };
    std::uint32_t constexpr kSpellCount = 23;

    // ---- creatures (jindo.py; no heroic templates: flat health set by script, the same on both difficulties) ----
    enum Creatures : std::uint32_t
    {
        NPC_SHADE       = kCreatureRange.first + 0,     // 301481 Shade of Jin'do (JD2; 15,000 flat, unseen)
        NPC_WARD        = kCreatureRange.first + 1,     // 301482 Powerful Healing Ward (JD3; real AND false)
        NPC_TOTEM       = kCreatureRange.first + 2,     // 301483 Brain Wash Totem (JD8; cannot be attacked)
        NPC_TROLL       = kCreatureRange.first + 3,     // 301484 Sacrificed Troll (JD5; 8,000 flat, one per volunteer)
        NPC_GLOW        = kCreatureRange.first + 4,     // 301485 the real ward's glow (an unseen stalker on it)
        NPC_PIT_STALKER = kCreatureRange.first + 5,     // 301486 the Blood Ritual's chain source at the pit
    };
    std::uint32_t constexpr kCreatureCount = 6;

    // The stock units the rework no longer uses (their stock scripts stay registered for the stock boss): the Shade
    // 14986, the Healing Ward 14987, the Brain Wash Totem 15112, the ten Sacrificed Trolls 14826 in the pit (guids
    // 49078-49087: the D9 rev deletes the spawns; one troll rises per volunteer instead).
    std::uint32_t constexpr kStockTrollFirstGuid = 49078;
    std::uint32_t constexpr kStockTrollLastGuid = 49087;
    // Section 7 #21 A: the Withered Mistress patrol 493590 (guid 49359, leader of 49361, 49362, 49389) stands at its
    // first point (-11573.3, -1292.3) [DB] (the D9 rev).
    std::uint32_t constexpr kMistressGuid = 49359;
    std::uint32_t constexpr kMistressPath = 493590;

    // ---- the Delusions of Jin'do as an item (Build spec gap 11; the Father Flame 70610 / 210391 pattern): a bag item
    // the carrier uses on a friend; its use spell is SPELL_PASS. Hand-picked in the `item` block's 70000-70999 part
    // (70990-70999 for Zul'Gurub; moved off 70630 by SF-2, the gear stage's raid tokens 70630-70644; checked free
    // 2026-12-04: no item_template, item_dbc, items.csv or pending SQL row in any tree). ----
    std::uint32_t constexpr kItemDelusions = 70990;

    // ---- texts (creature_text 11380; the D9 rev). The stock groups 0 ("Grats!", Mandokir's level-up answer) and 1
    // (the pull, BroadcastText 10449, sound 8425) stay as they are (rule 35); the new groups start after them. ----
    enum Texts : std::uint8_t
    {
        TEXT_GRATS          = 0,    // stock: "Grats!" (Mandokir's "Ding!"; D6 asks for it)
        TEXT_PULL           = 2,    // "Welcome to the great show, friends. Step right up to die!" (stock group 1)
        TEXT_PASS           = 3,    // "$n sees through the Delusions of Jin'do." (emote)
        TEXT_SHADES         = 4,    // "The dead be in the audience tonight. Can you see them?"
        TEXT_WARDS          = 5,    // "Five wards, one prize. Choose!"
        TEXT_HEX            = 6,    // "%s hexes $n. Only the Delusions see through it!" (emote)
        TEXT_VOLUNTEERS     = 7,    // "A volunteer from the audience!"
        TEXT_FINALE         = 8,    // "And for my last trick..."
        TEXT_SHOWN          = 9,    // "%s is dragged back into the light!" (emote)
        TEXT_BRAIN_WASH     = 10,   // "The show be running long. Now you work for me!"
        TEXT_DEATH          = 11,   // "The show... be over..."
        TEXT_WARDS_HEROIC   = 12,   // "Nine wards, one prize. Choose!" (heroic: nine wards)
    };
    std::uint8_t constexpr kFirstNewText = TEXT_PULL;
    std::uint8_t constexpr kLastText = TEXT_WARDS_HEROIC;

    // ---- registry tags (block 370-389 of mod-boss-mechanics ZulGurubDrillTags.h, kZgFirstJindoTag; tag = 370 + the
    // JD number - 1, the D5 rule; a shared-file request adds them to the BM header and its bar arrays). ----
    std::uint32_t constexpr kFirstTag = 370;
    std::uint32_t constexpr TAG_SHADE_SPOT = 371;       // JD2 the carrier's Spot within reach of an unseen Shade (bots)
    std::uint32_t constexpr TAG_WARD_BURST = 372;       // JD3 a false ward's burst (Circle, damage)
    std::uint32_t constexpr TAG_RETURN = 374;           // JD5 a volunteer's walk back from the pit (Spot, bots)
    std::uint32_t constexpr TAG_VANISH_SPOT = 375;      // JD6 the carrier's Spot at the vanished Jin'do (bots)
    std::uint32_t constexpr TAG_WHAMMY = 376;           // JD7 a whammy (Circle, damage)
    std::uint32_t constexpr kLastTag = 389;

    // ---- the plateau (NAVMESH 9 and navmesh/r_jindo.out [navmesh estimate]; the frame: +x north, +y west) ----
    struct Spot
    {
        float x = 0.f;
        float y = 0.f;
    };

    inline float Dist2d(Spot a, Spot b)
    {
        return std::hypot(a.x - b.x, a.y - b.y);
    }

    // The plateau's extent: 13,070 sq yd inside x -11632 to -11490 by y -1382 to -1213, z 74 to 86 (NM 9). The arena
    // and every pick use this box with the plateau's height band; a spot also needs the floor there (the engine probe).
    float constexpr kPlateauMinX = -11632.f;
    float constexpr kPlateauMaxX = -11490.f;
    float constexpr kPlateauMinY = -1382.f;
    float constexpr kPlateauMaxY = -1213.f;
    float constexpr kPlateauZMin = 72.f;
    float constexpr kPlateauZMax = 90.f;
    float constexpr kFloorZ = 79.7f;                // his spawn's floor
    float constexpr kFloorBandYd = 4.f;             // a probe this close to the plateau's floor counts as floor

    inline bool InPlateau(float x, float y)
    {
        return x >= kPlateauMinX && x <= kPlateauMaxX && y >= kPlateauMinY && y <= kPlateauMaxY;
    }

    inline bool InPlateau(float x, float y, float z)
    {
        return InPlateau(x, y) && z >= kPlateauZMin && z <= kPlateauZMax;
    }

    // The structure behind (north of) his spawn: a 139 sq yd mesh hole x -11512.5 to -11503, y -1285.5 to -1266.5
    // (NM 9; the spec's "in front of him" is behind him). Nothing lands, rises or is planted within kStructureClearYd.
    float constexpr kStructureMinX = -11512.5f;
    float constexpr kStructureMaxX = -11503.f;
    float constexpr kStructureMinY = -1285.5f;
    float constexpr kStructureMaxY = -1266.5f;
    float constexpr kStructureClearYd = 3.f;

    inline bool NearStructure(float x, float y)
    {
        return x >= kStructureMinX - kStructureClearYd && x <= kStructureMaxX + kStructureClearYd
            && y >= kStructureMinY - kStructureClearYd && y <= kStructureMaxY + kStructureClearYd;
    }

    // The structure as one avoid circle for the kit's floor picker (its half diagonal plus the clearance).
    inline constexpr Spot kStructureCenter{ (kStructureMinX + kStructureMaxX) / 2.f,
        (kStructureMinY + kStructureMaxY) / 2.f };
    float constexpr kStructureAvoidYd = 10.7f + kStructureClearYd;

    // The pit (section 7 #21 A): the trolls stood within 4.1 yd of (-11583.3, -1251.7, z 77.6); the floor is flat
    // within 0.3 yd for 30 yd. The volunteers land on a copy of the stock target (-11582.9, -1251.15) at z 78 (the
    // stock z 90 dropped them 12.1 yd), on a ring so no two land in one spot; the trolls rise on a wider ring.
    inline constexpr ZulGurubRework::Point3 kPitCenter = ZulGurubRework::kJindoPit;
    inline constexpr ZulGurubRework::Point3 kPitLanding{ -11582.9f, -1251.15f, 78.f, 5.04179f };
    float constexpr kPitLandingRingYd = 3.f;
    float constexpr kPitTrollRingYd = 7.f;
    float constexpr kPitRadiusYd = 25.f;            // within this of the pit's center: "in the pit" (rule 14)
    float constexpr kPitWalkBackYd = 74.f;          // NM 9: the walk back to him (section 7 #21 A accepted it)
    float constexpr kTrollLeashYd = 35.f;           // a troll farther than this from the pit goes home

    inline bool InPit(float x, float y)
    {
        return Dist2d({ x, y }, { kPitCenter.x, kPitCenter.y }) <= kPitRadiusYd;
    }

    // `i` of `n` points on a ring round `center` (even bearings from `startRad`).
    inline Spot RingSpot(Spot center, float radius, std::uint32_t i, std::uint32_t n, float startRad = 0.f)
    {
        float const step = n ? 6.2831853f / float(n) : 0.f;
        float const a = startRad + step * float(i);
        return { center.x + radius * std::cos(a), center.y + radius * std::sin(a) };
    }

    // ---- the program (60 s; the spec's "Program") ----
    enum class Beat : std::uint8_t
    {
        Shades,         // 5 s: JD2
        Hex,            // 10, 30, 50 s: JD4
        Wards,          // 20 s: JD3
        Shuffle,        // 25 s (heroic): the wards change places once
        Volunteers,     // 35 s: JD5
        Finale,         // 50 s: JD6 the vanish; JD7's first volley is registered with it
        Volley,         // 52, 54 s: JD7's second and third volleys registered (each lands 2 s later)
    };

    inline char const* BeatName(Beat b)
    {
        switch (b)
        {
            case Beat::Shades: return "shades";
            case Beat::Hex: return "hex";
            case Beat::Wards: return "wards";
            case Beat::Shuffle: return "shuffle";
            case Beat::Volunteers: return "volunteers";
            case Beat::Finale: return "finale";
            case Beat::Volley: return "volley";
        }
        return "?";
    }

    struct ProgramBeat
    {
        std::uint32_t atMs = 0;
        Beat beat = Beat::Shades;
        bool heroicOnly = false;
    };

    namespace Tune
    {
        // Health per player (Build spec): 310,000 normal (6.2 million at 20), 375,000 heroic (7.5 million).
        std::uint32_t constexpr kHealthPerPlayer = 310000;
        std::uint32_t constexpr kHeroicHealthPerPlayer = 375000;

        // The program: Shades at 5, Hex at 10, wards at 20, Hex at 30, volunteers at 35, Hex and the finale at 50; he
        // steps back into view at 60, which starts the next program.
        std::uint32_t constexpr kProgramMs = 60000;
        std::uint32_t constexpr kShadesAtMs = 5000;
        std::uint32_t constexpr kWardsAtMs = 20000;
        std::uint32_t constexpr kShuffleAfterMs = 5000;     // heroic: 5 s after the wards rise
        std::uint32_t constexpr kVolunteersAtMs = 35000;
        std::uint32_t constexpr kFinaleAtMs = 50000;
        std::uint32_t constexpr kVanishMs = 10000;          // back into view at the program's end either way
        std::array<std::uint32_t, 3> constexpr kHexAtMs{ 10000, 30000, 50000 };
        std::uint32_t constexpr kVolleys = 3;
        std::uint32_t constexpr kVolleyGapMs = 2000;
        std::uint32_t constexpr kWhammyWarnMs = 2000;

        // JD1 the Delusions: 1 carrier per 20 at the pull; passed within 30 yd; the burn 3% a second, 1% more for every
        // second held (heroic 2% more), from 3% again with each new carrier. Normal's ceiling 12% a second (the 10th
        // second: 10 s held is the spec's 75%; rule 26, STAGE-D9 question 3); heroic has no ceiling (the spec), only
        // a numeric guard at 100% a tick (a carrier is dead by then: break-even below).
        std::uint32_t constexpr kCarrierPerK = 20;
        float constexpr kPassRangeYd = 30.f;
        std::uint32_t constexpr kBurnStartPct = 3;
        std::uint32_t constexpr kBurnStepPct = 1;
        std::uint32_t constexpr kBurnHeroicStepPct = 2;
        std::uint32_t constexpr kBurnCapPct = 12;
        std::uint32_t constexpr kBurnHeroicGuardPct = 100;
        std::uint32_t constexpr kBurnTickMs = 1000;
        // Bots pass on the burn (HolderWhen BelowPct) or after the spec's "about every 8 sec" (HeldFor).
        float constexpr kBotPassBelowPct = 50.f;
        std::uint32_t constexpr kBotPassAfterMs = 8000;
        std::uint32_t constexpr kPassFlightMs = 500;        // the pass is instant; the bots wait this long to judge it
        std::uint32_t constexpr kRoomNoticeMs = 5000;       // a carrier whose bags are full: "make room" this often

        // The unseen: a Shade, the vanished Jin'do and a heroic pit troll are shown to everyone while a carrier
        // stands within 10 yd; a Shade or troll hides again 3 s after the last carrier left (STAGE-D9 question 4); he
        // stays shown once shown (the finale's end puts him back anyway).
        float constexpr kShownYd = 10.f;
        std::uint32_t constexpr kShownGraceMs = 3000;
        std::uint32_t constexpr kSightPollMs = 250;

        // JD2 the Shades: 1 per 10 (heroic 1 per 5) a program, 15,000 flat, Shadow Shock 15% every 2 s each on a
        // random player of the fight. They last until killed; at most three programs' worth live (rule 26, STAGE-D9
        // question 5). They rise 12 to 30 yd from him, 10 yd apart.
        std::uint32_t constexpr kShadePerK = 10;
        std::uint32_t constexpr kShadeHeroicPerK = 5;
        std::uint32_t constexpr kShadeHealth = 15000;
        float constexpr kShadowShockPct = 15.f;
        std::uint32_t constexpr kShadowShockEveryMs = 2000;
        std::uint32_t constexpr kShadeCapPrograms = 3;
        float constexpr kShadeMinYd = 12.f;
        float constexpr kShadeMaxYd = 30.f;
        float constexpr kShadeApartYd = 10.f;

        // JD3 the shell game: five wards (heroic nine), flat; one real (heals him 1% of his health every 3 s, heroic
        // 2%), the rest false (a 1.5 s swell at death, then a burst: Circle 8 yd, 30%, heroic 60%). 20,000 each.
        // Heroic: 5 s after they rise they change places once. They rise 10 to 20 yd from him, 6 yd apart, and last
        // until killed; at most two shell games' worth live (rule 26, STAGE-D9 question 6).
        std::uint32_t constexpr kWardCount = 5;
        std::uint32_t constexpr kWardHeroicCount = 9;
        std::uint32_t constexpr kWardHealth = 20000;
        std::uint32_t constexpr kWardHealPct = 1;
        std::uint32_t constexpr kWardHeroicHealPct = 2;
        std::uint32_t constexpr kWardHealEveryMs = 3000;
        float constexpr kWardBurstYd = 8.f;
        float constexpr kWardBurstPct = 30.f;
        float constexpr kWardBurstHeroicPct = 60.f;
        std::uint32_t constexpr kWardSwellMs = 1500;
        std::uint32_t constexpr kWardCapGames = 2;
        float constexpr kWardMinYd = 10.f;
        float constexpr kWardMaxYd = 20.f;
        float constexpr kWardApartYd = 6.f;

        // JD4 Hex: his tank at 10, 30 and 50 s (heroic: and 1 player per 10 besides), a frog until the Delusions reach
        // them; the other tank takes him (the bots' taunt swap event).
        std::uint32_t constexpr kHexExtraPerK = 10;

        // JD5 volunteers: 1 per 5, tanks never (heroic: every carrier always, inside the count); one Sacrificed Troll
        // each, 8,000 flat; the Blood Ritual 4% a second (heroic 6%) to the whole raid while any troll lives. A
        // volunteer counts as back within 40 yd of him, or 30 s after the last troll died (rule 14).
        std::uint32_t constexpr kVolunteerPerK = 5;
        std::uint32_t constexpr kTrollHealth = 8000;
        float constexpr kRitualPct = 4.f;
        float constexpr kRitualHeroicPct = 6.f;
        std::uint32_t constexpr kRitualTickMs = 1000;
        float constexpr kBackYd = 40.f;
        std::uint32_t constexpr kBackAfterMs = 30000;
        std::uint32_t constexpr kReturnSpotWarnMs = 12000;  // the bots' walk back (74 yd at 7 yd/s is 10.6 s)
        float constexpr kReturnSpotYd = 12.f;               // ...to a spot this far from him, toward the pit

        // JD6 the vanishing act: 12 to 30 yd from where he stood, 10 yd from every carrier where the floor allows; no
        // damage reaches him unshown (RB-4: the spec's "cannot be hit for 10 sec").
        float constexpr kVanishMinYd = 12.f;
        float constexpr kVanishMaxYd = 30.f;
        float constexpr kVanishFromCarrierYd = 10.f;

        // JD7 the Bag of Whammies: three volleys 2 s apart from 50 s, each 1 per 3 players (heroic 1 per 2) on random
        // players' spots, 2 s warning, Circle 6 yd, 40% (heroic 60%), Shrunk (damage dealt -50% for 10 s).
        std::uint32_t constexpr kWhammyPerK = 3;
        std::uint32_t constexpr kWhammyHeroicPerK = 2;
        float constexpr kWhammyYd = 6.f;
        float constexpr kWhammyPct = 40.f;
        float constexpr kWhammyHeroicPct = 60.f;
        std::uint32_t constexpr kShrunkMs = 10000;
        std::uint32_t constexpr kShrunkPct = 50;

        // JD8 the Brain Wash Totem (rulings 122, 125, 127): from 5:00 every 20 s (heroic 15 s), each charming 1 per 10
        // (heroic 1 per 5) plus one more than the last (flat growth: ruling 125's enrage; a totem never charms more
        // than the players left). Tanks and carriers are taken last. Nothing ends the charm but the fight's end; when
        // every living player of the fight is charmed, the charmed die (the Arugal precedent, SFK section 7 #22).
        std::uint32_t constexpr kBrainWashFromMs = 300000;
        std::uint32_t constexpr kBrainWashEveryMs = 20000;
        std::uint32_t constexpr kBrainWashHeroicEveryMs = 15000;
        std::uint32_t constexpr kBrainWashPerK = 10;
        std::uint32_t constexpr kBrainWashHeroicPerK = 5;
        float constexpr kTotemMinYd = 3.f;
        float constexpr kTotemMaxYd = 6.f;
    }

    // The program's beats in order (Hex before the finale at 50: his tank turns frog as he vanishes).
    inline constexpr std::array<ProgramBeat, 10> kProgram{ {
        { Tune::kShadesAtMs, Beat::Shades, false },
        { Tune::kHexAtMs[0], Beat::Hex, false },
        { Tune::kWardsAtMs, Beat::Wards, false },
        { Tune::kWardsAtMs + Tune::kShuffleAfterMs, Beat::Shuffle, true },
        { Tune::kHexAtMs[1], Beat::Hex, false },
        { Tune::kVolunteersAtMs, Beat::Volunteers, false },
        { Tune::kHexAtMs[2], Beat::Hex, false },
        { Tune::kFinaleAtMs, Beat::Finale, false },
        { Tune::kFinaleAtMs + Tune::kVolleyGapMs, Beat::Volley, false },
        { Tune::kFinaleAtMs + 2 * Tune::kVolleyGapMs, Beat::Volley, false },
    } };

    // The program in force at fight ms `fightMs`: its number (from 0) and the ms into it.
    struct ProgramClock
    {
        std::uint32_t program = 0;
        std::uint32_t ms = 0;
    };

    inline ProgramClock ClockAt(std::uint32_t fightMs)
    {
        return { fightMs / Tune::kProgramMs, fightMs % Tune::kProgramMs };
    }

    // The beats of a program that fall in (fromMs, toMs] of it (ms into the program), heroic-only ones only on heroic.
    // The engine walks the table with an index instead; this is the same rule for the tests (rule 30).
    inline std::vector<Beat> BeatsIn(std::uint32_t fromMs, std::uint32_t toMs, bool heroic)
    {
        std::vector<Beat> out;
        for (ProgramBeat const& b : kProgram)
            if (b.atMs > fromMs && b.atMs <= toMs && (heroic || !b.heroicOnly))
                out.push_back(b.beat);
        return out;
    }

    // ---- counts (the frame's held count, clamped 10..40; DungeonKitRaidCount.h Targets: round half up, min 1) ----
    inline std::uint32_t PerK(std::uint32_t clamped, std::uint32_t k)
    {
        return DungeonKit::RaidCount::Targets(clamped, k);
    }

    inline std::uint32_t CarrierCount(std::uint32_t clamped)
    {
        return PerK(clamped, Tune::kCarrierPerK);
    }

    inline std::uint32_t ShadeCount(std::uint32_t clamped, bool heroic)
    {
        return PerK(clamped, heroic ? Tune::kShadeHeroicPerK : Tune::kShadePerK);
    }

    inline std::uint32_t ShadeCap(std::uint32_t clamped, bool heroic)
    {
        return Tune::kShadeCapPrograms * ShadeCount(clamped, heroic);
    }

    // How many Shades rise now with `live` already standing (the cap holds the rest back).
    inline std::uint32_t ShadesToRaise(std::uint32_t clamped, bool heroic, std::uint32_t live)
    {
        std::uint32_t const cap = ShadeCap(clamped, heroic);
        return live >= cap ? 0 : std::min(ShadeCount(clamped, heroic), cap - live);
    }

    inline std::uint32_t WardCount(bool heroic)
    {
        return heroic ? Tune::kWardHeroicCount : Tune::kWardCount;
    }

    // How many of the oldest live wards go before a new shell game, so at most two games' worth stand.
    inline std::uint32_t WardsToRetire(bool heroic, std::uint32_t live)
    {
        std::uint32_t const cap = Tune::kWardCapGames * WardCount(heroic);
        std::uint32_t const after = live + WardCount(heroic);
        return after > cap ? std::min(live, after - cap) : 0;
    }

    inline std::uint32_t HexExtraCount(std::uint32_t clamped, bool heroic)
    {
        return heroic ? PerK(clamped, Tune::kHexExtraPerK) : 0;
    }

    inline std::uint32_t VolunteerCount(std::uint32_t clamped)
    {
        return PerK(clamped, Tune::kVolunteerPerK);
    }

    inline std::uint32_t WhammyCount(std::uint32_t clamped, bool heroic)
    {
        return PerK(clamped, heroic ? Tune::kWhammyHeroicPerK : Tune::kWhammyPerK);
    }

    inline float WhammyPct(bool heroic)
    {
        return heroic ? Tune::kWhammyHeroicPct : Tune::kWhammyPct;
    }

    inline float WardBurstPct(bool heroic)
    {
        return heroic ? Tune::kWardBurstHeroicPct : Tune::kWardBurstPct;
    }

    inline std::uint32_t WardHealPct(bool heroic)
    {
        return heroic ? Tune::kWardHeroicHealPct : Tune::kWardHealPct;
    }

    inline float RitualPct(bool heroic)
    {
        return heroic ? Tune::kRitualHeroicPct : Tune::kRitualPct;
    }

    // JD1: the burn's percent on the `tick`-th second held (1 = the first), of the reference row.
    inline std::uint32_t BurnPct(bool heroic, std::uint32_t tick)
    {
        if (!tick)
            return 0;
        std::uint64_t const step = heroic ? Tune::kBurnHeroicStepPct : Tune::kBurnStepPct;
        std::uint64_t const pct = Tune::kBurnStartPct + step * (tick - 1);
        std::uint64_t const cap = heroic ? Tune::kBurnHeroicGuardPct : Tune::kBurnCapPct;
        return std::uint32_t(std::min(pct, cap));
    }

    // The burn held for `seconds` in all (the sum of the ticks), percent of the reference row.
    inline std::uint32_t BurnTotalPct(bool heroic, std::uint32_t seconds)
    {
        std::uint32_t total = 0;
        for (std::uint32_t t = 1; t <= seconds; ++t)
            total += BurnPct(heroic, t);
        return total;
    }

    // ---- JD8 the Brain Wash clock ----
    inline std::uint32_t BrainWashEveryMs(bool heroic)
    {
        return heroic ? Tune::kBrainWashHeroicEveryMs : Tune::kBrainWashEveryMs;
    }

    // Fight ms of totem `index` (0: the first, at 5:00).
    inline std::uint32_t BrainWashAt(std::uint32_t index, bool heroic)
    {
        return Tune::kBrainWashFromMs + index * BrainWashEveryMs(heroic);
    }

    // How many totem `index` charms: 1 per 10 (heroic 1 per 5) plus one more than the last.
    inline std::uint32_t BrainWashCount(std::uint32_t clamped, bool heroic, std::uint32_t index)
    {
        return PerK(clamped, heroic ? Tune::kBrainWashHeroicPerK : Tune::kBrainWashPerK) + index;
    }

    // Charmed by totem `index` and every totem before it (the spec's "2, then 5, 9 and 14" at 20), capped at `players`.
    inline std::uint32_t BrainWashTotal(std::uint32_t clamped, bool heroic, std::uint32_t index, std::uint32_t players)
    {
        std::uint32_t total = 0;
        for (std::uint32_t i = 0; i <= index; ++i)
            total += BrainWashCount(clamped, heroic, i);
        return std::min(total, players);
    }

    // The first totem index whose running total reaches `players` (everyone charmed).
    inline std::uint32_t BrainWashAllAt(std::uint32_t clamped, bool heroic, std::uint32_t players)
    {
        std::uint32_t i = 0;
        while (BrainWashTotal(clamped, heroic, i, players) < players && i < 64)
            ++i;
        return i;
    }

    // ---- picks (rule 14: the engine hands in the players of the fight, never one in the pit or charmed) ----
    struct Candidate
    {
        std::uint64_t key = 0;
        bool tank = false;
        bool carrier = false;
        bool frog = false;
        bool room = true;       // JD1: the item fits in their bags (or they hold it): a carrier who can pass
    };

    // JD8: tanks and carriers last. 0: taken first, 1: taken last.
    inline std::uint32_t BrainWashRank(Candidate const& c)
    {
        return (c.tank || c.carrier) ? 1 : 0;
    }

    // JD8: `n` of `shuffled` (already in random order) by rank, stable within a rank.
    inline std::vector<std::uint64_t> PickBrainWash(std::vector<Candidate> shuffled, std::uint32_t n)
    {
        std::stable_sort(shuffled.begin(), shuffled.end(), [](Candidate const& a, Candidate const& b)
        {
            return BrainWashRank(a) < BrainWashRank(b);
        });
        std::vector<std::uint64_t> out;
        for (Candidate const& c : shuffled)
            if (out.size() < n)
                out.push_back(c.key);
        return out;
    }

    // JD5: `n` volunteers of `shuffled`, tanks never; heroic: every carrier first (the count may grow to hold them).
    inline std::vector<std::uint64_t> PickVolunteers(std::vector<Candidate> const& shuffled, std::uint32_t n,
        bool heroic)
    {
        std::vector<std::uint64_t> out;
        if (heroic)
            for (Candidate const& c : shuffled)
                if (c.carrier && !c.tank)
                    out.push_back(c.key);
        for (Candidate const& c : shuffled)
        {
            if (out.size() >= n)
                break;
            if (c.tank || (heroic && c.carrier))
                continue;
            out.push_back(c.key);
        }
        return out;
    }

    // JD4 (heroic): `n` frogs besides the tank: never a tank, a carrier or a frog already.
    inline std::vector<std::uint64_t> PickHexExtra(std::vector<Candidate> const& shuffled, std::uint32_t n)
    {
        std::vector<std::uint64_t> out;
        for (Candidate const& c : shuffled)
        {
            if (out.size() >= n)
                break;
            if (c.tank || c.carrier || c.frog)
                continue;
            out.push_back(c.key);
        }
        return out;
    }

    // JD1: the pull's carriers: `n` of `shuffled`, those with room for the item first (a carrier without it can
    // never pass: R-W2-B M2), then non-tanks first.
    inline std::vector<std::uint64_t> PickCarriers(std::vector<Candidate> shuffled, std::uint32_t n)
    {
        std::stable_sort(shuffled.begin(), shuffled.end(), [](Candidate const& a, Candidate const& b)
        {
            if (a.room != b.room)
                return a.room;
            return int(a.tank) < int(b.tank);
        });
        std::vector<std::uint64_t> out;
        for (Candidate const& c : shuffled)
            if (out.size() < n)
                out.push_back(c.key);
        return out;
    }

    // JD1: the passes that landed, moved on the boss's next update and never inside the pass spell itself: the spell
    // reads its cast item after the hit (Spell::handle_immediate -> TakeCastItem), so destroying the thrower's item in
    // the hit handler frees it under the spell (R-W2-B B1). One pass per thrower and per catcher a batch; a pass
    // naming a player already in a queued pass, or the thrower itself, is refused (the later one; logged).
    class PassQueue
    {
    public:
        struct Pass
        {
            std::uint64_t thrower = 0;
            std::uint64_t catcher = 0;
        };

        bool Push(std::uint64_t thrower, std::uint64_t catcher)
        {
            if (!thrower || !catcher || thrower == catcher)
                return false;
            for (Pass const& p : _passes)
                if (p.thrower == thrower || p.catcher == catcher || p.thrower == catcher || p.catcher == thrower)
                    return false;
            _passes.push_back(Pass{ thrower, catcher });
            return true;
        }

        // The queued passes in landing order; the queue is empty after.
        std::vector<Pass> Take()
        {
            std::vector<Pass> out;
            out.swap(_passes);
            return out;
        }

        bool Empty() const { return _passes.empty(); }
        std::size_t Size() const { return _passes.size(); }
        void Clear() { _passes.clear(); }

    private:
        std::vector<Pass> _passes;
    };

    // JD4: the taunt swap event off his victim when it is a frog (the Hex that frogged it, a later Hex that finds it
    // still a frog, the finale's end returning him to it: R-W2-B M1). Never while he is vanished (no victim to swap).
    inline bool SwapOffFrog(bool hasVictim, bool victimFrog, bool vanished)
    {
        return hasVictim && victimFrog && !vanished;
    }

    // JD1: the pull's carriers again when the fight has none left (pulled from off the plateau, or a jump that found
    // nobody: R-W2-B m2): only while nobody carries, no pass is in flight and someone stands on the plateau.
    inline bool RecurseDue(std::size_t carriers, bool passQueued, std::size_t pickable)
    {
        return carriers == 0 && !passQueued && pickable > 0;
    }

    // JD3 (heroic): where each ward goes in the shuffle: a permutation of 0..n-1 from `rand01` (one draw in [0, 1) per
    // position, Fisher-Yates from the top) that never leaves the real ward (`real`) where it stood. n < 2: no move.
    template <class Rand01>
    std::vector<std::uint32_t> ShuffleWards(std::uint32_t n, std::uint32_t real, Rand01&& rand01)
    {
        std::vector<std::uint32_t> to(n);
        for (std::uint32_t i = 0; i < n; ++i)
            to[i] = i;
        if (n < 2)
            return to;
        for (std::uint32_t i = n - 1; i > 0; --i)
        {
            std::uint32_t const j = std::min<std::uint32_t>(i, std::uint32_t(rand01() * float(i + 1)));
            std::swap(to[i], to[j]);
        }
        if (real < n && to[real] == real)
            std::swap(to[real], to[(real + 1) % n]);
        return to;
    }

    // JD6: a vanish spot is on the plateau, clear of the structure and 12-30 yd from where he stood.
    inline bool VanishSpotOk(Spot from, Spot to)
    {
        float const d = Dist2d(from, to);
        return InPlateau(to.x, to.y) && !NearStructure(to.x, to.y) && d >= Tune::kVanishMinYd - 0.01f
            && d <= Tune::kVanishMaxYd + 0.01f;
    }

    // Rule 30: the beats of the program a Brain Wash totem meets, at or within `windowMs` after its plant.
    inline std::vector<Beat> BrainWashMeets(std::uint32_t index, bool heroic, std::uint32_t windowMs)
    {
        ProgramClock const c = ClockAt(BrainWashAt(index, heroic));
        std::vector<Beat> out;
        for (ProgramBeat const& b : kProgram)
            if ((heroic || !b.heroicOnly) && b.atMs >= c.ms && b.atMs <= c.ms + windowMs)
                out.push_back(b.beat);
        return out;
    }
}

#endif
