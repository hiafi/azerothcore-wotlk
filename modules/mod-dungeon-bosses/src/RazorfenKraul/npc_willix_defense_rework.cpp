/*
 * mod-dungeon-bosses, Razorfen Kraul Q: Willix the Importer's defense (4508, spawn 87445, normal only) and the two
 * quest goblins (301875 at the entrance, 301876 summoned at the end). Rulings 37 to 40, handoff section 4.Q; the rules
 * and numbers are in WillixDefenseLogic.h (tests/razorfen_kraul_willix_test.cpp).
 *
 * Willix (npc_willix_defense_rework, bound by apps/dbc-tools source/npcs/razorfen_kraul/dungeon_quests.py; the hand
 * SQL rev rev_dungeon_quests_razorfen_kraul.sql drops his stock SmartAI escort, its condition and path 4508):
 *   start   a human accepting 1144 (sQuestAccept), the start option of his gossip (a holder of 1144 unfinished while
 *           the defense is Idle or Failed; a confirm box), or `.dbtest kraul willix start` (the instance has already
 *           saved Running and sends kActionWillixStart). Faction 113, no combat movement, his start line.
 *   waves   3, 4 and 5 Raging Agam'ar (4514) at 5 s, 25 s and 45 s, formed at the cave mouth and sent at him; a
 *           RazorfenKraulKit::SummonSet (W15). They walk the navmesh in from the mouth (no IGNORE_PATHFINDING: the
 *           mouth is on the mesh and the walk in is the warning; W25 covers script moves that must not path). An idle
 *           one is sent at him again every 2 s.
 *   win     every wave out and none alive: the credit for every player within 40 yd holding 1144 unfinished, a quest
 *           giver status refresh (W32: the hand-in is on the spot, he is the stock ender), state Done (or Idle when
 *           nobody took it), his win line, faction 69 again.
 *   fail    he dies: 1144 fails for every holder in the instance, the waves despawn, state Failed, he respawns in 30 s
 *           (a fresh AI puts the state back to Idle).
 *   stop    the instance state leaves Running (a GM reset): the waves despawn, no credit.
 * Bots never start it (rule 34; handoff section 3.12). Reset() (every evade) never touches the defense.
 *
 * The goblins (npc_rfk_quest_goblin_rework): passive civilians. The entrance one adds the Blueleaf Tubers kit option to
 * its gossip for a holder of 1221 who lacks a piece; the end one is the instance's (RefreshEndGoblin, at Charlga's
 * death on normal) and its template's quest giver flag is its mark (kActionEndGoblinArrive only logs).
 */

#include "Creature.h"
#include "DungeonKit.h"
#include "GossipDef.h"
#include "InstanceScript.h"
#include "Map.h"
#include "Player.h"
#include "QuestDef.h"
#include "RazorfenKraulKit.h"
#include "RazorfenKraulRework.h"
#include "ScriptedCreature.h"
#include "ScriptedGossip.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "WillixDefenseLogic.h"
#include <algorithm>
#include <string>

using namespace RazorfenKraulRework;
using namespace RazorfenKraulWillix;

namespace
{
    char constexpr kLogWillix[] = "willix";
    char constexpr kLogGoblin[] = "quest-goblin";
    float constexpr kWaveProbeUpYd = 6.f;
    float constexpr kWaveProbeDepthYd = 12.f;

    bool HoldsUnfinished(Player const* player, uint32 questId)
    {
        return player && player->GetQuestStatus(questId) == QUEST_STATUS_INCOMPLETE;
    }
}

struct npc_willix_defense_rework : public ScriptedAI
{
    explicit npc_willix_defense_rework(Creature* creature)
        : ScriptedAI(creature), _instance(creature->GetInstanceScript())
    {
    }

    // Every evade lands here: the defense lives in its own fields, so an evade between waves does not end it.
    void Reset() override { }

    void sQuestAccept(Player* player, Quest const* quest) override
    {
        if (!quest || quest->GetQuestId() != kQuestWillix || !player)
            return;
        bool const bot = IsBotPlayer(player);
        if (_running || !AcceptStarts(State(), bot))
        {
            DungeonKit::LogMechanic(kLogDungeon, kLogWillix, "accept-no-start", Acore::StringFormat(
                "player={} bot={} state={} running={}", player->GetName(), bot ? 1 : 0, State(), _running ? 1 : 0));
            return;
        }
        StartDefense(player, "accept");
    }

    void sGossipHello(Player* player) override
    {
        if (!player || !Offered(player))
            return;
        player->PlayerTalkClass->ClearMenus();
        player->PlayerTalkClass->GetGossipMenu().SetMenuId(kGossipMenuWillix);
        player->PrepareQuestMenu(me->GetGUID());
        AddGossipItemFor(player, GOSSIP_ICON_CHAT, std::string(kStartOptionText), GOSSIP_SENDER_MAIN,
            kGossipActionStart, std::string(kStartBoxText), 0, false);
        SendGossipMenuFor(player, kNpcTextWillixReady, me->GetGUID());
    }

