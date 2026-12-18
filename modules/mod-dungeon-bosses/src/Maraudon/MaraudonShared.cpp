/*
 * mod-dungeon-bosses, Maraudon: MaraudonShared.h's engine glue (WP-S0; handoff section 3.2, section 3.11 P2, P10,
 * P11). Pure rules: MaraudonRework.h. Mirrored stock code (AGENTS.md credit rule): none; the shapes follow this repo's
 * Razorfen Downs skeleton (RazorfenDownsShared.cpp) and the shared kit (the floor probe as DungeonKitFields.cpp
 * PickFloorSpot's).
 */

#include "MaraudonShared.h"
#include "Creature.h"
#include "CreatureAIImpl.h"
#include "GridTerrainData.h"
#include "InstanceScript.h"
#include "Map.h"
#include "Player.h"
#include "StringFormat.h"
#include "WorldSession.h"
#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

using namespace MaraudonRework;

namespace MaraudonRework
{
    void NoAssist(Creature* me)
    {
        if (me)
            me->SetAssistanceTimer(0);
    }

    DungeonKit::ArenaGuardOptions LeashOptions(std::string const& boss)
    {
        DungeonKit::LeashSpec spec;
        spec.bossGraceMs = kLeashBossGraceMs;
        spec.noTargetInsideMs = kLeashNoTargetMs;
        spec.switchToInside = kLeashSwitchToInside;
        return DungeonKit::LeashPreset(std::string(kLogDungeon) + " " + boss + " arena", spec);
    }

    void OnBossPull(Creature* boss, char const* bossKey, bool hardMode)
    {
        if (!boss)
            return;

        DungeonKit::LogMechanic(kLogDungeon, bossKey, "pull", Acore::StringFormat("health={} heroic={} hardmode={}",
            boss->GetMaxHealth(), DungeonKit::IsHeroicMap(boss) ? 1 : 0, hardMode ? 1 : 0));
    }

    void LogFiring(Creature* boss, char const* bossKey, char const* mechanic, uint32 fightMs,
        std::string const& detail)
    {
        uint32 const pct = boss ? uint32(std::lround(boss->GetHealthPct())) : 0;
        std::string line = Acore::StringFormat("hp={} t={}", pct, fightMs / 1000);
        if (!detail.empty())
            line += " " + detail;
        DungeonKit::LogMechanic(kLogDungeon, bossKey, mechanic, line);
    }

    BossMechanics::SpotBounds BoundsOf(Arena const& arena)
    {
        BossMechanics::SpotBounds bounds;
        for (ArenaRegion const& region : arena.regions)
        {
            switch (region.kind)
            {
                case ArenaRegion::Kind::Polygon:
                {
                    std::vector<Position> points;
                    points.reserve(region.polygon.size());
                    for (Vec2 const& p : region.polygon)
                        points.emplace_back(p.x, p.y, 0.f);
                    bounds.Polygon(std::move(points), region.zMin, region.zMax);
                    break;
                }
                case ArenaRegion::Kind::Circle:
                    bounds.Circle(Position(region.center.x, region.center.y, 0.f), region.radius, region.zMin,
                        region.zMax);
                    break;
                default:
                    break;      // no frame rooms here; a WP's frame box cuts its own bounds
            }
        }
        return bounds;
    }

    BossMechanics::SpotBounds FloorBounds(uint32 slot)
    {
        return BoundsOf(ArenaFor(slot));
    }

    InstanceScript* MaraInstance(WorldObject const* o)
    {
        if (!o || o->GetMapId() != kMapMaraudon || !InstanceHasScript(o, kInstanceScriptName))
            return nullptr;

        return o->GetInstanceScript();
    }

    uint32 SlotState(InstanceScript const* instance, uint32 slot)
    {
        if (!instance || slot >= kBossCount)
            return DungeonKit::State::NotStarted;

        return SettledSlotState(uint32(instance->GetBossState(slot)));
    }

    DungeonKit::PickRule RandomPlayerRule(float maxRange)
    {
        DungeonKit::PickRule rule;
        rule.nonTank = false;       // rule 93: the tank is a random player unless the spec says otherwise
        rule.maxRange = maxRange;
        return rule;
    }

