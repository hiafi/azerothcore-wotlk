/*
 * mod-dungeon-bosses, Dire Maul D3: Lethtendris (14327) with Pimgib (14349), "the dose and the withdrawal". Build spec
 * docs/dungeons/dire-maul-1-east.md "Lethtendris with Pimgib" (LT1-LT11, Build spec 620-679); handoff section 3.5 D3
 * digest, 3.6, 3.8 (NAVMESH east_leth), 3.9 row 3, section 10. Bound by apps/dbc-tools
 * source/npcs/dire_maul/lethtendris.py (SmartAI off: the D3 rev drops her rows 0-5 and his rows 0-2, her patrol and his
 * follower row, moves Pimgib to the Web and places the Web 301499 with its Flow stalker 301640). Pure rules:
 * LethtendrisLogic.h.
 *
 *   LT1 The Flow: while Pimgib lives he channels the Web's magic into her (the stalker's beam into him, his into her)
 *       and she gains a Gorged stack every 5 s from 5 s after the pull or the summon, no cap: +15% to her three casts
 *       a stack (and her melee), emote line 1, she grows 4% a stack (to 15 stacks).
 *   LT2-LT4 her loop with no pause: Void Bolt (3 s, the tank, 40% / 50%), Void Arc (2.5 s, a random player, 25% /
 *       30%, then up to 2 jumps, each the nearest unstruck player within 10 yd of the last), Shadow Bolt Volley (3 s,
 *       everyone, 15% / 20%), each times Gorged. All three kickable, cast triggered so a kick never locks her school:
 *       the next cast starts at once (the Azuregos pattern; no core change).
 *   LT5-LT7 Pimgib dies (the group's choice): her stacks are spent, her bar is stopped, yell line 2, Withdrawal 20 s
 *       (+50% damage taken a stack spent); her casts stop and she melees.
 *   LT6 Pimgib answers a player within 8 yd with Blast Wave: a 2 s bar, a registry circle of 10 yd on him, 50% / 70%
 *       Fire and a 50% slow for 6 s; 10 s cooldown. Cancelled if he dies in the bar.
 *   LT8 during Withdrawal a missile a second at a random player (the tank included), 8% / 12%, not scaled.
 *   LT9 as Withdrawal ends she casts Come Back, Pimgib (3 s, yell line 3): he stands again at the Web at full health,
 *       joins the fight and the Flow starts from zero; her loop restarts at Void Bolt. A pull with Pimgib dead or
 *       missing starts here.
 *   LT10 heroic: at 210 s yell line 4 and Starved: 50% to every player of the fight every second (the hard enrage).
 *
 * Boss data: the interrupt list (Void Arc 3, Shadow Bolt Volley 2, Void Bolt 1); Pimgib ignored until she holds 4
 * Gorged, then the DPS's first target (BM-D1's OwnerStacksAtLeast, F23); the tank parks her in a donut 15-50 yd round
 * the Web (F24); a 10 yd ranged Spread while she is fed. Every firing logs one INFO line "dire-maul-build lethtendris
 * <mechanic> ... hp=<pct> t=<s>"; `.dbtest diremaul lethtendris info|state|cast|stack|cut|summon|starved` fires one on
 * demand.
 *
 * Mirrored stock code (AGENTS.md credit rule): none (the stock fight was nine SmartAI rows).
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DireMaulKit.h"
#include "DireMaulRework.h"
#include "DireMaulTestCommand.h"
#include "DungeonKit.h"
#include "DungeonKitFields.h"
#include "Group.h"
#include "InstanceScript.h"
#include "LethtendrisLogic.h"
#include "LootMgr.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "ThreatManager.h"
#include <algorithm>
#include <limits>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace DireMaulRework;
using namespace DireMaulLethtendris;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;

namespace
{
    char constexpr kKey[] = "lethtendris";
    // Her three bars and the summon (section 7 #8 A, the Azuregos pattern): TRIGGERED_IGNORE_GCD makes the cast
    // triggered (Spell::IsTriggered), so Spell::CheckCast skips Creature::IsSpellProhibited and a kick's school lockout
    // never refuses the next bar; the cast time and the bar stay (TRIGGERED_CAST_DIRECTLY is not set), and
    // Spell::EffectInterruptCast has no triggered check, so the bars stay kickable.
    TriggerCastFlags constexpr kBarCastFlags = TRIGGERED_IGNORE_GCD;
    uint8 constexpr kKickVoidArc = 3;       // SP "Bots": Void Arc, Shadow Bolt Volley, Void Bolt, in that order
    uint8 constexpr kKickVolley = 2;
    uint8 constexpr kKickVoidBolt = 1;
    int8 constexpr kPimgibTargetPriority = 2;

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    Position PosOf(Point3 const& p)
    {
        return Position(p.x, p.y, p.z, p.o);
    }

    // Pimgib, alive or dead, through the instance's guid key (kGuidPimgib), else the nearest on the map.
    Creature* FindPimgib(Creature* from)
    {
        if (!from)
            return nullptr;
        if (InstanceScript* instance = from->GetInstanceScript())
            if (ObjectGuid const guid = instance->GetGuidData(kGuidPimgib))
                if (Creature* pimgib = from->GetMap()->GetCreature(guid))
                    return pimgib;
        if (Creature* pimgib = from->FindNearestCreature(NPC_PIMGIB, 200.f, true))
            return pimgib;
        return from->FindNearestCreature(NPC_PIMGIB, 200.f, false);
    }

    Creature* FindLethtendris(Creature* from)
    {
        if (!from)
            return nullptr;
        if (InstanceScript* instance = from->GetInstanceScript())
            if (ObjectGuid const guid = instance->GetGuidData(kGuidBossBase + BOSS_LETHTENDRIS))
                if (Creature* boss = from->GetMap()->GetCreature(guid))
                    return boss;
        return from->FindNearestCreature(NPC_LETHTENDRIS, 200.f, true);
    }
}

struct boss_lethtendris_rework : public BossAI
{
    // A loop bar in flight (LT2-LT4).
    struct Bar
    {
        uint32 spell = 0;
        LoopCast cast = LoopCast::VoidBolt;
        ObjectGuid target;
        uint64 startMs = 0;
    };

    explicit boss_lethtendris_rework(Creature* creature)
        : BossAI(creature, BOSS_LETHTENDRIS), _arena(LethtendrisArena(), LeashOptions(kKey)),
          _floor(LethtendrisArena()), _bounds(BoundsOf(LethtendrisBotArena())),
          _nativeScale(creature->GetNativeObjectScale())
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
        RestorePimgib();
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup();      // a `.dbtest` firing out of combat may have left something behind
        _heroic = IsHeroicMap(me);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_LETHTENDRIS;
        Mechanic::BeginEncounter(me, options);
        Describe();
        _arena.Engage(me);

        Creature* pimgib = FindPimgib(me);
        bool const pimgibAlive = pimgib && pimgib->IsAlive();
        if (pimgibAlive && who)
            pimgib->EngageWithTarget(who);
        _cycle.Start(_clockMs, pimgibAlive);
        _pimgibAlive = pimgibAlive;
        if (_cycle.Fed())
            StartFed();
        Park();
        Talk(YELL_AGGRO);
        OnBossPull(me, kKey);
        Log("pull", Acore::StringFormat("pimgib={} heroic={}", pimgibAlive ? "alive" : "missing", _heroic ? 1 : 0));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Cleanup();
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
        RestorePimgib();
    }

    void JustDied(Unit* killer) override
    {
        Talk(YELL_DEATH);
        Log("death", Acore::StringFormat("cuts={} summons={} kicks={} casts={} starved={} killer={}", _cycle.Cuts(),
            _cycle.Summons(), _kicks, _castsLanded, _starved ? 1 : 0, killer ? killer->GetName() : "none"));
        Cleanup();
        // Her death ends the Flow: a living Pimgib goes (the respawn hold keeps him away while the slot is DONE; her
        // own _JustDied writes DONE, so the backstop's wait for both halves never matters here).
        if (Creature* pimgib = FindPimgib(me))
        {
            if (pimgib->IsAlive())
                pimgib->DespawnOrUnsummon();
            else
                FillPimgibCorpse(pimgib, killer);
        }
        StopBeams();
        BossAI::JustDied(killer);
    }

    // R13 A (R-1-LOOT m2): Pimgib's loot rolls once per fight, on the corpse standing at her death. His deaths while
    // she fights drop nothing (npc_pimgib_rework::JustDied empties them); this fills the standing corpse once, the way
    // Unit::Kill does: the group's round robin looter (UpdateLooterGuid, SendLooter), his template's lootid (the heroic
    // template's on heroic: Creature::InitEntry makes it his template) and his gold. The group roll itself starts when
    // someone opens the corpse (Player::SendLoot on LOOT_NONE), as for any kill. The corpse timer restarts here.
    void FillPimgibCorpse(Creature* pimgib, Unit* killer)
    {
        if (!pimgib->GetLootMode())
            return;
        Player* looter = pimgib->GetLootRecipient();
        if (!looter || !looter->IsInMap(pimgib))
            looter = killer ? killer->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
        if (!looter || !looter->IsInMap(pimgib))
            looter = me->GetLootRecipient();
        if (!looter || !looter->IsInMap(pimgib))
        {
            Log("pimgib-loot", "no looter on the map: the corpse stays empty");
            return;
        }
        Group* group = looter->GetGroup();
        if (group)
        {
            group->UpdateLooterGuid(pimgib, true);
            if (group->GetLooterGuid() && group->GetLootMethod() != FREE_FOR_ALL)
                if (Player* next = ObjectAccessor::FindPlayer(group->GetLooterGuid()))
                    looter = next;
        }
        pimgib->SetLootRecipient(looter);
        Loot& loot = pimgib->loot;
        loot.clear();
        if (uint32 const lootId = pimgib->GetCreatureTemplate()->lootid)
            loot.FillLoot(lootId, LootTemplates_Creature, looter, false, false, pimgib->GetLootMode(), pimgib);
        loot.generateMoneyLoot(pimgib->GetCreatureTemplate()->mingold, pimgib->GetCreatureTemplate()->maxgold);
        if (group)
        {
            group->SendLooter(pimgib, group->GetLootMethod() != FREE_FOR_ALL ? looter : nullptr);
            if (!loot.empty())
                group->UpdateLooterGuid(pimgib);
        }
        if (!loot.isLooted())
            pimgib->SetDynamicFlag(UNIT_DYNFLAG_LOOTABLE);
        pimgib->SetCorpseRemoveTime(pimgib->GetCorpseDelay());     // his corpse may be 23 s old: a full timer again
        Log("pimgib-loot", Acore::StringFormat("items={} looter={} lootid={}", loot.items.size(), looter->GetName(),
            pimgib->GetCreatureTemplate()->lootid));
    }

    // A loop bar or the summon finished.
    void OnSpellCast(SpellInfo const* spell) override
    {
        if (!spell)
            return;
        if (_bar.spell && spell->Id == _bar.spell)
        {
            Bar const bar = _bar;
            _bar = Bar();
            ResolveBar(bar);
            _nextCast = NextCast(bar.cast);
            return;
        }
        if (spell->Id == SPELL_COME_BACK && _summonBar)
        {
            _summonBar = false;
            FinishSummon();
        }
    }

    // A bar ended early: a kick (the next cast starts at once), or her own stop (the cut; flagged).
    void OnSpellFailed(SpellInfo const* spell) override
    {
        if (!spell || _selfInterrupt)
            return;
        if (_bar.spell && spell->Id == _bar.spell)
        {
            Bar const bar = _bar;
            _bar = Bar();
            ++_kicks;
            _nextCast = NextCast(bar.cast);
            Log("interrupted", Acore::StringFormat("cast={} stacks={} next={}", LoopCastName(bar.cast), _cycle.Stacks(),
                LoopCastName(_nextCast)));
            return;
        }
        if (spell->Id == SPELL_COME_BACK && _summonBar)
        {
            _summonBar = false;
            _summonRetryAt = _clockMs + Tune::kRetryMs;
            Log("summon-stopped", "");
        }
    }

    void UpdateAI(uint32 diff) override
    {
        DireMaulRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!me->IsEngaged())
        {
            _idleBeamMs += diff;
            if (_idleBeamMs >= Tune::kReassertMs)
            {
                _idleBeamMs = 0;
                Creature* pimgib = FindPimgib(me);
                KeepBeams(pimgib && pimgib->IsAlive() ? pimgib : nullptr);
            }
        }
        if (!UpdateVictim())
            return;
        _clockMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off her floor, or nobody on it for 10 s: evading

        WatchPimgib();
        UpdateFlow();
        UpdateStarved();
        UpdateMissiles();
        UpdateBlastWave();
        Reassert(diff);
        UpdateParkAndWeb();
        WatchBar();
        UpdateSummon();
        UpdateLoop();
        if (me->HasUnitState(UNIT_STATE_CASTING))
            return;
        DoMeleeAttackIfReady();     // LT11: only when nothing can be cast (Withdrawal, a refused bar)
    }

    // ----------------------------------------------------------------------------------------------------------------
    // LT1 the Flow, LT5 / LT7 the cut, LT9 the summon
    // ----------------------------------------------------------------------------------------------------------------

    void StartFed()
    {
        _nextCast = LoopCast::VoidBolt;     // the loop restarts at Void Bolt (restart offset 0)
        _loopRetryAt = 0;
        if (_spread)
            Mechanic::Cancel(me, _spread);
        BossMechanics::Eligibility ranged;
        ranged.roles = BossMechanics::Role::Ranged | BossMechanics::Role::Healer;
        MechanicRef ref = Mechanic::Spread(me, Tune::kSpreadYd, Ms(Tune::kSpreadWarnMs));
        ref.Persistent(Ms(Tune::kSpreadMs), Ms(Tune::kSpreadTickMs)).Eligible(ranged).NoFillTimer().Within(_bounds)
            .Tag(kTagVoidArc);
        _spread = ref.Handle();
        Log("fed", Acore::StringFormat("summons={} spread={}", _cycle.Summons(), _spread ? 1 : 0));
    }

    // Pimgib's death (polled every tick, in any phase): a cut while he fed her.
    void WatchPimgib()
    {
        Creature* pimgib = FindPimgib(me);
        bool const alive = pimgib && pimgib->IsAlive();
        if (_pimgibAlive && !alive)
            OnPimgibDied();
        _pimgibAlive = alive;
        if (!alive)
            return;
        // A summoned Pimgib joins the fight (his threat list from hers; no threat added).
        if (_engagePimgib)
        {
            _engagePimgib = false;
            for (Player* player : FightPlayers())
                pimgib->EngageWithTarget(player);
        }
    }

    void OnPimgibDied()
    {
        if (_blastHandle)
        {
            Mechanic::Cancel(me, _blastHandle);     // his blast dies with him
            _blastHandle = MechanicHandle();
            _blastLandAt = 0;
            Log("blast-wave-cancelled", "pimgib died in the bar");
        }
        std::optional<uint32> const spent = _cycle.PimgibDied(_clockMs);
        if (!spent)
            return;     // not fed (a `.dbtest` cut outside the feed): nothing to spend
        StopBeams();
        if (_spread)
        {
            Mechanic::Cancel(me, _spread);
            _spread = MechanicHandle();
        }
        // Her bar stops (flagged: not a kick).
        _selfInterrupt = true;
        me->InterruptNonMeleeSpells(false);
        _selfInterrupt = false;
        _bar = Bar();
        SetGorged(0);
        Talk(YELL_WITHDRAWAL);
        me->CastCustomSpell(SPELL_WITHDRAWAL, SPELLVALUE_BASE_POINT0, WithdrawalPct(*spent), me,
            TRIGGERED_FULL_MASK);
        _missileDue = _clockMs + Tune::kMissileEveryMs;
        Log("cut", Acore::StringFormat("n={} spent={} taken=+{}% withdrawal={}s", _cycle.Cuts(), *spent,
            WithdrawalPct(*spent), Tune::kWithdrawalMs / 1000));
    }

    void UpdateFlow()
    {
        FlowTick const tick = _cycle.Update(_clockMs);
        if (tick.stacksAdded)
        {
            SetGorged(_cycle.Stacks());
            Talk(EMOTE_GORGED);
            Log("gorged", Acore::StringFormat("stacks={} damage=+{:.0f}%", _cycle.Stacks(),
                FedDamagePct(_cycle.Stacks())));
        }
        if (tick.ceilingHit && !_ceilingLogged)
        {
            _ceilingLogged = true;
            Log("gorged-ceiling", Acore::StringFormat("stacks={} (rule 48: the client's counter)", _cycle.Stacks()));
        }
        if (tick.withdrawalOver)
        {
            me->RemoveAurasDueToSpell(SPELL_WITHDRAWAL);
            _summonRetryAt = _clockMs;
            Log("withdrawal-over", Acore::StringFormat("missiles={}", _missiles));
        }
    }

    // LT9: the Come Back bar while the cycle waits on the summon (a refused or stopped bar tries again in 1 s).
    void UpdateSummon()
    {
        if (_cycle.Phase() != FlowPhase::Summon || _summonBar || _clockMs < _summonRetryAt)
            return;
        if (me->HasUnitState(UNIT_STATE_CASTING))
            return;
        if (!StartSummon())
            _summonRetryAt = _clockMs + Tune::kRetryMs;
    }

    bool StartSummon()
    {
        SpellCastResult const result = me->CastSpell(me, SPELL_COME_BACK, kBarCastFlags);
        if (result != SPELL_CAST_OK)
        {
            Log("summon-refused", Acore::StringFormat("result={}", uint32(result)));
            return false;
        }
        _summonBar = true;
        _summonBarStart = _clockMs;
        Talk(YELL_COME_BACK);
        return true;
    }

    void FinishSummon()
    {
        Creature* pimgib = FindPimgib(me);
        if (pimgib && !pimgib->IsAlive())
            pimgib->Respawn(true);
        else if (!pimgib)
            me->GetMap()->ForceCreatureRespawn(kSpawnPimgib);
        pimgib = FindPimgib(me);
        if (!pimgib || !pimgib->IsAlive())
        {
            Log("summon-failed", "Pimgib did not stand again; retry in 1 s");
            _summonRetryAt = _clockMs + Tune::kRetryMs;
            return;
        }
        pimgib->SetFullHealth();
        _engagePimgib = true;
        _pimgibAlive = true;
        _cycle.SummonDone(_clockMs);
        StartFed();
        KeepBeams(pimgib);
        Log("summon", Acore::StringFormat("n={}", _cycle.Summons()));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // LT2-LT4 the loop
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateLoop()
    {
        if (!_cycle.Fed() || _bar.spell || _clockMs < _loopRetryAt)
            return;
        if (me->HasUnitState(UNIT_STATE_CASTING))
            return;
        if (!StartCast(_nextCast, nullptr))
            _loopRetryAt = _clockMs + Tune::kRetryMs;
    }

    bool StartCast(LoopCast cast, Player* forced)
    {
        Unit* target = nullptr;
        switch (cast)
        {
            case LoopCast::VoidBolt:
                target = forced ? forced : me->GetVictim();
                break;
            case LoopCast::VoidArc:
                target = forced ? forced : PickFight(_lastArcTarget);
                break;
            default:
                target = me;
                break;
        }
        if (!target)
            return false;
        SpellCastResult const result = me->CastSpell(target, SpellOf(cast), kBarCastFlags);
        if (result != SPELL_CAST_OK)
        {
            Log("cast-refused", Acore::StringFormat("cast={} result={}", LoopCastName(cast), uint32(result)));
            return false;  // rule 15: tried again in 1 s
        }
        _bar.spell = SpellOf(cast);
        _bar.cast = cast;
        _bar.target = target->GetGUID();
        _bar.startMs = _clockMs;
        if (cast == LoopCast::VoidArc)
            _lastArcTarget = target->GetGUID();
        return true;
    }

    // Rule 15 (LESSONS A.2 #5): a bar gone with neither callback lands nothing; the loop moves on.
    void WatchBar()
    {
        if (_bar.spell && !me->FindCurrentSpellBySpellId(_bar.spell)
            && _clockMs > _bar.startMs + CastMsOf(_bar.cast) + Tune::kBarLostSlackMs)
        {
            Log("cast-lost", Acore::StringFormat("cast={}", LoopCastName(_bar.cast)));
            _nextCast = NextCast(_bar.cast);
            _bar = Bar();
        }
        if (_summonBar && !me->FindCurrentSpellBySpellId(SPELL_COME_BACK)
            && _clockMs > _summonBarStart + Tune::kComeBackCastMs + Tune::kBarLostSlackMs)
        {
            _summonBar = false;
            _summonRetryAt = _clockMs;
            Log("summon-lost", "");
        }
    }

    void ResolveBar(Bar const& bar)
    {
        uint32 const stacks = _cycle.Stacks();
        float const pct = ScaledPct(BasePctOf(bar.cast, _heroic), stacks);
        ++_castsLanded;
        switch (bar.cast)
        {
            case LoopCast::VoidBolt:
            {
                Player* target = PlayerOf(bar.target);
                if (!target)
                {
                    Log("void-bolt-fizzled", "the target is gone");
                    return;
                }
                Hit(GuidSet{ target->GetGUID() }, pct, SPELL_SCHOOL_SHADOW, SPELL_VOID_BOLT_HIT);
                Log("void-bolt", Acore::StringFormat("target={} tank={} pct={:.1f} stacks={}", target->GetName(),
                    target == me->GetVictim() ? 1 : 0, pct, stacks));
                return;
            }
            case LoopCast::VoidArc:
                ResolveArc(bar.target, pct, stacks);
                return;
            default:
            {
                GuidSet all;
                for (Player* player : FightPlayers())
                    all.insert(player->GetGUID());
                if (!all.empty())
                    Hit(all, pct, SPELL_SCHOOL_SHADOW, SPELL_VOLLEY_HIT);
                Log("volley", Acore::StringFormat("hit={} pct={:.1f} stacks={}", all.size(), pct, stacks));
                return;
            }
        }
    }

    // LT3: the first struck player, then up to two jumps (each the nearest unstruck player within 10 yd of the last).
    void ResolveArc(ObjectGuid firstGuid, float pct, uint32 stacks)
    {
        Player* first = PlayerOf(firstGuid);
        if (!first)
        {
            Log("void-arc-fizzled", "the target is gone");
            return;
        }
        std::vector<Player*> players{ first };
        for (Player* player : FightPlayers())
            if (player != first)
                players.push_back(player);
        std::vector<ArcPoint> points;
        for (Player* player : players)
            points.push_back({ DungeonKit::PlaneOf(player), player->GetPositionZ() });
        std::vector<std::size_t> const order = ArcChain(points, 0);
        std::string names;
        for (std::size_t k = 0; k < order.size(); ++k)
        {
            Player* struck = players[order[k]];
            Hit(GuidSet{ struck->GetGUID() }, pct, SPELL_SCHOOL_SHADOW, k ? SPELL_VOID_ARC_JUMP_HIT
                : SPELL_VOID_ARC_HIT);
            if (k)
                players[order[k - 1]]->CastSpell(struck, SPELL_VOID_ARC_LOOK, true, nullptr, nullptr, me->GetGUID());
            names += Acore::StringFormat(" {}", struck->GetName());
        }
        Log("void-arc", Acore::StringFormat("target={} tank={} jumps={} pct={:.1f} stacks={} struck:{}",
            first->GetName(), first == me->GetVictim() ? 1 : 0, order.empty() ? 0 : order.size() - 1, pct, stacks,
            names));
    }

    // A registry hit on exact players (the tank row on the tank), no Weakened (SP: penalty none), tag 497.
    void Hit(GuidSet const& targets, float pct, uint8 school, uint32 spell)
    {
        DungeonKit::RegistryHitSpec spec;
        spec.pct = pct;
        spec.tankPct = pct;
        spec.school = school;
        spec.spellId = spell;
        spec.weakened = false;
        spec.tag = kTagHit;
        Track(DungeonKit::RegistryHit(me, targets, spec));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // LT6 Blast Wave (Pimgib), LT8 the leak, LT10 Starved
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateBlastWave()
    {
        Creature* pimgib = _pimgibAlive ? FindPimgib(me) : nullptr;
        if (_blastLandAt && _clockMs >= _blastLandAt)
        {
            _blastLandAt = 0;
            _blastHandle = MechanicHandle();
            if (pimgib && pimgib->IsAlive())
                pimgib->CastSpell(pimgib, SPELL_BLAST_WAVE_LOOK, true);
        }
        if (!pimgib || !pimgib->IsAlive() || !_cycle.Fed())
            return;
        float nearest = std::numeric_limits<float>::max();
        for (Player* player : FightPlayers())
            nearest = std::min(nearest, pimgib->GetExactDist2d(player));
        if (!BlastWaveDue(true, pimgib->HasUnitState(UNIT_STATE_CASTING) || _blastLandAt != 0, _clockMs,
            _blastReadyAt, nearest))
            return;
        StartBlastWave(pimgib, nearest);
    }

    bool StartBlastWave(Creature* pimgib, float nearest)
    {
        SpellCastResult const result = pimgib->CastSpell(pimgib, SPELL_BLAST_WAVE, false);
        if (result != SPELL_CAST_OK)
        {
            Log("blast-wave-refused", Acore::StringFormat("result={}", uint32(result)));
            _blastReadyAt = _clockMs + Tune::kRetryMs;
            return false;
        }
        float const pct = Tune::kBlastWavePct(_heroic);
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(pimgib), Tune::kBlastWaveRadiusYd,
            Ms(Tune::kBlastWaveCastMs));
        ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_FIRE).Spell(SPELL_BLAST_WAVE_HIT)
            .Rider(SPELL_BLAST_WAVE_SLOW).Within(_bounds).Tag(kTagBlastWave);
        _blastHandle = ref.Handle();
        Track(_blastHandle);
        _blastLandAt = _clockMs + Tune::kBlastWaveCastMs;
        _blastReadyAt = _clockMs + Tune::kBlastWaveCooldownMs;
        ++_blasts;
        Log("blast-wave", Acore::StringFormat("n={} nearest={:.1f} pct={:.0f} circle={}", _blasts, nearest, pct,
            _blastHandle ? 1 : 0));
        return true;
    }

    void UpdateMissiles()
    {
        if (_cycle.Phase() != FlowPhase::Withdrawal || _clockMs < _missileDue)
            return;
        _missileDue += Tune::kMissileEveryMs;
        Player* target = PickFight(ObjectGuid::Empty);
        if (!target)
            return;
        float const pct = Tune::kMissilePct(_heroic);
        Hit(GuidSet{ target->GetGUID() }, pct, SPELL_SCHOOL_ARCANE, SPELL_MISSILES_HIT);
        ++_missiles;
    }

    void UpdateStarved()
    {
        if (StarvedDue(_heroic, _starved, _clockMs))
            Starve();
        if (!_starved || _clockMs < _starvedDue)
            return;
        _starvedDue += Tune::kStarvedEveryMs;
        GuidSet all;
        for (Player* player : FightPlayers())
            all.insert(player->GetGUID());
        if (!all.empty())
            Hit(all, Tune::kStarvedPct, SPELL_SCHOOL_SHADOW, SPELL_STARVED_HIT);
    }

    void Starve()
    {
        _starved = true;
        _starvedDue = _clockMs;
        Talk(YELL_STARVED);
        me->CastSpell(me, SPELL_STARVED, true);
        Log("starved", Acore::StringFormat("pct={:.0f} every={}s (the hard enrage)", Tune::kStarvedPct,
            Tune::kStarvedEveryMs / 1000));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Gorged's stacks and size, the beams (rule 25: reasserted every second)
    // ----------------------------------------------------------------------------------------------------------------

    void SetGorged(uint32 stacks)
    {
        uint32 const have = DungeonKit::Stacks(me, SPELL_GORGED, me->GetGUID());
        if (have != stacks)
            DungeonKit::AddStacks(me, SPELL_GORGED, int32(stacks) - int32(have), me, Tune::kGorgedTechnicalCeiling);
        me->SetObjectScale(_nativeScale * SizeFactor(stacks));
    }

    void Reassert(uint32 diff)
    {
        _reassertMs += diff;
        if (_reassertMs < Tune::kReassertMs)
            return;
        _reassertMs = 0;
        SetGorged(_cycle.Fed() ? _cycle.Stacks() : 0);
        Creature* pimgib = _pimgibAlive ? FindPimgib(me) : nullptr;
        KeepBeams(_cycle.Fed() && pimgib && pimgib->IsAlive() ? pimgib : nullptr);
        if (pimgib && pimgib->IsAlive())
            HoldPimgib(pimgib);
    }

    // The two beams while Pimgib lives (the stalker into him, him into her) and the Web's floor patch.
    void KeepBeams(Creature* pimgib)
    {
        Creature* stalker = me->FindNearestCreature(NPC_WEB_FLOW, 120.f, true);
        if (stalker && !stalker->HasAura(SPELL_WEB_FLOOR))
            stalker->CastSpell(stalker, SPELL_WEB_FLOOR, true);
        if (!pimgib)
            return;
        if (!pimgib->FindCurrentSpellBySpellId(SPELL_FLOW))
            pimgib->CastSpell(me, SPELL_FLOW, true);
        if (stalker && !stalker->FindCurrentSpellBySpellId(SPELL_FLOW_WEB))
            stalker->CastSpell(pimgib, SPELL_FLOW_WEB, true);
    }

    void StopBeams()
    {
        if (Creature* stalker = me->FindNearestCreature(NPC_WEB_FLOW, 120.f, true))
            stalker->InterruptNonMeleeSpells(true);
        me->RemoveAurasDueToSpell(SPELL_FLOW);
    }

    // Pimgib holds the Web: a knock or a pull off it walks him back (his AI does the same between her checks).
    void HoldPimgib(Creature* pimgib)
    {
        if (pimgib->GetExactDist2d(kPimgibSpot.x, kPimgibSpot.y) > Tune::kPimgibLeashYd && !pimgib->isMoving())
            pimgib->GetMotionMaster()->MovePoint(0, kPimgibSpot.x, kPimgibSpot.y, kPimgibSpot.z);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The bots' tank spot (F24) and the near-Web log (tag 495)
    // ----------------------------------------------------------------------------------------------------------------

    void Park()
    {
        if (_park)
            Mechanic::Cancel(me, _park);
        BossMechanics::Eligibility tankOnly;
        tankOnly.roles = BossMechanics::Role::Tank;
        MechanicRef ref = Mechanic::Donut(me, BossMechanics::Anchor(PosOf(kWebSpot)), Tune::kParkInnerYd,
            Tune::kParkOuterYd, Ms(Tune::kParkMs));
        ref.Park(me).NoTelegraph().Eligible(tankOnly).Within(_bounds).Tag(kTagWebPark);
        _park = ref.Handle();
        _parkRenewAt = _clockMs + Tune::kParkRenewMs;
    }

    void UpdateParkAndWeb()
    {
        if (_clockMs >= _parkRenewAt)
            Park();
        bool const near = me->GetExactDist2d(kWebSpot.x, kWebSpot.y) < Tune::kNearWebYd;
        if (near && !_nearWeb)
            Log("near-web", Acore::StringFormat("tag={} dist={:.1f} (the tank holds her 15 yd or more off the Web)",
                kTagNearWeb, me->GetExactDist2d(kWebSpot.x, kWebSpot.y)));
        _nearWeb = near;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Boss data (SP "Bots")
    // ----------------------------------------------------------------------------------------------------------------

    void Describe()
    {
        using BossMechanics::Condition;
        BossMechanics::Descriptor d;
        Milliseconds const loop = Ms(Tune::kLoopMs);
        d.interrupts.emplace_back(NPC_LETHTENDRIS, SPELL_VOID_ARC, kKickVoidArc, loop);
        d.interrupts.emplace_back(NPC_LETHTENDRIS, SPELL_VOLLEY, kKickVolley, loop);
        d.interrupts.emplace_back(NPC_LETHTENDRIS, SPELL_VOID_BOLT, kKickVoidBolt, loop);
        // LT5: Pimgib is left alone (no damage, no AoE count) until she holds N Gorged, then the DPS take him first.
        d.ignores.emplace_back(NPC_PIMGIB, Condition::Not(Condition::OwnerStacksAtLeast(SPELL_GORGED,
            Tune::kHoldStacks)));
        d.targets.emplace_back(NPC_PIMGIB, kPimgibTargetPriority, BossMechanics::Who::Dps,
            Condition::OwnerStacksAtLeast(SPELL_GORGED, Tune::kHoldStacks));
        Mechanic::Describe(me, std::move(d));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest diremaul lethtendris` entry points
    // ----------------------------------------------------------------------------------------------------------------

    enum class TestMechanic : uint8
    {
        VoidBolt,
        VoidArc,
        Volley,
        Stack,
        Cut,
        Summon,
        Starved,
    };

    std::string TestFire(TestMechanic mechanic, Player* who)
    {
        if (!me->IsEngaged())
            return "Lethtendris must be in combat (the picks read her threat list).";
        Player* forced = CountsAsPlayer(who) ? who : nullptr;
        switch (mechanic)
        {
            case TestMechanic::VoidBolt:
            case TestMechanic::VoidArc:
            case TestMechanic::Volley:
            {
                if (_bar.spell || _summonBar || me->HasUnitState(UNIT_STATE_CASTING))
                    return "She is casting already.";
                LoopCast const cast = mechanic == TestMechanic::VoidBolt ? LoopCast::VoidBolt
                    : mechanic == TestMechanic::VoidArc ? LoopCast::VoidArc : LoopCast::Volley;
                if (!StartCast(cast, forced))
                    return "The bar was refused (no target, or the cast failed).";
                break;
            }
            case TestMechanic::Stack:
            {
                if (!_cycle.Fed())
                    return "She is not fed (Pimgib is dead or being summoned).";
                // One stack now: the next 5 s step comes early.
                FlowTick const tick = _cycle.Update(_cycle.NextStackMs());
                if (tick.stacksAdded)
                {
                    SetGorged(_cycle.Stacks());
                    Talk(EMOTE_GORGED);
                }
                Log("gorged", Acore::StringFormat("stacks={} (test)", _cycle.Stacks()));
                break;
            }
            case TestMechanic::Cut:
            {
                Creature* pimgib = FindPimgib(me);
                if (!pimgib || !pimgib->IsAlive())
                    return "Pimgib is not alive.";
                pimgib->KillSelf();
                break;
            }
            case TestMechanic::Summon:
                if (_cycle.Phase() != FlowPhase::Withdrawal)
                    return "She is not in Withdrawal.";
                _cycle.Update(_cycle.WithdrawalEndMs());
                me->RemoveAurasDueToSpell(SPELL_WITHDRAWAL);
                _summonRetryAt = _clockMs;
                break;
            case TestMechanic::Starved:
                if (_starved)
                    return "She is Starved already.";
                Starve();
                break;
        }
        return {};
    }

    bool HeroicNumbers() const { return _heroic; }

    std::string TestState() const
    {
        return Acore::StringFormat("t={}s heroic={} hp={:.1f} phase={} stacks={} spent={} cuts={} summons={} "
            "next={} bar={} kicks={} landed={} blasts={} missiles={} starved={} near-web={}", _clockMs / 1000,
            _heroic ? 1 : 0, me->GetHealthPct(), FlowPhaseName(_cycle.Phase()), _cycle.Stacks(), _cycle.Spent(),
            _cycle.Cuts(), _cycle.Summons(), LoopCastName(_nextCast), _bar.spell ? LoopCastName(_bar.cast) : "-",
            _kicks, _castsLanded, _blasts, _missiles, _starved ? 1 : 0, _nearWeb ? 1 : 0);
    }

private:
    void Log(char const* what, std::string const& detail) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, what, Acore::StringFormat("{} hp={:.1f} t={}", detail,
            me->GetHealthPct(), _clockMs / 1000));
    }

    Player* PlayerOf(ObjectGuid guid) const
    {
        Player* player = guid ? ObjectAccessor::GetPlayer(*me, guid) : nullptr;
        return CountsAsPlayer(player) && player->IsInMap(me) ? player : nullptr;
    }

    // The players on her threat list standing on her floor (rule 5: nobody on the stair or below the ledge).
    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
        {
            Unit* unit = ref->GetVictim();
            Player* player = unit ? unit->ToPlayer() : nullptr;
            if (CountsAsPlayer(player) && player->IsInMap(me)
                && _floor.Contains(DungeonKit::PlaneOf(player), player->GetPositionZ()))
                out.push_back(player);
        }
        return out;
    }

    // A random player of the fight on her floor, the tank included; rule 46: not `avoid` while anyone else
    // qualifies. Rule 5 (R-1-E MINOR-3): nobody off `_floor` (the stair, the floor below), as FightPlayers.
    Player* PickFight(ObjectGuid avoid) const
    {
        DungeonKit::PickRule anyone;
        anyone.nonTank = false;
        ExcludeOffFloor(anyone);
        DungeonKit::PickRule rule = anyone;
        if (avoid)
            rule.exclude.push_back(avoid.GetRawValue());
        Creature* self = me;
        if (Player* player = DungeonKit::PickPlayer(self, rule))
            return player;
        return DungeonKit::PickPlayer(self, anyone);
    }

    // Every threat-list unit off her floor goes into `rule.exclude` (the floor test FightPlayers uses).
    void ExcludeOffFloor(DungeonKit::PickRule& rule) const
    {
        for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
        {
            Unit* unit = ref->GetVictim();
            if (unit && !_floor.Contains(DungeonKit::PlaneOf(unit), unit->GetPositionZ()))
                rule.exclude.push_back(unit->GetGUID().GetRawValue());
        }
    }

    void Track(MechanicHandle handle)
    {
        if (!handle)
            return;
        _live.push_back(handle);
        if (_live.size() > 64)      // the oldest hits resolved long ago
            _live.erase(_live.begin(), _live.begin() + 32);
    }

    // Pimgib back at the Web, alive, out of combat and at full health (evade, reset, a wipe).
    void RestorePimgib()
    {
        Creature* pimgib = FindPimgib(me);
        if (!pimgib)
            return;
        if (!pimgib->IsAlive())
            pimgib->Respawn(true);
        else if (pimgib->IsEngaged() && pimgib->IsAIEnabled)
            pimgib->AI()->EnterEvadeMode();
        if (pimgib->IsAlive())
            pimgib->SetFullHealth();
    }

    // RB-1: every aura, shape, latch and clock of a pull, in one place (reset, evade, death, a new pull).
    void Cleanup()
    {
        for (MechanicHandle const& handle : _live)
            Mechanic::Cancel(me, handle);
        _live.clear();
        for (MechanicHandle* handle : { &_spread, &_park, &_blastHandle })
        {
            if (*handle)
                Mechanic::Cancel(me, *handle);
            *handle = MechanicHandle();
        }
        for (uint32 spell : { uint32(SPELL_GORGED), uint32(SPELL_WITHDRAWAL), uint32(SPELL_STARVED),
            uint32(SPELL_FLOW) })
            me->RemoveAurasDueToSpell(spell);
        if (instance)
            instance->DoRemoveAurasDueToSpellOnPlayers(SPELL_BLAST_WAVE_SLOW);
        me->SetObjectScale(_nativeScale);
        _cycle = FlowCycle();
        _bar = Bar();
        _nextCast = LoopCast::VoidBolt;
        _lastArcTarget.Clear();
        _clockMs = 0;
        _loopRetryAt = 0;
        _summonRetryAt = 0;
        _summonBarStart = 0;
        _missileDue = 0;
        _starvedDue = 0;
        _blastLandAt = 0;
        _blastReadyAt = 0;
        _parkRenewAt = 0;
        _reassertMs = 0;
        _kicks = 0;
        _castsLanded = 0;
        _blasts = 0;
        _missiles = 0;
        _summonBar = false;
        _selfInterrupt = false;
        _engagePimgib = false;
        _starved = false;
        _nearWeb = false;
        _ceilingLogged = false;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::Arena const _floor;
    BossMechanics::SpotBounds const _bounds;
    float const _nativeScale;
    FlowCycle _cycle;
    Bar _bar;
    LoopCast _nextCast = LoopCast::VoidBolt;
    ObjectGuid _lastArcTarget;
    std::vector<MechanicHandle> _live;
    MechanicHandle _spread;
    MechanicHandle _park;
    MechanicHandle _blastHandle;
    uint64 _clockMs = 0;            // ms since the pull: every timer of the fight
    uint64 _loopRetryAt = 0;
    uint64 _summonRetryAt = 0;
    uint64 _summonBarStart = 0;
    uint64 _missileDue = 0;
    uint64 _starvedDue = 0;
    uint64 _blastLandAt = 0;
    uint64 _blastReadyAt = 0;
    uint64 _parkRenewAt = 0;
    uint32 _reassertMs = 0;
    uint32 _idleBeamMs = 0;
    uint32 _kicks = 0;
    uint32 _castsLanded = 0;
    uint32 _blasts = 0;
    uint32 _missiles = 0;
    bool _heroic = false;
    bool _pimgibAlive = false;
    bool _summonBar = false;
    bool _selfInterrupt = false;
    bool _engagePimgib = false;
    bool _starved = false;
    bool _nearWeb = false;
    bool _ceilingLogged = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// Pimgib (14349): her half. Channels at the Web (the beams are her script's), never moves or melees, walks back to the
// Web if knocked off it. Passive out of combat (the group walks past him to reach her); attacked, he pulls her. His
// death, the cut, is read by her script; she brings him back with Come Back, Pimgib. His loot rolls once per fight
// (R13 A): a death while she fights drops nothing, and her JustDied fills the corpse standing at her death.
// ---------------------------------------------------------------------------------------------------------------------
struct npc_pimgib_rework : public ScriptedAI
{
    explicit npc_pimgib_rework(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        _leashMs = 0;
    }

    void AttackStart(Unit* who) override
    {
        AttackStartNoMove(who);     // he never chases
    }

    void JustEngagedWith(Unit* who) override
    {
        // Attacked first: she joins (her pull engages him back).
        if (Creature* boss = FindLethtendris(me))
            if (boss->IsAlive() && !boss->IsEngaged() && who)
                boss->EngageWithTarget(who);
    }

    // R13 A: Unit::Kill filled his loot before this; while she lives and fights, the corpse stays empty (she fills
    // the one standing at her death, FillPimgibCorpse), so the Collar rolls once per fight, not at every cut.
    void JustDied(Unit* /*killer*/) override
    {
        Creature* boss = FindLethtendris(me);
        if (!boss || PimgibDeathKeepsLoot(boss->IsAlive(), boss->IsEngaged()))
            return;
        me->loot.clear();
        me->RemoveDynamicFlag(UNIT_DYNFLAG_LOOTABLE);
    }

    void UpdateAI(uint32 diff) override
    {
        DireMaulRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        _leashMs += diff;
        if (_leashMs >= Tune::kReassertMs)
        {
            _leashMs = 0;
            if (me->GetExactDist2d(kPimgibSpot.x, kPimgibSpot.y) > Tune::kPimgibLeashYd && !me->isMoving())
                me->GetMotionMaster()->MovePoint(0, kPimgibSpot.x, kPimgibSpot.y, kPimgibSpot.z);
        }
        UpdateVictim();     // passive: no swings; an empty fight evades him home (the Web)
    }

