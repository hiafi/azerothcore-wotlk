/*
 * mod-dungeon-bosses, the shared dungeon kit (Molten Core WP KT-MC, F14): the linked pull, promoted from Razorfen
 * Kraul (Ramtusk's band, which keeps its own copy). Whoever of a group is pulled first brings the others in at once,
 * on the same player, with no call for help and no range: the pull is the script's, not the proximity's.
 *
 * Call it from JustEngagedWith of every member (it does nothing for a partner already in the fight, so two members
 * linking each other never loop). A linked member still has to call SetAssistanceTimer(0) every tick, or the engine's
 * own call for help brings neighbors that are not in the group.
 *
 *     void JustEngagedWith(Unit* who) override
 *     {
 *         DungeonKit::LinkPull(ObjectAccessor::GetCreature(*me, _boss), who);
 *     }
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_LINK_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_LINK_H

#include "Define.h"
#include <vector>

class Creature;
class Unit;

namespace DungeonKit
{
    // `partner` attacks `who` when it can be pulled: alive, its AI up, not engaged, not walking home. A pet or a totem
    // pulls for its owner. True when it was pulled now.
    bool LinkPull(Creature* partner, Unit* who);
    // LinkPull on each (null entries skipped); how many were pulled now.
    uint32 LinkPull(std::vector<Creature*> const& partners, Unit* who);
}

#endif
