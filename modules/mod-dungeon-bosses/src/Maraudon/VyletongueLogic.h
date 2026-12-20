/*
 * mod-dungeon-bosses, Maraudon D3: Lord Vyletongue (12236), pure half (no engine headers;
 * tests/mara_lord_vyletongue_test.cpp). Build spec docs/dungeons/maraudon-rework.md (Lord Vyletongue, S:555-719),
 * handoff section 3.5 D3 digest, 3.6, 3.8, 3.9, 3.11 and section 10. The engine half is
 * boss_lord_vyletongue_rework.cpp.
 *
 *   Spells    the WP's ids, inside kSpellsVyletongue (222440-222509), declared in apps/dbc-tools
 *             source/npcs/maraudon/lord_vyletongue.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsVyletongue (1240-1259): 1240-1246 the numbers G1
 *             registers for the same mechanics (G1-TAGS-READY), 1247-1250 this WP's own live-only tags
 *   Tune      every percent and cadence (rule 24)
 *   Rules     the pure rules the host test pins: the timeline, the Choking clock, the Vanish triple, the image cap,
 *             the Barrage soak count, the rule 20 budget
 *
 *   Creatures kCreaturesVyletongue 302046-302053: 302046 Vyle Image, 302047 the smoke cloud's look carrier, 302048
 *             the heroic Smoke Stalker; 302049-302053 spare
 *
 * Frame as MaraudonRework.h: +x north, +y west; the room is ArenaFor(kSlot); every random pick goes through the floor
 * filter (MaraudonShared.h, rule 133).
 */

#ifndef MOD_DUNGEON_BOSSES_MARAUDON_VYLETONGUE_LOGIC_H
#define MOD_DUNGEON_BOSSES_MARAUDON_VYLETONGUE_LOGIC_H

#include "MaraudonRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

namespace Vyletongue
{
    // Every spell of this WP sits in this slice (MaraudonRework.h; ids.yaml reservation `maraudon`).
    inline constexpr MaraudonRework::IdSlice kSpellSlice = MaraudonRework::kSpellsVyletongue;
    inline constexpr MaraudonRework::IdSlice kTagBlock = MaraudonRework::kDrillTagsVyletongue;
    inline constexpr MaraudonRework::IdSlice kCreatureSlice = MaraudonRework::kCreaturesVyletongue;
    inline constexpr std::uint32_t kSlot = MaraudonRework::SLOT_VYLETONGUE;
    inline constexpr std::uint32_t kEntry = MaraudonRework::NPC_VYLETONGUE;
    inline constexpr char kKey[] = "vyletongue";            // the log key and `.dbtest mara vyletongue`

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (lord_vyletongue.py declares the same ids; lib/test_mara_lord_vyletongue.py pins them)
    // ----------------------------------------------------------------------------------------------------------------
    enum VyletongueSpells : std::uint32_t
    {
        SPELL_VY_BARRAGE_BAR    = kSpellSlice.first + 0,    // VY3 the 4 s bar (must land: not kickable, rule 86)
        SPELL_VY_BARRAGE        = kSpellSlice.first + 1,    // VY3 the hit on every visible player (resolve copy)
        SPELL_VY_MULTI_SHOT     = kSpellSlice.first + 2,    // VY5 the hit on every visible player (script amount)
        SPELL_VY_IMAGE_SHOT     = kSpellSlice.first + 3,    // VY4 an image's Shoot (script amount)
        SPELL_VY_CHOKING        = kSpellSlice.first + 4,    // VY1 the stacking debuff (clears 5 s after leaving)
        SPELL_VY_CHOKING_HIT    = kSpellSlice.first + 5,    // VY1 the per-second hit, stacks x pct (Nature, rule 2)
        SPELL_VY_UNSEEN         = kSpellSlice.first + 6,    // VY1 the buff on a player inside a cloud (a look)
        SPELL_VY_POP_STUN       = kSpellSlice.first + 7,    // VY4 the image pop's 2 s stun (registry rider)
        SPELL_VY_AMBUSH         = kSpellSlice.first + 8,    // VY6 heroic Ambush (resolve copy)
        SPELL_VY_BACKSTAB       = kSpellSlice.first + 9,    // VY7 heroic Backstab (resolve copy)
        SPELL_VY_SMOKE_BURST    = kSpellSlice.first + 10,   // VY1 the burst look on a new cloud (SV 804)
        SPELL_VY_SMOKE_CLOUD    = kSpellSlice.first + 11,   // VY1 the cloud's lasting look (State 94170)
        SPELL_VY_VANISH         = kSpellSlice.first + 12,   // VY2 the vanish and step-out look (SV 255)
        SPELL_VY_GLINT          = kSpellSlice.first + 13,   // VY2 the tell: the real one's glint (SV 90854)
    };
    inline constexpr std::uint32_t kSpellsUsed = 14;
    static_assert(SPELL_VY_GLINT == kSpellSlice.first + kSpellsUsed - 1, "kSpellsUsed counts every spell");
    static_assert(SPELL_VY_GLINT <= kSpellSlice.last, "the spells stay inside the slice");

