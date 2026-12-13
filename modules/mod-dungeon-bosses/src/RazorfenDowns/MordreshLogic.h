/*
 * mod-dungeon-bosses, Razorfen Downs D3: Mordresh Fire Eye (7357), pure half (no engine headers;
 * tests/razorfen_downs_mordresh_fire_eye_test.cpp). Build spec docs/dungeons/razorfen-downs-rework.md (Mordresh Fire
 * Eye, S:464-600, Build spec 578-600, rulings 14-17), handoff section 3.5 D3 digest, 3.6, 3.8, 3.9 row 5, 3.11 and
 * section 10 (section 7 #18, #30, #34, #35, #37, #40 A).
 *
 *   Spells    the WP's ids, inside kSpellsMordresh (221760-221819), declared in apps/dbc-tools
 *             source/npcs/razorfen_downs/mordresh_fire_eye.py (lib/test_razorfen_downs_mordresh_fire_eye.py pins both)
 *   Tags      the WP's drill and registry tags, inside kDrillTagsMordresh (1100-1119): G1's numbers for G1's mechanics
 *             (BM src/MechanicDrill.h kRfdTagMo*, rule 29)
 *   Tune      every percent and cadence (rule 24)
 *   Rules     the timeline, the flock's clusters and slots, the Nova's pick, Rise's count, the heroic park spot and
 *             the rule 20 sums
 *
 *   Creatures kCreaturesMordresh 301979-301981 (Faithful and Flaming Skeletons, the burst stalker)
 *
 * Frame as RazorfenDownsRework.h: +x north, +y west; the room is MordreshArena() (ArenaFor(kSlot)).
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_MORDRESH_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_MORDRESH_LOGIC_H

#include "RazorfenDownsRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace Mordresh
{
    using RazorfenDownsRework::NH;
    using RazorfenDownsRework::Point3;
    using RazorfenDownsRework::Vec2;

    // Every spell of this WP sits in this slice (RazorfenDownsRework.h; ids.yaml reservation `razorfen_downs`).
    inline constexpr RazorfenDownsRework::IdSlice kSpellSlice = RazorfenDownsRework::kSpellsMordresh;
    inline constexpr RazorfenDownsRework::IdSlice kTagBlock = RazorfenDownsRework::kDrillTagsMordresh;
    inline constexpr std::uint32_t kSlot = RazorfenDownsRework::SLOT_MORDRESH;
    inline constexpr std::uint32_t kEntry = RazorfenDownsRework::NPC_MORDRESH;
    inline constexpr char kKey[] = "mordresh";              // the log key and `.dbtest rfd mordresh`

    // The WP's units (kCreaturesMordresh 301979-301981). The two skeletons are combat units with their own heroic
    // decision (WP-H's `extra=`); the burst stalker is a helper nobody targets (no heroic template).
    inline constexpr std::uint32_t NPC_FAITHFUL = RazorfenDownsRework::NPC_FAITHFUL_SKELETON;      // 301979
    inline constexpr std::uint32_t NPC_FLAMING = RazorfenDownsRework::NPC_FLAMING_SKELETON;        // 301980
    inline constexpr std::uint32_t NPC_MO_STALKER = RazorfenDownsRework::NPC_CLUSTER_STALKER;      // 301981
    // Den of Evil's Splinterbone Skeleton (section 7 #40 A): both skeletons carry it as KillCredit1.
    inline constexpr std::uint32_t NPC_SPLINTERBONE = 7343;

    enum MordreshSpells : std::uint32_t
    {
        SPELL_MO_FIREBALL = kSpellSlice.first + 0,      // the 2.5 s bar at the first mark (kickable, Fire, SV 516)
        SPELL_MO_FIREBALL_MARK = kSpellSlice.first + 1, // the 2.5 s mark on each marked player (a timer debuff)
        SPELL_MO_FIREBALL_HIT = kSpellSlice.first + 2,  // the marked player's own hit (script, Fire, unavoidable)
        SPELL_MO_SPLASH = kSpellSlice.first + 3,        // the 5 yd splash on everyone else (resolve copy, Fire)
        SPELL_MO_NOVA = kSpellSlice.first + 4,          // the 2 s Fire Nova bar (must land; Physical school, rule 124)
        SPELL_MO_NOVA_HIT = kSpellSlice.first + 5,      // the 10 yd nova (resolve copy, Fire, SV 963)
        SPELL_MO_STEP = kSpellSlice.first + 6,          // his step through flame (self look, SV 263)
        SPELL_MO_ON_FIRE = kSpellSlice.first + 7,       // a lit skeleton's lasting look (SV 4101)
        SPELL_MO_BURST_HIT = kSpellSlice.first + 8,     // Bone Burst's 5 yd circle (resolve copy, Fire)
        SPELL_MO_BURST_LOOK = kSpellSlice.first + 9,    // Bone Burst's look on its stalker (SV 94143)
        SPELL_MO_RISE = kSpellSlice.first + 10,         // Rise, Brethren: a risen skeleton's look (SV 634)
    };
    inline constexpr std::uint32_t kSpellsUsed = 11;
    static_assert(SPELL_MO_RISE <= kSpellSlice.last, "inside the spell slice");
    static_assert(kSpellSlice.first + kSpellsUsed - 1 == SPELL_MO_RISE, "kSpellsUsed counts every spell");

    // G1's numbers (MechanicDrill.h kRfdTagMo*, row 5). 1100, 1103 and 1106 are the drill's own (an unlit skeleton's
    // marker, a kill body, a kick shape): the live fight registers no shape for them (the skeletons are units, the
    // kick is a cast bar), so only the drill posts them; the live fight logs the counts. 1107 and 1108 are live-only
    // BarLatch ids (no shape).
    enum MordreshTags : std::uint32_t
    {
        TAG_MO_SKELETON = kTagBlock.first + 0,          // 1100 an unlit skeleton (drill only)
        TAG_MO_FIREBALL = kTagBlock.first + 1,          // 1101 Fireball's carried 5 yd splash (live)
        TAG_MO_NOVA = kTagBlock.first + 2,              // 1102 Fire Nova, 10 yd on him after his step (live)
        TAG_MO_FLAMING = kTagBlock.first + 3,           // 1103 a Flaming Skeleton still standing (drill only)
        TAG_MO_BURST = kTagBlock.first + 4,             // 1104 Bone Burst, 5 yd on the corpse (live)
        TAG_MO_PARK = kTagBlock.first + 5,              // 1105 heroic: the tank parking a lit skeleton (live)
        TAG_MO_KICK = kTagBlock.first + 6,              // 1106 Fireball nobody kicked (drill only)
        TAG_MO_FIREBALL_BAR = kTagBlock.first + 7,      // 1107 the Fireball bar's BarLatch id (live-only, no shape)
        TAG_MO_NOVA_BAR = kTagBlock.first + 8,          // 1108 the Fire Nova bar's BarLatch id (live-only, no shape)
    };
    static_assert(TAG_MO_NOVA_BAR <= kTagBlock.last, "inside the tag block");

    // Creature text groups. 7357: 0-3 stock (the three sermon says, the aggro yell), 4 this WP's rev. 301980: 0.
    enum MordreshTexts : std::uint8_t
    {
        SAY_MO_SERMON_1 = 0,    // "We will enslave the quilboar!" (stock say, sound 5819): before a Fire Nova
        SAY_MO_SERMON_2 = 1,    // "We will spread across this barren land!" (sound 5820)
        SAY_MO_SERMON_3 = 2,    // "Soon, the Scourge will rule the world!" (sound 5821)
        YELL_MO_RISE = 3,       // "Slay them, my brethren! For the Scourge!" (stock yell, sound 5822): Rise, Brethren
        YELL_MO_DEATH = 4,      // the death line (this WP's rev; text approval, N20)
    };
    inline constexpr std::uint8_t EMOTE_FS_LIT = 0;     // 301980: "%s catches fire!" (this WP's rev)
    inline constexpr std::uint32_t kSermonLines = 3;

    // ----------------------------------------------------------------------------------------------------------------
    // The flock's ground [navmesh estimate] (D3 picked these on the B0 mesh, NAVMESH 5.3: the cavern at t 3, z 53 to
    // 57.5, clearance 7.4 yd or more, 12.7 to 24.9 yd from the foot, 16 yd or more apart so a 10 yd Nova on one center
    // never reaches another cluster's slot; the stock k-means spots are 9 to 12 yd apart and would light two at once).
    // Two clusters keep the stock flock's side of the mound (A, B), two stand on the open floor (C, D).
    // ----------------------------------------------------------------------------------------------------------------
    inline constexpr std::size_t kClusters = 4;
    inline constexpr std::array<Point3, kClusters> kClusterCenters{ {
        { 2483.8f, 680.2f, 55.8f, 0.f },    // A: the stock pack's nearest spot, 12.7 yd from the foot
        { 2483.8f, 664.2f, 55.1f, 0.f },    // B: the stock pack's middle, 24.9 yd
        { 2487.8f, 695.8f, 54.4f, 0.f },    // C: the open floor north-west, 17.6 yd
        { 2472.2f, 699.8f, 54.5f, 0.f },    // D: the open floor west, 13.2 yd (26.6 yd from Malcin's spot)
    } };

    // A cluster's slots: 3 on an inner ring (the normal flock), then 6 on an outer ring and 6 on a third (heroic
    // growth); every slot is on the cluster's flat floor (the mesh's clearance is 7.4 yd or more at each center).
    inline constexpr std::uint32_t kInnerSlots = 3;
    inline constexpr std::uint32_t kRingSlots = 6;
    inline constexpr std::uint32_t kSlotsPerCluster = kInnerSlots + 2 * kRingSlots;
    inline constexpr float kInnerRingYd = 1.8f;
    inline constexpr float kOuterRingYd = 3.6f;
    inline constexpr float kThirdRingYd = 5.2f;

    inline Vec2 SlotPoint(std::size_t cluster, std::uint32_t slot)
    {
        float r = kInnerRingYd;
        float deg = 90.f + 120.f * float(slot);
        if (slot >= kInnerSlots + kRingSlots)
        {
            r = kThirdRingYd;
            deg = 60.f * float(slot - kInnerSlots - kRingSlots);
        }
        else if (slot >= kInnerSlots)
        {
            r = kOuterRingYd;
            deg = 30.f + 60.f * float(slot - kInnerSlots);
        }
        float const a = deg * 0.01745329251994329577f;
        Point3 const& c = kClusterCenters[cluster % kClusters];
        return { c.x + r * std::cos(a), c.y + r * std::sin(a) };
    }

    // The heroic park spots for a lit skeleton [navmesh estimate]: flat open floor (6 yd around within 1.5 yd of z,
    // clearance 7 yd or more), 17 yd or more from every cluster center, so a lit skeleton held anywhere in the park
    // circle bursts (5 yd) clear of every slot (third ring 5.2 yd): 6 + 5 + 5.2 = 16.2 (D3 on the B0 mesh).
    inline constexpr std::array<Point3, 3> kParkSpots{ {
        { 2479.8f, 715.8f, 54.2f, 0.f },    // north-west of the foot, 30.0 yd; 17.6 yd from the nearest cluster (D)
        { 2454.2f, 705.8f, 54.5f, 0.f },    // south-west, 9 yd from Malcin's spot (normal only), 26.6 yd; 18.9 yd
        { 2445.8f, 677.8f, 57.5f, 0.f },    // south-east past the mound, 28.4 yd; 34.4 yd
    } };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = RazorfenDownsRework::kWarnFloorMs;    // rule 7
        inline constexpr RazorfenDownsRework::NH<std::uint32_t> kHealth = RazorfenDownsRework::Health::kMordresh;

        // The flock (section 3.6: the spec's numbers on every difficulty). The script sets the heroic health itself
        // (no heroic template until WP-H's `extra=` mints one).
        inline constexpr NH<std::uint32_t> kFaithfulHealth{ 1000, 4000 };
        inline constexpr NH<std::uint32_t> kFlamingHealth{ 2000, 8000 };
        inline constexpr std::uint32_t kFlockSize = 12;             // four clusters of three
        inline constexpr std::uint32_t kRiseNormalMax = 4;          // normal: at most four a Rise, back to twelve
        inline constexpr std::uint32_t kRiseHeroicGrowth = 2;       // heroic: the replacements plus two, no cap
        inline constexpr std::uint32_t kFlockCeiling = 30;          // rule 48: a technical ceiling, logged once

        // Fireball (Spread, carried): every 8 s from 4 s, a 2.5 s kickable bar at a marked random player, tank
        // included (section 7 #34 A); heroic two marks.
        inline constexpr std::uint32_t kFireballFirstMs = 4000;
        inline constexpr std::uint32_t kFireballEveryMs = 8000;
        inline constexpr std::uint32_t kFireballCastMs = 2500;
        inline constexpr NH<std::uint32_t> kFireballMarks{ 1, 2 };
        inline constexpr float kFireballRadiusYd = 5.f;
        inline constexpr float kFireballAvoidYd = 6.f;              // the bots' drop keeps the splash off a skeleton
        inline constexpr NH<float> kFireballTargetPct{ 15.f, 25.f };
        inline constexpr NH<float> kSplashPct{ 30.f, 50.f };
        // A Fireball whose bar would still run at the Nova's step waits until after the Nova's bar.
        inline constexpr std::uint32_t kFireballClearMs = kFireballCastMs + 500;

        // Fire Nova (RunOut): every 20 s from 15 s, a sermon line, his step to the largest unlit cluster, a 2 s bar
        // (must land), 10 yd around him.
        inline constexpr std::uint32_t kNovaFirstMs = 15000;
        inline constexpr std::uint32_t kNovaEveryMs = 20000;
        inline constexpr std::uint32_t kNovaCastMs = 2000;
        inline constexpr float kNovaRadiusYd = 10.f;
        inline constexpr NH<float> kNovaPct{ 30.f, 50.f };

        // Bone Burst (Zone): 2 s after a Flaming Skeleton dies, 5 yd on its corpse; heroic it lights the unlit in it,
        // and a Flaming Skeleton burns out (dies) 12 s after it is lit.
        inline constexpr std::uint32_t kBurstWarnMs = 2000;
        inline constexpr float kBurstRadiusYd = 5.f;
        inline constexpr NH<float> kBurstPct{ 30.f, 50.f };
        inline constexpr std::uint32_t kBurnOutMs = 12000;          // heroic only
        inline constexpr std::uint32_t kBurstStalkerMs = 4000;      // the look's stalker lives this long

        // Rise, Brethren: every 30 s from 30 s.
        inline constexpr std::uint32_t kRiseFirstMs = 30000;
        inline constexpr std::uint32_t kRiseEveryMs = 30000;

        // Heroic park (F44): one tanks-only circle per lit skeleton on the park spot farthest from the unlit.
        inline constexpr float kParkRadiusYd = 6.f;
        inline constexpr std::uint32_t kParkLifeMs = kBurnOutMs + 1000;
        inline constexpr float kParkSwitchYd = 3.f;                 // a better spot by this much moves the park

        inline constexpr std::uint32_t kTickMs = 1000;              // the flock's bookkeeping and the descriptor
        inline constexpr float kLitEngageYd = 100.f;                // a lit skeleton engages every player this near

        // Rule 20 (handoff section 3.6, N8): the heroic basis, about 1,776 effective (600 per DPS bot, 0.80 uptime).
        inline constexpr std::uint32_t kHeroicEffectiveDps = 1776;
        // The heroic cull the descriptor asks of the ranged bots (two ranged DPS bots, 600 each at 0.80 uptime).
        inline constexpr std::uint32_t kHeroicCullDps = 960;
    }
    static_assert(Tune::kFlockCeiling <= kClusters * kSlotsPerCluster, "every skeleton has a slot");

    // ----------------------------------------------------------------------------------------------------------------
    // Rules
    // ----------------------------------------------------------------------------------------------------------------

    // The timeline (from the pull).
    constexpr std::uint64_t FireballAt(std::uint32_t k)
    {
        return std::uint64_t(Tune::kFireballFirstMs) + std::uint64_t(k) * Tune::kFireballEveryMs;
    }
    constexpr std::uint64_t NovaAt(std::uint32_t k)
    {
        return std::uint64_t(Tune::kNovaFirstMs) + std::uint64_t(k) * Tune::kNovaEveryMs;
    }
    constexpr std::uint64_t RiseAt(std::uint32_t k)
    {
        return std::uint64_t(Tune::kRiseFirstMs) + std::uint64_t(k) * Tune::kRiseEveryMs;
    }

    // A Fireball due at `now` waits when its bar would still run at the Nova's step.
    constexpr bool FireballWaitsForNova(std::uint64_t now, std::uint64_t novaDue)
    {
        return novaDue >= now && novaDue - now < Tune::kFireballClearMs;
    }

    // The marks: 1 (heroic 2), never more than the players there are.
    constexpr std::uint32_t FireballMarks(bool heroic, std::uint32_t players)
    {
        return std::min(Tune::kFireballMarks(heroic), players);
    }

    // Rise, Brethren number `index` (0 = the first, at 30 s) with `alive` flock members standing (unlit and lit).
    // Normal: back to twelve, at most four. Heroic: up to 12 + 2 x (index + 1) (the replacements plus two), never past
    // the ceiling (`capped` says it stopped there).
    constexpr std::uint32_t HeroicFlockTarget(std::uint32_t index)
    {
        return Tune::kFlockSize + Tune::kRiseHeroicGrowth * (index + 1);
    }

    constexpr std::uint32_t RiseCount(bool heroic, std::uint32_t alive, std::uint32_t index, bool* capped = nullptr)
    {
        if (capped)
            *capped = false;
        if (!heroic)
        {
            std::uint32_t const missing = alive < Tune::kFlockSize ? Tune::kFlockSize - alive : 0;
            return std::min(missing, Tune::kRiseNormalMax);
        }
        std::uint32_t target = HeroicFlockTarget(index);
        if (target > Tune::kFlockCeiling)
        {
            target = Tune::kFlockCeiling;
            if (capped)
                *capped = true;
        }
        return alive < target ? target - alive : 0;
    }

    // The Nova's cluster: the most unlit skeletons standing; a tie goes to the nearest to him (then the lower index).
    // nullopt: no unlit skeleton anywhere (he novas where he stands).
    inline std::optional<std::size_t> NovaCluster(std::array<std::uint32_t, kClusters> const& unlit, Vec2 him)
    {
        std::optional<std::size_t> best;
        float bestD = 0.f;
        for (std::size_t i = 0; i < kClusters; ++i)
        {
            if (!unlit[i])
                continue;
            float const d = DungeonKit::Distance(him, kClusterCenters[i].XY());
            if (!best || unlit[i] > unlit[*best] || (unlit[i] == unlit[*best] && d < bestD))
            {
                best = i;
                bestD = d;
            }
        }
        return best;
    }

    // Where a new skeleton stands: the cluster with the fewest unlit (then the lower index), its first free slot.
    // `taken[c][s]`: slot s of cluster c holds an unlit skeleton. nullopt: every slot taken.
    struct SlotPick
    {
        std::size_t cluster = 0;
        std::uint32_t slot = 0;
    };

    using SlotMap = std::array<std::array<bool, kSlotsPerCluster>, kClusters>;

    inline std::optional<SlotPick> PickSlot(SlotMap const& taken)
    {
        std::optional<SlotPick> best;
        std::uint32_t bestCount = 0;
        for (std::size_t c = 0; c < kClusters; ++c)
        {
            std::uint32_t count = 0;
            std::optional<std::uint32_t> free;
            for (std::uint32_t s = 0; s < kSlotsPerCluster; ++s)
            {
                if (taken[c][s])
                    ++count;
                else if (!free)
                    free = s;
            }
            if (!free)
                continue;
            if (!best || count < bestCount)
            {
                best = SlotPick{ c, *free };
                bestCount = count;
            }
        }
        return best;
    }

    // The heroic park spot: the one farthest from every unlit skeleton (its nearest one); the current spot stays
    // unless another beats it by kParkSwitchYd. With no unlit skeleton the current spot stays (spot 0 at first).
    inline float ParkClearance(std::size_t spot, std::vector<Vec2> const& unlit)
    {
        float best = 1e9f;
        for (Vec2 const& u : unlit)
            best = std::min(best, DungeonKit::Distance(kParkSpots[spot].XY(), u));
        return best;
    }

    inline std::size_t ParkSpot(std::vector<Vec2> const& unlit, std::optional<std::size_t> current)
    {
        if (unlit.empty())
            return current.value_or(0);
        std::size_t pick = 0;
        for (std::size_t i = 1; i < kParkSpots.size(); ++i)
            if (ParkClearance(i, unlit) > ParkClearance(pick, unlit))
                pick = i;
        if (current && *current < kParkSpots.size()
            && ParkClearance(pick, unlit) < ParkClearance(*current, unlit) + Tune::kParkSwitchYd)
            return *current;
        return pick;
    }

    // Heroic burn-out: lit at `litAt`, the skeleton bursts at litAt + 12 s.
    constexpr bool BurnedOut(std::uint64_t now, std::uint64_t litAt)
    {
        return now >= litAt + Tune::kBurnOutMs;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rule 20 (handoff section 3.6, N31): the heroic timeline at the pinned basis.
    // ----------------------------------------------------------------------------------------------------------------

    // The kill in seconds at `dps` with all of it on him (rounded to the nearest second).
    constexpr std::uint32_t KillS(std::uint32_t health, std::uint32_t dps)
    {
        return dps ? (health + dps / 2) / dps : 0;
    }

    // The heroic kill with the ranged bots culling the Nova's next cluster: three Faithful each 20 s, the rest of the
    // group's throughput on him.
    constexpr std::uint32_t HeroicKillWithCullS()
    {
        std::uint32_t const cycleS = Tune::kNovaEveryMs / 1000;
        std::uint32_t const perCycle = Tune::kHeroicEffectiveDps * cycleS;
        std::uint32_t const cull = 3 * Tune::kFaithfulHealth.heroic;
        std::uint32_t const onHim = perCycle > cull ? perCycle - cull : 0;
        return onHim ? std::uint32_t((std::uint64_t(Tune::kHealth.heroic) * cycleS + onHim / 2) / onHim) : 0;
    }

    // Events by `killS` seconds.
    constexpr std::uint32_t NovasBefore(std::uint32_t killS)
    {
        std::uint32_t n = 0;
        while (NovaAt(n) <= std::uint64_t(killS) * 1000)
            ++n;
        return n;
    }
    constexpr std::uint32_t RisesBefore(std::uint32_t killS)
    {
        std::uint32_t n = 0;
        while (RiseAt(n) <= std::uint64_t(killS) * 1000)
            ++n;
        return n;
    }
    constexpr std::uint32_t FireballsBefore(std::uint32_t killS)
    {
        std::uint32_t n = 0;
        while (FireballAt(n) <= std::uint64_t(killS) * 1000)
            ++n;
        return n;
    }
}

#endif
