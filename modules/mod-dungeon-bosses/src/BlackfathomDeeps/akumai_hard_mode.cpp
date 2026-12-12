/*
 * mod-dungeon-bosses, Blackfathom Deeps D8H: the hard mode The Void (Aku'mai, heroic only, human only; handoff
 * section 3.5 D8H, 3.7; build spec docs/dungeons/blackfathom-deeps-rework.md "Hard mode: The Void", S:1276-1308,
 * rulings 48, 50, 51, 53, 54, 55, 57). The package runs inside Aku'mai's AI (D8's boss_akumai_rework.cpp) through
 * AkumaiFight (AkumaiFight.h); numbers and pure rules in TheVoidLogic.h; spells and creatures in apps/dbc-tools
 * source/npcs/blackfathom_deeps/akumai_hard_mode.py; the Reliquary that arms it is go_twilight_reliquary.cpp.
 *
 *   Pull        the instance decided at her pull that it is the hard mode (DATA_VOID_PULL; the loot bit is the
 *               instance's): health 600,000, the wreath on her, emote 2; Shadow Seep's rules set (its aura, no tick,
 *               the Void Globule, its burst, the bots' wash at 3); every heroic value kept (RaiseToHeroic).
 *   First half  her heroic fight (D8), every value at heroic's.
 *   50%         Dark Protection (99% less damage taken, not an immunity), emote 3, the Void kit (Void Blast, Void
 *               Fang, Void Cloud, Void Spit: Shadow, a Shadow Seep stack each, the puddles stay); a Voidspawn rises
 *               from each pool (25,000 health), stands 2 s and walks to a random player, the tank included. Each
 *               one's death refills its pool to 8 and sinks it back; the fourth drops the shield (a body that
 *               vanishes counts as fallen, RB-48). Tag 1044, the log line.
 *   Seep        D8 washes it first (a Void Globule a stack, the washer's threat): 10% less maximum health and 25%
 *               more Shadow taken a stack (the aura, up to 9); the tenth stack is death (tag 1045, the log line).
 *   Globules    the Void Globule (301952, 5,000 health): melee on its washer and a kickable 2 s Shadow Bolt at a
 *               random player within 40 yd every 6 s (10% of the reference row, the tank row on the tank; P1); D8's
 *               heroic burst at 10 s (20% and a Seep on everyone).
 *   Bots        never fight the hard mode (rule 34); the descriptor still names the Voidspawn first (priority 12,
 *               over the Void ladder 10..6) and the bolt on the kick list (priority 2) for the GM's group checks.
 *
 * Every unit comes from AkumaiFight::Summon (D8's SummonSet: W15, despawned at the encounter's end). Every firing logs
 * one INFO line "blackfathom-deeps-build akumai <mechanic> hp=<pct> t=<s> ..." through AkumaiFight::Log. `.dbtest bfd
 * void info|state|shield|seep [n]|voidspawn|kit`. Mirrored stock code (AGENTS.md credit rule): none.
 */

#include "AkumaiFight.h"
#include "AkumaiLogic.h"
#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsShared.h"
#include "BlackfathomDeepsTestCommand.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TheVoidLogic.h"
#include <array>
#include <list>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

using namespace Acore::ChatCommands;
using namespace BlackfathomDeepsRework;
using namespace TheVoid;

namespace
{
    // Create health is the base the engine rebuilds max health from (the Razorfen Kraul Charlga and Ragefire Chasm
    // Taragaman hard mode pattern); Creature::SelectLevel puts the template's back.
    void SetCreatureHealth(Creature* creature, uint32 health)
    {
        if (!creature || !health || !creature->IsAlive())
            return;
        creature->SetCreateHealth(health);
        creature->SetStatFlatModifier(UNIT_MOD_HEALTH, BASE_VALUE, static_cast<float>(health));
        creature->UpdateMaxHealth();
        creature->SetHealth(creature->GetMaxHealth());
    }

    // The Void Globule's bolt (rule 86: the kit's latch; P1: kickable, the kick is the reward, no retry).
    constexpr DungeonKit::BarSpec kBoltBar{ .spell = SPELL_SHADOW_BOLT, .tag = 1, .name = "shadow-bolt",
        .kickable = true, .retryMs = 1000 };

    constexpr char kGlobuleLogKey[] = "void-globule";
    constexpr char kVoidspawnLogKey[] = "voidspawn";