    Player* RandomPlayer(Creature* me, float maxRange)
    {
        return me ? DungeonKit::PickPlayer(me, RandomPlayerRule(maxRange)) : nullptr;
    }

    bool IsBotPlayer(Player const* player)
    {
        WorldSession* session = player ? player->GetSession() : nullptr;
        return !session || session->IsSocketClosed();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The floor filter
    // ----------------------------------------------------------------------------------------------------------------
    namespace
    {
        float constexpr kProbeUpYd = 3.f;           // the height search starts this far above zRef
        float constexpr kLiquidProbeHeight = 2.f;   // the collision height handed to the liquid query

        std::optional<float> ProbeFloor(WorldObject const* ref, FloorFilter const& filter, Vec2 p)
        {
            if (!ref || !ref->IsInWorld())
                return std::nullopt;
            float const h = ref->GetMapHeight(p.x, p.y, filter.zRef + kProbeUpYd);
            if (h <= INVALID_HEIGHT + 1.f || std::fabs(h - filter.zRef) > filter.zBand)
                return std::nullopt;
            if (!filter.room.Empty() && !filter.room.Contains(p, h))
                return std::nullopt;
            if (WadeDepth(ref, p.x, p.y, h) > filter.maxWadeYd)
                return std::nullopt;
            if (filter.reachable)
            {
                float x = p.x;
                float y = p.y;
                float z = h;
                if (!ref->GetMap()->CanReachPositionAndGetValidCoords(ref, x, y, z)
                    || DungeonKit::Distance(p, Vec2{ x, y }) > 1.f || std::fabs(z - h) > filter.zBand)
                    return std::nullopt;
            }
            return h;
        }
    }

    FloorFilter FloorFilterFor(uint32 slot, float zRef)
    {
        FloorFilter filter;
        filter.room = ArenaFor(slot);
        filter.zRef = zRef;
        return filter;
    }

    FloorFilter MeshlokFloorFilter(float zRef)
    {
        FloorFilter filter;
        filter.room = MeshlokArena();
        filter.zRef = zRef;
        return filter;
    }

    float WadeDepth(WorldObject const* ref, float x, float y, float floorZ)
    {
        if (!ref || !ref->IsInWorld())
            return 0.f;
        LiquidData const liquid = ref->GetMap()->GetLiquidData(ref->GetPhaseMask(), x, y, floorZ, kLiquidProbeHeight,
            {});
        if (liquid.Status == LIQUID_MAP_NO_WATER || liquid.Level <= INVALID_HEIGHT + 1.f)
            return 0.f;
        return std::max(0.f, liquid.Level - floorZ);
    }

    std::optional<Position> FloorAt(WorldObject const* ref, FloorFilter const& filter, Vec2 p)
    {
        std::optional<float> const z = ProbeFloor(ref, filter, p);
        if (!z)
            return std::nullopt;
        return DungeonKit::ToPosition(p, *z, 0.f);
    }

    std::optional<Position> SlideToFloor(WorldObject const* ref, FloorFilter const& filter, Vec2 center, Vec2 wanted)
    {
        std::optional<FloorCell> const cell = SlideInward(center, wanted,
            [ref, &filter](Vec2 p) { return ProbeFloor(ref, filter, p); }, filter.minFromCenterYd, filter.stepYd);
        if (!cell)
            return std::nullopt;
        return DungeonKit::ToPosition(cell->p, cell->z, DungeonKit::BearingTo(center, cell->p));
    }

    std::optional<Position> FloorAtBearing(WorldObject const* ref, FloorFilter const& filter, Vec2 center,
        float bearing, float distance)
    {
        return SlideToFloor(ref, filter, center, DungeonKit::Advance(center, bearing, distance));
    }
}

namespace MaraudonShared
{
    CleanSpot::CleanSpot(uint32 slot, float margin) : DungeonKit::CleanSpot(ArenaFor(slot), margin)
    {
    }

    CleanSpot::CleanSpot(Arena room, float margin) : DungeonKit::CleanSpot(std::move(room), margin)
    {
    }
}
