// Host tests for the shared dungeon kit's raid count (T1 world bosses WP-KT-W, F3; handoff section 3.2.3 and 3.6):
// DungeonKitRaidCount.h (Clamp, Targets, LootItems, HealthFor, KeepPercent, Hold). Read, ApplyHealth and Update are
// engine code (syn.sh compiles them; the count line and the health are playtest items).
#include "DungeonKitRaidCount.h"
#include "check.h"
#include <cstdint>
#include <limits>

using namespace DungeonKit::RaidCount;

namespace
{
    std::uint32_t constexpr kAzuregosPerPlayer = 335000;
    std::uint32_t constexpr kKazzakPerPlayer = 198000;

    // Every handoff count from 1 to 45 players: the clamp, 1 per 5, 1 per 10, the loot and the health.
    void TestCounts()
    {
        struct Row
        {
            std::uint32_t players, clamped, per5, per10, loot;
        };
        Row const rows[] = {
            { 0, 10, 2, 1, 1 },     // not held: reads as 10 for scaling, 1 item
            { 1, 10, 2, 1, 1 },
            { 5, 10, 2, 1, 1 },
            { 9, 10, 2, 1, 1 },
            { 10, 10, 2, 1, 2 },
            { 15, 15, 3, 2, 3 },    // 1.5 rounds half up
            { 20, 20, 4, 2, 4 },
            { 25, 25, 5, 3, 5 },    // 2.5 rounds half up (handoff: 25 players, 1 per 10 = 3)
            { 30, 30, 6, 3, 6 },
            { 40, 40, 8, 4, 8 },
            { 45, 40, 8, 4, 9 },    // the loot is not clamped
        };
        for (Row const& r : rows)
        {
            CHECK(Clamp(r.players) == r.clamped);
            CHECK(Targets(r.players, 5) == r.per5);
            CHECK(Targets(r.players, 10) == r.per10);
            CHECK(LootItems(r.players) == r.loot);
            Hold h;
            h.Observe(r.players);
            CHECK(h.Held() == r.players && h.Clamped() == r.clamped);
            CHECK(h.Targets(5) == r.per5 && h.Targets(10) == r.per10 && h.Loot() == r.loot);
        }
        // Every count from 1 to 45: rounding half up, minimum 1, monotonic.
        for (std::uint32_t n = 1; n <= 45; ++n)
        {
            std::uint32_t const c = Clamp(n);
            CHECK(c >= kMinPlayers && c <= kMaxPlayers);
            for (std::uint32_t k : { 1u, 3u, 4u, 5u, 10u, 20u })
            {
                std::uint32_t const t = Targets(n, k);
                CHECK(t >= 1);
                // round half up: t - 0.5 <= c / k < t + 0.5, unless the minimum of 1 lifted it
                CHECK(t == 1 || 2 * c >= (2 * t - 1) * k);
                CHECK(2 * c < (2 * t + 1) * k);
                if (n > 1)
                    CHECK(t >= Targets(n - 1, k));
            }
            CHECK(LootItems(n) == (n < 10 ? 1 : n / 5));
        }
        // Edge: 1 per 0 reads as 1 target; 1 per 1 is the clamped count; 1 per 40 at 10 rounds 0.25 up to 1.
        CHECK(Targets(20, 0) == 1);
        CHECK(Targets(20, 1) == 20 && Targets(50, 1) == 40);
        CHECK(Targets(10, 40) == 1 && Targets(20, 40) == 1 && Targets(40, 40) == 1);
        CHECK(Targets(30, 20) == 2);                                    // 1.5 half up
    }

    // Section 3.6's health table: 335,000 and 198,000 per player at 10 / 20 / 30 / 40; below 10 reads as 10.
    void TestHealth()
    {
        CHECK(HealthFor(10, kAzuregosPerPlayer) == 3350000);
        CHECK(HealthFor(20, kAzuregosPerPlayer) == 6700000);
        CHECK(HealthFor(30, kAzuregosPerPlayer) == 10050000);
        CHECK(HealthFor(40, kAzuregosPerPlayer) == 13400000);
        CHECK(HealthFor(10, kKazzakPerPlayer) == 1980000);
        CHECK(HealthFor(20, kKazzakPerPlayer) == 3960000);
        CHECK(HealthFor(30, kKazzakPerPlayer) == 5940000);
        CHECK(HealthFor(40, kKazzakPerPlayer) == 7920000);
        CHECK(HealthFor(1, kKazzakPerPlayer) == 1980000 && HealthFor(0, kKazzakPerPlayer) == 1980000);
        CHECK(HealthFor(45, kKazzakPerPlayer) == 7920000);
        CHECK(HealthFor(20, 0) == 0);
        CHECK(HealthFor(40, std::numeric_limits<std::uint32_t>::max()) == std::numeric_limits<std::uint32_t>::max());

        // The percent is kept: full stays full, half stays half, 0 stays 0, a sliver stays alive.
        CHECK(KeepPercent(3350000, 3350000, 6700000) == 6700000);
        CHECK(KeepPercent(1675000, 3350000, 6700000) == 3350000);
        CHECK(KeepPercent(0, 3350000, 6700000) == 0);
        CHECK(KeepPercent(1, 3350000, 6700000) == 2);
        CHECK(KeepPercent(1, 6700000, 3350000) == 1);                   // a lower max keeps a living unit at 1
        CHECK(KeepPercent(500, 0, 1000) == 1000);                       // no old max: full
        CHECK(KeepPercent(2000, 1000, 1500) == 1500);                   // over the old max: full
    }

