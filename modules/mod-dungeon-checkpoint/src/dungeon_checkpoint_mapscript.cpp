#include "ScriptMgr.h"
#include "Map.h"
#include "Player.h"
#include "dungeon_checkpoint_mgr.h"

class dungeon_checkpoint_mapscript : public AllMapScript
{
public:
    dungeon_checkpoint_mapscript() : AllMapScript("dungeon_checkpoint_mapscript",
        {
            ALLMAPHOOK_ON_PLAYER_ENTER_ALL,
            ALLMAPHOOK_ON_DESTROY_INSTANCE,
            ALLMAPHOOK_ON_MAP_UPDATE
        })
    {
    }

    void OnPlayerEnterAll(Map* map, Player* player) override
    {
        if (!sDungeonCheckpointMgr->IsEnabled())
            return;

        sDungeonCheckpointMgr->OnPlayerEnterMap(map);
        sDungeonCheckpointMgr->OnGhostEnterMap(map, player);
    }

    // Per map tick; the manager returns at once unless the map has "reached only" spots (see OnMapUpdate there) or
    // holds ghosts during its fights (RaiseGhosts).
    void OnMapUpdate(Map* map, uint32 diff) override
    {
        if (!sDungeonCheckpointMgr->IsEnabled())
            return;

        sDungeonCheckpointMgr->OnMapUpdate(map, diff);
        sDungeonCheckpointMgr->RaiseGhosts(map, diff);
    }

    void OnDestroyInstance(MapInstanced* /*mapInstanced*/, Map* map) override
    {
        sDungeonCheckpointMgr->OnInstanceDestroyed(map->GetInstanceId());
    }
};

void AddSC_dungeon_checkpoint_mapscript()
{
    new dungeon_checkpoint_mapscript();
}
