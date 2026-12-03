/*
 * This file is part of the AzerothCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the
 * Free Software Foundation; either version 2 of the License, or (at your
 * option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#include "SimWorldBoss.h"

#if DPSSIM_WITH_WORLD_BOSSES
#include "Creature.h"
#include "Map.h"
#include "Player.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "WorldBossKit.h"
#include "WorldBossesRework.h"
#include <optional>

namespace
{
    WorldBossKit::OpenWorldBossAI* AiOf(Creature* boss)
    {
        return boss ? WorldBossKit::AIOf(boss) : nullptr;
    }
}

bool SimWorldBoss::Available()
{
    return true;
}

bool SimWorldBoss::BossOf(uint32 entry, uint32& mapId, std::string& key)
{
    WorldBossesRework::WorldBossInfo const* boss = WorldBossesRework::BossByEntry(entry);
    if (!boss)
        return false;
    mapId = boss->map;
    key = boss->key;
    return true;
}

bool SimWorldBoss::SpotOf(std::string const& name, Map const* map, uint32& entry, uint32& mapId, Position& spot)
{
    WorldBossesRework::WorldBossInfo const* boss = WorldBossesRework::BossByKey(name);
    if (!boss)
        return false;
    entry = boss->entry;
    mapId = boss->map;
    spot = WorldBossKit::TestSpot(*boss, map);
    return true;
}

Creature* SimWorldBoss::Summon(Map* map, uint32 entry, Position const& at, uint32 healthPct, uint32 countFloor,
    std::string& error)
{
    WorldBossesRework::WorldBossInfo const* boss = WorldBossesRework::BossByEntry(entry);
    if (!boss)
    {
        error = Acore::StringFormat("entry {} is not a world boss (6109 Azuregos, 12397 Lord Kazzak)", entry);
        return nullptr;
    }
    if (!map || map->GetId() != boss->map)
    {
        error = Acore::StringFormat("{} lives on map {}, the anchor is on map {}", boss->name, boss->map,
            map ? map->GetId() : 0);
        return nullptr;
    }
    if (!WorldBossKit::TestKnobs::ValidPct(healthPct))
    {
        error = Acore::StringFormat("health scale {} is outside 1-100", healthPct);
        return nullptr;
    }

    WorldBossKit::SummonOptions opt;
    opt.healthPct = healthPct;
    opt.countFloor = countFloor;
    Creature* summon = WorldBossKit::SummonBoss(map, *boss, at, opt);
    if (!summon)
        error = Acore::StringFormat("WorldBossKit::SummonBoss failed for {} (entry {}): no rework AI (ScriptName {} "
            "not bound in this world DB?) or the summon failed", boss->name, entry, boss->scriptName);
    return summon;
}

bool SimWorldBoss::Pull(Creature* boss, Player* who)
{
    WorldBossKit::OpenWorldBossAI* ai = AiOf(boss);
    if (!ai || !boss->IsAlive() || boss->IsInEvadeMode() || ai->InFight())
        return false;
    ai->PullNow(who);
    return true;
}

bool SimWorldBoss::ArmHealth(Creature* boss, uint32 pct)
{
    WorldBossKit::OpenWorldBossAI* ai = AiOf(boss);
    return ai && ai->SetTestHealthPct(pct);
}

bool SimWorldBoss::ArmCountFloor(Creature* boss, uint32 floor)
{
    WorldBossKit::OpenWorldBossAI* ai = AiOf(boss);
    if (!ai)
        return false;
    ai->SetTestCountFloor(floor);
    return true;
}

bool SimWorldBoss::ReadState(Creature const* boss, State& out)
{
    out = State();
    WorldBossKit::OpenWorldBossAI const* ai = boss ? WorldBossKit::AIOf(boss) : nullptr;
    if (!ai)
        return false;

    out.Valid = true;
    out.InFight = ai->InFight();
    out.Evading = boss->IsInEvadeMode();
    out.Alive = boss->IsAlive();
    out.Pulls = ai->PullCount();
    if (std::optional<WorldBossKit::FightEnd> const end = ai->LastEnd())
    {
        out.HasEnd = true;
        out.LastEnd = WorldBossKit::FightEndName(*end);
    }
    out.FightMs = ai->FightMs();
    out.FightDeaths = ai->FightDeaths();
    out.HeldCount = ai->Count().Held();
    out.ClampedCount = ai->Count().Clamped();
    out.HealthPct = ai->Knobs().healthPct;
    out.CountFloor = ai->Knobs().countFloor;
    return true;
}

void SimWorldBoss::EndAndDespawn(Creature* boss)
{
    if (!boss)
        return;
    if (WorldBossKit::OpenWorldBossAI* ai = AiOf(boss))
    {
        if (ai->InFight())
        {
            ai->MarkGmEnd();
            ai->EndFightNow(WorldBossKit::FightEnd::Gm);
        }
    }
    if (TempSummon* summon = boss->ToTempSummon())
        summon->UnSummon();
    else
        boss->DespawnOrUnsummon();
}

#else

bool SimWorldBoss::Available()
{
    return false;
}

bool SimWorldBoss::BossOf(uint32 /*entry*/, uint32& /*mapId*/, std::string& /*key*/)
{
    return false;
}

bool SimWorldBoss::SpotOf(std::string const& /*name*/, Map const* /*map*/, uint32& /*entry*/, uint32& /*mapId*/,
    Position& /*spot*/)
{
    return false;
}

Creature* SimWorldBoss::Summon(Map* /*map*/, uint32 /*entry*/, Position const& /*at*/, uint32 /*healthPct*/,
    uint32 /*countFloor*/, std::string& error)
{
    error = "this worldserver is built without mod-dungeon-bosses (the world boss kit)";
    return nullptr;
}

bool SimWorldBoss::Pull(Creature* /*boss*/, Player* /*who*/)
{
    return false;
}

bool SimWorldBoss::ArmHealth(Creature* /*boss*/, uint32 /*pct*/)
{
    return false;
}

bool SimWorldBoss::ArmCountFloor(Creature* /*boss*/, uint32 /*floor*/)
{
    return false;
}

bool SimWorldBoss::ReadState(Creature const* /*boss*/, State& out)
{
    out = State();
    return false;
}

void SimWorldBoss::EndAndDespawn(Creature* /*boss*/)
{
}

#endif