    void sGossipSelect(Player* player, uint32 /*menuId*/, uint32 gossipListId) override
    {
        if (!player)
            return;
        uint32 const action = player->PlayerTalkClass->GetGossipOptionAction(gossipListId);
        CloseGossipMenuFor(player);
        if (action != kGossipActionStart)
            return;
        if (!Offered(player))      // re-checked: the state or his combat may have changed while the window was open
            return;
        StartDefense(player, "gossip");
    }

    void DoAction(int32 action) override
    {
        // `.dbtest kraul willix start`: the instance has saved Running already.
        if (action == kActionWillixStart && !_running)
            BeginRun(nullptr, "gm");
    }

    void JustEngagedWith(Unit* who) override
    {
        if (!_running || !who || who->GetEntry() != kNpcAgamar || _aggroSayMs > 0)
            return;
        Talk(SAY_AGGRO, who);
        _aggroSayMs = kAggroSayCooldownMs;
    }

    void JustDied(Unit* killer) override
    {
        if (!_running)
            return;
        uint32 failed = 0;
        for (auto const& ref : me->GetMap()->GetPlayers())
            if (Player* player = ref.GetSource(); HoldsUnfinished(player, kQuestWillix))
            {
                player->FailQuest(kQuestWillix);
                ++failed;
            }
        DungeonKit::LogMechanic(kLogDungeon, kLogWillix, "fail", Acore::StringFormat("killer={} failed={} waves={}",
            killer ? killer->GetName() : "-", failed, _wavesSpawned));
        EndRun();
        Report(WILLIX_FAILED);
        me->DespawnOrUnsummon(Milliseconds(kCorpseMs), Seconds(kRespawnSec));
    }

    void UpdateAI(uint32 diff) override
    {
        NoAssist(me);
        if (!_staleChecked)
        {
            _staleChecked = true;
            if (!_running && ResetStateOnCreate(State()))
                Report(WILLIX_IDLE);
        }
        _aggroSayMs = _aggroSayMs > diff ? _aggroSayMs - diff : 0;

        if (_running)
            UpdateRun(diff);

        if (!UpdateVictim())
            return;
        DoMeleeAttackIfReady();
    }

private:
    uint32 State() const { return _instance ? _instance->GetData(DATA_WILLIX_DEFENSE) : uint32(WILLIX_IDLE); }

    void Report(uint32 state)
    {
        if (_instance)
            _instance->SetData(DATA_WILLIX_DEFENSE, state);
    }

    bool Offered(Player* player) const
    {
        return !_running && StartOffered(State(), HoldsUnfinished(player, kQuestWillix), me->IsAlive(),
            me->IsInCombat(), IsBotPlayer(player));
    }

    void StartDefense(Player* starter, char const* why)
    {
        Report(WILLIX_RUNNING);
        if (State() != WILLIX_RUNNING)
        {
            DungeonKit::LogMechanic(kLogDungeon, kLogWillix, "start-refused", Acore::StringFormat("why={} state={}",
                why, State()));
            return;
        }
        BeginRun(starter, why);
    }

    void BeginRun(Player* starter, char const* why)
    {
        _running = true;
        _elapsedMs = 0;
        _wavesSpawned = 0;
        _nudgeMs = kNudgeMs;
        _pollMs = kStatePollMs;
        _waves.Clear();
        me->SetFaction(kFactionDefense);
        me->SetCombatMovement(false);
        Talk(SAY_START, starter);
        DungeonKit::LogMechanic(kLogDungeon, kLogWillix, "start", Acore::StringFormat("why={} by={}", why,
            starter ? starter->GetName() : "-"));
    }

    void UpdateRun(uint32 diff)
    {
        _elapsedMs += diff;

        if (_pollMs <= diff)
        {
            _pollMs = kStatePollMs;
            if (State() != WILLIX_RUNNING)
            {
                DungeonKit::LogMechanic(kLogDungeon, kLogWillix, "stop", Acore::StringFormat("state={} waves={}",
                    State(), _wavesSpawned));
                EndRun();
                return;
            }
        }
        else
            _pollMs -= diff;

        uint32 const due = WavesDue(_elapsedMs);
        while (_wavesSpawned < due)
            SpawnWave(_wavesSpawned++);

        if (_nudgeMs <= diff)
        {
            _nudgeMs = kNudgeMs;
            for (Creature* unit : _waves.Alive(me))
                if (!unit->GetVictim() && unit->IsAIEnabled)
                    unit->AI()->AttackStart(me);
        }
        else
            _nudgeMs -= diff;

        if (DefenseWon(_wavesSpawned, _waves.CountAlive(me)))
            Win();
    }

