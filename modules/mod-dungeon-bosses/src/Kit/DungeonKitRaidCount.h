/*
 * mod-dungeon-bosses, the shared dungeon kit (T1 world bosses WP-KT-W, handoff section 3.2.3, F3; ruling 50): the
 * raid count of a 10-40 player raid boss. Pure rules and the Hold state for boss Logic headers and host tests, plus
 * a thin engine part (Read, ApplyHealth, Update) defined in DungeonKitRaidCount.cpp. The header includes no engine
 * header, so host tests include it as is.
 *
 * The rules (SYS section 9; world bosses SPEC 136-144; handoff section 3.6, section 7 #5 A and #12 A):
 *   read      the boss's threat-list player count: bots counted (they are players), pets and guardians not, offline
 *             references not
 *   hold      held = max(held, read), polled every 1 s in combat: it only grows; a disconnect lowers the read, never
 *             the hold. Reset at the pull.
 *   clamp     scaling reads Clamp(held) = 10..40 (0, "not held", reads as 10)
 *   health    perPlayer x Clamp(held), carried at the same percent; it only grows inside a fight because the hold
 *             does
 *   targets   max(1, round(Clamp(held) / k)), round half up: 25 players at 1 per 10 = 3
 *   loot      max(1, floor(held / 5)) items, NOT clamped (1 at 5 players, 4 at 20, 8 at 40, 9 at 45)
 *
 * In a boss (the whole raid count contract):
 *
 *     DungeonKit::RaidCount::Hold _count;                             // reset with the fight state
 *
 *     void JustEngagedWith(Unit* who) override
 *     {
 *         _count.Reset();
 *         DungeonKit::RaidCount::Update(_count, me, kHealthPerPlayer, "world-bosses", "azuregos",
 *             true);                                                  // health at the pull
 *     }
 *     // every 1 s in combat:
 *     DungeonKit::RaidCount::Update(_count, me, kHealthPerPlayer, "world-bosses", "azuregos");
 *     uint32 const marks = _count.Targets(5);                         // 1 per 5: 2 at 10, 4 at 20, 8 at 40
 *     // JustDied:
 *     DungeonKit::AddDistinctLoot(me, kListRef, _count.Loot());       // DungeonKitLoot.h
 *
 * A test floor (`.wbtest count <n>`) is Hold::SetFloor: the held count reads at least n from then on, for the
 * scaling, the targets and the loot alike; Reset clears it. A test health scale goes into `perPlayer` (the caller's).
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_RAID_COUNT_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_RAID_COUNT_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

class Creature;

namespace DungeonKit::RaidCount
{
    constexpr std::uint32_t kMinPlayers = 10;
    constexpr std::uint32_t kMaxPlayers = 40;
    constexpr std::uint32_t kPlayersPerItem = 5;
    constexpr std::uint32_t kPollMs = 1000;            // the hold is polled every 1 s in combat

    // The held count clamped to 10..40 for scaling (0, "not held", reads as 10).
    constexpr std::uint32_t Clamp(std::uint32_t held)
    {
        return std::clamp<std::uint32_t>(held, kMinPlayers, kMaxPlayers);
    }

    // A "1 per k" count: max(1, round(Clamp(held) / k)), round half up. k = 0 reads as 1 target.
    constexpr std::uint32_t Targets(std::uint32_t held, std::uint32_t perK)
    {
        if (!perK)
            return 1;
        std::uint32_t const n = Clamp(held);
        return std::max<std::uint32_t>(1, (2 * n + perK) / (2 * perK));
    }

    // Items per kill: max(1, floor(held / 5)), the held count unclamped (section 7 #5 A).
    constexpr std::uint32_t LootItems(std::uint32_t held)
    {
        return std::max<std::uint32_t>(1, held / kPlayersPerItem);
    }

    // Max health at the held count: perPlayer x Clamp(held), saturating at uint32 max; 0 with perPlayer 0.
    constexpr std::uint32_t HealthFor(std::uint32_t held, std::uint32_t perPlayer)
    {
        std::uint64_t const v = std::uint64_t(perPlayer) * Clamp(held);
        return v > std::numeric_limits<std::uint32_t>::max() ? std::numeric_limits<std::uint32_t>::max()
            : static_cast<std::uint32_t>(v);
    }

    // Current health carried to a new max at the same percent: full stays full, 0 stays 0, a living unit keeps >= 1
    // (mod-dungeon-difficulties FlexMath::KeepPercent, the same rule).
    inline std::uint32_t KeepPercent(std::uint32_t health, std::uint32_t oldMax, std::uint32_t newMax)
    {
        if (!health)
            return 0;
        if (!oldMax || health >= oldMax)
            return newMax;
        double const v = std::round(double(health) * double(newMax) / double(oldMax));
        return std::clamp<std::uint32_t>(static_cast<std::uint32_t>(std::min(v, double(newMax))), 1,
            std::max<std::uint32_t>(newMax, 1));
    }

    // One fight's held count. Plain data: it lives in the boss's fight state and is reset with it.
    class Hold
    {
    public:
        // A new read (the threat-list player count). True when the held count grew.
        bool Observe(std::uint32_t read)
        {
            std::uint32_t const before = Held();
            _held = std::max(_held, read);
            return Held() > before;
        }

        // A test floor (`.wbtest count <n>`): the held count reads at least `floor`. True when the held count grew.
        // A floor never lowers the held count; SetFloor(0) removes the floor.
        bool SetFloor(std::uint32_t floor)
        {
            std::uint32_t const before = Held();
            _floor = floor;
            return Held() > before;
        }

        void Reset()
        {
            _held = 0;
            _floor = 0;
        }

        std::uint32_t Held() const { return std::max(_held, _floor); }     // unclamped: 0 when nothing read yet
        std::uint32_t Raw() const { return _held; }                        // the reads alone, without the floor
        std::uint32_t Floor() const { return _floor; }
        std::uint32_t Clamped() const { return Clamp(Held()); }
        std::uint32_t Targets(std::uint32_t perK) const { return RaidCount::Targets(Held(), perK); }
        std::uint32_t Loot() const { return LootItems(Held()); }
        std::uint32_t Health(std::uint32_t perPlayer) const { return HealthFor(Held(), perPlayer); }

    private:
        std::uint32_t _held = 0;
        std::uint32_t _floor = 0;
    };

    // --- Engine part (DungeonKitRaidCount.cpp; not for host tests) ----------------------------------------------

    // `me`'s threat-list player count (ThreatManager::GetThreatListPlayerCount: players and bots, online references
    // only). 0 for null.
    std::uint32_t Read(Creature const* me);

    // The instanced raid count (Zul'Gurub KT-R, section 7 #6 A): every non-GM, non-spectator player on `me`'s map,
    // alive or dead, bots in (DungeonKitRaidLogic.h CountMapHeads). Read once at the pull and held for the fight
    // (DungeonKit::RaidBossAI does it). 0 for null or a unit not in the world.
    std::uint32_t ReadMap(Creature const* me);

    // Sets `me`'s max health to `maxHealth` at the same health percent: create health and the UNIT_MOD_HEALTH base
    // value (so auras rebuild max health from it, the DD flex pattern), then UpdateMaxHealth. Nothing for null, a dead
    // unit or 0. Returns the max health after it (0 when nothing was done).
    std::uint32_t ApplyHealth(Creature* me, std::uint32_t maxHealth);

    // The 1 s poll: hold.Observe(Read(me)). When the held count grew (or `force`, for the pull and after a test
    // floor), sets max health to hold.Health(perPlayer) at the same percent (perPlayer 0: health untouched) and logs
    // one INFO line "<logDungeon> <logBoss> count held=<n> clamped=<c> health=<max>" (DungeonKit::LogMechanic,
    // module.dungeonbosses; the world bosses pass "world-bosses"). Returns true when the held count grew.
    bool Update(Hold& hold, Creature* me, std::uint32_t perPlayer, char const* logDungeon, char const* logBoss,
        bool force = false);
}

#endif