    class TheVoidPackage;

    // `.dbtest bfd void`'s way to the package of an instance (the package lives from her hard mode pull to the
    // encounter's end; D8 owns its lifetime). Locked: the maps update on several threads.
    std::mutex& PackagesLock()
    {
        static std::mutex lock;
        return lock;
    }

    std::unordered_map<uint32, TheVoidPackage*>& Packages()
    {
        static std::unordered_map<uint32, TheVoidPackage*> packages;
        return packages;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The package (AkumaiFight.h AkumaiHardMode): one object a hard mode pull
// ---------------------------------------------------------------------------------------------------------------------
namespace
{
    class TheVoidPackage final : public AkumaiRework::AkumaiHardMode
    {
    public:
        explicit TheVoidPackage(AkumaiRework::AkumaiFight& fight)
            : _instanceId(fight.Boss() ? fight.Boss()->GetInstanceId() : 0)
        {
            std::lock_guard<std::mutex> guard(PackagesLock());
            Packages()[_instanceId] = this;
        }

        ~TheVoidPackage() override
        {
            std::lock_guard<std::mutex> guard(PackagesLock());
            auto it = Packages().find(_instanceId);
            if (it != Packages().end() && it->second == this)
                Packages().erase(it);
        }

        static TheVoidPackage* Of(Map const* map)
        {
            if (!map)
                return nullptr;
            std::lock_guard<std::mutex> guard(PackagesLock());
            auto it = Packages().find(map->GetInstanceId());
            return it == Packages().end() ? nullptr : it->second;
        }

        void OnEngage(AkumaiRework::AkumaiFight& fight) override
        {
            Creature* boss = fight.Boss();
            SetCreatureHealth(boss, Tune::kHealth);
            fight.SetStackDef(Akumai::StackKind::Seep, SeepDef());
            Akumai::AkumaiNumbers& numbers = fight.Numbers();
            numbers = RaiseToHeroic(numbers);
            TheVoidRework::SyncWreath(boss, true, "pull");
            fight.Say(Akumai::TEXT_VOID_PULL, nullptr);
            fight.Log("void-engage", Acore::StringFormat("health={} seep-wash={}/{} heroic-values={} pools={}",
                boss ? boss->GetMaxHealth() : 0, Tune::kSeepWashAt, Tune::kSeepTankWashAt,
                AtLeastHeroic(numbers) ? 1 : 0, fight.PoolCount()));
        }

        void OnUpdate(AkumaiRework::AkumaiFight& fight, uint32 diff) override
        {
            Creature* boss = fight.Boss();
            if (!boss || !boss->IsAlive())
                return;
            if (ShieldDue(boss->GetHealthPct(), _ledger.risen))
                RaiseShield(fight, "health");
            _sweepMs += diff;
            if (_sweepMs >= Tune::kVoidspawnSweepMs)
            {
                _sweepMs = 0;
                SweepVoidspawn(fight);
            }
            _seepPollMs += diff;
            if (_seepPollMs >= Tune::kSeepPollMs)
            {
                _seepPollMs = 0;
                CheckSeepDeaths(fight);
            }
        }

        // RB-1: the shield off her; a wipe puts her heroic health back (D8 sets it full after this); D8's SummonSet
        // despawns the Voidspawn, the globules and the stalkers.
        void OnEnd(AkumaiRework::AkumaiFight& fight, bool won) override
        {
            Creature* boss = fight.Boss();
            if (boss)
                boss->RemoveAurasDueToSpell(SPELL_DARK_PROTECTION);
            if (!won && boss && boss->IsAlive())
                boss->SelectLevel();
            fight.Log("void-end", Acore::StringFormat("won={} shield={} standing={} refills={} seep-deaths={} "
                "bolts={}", won ? 1 : 0, _ledger.risen ? (_ledger.fallen ? "fell" : "up") : "never",
                _ledger.Standing(), _refills, _seepDeaths, _bolts));
            _spawns.fill(ObjectGuid::Empty);
        }

        void DescribeExtra(AkumaiRework::AkumaiFight& /*fight*/, BossMechanics::Descriptor& d) override
        {
            using BossMechanics::InterruptEntry;
            using BossMechanics::TargetEntry;
            using BossMechanics::Who;
            d.interrupts.push_back(InterruptEntry(NPC_VOID_GLOBULE, SPELL_SHADOW_BOLT, Tune::kBoltKickPriority,
                std::chrono::milliseconds(Tune::kBoltEveryMs)));
            if (_ledger.ShieldUp())
                d.targets.push_back(TargetEntry(NPC_VOIDSPAWN, Tune::kVoidspawnPriority, Who::Dps).AoeOk());
        }

        std::string Describe() const override
        {
            std::string spawns;
            for (std::size_t i = 0; i < _ledger.states.size(); ++i)
            {
                SpawnState const s = _ledger.states[i];
                spawns += Acore::StringFormat("{}{}", i ? "/" : "", s == SpawnState::Standing ? "up"
                    : s == SpawnState::Fallen ? "down" : "-");
            }
            return Acore::StringFormat("void: shield={} voidspawn={} refills={} seep-deaths={} bolts={}",
                _ledger.risen ? (_ledger.fallen ? "fell" : "up") : "not yet", spawns, _refills, _seepDeaths, _bolts);
        }

        // `.dbtest bfd void shield`: Dark Protection now (an empty string when fired, otherwise why not).
        std::string TestShield(AkumaiRework::AkumaiFight& fight)
        {
            if (_ledger.risen)
                return "Dark Protection rose this pull already.";
            RaiseShield(fight, "gm");
            return {};
        }

        void NoteBolt() { ++_bolts; }

    private:
        void RaiseShield(AkumaiRework::AkumaiFight& fight, char const* why)
        {
            Creature* boss = fight.Boss();
            _ledger.Rise();
            boss->CastSpell(boss, SPELL_DARK_PROTECTION, true);
            fight.Say(Akumai::TEXT_DARK_PROTECTION, nullptr);
            fight.SetKit(VoidKit());
            uint32 risen = 0;
            for (std::size_t i = 0; i < _spawns.size(); ++i)
            {
                Position const at = fight.PoolSpot(uint32(i));
                Creature* spawn = fight.Summon(NPC_VOIDSPAWN, at, 0, false);     // it joins the fight when it walks
                if (!spawn)
                {
                    // Never a shield that cannot fall (RB-48): a failed rise counts as fallen, its pool refills.
                    fight.Log("voidspawn-summon-failed", Acore::StringFormat("pool={}", i));
                    if (_ledger.Fall(i))
                        Refill(fight, i, "summon-failed");
                    continue;
                }
                SetCreatureHealth(spawn, Tune::kVoidspawnHealth);
                _spawns[i] = spawn->GetGUID();
                ++risen;
            }
            fight.RefreshDescriptors();
            fight.Log("dark-protection", Acore::StringFormat("up tag={} why={} voidspawn={} kit=void",
                uint32(TAG_DARK_PROTECTION), why, risen));
            if (_ledger.ShieldFalls())
                DropShield(fight);
        }

        void SweepVoidspawn(AkumaiRework::AkumaiFight& fight)
        {
            if (!_ledger.ShieldUp())
                return;
            Creature* boss = fight.Boss();
            for (std::size_t i = 0; i < _spawns.size(); ++i)
            {
                if (_ledger.states[i] != SpawnState::Standing)
                    continue;
                Creature* spawn = ObjectAccessor::GetCreature(*boss, _spawns[i]);
                if (spawn && spawn->IsAlive())
                    continue;
                if (!_ledger.Fall(i))
                    continue;
                if (spawn)
                    spawn->DespawnOrUnsummon(Milliseconds(1500));     // it sinks back into its pool
                Refill(fight, i, spawn ? "voidspawn" : "voidspawn-vanished");
            }
            if (_ledger.ShieldFalls())
                DropShield(fight);
        }

        void Refill(AkumaiRework::AkumaiFight& fight, std::size_t index, char const* why)
        {
            fight.RefillPool(uint32(index), Tune::kVoidspawnRefill, why);
            ++_refills;
            if (Creature* stalker = fight.Summon(NPC_VOID_STALKER, fight.PoolSpot(uint32(index)), 3000, false))
            {
                stalker->SetReactState(REACT_PASSIVE);
                stalker->CastSpell(stalker, SPELL_VOIDSPAWN_SINK, true);
            }
            fight.Log("voidspawn-fell", Acore::StringFormat("pool={} why={} standing={} refill={}", index, why,
                _ledger.Standing(), Tune::kVoidspawnRefill));
        }

        void DropShield(AkumaiRework::AkumaiFight& fight)
        {
            Creature* boss = fight.Boss();
            if (boss)
                boss->RemoveAurasDueToSpell(SPELL_DARK_PROTECTION);
            fight.RefreshDescriptors();
            fight.Log("dark-protection", Acore::StringFormat("down tag={} refills={}", uint32(TAG_DARK_PROTECTION),
                _refills));
        }

        // The tenth Shadow Seep is death (the spec): D8's ledger is the truth (the aura stops at 9).
        void CheckSeepDeaths(AkumaiRework::AkumaiFight& fight)
        {
            Creature* boss = fight.Boss();
            for (Player* player : fight.FightPlayers())
            {
                uint32 const stacks = fight.Stacks(player, Akumai::StackKind::Seep);
                if (!SeepKills(stacks))
                    continue;
                boss->CastSpell(player, SPELL_SEEP_DEATH, true);
                if (player->IsAlive())
                    Unit::Kill(boss, player);
                fight.AddStacks(player, Akumai::StackKind::Seep, -int32(stacks));  // a raised player starts clean
                ++_seepDeaths;
                fight.Log("seep-death", Acore::StringFormat("player={} stacks={} tag={} deaths={}", player->GetName(),
                    stacks, uint32(TAG_SEEP_DEATH), _seepDeaths));
            }
        }

        uint32 _instanceId = 0;
        VoidspawnLedger _ledger;
        std::array<ObjectGuid, Tune::kVoidspawnCount> _spawns{};
        uint32 _sweepMs = 0;
        uint32 _seepPollMs = 0;
        uint32 _refills = 0;
        uint32 _seepDeaths = 0;
        uint32 _bolts = 0;
    };
}

// ---------------------------------------------------------------------------------------------------------------------
// Voidspawn 301953: rises from its pool at 50% (2 s, the rise look), then walks to a random player of the fight, the
// tank included (rule 93), and fights in melee. Never leaves the fight while it is live: an evade picks another player
// (nobody left: it goes, and the package counts it fallen).
// ---------------------------------------------------------------------------------------------------------------------
struct npc_voidspawn_rework : public ScriptedAI
{
    explicit npc_voidspawn_rework(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        _riseMs = Tune::kVoidspawnRiseMs;
        me->SetReactState(REACT_PASSIVE);
        me->CastSpell(me, SPELL_VOIDSPAWN_RISE, true);
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        if (AkumaiRework::FindAkumaiFight(me->GetMap()) && Walk("evade"))
            return;
        DungeonKit::LogMechanic(kLogDungeon, kVoidspawnLogKey, "gone", Acore::StringFormat("reason={}",
            uint32(why)));
        me->DespawnOrUnsummon();
    }

    void UpdateAI(uint32 diff) override
    {
        BlackfathomDeepsRework::NoAssist(me);      // rule 29: adds too, before UpdateVictim
        if (_riseMs)
        {
            if (_riseMs > diff)
            {
                _riseMs -= diff;
                return;
            }
            _riseMs = 0;
            if (!Walk("risen"))
            {
                me->DespawnOrUnsummon();    // nobody to walk to (the fight is over)
                return;
            }
        }
        if (!UpdateVictim())
            return;
        DoMeleeAttackIfReady();
    }

private:
    bool Walk(char const* why)
    {
        Player* target = RandomPlayer(me);
        if (!target)
            return false;
        me->SetReactState(REACT_AGGRESSIVE);
        me->SetInCombatWithZone();
        me->AddThreat(target, 1000.f);
        AttackStart(target);
        DungeonKit::LogMechanic(kLogDungeon, kVoidspawnLogKey, "walk", Acore::StringFormat("to={} why={} tag={}",
            target->GetName(), why, uint32(TAG_VOIDSPAWN_WALK)));
        return true;
    }

    uint32 _riseMs = 0;
};

// ---------------------------------------------------------------------------------------------------------------------
// Void Globule 301952: raised by D8's wash (one a Seep stack, at the pool's rim, with its washer's threat); slow,
// melee on its washer, and a kickable 2 s Shadow Bolt at a random player every 6 s (P1). D8 swells and bursts it at
// 10 s on heroic and the hard mode.
// ---------------------------------------------------------------------------------------------------------------------
struct npc_void_globule_rework : public ScriptedAI
{
    explicit npc_void_globule_rework(Creature* creature) : ScriptedAI(creature), _bars(kLogDungeon, kGlobuleLogKey)
    {
    }

    void Reset() override
    {
        _bars.Cancel(me);
        _bars.Reset();
        _clock = 0;
        _boltAt = Tune::kBoltFirstMs;
    }

    void EnterEvadeMode(EvadeReason /*why*/) override
    {
        me->DespawnOrUnsummon();    // its fight is over (nobody left, or the boss reset)
    }

    void JustDied(Unit* /*killer*/) override
    {
        _bars.Reset();
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        ScriptedAI::OnSpellCast(spell);
        if (auto r = _bars.OnSpellCast(me, spell))
            OnBarEnded(*r);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        ScriptedAI::OnSpellFailed(spell);
        if (auto r = _bars.OnSpellFailed(me, spell))
            OnBarEnded(*r);
    }

    void UpdateAI(uint32 diff) override
    {
        BlackfathomDeepsRework::NoAssist(me);      // rule 29: adds too, before UpdateVictim
        if (auto r = _bars.Check(me))              // every tick, before any gate (rule 86)
            OnBarEnded(*r);
        if (!UpdateVictim())
            return;
        _clock += diff;
        if (_bars.Busy(me))
            return;
        if (_clock >= _boltAt && StartBolt())
            return;
        DoMeleeAttackIfReady();
    }

private:
    bool StartBolt()
    {
        Player* target = RandomPlayer(me, Tune::kBoltRangeYd);
        AkumaiRework::AkumaiFight* fight = AkumaiRework::FindAkumaiFight(me->GetMap());
        int32 const bp0 = target && fight ? int32(fight->RefFlatOn(target, Tune::kBoltPct)) : 0;
        if (!bp0 || _bars.Start(me, target, kBoltBar, &bp0) != DungeonKit::BarStart::Started)
        {
            _boltAt = _clock + DungeonKit::BarLatch::RetryMs(kBoltBar);
            return false;
        }
        _boltAt = _clock + Tune::kBoltEveryMs;
        if (TheVoidPackage* package = TheVoidPackage::Of(me->GetMap()))
            package->NoteBolt();
        DungeonKit::LogMechanic(kLogDungeon, kGlobuleLogKey, "bolt", Acore::StringFormat("guid={} at={} amount={}",
            me->GetGUID().GetCounter(), target->GetName(), bp0));
        return true;
    }

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (r.CountsAsKick())
        {
            DungeonKit::LogMechanic(kLogDungeon, kGlobuleLogKey, "bolt-kicked", Acore::StringFormat("guid={}",
                me->GetGUID().GetCounter()));
            return;
        }
        if (!r.Landed())
            _boltAt = _clock + (r.retryMs ? r.retryMs : DungeonKit::BarLatch::RetryMs(kBoltBar));
    }

    DungeonKit::BarLatch _bars;
    uint64 _clock = 0;
    uint64 _boltAt = 0;
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest bfd void <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return BlackfathomDeepsTest::ShowBossInfo(handler, NPC_AKUMAI, SLOT_AKUMAI);
    }

