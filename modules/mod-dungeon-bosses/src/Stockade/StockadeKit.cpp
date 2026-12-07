/*
 * mod-dungeon-bosses, Stormwind Stockade: the Stockade skeleton's engine glue (StockadeKit.h).
 */

#include "StockadeKit.h"
#include "Creature.h"
#include "CreatureAIImpl.h"
#include "DungeonKit.h"
#include "InstanceScript.h"
#include "Map.h"
#include "StringFormat.h"
#include <utility>

namespace StockadeRework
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
        spec.playerSideOnly = kLeashPlayerSideOnly;
        spec.noPlayersMs = kLeashNoPlayersMs;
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
                    break;      // no Stockade arena is a frame box
            }
        }
        return bounds;
    }

    // A slot's room, Strict where FloorBoundsStrict says the party belongs on the floor (CLEAR1 DIAG cause 1).
    BossMechanics::SpotBounds FloorBoundsOf(uint32 slot)
    {
        BossMechanics::SpotBounds bounds = BoundsOf(ArenaFor(slot));
        if (FloorBoundsStrict(slot))
            bounds.Strict().InsideFirst();   // CLEAR2 DIAG: a bot with no clean spot takes one inside first
        return bounds;
    }

    BossMechanics::SpotBounds TargorrFloorBounds() { return FloorBoundsOf(BOSS_TARGORR); }
    BossMechanics::SpotBounds BruegalFloorBounds() { return FloorBoundsOf(BOSS_BRUEGAL); }
    BossMechanics::SpotBounds DextrenFloorBounds() { return FloorBoundsOf(BOSS_DEXTREN); }
    BossMechanics::SpotBounds KamFloorBounds() { return FloorBoundsOf(BOSS_KAM); }
    BossMechanics::SpotBounds HamhockFloorBounds() { return FloorBoundsOf(BOSS_HAMHOCK); }
    BossMechanics::SpotBounds BazilFloorBounds() { return FloorBoundsOf(BOSS_BAZIL); }

    InstanceScript* StockadeInstance(WorldObject const* o)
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

    uint32 RescuedMask(InstanceScript const* instance)
    {
        return instance ? (instance->GetData(DATA_RESCUED_MASK) & kMaskAll) : 0;
    }

    uint32 RescuedCountOf(InstanceScript const* instance)
    {
        return RescuedCount(RescuedMask(instance));
    }

    bool IsHardModeArmed(InstanceScript const* instance)
    {
        if (!instance || !instance->instance)
            return false;
        return HardModeArmed(instance->instance->IsHeroic(), instance->GetData(DATA_HARD_MODE),
            instance->GetData(DATA_HARD_MODE_VERDICT));
    }

    namespace
    {
        Creature* ByKey(InstanceScript* instance, uint32 key)
        {
            if (!instance || !instance->instance)
                return nullptr;
            ObjectGuid const guid = instance->GetGuidData(key);
            return guid ? instance->instance->GetCreature(guid) : nullptr;
        }
    }

    Creature* HostageGuard(InstanceScript* instance, uint32 bit)
    {
        return bit < kHostageCount ? ByKey(instance, kGuidHostageBase + bit) : nullptr;
    }

    std::array<Creature*, kGuardsPerTrio> TrioGuards(InstanceScript* instance, uint32 trio)
    {
        std::array<Creature*, kGuardsPerTrio> guards{};
        if (trio >= kTrioCount)
            return guards;
        for (uint32 guard = 0; guard < kGuardsPerTrio; ++guard)
            guards[guard] = HostageGuard(instance, HostageBit(trio, guard));
        return guards;
    }

    std::vector<Creature*> LivingTrioGuards(InstanceScript* instance, uint32 trio)
    {
        std::vector<Creature*> living;
        if (!instance || trio >= kTrioCount)
            return living;
        uint32 const live = instance->GetData(DATA_LIVE_TRIO_BASE + trio);
        std::array<Creature*, kGuardsPerTrio> const guards = TrioGuards(instance, trio);
        for (uint32 guard = 0; guard < kGuardsPerTrio; ++guard)
            if (guards[guard] && guards[guard]->IsAlive() && (live & (1u << guard)))
                living.push_back(guards[guard]);
        return living;
    }

    Creature* RescuedGuard(InstanceScript* instance, uint32 bit)
    {
        return bit < kHostageCount ? ByKey(instance, kGuidRescuedBase + bit) : nullptr;
    }

    uint32 HostageBitOf(InstanceScript* instance, Creature const* hostage)
    {
        if (!instance || !hostage)
            return kHostageCount;
        for (uint32 bit = 0; bit < kHostageCount; ++bit)
            if (instance->GetGuidData(kGuidHostageBase + bit) == hostage->GetGUID())
                return bit;
        return kHostageCount;
    }

    void ReportHostageLost(InstanceScript* instance, uint32 bit)
    {
        if (instance && bit < kHostageCount)
            instance->SetData(DATA_HOSTAGE_LOST, bit);
    }

    void ReleaseShackles(Creature* hostage)
    {
        if (!hostage || !hostage->IsAlive())
            return;
        hostage->RemoveAurasDueToSpell(SPELL_CHAINED);
        hostage->RemoveAurasDueToSpell(SPELL_SHACKLED);
        hostage->SetStandState(UNIT_STAND_STATE_STAND);
        hostage->CastSpell(hostage, SPELL_BROKEN_CHAINS, true);
    }

    void BindHostage(Creature* hostage, Unit* anchor)
    {
        if (!hostage || !hostage->IsAlive())
            return;
        if (hostage->GetReactState() != REACT_PASSIVE)
            hostage->SetReactState(REACT_PASSIVE);
        if (hostage->getStandState() != UNIT_STAND_STATE_KNEEL)
        {
            hostage->StopMoving();
            hostage->SetStandState(UNIT_STAND_STATE_KNEEL);
        }
        if (!hostage->HasAura(SPELL_SHACKLED))
            hostage->AddAura(SPELL_SHACKLED, hostage);
        if (anchor && anchor->IsAlive() && !hostage->HasAura(SPELL_CHAINED, anchor->GetGUID()))
            anchor->AddAura(SPELL_CHAINED, hostage);
    }
}
