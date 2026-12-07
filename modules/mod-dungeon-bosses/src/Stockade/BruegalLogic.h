/*
 * mod-dungeon-bosses, Stormwind Stockade D2: Bruegal Ironknuckle (1720), the rare (up in 3 runs in 10: the instance's
 * saved roll), "Cuffed Together". The pure, host-testable half (no engine headers; tests/stockade_bruegal_test.cpp).
 * Build spec: docs/dungeons/stormwind-stockade-rework.md "Bruegal Ironknuckle (rare)" (BR1-BR5, SP 512-711); handoff
 * section 3.5 D2 digest, 3.6 (26,800 normal at x2.0, 350,000 heroic), 3.8 (his cell), 3.9 drill rows 2 and 3, 3.10
 * (VR), section 7 #18 A (his spawn on the cell's open floor) and section 10.
 *
 *   Spells     the WP's ids, inside kSpellsBruegal (216640-216689), declared in apps/dbc-tools
 *              source/npcs/stormwind_stockade/bruegal_ironknuckle.py
 *   Tune       every percent and cadence (rule 24), the 1.5 s warning floor asserted
 *   Chain      BR1: the cuffed players in link order (normal: a pair for 12 s; heroic: a line that grows by one player
 *              each cuffing and never comes off), each link's arm time (the 3 s to close), the stretch test, the
 *              shrink (heroic, from the cuffing that finds nobody left to add: 1 yd a cuffing, technical floor 1 yd)
 *   Snap       BR1: the drag to the gang's middle (the pair's midpoint on normal), clamped to the cell's floor (rule
 *              44: NAVMESH puts 7% of raw midpoints in the partition, a wall or a door jamb), and its fallbacks
 *   Haymaker   BR2: the pick pool (a chained player while any are chained), the heroic pair on two chained players
 *   Shank      BR4: at 50% on normal, from the pull on heroic
 *   Spawn      section 7 #18 A: the open floor of the cell, out of the 90 sq yd pocket (D2's rev moves guid 79090)
 *
 * Frame as StockadeRework.h: +x north, +y west; DB points exact, the floor boxes [navmesh estimate] (NAVMESH-REPORT
 * section 2) with 0.5 yd of margin.
 */

#ifndef MOD_DUNGEON_BOSSES_STOCKADE_BRUEGAL_LOGIC_H
#define MOD_DUNGEON_BOSSES_STOCKADE_BRUEGAL_LOGIC_H