    AkumaiRework::AkumaiFight* LiveFight(ChatHandler* handler)
    {
        if (!BlackfathomDeepsTest::RequireBfd(handler))
            return nullptr;
        AkumaiRework::AkumaiFight* fight = AkumaiRework::FindAkumaiFight(handler->GetPlayer()->GetMap());
        if (!fight)
            handler->SendErrorMessage("Aku'mai is not in combat: pull her first.");
        return fight;
    }

    TheVoidPackage* LivePackage(ChatHandler* handler)
    {
        AkumaiRework::AkumaiFight* fight = LiveFight(handler);
        if (!fight)
            return nullptr;
        TheVoidPackage* package = fight->HardMode() ? TheVoidPackage::Of(handler->GetPlayer()->GetMap()) : nullptr;
        if (!package)
            handler->SendErrorMessage("This pull is not the hard mode (arm it: the Reliquary, or .dbtest bfd hardmode "
                "on, before the pull).");
        return package;
    }

    bool HandleState(ChatHandler* handler)
    {
        InstanceScript* instance = BlackfathomDeepsTest::GmInstance(handler);
        if (!instance)
            return false;
        BlackfathomDeepsTest::PrintRunState(handler, instance);
        AkumaiRework::AkumaiFight* fight = AkumaiRework::FindAkumaiFight(handler->GetPlayer()->GetMap());
        TheVoidPackage* package = TheVoidPackage::Of(handler->GetPlayer()->GetMap());
        handler->PSendSysMessage("package registered {}; fight live {}; hard mode pull {}; {}",
            AkumaiRework::AkumaiHardModeRegistered() ? 1 : 0, fight ? 1 : 0, fight && fight->HardMode() ? 1 : 0,
            package ? package->Describe() : std::string("no package"));
        return true;
    }

