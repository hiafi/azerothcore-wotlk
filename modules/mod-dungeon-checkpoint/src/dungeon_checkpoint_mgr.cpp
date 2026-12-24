#include "dungeon_checkpoint_mgr.h"
#include "dungeon_checkpoint_pick.h"
#include "Chat.h"
#include "Config.h"
#include "Creature.h"
#include "DatabaseEnv.h"
#include "InstanceScript.h"
#include "Log.h"
#include "Map.h"
#include "Player.h"
#include "QueryResult.h"
#include "StringConvert.h"
#include "Tokenize.h"
#include "Timer.h"
#include <algorithm>

namespace
{
    // A comma-separated list of map ids; a token that is not one is skipped with an error.
    std::unordered_set<uint32> MapListOption(char const* key, char const* fallback)
    {
        std::unordered_set<uint32> out;
        std::string const maps = sConfigMgr->GetOption<std::string>(key, fallback);
        for (std::string_view token : Acore::Tokenize(maps, ',', false))
        {
            while (!token.empty() && token.front() == ' ')
                token.remove_prefix(1);
            while (!token.empty() && token.back() == ' ')
                token.remove_suffix(1);
            if (token.empty())
                continue;
            Optional<uint32> mapId = Acore::StringTo<uint32>(token);
            if (mapId)
                out.insert(*mapId);
            else
                LOG_ERROR("server.loading", "{}: '{}' is not a map id, skipped", key, token);
        }
        return out;
    }

    InstanceScript* InstanceOf(Map* map)
    {
        InstanceMap* const instance = map->ToInstanceMap();
        return instance ? instance->GetInstanceScript() : nullptr;
    }
}

DungeonCheckpointMgr* DungeonCheckpointMgr::instance()
{
    static DungeonCheckpointMgr instance;
    return &instance;
}

void DungeonCheckpointMgr::ProcessConfig(bool /*reload*/)
{
    _enabled = sConfigMgr->GetOption<bool>("DungeonCheckpoint.Enable", true);

    _sameFloorMaps = MapListOption("DungeonCheckpoint.SameFloorMaps", "109");
    _ghostFightMaps = MapListOption("DungeonCheckpoint.GhostDuringFightMaps", "409");

    _reachGates.clear();
    std::string const gates = sConfigMgr->GetOption<std::string>("DungeonCheckpoint.ReachAfterBoss", "409:9:8");
    for (std::string_view token : Acore::Tokenize(gates, ',', false))
    {
        DungeonCheckpointRelease::ReachGate gate;
        if (DungeonCheckpointRelease::ParseGate(token, gate))
            _reachGates.push_back(gate);
        else
            LOG_ERROR("server.loading", "DungeonCheckpoint.ReachAfterBoss: '{}' is not map:order:slot, skipped", token);
    }

    float const height = sConfigMgr->GetOption<float>("DungeonCheckpoint.SameFloorHeight", 18.0f);
    if (height >= 1.0f && height <= 100.0f)
        _sameFloorHeight = height;
    else
    {
        LOG_ERROR("server.loading", "DungeonCheckpoint.SameFloorHeight {} is outside 1-100, using 18", height);
        _sameFloorHeight = 18.0f;
    }
}

