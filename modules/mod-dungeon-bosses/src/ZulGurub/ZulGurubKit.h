/*
 * mod-dungeon-bosses, Zul'Gurub: the engine glue every Zul'Gurub file shares (WP-S0; HANDOFF section 3.1 "Shared ZG
 * files", section 3.2.5). Pure rules and ids are ZulGurubRework.h; this file reaches the engine.
 *
 *   ZgInstance          the instance script of a unit's map when it is this build's Zul'Gurub (map 309)
 *   SlotState           a slot's state, TO_BE_DECIDED read as NOT_STARTED
 *   IsHardModePull      the pull's latched verdict for a boss slot (a boss's RaidBossAI::IsHardModePull body)
 *   AspectMask          Hakkar's aspects in force (the mask, bit = Loa) and their count
 *   IsBotPlayer         a playerbot (no socket): never uses an altar (Df-9)
 *   UseAltar            the altar's offer and clean (the gossip, `.dbtest zg hardmode`): checks, the instance's flag,
 *                       the offering (500 shadow, the visual, the sound), one log line
 *   SummonEncounter     the one summon path of the Edge and Gahz'ranka (D7's lure, D8's brazier, `.dbtest zg summon`)
 *   GrantGodslayer      the title (CharTitles 178) to every player on the map (D10H at a five-aspect kill, Df-21)
 *
 * The scripts it registers (AddSC_zul_gurub_kit, one loader line): go_zg_altar (the five altars, bound by the S0 rev)
 * and spell_zg_blood_offering (the offering never kills; bound by apps/dbc-tools source/npcs/zul_gurub/instance.py).
 */

#ifndef MOD_DUNGEON_BOSSES_ZUL_GURUB_KIT_H
#define MOD_DUNGEON_BOSSES_ZUL_GURUB_KIT_H

#include "Define.h"
#include "ZulGurubRework.h"

class InstanceScript;
class Map;
class Player;
class WorldObject;

namespace ZulGurubKit
{
    // The instance script of `obj`'s map when it is Zul'Gurub (map 309) on this build's instance script; else nullptr.
    InstanceScript* ZgInstance(WorldObject const* obj);

    // A slot's state (DungeonKit::State), TO_BE_DECIDED read as NOT_STARTED; NOT_STARTED with no instance.
    uint32 SlotState(InstanceScript const* instance, uint32 slot);

    // The pull's hard mode verdict the instance latched when `slot` went IN_PROGRESS (ZulGurubRework.h PullArmed). A
    // boss's IsHardModePull() returns this (the frame reads it right after BossAI set IN_PROGRESS, and ANDs it with
    // heroic).
    bool IsHardModePull(WorldObject const* boss, uint32 slot);

    // Hakkar's aspects in force (bit = Loa; the GM override when set) and their count.
    uint32 AspectMask(InstanceScript const* instance);
    uint32 AspectCount(InstanceScript const* instance);

    // A playerbot: mod-playerbots builds every bot's WorldSession with no socket (the Gnomeregan console's rule).
    bool IsBotPlayer(Player const* player);

    // The altar of `priest` for `player`: `arm` offers (the offering: 500 shadow on the player, never lethal, the
    // visual and the sound), else cleans. The checks of ZulGurubRework.h AltarCheck, then the instance's own on the
    // Set. A refusal is a notification to the player (none for a bot). `altar` (may be null) plays the sound. `gm`
    // skips the player's own checks (bot, combat) and the offering itself (`.dbtest zg hardmode`). One log line.
    ZulGurubRework::AltarVerdict UseAltar(Player* player, ZulGurubRework::Priest const& priest, bool arm,
        WorldObject* altar, bool gm);

    // The summon path (Df-16, Df-36): kSummonEdge or kSummonGahzranka (| kSummonByGm). Answers the instance's
    // SummonVerdict (the instance summons and records it).
    ZulGurubRework::SummonVerdict SummonEncounter(InstanceScript* instance, uint32 what);

    // CharTitles 178 "Godslayer %s" to every player on `map`, alive or dead, bots included (Df-21). Returns how many
    // were granted (a player who has it already is not counted).
    uint32 GrantGodslayer(Map* map);
}

void AddSC_zul_gurub_kit();

#endif