    // Stock spells cast as they are (never redeclared).
    inline constexpr std::uint32_t SPELL_STOCK_SHOOT = 16100;       // his Shoot on the tank out of melee (approved)
    inline constexpr std::uint32_t SPELL_STOCK_DUAL_WIELD = 42459;  // his stock SmartAI row 0 (on reset)
    inline constexpr std::uint32_t SPELL_STOCK_STEALTH = 30831;     // the Smoke Stalker's prowl (MOD_STEALTH, endless)

    // ----------------------------------------------------------------------------------------------------------------
    // Creatures
    // ----------------------------------------------------------------------------------------------------------------
    enum VyletongueCreatures : std::uint32_t
    {
        NPC_VY_IMAGE    = kCreatureSlice.first + 0,     // 302046 npc_vyle_image_rework (rooted, his look)
        NPC_VY_CLOUD    = kCreatureSlice.first + 1,     // 302047 the cloud's look carrier (a kit helper, no script)
        NPC_VY_STALKER  = kCreatureSlice.first + 2,     // 302048 npc_smoke_stalker_rework (heroic hazard)
    };
    static_assert(NPC_VY_STALKER <= kCreatureSlice.last, "the creatures stay inside the slice");

    // R-1-A M1: only the images join his fight (BossAI::JustSummoned zones every summon in while he is engaged). The
    // cloud's look carrier 302047 is a scriptless kit helper (AggressorAI): zoned in, it took threat and walked after a
    // player, the visible cloud leaving its zone behind. The Smoke Stalker 302048 is never fought.
    constexpr bool JoinsHisFight(std::uint32_t entry)
    {
        return entry == NPC_VY_IMAGE;
    }

    // The looks (VISUALS-REPORT picks, handoff D3 digest), named as V's _visuals.py will name them; the DT file wears
    // them (lib/test_mara_lord_vyletongue.py pins the two lists equal). The engine half casts the spells, never these.
    namespace Visuals
    {
        inline constexpr std::uint32_t VY_BOMB = 804;           // Smoke Bomb 7964's poof
        inline constexpr std::uint32_t VY_CLOUD = 94170;        // V's new State (SV 1164 is one-shot: WRONG)
        inline constexpr std::uint32_t VY_GLINT = 90854;        // the shipped purple chest glint
        inline constexpr std::uint32_t VY_VANISH = 255;         // Vanish 1856
        inline constexpr std::uint32_t VY_VOLLEY = 10384;       // Volley 1510
        inline constexpr std::uint32_t VY_SHOT = 567;           // Multi-Shot 21390's missile (16100 has none: WRONG)
        inline constexpr std::uint32_t DISPLAY_VYLETONGUE = 12334;      // the images' CDI (his own)
        inline constexpr std::uint32_t DISPLAY_SMOKE_STALKER = 2021;    // Putridus Shadowstalker 11792's CDI
    }