void DungeonCheckpointMgr::LoadLocationsFromDB()
{
    uint32 oldMSTime = getMSTime();

    _locationsByMap.clear();
    _reachMaps.clear();

    // Fields: 0 map_id, 1 creature_entry, 2 location_index, 3 checkpoint_order, 4-7 position_x/y/z and orientation,
    // 8 reach_radius (u_dungeon_checkpoint_2026_11_17_01.sql), 9 reach_advances
    // (u_dungeon_checkpoint_2026_11_27_01.sql); the boot fails to load any row without either.
    QueryResult result = WorldDatabase.Query("SELECT map_id, creature_entry, location_index, checkpoint_order, "
        "position_x, position_y, position_z, orientation, reach_radius, reach_advances "
        "FROM dungeon_checkpoint_location");
    if (!result)
    {
        LOG_INFO("server.loading", ">> Loaded 0 dungeon checkpoint locations. Table is empty!");
        return;
    }

    uint32 count = 0;
    do
    {
        Field* fields = result->Fetch();

        uint32 mapId = fields[0].Get<uint32>();

        DungeonCheckpointLocation location;
        location.creatureEntry = fields[1].Get<uint32>();
        location.locationIndex = fields[2].Get<uint8>();
        location.checkpointOrder = fields[3].Get<uint8>();
        location.loc = WorldLocation(mapId, fields[4].Get<float>(), fields[5].Get<float>(), fields[6].Get<float>(),
            fields[7].Get<float>());
        location.reachRadius = fields[8].Get<float>();
        location.reachAdvances = fields[9].Get<uint8>() != 0;

        if (location.reachAdvances && location.reachRadius <= 0.0f)
        {
            LOG_ERROR("sql.sql", "dungeon_checkpoint_location map {} creature {} index {} has reach_advances without a "
                "reach_radius; the flag is ignored", mapId, location.creatureEntry, location.locationIndex);
            location.reachAdvances = false;
        }

        if (location.reachRadius > 0.0f)
            _reachMaps.insert(mapId);

        _locationsByMap[mapId].push_back(location);
        ++count;
    } while (result->NextRow());

    for (auto& [mapId, locations] : _locationsByMap)
    {
        std::sort(locations.begin(), locations.end(), [](DungeonCheckpointLocation const& a, DungeonCheckpointLocation const& b)
        {
            return a.checkpointOrder < b.checkpointOrder;
        });
    }

    LOG_INFO("server.loading", ">> Loaded {} dungeon checkpoint locations for {} dungeon(s) in {} ms", count, _locationsByMap.size(), GetMSTimeDiffToNow(oldMSTime));
}

void DungeonCheckpointMgr::Update(uint32 diff)
{
    static constexpr uint32 PRUNE_INTERVAL = 10 * 60 * 1000; // 10 minutes

    _pruneTimer += diff;
    if (_pruneTimer < PRUNE_INTERVAL)
        return;

    _pruneTimer = 0;

    // Backstop for OnInstanceReset - catches anything that slipped past it.
    PruneOrphanedState(false);
}

void DungeonCheckpointMgr::PruneOrphanedState(bool sync)
{
    // Persisted checkpoint rows outlive the in-memory cache (they belong to the instance save,
    // not the map's lifetime in memory) - sweep out any left behind by an instance that has
    // since reset/expired.
    static constexpr char const* PRUNE_SQL =
        "DELETE FROM dungeon_checkpoint_instance WHERE instance_id NOT IN (SELECT id FROM instance)";
    static constexpr char const* PRUNE_REACHED_SQL =
        "DELETE FROM dungeon_checkpoint_reached WHERE instance_id NOT IN (SELECT id FROM instance)";

    if (sync)
    {
        CharacterDatabase.DirectExecute(PRUNE_SQL);
        CharacterDatabase.DirectExecute(PRUNE_REACHED_SQL);
    }
    else
    {
        CharacterDatabase.Execute(PRUNE_SQL);
        CharacterDatabase.Execute(PRUNE_REACHED_SQL);
    }
}

DungeonCheckpointState* DungeonCheckpointMgr::GetOrLoadState(uint32 instanceId, uint32 mapId)
{
    auto itr = _stateByInstance.find(instanceId);
    if (itr != _stateByInstance.end())
        return &itr->second;

    // Recover state persisted before a worldserver restart. Matching map_id too means a stale row
    // from a different dungeon that once held this (reused) instance id is never applied here.
    QueryResult result = CharacterDatabase.Query(
        "SELECT position_x, position_y, position_z, orientation, checkpoint_order FROM dungeon_checkpoint_instance "
        "WHERE instance_id = {} AND map_id = {}",
        instanceId, mapId);
    if (!result)
        return nullptr;

    Field* fields = result->Fetch();

    DungeonCheckpointState state;
    state.loc = WorldLocation(mapId, fields[0].Get<float>(), fields[1].Get<float>(), fields[2].Get<float>(), fields[3].Get<float>());
    state.checkpointOrder = fields[4].Get<uint8>();

    // The "reached only" spots this instance has already been near (only maps that have such spots).
    if (_reachMaps.count(mapId))
    {
        QueryResult reached = CharacterDatabase.Query(
            "SELECT checkpoint_order, location_index FROM dungeon_checkpoint_reached "
            "WHERE instance_id = {} AND map_id = {}",
            instanceId, mapId);
        if (reached)
        {
            do
            {
                Field* reachedFields = reached->Fetch();
                state.reached.insert((uint32(reachedFields[0].Get<uint8>()) << 8) | reachedFields[1].Get<uint8>());
            } while (reached->NextRow());
        }
    }

    return &_stateByInstance.emplace(instanceId, state).first->second;
}

