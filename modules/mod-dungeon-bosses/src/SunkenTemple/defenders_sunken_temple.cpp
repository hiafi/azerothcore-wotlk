/*
 * mod-dungeon-bosses, Sunken Temple D8: the six statue Defenders (Gasher 5713, Zul'Lor 5716, Zolo 5712, Loro 5714,
 * Hukku 5715, Mijan 5717). One script for all six (the slot by entry); the pure half is DefendersLogic.h; the
 * signatures are KT-ST's DefenderPowers (SunkenTempleKit.h), armed with one power each (handoff section 3.5 D8,
 * 3.11 P10). Optional: no bot route comes here (rule 160); a group that wants The Wardens Return or the Voodoo
 * Feathers kills them, and each death makes his statue usable (the instance's statue puzzle, rule 145).
 *
 *   slots     SLOT_DEFENDER_FIRST + statue - 1 (9 to 14; DefenderSlot(entry)); ScriptName boss_atalai_defender_rework
 *             (bound by source/npcs/sunken_temple/defenders.py); his DONE (BossAI's death) is saved by the instance
 *   numbers   SunkenTempleRework::Health::kStatueDefender (HealthModifier::kDefenderWarrior / Paladin / Mage)
 *   spells    kSpellsDefenders 224310-224369 (21 used); creatures 302210-302219 (6 used)
 *   pull      a pulled Defender pulls his statue's guard pull, and a pulled guard pulls him (by spawn id, both ways;
 *             the guards keep their stock AI)
 *   powers    DefenderPowers::Arm(me, KitFor(heroic), PowersOf(entry), name): the Strike and bleed, Frailty, Forked
 *             Lightning, Shield Wall, the Volley, the Healing Ward (the driver's bars, shapes, wards and end path)
 *   stock     the kept rest of each kit (S:1726-1735; the kit's shared DefenderExtras driver since F-1, which D7H's pit
 *             Defenders also use): Zul'Lor's Cleave (a cone on his tank), Zolo's Skeleton Totem
 *             (a 60 s totem raising a skeleton every 5 s, 4 alive at most), Loro's Shield Slam (on a casting tank),
 *             Hukku's Guardians (three, once) and Shadow Bolt (a kickable bar), Mijan's Healing Wave (a kickable bar
 *             below half health) and Renew (on the most hurt ally)
 *   bots      the kit's entries (the Frailty dispel, the Volley kick, the ward's kill priority, the Spread, the front
 *             judge) plus this file's: kick Shadow Bolt and Healing Wave, kill the totem, skeletons and Guardians
 *   cleanup   one Cleanup on reset, pull, evade and death (rule 6): the drivers' Stop (bars, shapes, wards, bleeds,
 *             Frailty; the Cleave cones, the kept bars, the totems), every add, the arena guard
 *   summary   rule 156: one `summary` line a fight (death or evade) beside the driver's `powers-summary`
 *   .dbtest   `.dbtest sunk defenders info|state|guards [1-6]`
 *
 * Mirrored stock code (AGENTS.md credit rule): none. The kept stock kits are re-expressed as this build's percent
 * spells from the stock SmartAI rows' cadences; the rows themselves leave in the D8 rev (rule 151).
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DefendersLogic.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "DungeonKitMath.h"
#include "InstanceScript.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "SunkenTempleKit.h"
#include "SunkenTempleKitDefenderExtras.h"
#include "SunkenTempleRework.h"
#include "SunkenTempleShared.h"
#include "SunkenTempleTestCommand.h"
#include "TemporarySummon.h"
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace SunkenTempleRework;
using namespace Defenders;
using Defenders::kKey;

namespace
{
    // The Guardians' casts (each add owns its latch; live-only, no registry mechanic).
    constexpr DungeonKit::BarSpec kSeductionBar{ .spell = SPELL_SEDUCTION, .tag = TAG_LIVE, .name = "seduction",
        .kickable = true };
    constexpr DungeonKit::BarSpec kFireboltBar{ .spell = SPELL_FIREBOLT, .tag = TAG_LIVE, .name = "firebolt",
        .kickable = true };

    char const* DefenderNameOf(uint32 entry)
    {
        std::optional<DefenderPower> const p = SunkenTempleKit::PowerOfEntry(entry);
        return p ? SunkenTempleKit::DefenderName(*p) : "defender";
    }
}

struct boss_atalai_defender_rework : public BossAI
{
    explicit boss_atalai_defender_rework(Creature* creature)
        : BossAI(creature, DefenderSlot(creature->GetEntry())), _arena(ArenaFor(_slot), LeashOptions(kKey)),
          _bounds(FloorBounds(_slot))
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------
    void Reset() override
    {
        _Reset();
        Cleanup("reset");
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup("pull");      // a `.dbtest` firing out of combat may have left something behind
        _fightMs = 0;
        _heroic = DungeonKit::IsHeroicMap(me);
        _fighting = true;
        BossMechanics::EncounterOptions options;
        options.bossStateId = _slot;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        OnBossPull(me, kKey);

        // The signature (KT-ST's driver, its Spread and front judge on his ledge: rule 12; it appends its own bot
        // entries), then the kept stock kits (the kit's shared DefenderExtras driver, F-1a's hoist) and their entries.
        _powers.SetBounds(_bounds);
        _powers.Arm(me, KitFor(_heroic), PowersOf(me->GetEntry()), DefenderNameOf(me->GetEntry()));
        SunkenTempleKit::DefenderExtrasHooks hooks;
        hooks.log = [this](std::string const& what, std::string const& detail) { Log(what.c_str(), detail); };
        hooks.renewAllies = [this]() { return Guards(); };
        _extras.Arm(me, _extraBits, _heroic, _bounds, std::move(hooks));
        _extras.Describe(me);
        PullGuards(who);
        Log("pull", Acore::StringFormat("statue={} powers={} extras={} heroic={} guards={}", _statue,
            uint32(PowersOf(me->GetEntry())), uint32(_extraBits), _heroic ? 1 : 0, _extras.Counters().guardsLinked));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Summary("evade");
        Cleanup("evade");
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        LogFiring(me, kKey, "death", uint32(_fightMs), Acore::StringFormat("who={} statue={} killer={}",
            DefenderNameOf(me->GetEntry()), _statue, killer ? killer->GetName() : "none"));
        Summary("death");
        Cleanup("death");
        BossAI::JustDied(killer);   // the slot DONE (saved by the instance): his statue may be lit
    }

    void SummonedCreatureDies(Creature* summon, Unit* /*killer*/) override
    {
        _extras.OnAddDied(summon);      // counted, a totem or skeleton forgotten, "add-died" logged
    }

    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType type, SpellSchoolMask school) override
    {
        _powers.DamageTaken(me, attacker, damage);      // Loro's Shield Wall (75% less from his front)
        BossAI::DamageTaken(attacker, damage, type, school);
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        BossAI::OnSpellCast(spell);
        _powers.OnSpellCast(me, spell);
        _extras.OnSpellCast(me, spell);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        BossAI::OnSpellFailed(spell);
        _powers.OnSpellFailed(me, spell);
        _extras.OnSpellFailed(me, spell);
    }

    void UpdateAI(uint32 diff) override
    {
        SunkenTempleRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!me->IsEngaged())
            PollGuards(diff);               // a pulled guard pulls him
        if (!UpdateVictim())
            return;
        _fightMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading
        _powers.Update(me, diff);           // the driver's bar check, wards and clocks
        _extras.Update(me, diff);           // the kept kits' clock, bar check and totems, before the gate
        if (_powers.Busy(me) || _extras.Busy(me))
            return;
        _extras.Act(me);
        if (!_powers.Busy(me) && !_extras.Busy(me))
            DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest` reads
    // ----------------------------------------------------------------------------------------------------------------
    std::string TestState() const
    {
        uint32 guardsAlive = 0;
        uint32 guardsEngaged = 0;
        for (Creature* g : Guards())
        {
            ++guardsAlive;
            guardsEngaged += g->IsEngaged() ? 1 : 0;
        }
        return Acore::StringFormat("{} statue={} slot={} fighting={} t={}s heroic={} guards alive={} engaged={} "
            "totems={} adds={} | {} | {}", DefenderNameOf(me->GetEntry()), _statue, _slot, _fighting ? 1 : 0,
            _fightMs / 1000, _heroic ? 1 : 0, guardsAlive, guardsEngaged, _extras.Totems(), summons.size(),
            _powers.Summary(), SummaryLine(_extras.Counters()));
    }

    std::string TestGuards() const
    {
        std::string out;
        for (uint32 spawnId : GuardsOf(_statue))
        {
            if (!spawnId)
                continue;
            Creature* g = GuardBySpawn(spawnId);
            out += Acore::StringFormat("{}{}={}", out.empty() ? "" : " ", spawnId,
                !g ? "gone" : (!g->IsAlive() ? "dead" : (g->IsEngaged() ? "engaged" : "idle")));
        }
        return out.empty() ? "none" : out;
    }

private:
    void Log(char const* what, std::string const& detail) const
    {
        LogFiring(me, kKey, what, uint32(_fightMs), Acore::StringFormat("who={} {}", DefenderNameOf(me->GetEntry()),
            detail));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The guard pull, linked both ways by spawn id (rule 18)
    // ----------------------------------------------------------------------------------------------------------------
    Creature* GuardBySpawn(uint32 spawnId) const
    {
        Map* map = me->GetMap();
        if (!map || !spawnId)
            return nullptr;
        auto const range = map->GetCreatureBySpawnIdStore().equal_range(spawnId);
        for (auto it = range.first; it != range.second; ++it)
            if (Creature* c = it->second; c && c->IsInWorld())
                return c;
        return nullptr;
    }

    std::vector<Creature*> Guards() const
    {
        std::vector<Creature*> out;
        for (uint32 spawnId : GuardsOf(_statue))
            if (Creature* g = GuardBySpawn(spawnId); g && g->IsAlive())
                out.push_back(g);
        return out;
    }

    void PullGuards(Unit* who)
    {
        if (!who)
            return;
        for (Creature* g : Guards())
            if (!g->IsEngaged() && g->IsAIEnabled && g->IsValidAttackTarget(who))
            {
                g->AI()->AttackStart(who);
                ++_extras.Counters().guardsLinked;
            }
    }

    void PollGuards(uint32 diff)
    {
        _guardPollMs += diff;
        if (_guardPollMs < Tune::kGuardPollMs)
            return;
        _guardPollMs = 0;
        if (!me->IsAlive() || me->IsInEvadeMode())
            return;
        for (Creature* g : Guards())
        {
            if (!g->IsEngaged())
                continue;
            Unit* victim = g->GetVictim();
            if (!victim || !victim->IsAlive() || !me->IsValidAttackTarget(victim))
                continue;
            LogFiring(me, kKey, "guard-pull", 0, Acore::StringFormat("who={} guard={}",
                DefenderNameOf(me->GetEntry()), g->GetSpawnId()));
            AttackStart(victim);
            return;
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // End paths
    // ----------------------------------------------------------------------------------------------------------------
    // Rule 156: one line a fight (death or evade), beside the driver's powers-summary.
    void Summary(char const* why)
    {
        if (!_fighting)
            return;
        _fighting = false;
        LogSummary(me, kKey, Acore::StringFormat("who={} statue={} end={} t={}s heroic={} {} {}",
            DefenderNameOf(me->GetEntry()), _statue, why, _fightMs / 1000, _heroic ? 1 : 0, _powers.Summary(),
            SummaryLine(_extras.Counters())));
    }

    // Rule 6: every bar, shape, ward, bleed, Frailty, cone and add ends on reset, pull, evade and death.
    void Cleanup(char const* why)
    {
        _powers.Stop(me, why);
        _extras.Stop(me);                   // the Cleave cones, the bars, the totems (the adds go next)
        summons.DespawnAll();
        _guardPollMs = 0;
        _arena.Reset();
    }

    uint32 const _slot = DefenderSlot(me->GetEntry());     // 9 to 14 (kBossCount off a Defender)
    uint32 const _statue = StatueOf(me->GetEntry());        // 1 to 6
    uint8 const _extraBits = ExtrasOf(me->GetEntry());
    DungeonKit::ArenaGuard _arena;
    BossMechanics::SpotBounds const _bounds;                // FloorBounds(slot): his ledge (rule 12)
    SunkenTempleKit::DefenderPowers _powers;                // KT-ST's driver: the signature
    SunkenTempleKit::DefenderExtras _extras;                // the kit's driver: the kept stock kits and their counters
    uint64 _fightMs = 0;                    // ms since the pull: every timer of the fight
    uint32 _guardPollMs = 0;
    bool _heroic = false;
    bool _fighting = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// 302210-302212 Hukku's Guardians and 302215 the raised skeletons: their stock kits (section 7 #22) on this build's
// percent spells. The Voidwalker and the skeletons melee; the Succubus lashes her target and seduces another player;
// the Imp casts Firebolt. Rule 29 every tick; the summoner sends them at his tank (rule 19).
// ---------------------------------------------------------------------------------------------------------------------
struct npc_sunk_defender_add_rework : public ScriptedAI
{
    explicit npc_sunk_defender_add_rework(Creature* creature) : ScriptedAI(creature)
    {
    }

    void Reset() override
    {
        _now = 0;
        _lashAt = Tune::kLashFirstMs;
        _seduceAt = Tune::kSeductionFirstMs;
        _fireboltAt = 0;
        if (me->IsAlive())
            _bars.Cancel(me);
        _bars.Reset();
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        if (me->IsAlive())
            _bars.Cancel(me);
        _bars.Reset();
        ScriptedAI::EnterEvadeMode(why);
    }

    void JustDied(Unit* /*killer*/) override
    {
        _bars.Reset();
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        if (auto r = _bars.OnSpellCast(me, spell))
            OnBarEnded(*r);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        if (auto r = _bars.OnSpellFailed(me, spell))
            OnBarEnded(*r);
    }

    void UpdateAI(uint32 diff) override
    {
        SunkenTempleRework::NoAssist(me);   // rule 29: every boss add, every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        _now += diff;
        if (auto r = _bars.Check(me))
            OnBarEnded(*r);
        if (_bars.Busy(me))
            return;
        switch (me->GetEntry())
        {
            case Defenders::NPC_SUCCUBUS:
                if (_now >= _seduceAt && Seduce())
                    return;
                if (_now >= _lashAt)
                {
                    _lashAt = _now + Tune::kLashEveryMs;
                    if (Unit* victim = me->GetVictim())
                        me->CastSpell(victim, SPELL_LASH, true);
                }
                break;
            case Defenders::NPC_IMP:
                if (_now >= _fireboltAt)
                {
                    Unit* victim = me->GetVictim();
                    if (victim && _bars.Start(me, victim, kFireboltBar) == DungeonKit::BarStart::Started)
                    {
                        _fireboltAt = _now + Tune::kFireboltEveryMs;
                        return;
                    }
                    _fireboltAt = _now + DungeonKit::BarLatch::RetryMs(kFireboltBar);
                }
                break;
            default:
                break;      // the Voidwalker and the skeletons: melee
        }
        if (!_bars.Busy(me))
            DoMeleeAttackIfReady();
    }

private:
    // Seduction on a player who is not the tank (a lone tank may be picked).
    bool Seduce()
    {
        DungeonKit::PickRule rule;
        rule.tankIfAlone = true;
        rule.maxRange = 30.f;
        Player* target = DungeonKit::PickPlayer(me, rule);
        if (!target || _bars.Start(me, target, kSeductionBar) != DungeonKit::BarStart::Started)
        {
            _seduceAt = _now + DungeonKit::BarLatch::RetryMs(kSeductionBar);
            return false;
        }
        _seduceAt = _now + Tune::kSeductionEveryMs;
        return true;
    }

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (r.Landed() || r.CountsAsKick())
            LogFiring(me, kKey, r.Landed() ? "add-cast" : "add-cast-kicked", uint32(_now),
                Acore::StringFormat("entry={} spell={}", me->GetEntry(), r.spell));
    }

    DungeonKit::BarLatch _bars{ kLogDungeon, kKey };
    uint64 _now = 0;
    uint64 _lashAt = 0;
    uint64 _seduceAt = 0;
    uint64 _fireboltAt = 0;
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest sunk defenders <subcommand> [1-6]`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool StatueArg(ChatHandler* handler, Optional<uint32> statue, uint32& n, char const* usage)
    {
        n = statue ? *statue : 1;
        if (n < 1 || n > kStatueCount)
        {
            handler->SendErrorMessage(usage);
            return false;
        }
        return true;
    }

    boss_atalai_defender_rework* FindDefenderAI(ChatHandler* handler, uint32 statue)
    {
        Creature* boss = SunkenTempleTest::FindBoss(handler, kDefenderEntries[statue - 1]);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_atalai_defender_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("This Defender is not running boss_atalai_defender_rework (check the "
                "ScriptName).");
        return ai;
    }

    bool HandleInfo(ChatHandler* handler, Optional<uint32> statue)
    {
        uint32 n = 1;
        if (!StatueArg(handler, statue, n, "Usage: .dbtest sunk defenders info [1-6]"))
            return false;
        return SunkenTempleTest::ShowBossInfo(handler, kDefenderEntries[n - 1], SLOT_DEFENDER_FIRST + n - 1);
    }

    bool HandleState(ChatHandler* handler, Optional<uint32> statue)
    {
        uint32 n = 1;
        if (!StatueArg(handler, statue, n, "Usage: .dbtest sunk defenders state [1-6]"))
            return false;
        boss_atalai_defender_rework* ai = FindDefenderAI(handler, n);
        if (!ai)
            return false;
        handler->PSendSysMessage("Defender {}: {}", n, ai->TestState());
        return true;
    }

    bool HandleGuards(ChatHandler* handler, Optional<uint32> statue)
    {
        uint32 n = 1;
        if (!StatueArg(handler, statue, n, "Usage: .dbtest sunk defenders guards [1-6]"))
            return false;
        boss_atalai_defender_rework* ai = FindDefenderAI(handler, n);
        if (!ai)
            return false;
        handler->PSendSysMessage("Defender {} guards: {}", n, ai->TestGuards());
        return true;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",   HandleInfo,   SEC_GAMEMASTER, Console::No },
            { "state",  HandleState,  SEC_GAMEMASTER, Console::No },
            { "guards", HandleGuards, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_defenders_sunken_temple_rework()
{
    RegisterDungeonReworkCreatureAI(boss_atalai_defender_rework, SunkenTempleRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_sunk_defender_add_rework, SunkenTempleRework::kInstanceScriptName);
    SunkenTempleTest::RegisterBoss(kKey, TestCommands());
}