    void SpawnWave(uint32 wave)
    {
        float const facing = InwardFacing();
        uint32 spawned = 0;
        for (uint32 i = 0; i < WaveSize(wave); ++i)
        {
            Vec2 const slot = WaveSlot(i);
            float z = me->GetMap()->GetHeight(me->GetPhaseMask(), slot.x, slot.y, kMouthOuter.z + kWaveProbeUpYd, true,
                kWaveProbeDepthYd);
            if (z <= INVALID_HEIGHT)
                z = kMouthOuter.z;
            Creature* unit = me->SummonCreature(kNpcAgamar, slot.x, slot.y, z, facing,
                TEMPSUMMON_CORPSE_TIMED_DESPAWN, kWaveCorpseMs);
            if (!unit)
                continue;
            _waves.Add(unit);
            ++spawned;
            if (unit->IsAIEnabled)
                unit->AI()->AttackStart(me);
        }
        DungeonKit::LogMechanic(kLogDungeon, kLogWillix, "wave", Acore::StringFormat("wave={} spawned={} of={}",
            wave + 1, spawned, WaveSize(wave)));
    }

    void Win()
    {
        uint32 credited = 0;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (!HoldsUnfinished(player, kQuestWillix) || !player->IsWithinDist(me, kCreditRangeYd))
                continue;
            player->AreaExploredOrEventHappens(kQuestWillix);
            player->PlayerTalkClass->SendQuestGiverStatus(uint8(player->GetQuestDialogStatus(me)), me->GetGUID());
            ++credited;
        }
        Talk(SAY_WIN);
        DungeonKit::LogMechanic(kLogDungeon, kLogWillix, "win", Acore::StringFormat("credited={}", credited));
        EndRun(false);      // the waves are all dead: their bodies stay to be looted (kWaveCorpseMs)
        Report(StateAfterWin(credited));
    }

    // Back to his stock self; the waves left alive go (a fail or a stop).
    void EndRun(bool despawnWaves = true)
    {
        _running = false;
        if (despawnWaves)
            _waves.DespawnAll(me);
        else
            _waves.Clear();
        if (me->IsAlive())
        {
            me->SetFaction(kFactionStock);
            me->SetCombatMovement(true);
        }
    }

    InstanceScript* _instance;
    RazorfenKraulKit::SummonSet _waves;
    bool _running = false;
    bool _staleChecked = false;
    uint32 _elapsedMs = 0;
    uint32 _wavesSpawned = 0;
    uint32 _nudgeMs = 0;
    uint32 _pollMs = 0;
    uint32 _aggroSayMs = 0;
};

struct npc_rfk_quest_goblin_rework : public ScriptedAI
{
    explicit npc_rfk_quest_goblin_rework(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override { }
    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void UpdateAI(uint32 /*diff*/) override { }

    void DoAction(int32 action) override
    {
        if (action == kActionEndGoblinArrive)
            DungeonKit::LogMechanic(kLogDungeon, kLogGoblin, "arrive", Acore::StringFormat("entry={} questgiver={}",
                me->GetEntry(), me->HasNpcFlag(UNIT_NPC_FLAG_QUESTGIVER) ? 1 : 0));
    }

    void sGossipHello(Player* player) override
    {
        if (!player || me->GetEntry() != NPC_ENTRANCE_GOBLIN || !KitOfferedTo(player))
            return;
        player->PlayerTalkClass->ClearMenus();
        player->PlayerTalkClass->GetGossipMenu().SetMenuId(kGossipMenuGoblin);
        player->PrepareQuestMenu(me->GetGUID());
        AddGossipItemFor(player, GOSSIP_ICON_CHAT, std::string(kKitOptionText), GOSSIP_SENDER_MAIN, kGossipActionKit);
        SendGossipMenuFor(player, kNpcTextGoblin, me->GetGUID());
    }

    void sGossipSelect(Player* player, uint32 /*menuId*/, uint32 gossipListId) override
    {
        if (!player)
            return;
        uint32 const action = player->PlayerTalkClass->GetGossipOptionAction(gossipListId);
        CloseGossipMenuFor(player);
        if (action != kGossipActionKit || !KitOfferedTo(player))
            return;
        uint32 given = 0;
        for (uint32 item : kTuberKit)
            if (!player->HasItemCount(item, 1, true) && player->AddItem(item, 1))
                ++given;
        DungeonKit::LogMechanic(kLogDungeon, kLogGoblin, "kit", Acore::StringFormat("player={} given={}",
            player->GetName(), given));
    }

private:
    static bool KitOfferedTo(Player* player)
    {
        bool const missing = std::any_of(kTuberKit.begin(), kTuberKit.end(),
            [player](uint32 item) { return !player->HasItemCount(item, 1, true); });
        return KitOffered(HoldsUnfinished(player, kQuestTubers), missing, IsBotPlayer(player));
    }
};

void AddSC_npc_willix_defense_rework()
{
    RegisterDungeonReworkCreatureAI(npc_willix_defense_rework, RazorfenKraulRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_rfk_quest_goblin_rework, RazorfenKraulRework::kInstanceScriptName);
}