void DungeonCheckpointMgr::SaveState(uint32 instanceId, uint32 mapId, DungeonCheckpointState const& state)
{
    // Advancing the checkpoint replaces the state wholesale - keep what the instance has already reached.
    DungeonCheckpointState& slot = _stateByInstance[instanceId];
    std::unordered_set<uint32> reached = std::move(slot.reached);
    slot = state;
    slot.reached = std::move(reached);

    CharacterDatabase.Execute(
        "REPLACE INTO dungeon_checkpoint_instance (instance_id, map_id, position_x, position_y, position_z, orientation, checkpoint_order) VALUES ({}, {}, {}, {}, {}, {}, {})",
        instanceId, mapId, state.loc.GetPositionX(), state.loc.GetPositionY(), state.loc.GetPositionZ(), state.loc.GetOrientation(), state.checkpointOrder);
}

void DungeonCheckpointMgr::OnPlayerEnterMap(Map* map)
{
    if (!map->IsDungeon())
        return;

    uint32 mapId = map->GetId();

    auto mapItr = _locationsByMap.find(mapId);
    if (mapItr == _locationsByMap.end())
        return; // this dungeon has no checkpoints configured - leave it untouched

    uint32 instanceId = map->GetInstanceId();
    if (GetOrLoadState(instanceId, mapId))
        return; // already have live or persisted state for this instance

    // Brand new instance - seed the entrance checkpoint, if one is configured for this dungeon.
    for (DungeonCheckpointLocation const& location : mapItr->second)
    {
        if (location.creatureEntry != 0 || location.reachRadius > 0.0f)
            continue; // a "reached only" spot is never the instance's starting checkpoint

        DungeonCheckpointState state;
        state.checkpointOrder = location.checkpointOrder;
        state.loc = location.loc;
        SaveState(instanceId, mapId, state);
        break;
    }
}

void DungeonCheckpointMgr::MarkReached(uint32 instanceId, uint32 mapId, DungeonCheckpointState& state,
    DungeonCheckpointLocation const& location)
{
    state.reached.insert(location.ReachKey());

    CharacterDatabase.Execute(
        "REPLACE INTO dungeon_checkpoint_reached (instance_id, map_id, checkpoint_order, location_index) "
        "VALUES ({}, {}, {}, {})",
        instanceId, mapId, location.checkpointOrder, location.locationIndex);
}

void DungeonCheckpointMgr::OnMapUpdate(Map* map, uint32 diff)
{
    if (_reachMaps.empty() || !map->IsDungeon() || !_reachMaps.count(map->GetId()))
        return;

    // Only live state: OnPlayerEnterMap() has cached it by the time anyone is in the instance, and a map update must
    // never turn into a blocking DB read.
    auto stateItr = _stateByInstance.find(map->GetInstanceId());
    if (stateItr == _stateByInstance.end())
        return;

    static constexpr uint32 REACH_CHECK_INTERVAL = 1000;

    DungeonCheckpointState& state = stateItr->second;
    state.reachTimer += diff;
    if (state.reachTimer < REACH_CHECK_INTERVAL)
        return;

    state.reachTimer = 0;

    auto mapItr = _locationsByMap.find(map->GetId());
    if (mapItr == _locationsByMap.end())
        return;

    for (DungeonCheckpointLocation const& location : mapItr->second)
    {
        if (location.reachRadius <= 0.0f || state.reached.count(location.ReachKey()))
            continue;

        // A spot named in DungeonCheckpoint.ReachAfterBoss does not count before its boss is DONE.
        int const gate = DungeonCheckpointRelease::GateSlot(_reachGates, map->GetId(), location.checkpointOrder);
        if (gate >= 0)
        {
            InstanceScript const* instance = InstanceOf(map);
            if (!instance || instance->GetBossState(uint32(gate)) != DONE)
                continue;
        }

        float radiusSq = location.reachRadius * location.reachRadius;
        for (MapReference const& ref : map->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (player && player->IsAlive() && location.loc.GetExactDistSq(*player) <= radiusSq)
            {
                MarkReached(map->GetInstanceId(), map->GetId(), state, location);
                if (location.reachAdvances)
                    Advance(map->GetInstanceId(), map->GetId(), &state, location);
                break;
            }
        }
    }
}