    // creature_text groups (the SQL rev rev_lord_vyletongue_maraudon.sql; no stock text).
    enum VyletongueTexts : std::uint8_t
    {
        YELL_VY_AGGRO           = 0,
        EMOTE_VY_BARRAGE        = 1,
        EMOTE_VY_VANISH         = 2,
        EMOTE_VY_AMBUSH         = 3,    // heroic, the first Ambush of a pull
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tags (drill row 3; G1-TAGS-READY: 1240-1246 G1's numbers, 1247-1259 the WP's own)
    // ----------------------------------------------------------------------------------------------------------------
    enum VyletongueTags : std::uint32_t
    {
        TAG_VY_SMOKE            = kTagBlock.first + 0,  // 1240 the cloud zones (PuddleSpec tag), gated(2)
        TAG_VY_BARRAGE_SOAK     = kTagBlock.first + 1,  // 1241 the get-in soak per cloud, group
        TAG_VY_POP              = kTagBlock.first + 2,  // 1242 the image pop's 5 yd stun (RegistryHit), gated
        TAG_VY_AMBUSH           = kTagBlock.first + 3,  // 1243 heroic Ambush (RegistryHit), gated
        TAG_VY_BACKSTAB         = kTagBlock.first + 4,  // 1244 heroic Backstab (RegistryHit), gated(2)
        TAG_VY_IMAGE_LEFT       = kTagBlock.first + 5,  // 1245 an image standing at the next Vanish (drill only)
        TAG_VY_PULSE            = kTagBlock.first + 6,  // 1246 Multi-Shot / image Shoot (log tag, live-only)
        TAG_VY_IMAGE_CIRCLE     = kTagBlock.first + 7,  // 1247 bots-only 5 yd circle on a live image (tank, melee)
        TAG_VY_KEEP_OFF         = kTagBlock.first + 8,  // 1248 heroic bots-only keep-off ring per cloud
        TAG_VY_BARRAGE_BAR      = kTagBlock.first + 9,  // 1249 the Barrage bar's BarLatch id
        TAG_VY_BARRAGE          = kTagBlock.first + 10, // 1250 the Barrage hit (RegistryHit)
    };
    static_assert(TAG_VY_BARRAGE <= kTagBlock.last, "the tags stay inside the block");

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        using MaraudonRework::NH;

        inline constexpr std::uint32_t kWarnFloorMs = MaraudonRework::kWarnFloorMs;     // rule 7
        inline constexpr NH<std::uint32_t> kHealth = MaraudonRework::Health::kVyletongue;

        // The fight's tick (the PuddleField's poll and tick: msInside moves in 250 ms steps).
        inline constexpr std::uint32_t kTickMs = 250;

        // VY1 Smoke
        inline constexpr float kCloudRadiusYd = 6.f;
        inline constexpr std::uint32_t kBombCloudMs = 30000;
        inline constexpr NH<std::uint32_t> kImageCloudMs{ 20000, 30000 };
        inline constexpr NH<float> kChokingPct{ 2.f, 5.f };     // per stack, each second inside
        inline constexpr std::uint32_t kChokingClearMs = 5000;  // the debuff's duration, refreshed each second inside
        inline constexpr std::uint32_t kChokingStackCap = 255;  // the client's counter (no design cap)
        inline constexpr std::uint32_t kUnseenAuraMs = 1000;    // the look, refreshed each tick inside

        // VY2 Vanish
        inline constexpr std::uint32_t kVanishFirstMs = 10000;
        // R-C9 A (user 2026-12-19, playtest): every 15 s -> 30 s. At 15 s he spent the fight teleporting and the
        // group had no time on him.
        inline constexpr std::uint32_t kVanishEveryMs = 30000;
        inline constexpr std::uint32_t kVanishHiddenMs = 2000;
        // R-C9 B: 20 -> 12 yd, so three spots fit his alcove (the widest triple there is 20.2 yd, one layout).
        // 12 yd = two cloud radii: the three spots' clouds never overlap.
        inline constexpr float kSpotApartYd = 12.f;             // the three spots, pairwise
        // Eight floor probes this far round a spot: a bomb cloud there keeps 1.5 yd of floor past its edge on every
        // side (CLEAR6 DIAG-NOPATH: at 3 yd and four axis probes a cloud sat 3.0 yd from a diagonal rim and pinned a
        // bot against it for 11 s).
        inline constexpr float kSpotClearanceYd = 7.5f;
        inline constexpr std::uint32_t kSpotCandidates = 40;    // floor cells sampled per Vanish
        inline constexpr std::uint32_t kSpotAttempts = 240;     // random cells tried for them
        inline constexpr std::uint32_t kImagesPerVanish = 2;
        // The box the cells are sampled in. R-C9 B (user 2026-12-19, playtest): his alcove at the cave's north end
        // (navmesh: x 728..752 by y -202..-240, the neck to the main cave at x 716..728), not the whole cave
        // (VyletongueArena x 680.8..752.8 by y -272.8..-158.8). Navmesh estimate: 306 cells keep the 7.5 yd
        // clearance, x 726..745 by y -231..-208. The floor band round his spawn z (-47.69): the cave runs z
        // -57.4..-45.0 (NM 5.3) and the seven slimes' level starts 10.7 yd below him, so 9.8 keeps the whole cave
        // and none of theirs.
        inline constexpr float kSpotMinX = 726.f;
        inline constexpr float kSpotMaxX = 752.8f;
        inline constexpr float kSpotMinY = -244.f;
        inline constexpr float kSpotMaxY = -198.f;
        inline constexpr float kFloorZBandYd = 9.8f;
        inline constexpr float kSpotFlatYd = 1.5f;              // a clearance probe more than this off the cell fails
        // Normal: no new image while 6 stand (the design cap). Heroic is uncapped by design: 20 is the technical
        // ceiling, logged once a pull when it binds (rule 48, RB-121).
        inline constexpr NH<std::uint32_t> kImageCap{ 6, 20 };

