/*
 * mod-dungeon-bosses, Molten Core: the adds a boss owns by their database spawns (Garr, Gehennas), raised between two
 * pulls. The realms respawn dynamically: a corpse leaves the map after a while and its spawn then has no object, so
 * looking for the body alone would leave every early kill of a long pull down for two hours.
 *
 *   OnReset, UpdateIdle, OnPull   RaiseSpawns: safe to repeat, it asks once for each
 *   OnBeat                        a forced one appears up to 5 s later, maybe into the next pull: enlist who is new
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_SPAWNED_ADDS_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_SPAWNED_ADDS_H

#include "Creature.h"
#include "GameTime.h"
#include "Map.h"
#include "SpawnedAddsLogic.h"

namespace MoltenCoreRework
{
    // How often an idle boss looks after them.
    constexpr uint32 kRaisePollMs = 1000;

    // The spawn's creature: the living one before a corpse. nullptr: the map has neither.
    inline Creature* FindSpawn(Map* map, uint32 spawn, uint32 entry)
    {
        Creature* body = nullptr;
        auto const range = map->GetCreatureBySpawnIdStore().equal_range(spawn);
        for (auto it = range.first; it != range.second; ++it)
        {
            Creature* unit = it->second;
            if (!unit || unit->GetEntry() != entry || !unit->IsInWorld())
                continue;
            if (unit->IsAlive())
                return unit;
            body = unit;
        }
        return body;
    }

    // Every dead one of `spawns` is on its way back. How many were asked for now.
    template <typename Spawns>
    uint32 RaiseSpawns(Map* map, Spawns const& spawns, uint32 entry)
    {
        uint32 asked = 0;
        for (uint32 spawn : spawns)
        {
            Creature* unit = FindSpawn(map, spawn, entry);
            switch (NeedOf(unit != nullptr, unit && unit->IsAlive(), map->GetCreatureRespawnTime(spawn),
                GameTime::GetGameTime().count()))
            {
                case AddNeed::Raise:
                    unit->Respawn(true);
                    break;
                case AddNeed::Force:
                    map->ForceCreatureRespawn(spawn);
                    break;
                case AddNeed::None:
                    continue;
            }
            ++asked;
        }
        return asked;
    }
}

#endif