DungeonCheckpointRelease::Scene DungeonCheckpointMgr::SceneOf(Map* map) const
{
    DungeonCheckpointRelease::Scene scene;
    scene.listed = _ghostFightMaps.count(map->GetId()) != 0;
    if (!scene.listed)
        return scene;

    scene.raid = map->IsRaid();
    InstanceScript const* instance = InstanceOf(map);
    scene.fight = instance && instance->IsEncounterInProgress();
    return scene;
}

bool DungeonCheckpointMgr::HoldGhost(Player* player, WorldLocation const& checkpoint)
{
    if (!DungeonCheckpointRelease::HoldsGhost(SceneOf(player->GetMap())))
        return false;

    // Without a body there is nothing to walk back to and reclaim, for a player or a bot. A ghost saved this way loads
    // alive (Player::LoadCorpse), outside while the fight still runs (InstanceMap::CannotEnter).
    player->TeleportTo(checkpoint);
    player->SpawnCorpseBones();
    player->RemovePlayerFlag(PLAYER_FLAGS_IS_OUT_OF_BOUNDS);

    if (_heldGhosts.insert(player->GetGUID()).second)
        ChatHandler(player->GetSession()).SendSysMessage("You will return to life when the fight ends.");
    return true;
}

void DungeonCheckpointMgr::Raise(Player* player, WorldLocation const& checkpoint)
{
    player->TeleportTo(checkpoint);
    player->ResurrectPlayer(1.0f);
    player->SpawnCorpseBones();
    player->RemovePlayerFlag(PLAYER_FLAGS_IS_OUT_OF_BOUNDS);
    _heldGhosts.erase(player->GetGUID());
}

void DungeonCheckpointMgr::RaiseGhosts(Map* map, uint32 diff)
{
    if (!_ghostFightMaps.count(map->GetId()) || !map->IsRaid())
        return;

    auto stateItr = _stateByInstance.find(map->GetInstanceId());
    if (stateItr == _stateByInstance.end())
        return;

    static constexpr uint32 RAISE_CHECK_INTERVAL = 1000;

    DungeonCheckpointState& state = stateItr->second;
    state.raiseTimer += diff;
    if (state.raiseTimer < RAISE_CHECK_INTERVAL)
        return;

    state.raiseTimer = 0;

    if (!DungeonCheckpointRelease::RaisesGhosts(SceneOf(map)))
        return;

    // Read from the players, not from a list of releases: a ghost of a login or a reload is raised as well.
    std::vector<Player*> ghosts;
    for (MapReference const& ref : map->GetPlayers())
    {
        Player* player = ref.GetSource();
        if (player && player->IsInWorld() && player->HasPlayerFlag(PLAYER_FLAGS_GHOST) && player->m_InstanceValid
            && !player->IsBeingTeleported())
            ghosts.push_back(player);
    }

    for (Player* player : ghosts)
        if (WorldLocation const* checkpoint = GetRespawnLocation(map, *player))
            Raise(player, *checkpoint);
}

