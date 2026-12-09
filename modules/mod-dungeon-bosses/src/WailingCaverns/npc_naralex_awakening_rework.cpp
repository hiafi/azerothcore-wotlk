/*
 * mod-dungeon-bosses, Wailing Caverns D9: the reworked Naralex awakening's scene (s7 #13 A, rulings 2, 54, 55;
 * handoff section 3.5 D9 digest; NaralexAwakening.h is the contract with the instance, S0). The Disciple of Naralex
 * (3678, npc_disciple_of_naralex_rework) and Naralex (3679, npc_naralex_rework); Mutanus's fight is
 * boss_mutanus_the_devourer_rework.cpp. Replaces SmartAI 3678 rows 0-36, 3679 rows 0-1 and the action lists 367800 /
 * 367900 (the S0 rev drops them): no escort, no waves, no fly-off.
 *
 *   The instance (S0) owns Idle -> Flying -> Waiting (the Disciple's Owl Form flight to the ritual spot, its watchdog,
 *   the reload rule, his placing and Naralex's restore after a restart) and writes Done at Mutanus's DONE.
 *   This file owns Waiting -> Ritual -> Fight: the Waiting menu (5300061: option 0 "Wake him." while the hard mode flag
 *   is off; option 1 "Wake him all at once." on heroic at four Fragments, its confirm box, never to a bot: rule 34),
 *   the 10 s channel (219403, the 6271 copy) while he cannot be attacked, Naralex thrashing (his stock emotes 0 and 1),
 *   Mutanus summoned at his stop beside the bed and sent at the chamber's players (ACTION_EMERGE). The wipe is
 *   Mutanus's (he despawns and writes Waiting); the Disciple's look follows the state (his gossip back, attackable
 *   again). At Mutanus's death Naralex says his stock lines 3 to 5 and stays awake at his bed (normal: the Waking
 *   Naralex ender); heroic he takes Owl Form and leaves after his lines (S0's restore keeps him away).
 *
 * What the Disciple's AI keeps (NaralexAwakening.h): in Idle and Flying it never moves him or changes his flags; it
 * never evades him off the ritual spot and never despawns him; his stock group 0 is the instance's to say.
 */

#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "GossipDef.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MutanusLogic.h"
#include "NaralexAwakening.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "ScriptedGossip.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "WailingCavernsKit.h"
#include "WailingCavernsRework.h"
#include <algorithm>
#include <cmath>
#include <optional>
#include <string>

using namespace WailingCavernsRework;
using namespace WailingCavernsMutanus;

namespace
{
    char constexpr kKey[] = "awakening";

    uint32 constexpr kActionWake = GOSSIP_ACTION_INFO_DEF + 1;
    uint32 constexpr kActionWakeAll = GOSSIP_ACTION_INFO_DEF + 2;

