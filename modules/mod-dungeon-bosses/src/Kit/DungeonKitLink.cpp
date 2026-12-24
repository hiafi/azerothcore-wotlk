/*
 * mod-dungeon-bosses, the shared dungeon kit: the linked pull (DungeonKitLink.h; Molten Core WP KT-MC, F14).
 */

#include "DungeonKitLink.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "Player.h"
#include "Unit.h"

namespace DungeonKit
{
    bool LinkPull(Creature* partner, Unit* who)
    {
        if (!partner || !who || !partner->IsInWorld() || !partner->IsAlive() || !partner->IsAIEnabled
            || partner->IsEngaged() || partner->IsInEvadeMode())
            return false;
        Unit* target = who;
        if (!who->IsPlayer())
            if (Player* owner = who->GetCharmerOrOwnerPlayerOrPlayerItself())
                if (owner->IsAlive() && owner->IsInWorld() && owner->GetMap() == partner->GetMap())
                    target = owner;
        partner->AI()->AttackStart(target);
        return partner->IsEngaged();
    }

    uint32 LinkPull(std::vector<Creature*> const& partners, Unit* who)
    {
        uint32 pulled = 0;
        for (Creature* partner : partners)
            if (LinkPull(partner, who))
                ++pulled;
        return pulled;
    }
}
