/*
 * mod-dungeon-bosses, Sunken Temple D5: the Avatar of Hakkar (8443), the stub WP-S0 pre-wired (handoff section 3.2):
 * the script name, the slot, the arena guard, NoAssist, the pull and death lines and `.dbtest sunk avatar info`. D5
 * fills it from the build spec and its digest (handoff section 3.5); the pure half is AvatarOfHakkarLogic.h.
 *
 *   slot      SLOT_AVATAR; ScriptName boss_avatar_of_hakkar_rework (bound by
 *             source/npcs/sunken_temple/avatar_of_hakkar.py)
 *   numbers   SunkenTempleRework::Health::kAvatar (section 3.6; HealthModifier::kAvatar)
 *   spells    kSpellsAvatar 223960-224059; creatures 302150-302159; GOs 301620-301622 (the start object)
 *   notes     summoned, never spawned (D5's start object at kAvatarFocus replaces the stock egg path; the stock spell
 *             script Awaken the Soulflayer is inert, S0); the instance tracks him by guid (GetGuidData(kGuidBossBase +
 *             SLOT_AVATAR)); his room is AvatarArena; immunity -325 kept
 */

#include "ArenaGuard.h"
#include "AvatarOfHakkarLogic.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "InstanceScript.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include "SunkenTempleRework.h"
#include "SunkenTempleShared.h"
#include "SunkenTempleTestCommand.h"

using namespace Acore::ChatCommands;
using namespace SunkenTempleRework;
using AvatarOfHakkar::kKey;

struct boss_avatar_of_hakkar_rework : public BossAI
{
    explicit boss_avatar_of_hakkar_rework(Creature* creature)
        : BossAI(creature, SLOT_AVATAR), _arena(ArenaFor(SLOT_AVATAR), LeashOptions(kKey))
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------
    void Reset() override
    {
        _Reset();
        Cleanup();
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup();      // a `.dbtest` firing out of combat may have left something behind
        _fightMs = 0;
        BossMechanics::EncounterOptions options;
        options.bossStateId = SLOT_AVATAR;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        OnBossPull(me, kKey);
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Cleanup();
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        LogFiring(me, kKey, "death", uint32(_fightMs), Acore::StringFormat("killer={}",
            killer ? killer->GetName() : "none"));
        Cleanup();
        BossAI::JustDied(killer);
    }

    void UpdateAI(uint32 diff) override
    {
        SunkenTempleRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        _fightMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading
        DoMeleeAttackIfReady();
    }

private:
    void Cleanup()
    {
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    uint64 _fightMs = 0;                    // ms since the pull: every timer of the fight
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest sunk avatar <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return SunkenTempleTest::ShowBossInfo(handler, AvatarOfHakkar::kEntry, SLOT_AVATAR);
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_avatar_of_hakkar_rework()
{
    RegisterDungeonReworkCreatureAI(boss_avatar_of_hakkar_rework, SunkenTempleRework::kInstanceScriptName);
    SunkenTempleTest::RegisterBoss(kKey, TestCommands());
}
