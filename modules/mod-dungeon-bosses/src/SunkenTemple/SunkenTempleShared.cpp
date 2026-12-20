/*
 * mod-dungeon-bosses, Sunken Temple: SunkenTempleShared.h's engine glue (WP-S0; handoff section 3.2, section 3.11 P3,
 * P4, P7). Pure rules: SunkenTempleRework.h. Mirrored stock code (AGENTS.md credit rule): none; the shapes follow
 * this repo's Maraudon skeleton (MaraudonShared.cpp) and the shared kit (PushAlong, JumpTo).
 */

#include "SunkenTempleShared.h"
#include "AvatarOfHakkarLogic.h"
#include "Creature.h"
#include "CreatureAIImpl.h"
#include "GameTime.h"
#include "InstanceScript.h"
#include "Map.h"
#include "Player.h"
#include "StringFormat.h"
#include "Unit.h"
#include "WorldSession.h"
#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

using namespace SunkenTempleRework;

namespace SunkenTempleRework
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

    void LogSummary(Creature* boss, char const* bossKey, std::string const& counters)
    {
        uint32 const pct = boss ? uint32(std::lround(boss->GetHealthPct())) : 0;
        DungeonKit::LogMechanic(kLogDungeon, bossKey, "summary", Acore::StringFormat("hp={} {}", pct, counters));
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

    InstanceScript* SunkInstance(WorldObject const* o)
    {
        if (!o || o->GetMapId() != kMapSunkenTemple || !InstanceHasScript(o, kInstanceScriptName))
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
        rule.nonTank = false;       // rule 16: the tank is a random player unless the spec says otherwise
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

    bool FillEgg(Player* player)
    {
        namespace Egg = AvatarOfHakkar::Egg;
        if (!player || !Egg::FillsEgg(player->GetQuestStatus(Egg::QUEST_GOD_HAKKAR) == QUEST_STATUS_INCOMPLETE,
            player->HasItemCount(Egg::ITEM_EGG, 1, false), player->HasItemCount(Egg::ITEM_FILLED_EGG, 1, true)))
            return false;
        player->DestroyItemCount(Egg::ITEM_EGG, 1, true);
        if (player->AddItem(Egg::ITEM_FILLED_EGG, 1))
            return true;
        player->AddItem(Egg::ITEM_EGG, 1);
        return false;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // P3
    // ----------------------------------------------------------------------------------------------------------------
    std::vector<Vec2> FloorPolygon(uint32 slot)
    {
        return SoleFloorPolygon(ArenaFor(slot));
    }

    DungeonKit::EdgePushResult ThrowFrom(Unit* unit, Vec2 from, float yd, std::span<Vec2 const> floor,
        float onPointBearing, DungeonKit::EdgePushOptions const& options)
    {
        if (!unit || !unit->IsInWorld() || !unit->IsAlive())
            return {};

        Vec2 const at{ unit->GetPositionX(), unit->GetPositionY() };
        return DungeonKit::PushAlong(unit, floor, ThrowBearing(from, at, onPointBearing), yd, options);
    }

    bool GripTo(Unit* unit, Position const& dest, uint32 flightMs, uint32 lookSpell, Unit* lookCaster)
    {
        if (!unit || !unit->IsInWorld() || !unit->IsAlive())
            return false;

        float const distance = unit->GetExactDist2d(dest.GetPositionX(), dest.GetPositionY());
        DungeonKit::JumpTo(unit, dest, DungeonKit::EdgeJumpSpeedXY(distance, flightMs), 0.f, lookSpell, lookCaster);
        return true;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // P4
    // ----------------------------------------------------------------------------------------------------------------
    namespace
    {
        uint64 NowMs()
        {
            return uint64(GameTime::GetGameTimeMS().count());
        }
    }

    BeatClock::BeatClock() : _beatAtMs(std::make_shared<uint64>(0))
    {
    }

    void BeatClock::SetNextBeat(uint32 inMs)
    {
        *_beatAtMs = NowMs() + std::max<uint64>(inMs, 1);
    }

    void BeatClock::Clear()
    {
        *_beatAtMs = 0;
    }

    bool BeatClock::DueWithin(uint32 windowMs) const
    {
        return BeatDueWithin(NowMs(), *_beatAtMs, windowMs);
    }

    uint32 BeatClock::MsToBeat() const
    {
        return SunkenTempleRework::MsToBeat(NowMs(), *_beatAtMs);
    }

    BossMechanics::Condition BeatClock::HeldUntilWithin(uint32 windowMs) const
    {
        std::shared_ptr<uint64> const beat = _beatAtMs;
        return BossMechanics::Condition::Custom([beat, windowMs](Unit const*)
        {
            return !BeatDueWithin(NowMs(), *beat, windowMs);
        });
    }
}

namespace SunkenTempleShared
{
    CleanSpot::CleanSpot(uint32 slot, float margin) : DungeonKit::CleanSpot(ArenaFor(slot), margin)
    {
    }

    CleanSpot::CleanSpot(Arena room, float margin) : DungeonKit::CleanSpot(std::move(room), margin)
    {
    }
}