void DungeonCheckpointMgr::OnGhostEnterMap(Map* map, Player* player)
{
    if (_heldGhosts.empty() || _ghostFightMaps.count(map->GetId()) || !_heldGhosts.erase(player->GetGUID()))
        return;

    // It left the raid (the exit, a removal from the group, a bot's own trip to a graveyard) and has no body anywhere.
    if (player->HasPlayerFlag(PLAYER_FLAGS_GHOST) && !player->HasCorpse())
        player->ResurrectPlayer(0.5f);
}

void DungeonCheckpointMgr::OnBossDeath(Creature* boss)
{
    Map* map = boss->GetMap();
    if (!map->IsDungeon())
        return;

    uint32 mapId = map->GetId();

    auto mapItr = _locationsByMap.find(mapId);
    if (mapItr == _locationsByMap.end())
        return;

    DungeonCheckpointLocation const* location = nullptr;
    for (DungeonCheckpointLocation const& candidate : mapItr->second)
    {
        if (candidate.creatureEntry == boss->GetEntry())
        {
            location = &candidate;
            break;
        }
    }

    if (!location)
        return; // this creature isn't a checkpoint boss

    uint32 instanceId = map->GetInstanceId();
    Advance(instanceId, mapId, GetOrLoadState(instanceId, mapId), *location);
}

void DungeonCheckpointMgr::Advance(uint32 instanceId, uint32 mapId, DungeonCheckpointState const* state,
    DungeonCheckpointLocation const& location)
{
    if (state && state->checkpointOrder >= location.checkpointOrder)
        return; // already at or past this checkpoint

    DungeonCheckpointState newState;
    newState.checkpointOrder = location.checkpointOrder;
    newState.loc = location.loc;
    SaveState(instanceId, mapId, newState);
}

void DungeonCheckpointMgr::OnInstanceDestroyed(uint32 instanceId)
{
    _stateByInstance.erase(instanceId);
}

void DungeonCheckpointMgr::OnInstanceReset(uint32 instanceId)
{
    _stateByInstance.erase(instanceId);

    // Synchronous: GetOrLoadState() reads with a blocking query, so a queued async delete could
    // still lose the race against a new instance that immediately reuses this id.
    CharacterDatabase.DirectExecute("DELETE FROM dungeon_checkpoint_instance WHERE instance_id = {}", instanceId);
    CharacterDatabase.DirectExecute("DELETE FROM dungeon_checkpoint_reached WHERE instance_id = {}", instanceId);
}

WorldLocation const* DungeonCheckpointMgr::GetRespawnLocation(Map const* map, Position const& deathPos) const
{
    auto itr = _stateByInstance.find(map->GetInstanceId());
    if (itr == _stateByInstance.end())
        return nullptr;

    DungeonCheckpointState const& state = itr->second;

    auto mapItr = _locationsByMap.find(map->GetId());
    if (mapItr == _locationsByMap.end())
        return &state.loc; // locations table changed since this state was saved - use it as-is

    // Several spots can share one checkpoint (e.g. Scarlet Monastery's four wing entrances, all
    // on one map) - pick the one nearest where the player died, so they stay in their own wing.
    // On a DungeonCheckpoint.SameFloorMaps map, a spot within SameFloorHeight of the death's height wins
    // over a nearer one on another floor (plain nearest when no spot is on the death's floor).
    std::vector<WorldLocation const*> spots;
    std::vector<DungeonCheckpointPick::Spot> candidates;
    for (DungeonCheckpointLocation const& location : mapItr->second)
    {
        if (location.checkpointOrder != state.checkpointOrder)
            continue;

        // A "reached only" spot is skipped until a member of this instance has been near it.
        if (location.reachRadius > 0.0f && !state.reached.count(location.ReachKey()))
            continue;

        spots.push_back(&location.loc);
        candidates.push_back({ location.loc.GetPositionX(), location.loc.GetPositionY(),
            location.loc.GetPositionZ() });
    }

    float const band = _sameFloorMaps.count(map->GetId()) ? _sameFloorHeight : 0.0f;
    int const pick = DungeonCheckpointPick::Nearest(candidates,
        { deathPos.GetPositionX(), deathPos.GetPositionY(), deathPos.GetPositionZ() }, band);
    return pick >= 0 ? spots[pick] : &state.loc;
}
