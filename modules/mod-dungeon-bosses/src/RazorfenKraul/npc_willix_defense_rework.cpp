/*
 * mod-dungeon-bosses, Razorfen Kraul Q: Willix the Importer's defense (4508, spawn 87445, normal only; rulings 37
 * to 40, handoff section 4.Q). WP-S0's stub (section 3.2 item 7): the AI shell Q starts from. It is NOT registered yet:
 * Q binds 4508's ScriptName (its own SQL, its path 4508 and SpecialFlags 2 removed), and a registered but unbound name
 * logs "not assigned" at boot. Q registers it in AddSC_npc_willix_defense_rework() then.
 *
 * The contract with the instance (RazorfenKraulRework.h): Q reports DATA_WILLIX_DEFENSE (Idle -> Running -> Done |
 * Failed; Failed -> Idle | Running; WillixDefenseAdvance), saved; a defense never survives a reload (Running and Failed
 * load as Idle). `.dbtest kraul willix start` sends kActionWillixStart to his AI. The waves are a
 * RazorfenKraulKit::SummonSet (W15), arrivals by script take UNIT_STATE_IGNORE_PATHFINDING (W25), the gossip that
 * starts the defense lives in this AI (W16), and the hand-in is "on the spot" when the last wave dies (W32: sync the
 * quest ender on that DoAction, not a poll). Bots never start it (section 3.12).
 */

#include "Creature.h"
#include "InstanceScript.h"
#include "RazorfenKraulKit.h"
#include "RazorfenKraulRework.h"
#include "ScriptedCreature.h"

using namespace RazorfenKraulRework;

struct npc_willix_defense_rework : public ScriptedAI
{
    explicit npc_willix_defense_rework(Creature* creature)
        : ScriptedAI(creature), _instance(creature->GetInstanceScript())
    {
    }

    void DoAction(int32 action) override
    {
        if (action == kActionWillixStart && _instance)
            _instance->SetData(DATA_WILLIX_DEFENSE, WILLIX_RUNNING);    // Q: start the waves here
    }

    void UpdateAI(uint32 /*diff*/) override
    {
        RazorfenKraulRework::NoAssist(me);
        if (!UpdateVictim())
            return;
        DoMeleeAttackIfReady();
    }

private:
    InstanceScript* _instance;
};

void AddSC_npc_willix_defense_rework()
{
    // Q: RegisterDungeonReworkCreatureAI(npc_willix_defense_rework, RazorfenKraulRework::kInstanceScriptName); once
    // 4508's ScriptName is bound.
}