    bool HandleShield(ChatHandler* handler)
    {
        AkumaiRework::AkumaiFight* fight = LiveFight(handler);
        TheVoidPackage* package = fight ? LivePackage(handler) : nullptr;
        if (!package)
            return false;
        std::string const why = package->TestShield(*fight);
        if (!why.empty())
        {
            handler->SendErrorMessage("{}", why);
            return false;
        }
        handler->PSendSysMessage("void shield: fired. {}", package->Describe());
        return true;
    }

    // `seep [n]`: n Shadow Seep stacks on the selected player (or the GM): the hard mode pull's def only.
    bool HandleSeep(ChatHandler* handler, Optional<uint32> count)
    {
        AkumaiRework::AkumaiFight* fight = LiveFight(handler);
        if (!fight || !LivePackage(handler))
            return false;
        Player* player = handler->getSelectedPlayerOrSelf();
        uint32 const stacks = player ? fight->AddStacks(player, Akumai::StackKind::Seep, int32(count.value_or(1)))
            : 0;
        handler->PSendSysMessage("void seep: {} has {} Shadow Seep (death at {}).", player ? player->GetName() : "-",
            stacks, Tune::kSeepDeathStacks);
        return true;
    }

    // `voidspawn`: every standing Voidspawn dies (the refills and the shield's fall).
    bool HandleVoidspawn(ChatHandler* handler)
    {
        AkumaiRework::AkumaiFight* fight = LiveFight(handler);
        if (!fight || !LivePackage(handler))
            return false;
        Creature* boss = fight->Boss();
        std::list<Creature*> spawns;
        boss->GetCreatureListWithEntryInGrid(spawns, NPC_VOIDSPAWN, 200.f);
        uint32 killed = 0;
        for (Creature* spawn : spawns)
            if (spawn->IsAlive())
            {
                Unit::Kill(boss, spawn);
                ++killed;
            }
        handler->PSendSysMessage("void voidspawn: {} killed.", killed);
        return true;
    }

