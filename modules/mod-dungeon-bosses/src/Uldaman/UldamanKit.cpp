/*
 * mod-dungeon-bosses, Uldaman: the Uldaman skeleton's engine glue (UldamanKit.h).
 */

#include "UldamanKit.h"
#include "Creature.h"
#include "CreatureAIImpl.h"
#include "DungeonKit.h"
#include "InstanceScript.h"
#include "Map.h"
#include "StringFormat.h"
#include <utility>
#include <vector>

namespace UldamanRework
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
                    break;      // no Uldaman arena is a frame box
            }
        }
        return bounds;
    }

    BossMechanics::SpotBounds ReveloshFloorBounds() { return BoundsOf(ReveloshArena()); }
    BossMechanics::SpotBounds DwarvesFloorBounds() { return BoundsOf(DwarvesArena()); }
    BossMechanics::SpotBounds IronayaFloorBounds() { return BoundsOf(IronayaArena()); }
    BossMechanics::SpotBounds SentinelFloorBounds() { return BoundsOf(SentinelArena()); }
    BossMechanics::SpotBounds StoneKeeperFloorBounds() { return BoundsOf(StoneKeeperArena()); }
    BossMechanics::SpotBounds GalgannFloorBounds() { return BoundsOf(GalgannArena()); }
    BossMechanics::SpotBounds GrimlokFloorBounds() { return BoundsOf(GrimlokArena()); }
    BossMechanics::SpotBounds KeepersHallFloorBounds() { return BoundsOf(KeepersHallArena()); }
    BossMechanics::SpotBounds ArchaedasFloorBounds() { return BoundsOf(ArchaedasChamberArena()); }

    bool SameFloor(WorldObject const* a, WorldObject const* b)
    {
        if (!a || !b)
            return false;
        return UldamanRework::SameFloor(a->GetPositionZ(), b->GetPositionZ());
    }

    InstanceScript* UldamanInstance(WorldObject const* o)
    {
        if (!o || !InstanceHasScript(o, kInstanceScriptName))
            return nullptr;
        return o->GetInstanceScript();
    }

    uint32 SlotState(InstanceScript const* instance, uint32 slot)
    {
        if (!instance || slot >= kBossCount)
            return DungeonKit::State::NotStarted;
        return SettledSlotState(uint32(instance->GetBossState(slot)));
    }

    bool IsHardModeArmed(InstanceScript const* instance)
    {
        if (!instance || !instance->instance)
            return false;
        return HardModeArmed(instance->instance->IsHeroic(), instance->GetData(DATA_HARD_MODE),
            instance->GetData(DATA_HARD_MODE_VERDICT));
    }
}