#include "DungeonKitMath.h"
#include "StockadeRework.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace StockadeBruegal
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;
    using StockadeRework::kSpellsBruegal;

    // Every spell of this WP sits in this slice (StockadeRework.h; ids.yaml reservation `stormwind_stockade`).
    inline constexpr StockadeRework::IdSlice kSpellSlice = kSpellsBruegal;

    enum BruegalSpells : std::uint32_t
    {
        SPELL_SLAP_ON_THE_CUFFS = kSpellSlice.first + 0,    // 216640 BR1 the 1.5 s bar (Shackle's cast kit)
        SPELL_CUFFED            = kSpellSlice.first + 1,    // 216641 BR1 the marker on every cuffed player
        SPELL_CUFF_CHAIN        = kSpellSlice.first + 2,    // 216642 BR1 the chain beam: the boss casts it on link
                                                            // end B with link end A as the original caster
        SPELL_SNAPPED_TAUT      = kSpellSlice.first + 3,    // 216643 BR1 the snap's hit (resolve copy, Physical)
        SPELL_SNAP_DRAG         = kSpellSlice.first + 4,    // 216644 BR1 the drag look (Death Grip's)
        SPELL_HAYMAKER_CAST     = kSpellSlice.first + 5,    // 216645 BR2 the 2 s wind-up bar
        SPELL_HAYMAKER          = kSpellSlice.first + 6,    // 216646 BR2 the circle's hit (resolve copy, Physical)
        SPELL_HAYMAKER_LUNGE    = kSpellSlice.first + 7,    // 216647 BR2 the lunge look on him (Charge's)
        SPELL_RATTLE_THE_CHAIN  = kSpellSlice.first + 8,    // 216648 BR3 heroic: the jolt (resolve copy, Physical)
        SPELL_PRISON_SHANK_DRAW = kSpellSlice.first + 9,    // 216649 BR4 the draw look on him (Shank's)
        SPELL_PRISON_SHANK      = kSpellSlice.first + 10,   // 216650 BR4 the bleed on his melee target
        // 216651-216689 spare
    };
    static_assert(SPELL_PRISON_SHANK <= kSpellSlice.last, "Bruegal's spells must stay in his slice");
    inline constexpr std::uint32_t kSpellCount = 11;

    // creature_text 1720 (no stock lines; all new: data/sql/updates/pending_db_world/
    // rev_bruegal_ironknuckle_stormwind_stockade.sql, SP 696-704).
    enum BruegalTexts : std::uint8_t
    {
        SAY_AGGRO       = 0,    // yell "Ye picked the wrong cell!"
        EMOTE_CUFFS     = 1,    // emote "%s snaps his jimmied cuffs onto two of you!" (BR1)
        EMOTE_HAYMAKER  = 2,    // emote "%s winds up a Haymaker at $n!" (BR2)
        EMOTE_SHANK     = 3,    // emote "%s pulls a shank from his boot!" (BR4)
        SAY_SHANK       = 4,    // yell "Fists are for sport. This is for killin'." (BR4)
        SAY_FULL_CHAIN  = 5,    // yell "All five on one chain. Now march!" (BR1 heroic, the fifth player)
        SAY_KILL        = 6,    // yell "Stay down." (a player dies)
    };
    inline constexpr std::uint32_t kTextCount = 7;
    inline constexpr std::uint32_t kKillYellGapMs = 5000;   // one "Stay down." per 5 s

    // Registry tags. The drilled shapes reuse G1's numbers (mod-boss-mechanics src/MechanicDrill.h kStkTag*, owner
    // WP-G1, rule 37: one sweep key for the drill and the fight); the script hits take their own.
    enum BruegalTags : std::uint32_t
    {
        TAG_CUFFED          = 454,  // kStkTagCuffed: a normal pair's carried 8 yd Stack
        TAG_HAYMAKER        = 455,  // kStkTagHaymaker: the normal 5 yd circle
        TAG_CHAIN           = 456,  // kStkTagChain: a heroic link longer than 4 yd
        TAG_CHAIN_SHORT     = 457,  // kStkTagChainShort: a heroic link at 4 yd or less (reported in the drill)
        TAG_HAYMAKER_PAIR   = 458,  // kStkTagHaymakerPair: a heroic circle while the links are longer than 4 yd
        TAG_HAYMAKER_SHORT  = 459,  // kStkTagHaymakerShort: a heroic circle at 4 yd links or less
        TAG_SNAP            = 11,   // BR1 the snap's hit (RegistryHit; not drilled)
        TAG_RATTLE          = 13,   // BR3 the heroic jolt (RegistryHit; not drilled)
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune (SP Build spec BR1-BR5; percents of the reference row, the tank row on the tank)
    // ----------------------------------------------------------------------------------------------------------------

    namespace Tune
    {
        // BR1 Cuffed Together
        inline constexpr std::uint32_t kCuffCastMs = 1500;          // Slap on the Cuffs
        inline constexpr std::uint32_t kCuffGraceMs = 3000;         // a new link's time to close
        inline constexpr std::uint32_t kCuffMs = 12000;             // normal: the cuffs' life from the landing
        inline constexpr std::uint32_t kCuffFirstMs = 5000;
        inline constexpr NH<std::uint32_t> kCuffEveryMs{ 20000, 12000 };
        inline constexpr float kLinkYd = 8.f;
        inline constexpr float kLinkShrinkYd = 1.f;                 // heroic: per cuffing once nobody is left to add
        inline constexpr float kLinkFloorYd = 1.f;                  // technical ceiling (rule 48), logged when reached
        inline constexpr float kShortLinkYd = 4.f;                  // the drill's "reported" stage (tags 457, 459)
        inline constexpr NH<float> kSnapPct{ 30.f, 40.f };          // plus Weakened, every difficulty
        inline constexpr std::uint32_t kResnapMs = 3000;            // the chain can snap again 3 s after a snap
        inline constexpr std::uint32_t kSnapCheckMs = 250;          // the stretch test's cadence
        inline constexpr std::uint32_t kReassertMs = 1000;          // rule 25: the cuff auras every 1 s
        inline constexpr std::uint32_t kChainMax = 5;               // a five-player group (technical ceiling)
        inline constexpr std::uint32_t kStackTickMs = 1000;         // the carried Stacks' pass cadence (bots, ledger)
        inline constexpr std::uint32_t kHeroicLinkMs = 1800000;     // a heroic link's Stack: the whole fight
        inline constexpr float kDragSpeedXY = 18.f;                 // the snap's jump (yd/s)
        inline constexpr float kDragMinSpeedZ = 3.f;

        // BR2 Haymaker
        inline constexpr std::uint32_t kHaymakerCastMs = 2000;      // the wind-up (and the circle's warning)
        inline constexpr std::uint32_t kHaymakerSecondMs = 1500;    // heroic: the second circle 1.5 s after the first
        inline constexpr float kHaymakerRadiusYd = 5.f;
        inline constexpr NH<float> kHaymakerPct{ 40.f, 60.f };      // plus Weakened
        inline constexpr std::uint32_t kHaymakerFirstMs = 10000;
        inline constexpr std::uint32_t kHaymakerEveryMs = 10000;
        inline constexpr NH<std::uint32_t> kHaymakerCount{ 1, 2 };
        inline constexpr float kLungeSpeed = 30.f;                  // yd/s: the whole cell in under a second
        inline constexpr std::uint32_t kLungeSettleMs = 250;        // after the lunge's travel, before the next beat

        // BR3 Rattle the Chain (heroic)
        inline constexpr float kRattlePct = 10.f;                   // every chained player at each cuffing, no Weakened

        // BR4 Prison Shank: a bleed on his melee target, refreshed by every landed swing, not stacking
        inline constexpr float kShankAtPct = 50.f;                  // normal; heroic from the pull
        inline constexpr std::uint32_t kShankTickHundredths = 200;  // 2% of the reference row a second (tank row)
        inline constexpr std::uint32_t kShankMs = 6000;
        inline constexpr std::uint32_t kShankTickMs = 1000;

        inline constexpr std::uint32_t kRetryMs = 1000;             // a refused cast bar retries in 1 s (rule 15)

        static_assert(kCuffCastMs >= StockadeRework::kWarningFloorMs, "rule 24: the cuffing's warning");
        static_assert(kHaymakerCastMs >= StockadeRework::kWarningFloorMs, "rule 24: the Haymaker's warning");
        static_assert(kHaymakerSecondMs >= StockadeRework::kWarningFloorMs, "rule 24: the second Haymaker's");
        static_assert(kCuffGraceMs >= StockadeRework::kWarningFloorMs, "rule 24: the 3 s to close");
        static_assert(kCuffCastMs + kCuffGraceMs < kCuffMs, "the cuffs outlive the grace");
        static_assert(kHaymakerCastMs + kHaymakerSecondMs < kHaymakerEveryMs, "a heroic pair ends before the next");
    }

    // The registered Stack's warning: the bar and the 3 s to close (the drill's 4.5 s), and its normal life after it.
    constexpr std::uint32_t LinkWarnMs()
    {
        return Tune::kCuffCastMs + Tune::kCuffGraceMs;
    }

    constexpr std::uint32_t NormalLinkPersistMs()
    {
        return Tune::kCuffMs - Tune::kCuffGraceMs;
    }
    static_assert(LinkWarnMs() == 4500 && NormalLinkPersistMs() == 9000, "G1 drill row 2: 4.5 s, then held to 13.5 s");

    // ----------------------------------------------------------------------------------------------------------------
    // Beats (start to start on the AI's own clock; rule 11: a late beat never starves the other)
    // ----------------------------------------------------------------------------------------------------------------

    // The next due time of a beat that fired at `nowMs` while it was due at `dueMs`: max(due + period, now +
    // period / 2) (rule 11).
    constexpr std::uint64_t NextDue(std::uint64_t dueMs, std::uint64_t nowMs, std::uint32_t periodMs)
    {
        return std::max<std::uint64_t>(dueMs + periodMs, nowMs + periodMs / 2);
    }

    // The fight time of cuffing `n` (0-based) on an undisturbed clock.
    constexpr std::uint32_t CuffingAtMs(std::uint32_t n, bool heroic)
    {
        return Tune::kCuffFirstMs + n * Tune::kCuffEveryMs(heroic);
    }

    // The heroic chain's size after `cuffings` cuffings in a group of `players` living players (two at the first,
    // one more each, up to everyone).
    constexpr std::uint32_t HeroicChainSizeAfter(std::uint32_t cuffings, std::uint32_t players)
    {
        if (!cuffings || players < 2)
            return 0;
        return std::min(cuffings + 1, std::min(players, Tune::kChainMax));
    }

    // The heroic shrinks after `cuffings` cuffings: one per cuffing that finds nobody left to add.
    constexpr std::uint32_t HeroicShrinksAfter(std::uint32_t cuffings, std::uint32_t players)
    {
        std::uint32_t const growing = players < 2 ? 0 : std::min(players, Tune::kChainMax) - 1;
        return cuffings > growing ? cuffings - growing : 0;
    }

    // A link's length after `shrinks` shrinks; never under the technical floor.
    constexpr float LinkYdAfter(std::uint32_t shrinks)
    {
        float const yd = Tune::kLinkYd - Tune::kLinkShrinkYd * static_cast<float>(shrinks);
        return yd < Tune::kLinkFloorYd ? Tune::kLinkFloorYd : yd;
    }

    // The shrink that reached (or passed) the technical floor (logged once, rule 48).
    constexpr bool LinkAtFloor(std::uint32_t shrinks)
    {
        return Tune::kLinkYd - Tune::kLinkShrinkYd * static_cast<float>(shrinks) <= Tune::kLinkFloorYd;
    }

    // The registry tag of a link and of a Haymaker at link length `linkYd`.
    constexpr std::uint32_t LinkTag(bool heroic, float linkYd)
    {
        if (!heroic)
            return TAG_CUFFED;
        return linkYd > Tune::kShortLinkYd ? TAG_CHAIN : TAG_CHAIN_SHORT;
    }

    constexpr std::uint32_t HaymakerTag(bool heroic, float linkYd)
    {
        if (!heroic)
            return TAG_HAYMAKER;
        return linkYd > Tune::kShortLinkYd ? TAG_HAYMAKER_PAIR : TAG_HAYMAKER_SHORT;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // BR1 the chain: members in link order (raw guids); link i joins member i and i + 1. Each link keeps the time it
    // may snap from (a new link: the landing + 3 s; heroic, every link at a shrink: the same).
    // ----------------------------------------------------------------------------------------------------------------

    class Chain
    {
    public:
        void Clear()
        {
            _members.clear();
            _armAtMs.clear();
        }

        std::size_t Size() const { return _members.size(); }
        std::size_t Links() const { return _members.size() < 2 ? 0 : _members.size() - 1; }
        bool Empty() const { return _members.empty(); }
        std::vector<std::uint64_t> const& Members() const { return _members; }
        std::uint64_t Member(std::size_t i) const { return _members[i]; }
        std::uint64_t Last() const { return _members.empty() ? 0 : _members.back(); }
        std::uint64_t ArmAtMs(std::size_t link) const { return _armAtMs[link]; }

        bool Contains(std::uint64_t id) const
        {
            return std::find(_members.begin(), _members.end(), id) != _members.end();
        }

        // Adds `id` at the end (linked to the last one added), the new link armed at `armAtMs`. False when `id` is
        // there already, is 0, or the chain is at the technical ceiling.
        bool Append(std::uint64_t id, std::uint64_t armAtMs)
        {
            if (!id || Contains(id) || _members.size() >= Tune::kChainMax)
                return false;
            if (!_members.empty())
                _armAtMs.push_back(armAtMs);
            _members.push_back(id);
            return true;
        }

        // Takes `id` out (dead, gone). A middle member's two neighbors join with a new link armed at `armAtMs` (a
        // line stays a line): its index is returned; an end member's link just goes (nullopt). False when `id` is
        // not there.
        bool Remove(std::uint64_t id, std::uint64_t armAtMs, std::optional<std::size_t>* joined = nullptr)
        {
            if (joined)
                joined->reset();
            auto const it = std::find(_members.begin(), _members.end(), id);
            if (it == _members.end())
                return false;
            std::size_t const i = static_cast<std::size_t>(it - _members.begin());
            _members.erase(it);
            if (_armAtMs.empty())
                return true;
            if (i == 0)
                _armAtMs.erase(_armAtMs.begin());
            else if (i >= _armAtMs.size())
                _armAtMs.pop_back();
            else
            {
                // links i - 1 (prev, id) and i (id, next) become one link i - 1 (prev, next)
                _armAtMs.erase(_armAtMs.begin() + static_cast<std::ptrdiff_t>(i));
                _armAtMs[i - 1] = armAtMs;
                if (joined)
                    *joined = i - 1;
            }
            return true;
        }

        // Every link armed from `armAtMs` (a heroic shrink gives the whole chain the 3 s to close).
        void ArmAll(std::uint64_t armAtMs)
        {
            for (std::uint64_t& at : _armAtMs)
                at = armAtMs;
        }

        bool Armed(std::size_t link, std::uint64_t nowMs) const
        {
            return link < _armAtMs.size() && nowMs >= _armAtMs[link];
        }

    private:
        std::vector<std::uint64_t> _members;
        std::vector<std::uint64_t> _armAtMs;    // one per link
    };

    // The first link that snaps now: armed, longer than `linkYd` (2D), and the chain out of its 3 s re-snap lockout
    // (`lastSnapMs` 0 = none yet). `at` runs parallel to the chain's members.
    inline std::optional<std::size_t> SnappingLink(Chain const& chain, std::vector<Vec2> const& at, float linkYd,
        std::uint64_t nowMs, std::uint64_t lastSnapMs)
    {
        if (at.size() != chain.Size() || chain.Links() == 0)
            return std::nullopt;
        if (lastSnapMs && nowMs < lastSnapMs + Tune::kResnapMs)
            return std::nullopt;
        for (std::size_t i = 0; i < chain.Links(); ++i)
            if (chain.Armed(i, nowMs) && DungeonKit::Distance(at[i], at[i + 1]) > linkYd)
                return i;
        return std::nullopt;
    }

    // The middle of the gang (normal: the pair's midpoint): the mean of the chained players' spots.
    inline Vec2 GangMiddle(std::vector<Vec2> const& at)
    {
        Vec2 sum{ 0.f, 0.f };
        if (at.empty())
            return sum;
        for (Vec2 const& p : at)
        {
            sum.x += p.x;
            sum.y += p.y;
        }
        float const n = static_cast<float>(at.size());
        return { sum.x / n, sum.y / n };
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The cell's floor (NAVMESH section 2, 0.5 yd inside the mesh): the main room west of the partition (x 137.2 to
    // about 155), the 6.5 yd opening past it (x 155, y 36.0-42.25) and his old pocket (x 155.8-163.8, y 35.8-47.8)
    // ----------------------------------------------------------------------------------------------------------------

    struct FloorBox
    {
        float minX;
        float maxX;
        float minY;
        float maxY;

        constexpr bool Contains(Vec2 p) const { return p.x >= minX && p.x <= maxX && p.y >= minY && p.y <= maxY; }

        Vec2 Clamp(Vec2 p) const { return { std::clamp(p.x, minX, maxX), std::clamp(p.y, minY, maxY) }; }
    };

    inline constexpr std::array<FloorBox, 3> kCellFloor{ {
        { 137.7f, 154.5f, 36.3f, 50.7f },       // the main room (the partition's west face at x about 155)
        { 154.5f, 155.8f, 36.5f, 41.75f },      // the opening past the partition (y 36.0-42.25)
        { 155.8f, 163.3f, 36.3f, 47.3f },       // his old pocket
    } };
    inline constexpr Vec2 kCellDoor{ 136.4f, 44.4f };
    inline constexpr float kCellFloorZ = -34.7729f;     // the DB floor of the cell's spawns (rule 51)

    inline bool OnCellFloor(Vec2 p)
    {
        for (FloorBox const& box : kCellFloor)
            if (box.Contains(p))
                return true;
        return false;
    }

    // The nearest point of the cell's floor (the point itself when it is on it).
    inline Vec2 ClampToCellFloor(Vec2 p)
    {
        Vec2 best = kCellFloor[0].Clamp(p);
        float bestYd = DungeonKit::Distance(best, p);
        for (FloorBox const& box : kCellFloor)
        {
            Vec2 const c = box.Clamp(p);
            float const yd = DungeonKit::Distance(c, p);
            if (yd < bestYd)
            {
                best = c;
                bestYd = yd;
            }
        }
        return best;
    }

    // Fixed open-floor spots (rule 44's fallback when the clamped middle has no line of sight to every dragged player:
    // the partition between them): the main room's widest disc (r 7 at (144.2, 43.2)), the opening, the pocket's.
    inline constexpr std::array<Vec2, 3> kSnapFallbacks{ { { 144.2f, 43.2f }, { 155.0f, 39.1f }, { 159.2f, 39.8f } } };

    // The snap's destinations to try in order: the middle clamped to the floor, then the fallbacks nearest first.
    inline std::vector<Vec2> SnapCandidates(Vec2 middle)
    {
        std::vector<Vec2> out{ ClampToCellFloor(middle) };
        std::vector<Vec2> rest(kSnapFallbacks.begin(), kSnapFallbacks.end());
        Vec2 const from = out.front();
        std::sort(rest.begin(), rest.end(), [from](Vec2 a, Vec2 b)
        {
            return DungeonKit::Distance(a, from) < DungeonKit::Distance(b, from);
        });
        out.insert(out.end(), rest.begin(), rest.end());
        return out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // BR2 Haymaker picks: a chained player while any are chained (normal: one of the pair; heroic: two different
    // chained players), else anyone; the tank is in every pool (ruling 17). `exclude` is the heroic pair's first.
    // ----------------------------------------------------------------------------------------------------------------

    inline std::vector<std::uint64_t> HaymakerPool(std::vector<std::uint64_t> const& fighters, Chain const& chain,
        std::uint64_t exclude = 0)
    {
        std::vector<std::uint64_t> chained;
        std::vector<std::uint64_t> others;
        for (std::uint64_t id : fighters)
        {
            if (id == exclude)
                continue;
            (chain.Contains(id) ? chained : others).push_back(id);
        }
        return chained.empty() ? others : chained;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // BR4 Prison Shank
    // ----------------------------------------------------------------------------------------------------------------

    constexpr bool ShankDue(bool heroic, bool drawn, float healthPct)
    {
        return !drawn && (heroic || healthPct <= Tune::kShankAtPct);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // His spawn (section 7 #18 A): the cell's open floor, out of the pocket, as deep as the floor allows from the cell
    // door (R-1-A m2: aggro is his detection range plus the level gap, Creature::GetAggroRange, center to center, so
    // 17.1 yd keeps a doorway player of level 21+ out of it; a level 20 player pulls him one step inside), about 2 yd
    // off the partition (NAVMESH mesh clearance 1.25 at this spot; the deeper mesh cells have 1.0 or less); facing the
    // door. z is the DB floor of the cell (rule 51). D2's rev moves guid 79090 here; StockadeRework::kBruegalSpawn
    // follows.
    // ----------------------------------------------------------------------------------------------------------------

    inline constexpr StockadeRework::Point3 kSpawn{ 153.25f, 47.25f, -34.7729f, 3.3091f };
    inline constexpr std::uint32_t kSpawnGuid = StockadeRework::kBruegalSpawnGuid;
    inline constexpr float kAggroYd = 12.f;         // _common.py BOSS_DETECTION_RANGE
    inline constexpr std::uint32_t kBossLevel = 25;
    inline constexpr std::uint32_t kFinderMinLevel = 20;    // LFGDungeons 12 MinLevel (the Finder's lowest player)
    inline constexpr std::uint32_t kDoorSafeLevel = 21;     // the lowest level the doorway never pulls him at

    // His aggro radius against a player of `playerLevel` (Creature::GetAggroRange: detection minus the level gap;
    // Creature::CanStartAttack measures it center to center, no bounding radii).
    constexpr float AggroRadiusYd(std::uint32_t playerLevel)
    {
        return kAggroYd + float(kBossLevel) - float(playerLevel);
    }
}

#endif
