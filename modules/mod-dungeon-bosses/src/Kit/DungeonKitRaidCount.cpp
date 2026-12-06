/*
 * mod-dungeon-bosses, the shared dungeon kit: the raid count's engine part (DungeonKitRaidCount.h, T1 world bosses
 * WP-KT-W, handoff section 3.2.3; ReadMap: Zul'Gurub KT-R).
 */

#include "DungeonKitRaidCount.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitRaidLogic.h"
#include "Map.h"
#include "Player.h"
#include "StringFormat.h"
#include "ThreatManager.h"

namespace DungeonKit::RaidCount
{
    std::uint32_t Read(Creature const* me)
    {
        return me ? me->GetThreatMgr().GetThreatListPlayerCount() : 0;
    }

    std::uint32_t ReadMap(Creature const* me)
    {
        if (!me || !me->IsInWorld())
            return 0;
        std::vector<Raid::MapHead> heads;
        for (auto const& ref : me->GetMap()->GetPlayers())
            if (Player const* p = ref.GetSource())
                heads.push_back({ p->IsGameMaster(), p->IsSpectator(), p->IsAlive() });
        return Raid::CountMapHeads(heads);
    }

    std::uint32_t ApplyHealth(Creature* me, std::uint32_t maxHealth)
    {
        if (!me || !maxHealth || !me->IsAlive())
            return 0;
        std::uint32_t const oldMax = me->GetMaxHealth();
        std::uint32_t const health = me->GetHealth();
        me->SetCreateHealth(maxHealth);
        me->SetStatFlatModifier(UNIT_MOD_HEALTH, BASE_VALUE, float(maxHealth));
        me->UpdateMaxHealth();
        me->SetHealth(KeepPercent(health, oldMax, me->GetMaxHealth()));
        return me->GetMaxHealth();
    }

    bool Update(Hold& hold, Creature* me, std::uint32_t perPlayer, char const* logDungeon, char const* logBoss,
        bool force)
    {
        if (!me)
            return false;
        bool const grew = hold.Observe(Read(me));
        if (!grew && !force)
            return false;
        std::uint32_t const max = perPlayer ? ApplyHealth(me, hold.Health(perPlayer)) : me->GetMaxHealth();
        LogMechanic(logDungeon, logBoss, "count", Acore::StringFormat("held={} clamped={} health={}", hold.Held(),
            hold.Clamped(), max ? max : me->GetMaxHealth()));
        return grew;
    }
}
