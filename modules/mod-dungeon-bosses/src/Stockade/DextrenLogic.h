/*
 * mod-dungeon-bosses, Stormwind Stockade D3: Dextren Ward (1663), the pure, host-testable part (no engine headers;
 * tests/stockade_dextren_test.cpp). Build spec: docs/dungeons/stormwind-stockade-rework.md "Dextren Ward" (DW1-DW7,
 * rulings 18-20); handoff section 3.5 D3 digest, 3.6 (36,000 normal, 250,000 heroic), 3.8 (the chamber and the west
 * hall), 3.10 (VR), 7 #9 A, #21 A, #30 e A, 10 STAGE-S0 Q3.
 *
 *   Spells     this WP's ids inside StockadeRework::kSpellsDextren (216690-216749), declared in apps/dbc-tools
 *              source/npcs/stormwind_stockade/dextren_ward.py; the Gnaw trick's (HostageTrickGnaw.cpp) are among them
 *   Creatures  the Risen Inmate 301521 (heroic body: WP-H's `extra=`), the Risen Stockade Guard 301522 (heroic only),
 *              the six bodies and the Dust to Dust clouds (the shared Cloud Stalker 301537; the bodies in an inmate's
 *              dead pose)
 *   Tune       every percent a static constexpr, every timer named with a static_assert on the 1.5 s warning floor
 *              (rule 24); the heroic ceiling (rule 48)
 *   Bodies     the six hall spots (D3 digest), the new-body spots after them, the raise picks: normal 1 + 1 per dead
 *              guard (at most 4 a raise, 8 up), farthest from the guards first; heroic every slain Risen, dead guard
 *              and dead player plus one new (the next hall prop that never rose)
 *   Guards     the rule 43 assignment: the fewest Risen held, then the nearest
 *   Clocks     the beat clock of the fight (start to start; a due beat stays due behind a cast bar)
 */

#ifndef MOD_DUNGEON_BOSSES_STOCKADE_DEXTREN_LOGIC_H
#define MOD_DUNGEON_BOSSES_STOCKADE_DEXTREN_LOGIC_H

