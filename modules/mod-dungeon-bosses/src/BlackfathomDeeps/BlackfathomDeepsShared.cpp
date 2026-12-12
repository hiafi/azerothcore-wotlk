/*
 * mod-dungeon-bosses, Blackfathom Deeps: BlackfathomDeepsShared.h's engine glue (WP-S0; handoff section 3.2, section
 * 3.11). Pure rules: BlackfathomDeepsRework.h and BlackfathomDeepsSharedLogic.h. Mirrored stock code (AGENTS.md credit
 * rule): none; the shapes follow this repo's Razorfen Kraul kit (RazorfenKraulKit.cpp) and the shared kit.
 */

#include "BlackfathomDeepsShared.h"
#include "Creature.h"
#include "CreatureAIImpl.h"
#include "DungeonKit.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Pet.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "StringFormat.h"
#include "Unit.h"
#include "WorldSession.h"
#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

using namespace BlackfathomDeepsRework;

namespace BlackfathomDeepsRework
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

    InstanceScript* BfdInstance(WorldObject const* o)
    {
        if (!o || o->GetMapId() != kMapBlackfathomDeeps || !InstanceHasScript(o, kInstanceScriptName))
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

namespace BlackfathomDeepsShared
{
    // ----------------------------------------------------------------------------------------------------------------
    // CleanSpot (W23)
    // ----------------------------------------------------------------------------------------------------------------
    CleanSpot::CleanSpot(uint32 slot, float margin) : DungeonKit::CleanSpot(ArenaFor(slot), margin)
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // P2: WaterBoxWatch
    // ----------------------------------------------------------------------------------------------------------------
    bool WaterBoxWatch::InBox(Unit const* unit) const
    {
        return unit && unit->IsAlive() && InWater(_box, unit->GetPositionX(), unit->GetPositionY(),
            unit->GetPositionZ());
    }

    std::vector<InWaterBody> WaterBoxWatch::Update(WorldObject const* origin, uint32 diff)
    {
        std::vector<InWaterBody> out;
        Map* map = origin ? origin->GetMap() : nullptr;
        if (!map)
            return out;
        auto tick = [&](Unit* unit)
        {
            if (!unit || !unit->IsInWorld())
                return;
            bool const in = InBox(unit);
            uint32 const dwell = _ledger.Tick(unit->GetGUID().GetRawValue(), in, diff);
            if (in)
                out.push_back({ unit->GetGUID(), dwell });
        };
        for (auto const& ref : map->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (!player || player->IsGameMaster())
                continue;
            tick(player);
            if (_withPets)
                tick(player->GetPet());
        }
        return out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // P2: Fling
    // ----------------------------------------------------------------------------------------------------------------
    namespace
    {
        uint32 constexpr kFlingPointId = 47101;
        float constexpr kPetBesideYd = 2.f;

        bool Jump(Unit* who, float x, float y, float z, float speedXY, float speedZ)
        {
            if (!who || !who->IsInWorld() || !who->IsAlive())
                return false;
            who->GetMotionMaster()->MoveJump(x, y, z, speedXY, speedZ, kFlingPointId);
            // As DungeonKit::JumpTo: a scripted jump is no movement cheat (washes and Spat Back fling often).
            if (Player* player = who->ToPlayer())
                sScriptMgr->AnticheatSetUnderACKmount(player);
            return true;
        }
    }

    bool Fling(Unit* who, Point3 const& spot, float speedXY, float speedZ, PetSide petSide)
    {
        if (!Jump(who, spot.x, spot.y, spot.z, speedXY, speedZ))
            return false;
        if (Player* player = who->ToPlayer())
        {
            // The pet lands beside its owner, on the side away from where it came from: the throw's own heading (the
            // player still stands at the take-off), 2 yd past the spot (R-1-A m-2: it was 2 yd back toward the water).
            // PetSide::Back keeps it 2 yd toward the take-off (a throw off a rock into the water, RF-1 RF-n1).
            float const angle = std::atan2(spot.y - player->GetPositionY(), spot.x - player->GetPositionX());
            float const side = petSide == PetSide::Back ? -kPetBesideYd : kPetBesideYd;
            float const px = spot.x + side * std::cos(angle);
            float const py = spot.y + side * std::sin(angle);
            Jump(player->GetPet(), px, py, spot.z, speedXY, speedZ);
            if (Guardian* guardian = player->GetGuardianPet())
                if (guardian != player->GetPet())
                    Jump(guardian, px, py, spot.z, speedXY, speedZ);
        }
        return true;
    }

    std::optional<Point3> FlingToDrySpot(Unit* who, std::vector<Point3> const& drySpots, float minYd, float maxYd,
        std::vector<Point3>& taken, float spacingYd, float speedXY, float speedZ)
    {
        if (!who)
            return std::nullopt;
        Point3 const from{ who->GetPositionX(), who->GetPositionY(), who->GetPositionZ(), 0.f };
        std::optional<Point3> const spot = PickDrySpot(drySpots, from, minYd, maxYd, taken, spacingYd);
        if (!spot || !Fling(who, *spot, speedXY, speedZ))
            return std::nullopt;
        taken.push_back(*spot);
        return spot;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // P5: PublishAgeLadder
    // ----------------------------------------------------------------------------------------------------------------
    void PublishAgeLadder(Unit* owner, AgeLadder const& ladder, std::vector<uint64>& published,
        AgeLadderSpec const& spec)
    {
        if (!owner)
            return;
        std::vector<std::pair<uint64, int8>> const rows = ladder.Priorities(spec.top, spec.step, spec.floor);
        std::vector<uint64> const old = published;
        BossMechanics::Who const who = spec.who;
        Mechanic::EditDescriptor(owner, [old, rows, who](BossMechanics::Descriptor& d)
        {
            d.targets.erase(std::remove_if(d.targets.begin(), d.targets.end(),
                [&old](BossMechanics::TargetEntry const& e)
                {
                    return e.guid && std::find(old.begin(), old.end(), e.guid) != old.end();
                }), d.targets.end());
            for (auto const& [guid, priority] : rows)
                d.targets.push_back(BossMechanics::TargetEntry::ForUnit(guid, priority, who));
        });
        published.clear();
        for (auto const& row : rows)
            published.push_back(row.first);
    }
}