        // VY4 Vyle Image
        // R-C7 A (user 2026-12-19, CLEAR5): heroic 6,000 -> 3,000. Two images a 15 s Vanish needed 800 DPS to hold
        // level; CLEAR5's party put ~740 of its ~1,600 DPS into images and the boss barely moved.
        inline constexpr NH<std::uint32_t> kImageHealth{ 1500, 3000 };
        inline constexpr std::uint32_t kImageShotEveryMs = 2000;
        inline constexpr NH<float> kImageShotPct{ 2.f, 4.f };
        inline constexpr float kPopRadiusYd = 5.f;
        inline constexpr std::uint32_t kPopStunMs = 2000;       // the rider's duration (lord_vyletongue.py)
        inline constexpr float kImageCircleYd = 5.f;            // F37: the bots-only circle on a live image
        inline constexpr std::uint32_t kImageCorpseMs = 1000;   // a popped image's body goes after this

        // VY5 Multi-Shot
        inline constexpr std::uint32_t kMultiShotFirstMs = 8000;
        inline constexpr std::uint32_t kMultiShotEveryMs = 8000;
        inline constexpr NH<float> kMultiShotPct{ 8.f, 15.f };

        // VY3 Barrage
        inline constexpr std::uint32_t kBarrageFirstMs = 20000;
        inline constexpr std::uint32_t kBarrageEveryMs = 30000;
        inline constexpr std::uint32_t kBarrageCastMs = 4000;
        // R-C5 A (user 2026-12-19, CLEAR4): heroic 150% -> 90%. The retry chose the near cloud and still lost a bot
        // to every Barrage (a late walk or a stalled claimer): 90% leaves the full-health ones standing.
        inline constexpr NH<float> kBarragePct{ 75.f, 90.f };
        inline constexpr float kBarrageSoakRadiusYd = 5.f;      // inside the 6 yd cloud by a yard
        // BM-MA1's claim window (lead, stay). Heroic lead 1200: in at about resolve - 1.4 s, out at about + 0.25 s,
        // 1.65 s inside plus the 250 ms poll's credit: under Ambush's "more than 2 s" (BM-MA1 report Q1).
        inline constexpr NH<std::uint32_t> kBarrageLeadMs{ 1500, 1200 };
        inline constexpr std::uint32_t kBarrageStayMs = 100;
        inline constexpr std::uint32_t kCloudAliveMarginMs = 250;  // a soak only on a cloud alive past the resolve

        // Shoot (stock 16100)
        inline constexpr std::uint32_t kShootEveryMs = 2000;

        // VY6 Ambush (heroic)
        inline constexpr std::uint32_t kAmbushAfterMs = 2000;   // inside more than this
        inline constexpr float kAmbushPct = 80.f;
        inline constexpr float kAmbushThrowYd = 10.f;
        inline constexpr float kAmbushSpeedXY = 20.f;
        inline constexpr float kAmbushSpeedZ = 8.f;

        // VY7 Backstab (heroic)
        inline constexpr std::uint32_t kBackstabEveryMs = 6000;
        // R-C8 B (user 2026-12-20, CLEAR6): the keep-off ring 21 -> 12 yd, so the Backstab's reach goes 15 -> 6 yd with
        // it (the ring is that reach). CLEAR6: 6-9 rings walled the ranged 62-67 yd off him; 75.6% for 60 s.
        inline constexpr float kBackstabRangeYd = 6.f;          // from the cloud's edge
        inline constexpr float kBackstabPct = 10.f;
        inline constexpr float kStalkerRoamYd = 4.f;
        inline constexpr std::uint32_t kStalkerWeapon = 1897;   // Putridus Shadowstalker 11792's main hand (stock)
        // Bots keep off clouds outside the window (spec Bots): a ring per cloud, the Backstab's reach.
        inline constexpr float kKeepOffYd = kCloudRadiusYd + kBackstabRangeYd;