    void LogScene(char const* mechanic, std::string const& detail = {})
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, detail);
    }

    // Mutanus's stop on the floor (rule 51: the vmap floor, never mesh z).
    Position StopOnFloor(Map* map)
    {
        float z = kMutanusStop.z;
        if (map)
        {
            float const h = map->GetHeight(kPhaseAwake, kMutanusStop.x, kMutanusStop.y, kMutanusStop.z + 3.f, true);
            if (h > INVALID_HEIGHT + 1.f && std::fabs(h - kMutanusStop.z) <= Tune::kFloorProbeYd)
                z = h;
        }
        return Position(kMutanusStop.x, kMutanusStop.y, z, kMutanusStop.o);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The Disciple of Naralex (3678): the gossip, the ritual, his look by the state
// ---------------------------------------------------------------------------------------------------------------------
struct npc_disciple_of_naralex_rework : public ScriptedAI
{
    explicit npc_disciple_of_naralex_rework(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        _pollMs = Tune::kStatePollMs;   // the look on the next tick
    }

    // Faction 35, never a fighter: he neither attacks nor chases.
    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }

    // Never evaded off the ritual spot by his own AI while the instance flies or places him (NaralexAwakening.h).
    void EnterEvadeMode(EvadeReason why) override
    {
        uint32 const state = AwakeningStateOf(me);
        if (state == AWAKE_FLYING || DiscipleAtRitualSpot(state))
        {
            me->CombatStop(true);
            return;
        }
        ScriptedAI::EnterEvadeMode(why);
    }

    void sGossipHello(Player* player) override
    {
        if (!player)
            return;
        uint32 const state = AwakeningStateOf(me);
        uint32 const menu = DiscipleMenu(state);
        player->PlayerTalkClass->ClearMenus();
        player->PlayerTalkClass->GetGossipMenu().SetMenuId(menu);
        uint32 text = kNpcTextWaiting;
        if (menu == kGossipMenuIdle)
            text = kNpcTextIdle;
        else if (menu == kGossipMenuDone)
            text = kNpcTextDone;
        else
        {
            WakeOptions const o = WakeOptionsFor(PlainWakeOfferedNow(me), HardModeOfferedNow(me),
                IsBotPlayer(player));
            if (o.plain)
                AddGossipItemFor(player, kGossipMenuWaiting, kGossipOptionWake, GOSSIP_SENDER_MAIN, kActionWake);
            if (o.all)
                AddGossipItemFor(player, kGossipMenuWaiting, kGossipOptionWakeAll, GOSSIP_SENDER_MAIN,
                    kActionWakeAll);
        }
        SendGossipMenuFor(player, text, me->GetGUID());
    }

    void sGossipSelect(Player* player, uint32 /*menuId*/, uint32 gossipListId) override
    {
        if (!player)
            return;
        uint32 const action = player->PlayerTalkClass->GetGossipOptionAction(gossipListId);
        CloseGossipMenuFor(player);
        if (action == kActionWake)
        {
            if (!PlainWakeOfferedNow(me))
            {
                LogScene("wake-refused", Acore::StringFormat("player={} (not offered now)", player->GetName()));
                return;
            }
            StartRitual(player, false, "gossip");
        }
        else if (action == kActionWakeAll)
        {
            // Rule 34: a bot never sees option 1; ArmHardModeAt refuses one anyway (and anyone in combat).
            if (IsBotPlayer(player) || !HardModeOfferedNow(me) || !ArmHardModeAt(player, me))
            {
                LogScene("wake-all-refused", Acore::StringFormat("player={} bot={}", player->GetName(),
                    IsBotPlayer(player) ? 1 : 0));
                return;
            }
            StartRitual(player, true, "gossip-all");
        }
    }

    void DoAction(int32 action) override
    {
        if (action == ACTION_TEST_RITUAL)
            StartRitual(nullptr, false, "gm");
    }

    void UpdateAI(uint32 diff) override
    {
        if (_ritual)
        {
            _ritualMs += diff;
            if (_ritualMs >= Tune::kRitualMs)
                FinishRitual();
        }
        _pollMs += diff;
        if (_pollMs < Tune::kStatePollMs)
            return;
        _pollMs = 0;
        uint32 const state = AwakeningStateOf(me);
        if (_ritual && state != AWAKE_RITUAL)
        {
            LogScene("ritual-cut", Acore::StringFormat("state={}", kAwakeningNames[std::min<uint32>(state,
                kAwakeningStateCount - 1)]));
            _ritual = false;
            me->RemoveAurasDueToSpell(SPELL_DISCIPLE_AWAKENING);
        }
        ApplyLook(state);
    }

private:
    // His look by the state (MutanusLogic.h DiscipleLookFor): the gossip off and unattackable while the ritual and the
    // fight run (never a way to lose the fight); back at a wipe; nothing touched while Idle or Flying.
    void ApplyLook(uint32 state)
    {
        DiscipleLook const look = DiscipleLookFor(state);
        if (!look.touch)
            return;
        if (look.attackable)
            me->RemoveUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
        else
            me->SetUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
        if (look.gossip)
            me->SetNpcFlag(UNIT_NPC_FLAG_GOSSIP);
        else
            me->RemoveNpcFlag(UNIT_NPC_FLAG_GOSSIP);
    }

    // Waiting -> Ritual: the 10 s channel (no waves, ruling 54).
    void StartRitual(Player* starter, bool all, char const* how)
    {
        uint32 const state = AwakeningStateOf(me);
        if (state != AWAKE_WAITING || _ritual)
        {
            LogScene("ritual-refused", Acore::StringFormat("how={} state={}", how,
                kAwakeningNames[std::min<uint32>(state, kAwakeningStateCount - 1)]));
            return;
        }
        if (!SetAwakeningState(me, AWAKE_RITUAL, how))
            return;
        _ritual = true;
        _ritualMs = 0;
        ApplyLook(AWAKE_RITUAL);
        Talk(SAY_DISCIPLE_RITUAL);
        if (Creature* naralex = FindNaralex(me))
        {
            me->SetFacingToObject(naralex);
            if (naralex->IsAlive() && naralex->IsAIEnabled)
                naralex->AI()->Talk(EMOTE_NARALEX_TOSSES);
        }
        me->CastSpell(me, SPELL_DISCIPLE_AWAKENING, true);
        LogScene("ritual", Acore::StringFormat("how={} by={} bot={} hardmode={} heroic={}", how,
            starter ? starter->GetName() : "-", starter && IsBotPlayer(starter) ? 1 : 0, all ? 1 : 0,
            DungeonKit::IsHeroicMap(me) ? 1 : 0));
    }

    // Ritual -> Fight: Mutanus tears out of the nightmare beside the bed (his stop, NM misfit 2).
    void FinishRitual()
    {
        _ritual = false;
        me->RemoveAurasDueToSpell(SPELL_DISCIPLE_AWAKENING);
        if (AwakeningStateOf(me) != AWAKE_RITUAL)
            return;     // a GM reset or the instance's backstop
        TempSummon* mutanus = me->SummonCreature(NPC_MUTANUS, StopOnFloor(me->GetMap()), TEMPSUMMON_MANUAL_DESPAWN);
        if (!mutanus)
        {
            LogScene("summon-failed", "Mutanus did not summon: back to Waiting");
            SetAwakeningState(me, AWAKE_WAITING, "summon-failed");
            return;
        }
        SetAwakeningState(me, AWAKE_FIGHT, "emerged");
        if (Creature* naralex = FindNaralex(me))
            if (naralex->IsAlive() && naralex->IsAIEnabled)
                naralex->AI()->Talk(EMOTE_NARALEX_WRITHES);
        LogScene("emerged", Acore::StringFormat("at=({:.1f}, {:.1f}, {:.1f})", mutanus->GetPositionX(),
            mutanus->GetPositionY(), mutanus->GetPositionZ()));
        if (mutanus->IsAIEnabled)
            mutanus->AI()->DoAction(ACTION_EMERGE);
    }

    uint32 _pollMs = 0;
    uint32 _ritualMs = 0;
    bool _ritual = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// Naralex (3679): asleep until Mutanus dies, then his stock lines 3 to 5 (367900's timing) and awake at his bed
// ---------------------------------------------------------------------------------------------------------------------
struct npc_naralex_rework : public ScriptedAI
{
    explicit npc_naralex_rework(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }

    void DoAction(int32 action) override
    {
        if (action != ACTION_NARALEX_WAKES || _scene)
            return;
        _scene = true;
        _sceneMs = 0;
        _step = 0;
        _heroic = DungeonKit::IsHeroicMap(me);
        me->SetStandState(UNIT_STAND_STATE_STAND);
        Talk(SAY_NARALEX_AWAKE);
        LogScene("naralex-wakes", Acore::StringFormat("heroic={}", _heroic ? 1 : 0));
    }

    void UpdateAI(uint32 diff) override
    {
        if (!_scene)
            return;
        _sceneMs += diff;
        if (_step == 0 && _sceneMs >= Tune::kDiscipleAwakeMs)
        {
            ++_step;
            if (Creature* disciple = FindDisciple(me))
                if (disciple->IsAlive() && disciple->IsAIEnabled)
                    disciple->AI()->Talk(SAY_DISCIPLE_AWAKE);
        }
        if (_step == 1 && _sceneMs >= Tune::kNaralexPulledMs)
        {
            ++_step;
            Talk(SAY_NARALEX_PULLED);
        }
        if (_step == 2 && _sceneMs >= Tune::kNaralexFarewellMs)
        {
            ++_step;
            Talk(SAY_NARALEX_FAREWELL);
            if (!_heroic)
            {
                _scene = false;     // normal: he stays awake at his bed (the Waking Naralex ender, s7 #32 A)
                LogScene("naralex-stays");
            }
        }
        if (_step == 3 && _heroic && _sceneMs >= Tune::kNaralexLeaveMs)
        {
            // Heroic: he leaves (S0's restore keeps him away after a restart: NaralexRestored ABSENT).
            ++_step;
            _scene = false;
            me->AddAura(SPELL_DISCIPLE_OWL_FORM, me);
            me->DespawnOrUnsummon(Milliseconds(1500), Seconds(Tune::kNaralexAwaySec));
            LogScene("naralex-leaves", "heroic");
        }
    }

private:
    uint32 _sceneMs = 0;
    uint32 _step = 0;
    bool _scene = false;
    bool _heroic = false;
};

void AddSC_npc_naralex_awakening_rework()
{
    RegisterDungeonReworkCreatureAI(npc_disciple_of_naralex_rework, WailingCavernsRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_naralex_rework, WailingCavernsRework::kInstanceScriptName);
}