private:
    uint32 _leashMs = 0;
};

namespace
{
    boss_lethtendris_rework* FindLethtendrisAI(ChatHandler* handler)
    {
        Creature* boss = DireMaulTest::FindBoss(handler, NPC_LETHTENDRIS);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_lethtendris_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}",
                "Lethtendris is not running boss_lethtendris_rework (check the ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_lethtendris_rework::TestMechanic mechanic, char const* what)
    {
        boss_lethtendris_rework* ai = FindLethtendrisAI(handler);
        if (!ai)
            return false;
        Player* who = handler->GetSession() ? handler->getSelectedPlayerOrSelf() : nullptr;
        std::string const error = ai->TestFire(mechanic, who);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Lethtendris: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return DireMaulTest::ShowBossInfo(handler, NPC_LETHTENDRIS, BOSS_LETHTENDRIS);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_lethtendris_rework* ai = FindLethtendrisAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Lethtendris: {}", ai->TestState());
        return true;
    }

    bool HandleBolt(ChatHandler* handler)
    {
        return Fire(handler, boss_lethtendris_rework::TestMechanic::VoidBolt,
            "Void Bolt (LT2: the 3 s bar on the selected player, else her target)");
    }

    bool HandleArc(ChatHandler* handler)
    {
        return Fire(handler, boss_lethtendris_rework::TestMechanic::VoidArc,
            "Void Arc (LT3: the 2.5 s bar on the selected player, else random; up to 2 jumps)");
    }