        static_assert(kBarrageCastMs >= kWarnFloorMs, "rule 7: the Barrage warning is at least the floor");
        static_assert(kBarrageLeadMs.normal < kBarrageCastMs && kBarrageLeadMs.heroic < kBarrageCastMs,
            "the claim window opens inside the bar");
        static_assert(kBarrageLeadMs.heroic + kBarrageStayMs + 2 * kTickMs < kAmbushAfterMs,
            "heroic: a bot's stay inside stays under Ambush's threshold");
        static_assert(kBarrageSoakRadiusYd < kCloudRadiusYd, "the get-in soak sits inside its cloud");
        static_assert(kSpotClearanceYd >= kCloudRadiusYd + 1.5f, "a reappear spot's bomb cloud keeps floor past it");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rules (host-tested)
    // ----------------------------------------------------------------------------------------------------------------

    // The k-th (0-based) Vanish and Barrage of a pull, in ms since the pull. By design they never overlap: a Barrage
    // ends 16 s before the next Vanish (20-24 s, Vanish 40 s).
    constexpr std::uint64_t VanishAt(std::uint32_t k)
    {
        return std::uint64_t(Tune::kVanishFirstMs) + std::uint64_t(k) * Tune::kVanishEveryMs;
    }

    constexpr std::uint64_t BarrageAt(std::uint32_t k)
    {
        return std::uint64_t(Tune::kBarrageFirstMs) + std::uint64_t(k) * Tune::kBarrageEveryMs;
    }

    // A cloud's life by its source.
    constexpr std::uint32_t CloudLifeMs(bool fromBomb, bool heroic)
    {
        return fromBomb ? Tune::kBombCloudMs : Tune::kImageCloudMs(heroic);
    }

    // How many images a Vanish adds with `standing` alive: two, never past the cap (normal 6; heroic the ceiling).
    constexpr std::uint32_t ImagesToAdd(bool heroic, std::uint32_t standing)
    {
        std::uint32_t const cap = Tune::kImageCap(heroic);
        return standing >= cap ? 0 : std::min(Tune::kImagesPerVanish, cap - standing);
    }

    // The heroic ceiling bound this Vanish (fewer than two added on heroic): the log line's test.
    constexpr bool CeilingBinds(bool heroic, std::uint32_t standing)
    {
        return heroic && ImagesToAdd(true, standing) < Tune::kImagesPerVanish;
    }

    // Barrage's get-in: each player shelters in its own nearest cloud (R-C8 A, user 2026-12-20, CLEAR6: with one cloud
    // for the whole party, the melee and tank that follow him between reappear spots walked 35-61 yd and died).
    // "Nearest" is 2D, with a cloud more than kShelterLevelYd above or below the player ranked behind every cloud on
    // its level (the cave has a lower floor). One index into `clouds` per player; none when there is no cloud.
    inline constexpr float kShelterLevelYd = 4.f;
    struct ShelterPoint
    {
        float x = 0.f;
        float y = 0.f;
        float z = 0.f;
    };
    inline std::vector<std::size_t> NearestShelters(std::vector<ShelterPoint> const& players,
        std::vector<ShelterPoint> const& clouds)
    {
        std::vector<std::size_t> pick;
        if (clouds.empty())
            return pick;
        for (ShelterPoint const& p : players)
        {
            std::size_t best = 0;
            float bestKey = 0.f;
            for (std::size_t i = 0; i < clouds.size(); ++i)
            {
                float const d = DungeonKit::Distance(MaraudonRework::Vec2{ p.x, p.y },
                    MaraudonRework::Vec2{ clouds[i].x, clouds[i].y });
                float const key = d + (std::fabs(clouds[i].z - p.z) > kShelterLevelYd ? 10000.f : 0.f);
                if (i == 0 || key < bestKey)
                {
                    best = i;
                    bestKey = key;
                }
            }
            pick.push_back(best);
        }
        return pick;
    }

    // One player's stay inside the smoke union (the PuddleField's msInside: the time inside without a break).
    struct StayClock
    {
        std::uint32_t lastMs = 0;       // msInside at the last tick
        std::uint32_t credited = 0;     // whole seconds already turned into stacks this stay
        bool ambushed = false;          // heroic: this stay's Ambush has fired
    };

