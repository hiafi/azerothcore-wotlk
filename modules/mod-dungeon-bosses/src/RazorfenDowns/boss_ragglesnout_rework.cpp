/*
 * mod-dungeon-bosses, Razorfen Downs D5: Ragglesnout (7354), the 30% rare, normal and heroic. Build spec
 * docs/dungeons/razorfen-downs-rework.md "Ragglesnout (rare)" (S:747-802, Build spec 787-802), ruling 21; handoff
 * sections 3.5 D5 digest, 3.6, 3.8 (the nook and the cave), 3.11 (P1, P3), 3.12, 7 #10 A, #17 A, #23 A, #35 A and
 * section 10. Replaces his SmartAI (dropped by S0's rev, the 70% despawn row among them: the instance rolls him, rule
 * 121); bound by apps/dbc-tools source/npcs/razorfen_downs/ragglesnout.py. Pure rules: RagglesnoutLogic.h
 * (tests/razorfen_downs_ragglesnout_test.cpp).
 *
 *   RG1 Dominate Mind  first at 10 s, then every 20 s: one random player who is not his target (two on heroic) is
 *                      marked for 3 s: the emote "%s reaches into $N's mind!", a Magic debuff (a dispel inside the 3 s
 *                      is the reward) and one registry Spread of 8 yd (SelfTrigger on the mark's aura: a dispelled
 *                      player drops their ring). When it lands each marked player is seized for 2 s (a stun) and
 *                      bursts: 40% (heroic 60%) of the reference row and Weakened on every other player in 8 yd; the
 *                      seized player takes nothing. Heroic, Everyone Is His: every player a burst hits (the tank
 *                      excepted) is marked next, no cap. One ring is live at a time: a later batch waits for it
 *   RG2 Heal           below 40% of his health, a real 3 s Holy cast on himself every 15 s, 10% (heroic 20%) of his
 *                      health (the script's base point). Kickable: interrupt list priority 2 (heroic 4)
 *   RG3 Shadow Bolt    first at 2 s, then every 3.5 s: a real 3 s Shadow cast on his target, 15% (heroic 25%) of the
 *                      reference row (the tank row on the tank). Kickable: interrupt list priority 1
 *   RG4 Shadow Word: Pain  first at 8 s, then every 15 s: a random player (the tank included) not already in it, 18 s,
 *                      2% (heroic 4%) of the reference row every 3 s. Magic: dispel list priority 1 (the mark is 2)
 *   Bars               one DungeonKit::BarLatch (rule 86, P1): the Heal and the Bolt. The mark, the seizure and Pain
 *                      are triggered and instant, so no bar of his shares a school lockout with them (rule
 *                      124). The mark is an emote, not a cast bar
 *   Arena              RagglesnoutArena() (the nook and the cave to the leash spot) with LeashOptions, no grips
 *
 * Every timer runs on the AI's own clock (RagglesnoutLogic.h NextBeat). Cleanup (a reset, an evade, his death) takes
 * back the ring, every mark, seizure and Pain, and the bar. Every firing logs one INFO line "razorfen-downs-build
 * ragglesnout <mechanic> hp=<pct> t=<s> ..." (module.dungeonbosses); `.dbtest rfd ragglesnout <mechanic>` fires one.
 *
 * Mirrored stock code (AGENTS.md credit rule): none. The stock SmartAI rows (Shadow Bolt 12471, Shadow Word: Pain
 * 11639, Dominate Mind 7645, Heal 12039, the despawn at AI init) are dropped by the S0 rev; the numbers are the build
 * spec's.
 *
 *   slot      none (a rare: no DungeonEncounter row, section 7 #10 A); his kill is the instance's rare flag
 *             (DATA_RAGGLESNOUT_KILLED, set by his JustDied on a real kill)
 *   notes     the roll is the instance's (DATA_RAGGLESNOUT_ROLL, 30% present, rolled once and saved, section 7 #17 A):
 *             the instance despawns him at create when absent and its watch backs that up; his Reset holds it too.
 *             His pack (7 units) is hidden by the S0 rev (section 7 #23 A)
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "InstanceScript.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "RagglesnoutLogic.h"
#include "RazorfenDownsRework.h"
#include "RazorfenDownsShared.h"
#include "RazorfenDownsTestCommand.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "ThreatManager.h"
#include <algorithm>
#include <functional>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace RazorfenDownsRework;
using namespace Ragglesnout;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;

namespace
{
    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    // A player the fight acts on: in the world, alive, not a game master.
    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    // The two bars (rule 86): both kickable, so a kick is the reward and never retried.
    constexpr DungeonKit::BarSpec kHealBar{ .spell = SPELL_RG_HEAL, .tag = TAG_RG_HEAL_BAR, .name = "heal",
        .kickable = true };
    constexpr DungeonKit::BarSpec kBoltBar{ .spell = SPELL_RG_SHADOW_BOLT, .tag = TAG_RG_BOLT_BAR,
        .name = "shadow-bolt", .kickable = true };
}

struct boss_ragglesnout_rework : public ScriptedAI
{
    explicit boss_ragglesnout_rework(Creature* creature)
        : ScriptedAI(creature), _arena(RagglesnoutArena(), LeashOptions(kKey))
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------
    void Reset() override
    {
        Cleanup();
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
        HoldAbsentRoll();
    }

    // The saved roll is the instance's: an absent one keeps him away. The instance despawns him at his create and its
    // watch backs this up; this queues it again from Reset(), which also runs when he respawns.
    void HoldAbsentRoll()
    {
        InstanceScript* instance = RfdInstance(me);
        if (!instance || !me->IsInWorld())
            return;
        if (!RareDespawnNow(instance->GetData(DATA_RAGGLESNOUT_ROLL), me->IsAlive(), me->IsInCombat()))
            return;
        DungeonKit::LogMechanic(kLogDungeon, kKey, "roll", "absent (despawned at reset)");
        me->DespawnOrUnsummon(Milliseconds(kRareDespawnDelayMs));
    }

    void JustEngagedWith(Unit* who) override
    {
        ScriptedAI::JustEngagedWith(who);
        Cleanup();      // a `.dbtest` firing out of combat may have left something behind
        _heroic = IsHeroicMap(me);
        _engaged = true;
        // No boss state: the registry encounter ends on his death, evade or despawn.
        Mechanic::BeginEncounter(me, BossMechanics::EncounterOptions{});
        _arena.Engage(me);
        Describe();
        _dominateDue = Tune::kDominateFirstMs;
        _painDue = Tune::kPainFirstMs;
        _boltDue = Tune::kBoltFirstMs;
        _healDue = 0;
        OnBossPull(me, kKey);
        Mechanic::NoteNextCastIn(me, SPELL_RG_SHADOW_BOLT, Ms(Tune::kBoltFirstMs));
        Log("engage", Acore::StringFormat("by={} heroic={}", who ? who->GetName() : "none", _heroic ? 1 : 0));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Cleanup();
        ScriptedAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        Log("death", Acore::StringFormat("batches={} marks={} dispelled={} chained={} heals={} kicked={} bolts={} "
            "pains={} killer={}", _batches, _marks, _dispelled, _chained, _heals, _kicks, _bolts, _pains,
            killer ? killer->GetName() : "none"));
        // The rare flag on a real kill only (R-1-FW M1: a forced despawn also reaches the instance's OnUnitDeath).
        if (InstanceScript* instance = RfdInstance(me))
            instance->SetData(DATA_RAGGLESNOUT_KILLED, 1);
        Cleanup();
        ScriptedAI::JustDied(killer);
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
        RazorfenDownsRework::NoAssist(me);      // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        _clockMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading
        if (!_engaged)
            return;

        if (auto r = _bars.Check(me))       // every tick, before the gate (rule 86)
            OnBarEnded(*r);

        WatchRing();
        StartChain();
        if (_clockMs >= _dominateDue)
            DominateBeat();
        if (_clockMs >= _painDue)
            PainBeat();

        if (_bars.Busy(me))
            return;     // he stops only for his two bars
        if (HealWanted(me->GetHealthPct(), _clockMs, _healDue))
            StartHeal();
        else if (_clockMs >= _boltDue)
            StartBolt();
        if (!_bars.Busy(me))
            DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest rfd ragglesnout` entry points (the numbers are the map's difficulty)
    // ----------------------------------------------------------------------------------------------------------------

    enum class TestMechanic : uint8
    {
        Dominate,
        Chain,
        Pain,
        Heal,
        Bolt,
    };

    // An empty string when fired; otherwise why not. `who` is the GM's selected player (or the GM).
    std::string TestFire(TestMechanic mechanic, Player* who)
    {
        if (!_engaged || !me->IsEngaged())
            return "Ragglesnout must be in combat (the picks read his threat list, the mechanics his encounter).";
        Player* forced = CountsAsPlayer(who) ? who : nullptr;
        switch (mechanic)
        {
            case TestMechanic::Dominate:
            {
                if (_ringLive)
                    return "A ring is live already (one at a time).";
                std::vector<Player*> picks;
                if (forced)
                    picks.push_back(forced);
                else
                    picks = PickMarks(Tune::kMarks(_heroic));
                if (picks.empty())
                    return "Nobody to mark (he never marks his target).";
                StartMarks(picks, "gm");
                break;
            }
            case TestMechanic::Chain:
            {
                if (_ringLive)
                    return "A ring is live already (one at a time).";
                std::vector<Player*> picks;
                for (Player* p : FightPlayers())
                    if (p != me->GetVictim() && !IsMarked(p) && !IsSeized(p))
                        picks.push_back(p);
                if (picks.empty())
                    return "Nobody to mark.";
                StartMarks(picks, "chain-gm");
                break;
            }
            case TestMechanic::Pain:
                if (!CastPain(forced))
                    return "Nobody to afflict (everyone has it already).";
                break;
            case TestMechanic::Heal:
                if (_bars.Busy(me))
                    return "He is casting already.";
                if (!StartHeal())
                    return "The engine refused it (a kick locked Holy?).";
                break;
            case TestMechanic::Bolt:
                if (_bars.Busy(me))
                    return "He is casting already.";
                if (!StartBolt())
                    return "The engine refused it (a kick locked Shadow?) or he has no target.";
                break;
        }
        return {};
    }

    bool HeroicNumbers() const { return _heroic; }

    std::string TestState() const
    {
        return Acore::StringFormat("t={}s heroic={} hp={:.1f} ring={} marked={} chain-queued={} batches={} marks={} "
            "dispelled={} chained={} heals={} kicked={} bolts={} pains={} next: dominate {} ms, pain {} ms, "
            "bolt {} ms, heal {} ms", _clockMs / 1000, _heroic ? 1 : 0, me->GetHealthPct(), _ringLive ? 1 : 0,
            _batch.size(), _chain.size(), _batches, _marks, _dispelled, _chained, _heals, _kicks, _bolts, _pains,
            _dominateDue > _clockMs ? _dominateDue - _clockMs : 0, _painDue > _clockMs ? _painDue - _clockMs : 0,
            _boltDue > _clockMs ? _boltDue - _clockMs : 0, _healDue > _clockMs ? _healDue - _clockMs : 0);
    }

private:
    void Log(char const* what, std::string const& detail = {}) const
    {
        LogFiring(me, kKey, what, uint32(_clockMs), detail);
    }

    // The players on his threat list the fight acts on.
    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
        {
            Unit* unit = ref->GetVictim();
            Player* player = unit ? unit->ToPlayer() : nullptr;
            if (CountsAsPlayer(player) && player->IsInMap(me))
                out.push_back(player);
        }
        return out;
    }

    bool IsMarked(Player const* p) const
    {
        return p && p->HasAura(SPELL_RG_MARK, me->GetGUID());
    }

    bool IsSeized(Player const* p) const
    {
        return p && p->HasAura(SPELL_RG_SEIZED, me->GetGUID());
    }

    // ----------------------------------------------------------------------------------------------------------------
    // RG1 Dominate Mind
    // ----------------------------------------------------------------------------------------------------------------

    // The 20 s beat. A ring still live holds the batch back (the next beat's marks would share its aura).
    void DominateBeat()
    {
        if (_ringLive)
        {
            _dominateDue = _clockMs + Tune::kRingRetryMs;
            return;
        }
        std::vector<Player*> const picks = PickMarks(Tune::kMarks(_heroic));
        if (picks.empty())
        {
            Log("dominate-none", "nobody to mark (rule 15: again in 1 s)");
            _dominateDue = _clockMs + Tune::kPickRetryMs;
            return;
        }
        StartMarks(picks, "beat");
        _dominateDue = NextBeat(_dominateDue, _clockMs, Tune::kDominateEveryMs);
    }

    // Random non-tank players (never his target: a seized tank would drop him on the group, and an 8 yd ring on the
    // tank pushes the melee off him), never one already marked or seized.
    std::vector<Player*> PickMarks(uint32 count)
    {
        DungeonKit::PickRule rule;
        rule.nonTank = true;
        GuidSet busy;
        for (Player* p : FightPlayers())
            if (IsMarked(p) || IsSeized(p))
                busy.insert(p->GetGUID());
        DungeonKit::ExcludeGuids(rule, busy);
        return DungeonKit::PickPlayers(me, rule, count);
    }

    // The marks, their emote and the one registry Spread that carries them. The marks are triggered and instant (never
    // a bar); the Spread's carriers are whoever holds the mark aura when it lands (SelfTrigger), so a dispel takes a
    // player's ring away. The mark's aura is longer than the ring's warning: the carrier still holds it at the burst.
    void StartMarks(std::vector<Player*> const& picks, char const* why)
    {
        _batch.clear();
        std::string names;
        for (Player* p : picks)
        {
            me->CastSpell(p, SPELL_RG_MARK, true);
            Talk(EMOTE_RG_MARK, p);
            _batch.push_back(p->GetGUID());
            names += " " + p->GetName();
        }
        float const pct = Tune::kBurstPct(_heroic);
        MechanicRef ref = Mechanic::Spread(me, Tune::kBurstYd, Ms(Tune::kMarkWarnMs));
        if (!ref.IsValid())
        {
            Log("dominate-refused", Acore::StringFormat("why={} (the registry refused the ring)", why));
            for (Player* p : picks)
                p->RemoveAurasDueToSpell(SPELL_RG_MARK, me->GetGUID());
            _batch.clear();
            return;
        }
        ref.SelfTrigger(SPELL_RG_MARK, 1).Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_SHADOW)
            .Spell(SPELL_RG_BURST).Weakened().Within(BoundsOf(RagglesnoutArena())).Tag(TAG_RG_DOMINATE);
        ref.OnResolve(OnRagglesnout([](boss_ragglesnout_rework& ai, BossMechanics::ResolveResult const& result)
        {
            ai.MarksLand(result);
        }));
        _ring = ref.Handle();
        _ringLive = true;
        _ringLostAt = _clockMs + Tune::kMarkWarnMs + Tune::kRingLostMs;
        ++_batches;
        _marks += uint32(picks.size());
        Log("dominate", Acore::StringFormat("why={} n={} pct={:.0f} yd={:.0f} marked:{}", why, picks.size(), pct,
            Tune::kBurstYd, names));
    }

    // The ring has resolved (the registry's one report): every player still marked is seized and bursts' look plays on
    // them; a mark a dispel took is counted. Heroic: every player the burst hit is queued to be marked next.
    void MarksLand(BossMechanics::ResolveResult const& result)
    {
        if (!_ringLive || result.mechanicId != _ring.id)
            return;
        _ringLive = false;
        _ring = MechanicHandle();

        std::vector<Player*> carriers;
        for (Player* p : FightPlayers())
            if (IsMarked(p))
                carriers.push_back(p);
        uint32 const dispelled = uint32(_batch.size()) > carriers.size() ? uint32(_batch.size() - carriers.size()) : 0;
        _dispelled += dispelled;
        _batch.clear();
        for (Player* p : carriers)
        {
            p->RemoveAurasDueToSpell(SPELL_RG_MARK, me->GetGUID());
            me->CastSpell(p, SPELL_RG_SEIZED, true);
            p->CastSpell(p, SPELL_RG_BURST_LOOK, true);
        }

        std::vector<BurstHit> hits;
        for (ObjectGuid const& guid : result.hits)
        {
            if (!guid.IsPlayer())
                continue;
            Player* p = ObjectAccessor::GetPlayer(*me, guid);
            if (!p || !p->IsInMap(me))
                continue;
            BurstHit hit;
            hit.id = guid.GetRawValue();
            hit.tank = p == me->GetVictim();
            hit.alive = CountsAsPlayer(p);
            hit.busy = IsSeized(p) || IsMarked(p);
            hits.push_back(hit);
        }
        _chain.clear();
        for (uint64 const id : ChainMarks(_heroic, hits))
            _chain.push_back(ObjectGuid(id));
        Log("burst", Acore::StringFormat("seized={} dispelled={} hit={} chain-next={} pct={:.0f}", carriers.size(),
            dispelled, hits.size(), _chain.size(), Tune::kBurstPct(_heroic)));
    }

    // Everyone Is His (heroic): the players a burst hit are marked next, as soon as the ring is free (the next tick).
    void StartChain()
    {
        if (_chain.empty() || _ringLive)
            return;
        std::vector<Player*> picks;
        for (ObjectGuid const& guid : _chain)
        {
            Player* p = ObjectAccessor::GetPlayer(*me, guid);
            if (CountsAsPlayer(p) && p->IsInMap(me) && p != me->GetVictim() && !IsMarked(p) && !IsSeized(p))
                picks.push_back(p);
        }
        _chain.clear();
        if (picks.empty())
            return;
        _chained += uint32(picks.size());
        StartMarks(picks, "chain");
    }

    // A ring the registry no longer reports (canceled, or no carrier left to resolve): given up a while after its
    // warning so the next batch is not held for good.
    void WatchRing()
    {
        if (!_ringLive || _clockMs < _ringLostAt)
            return;
        _ringLive = false;
        _ring = MechanicHandle();
        uint32 cleared = 0;
        for (Player* p : FightPlayers())
            if (IsMarked(p))
            {
                p->RemoveAurasDueToSpell(SPELL_RG_MARK, me->GetGUID());
                ++cleared;
            }
        _dispelled += uint32(_batch.size()) > cleared ? uint32(_batch.size()) - cleared : 0;
        _batch.clear();
        Log("ring-lost", Acore::StringFormat("cleared={} (no report from the registry)", cleared));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // RG4 Shadow Word: Pain
    // ----------------------------------------------------------------------------------------------------------------

    void PainBeat()
    {
        if (!CastPain(nullptr))
        {
            Log("pain-none", "everyone has it (rule 15: again in 1 s)");
            _painDue = _clockMs + Tune::kPickRetryMs;
            return;
        }
        _painDue = NextBeat(_painDue, _clockMs, Tune::kPainEveryMs);
    }

    // A random player (the tank included, rule 93) who is not in it already (rule 46). `forced`: the `.dbtest` target.
    bool CastPain(Player* forced)
    {
        Player* target = forced;
        if (!target)
        {
            DungeonKit::PickRule rule = RandomPlayerRule();
            GuidSet afflicted;
            for (Player* p : FightPlayers())
                if (p->HasAura(SPELL_RG_PAIN, me->GetGUID()))
                    afflicted.insert(p->GetGUID());
            DungeonKit::ExcludeGuids(rule, afflicted);
            target = DungeonKit::PickPlayer(me, rule);
        }
        if (!target)
            return false;
        // The tick is the kit's spell_dungeon_refflat_periodic (2% normal, 4% heroic in the effect; the tank row on
        // the tank), so no base point rides with the cast.
        me->CastSpell(target, SPELL_RG_PAIN, true);
        ++_pains;
        Log("pain", Acore::StringFormat("target={} tank={} pct={:.0f}", target->GetName(),
            target == me->GetVictim() ? 1 : 0, Tune::kPainPct(_heroic)));
        return true;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // RG2 Heal, RG3 Shadow Bolt (the two bars)
    // ----------------------------------------------------------------------------------------------------------------

    bool StartHeal()
    {
        int32 const pct = int32(Tune::kHealPct(_heroic));
        DungeonKit::BarStart const start = _bars.Start(me, me, kHealBar, &pct);
        if (start != DungeonKit::BarStart::Started)
        {
            _healDue = _clockMs + DungeonKit::BarLatch::RetryMs(kHealBar);
            return false;
        }
        _healDue = _clockMs + Tune::kHealEveryMs;
        Mechanic::NoteNextCastIn(me, SPELL_RG_HEAL, Ms(Tune::kHealEveryMs));
        Log("heal-cast", Acore::StringFormat("pct={:.0f} of his health", Tune::kHealPct(_heroic)));
        return true;
    }

    bool StartBolt()
    {
        Unit* victim = me->GetVictim();
        if (!victim)
        {
            _boltDue = _clockMs + Tune::kPickRetryMs;
            return false;
        }
        int32 const amount = int32(DungeonKit::RefFlatOn(me, victim, Tune::kBoltPct(_heroic)));
        DungeonKit::BarStart const start = _bars.Start(me, victim, kBoltBar, &amount);
        if (start != DungeonKit::BarStart::Started)
        {
            _boltDue = _clockMs + DungeonKit::BarLatch::RetryMs(kBoltBar);
            return false;
        }
        _boltDue = NextBeat(_boltDue, _clockMs, Tune::kBoltEveryMs);
        Mechanic::NoteNextCastIn(me, SPELL_RG_SHADOW_BOLT, Ms(_boltDue - _clockMs));
        return true;
    }

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        bool const heal = r.tag == TAG_RG_HEAL_BAR;
        if (!heal && r.tag != TAG_RG_BOLT_BAR)
            return;
        if (r.Landed())
        {
            if (heal)
            {
                ++_heals;
                Log("heal-lands", Acore::StringFormat("pct={:.0f} (not kicked)", Tune::kHealPct(_heroic)));
            }
            else
                ++_bolts;
            return;
        }
        if (r.end == DungeonKit::BarEnd::Died)
            return;
        if (r.CountsAsKick())
        {
            ++_kicks;
            Log(heal ? "heal-kicked" : "bolt-kicked", Acore::StringFormat("kicks={}", _kicks));
            return;
        }
        if (r.retryMs)      // a lost bar (no kick): again soon
            (heal ? _healDue : _boltDue) = _clockMs + r.retryMs;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Boss data, plumbing, cleanup
    // ----------------------------------------------------------------------------------------------------------------

    // The bots: interrupt Heal first, then Shadow Bolt; dispel the mark first, then Pain. No kill order, no adds.
    void Describe()
    {
        BossMechanics::Descriptor d;
        d.interrupts.emplace_back(uint32(NPC_RAGGLESNOUT), uint32(SPELL_RG_HEAL), Tune::kHealKickPriority(_heroic),
            Ms(Tune::kHealEveryMs));
        d.interrupts.emplace_back(uint32(NPC_RAGGLESNOUT), uint32(SPELL_RG_SHADOW_BOLT), Tune::kBoltKickPriority,
            Ms(Tune::kBoltEveryMs));
        d.dispels.emplace_back(uint32(SPELL_RG_MARK), Tune::kMarkDispelPriority);
        d.dispels.emplace_back(uint32(SPELL_RG_PAIN), Tune::kPainDispelPriority);
        Mechanic::Describe(me, std::move(d));
    }

    static boss_ragglesnout_rework* From(Map* map, ObjectGuid guid)
    {
        Creature* boss = map ? map->GetCreature(guid) : nullptr;
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_ragglesnout_rework*>(boss->AI());
    }

    // Runs `fn(ai, result)` on this boss when the registry calls back, if he is still there. Captures the map and the
    // guid only (a lambda the registry keeps must not hold a Unit*).
    template <typename Fn>
    std::function<void(BossMechanics::ResolveResult const&)> OnRagglesnout(Fn fn)
    {
        Map* map = me->GetMap();
        ObjectGuid const guid = me->GetGUID();
        return [map, guid, fn](BossMechanics::ResolveResult const& result)
        {
            if (boss_ragglesnout_rework* ai = From(map, guid))
                fn(*ai, result);
        };
    }

    // RB-1: every aura, shape, bar and clock of a pull, in one place (reset, engage, evade, death).
    void Cleanup()
    {
        _engaged = false;
        if (_ring)
            Mechanic::Cancel(me, _ring);
        _ring = MechanicHandle();
        _ringLive = false;
        _batch.clear();
        _chain.clear();
        if (me->IsAlive())
            _bars.Cancel(me);
        _bars.Reset();
        if (me->IsInWorld())
            for (auto const& ref : me->GetMap()->GetPlayers())
                if (Player* p = ref.GetSource())
                    for (uint32 const spell : { uint32(SPELL_RG_MARK), uint32(SPELL_RG_SEIZED), uint32(SPELL_RG_PAIN) })
                        p->RemoveAurasDueToSpell(spell, me->GetGUID());
        _clockMs = 0;
        _dominateDue = 0;
        _painDue = 0;
        _boltDue = 0;
        _healDue = 0;
        _ringLostAt = 0;
        _batches = 0;
        _marks = 0;
        _dispelled = 0;
        _chained = 0;
        _heals = 0;
        _kicks = 0;
        _bolts = 0;
        _pains = 0;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::BarLatch _bars{ kLogDungeon, kKey };    // rule 86: the Heal and the Shadow Bolt
    MechanicHandle _ring;                       // the live Spread on the marked (one at a time)
    std::vector<ObjectGuid> _batch;             // the marks of the live ring (for the dispel count)
    std::vector<ObjectGuid> _chain;             // heroic: the players the last burst hit, marked as the ring frees
    uint64 _clockMs = 0;                        // ms since the pull: every timer of the fight
    uint64 _dominateDue = 0;
    uint64 _painDue = 0;
    uint64 _boltDue = 0;
    uint64 _healDue = 0;
    uint64 _ringLostAt = 0;
    uint32 _batches = 0;
    uint32 _marks = 0;
    uint32 _dispelled = 0;
    uint32 _chained = 0;
    uint32 _heals = 0;
    uint32 _kicks = 0;
    uint32 _bolts = 0;
    uint32 _pains = 0;
    bool _heroic = false;
    bool _engaged = false;
    bool _ringLive = false;                     // a Dominate Mind ring is waiting to land (one at a time)
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest rfd ragglesnout <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_ragglesnout_rework* FindRagglesnoutAI(ChatHandler* handler)
    {
        Creature* boss = RazorfenDownsTest::FindBoss(handler, Ragglesnout::kEntry);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_ragglesnout_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}", "Ragglesnout is not running boss_ragglesnout_rework (check ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_ragglesnout_rework::TestMechanic mechanic, char const* what)
    {
        boss_ragglesnout_rework* ai = FindRagglesnoutAI(handler);
        if (!ai)
            return false;
        Player* who = handler->GetSession() ? handler->getSelectedPlayerOrSelf() : nullptr;
        std::string const error = ai->TestFire(mechanic, who);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Ragglesnout: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        // No slot: the state line reads TO_BE_DECIDED; `.dbtest rfd state` prints the roll and the kill flag.
        return RazorfenDownsTest::ShowBossInfo(handler, Ragglesnout::kEntry, kBossCount);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_ragglesnout_rework* ai = FindRagglesnoutAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Ragglesnout: {}", ai->TestState());
        return true;
    }

    bool HandleDominate(ChatHandler* handler)
    {
        return Fire(handler, boss_ragglesnout_rework::TestMechanic::Dominate,
            "Dominate Mind (RG1: the selected player, else the beat's random pick)");
    }

    bool HandleChain(ChatHandler* handler)
    {
        return Fire(handler, boss_ragglesnout_rework::TestMechanic::Chain,
            "Dominate Mind on everyone but his target (the heroic chain's size)");
    }

    bool HandlePain(ChatHandler* handler)
    {
        return Fire(handler, boss_ragglesnout_rework::TestMechanic::Pain,
            "Shadow Word: Pain (RG4: the selected player, else random)");
    }

    bool HandleHeal(ChatHandler* handler)
    {
        return Fire(handler, boss_ragglesnout_rework::TestMechanic::Heal, "Heal (RG2: any health, the bar)");
    }

    bool HandleBolt(ChatHandler* handler)
    {
        return Fire(handler, boss_ragglesnout_rework::TestMechanic::Bolt, "Shadow Bolt (RG3: on his target)");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",     HandleInfo,     SEC_GAMEMASTER, Console::No },
            { "state",    HandleState,    SEC_GAMEMASTER, Console::No },
            { "dominate", HandleDominate, SEC_GAMEMASTER, Console::No },
            { "chain",    HandleChain,    SEC_GAMEMASTER, Console::No },
            { "pain",     HandlePain,     SEC_GAMEMASTER, Console::No },
            { "heal",     HandleHeal,     SEC_GAMEMASTER, Console::No },
            { "bolt",     HandleBolt,     SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_ragglesnout_rework()
{
    RegisterDungeonReworkCreatureAI(boss_ragglesnout_rework, RazorfenDownsRework::kInstanceScriptName);
    RazorfenDownsTest::RegisterBoss(kKey, TestCommands());
}