    // The hold only grows: a disconnect lowers the read, never the hold; a growth is reported once.
    void TestHoldGrowsOnly()
    {
        Hold h;
        CHECK(h.Held() == 0 && h.Clamped() == 10 && h.Loot() == 1);
        CHECK(h.Observe(12));
        CHECK(!h.Observe(12));                                          // no growth, no report
        CHECK(!h.Observe(8));                                           // a disconnect or a death
        CHECK(h.Held() == 12 && h.Raw() == 12);
        CHECK(!h.Observe(0));
        CHECK(h.Held() == 12);
        CHECK(h.Observe(13) && h.Held() == 13);
        h.Reset();
        CHECK(h.Held() == 0 && h.Floor() == 0);
        CHECK(!h.Observe(0));                                           // 0 is no growth
    }

    // Joins late: 5 at the pull, 20 a minute in, 30 later. Health follows the clamped count at the same percent;
    // the targets and the loot follow the hold.
    void TestJoinsLate()
    {
        Hold h;
        std::uint32_t maxHealth = 0;
        std::uint32_t health = 0;
        auto apply = [&](std::uint32_t perPlayer)
        {
            std::uint32_t const newMax = h.Health(perPlayer);
            health = maxHealth ? KeepPercent(health, maxHealth, newMax) : newMax;
            maxHealth = newMax;
        };

        // The pull at 5: scaled as 10, 1 item.
        h.Observe(5);
        apply(kAzuregosPerPlayer);
        CHECK(h.Held() == 5 && h.Clamped() == 10 && maxHealth == 3350000 && health == 3350000);
        CHECK(h.Targets(5) == 2 && h.Targets(10) == 1 && h.Loot() == 1);

        // The raid takes him to 60%, then 15 more join: 20 held.
        health = 2010000;
        for (std::uint32_t read : { 5u, 7u, 7u })                     // reads grow, nothing past 10 yet
        {
            bool const grew = h.Observe(read);
            if (grew)
                apply(kAzuregosPerPlayer);
        }
        CHECK(h.Held() == 7 && maxHealth == 3350000 && health == 2010000);   // still clamped to 10: same health
        CHECK(h.Observe(20));
        apply(kAzuregosPerPlayer);
        CHECK(maxHealth == 6700000 && health == 4020000);               // 60% kept
        CHECK(h.Targets(5) == 4 && h.Targets(10) == 2 && h.Loot() == 4);

        // Two disconnect: the read drops, the hold does not; nothing is lowered.
        CHECK(!h.Observe(18));
        CHECK(h.Held() == 20 && maxHealth == 6700000);

        // Ten more join at 50%: 30 held.
        health = 3350000;
        CHECK(h.Observe(30));
        apply(kAzuregosPerPlayer);
        CHECK(maxHealth == 10050000 && health == 5025000);
        CHECK(h.Targets(5) == 6 && h.Targets(10) == 3 && h.Loot() == 6);

        // 45 on the threat list: scaling stops at 40, the loot does not.
        CHECK(h.Observe(45));
        apply(kAzuregosPerPlayer);
        CHECK(h.Clamped() == 40 && maxHealth == 13400000 && h.Loot() == 9);
        CHECK(h.Targets(5) == 8 && h.Targets(10) == 4);
    }

    // `.wbtest count <n>`: a floor on the held count, for the scaling, the targets and the loot; it never lowers it.
    void TestFloor()
    {
        Hold h;
        h.Observe(3);
        CHECK(h.SetFloor(20));
        CHECK(h.Held() == 20 && h.Raw() == 3 && h.Floor() == 20);
        CHECK(h.Clamped() == 20 && h.Targets(10) == 2 && h.Loot() == 4);
        CHECK(!h.Observe(15));                                          // under the floor: no growth
        CHECK(h.Observe(25) && h.Held() == 25);                         // reads past the floor still grow it
        CHECK(!h.SetFloor(10));                                         // a lower floor lowers nothing
        CHECK(h.Held() == 25);
        CHECK(!h.SetFloor(0) && h.Held() == 25);
        h.Reset();
        CHECK(h.Held() == 0 && h.Floor() == 0);
    }
}

int main()
{
    TestCounts();
    TestHealth();
    TestHoldGrowsOnly();
    TestJoinsLate();
    TestFloor();
    return Report("kit_raid_count_test");
}