    // The stacks to add at this tick: one per whole second inside not yet credited. A msInside below the last one is
    // a new stay (the player left and came back): the clock starts again (the stacks stay on the player for 5 s).
    inline std::uint32_t NewChokeSeconds(StayClock& clock, std::uint32_t msInside)
    {
        if (msInside < clock.lastMs)
            clock = StayClock{};
        clock.lastMs = msInside;
        std::uint32_t const seconds = msInside / 1000;
        if (seconds <= clock.credited)
            return 0;
        std::uint32_t const add = seconds - clock.credited;
        clock.credited = seconds;
        return add;
    }

    // Heroic Ambush: inside more than 2 s, once a stay.
    constexpr bool AmbushDue(StayClock const& clock, std::uint32_t msInside, bool heroic)
    {
        return heroic && !clock.ambushed && msInside > Tune::kAmbushAfterMs;
    }

    // The Choking hit at `stacks` stacks: stacks x the per-stack percent.
    constexpr float ChokingHitPct(std::uint32_t stacks, bool heroic)
    {
        return float(stacks) * Tune::kChokingPct(heroic);
    }

    // The cumulative Choking cost of `seconds` straight inside from no stacks (the spec's check: 3 s = 12%, 5 s = 30%
    // on normal; heroic 2 s = 15%).
    constexpr float ChokingCostPct(std::uint32_t seconds, bool heroic)
    {
        return float(seconds) * float(seconds + 1) / 2.f * Tune::kChokingPct(heroic);
    }

    using Triple = std::array<std::uint32_t, 3>;

    inline float MinPairYd(std::vector<MaraudonRework::Vec2> const& p, Triple const& t)
    {
        float const ab = DungeonKit::Distance(p[t[0]], p[t[1]]);
        float const ac = DungeonKit::Distance(p[t[0]], p[t[2]]);
        float const bc = DungeonKit::Distance(p[t[1]], p[t[2]]);
        return std::min(ab, std::min(ac, bc));
    }

    // Every triple of candidate cells at least `apartYd` apart pairwise (i < j < k). The Vanish picks one of them
    // uniformly (rule 82, WC lesson 27).
    inline std::vector<Triple> ValidTriples(std::vector<MaraudonRework::Vec2> const& p, float apartYd)
    {
        std::vector<Triple> out;
        std::uint32_t const n = std::uint32_t(p.size());
        for (std::uint32_t i = 0; i < n; ++i)
            for (std::uint32_t j = i + 1; j < n; ++j)
            {
                if (DungeonKit::Distance(p[i], p[j]) < apartYd)
                    continue;
                for (std::uint32_t k = j + 1; k < n; ++k)
                    if (DungeonKit::Distance(p[i], p[k]) >= apartYd && DungeonKit::Distance(p[j], p[k]) >= apartYd)
                        out.push_back({ i, j, k });
            }
        return out;
    }

    // No valid triple: the triple whose nearest pair is farthest apart (a logged fallback). Nothing under 3 cells.
    inline std::optional<Triple> WidestTriple(std::vector<MaraudonRework::Vec2> const& p)
    {
        std::optional<Triple> best;
        float bestYd = -1.f;
        std::uint32_t const n = std::uint32_t(p.size());
        for (std::uint32_t i = 0; i < n; ++i)
            for (std::uint32_t j = i + 1; j < n; ++j)
                for (std::uint32_t k = j + 1; k < n; ++k)
                {
                    Triple const t{ i, j, k };
                    float const yd = MinPairYd(p, t);
                    if (yd > bestYd)
                    {
                        bestYd = yd;
                        best = t;
                    }
                }
        return best;
    }

    // Rule 20 (heroic budget): the spec's 3,930 effective group damage per second; 4 Vanishes in 2 min (R-C9 A), two
    // images each at 3,000 (R-C7 A); him 375,000. Total 399,000, about 102 s.
    namespace Budget
    {
        inline constexpr std::uint32_t kHeroicGroupDps = 3930;
        inline constexpr std::uint32_t kHeroicVanishesIn2Min = 4;  // 10, 40, 70, 100 s
        inline constexpr std::uint32_t kHeroicImages = kHeroicVanishesIn2Min * Tune::kImagesPerVanish;
        inline constexpr std::uint32_t kHeroicImageHealth = kHeroicImages * Tune::kImageHealth.heroic;
        inline constexpr std::uint32_t kHeroicTotal = Tune::kHealth.heroic + kHeroicImageHealth;
        inline constexpr std::uint32_t kHeroicSeconds = (kHeroicTotal + kHeroicGroupDps - 1) / kHeroicGroupDps;
        static_assert(kHeroicTotal == 399000, "the heroic budget (R-C7 A, R-C9 A)");
    }
}

#endif