    bool HandleKit(ChatHandler* handler)
    {
        AkumaiRework::AkumaiFight* fight = LiveFight(handler);
        if (!fight)
            return false;
        Akumai::AkumaiNumbers const& n = fight->Numbers();
        handler->PSendSysMessage("void kit: {} (stack {}, school {}); at least heroic {}; seep def {}",
            fight->Kit().name ? fight->Kit().name : "-", uint32(fight->Kit().stack), uint32(fight->Kit().school),
            AtLeastHeroic(n) ? 1 : 0, fight->StackDefOf(Akumai::StackKind::Seep).Set() ? 1 : 0);
        return true;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",      HandleInfo,      SEC_GAMEMASTER, Console::No },
            { "state",     HandleState,     SEC_GAMEMASTER, Console::No },
            { "shield",    HandleShield,    SEC_GAMEMASTER, Console::No },
            { "seep",      HandleSeep,      SEC_GAMEMASTER, Console::No },
            { "voidspawn", HandleVoidspawn, SEC_GAMEMASTER, Console::No },
            { "kit",       HandleKit,       SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_akumai_hard_mode_rework()
{
    AkumaiRework::RegisterAkumaiHardMode(
        [](AkumaiRework::AkumaiFight& fight) { return std::make_unique<TheVoidPackage>(fight); });
    RegisterDungeonReworkCreatureAI(npc_voidspawn_rework, BlackfathomDeepsRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_void_globule_rework, BlackfathomDeepsRework::kInstanceScriptName);
    BlackfathomDeepsTest::RegisterBoss(TheVoid::kKey, TestCommands());
}
