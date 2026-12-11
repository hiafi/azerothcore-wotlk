/*
 * mod-dungeon-bosses, Razorfen Kraul: RazorfenKraulKit.h's engine glue (WP-S0; handoff section 3.2 item 6, section
 * 3.11). Pure rules: RazorfenKraulRework.h and RazorfenKraulKitLogic.h. Mirrored stock code (AGENTS.md credit rule):
 * none; the shapes follow this repo's Wailing Caverns and Stockade kits and the shared kit's Chaser. LaneCharge,
 * Walker, SummonSet and CleanSpot's body moved to src/Kit/DungeonKitLanes.cpp (Blackfathom Deeps KT-BFD F80).
 */

#include "RazorfenKraulKit.h"
#include "Creature.h"
#include "CreatureAIImpl.h"
#include "DungeonKit.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "Unit.h"
#include "WorldSession.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#include <vector>

using namespace RazorfenKraulRework;

namespace RazorfenKraulRework
{
    // ----------------------------------------------------------------------------------------------------------------
    // RazorfenKraulKit.h, the instance-side helpers
    // ----------------------------------------------------------------------------------------------------------------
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
                    break;      // no frame rooms here; a WP's frame box cuts its own bounds
            }
        }
        return bounds;
    }

    BossMechanics::SpotBounds FloorBounds(uint32 slot)
    {
        return BoundsOf(ArenaFor(slot));
    }

    InstanceScript* KraulInstance(WorldObject const* o)
    {
        if (!o || o->GetMapId() != kMapRazorfenKraul || !InstanceHasScript(o, kInstanceScriptName))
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
}

namespace RazorfenKraulKit
{
    // ----------------------------------------------------------------------------------------------------------------
    // CleanSpot (W23): the kit's filter (src/Kit/DungeonKitLanes.cpp) with the room of the slot. LaneCharge, Walker
    // and SummonSet moved to the shared kit with the same code (Blackfathom Deeps KT-BFD F80).
    // ----------------------------------------------------------------------------------------------------------------
    CleanSpot::CleanSpot(uint32 slot, float margin) : DungeonKit::CleanSpot(ArenaFor(slot), margin)
    {
    }
}