#include "DungeonKitMath.h"
#include "StockadeRework.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace StockadeDextren
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;
    using StockadeRework::kSpellsDextren;

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (dextren_ward.py names the same ids; lib/test_stormwind_stockade_dextren.py pins them together)
    // ----------------------------------------------------------------------------------------------------------------
    enum DextrenSpells : std::uint32_t
    {
        SPELL_DW_DRAUGHT_CAST       = kSpellsDextren.first + 0,     // 216690 DW1 the 1.5 s bar (InterruptFlags 0)
        SPELL_DW_VIAL               = kSpellsDextren.first + 1,     // 216691 DW1 the flask missile at a body (dest)
        SPELL_DW_RISE               = kSpellsDextren.first + 2,     // 216692 DW1 the rise look, on the raised unit
        SPELL_DW_GNAW               = kSpellsDextren.first + 3,     // 216693 DW2 the 8 s Physical channel (kickable)
        SPELL_DW_FUMES              = kSpellsDextren.first + 4,     // 216694 DW3 8% / 15% Shadow on every player
        SPELL_DW_PLAGUE             = kSpellsDextren.first + 5,     // 216695 DW3 the Disease: 12% / 30% over 12 s
        SPELL_DW_PLAGUE_FLASH       = kSpellsDextren.first + 6,     // 216696 DW3 the apply look (SV 346)
        SPELL_DW_GRAVE_DUST_CAST    = kSpellsDextren.first + 7,     // 216697 DW4 the 2 s bar (InterruptFlags 0)
        SPELL_DW_GRAVE_DUST         = kSpellsDextren.first + 8,     // 216698 DW4 the cone's hit (resolve copy)
        SPELL_DW_GRAVE_DUST_FEAR    = kSpellsDextren.first + 9,     // 216699 DW4 / DW6 the 2 s fear (Magic)
        SPELL_DW_HUNGRY             = kSpellsDextren.first + 10,    // 216700 DW5 the fixate mark on the player
        SPELL_DW_BITE               = kSpellsDextren.first + 11,    // 216701 DW5 the bite (the script's base point)
        SPELL_DW_DUST_CLOUD         = kSpellsDextren.first + 12,    // 216702 DW6 the cloud's look on its stalker
        SPELL_DW_DUST_TO_DUST       = kSpellsDextren.first + 13,    // 216703 DW6 the cloud's tick (resolve copy)
        // 216704-216749 spare
    };
    static_assert(SPELL_DW_DUST_TO_DUST <= kSpellsDextren.last, "Dextren's spells stay in his slice");

    // Stock spells he keeps (SP "Stock kit"): Strike every 4 to 6 s on his target, Battle Stance at the pull.
    inline constexpr std::uint32_t SPELL_STOCK_STRIKE = 11976;
    inline constexpr std::uint32_t SPELL_STOCK_BATTLE_STANCE = 7165;
    // The stock Frightening Shout 19134 is shared (BRS, BRD): never cast, never edited (rule 16); Grave Dust replaces
    // it.
    inline constexpr std::uint32_t SPELL_STOCK_FRIGHTENING_SHOUT = 19134;

    // Registry tags: G1's sweep key for the cone (BM MechanicDrill.h kStkTagGraveDust, owner G1) and this fight's own.
    enum DextrenTags : std::uint32_t
    {
        TAG_DW4_GRAVE_DUST  = 461,      // = kStkTagGraveDust: the 15 yd 60 degree cone
        TAG_DW6_DUST        = 4606,     // the heroic Dust to Dust clouds (no drill row)
    };

    // creature_text (all new; data/sql/updates/pending_db_world/rev_dextren_ward_stormwind_stockade.sql). His lines are
    // 1663 groups 0-4; the guards' lines live on the shared Captured Stockade Guard 301520 in Dextren's band, groups
    // 20-29 (orchestrator ruling: Targorr 10-19, Dextren 20-29, Kam 30-39, Hamhock 40-49), spoken by the guard.
    enum DextrenTexts : std::uint8_t
    {
        SAY_AGGRO           = 0,    // yell: "More stock, walking right in!"
        SAY_DRAUGHT         = 1,    // yell: "Up! Morbent paid good coin for that bottle!" (DW1)
        EMOTE_GRAVE_DUST    = 2,    // boss emote: "%s turns to $n and draws a breath of grave dust!" (DW4)
        SAY_GUARD_DIES      = 3,    // yell: "One less guardsman. One more of mine." (a guard dies)
        SAY_EAT_THEM        = 4,    // yell: "No guards left? Then eat them!" (DW5)
    };
    // 301520 (the guard's own entry), Dextren's band 20-29.
    enum DextrenGuardTexts : std::uint8_t
    {
        SAY_GUARD_GNAWED    = 20,   // yell: "Get it off him! Get it off!" (the first Gnaw of a raise)
        SAY_GUARD_THANKS    = 21,   // say: "We owe you our lives." (his death, guards alive)
    };
    inline constexpr std::uint8_t kGuardTextBandFirst = 20;
    inline constexpr std::uint8_t kGuardTextBandLast = 29;

    // ----------------------------------------------------------------------------------------------------------------
    // Tune (SP Build spec; rule 24: every percent a constant, every timer named with the warning floor asserted)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // DW1 Morbent's Draught: first at 10 s, then every 20 s.
        inline constexpr std::uint32_t kDraughtFirstMs = 10000;
        inline constexpr std::uint32_t kDraughtEveryMs = 20000;
        inline constexpr std::uint32_t kDraughtCastMs = 1500;
        static_assert(kDraughtCastMs >= StockadeRework::kWarningFloorMs, "DW1's bar is the warning (rule 53)");
        // The flask flies at this speed; a body rises when its flask lands (bounded so a far body never waits long).
        inline constexpr float kVialSpeedYdPerS = 20.f;
        inline constexpr std::uint32_t kVialMinFlightMs = 300;
        inline constexpr std::uint32_t kVialMaxFlightMs = 1500;
        inline constexpr std::uint32_t kRiseMs = 2000;                  // the body rises over 2 s (SP DW1)
        // The Risen: 3 yd/s (the template's run speed 3/7; the trick sets it too), Gnaw 8 s (a kick or a stun restarts
        // it), the arrival reach in front of a kneeling guard.
        inline constexpr float kRisenSpeedYdPerS = 3.f;
        inline constexpr std::uint32_t kGnawMs = 8000;
        inline constexpr float kGnawReachYd = 2.f;
        inline constexpr float kGnawLeashYd = 4.f;                      // knocked farther than this: it walks again
        inline constexpr std::uint32_t kGnawCompleteSlackMs = 300;      // the engine's channel ends in the same tick
        static_assert(kGnawMs >= StockadeRework::kWarningFloorMs, "the Gnaw bar is its warning");
        // Normal caps (rule 23): 1 + 1 per dead guard, at most 4 a raise, at most 8 up. Heroic: no cap; a technical
        // ceiling (rule 48) on the live Risen, logged when reached.
        inline constexpr std::uint32_t kRaiseBase = 1;
        inline constexpr std::uint32_t kRaiseCapNormal = 4;
        inline constexpr std::uint32_t kUpCapNormal = 8;
        inline constexpr std::uint32_t kHeroicNewBodies = 1;            // "one more body joins" each heroic raise
        inline constexpr std::uint32_t kHeroicLiveCeiling = 30;         // technical (rule 48): 30 x 11,875 = 356,250

        // DW3 the fumes and Devouring Plague (no Weakened).
        inline constexpr NH<float> kFumesPct{ 8.f, 15.f };
        inline constexpr NH<float> kPlagueTotalPct{ 12.f, 30.f };
        inline constexpr std::uint32_t kPlagueMs = 12000;
        inline constexpr std::uint32_t kPlagueTickMs = 3000;
        inline constexpr std::uint32_t kPlagueTicks = kPlagueMs / kPlagueTickMs;
        static_assert(kPlagueTicks == 4, "a tick every 3 s over 12 s");
        static_assert(kPlagueMs < kDraughtEveryMs, "the plague runs out before the next raise (SP DW3)");

        // DW4 Grave Dust: first at 6 s, then every 12 s; a 2 s bar; 15 yd, 60 degrees toward a random player's spot
        // (the tank included); 25% / 50% Shadow, a 2 s fear and Weakened.
        inline constexpr std::uint32_t kDustFirstMs = 6000;
        inline constexpr std::uint32_t kDustEveryMs = 12000;
        inline constexpr std::uint32_t kDustCastMs = 2000;
        static_assert(kDustCastMs >= StockadeRework::kWarningFloorMs, "DW4's bar is the warning (rule 53)");
        inline constexpr float kDustAngleDeg = 60.f;
        inline constexpr float kDustLengthYd = 15.f;
        inline constexpr NH<float> kDustPct{ 25.f, 50.f };
        inline constexpr std::uint32_t kFearMs = 2000;

        // DW5 The Risen turn: every Risen fixes on a random player (the tank included), a bite every 2 s.
        inline constexpr NH<float> kBitePct{ 10.f, 15.f };
        inline constexpr std::uint32_t kBiteEveryMs = 2000;
        inline constexpr float kBiteReachYd = 2.5f;

        // DW6 Dust to Dust (heroic): a 5 yd cloud for 20 s on a slain Risen (canceled when it rises); 20% on entry and
        // every 2 s inside, a 2 s fear that never lands on the same player twice within 6 s. No Weakened.
        inline constexpr float kCloudRadiusYd = 5.f;
        inline constexpr std::uint32_t kCloudMs = 20000;
        inline constexpr std::uint32_t kCloudTickMs = 2000;
        inline constexpr std::uint32_t kCloudWarnMs = 1000;            // the death is the tell (heroic: no floor)
        inline constexpr float kCloudPct = 20.f;
        inline constexpr std::uint32_t kCloudRefearMs = 6000;

        // DW7 his steady pressure: the stock Strike every 4 to 6 s.
        inline constexpr std::uint32_t kStrikeMinMs = 4000;
        inline constexpr std::uint32_t kStrikeMaxMs = 6000;

        // A beat that cannot start (a refused cast, no target) tries again after this long (rule 15).
        inline constexpr std::uint32_t kRetryMs = 1000;
        // The guard lines' poll (the first Gnaw of each raise; a guard's death).
        inline constexpr std::uint32_t kPollMs = 250;
        // A slain Risen's corpse lies this long (the body a later raise takes): longer than any fight.
        inline constexpr std::uint32_t kCorpseSeconds = 3600;

        // Health (s3.6; the kit adds at the spec's numbers, never scaled with him): Dextren passes these to the trick.
        inline constexpr NH<std::uint32_t> kRisenInmateHealth = StockadeRework::Health::kRisenInmate;
        inline constexpr std::uint32_t kRisenGuardHealth = StockadeRework::Health::kRisenStockadeGuard;
        static_assert(kRisenGuardHealth == 3 * kRisenInmateHealth.heroic, "the Risen Guard has three times the health");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Points (D3 digest; [DB] the corner, [navmesh estimate] the bodies; z the floor, snapped again at the summon)
    // ----------------------------------------------------------------------------------------------------------------
    inline constexpr Vec2 kGuardCorner{ 159.777f, 133.108f };   // the guards' corner (= kHostageSpots[3])
    inline constexpr float kChamberZ = -33.940f;
    inline constexpr float kHallZ = -35.190f;
    inline constexpr Vec2 kBodiesCenter{ 154.263f, 109.159f };   // the six bodies' hexagon, 3.5 yd around this

    // The six bodies, then the spots new bodies take once those are used (heroic "one more body joins", normal past
    // six): the hexagon's center, then a 7 yd ring turned 30 degrees ([derived]; all on the hall's floor, none in a
    // prop). Past the last spot new bodies cycle from the first ring spot again.
    inline constexpr std::size_t kHallBodyCount = 6;
    inline constexpr std::array<Vec2, 13> kBodySpots{ {
        { 157.64f, 110.06f }, { 155.17f, 112.54f }, { 151.79f, 111.63f }, { 150.88f, 108.25f }, { 153.36f, 105.78f },
        { 156.74f, 106.68f },
        { 154.263f, 109.159f },
        { 160.325f, 112.659f }, { 154.263f, 116.159f }, { 148.201f, 112.659f }, { 148.201f, 105.659f },
        { 154.263f, 102.159f }, { 160.325f, 105.659f },
    } };
    inline constexpr std::size_t kFirstCycleSpot = kHallBodyCount;

    // The spot of the n-th body (0-based: the six hall bodies first), cycling past the list.
    constexpr Vec2 BodySpot(std::size_t n)
    {
        if (n < kBodySpots.size())
            return kBodySpots[n];
        std::size_t const cycle = kBodySpots.size() - kFirstCycleSpot;
        return kBodySpots[kFirstCycleSpot + (n - kBodySpots.size()) % cycle];
    }

    // The inmate looks of the six bodies (V _visuals.py DISPLAY_INMATES), one each, cycling.
    inline constexpr std::array<std::uint32_t, 5> kInmateDisplays{ { 2144, 2145, 2146, 2147, 2148 } };

    // ----------------------------------------------------------------------------------------------------------------
    // Raise counts
    // ----------------------------------------------------------------------------------------------------------------

    // Normal (SP DW1): one plus one per dead guard, at most four a raise and eight up at once.
    constexpr std::uint32_t NormalRaiseCount(std::uint32_t deadGuards, std::uint32_t liveRisen)
    {
        std::uint32_t const want = std::min(Tune::kRaiseBase + deadGuards, Tune::kRaiseCapNormal);
        std::uint32_t const room = liveRisen >= Tune::kUpCapNormal ? 0u : Tune::kUpCapNormal - liveRisen;
        return std::min(want, room);
    }

    // Heroic (ruling 20): every lying body plus one new (a dead guard's own body is among the lying ones and rises as a
    // Risen Stockade Guard), up to the technical ceiling on the live Risen. Returns how many may rise.
    constexpr std::uint32_t HeroicRaiseCount(std::uint32_t lyingBodies, std::uint32_t liveRisen)
    {
        std::uint32_t const want = lyingBodies + Tune::kHeroicNewBodies;
        std::uint32_t const room = liveRisen >= Tune::kHeroicLiveCeiling ? 0u : Tune::kHeroicLiveCeiling - liveRisen;
        return std::min(want, room);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Bodies
    // ----------------------------------------------------------------------------------------------------------------
    enum class BodyKind : std::uint8_t
    {
        Hall,       // one of the six hall bodies (a prop until its first raise), or a new body at BodySpot(n)
        Guard,      // a dead hostage (heroic: rises as a Risen Stockade Guard)
        Player,     // a dead player's body (heroic)
    };

    struct BodyView
    {
        BodyKind kind = BodyKind::Hall;
        Vec2 at;
        bool lying = true;          // not standing as a live Risen now
        bool raisedBefore = false;  // it stood as a Risen this pull (a Hall body that did not is still a prop)
    };

    // Heroic "every body in the room": a Risen slain this pull, a dead guard, a dead player's body. A hall prop that
    // never rose is not one of them; it is the "one more body" a raise adds (R-1-A M1: all six props are not the
    // first raise).
    constexpr bool HeroicLying(BodyView const& b)
    {
        return b.lying && (b.kind != BodyKind::Hall || b.raisedBefore);
    }

    inline std::uint32_t HeroicLyingCount(std::vector<BodyView> const& bodies)
    {
        return std::uint32_t(std::count_if(bodies.begin(), bodies.end(), [](BodyView const& b)
        {
            return HeroicLying(b);
        }));
    }

    // Normal: the `count` lying inmate bodies farthest from the guards' corner (the walk keeps the window), the hall's
    // never-raised bodies and slain Risen alike; guards and players never rise on normal. Indexes into `bodies`.
    inline std::vector<std::size_t> PickNormalBodies(std::vector<BodyView> const& bodies, std::uint32_t count,
        Vec2 corner = kGuardCorner)
    {
        std::vector<std::size_t> lying;
        for (std::size_t i = 0; i < bodies.size(); ++i)
            if (bodies[i].lying && bodies[i].kind == BodyKind::Hall)
                lying.push_back(i);
        std::stable_sort(lying.begin(), lying.end(), [&bodies, corner](std::size_t a, std::size_t b)
        {
            return DungeonKit::Distance(bodies[a].at, corner) > DungeonKit::Distance(bodies[b].at, corner);
        });
        if (lying.size() > count)
            lying.resize(count);
        return lying;
    }

    // Heroic: every HeroicLying body in book order (the oldest first), then the new ones from the hall props that
    // never rose (index order), cut to `count` (HeroicRaiseCount: the lying ones plus one, or the ceiling). Fewer
    // than `count` back: the caller adds a body at the next spot for each one missing.
    inline std::vector<std::size_t> PickHeroicBodies(std::vector<BodyView> const& bodies, std::uint32_t count)
    {
        std::vector<std::size_t> picks;
        for (std::size_t i = 0; i < bodies.size() && picks.size() < count; ++i)
            if (HeroicLying(bodies[i]))
                picks.push_back(i);
        for (std::size_t i = 0; i < bodies.size() && picks.size() < count; ++i)
            if (bodies[i].lying && !HeroicLying(bodies[i]))
                picks.push_back(i);
        return picks;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Guards (rule 43: a different guard each while it can; SP "the nearest living guard")
    // ----------------------------------------------------------------------------------------------------------------
    struct GuardView
    {
        Vec2 at;
        std::uint32_t held = 0;     // live Risen walking to or gnawing him now
    };

    // The guard for a Risen at `from`: the fewest held, then the nearest; nullopt with no living guard (DW5).
    inline std::optional<std::size_t> AssignGuard(std::vector<GuardView> const& guards, Vec2 from)
    {
        std::optional<std::size_t> best;
        for (std::size_t i = 0; i < guards.size(); ++i)
        {
            if (!best)
            {
                best = i;
                continue;
            }
            GuardView const& g = guards[i];
            GuardView const& b = guards[*best];
            if (g.held < b.held
                || (g.held == b.held && DungeonKit::Distance(g.at, from) < DungeonKit::Distance(b.at, from)))
                best = i;
        }
        return best;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Small rules
    // ----------------------------------------------------------------------------------------------------------------

    // DW6: the cloud's fear never lands on the same player twice within 6 s.
    constexpr bool CloudFearAllowed(std::optional<std::uint64_t> lastFearMs, std::uint64_t nowMs)
    {
        return !lastFearMs || nowMs >= *lastFearMs + Tune::kCloudRefearMs;
    }

    // The flask's flight time to a body `distanceYd` away.
    constexpr std::uint32_t VialFlightMs(float distanceYd)
    {
        float const ms = distanceYd / Tune::kVialSpeedYdPerS * 1000.f;
        if (ms <= float(Tune::kVialMinFlightMs))
            return Tune::kVialMinFlightMs;
        if (ms >= float(Tune::kVialMaxFlightMs))
            return Tune::kVialMaxFlightMs;
        return std::uint32_t(ms);
    }

    // The Devouring Plague's tick in hundredths of the reference row (dextren_ward.py declares the same).
    constexpr std::uint32_t PlagueTickHundredths(bool heroic)
    {
        return std::uint32_t(Tune::kPlagueTotalPct(heroic) * 100.f / float(Tune::kPlagueTicks) + 0.5f);
    }

    // The Gnaw is complete: the channel ran its time (it may have ended in the engine a tick before our clock).
    constexpr bool GnawComplete(std::uint32_t elapsedMs, std::uint32_t gnawMs)
    {
        return elapsedMs + Tune::kGnawCompleteSlackMs >= gnawMs;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The fight's clock (start to start; a due beat stays due behind a cast bar)
    // ----------------------------------------------------------------------------------------------------------------
    class BeatClock
    {
    public:
        void Start(std::uint64_t nowMs, std::uint32_t inMs)
        {
            _on = true;
            _dueMs = nowMs + inMs;
        }

        void Stop() { _on = false; }
        bool On() const { return _on; }
        std::uint64_t DueMs() const { return _dueMs; }
        bool Due(std::uint64_t nowMs) const { return _on && nowMs >= _dueMs; }

        // It fired: the next one `everyMs` after this one's due time, never sooner than half a period from now (rule
        // 11: no beat starves another).
        void Fired(std::uint64_t nowMs, std::uint32_t everyMs)
        {
            _dueMs = std::max<std::uint64_t>(_dueMs + everyMs, nowMs + everyMs / 2);
        }

    private:
        bool _on = false;
        std::uint64_t _dueMs = 0;
    };
}

#endif