    bool HandleVolley(ChatHandler* handler)
    {
        return Fire(handler, boss_lethtendris_rework::TestMechanic::Volley,
            "Shadow Bolt Volley (LT4: the 3 s bar, everyone)");
    }

    bool HandleStack(ChatHandler* handler)
    {
        return Fire(handler, boss_lethtendris_rework::TestMechanic::Stack, "Gorged (LT1: one stack now)");
    }

    bool HandleCut(ChatHandler* handler)
    {
        return Fire(handler, boss_lethtendris_rework::TestMechanic::Cut,
            "the cut (LT5-LT7: Pimgib dies, Withdrawal on the stacks spent)");
    }

    bool HandleSummon(ChatHandler* handler)
    {
        return Fire(handler, boss_lethtendris_rework::TestMechanic::Summon,
            "Come Back, Pimgib (LT9: Withdrawal ends now, the summon bar)");
    }

    bool HandleStarved(ChatHandler* handler)
    {
        return Fire(handler, boss_lethtendris_rework::TestMechanic::Starved,
            "Starved (LT10: the hard enrage now, any difficulty)");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",    HandleInfo,    SEC_GAMEMASTER, Console::No },
            { "state",   HandleState,   SEC_GAMEMASTER, Console::No },
            { "bolt",    HandleBolt,    SEC_GAMEMASTER, Console::No },
            { "arc",     HandleArc,     SEC_GAMEMASTER, Console::No },
            { "volley",  HandleVolley,  SEC_GAMEMASTER, Console::No },
            { "stack",   HandleStack,   SEC_GAMEMASTER, Console::No },
            { "cut",     HandleCut,     SEC_GAMEMASTER, Console::No },
            { "summon",  HandleSummon,  SEC_GAMEMASTER, Console::No },
            { "starved", HandleStarved, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_lethtendris_rework()
{
    RegisterDungeonReworkCreatureAI(boss_lethtendris_rework, DireMaulRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_pimgib_rework, DireMaulRework::kInstanceScriptName);
    DireMaulTest::RegisterBoss("lethtendris", TestCommands());
}
