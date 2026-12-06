/*
 * mod-dungeon-bosses, Zul'Gurub D2: High Priest Venoxis (14507), the pure, host-testable part (no engine headers;
 * tests/zg_venoxis_test.cpp). WP-D2 owns this file: the spell ids of its slice, its creatures, its texts, its registry
 * tags, every number of the fight (rule 12: health per player and every percent as `constexpr` here) and the rules the
 * engine side calls (counts, the Nova's heal by share, the cloud nudge of section 7 #23 B, which clouds a Holy Fire
 * burns, the slip off the Nova's bar, the phase).
 *
 * Build spec: docs/dungeons/zul-gurub-rework.md "## High Priest Venoxis" (VX1-VX14, Build spec, Tuning starting points,
 * Heroic); HANDOFF section 3.7.2, sections 3.5 rules 1-40, 3.6, 3.8 (NM 2: the shelf), 7 #23 B, #28 A, Df-30 and
 * section 10. The hard mode (D2H, Serenity) keeps its own numbers in VenoxisHardModeLogic.h and fights on this boss
 * through VenoxisFight.h.
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_VENOXIS_LOGIC_H
#define MOD_DUNGEON_BOSSES_ZG_VENOXIS_LOGIC_H

#include "DungeonKitArena.h"
#include "ZulGurubRework.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace ZgVenoxis
{
    using ZulGurubRework::IdRange;

    std::uint32_t constexpr kSlot = ZulGurubRework::DATA_VENOXIS;
    std::uint32_t constexpr kEntry = ZulGurubRework::NPC_VENOXIS;
    char constexpr kKey[] = "venoxis";
    // The raid frame is bound in wave 1 (ZulGurubRework.h kSlotWave).
    std::uint32_t constexpr kWave = 1;

    // Every spell of this WP sits in this slice, every new creature in this range (ZulGurubRework.h; ids.yaml
    // reservation `zul_gurub`). D2 uses the bottom of the creature range; D2H takes the top (301415-301419).
    inline constexpr IdRange kSpellSlice = ZulGurubRework::kSpellsVenoxis;
    inline constexpr IdRange kCreatureRange = ZulGurubRework::kCreaturesVenoxis;
    // The hard mode (D2H, Serenity) keeps its own slice and ids in VenoxisHardModeLogic.h.

    // ---- spells (apps/dbc-tools source/npcs/zul_gurub/venoxis.py declares the same ids; its test pins them) ----
    enum Spells : std::uint32_t
    {
        SPELL_VENOM             = kSpellSlice.first + 0,    // VX1 the stacking Poison (2% per 3 s a stack)
        SPELL_VENOM_SPIT        = kSpellSlice.first + 1,    // VX2 20% + 3 Venom (the snake: 1)
        SPELL_HOLY_NOVA_BAR     = kSpellSlice.first + 2,    // VX3 the 3 s bar (not interruptible)
        SPELL_HOLY_NOVA_HIT     = kSpellSlice.first + 3,    // VX3 25% (H 40%) Holy to everyone inside
        SPELL_HOLY_NOVA_HEAL    = kSpellSlice.first + 4,    // VX3 his heal by the share inside (a custom value)
        SPELL_HOLY_FIRE_MARK    = kSpellSlice.first + 5,    // VX5 the glow over the target's head
        SPELL_HOLY_FIRE_HIT     = kSpellSlice.first + 6,    // VX5 the landing: resolve copy, Holy, 50%
        SPELL_POISON_CLOUD_TICK = kSpellSlice.first + 7,    // VX4 the cloud set's tick: resolve copy, Nature, 10%
        SPELL_POISON_CLOUD_LOOK = kSpellSlice.first + 8,    // VX4 the fog on a cloud's stalker (look only)
        SPELL_RENEW             = kSpellSlice.first + 9,    // Renew: 3% over 15 s, Magic (a purge reward)
        SPELL_SNAKE_FORM        = kSpellSlice.first + 10,   // VX6 the transform (stock 23849 without its +75%)
        SPELL_POISON_NOVA       = kSpellSlice.first + 11,   // VX7 the look on him
        SPELL_POISON_NOVA_HIT   = kSpellSlice.first + 12,   // VX7 10% Nature to everyone fighting
        SPELL_CAUSTIC_FIRE      = kSpellSlice.first + 13,   // VX8 8% a second for 8 s; a pool at its end
        SPELL_CONSECRATED_HIT   = kSpellSlice.first + 14,   // VX9 20% Holy a second (heroic)
        SPELL_CONSECRATED_LOOK  = kSpellSlice.first + 15,   // VX9 the 6 yd holy ground on a stalker (look only)
        SPELL_CONSECRATED_LOOK_8 = kSpellSlice.first + 16,  // VX9 the 8 yd rung (ground wider than 7 yd: D2H's pools)
        SPELL_VENOM_SPILL       = kSpellSlice.first + 17,   // VX10 the burst where a player died (heroic, look)
        SPELL_HARD_ENRAGE       = kSpellSlice.first + 18,   // VX14 +300% damage done
        SPELL_VENOM_BITE        = kSpellSlice.first + 19,   // the cobras' and serpents' bite (+1 Venom)
    };
    std::uint32_t constexpr kSpellCount = 20;
    // Stock spells kept as they are (rule 22 copies only what the spec rescales).
    std::uint32_t constexpr kStockThrash = 3391;

    // ---- creatures (venoxis.py; no heroic templates: flat health, the same on both difficulties) ----
    enum Creatures : std::uint32_t
    {
        NPC_COBRA       = kCreatureRange.first + 0,     // 301410 Razzashi Cobra (Df-30: from script, 1 per 5)
        NPC_SERPENT     = kCreatureRange.first + 1,     // 301411 Parasitic Serpent (the snake's packs)
        NPC_GROUND      = kCreatureRange.first + 2,     // 301412 a cloud's or holy ground's stalker (look only)
    };
    std::uint32_t constexpr kCreatureCount = 3;
    // The stock units the rework retires (Df-30; the D2 rev deletes the four spawns, their links and formations).
    std::uint32_t constexpr kStockCobraEntry = 11373;
    inline constexpr std::uint32_t kStockCobraGuids[4] = { 52323, 52324, 52325, 52326 };

    // ---- texts (creature_text 14507; the D2 rev). Stock groups 1 and 2 stay at Probability 0 (rule 35): the new
    // groups reuse their BroadcastTextIds (10026 with sound 8421; 10460). D2H adds its own after kLastText. ----
    enum Texts : std::uint8_t
    {
        TEXT_PULL           = 3,    // "The Light will not save you. It could not save me."
        TEXT_HOLY_NOVA      = 4,    // "%s gathers the Light around him!"
        TEXT_HOLY_FIRE      = 5,    // "%s calls down Holy Fire on $n!"
        TEXT_SNAKE          = 6,    // "Let the coils of hate unfurl!" (stock group 1's line)
        TEXT_DEATH          = 7,    // "Ssserenity...at lassst!" (stock group 2's line; D2H's Molt says it too)
        TEXT_HARD_ENRAGE    = 8,    // "%s is lost to Hethiss!"
    };
    std::uint8_t constexpr kLastText = TEXT_HARD_ENRAGE;

    // ---- registry tags (block 230-249 of mod-boss-mechanics ZulGurubDrillTags.h, kZgFirstVenoxisTag; tag = 230 + the
    // VX number - 1, the JK block's rule; a shared-file request adds them to the BM header and its bar arrays) ----
    std::uint32_t constexpr kFirstTag = 230;
    std::uint32_t constexpr TAG_HOLY_NOVA = 232;        // VX3 the Stack on him (4 or more Venom)
    std::uint32_t constexpr TAG_POISON_CLOUD = 233;     // VX4 the cloud set (and the pools)
    std::uint32_t constexpr TAG_HOLY_FIRE = 234;        // VX5 the carried circle and its landing
    std::uint32_t constexpr TAG_CAUSTIC_FIRE = 237;     // VX8 the RunOut
    std::uint32_t constexpr TAG_CONSECRATED = 238;      // VX9 the holy ground set (heroic)
    std::uint32_t constexpr TAG_HOLY_NOVA_OUT = 246;    // VX3 the Zone on him for the rest
    std::uint32_t constexpr TAG_TANK_SPOT = 247;        // the tank's spot (Park, bots only)
    std::uint32_t constexpr TAG_COBRA_PEN = 248;        // the off tank's pen (Park, bots only)
    std::uint32_t constexpr kLastTag = 249;

    // ---- the room (NAVMESH 2; HANDOFF section 3.8): the shelf, 957 sq yd at z 35.4 to 43.0; below it z 32 to 34 ----
    struct Spot
    {
        float x = 0.f;
        float y = 0.f;
    };

    inline constexpr Spot kBestDisc{ -12029.2f, -1700.2f };    // free disc r 9.4: the tank holds him here [NM]
    float constexpr kShelfRadiusYd = 36.f;                      // a circle on the best disc holding the shelf [NM bbox]
    float constexpr kShelfZMin = 35.f;                          // the shelf; the approach below is z 32 to 34 [NM]
    float constexpr kShelfZMax = 44.f;
    float constexpr kShelfFloorZ = 39.4f;                       // his spawn's z [DB]
    float constexpr kShelfFloorDz = 3.f;                        // a floor height this close to the shelf's is on it
    // BR-VJ ruling 1: the nobody-inside leash also counts his room below the shelf, from the shelf's foot out to the
    // room's entrance (the ridge the route crosses at (-11956, -1632), z 38.9). A polygon over the approach floor (z 30
    // to 34) and the ridge's room side (z 34 to 37) [navmesh flood, BR-VJ report]; the west edge follows the ridge's
    // drop to the basin outside (y -1628) and the wall west of the floor (y -1655). Only that evade uses it: the
    // grips, the hold, the switch and his own leash keep the shelf.
    std::size_t constexpr kRoomPointCount = 7;
    inline constexpr Spot kRoomPolygon[kRoomPointCount] = {
        { -11950.f, -1730.f },  // north-east corner, past the approach floor's north end
        { -11950.f, -1652.f },
        { -11960.f, -1628.f },  // the entrance: the ridge's west drop, just short of the route's crest
        { -11997.f, -1628.f },
        { -11999.f, -1655.f },  // the wall between the floor and the hill to the west
        { -12036.f, -1655.f },
        { -12036.f, -1730.f },  // south-east, under the shelf
    };
    float constexpr kRoomZMin = 29.5f;                          // the approach floor's lowest cells are z 30
    float constexpr kRoomZMax = 38.f;                           // the ridge's top is z 37; the crest outside is 38.9
    // The off tank's pen: stock cobra 52323's spot, on the shelf [DB], 21 yd from the best disc (clear of the Nova).
    inline constexpr ZulGurubRework::Point3 kCobraPen{ -12021.2f, -1719.73f, 39.2625f, 0.85f };
    float constexpr kPenRadiusYd = 5.f;
    float constexpr kTankSpotRadiusYd = 5.f;
    // Where the cobras stand at the pull: the four stock cobra spots [DB], then four more round his spawn for a raid
    // of 30 or 40 (checked on the floor at the summon, else his spawn) [unverified: no navmesh read of the four].
    std::size_t constexpr kCobraSpotCount = 8;
    inline constexpr ZulGurubRework::Point3 kCobraSpots[kCobraSpotCount] = {
        { -12021.2f, -1719.73f, 39.2625f, 0.85f },  // 52323
        { -12029.4f, -1714.54f, 39.2802f, 0.68f },  // 52324
        { -12036.8f, -1704.27f, 39.9802f, 0.45f },  // 52325
        { -12037.7f, -1694.2f, 39.2746f, 0.27f },   // 52326
        { -12021.0f, -1700.0f, 39.4f, 3.7f },
        { -12025.0f, -1690.0f, 39.4f, 4.2f },
        { -12033.0f, -1688.0f, 39.4f, 5.0f },
        { -12017.0f, -1710.0f, 39.4f, 2.9f },
    };

    enum class Phase : std::uint8_t
    {
        Priest,     // 100% to 30%
        Snake,      // 30% to dead
    };

    namespace Tune
    {
        // Health per player (Build spec): 291,000 normal (5.82 million at 20), 300,000 heroic (6.0 million).
        std::uint32_t constexpr kHealthPerPlayer = 291000;
        std::uint32_t constexpr kHeroicHealthPerPlayer = 300000;

        // VX1 Venom: 2% of the reference row every 3 s a stack (the spell's value: 200 hundredths), never fades;
        // poison removal takes off 2 stacks (spell_zg_venoxis_venom).
        float constexpr kVenomTickPct = 2.f;
        std::uint32_t constexpr kVenomTickMs = 3000;
        std::uint32_t constexpr kVenomDispelStacks = 2;
        std::uint32_t constexpr kVenomMaxStacks = 255;          // rule 31: the client's stack counter
        std::uint32_t constexpr kVenomBotStackAt = 4;           // Bots: 4 or more go into the Nova (SPEC "Bots")

        // VX2 Venom Spit: every 10 s on 2 per 5 players, 20% and 3 stacks (the snake, both difficulties: 1).
        std::uint32_t constexpr kSpitFirstMs = 6000;
        std::uint32_t constexpr kSpitEveryMs = 10000;
        std::uint32_t constexpr kSpitPerFive = 2;
        float constexpr kSpitPct = 20.f;
        std::uint32_t constexpr kSpitVenomPriest = 3;
        std::uint32_t constexpr kSpitVenomSnake = 1;            // ruling 52

        // VX3 Holy Nova: a 3 s bar every 30 s to 30%; 12 yd on him; 25% (H 40%); clears Venom; heals him 5% (H 15%)
        // times the share of the raid inside.
        std::uint32_t constexpr kNovaFirstMs = 25000;
        std::uint32_t constexpr kNovaEveryMs = 30000;
        std::uint32_t constexpr kNovaCastMs = 3000;
        float constexpr kNovaRadiusYd = 12.f;
        float constexpr kNovaZToleranceYd = 5.f;
        float constexpr kNovaPct = 25.f;
        float constexpr kHeroicNovaPct = 40.f;
        float constexpr kNovaHealPct = 5.f;
        float constexpr kHeroicNovaHealPct = 15.f;
        // "It also heals cobras inside": each add inside gets this percent of its own maximum health (the full Nova
        // heal; STAGE-D2 designer question 2).
        float constexpr kNovaAddHealPct = 5.f;
        float constexpr kHeroicNovaAddHealPct = 15.f;

        // VX4 Poison Cloud: every 15 s (H 10) to 30%, on a random player's spot nudged up to 6 yd off the clouds
        // already down (section 7 #23 B); a 2 s marker; 6 yd; never fades; 10% and 1 Venom a second inside.
        std::uint32_t constexpr kCloudFirstMs = 10000;
        std::uint32_t constexpr kCloudEveryMs = 15000;
        std::uint32_t constexpr kHeroicCloudEveryMs = 10000;
        std::uint32_t constexpr kCloudMarkerMs = 2000;
        std::uint32_t constexpr kCloudTickMs = 1000;
        float constexpr kCloudRadiusYd = 6.f;
        float constexpr kCloudPct = 10.f;
        std::uint32_t constexpr kCloudVenomPerTick = 1;
        float constexpr kCloudNudgeMaxYd = 6.f;                 // section 7 #23 B
        float constexpr kCloudNudgeStepYd = 1.5f;
        std::uint32_t constexpr kCloudNudgeBearings = 16;

        // VX5 Holy Fire: every 20 s to 30% on a random player; marked 5 s (a carried 8 yd circle), then locked and
        // landing 1.5 s later: 50%; burns every cloud it touches.
        std::uint32_t constexpr kFireFirstMs = 14000;
        std::uint32_t constexpr kFireEveryMs = 20000;
        std::uint32_t constexpr kFireMarkMs = 5000;
        std::uint32_t constexpr kFireLandMs = 1500;
        float constexpr kFireRadiusYd = 8.f;
        float constexpr kFirePct = 50.f;
        // Rule 23 / 30: a hazard-making beat whose window would meet the Nova's bar slips past it by this much.
        std::uint32_t constexpr kNovaMarginMs = 1000;

        // Renew (stock kit, "a purge reward"): 3% of his maximum health over 15 s, 5 ticks, every 30 s to 30%.
        std::uint32_t constexpr kRenewFirstMs = 20000;
        std::uint32_t constexpr kRenewEveryMs = 30000;
        float constexpr kRenewPct = 3.f;
        std::uint32_t constexpr kRenewTicks = 5;

        // Thrash 3391 (stock, kept): first at 8 s, then every 10 to 20 s.
        std::uint32_t constexpr kThrashFirstMs = 8000;
        std::uint32_t constexpr kThrashMinMs = 10000;
        std::uint32_t constexpr kThrashMaxMs = 20000;

        // VX6 the snake at 30% (ruling 42): no threat wipe (ruling 16), no cleanse (ruling 43).
        float constexpr kSnakePct = 30.f;

        // VX7 Poison Nova: every 15 s (H 10) from the change: 10% to everyone fighting and 1 Venom.
        std::uint32_t constexpr kPoisonNovaEveryMs = 15000;
        std::uint32_t constexpr kHeroicPoisonNovaEveryMs = 10000;
        float constexpr kPoisonNovaPct = 10.f;
        std::uint32_t constexpr kPoisonNovaVenom = 1;

        // VX8 Caustic Fire: every 20 s from the change on 1 player (H 1 per 10); 8% a second for 8 s; a pool where
        // they stand at its end.
        std::uint32_t constexpr kCausticFirstMs = 10000;
        std::uint32_t constexpr kCausticEveryMs = 20000;
        std::uint32_t constexpr kCausticMs = 8000;
        float constexpr kCausticTickPct = 8.f;
        std::uint32_t constexpr kHeroicCausticPerK = 10;

        // VX9 Consecrated ground (heroic): where a Holy Fire burned a cloud, 10 s; 20% Holy and 1 Venom off a second.
        std::uint32_t constexpr kConsecratedMs = 10000;
        float constexpr kConsecratedPct = 20.f;
        std::uint32_t constexpr kConsecratedVenomOff = 1;
        float constexpr kConsecratedLook8AtYd = 7.f;            // ground this wide or wider wears the 8 yd rung
        float constexpr kConsecratedLook8Yd = 8.f;              // the 8 yd rung's own radius (SV 90512)

        // VX10 Venom spills (heroic): a dead player leaves a cloud; their stacks jump to everyone within 10 yd.
        float constexpr kSpillRadiusYd = 10.f;

        // Adds: cobras 1 per 5 at the pull, 60,000 flat; serpents 1 per 5 every 30 s as the snake, 15,000 flat. Their
        // bite (+1 Venom) on the stock cobra Poison 24097's clock (its SmartAI row): 8 s, then every 15 s.
        std::uint32_t constexpr kCobraPerK = 5;
        std::uint32_t constexpr kCobraHealth = 60000;
        std::uint32_t constexpr kSerpentPerK = 5;
        std::uint32_t constexpr kSerpentHealth = 15000;
        std::uint32_t constexpr kSerpentFirstMs = 15000;
        std::uint32_t constexpr kSerpentEveryMs = 30000;
        std::uint32_t constexpr kBiteFirstMs = 8000;
        std::uint32_t constexpr kBiteEveryMs = 15000;
        float constexpr kSerpentSpawnYd = 6.f;

        // VX14 the hard enrage at 6:30 (ruling 47; the hard mode moves it to 8:30 through its hook).
        std::uint32_t constexpr kEnrageMs = 390000;
        float constexpr kEnragePct = 300.f;

        // Rule 14: the fight's players are alive, not game masters, within this of him and on his floor.
        float constexpr kFightRangeYd = 50.f;
        float constexpr kFightZToleranceYd = 8.f;
        std::uint32_t constexpr kRetryMs = 1000;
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

    // VX2: 2 per 5 players.
    inline std::uint32_t SpitTargets(std::uint32_t clamped)
    {
        return Tune::kSpitPerFive * PerK(clamped, 5);
    }

    inline std::uint32_t SpitVenom(Phase phase)
    {
        return phase == Phase::Snake ? Tune::kSpitVenomSnake : Tune::kSpitVenomPriest;
    }

    inline std::uint32_t CobraCount(std::uint32_t clamped)
    {
        return PerK(clamped, Tune::kCobraPerK);
    }

    inline std::uint32_t SerpentCount(std::uint32_t clamped)
    {
        return PerK(clamped, Tune::kSerpentPerK);
    }

    inline std::uint32_t CausticTargets(std::uint32_t clamped, bool heroic)
    {
        return heroic ? PerK(clamped, Tune::kHeroicCausticPerK) : 1;
    }

    inline std::uint32_t CloudEveryMs(bool heroic)
    {
        return heroic ? Tune::kHeroicCloudEveryMs : Tune::kCloudEveryMs;
    }

    inline std::uint32_t PoisonNovaEveryMs(bool heroic)
    {
        return heroic ? Tune::kHeroicPoisonNovaEveryMs : Tune::kPoisonNovaEveryMs;
    }

    // VX9 (H, D2H's grown clouds): holy ground wider than the 8 yd rung scales its stalker so the look reaches the
    // edge the damage does (R-PRI-A m4: a 20 yd burned cloud showed an 8 yd disc).
    inline float ConsecratedLookScale(float radius)
    {
        return radius > Tune::kConsecratedLook8Yd ? radius / Tune::kConsecratedLook8Yd : 1.f;
    }

    // The nobody-inside leash's zone (BR-VJ ruling 1): the shelf circle plus the room below it to the entrance.
    inline DungeonKit::Arena LeashRoomArena()
    {
        std::vector<DungeonKit::Vec2> room;
        for (Spot const& p : kRoomPolygon)
            room.push_back(DungeonKit::Vec2{ p.x, p.y });
        DungeonKit::Arena arena(DungeonKit::ArenaRegion::Circle(DungeonKit::Vec2{ kBestDisc.x, kBestDisc.y },
            kShelfRadiusYd, kShelfZMin, kShelfZMax));
        arena.Add(DungeonKit::ArenaRegion::Polygon(std::move(room), kRoomZMin, kRoomZMax));
        return arena;
    }

    inline float NovaPct(bool heroic)
    {
        return heroic ? Tune::kHeroicNovaPct : Tune::kNovaPct;
    }

    inline float NovaAddHealPct(bool heroic)
    {
        return heroic ? Tune::kHeroicNovaAddHealPct : Tune::kNovaAddHealPct;
    }

    // VX3 (and D2H's Blessing): the heal in percent of his maximum health, `maxPct` times the share of the raid
    // inside (inside / held, at most 1): everyone in is maxPct, a quarter of the raid maxPct / 4. The share keeps the
    // heal the same at every raid size. Nobody in, or no held count: 0.
    inline float ShareHealPct(float maxPct, std::uint32_t inside, std::uint32_t held)
    {
        if (!held || !inside || maxPct <= 0.f)
            return 0.f;
        float const share = std::min(1.f, float(inside) / float(held));
        return maxPct * share;
    }

    inline float NovaHealPct(bool heroic, std::uint32_t inside, std::uint32_t held)
    {
        return ShareHealPct(heroic ? Tune::kHeroicNovaHealPct : Tune::kNovaHealPct, inside, held);
    }

    // A percent of `maxHealth` in health points, rounded down (rule 26: percents round down).
    inline std::uint32_t HealPoints(std::uint32_t maxHealth, float pct)
    {
        if (pct <= 0.f)
            return 0;
        double const v = double(maxHealth) * double(pct) / 100.0;
        return v >= 4294967295.0 ? 4294967295u : std::uint32_t(v);
    }

    // VX6: the phase at a health percent (the change is once: Snake never goes back).
    inline Phase PhaseAt(float healthPct, Phase current)
    {
        if (current == Phase::Snake || healthPct <= Tune::kSnakePct)
            return Phase::Snake;
        return Phase::Priest;
    }

    // Renew's tick in health points: kRenewPct of his maximum health over kRenewTicks ticks.
    inline std::uint32_t RenewTick(std::uint32_t maxHealth)
    {
        return HealPoints(maxHealth, Tune::kRenewPct / float(Tune::kRenewTicks));
    }

    // ---- clouds ----

    struct CloudCircle
    {
        float x = 0.f;
        float y = 0.f;
        float radius = Tune::kCloudRadiusYd;
    };

    // Two circles touch when their centers are closer than the radii's sum.
    inline bool Touches(float ax, float ay, float ar, float bx, float by, float br)
    {
        float const dx = ax - bx;
        float const dy = ay - by;
        float const r = ar + br;
        return dx * dx + dy * dy < r * r;
    }

    // The overlap of a new cloud of `radius` at (x, y) with the clouds down: the sum over the clouds it touches of
    // (r1 + r2 - distance). 0: it touches none.
    inline float OverlapDepth(float x, float y, float radius, std::vector<CloudCircle> const& clouds)
    {
        float depth = 0.f;
        for (CloudCircle const& c : clouds)
        {
            float const d = std::sqrt((x - c.x) * (x - c.x) + (y - c.y) * (y - c.y));
            float const r = radius + c.radius;
            if (d < r)
                depth += r - d;
        }
        return depth;
    }

    // Section 7 #23 B: the cloud lands on the player's spot moved up to kCloudNudgeMaxYd off the clouds already down
    // when it can. Candidates: the spot itself, then rings every kCloudNudgeStepYd out to the maximum on
    // kCloudNudgeBearings bearings; `onFloor(x, y)` keeps a candidate on the shelf. The pick: the least overlap, then
    // the nearest to the spot (a clear spot stays where it is); the spot itself when nothing on the floor beats it.
    template <class OnFloor>
    Spot NudgeCloud(Spot spot, float radius, std::vector<CloudCircle> const& clouds, OnFloor&& onFloor)
    {
        float bestDepth = OverlapDepth(spot.x, spot.y, radius, clouds);
        if (bestDepth <= 0.f)
            return spot;
        Spot best = spot;
        float constexpr kTwoPi = 6.28318530718f;
        std::uint32_t const rings = std::uint32_t(Tune::kCloudNudgeMaxYd / Tune::kCloudNudgeStepYd + 0.001f);
        for (std::uint32_t ring = 1; ring <= rings; ++ring)
        {
            float const r = Tune::kCloudNudgeStepYd * float(ring);
            for (std::uint32_t i = 0; i < Tune::kCloudNudgeBearings; ++i)
            {
                float const a = kTwoPi * float(i) / float(Tune::kCloudNudgeBearings);
                Spot const c{ spot.x + r * std::cos(a), spot.y + r * std::sin(a) };
                if (!onFloor(c.x, c.y))
                    continue;
                float const depth = OverlapDepth(c.x, c.y, radius, clouds);
                if (depth < bestDepth - 0.001f)
                {
                    best = c;
                    bestDepth = depth;
                }
            }
            // Rings go outward: the first ring with a clear spot wins (the nearest clear spot).
            if (bestDepth <= 0.f)
                break;
        }
        return best;
    }

    // VX5: the clouds a fire of `fireRadius` landing at (x, y) touches (it burns them away); indices into `clouds`.
    inline std::vector<std::size_t> CloudsTouched(float x, float y, float fireRadius,
        std::vector<CloudCircle> const& clouds)
    {
        std::vector<std::size_t> out;
        for (std::size_t i = 0; i < clouds.size(); ++i)
            if (Touches(x, y, fireRadius, clouds[i].x, clouds[i].y, clouds[i].radius))
                out.push_back(i);
        return out;
    }

    // ---- the beats (rule 30) ----

    // The nominal start of the Nova bar a beat at `at` (fight ms) must keep clear of: the first one whose bar plus its
    // margin ends at or after `at`.
    inline std::uint32_t NextNovaAt(std::uint32_t at)
    {
        std::uint32_t const tail = Tune::kNovaCastMs + Tune::kNovaMarginMs;
        if (at <= Tune::kNovaFirstMs + tail)
            return Tune::kNovaFirstMs;
        std::uint32_t const k = (at - Tune::kNovaFirstMs - tail - 1) / Tune::kNovaEveryMs + 1;
        return Tune::kNovaFirstMs + k * Tune::kNovaEveryMs;
    }

    // Rule 23: a beat starting at `at` whose window [at, at + lengthMs] would meet the Nova's bar [novaAt, novaAt +
    // kNovaCastMs] (widened by kNovaMarginMs each side) slips to just after it. No Nova pending (nullopt): it stays.
    // The beat's own cadence keeps its nominal times (the caller adds `every` to the nominal, not the slipped time).
    inline std::uint32_t SlipOffNova(std::uint32_t at, std::uint32_t lengthMs, std::optional<std::uint32_t> novaAt)
    {
        if (!novaAt)
            return at;
        std::uint32_t const from = *novaAt > Tune::kNovaMarginMs ? *novaAt - Tune::kNovaMarginMs : 0;
        std::uint32_t const to = *novaAt + Tune::kNovaCastMs + Tune::kNovaMarginMs;
        if (at + lengthMs < from || at > to)
            return at;
        return to + 1;
    }

    // The window a Holy Fire holds from its mark: the mark, the lock and the landing.
    inline constexpr std::uint32_t FireWindowMs()
    {
        return Tune::kFireMarkMs + Tune::kFireLandMs;
    }
}

#endif
