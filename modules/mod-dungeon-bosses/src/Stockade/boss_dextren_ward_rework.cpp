/*
 * mod-dungeon-bosses, Stormwind Stockade D3: Dextren Ward (1663), "the Dead Inmates", normal and heroic. Build spec:
 * docs/dungeons/stormwind-stockade-rework.md "Dextren Ward" (DW1-DW7, rulings 18-20); handoff section 3.5 D3 digest and
 * rules 1-56, 3.6, 3.8 (the chamber and the west hall), 3.10, 7 #9 A, #14 A, #21 A, #30 e A, 10. Replaces SmartAI 1663
 * (rows 0-2, dropped by the S0 rev); bound by apps/dbc-tools source/npcs/stormwind_stockade/dextren_ward.py. Pure rules
 * and every number: DextrenLogic.h. The raise and the Gnaw are the shared hostage trick (HostageTrickGnaw.cpp).
 *
 *   Bodies   six dead inmates lie in the west hall (a Cloud Stalker 301537 in an inmate look, dead pose), placed while
 *            he is out of combat; a slain Risen lies where it fell (its corpse) and can be raised again
 *   DW1      Morbent's Draught at 10 s, then every 20 s: yell line 1 and a 1.5 s bar; at its end a flask flies at each
 *            chosen body and the body rises over 2 s (the trick). Normal: 1 + 1 per dead guard, at most 4 a raise
 *            and 8 up, the bodies farthest from the guards first; heroic: every slain Risen, dead guard and dead
 *            player's body plus one new, the next hall body that has not risen (dead guards rise as Risen Stockade
 *            Guards, dead players' bodies as Risen Inmates), up to a technical ceiling
 *   DW2      each Risen walks to a different living guard (rule 43) at 3 yd/s, ignoring threat and taunts, and
 *            channels Gnaw 8 s (kickable; a kick or a stun restarts it); a finished Gnaw kills the guard
 *   DW3      at the bar's end: the fumes (8% / 15%) and Devouring Plague (12% / 30% over 12 s, Disease) on every
 *            player
 *   DW4      Grave Dust at 6 s, then every 12 s: emote line 2, a 2 s bar, a 15 yd 60 degree cone fixed toward a random
 *            player's spot (the tank included): 25% / 50% Shadow, a 2 s fear and Weakened (the registry)
 *   DW5      the last guard dead: yell line 4; every Risen, standing or new, fixes on a random player (the tank
 *            included), taunt immune, and bites for 10% / 15% every 2 s
 *   DW6      heroic: a slain Risen leaves a 5 yd cloud of Grave Dust for 20 s (until its body rises again): 20% every
 *            2 s and a 2 s fear, never twice on one player within 6 s
 *   DW7      his melee and the stock Strike 11976 every 4 to 6 s; Battle Stance 7165 at the pull
 *   Lines    a guard's death (line 3), the first Gnaw of each raise (the gnawed guard yells line 20), his death with a
 *            guard alive (a guard says line 21). The guards' lines are 301520 groups 20-21 (Dextren's band 20-29)
 *   Bots     boss data: the Risen above him in the kill order (damage dealers), Gnaw on the interrupt list, Devouring
 *            Plague and the fear on the dispel list (rewards)
 *
 * The instance owns the hostages (trio 1, StockadeRework::TrioGuards) and commits them at his DONE; he reports a
 * Gnaw kill (rule 39). Every timer runs on the AI's own clock. Every firing logs one INFO line "stockade-build dextren
 * <mechanic> ..."; `.dbtest stockade dextren <mechanic>` fires one.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Corpse.h"
#include "CreatureTextMgr.h"
#include "Creature.h"
#include "DextrenLogic.h"
#include "DungeonKit.h"
#include "DungeonKitChase.h"
#include "HostageTrickGnaw.h"
#include "HostageTricks.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "Spell.h"
#include "SpellAuras.h"
#include "StockadeKit.h"
#include "StockadeRework.h"
#include "StockadeTestCommand.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ThreatManager.h"
#include <algorithm>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace StockadeRework;
using namespace StockadeDextren;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;

namespace
{
    char constexpr kKey[] = "dextren";
    float constexpr kFloorBandYd = 4.f;

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    void LogDw(char const* mechanic, std::string const& detail = {})
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, detail);
    }

    // A player the fight acts on: in the world, alive, not a game master.
    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    // `p` on the floor (rule 51: the vmap floor, never mesh z); the given height when the map has none near it.
    Position OnFloor(WorldObject const* ref, Vec2 p, float z, float o = 0.f)
    {
        float const floor = ref->GetMapHeight(p.x, p.y, z + 3.f);
        bool const ok = floor > INVALID_HEIGHT + 1.f && std::fabs(floor - z) <= kFloorBandYd;
        return Position(p.x, p.y, ok ? floor : z, o);
    }

    // A guard says one of Dextren's band of lines on the guard's own entry (301520 groups 20-29).
    void GuardSays(Creature* guard, uint8 group)
    {
        if (!guard || !guard->IsAlive() || !sCreatureTextMgr->TextExist(guard->GetEntry(), group))
            return;
        sCreatureTextMgr->SendChat(guard, group);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The Risen Inmate 301521 and the Risen Stockade Guard 301522 (and D6H's Raised Rioter, if it binds this script): a
// passive puppet. The Gnaw trick walks it and channels; once no guard lives Dextren hands it a player (DW5): it then
// chases that player at 3 yd/s (honoring slows, held by stuns and tosses), taunt immune with a threat fixate, and
// bites every 2 s in reach. It never attacks on its own and never evades (its owner despawns it).
// ---------------------------------------------------------------------------------------------------------------------
struct npc_stockade_risen_rework : public ScriptedAI
{
    explicit npc_stockade_risen_rework(Creature* creature) : ScriptedAI(creature)
    {
        me->SetReactState(REACT_PASSIVE);
    }

    void Reset() override { }
    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }

    void JustDied(Unit* /*killer*/) override
    {
        EndFixate();
    }

    // DW5: a random player on `owner`'s threat list (the tank included), one no other Risen has marked while any
    // qualifies (rule 46); false when nobody qualifies.
    bool Fixate(Creature* owner, float bitePct)
    {
        if (!owner || !me->IsAlive())
            return false;
        Player* target = PickPrey(owner);
        if (!target)
            return false;
        DungeonKit::ChaserSpec spec;
        spec.speed = Tune::kRisenSpeedYdPerS;
        spec.honorSlows = true;
        spec.reach = Tune::kBiteReachYd;
        spec.endOnArrive = false;
        spec.tauntImmune = true;
        spec.fixate = true;
        spec.pick.nonTank = false;
        spec.onTarget = [](Creature* risen, Unit* next)
        {
            if (auto* ai = risen && risen->IsAIEnabled ? dynamic_cast<npc_stockade_risen_rework*>(risen->AI())
                : nullptr)
                ai->Retargeted(next);
        };
        me->SetReactState(REACT_PASSIVE);
        me->SetCombatMovement(false);
        if (!_chase.Start(me, target, spec, owner))
            return false;
        _spec = spec;
        _owner = owner->GetGUID();
        _bitePct = bitePct;
        _biteMs = 0;
        _fixating = true;
        Mark(target);
        return true;
    }

    bool Fixating() const { return _fixating; }

    void UpdateAI(uint32 diff) override
    {
        if (!_fixating)
            return;
        _chase.Update(me, diff);
        if (!_chase.Active())
        {
            // Its player went and nobody else qualifies (the group is dead): it stands.
            EndFixate();
            return;
        }
        _biteMs = _biteMs > diff ? _biteMs - diff : 0;
        Unit* target = ObjectAccessor::GetUnit(*me, _chase.Target());
        if (!target || !target->IsAlive() || _biteMs || me->HasUnitState(UNIT_STATE_LOST_CONTROL)
            || !me->IsWithinMeleeRange(target))
            return;
        Creature* owner = ObjectAccessor::GetCreature(*me, _owner);
        uint32 const amount = DungeonKit::RefFlatOn(owner && owner->IsAlive() ? owner : me, target, _bitePct);
        me->SetFacingToObject(target);
        me->CastCustomSpell(SPELL_DW_BITE, SPELLVALUE_BASE_POINT0, int32(amount), target, true);
        _biteMs = Tune::kBiteEveryMs;
    }

    // The chase's own pick after its player went (the kit excludes only the old player): rule 46 again, so a player
    // another Risen has marked is swapped for an unmarked one while any qualifies.
    void Retargeted(Unit* next)
    {
        Creature* owner = ObjectAccessor::GetCreature(*me, _owner);
        if (next && MarkedByOther(next) && owner && owner->IsAlive())
            if (Player* fresh = PickPrey(owner); fresh && fresh != next && !MarkedByOther(fresh)
                && _chase.Start(me, fresh, _spec, owner))
                next = fresh;
        Mark(next);
    }

    void Mark(Unit* target)
    {
        if (Unit* old = ObjectAccessor::GetUnit(*me, _marked))
            old->RemoveAurasDueToSpell(SPELL_DW_HUNGRY, me->GetGUID());
        _marked = target ? target->GetGUID() : ObjectGuid::Empty;
        if (target && target->IsAlive())
            me->AddAura(SPELL_DW_HUNGRY, target);
    }

private:
    // Another Risen's Hungry for the Living is on `unit`.
    bool MarkedByOther(Unit const* unit) const
    {
        auto const range = unit->GetAppliedAuras().equal_range(SPELL_DW_HUNGRY);
        for (auto it = range.first; it != range.second; ++it)
            if (it->second->GetBase()->GetCasterGUID() != me->GetGUID())
                return true;
        return false;
    }

    // Rule 46: a random player on `owner`'s threat list no other Risen has marked; anyone when all are marked.
    Player* PickPrey(Creature* owner) const
    {
        DungeonKit::PickRule rule;
        rule.nonTank = false;
        DungeonKit::PickRule fresh = rule;
        for (auto const& ref : me->GetMap()->GetPlayers())
            if (Player* player = ref.GetSource(); player && MarkedByOther(player))
                fresh.exclude.push_back(player->GetGUID().GetRawValue());
        if (Player* pick = DungeonKit::PickPlayer(owner, fresh))
            return pick;
        return DungeonKit::PickPlayer(owner, rule);
    }

    void EndFixate()
    {
        if (_fixating)
            _chase.Stop(me);
        _fixating = false;
        Mark(nullptr);
    }

    DungeonKit::Chaser _chase;
    DungeonKit::ChaserSpec _spec;
    ObjectGuid _owner;
    ObjectGuid _marked;
    float _bitePct = 0.f;
    uint32 _biteMs = 0;
    bool _fixating = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// Dextren Ward 1663
// ---------------------------------------------------------------------------------------------------------------------
struct boss_dextren_ward_rework : public BossAI
{
    explicit boss_dextren_ward_rework(Creature* creature)
        : BossAI(creature, BOSS_DEXTREN), _arena(DextrenArena(), LeashOptions(kKey))
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------

    void Reset() override
    {
        _Reset();
        CleanupFight();
        ResetBodies();
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        CleanupFight();     // a `.dbtest` mechanic out of combat may have left something behind
        _heroic = IsHeroicMap(me);
        OnBossPull(me, kKey);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_DEXTREN;
        Mechanic::BeginEncounter(me, options);
        Describe();
        _arena.Engage(me);
        Talk(SAY_AGGRO);
        me->CastSpell(me, SPELL_STOCK_BATTLE_STANCE, true);
        MakeTricks();

        _draughtClock.Start(_clockMs, Tune::kDraughtFirstMs);
        _dustClock.Start(_clockMs, Tune::kDustFirstMs);
        _strikeMs = urand(Tune::kStrikeMinMs, Tune::kStrikeMaxMs);
        _lastLiving = LivingGuards().size();
        if (!_lastLiving)
            LogDw("no-guards", "no living hostage at the pull: the Risen turn on the players at once (RB-3 fallback)");
        LogDw("engage", Acore::StringFormat("heroic={} guards={} bodies={}", _heroic ? 1 : 0, _lastLiving,
            _bodies.size()));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        CleanupFight();
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        // A guard still alive thanks the group (line 21) before the instance commits the trio at the DONE.
        std::vector<Creature*> const living = LivingGuards();
        if (!living.empty())
            GuardSays(living.front(), SAY_GUARD_THANKS);
        LogDw("death", Acore::StringFormat("guards={} draughts={} raised={} dusts={} turned={} killer={}",
            living.size(), _draughts, _raisedTotal, _dusts, _turned ? 1 : 0, killer ? killer->GetName() : "none"));
        CleanupFight();
        BossAI::JustDied(killer);
    }

    // Stalkers (the bodies, the clouds) never join the fight: no zone combat, and the bodies stay out of the summon
    // list (they outlive his death and a wipe re-places them).
    void JustSummoned(Creature* summon) override
    {
        if (summon->GetEntry() == NPC_CLOUD_STALKER)
        {
            if (!_summoningProp)
                summons.Summon(summon);
            return;
        }
        BossAI::JustSummoned(summon);
    }

    // A slain Risen lies where it fell: its corpse is the body a later raise takes; heroic leaves a cloud on it.
    void SummonedCreatureDies(Creature* summon, Unit* /*killer*/) override
    {
        uint32 const entry = summon->GetEntry();
        if (entry != NPC_RISEN_INMATE && entry != NPC_RISEN_STOCKADE_GUARD)
            return;
        for (std::size_t i = 0; i < _bodies.size(); ++i)
        {
            Body& b = _bodies[i];
            if (b.risen != summon->GetGUID())
                continue;
            b.risen = ObjectGuid::Empty;
            b.corpse = summon->GetGUID();
            b.at = summon->GetPosition();
            if (_heroic && me->IsEngaged())
                _cloudQueue.push_back(i);   // rule 41: the summon waits for his next update
            break;
        }
        ++_risenKilled;
    }

    void UpdateAI(uint32 diff) override
    {
        StockadeRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        _clockMs += diff;
        if (!me->IsEngaged())
            EnsureBodies(diff);
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off his arena, or nobody on it for 10 s: evading

        if (_inmates)
            _inmates->Update(diff);
        if (_guards)
            _guards->Update(diff);
        UpdateOwnRisen();
        UpdateRaises();
        UpdateClouds();
        Poll(diff);
        UpdateDraught();
        UpdateBeats();
        if (me->HasUnitState(UNIT_STATE_CASTING))
            return;
        UpdateStrike(diff);
        DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Bodies
    // ----------------------------------------------------------------------------------------------------------------

    struct Body
    {
        BodyKind kind = BodyKind::Hall;
        Position at;
        uint32 index = 0;           // Hall: its spot (BodySpot); Guard: its HostageBit
        ObjectGuid player;          // Player: whose body
        ObjectGuid prop;            // Hall, never raised: the dead inmate prop
        ObjectGuid corpse;          // a slain Risen's corpse lying here
        ObjectGuid risen;           // the live Risen raised from it
        ObjectGuid cloudStalker;    // DW6
        MechanicHandle cloud;
        bool pending = false;       // a flask is in the air
        bool gone = false;          // Player: revived (no body any more)
        bool raisedBefore = false;  // it stood as a Risen this pull (heroic: a hall prop that never did is not lying)
    };

    bool Lying(Body const& b) const
    {
        return !b.gone && !b.pending && !b.risen;
    }

    // The six hall bodies, placed out of combat (and again when their grid was unloaded).
    void EnsureBodies(uint32 diff)
    {
        _bodyPollMs += diff;
        if (_bodyPollMs < Tune::kRetryMs && !_bodies.empty())
            return;
        _bodyPollMs = 0;
        if (_bodies.empty())
        {
            for (std::size_t n = 0; n < kHallBodyCount; ++n)
                AddHallBody();
        }
        for (Body& b : _bodies)
        {
            if (b.kind != BodyKind::Hall || b.risen || b.corpse || b.index >= kHallBodyCount)
                continue;
            if (Creature* prop = me->GetMap()->GetCreature(b.prop); prop && prop->IsInWorld())
                continue;
            if (!me->GetMap()->IsGridLoaded(b.at.GetPositionX(), b.at.GetPositionY()))
                continue;
            b.prop = SummonProp(b.at, kInmateDisplays[b.index % kInmateDisplays.size()]);
        }
    }

    std::size_t AddHallBody()
    {
        Body b;
        b.kind = BodyKind::Hall;
        b.index = _nextSpot++;
        if (b.index >= kBodySpots.size() && b.index % kBodySpots.size() == 0)
            LogDw("body-spots-cycled", Acore::StringFormat("index={}", b.index));
        b.at = OnFloor(me, BodySpot(b.index), kHallZ);
        _bodies.push_back(b);
        return _bodies.size() - 1;
    }

    ObjectGuid SummonProp(Position const& at, uint32 display)
    {
        _summoningProp = true;
        TempSummon* prop = me->SummonCreature(NPC_CLOUD_STALKER, at, TEMPSUMMON_MANUAL_DESPAWN);
        _summoningProp = false;
        if (!prop)
            return ObjectGuid::Empty;
        prop->SetDisplayId(display);
        prop->SetStandState(UNIT_STAND_STATE_DEAD);
        prop->SetDynamicFlag(UNIT_DYNFLAG_DEAD);
        return prop->GetGUID();
    }

    void DespawnGuid(ObjectGuid guid)
    {
        if (Creature* unit = guid ? me->GetMap()->GetCreature(guid) : nullptr)
            unit->DespawnOrUnsummon();
    }

    // A wipe or a reset: every body back to the six in the hall.
    void ResetBodies()
    {
        for (Body& b : _bodies)
        {
            DespawnGuid(b.prop);
            DespawnGuid(b.corpse);
        }
        _bodies.clear();
        _nextSpot = 0;
        _bodyPollMs = Tune::kRetryMs;
    }

    // Heroic: the dead guards and the dead players' bodies join the book (and revived players leave it).
    void RefreshHeroicBodies()
    {
        for (uint32 guard = 0; guard < kGuardsPerTrio; ++guard)
        {
            uint32 const bit = HostageBit(TRIO_DEXTREN, guard);
            Creature* hostage = instance ? HostageGuard(instance, bit) : nullptr;
            if (!hostage || hostage->IsAlive())
                continue;
            bool const known = std::any_of(_bodies.begin(), _bodies.end(), [bit](Body const& b)
            {
                return b.kind == BodyKind::Guard && b.index == bit;
            });
            if (known)
                continue;
            Body b;
            b.kind = BodyKind::Guard;
            b.index = bit;
            b.at = hostage->GetPosition();
            _bodies.push_back(b);
        }
        Arena const arena = DextrenArena();
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (!player || player->IsGameMaster())
                continue;
            auto it = std::find_if(_bodies.begin(), _bodies.end(), [player](Body const& b)
            {
                return b.kind == BodyKind::Player && b.player == player->GetGUID() && !b.gone;
            });
            if (player->IsAlive())
            {
                if (it != _bodies.end() && !it->risen && !it->pending)
                    it->gone = true;    // revived: no body any more (a Risen already up stays up)
                continue;
            }
            Position at = player->GetPosition();
            if (Corpse* corpse = player->GetCorpse())
                at = corpse->GetPosition();
            if (!arena.Contains(Vec2{ at.GetPositionX(), at.GetPositionY() }, at.GetPositionZ()))
                continue;   // a body outside his rooms is not "in the room"
            if (it != _bodies.end())
            {
                if (!it->risen && !it->pending)
                    it->at = at;    // a released ghost's corpse
                continue;
            }
            Body b;
            b.kind = BodyKind::Player;
            b.player = player->GetGUID();
            b.at = at;
            _bodies.push_back(b);
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // DW1 Morbent's Draught
    // ----------------------------------------------------------------------------------------------------------------

    struct PendingRaise
    {
        std::size_t body = 0;
        uint64 dueMs = 0;
        uint32 wave = 0;
    };

    bool StartDraught()
    {
        me->StopMoving();
        SpellCastResult const result = me->CastSpell(me, SPELL_DW_DRAUGHT_CAST, false);
        if (result != SPELL_CAST_OK)
        {
            LogDw("draught-refused", Acore::StringFormat("result={}", uint32(result)));
            return false;
        }
        Talk(SAY_DRAUGHT);
        _draughtActive = true;
        _draughtEndMs = _clockMs + Tune::kDraughtCastMs;
        return true;
    }

    // The bar's end (on our clock; a bar ended with no callback still lands, rule 15): the flasks, the fumes, the
    // plague, and the raises queued for the flasks' landing.
    void UpdateDraught()
    {
        if (!_draughtActive || _clockMs < _draughtEndMs)
            return;
        _draughtActive = false;
        FinishDraught();
    }

    std::vector<BodyView> BodyViews() const
    {
        std::vector<BodyView> views;
        views.reserve(_bodies.size());
        for (Body const& b : _bodies)
        {
            BodyView v;
            v.kind = b.kind;
            v.at = Vec2{ b.at.GetPositionX(), b.at.GetPositionY() };
            v.lying = Lying(b);
            v.raisedBefore = b.raisedBefore;
            views.push_back(v);
        }
        return views;
    }

    void FinishDraught()
    {
        ++_draughts;
        ++_wave;
        if (_heroic)
            RefreshHeroicBodies();
        uint32 const live = LiveRisenCount();
        uint32 const dead = uint32(kGuardsPerTrio) - uint32(std::min<std::size_t>(LivingGuards().size(),
            kGuardsPerTrio));
        std::vector<BodyView> const views = BodyViews();
        // Heroic: the slain Risen, dead guards and dead players (never the props that have not risen yet: R-1-A M1).
        uint32 const lying = _heroic ? HeroicLyingCount(views) : uint32(std::count_if(views.begin(), views.end(),
            [](BodyView const& v) { return v.lying; }));
        uint32 const count = _heroic ? HeroicRaiseCount(lying, live) : NormalRaiseCount(dead, live);
        std::vector<std::size_t> picks = _heroic ? PickHeroicBodies(views, count) : PickNormalBodies(views, count);
        while (picks.size() < count)
            picks.push_back(AddHallBody());     // a new body joins (heroic), or the lying ones ran out (normal)
        if (_heroic && count < lying + Tune::kHeroicNewBodies)
            LogDw("ceiling", Acore::StringFormat("live={} lying={} raised={} (rule 48)", live, lying, count));

        for (std::size_t const i : picks)
        {
            Body& b = _bodies[i];
            b.pending = true;
            uint32 const flight = VialFlightMs(me->GetExactDist2d(b.at));
            me->CastSpell(b.at.GetPositionX(), b.at.GetPositionY(), b.at.GetPositionZ(), SPELL_DW_VIAL, true);
            PendingRaise raise;
            raise.body = i;
            raise.dueMs = _clockMs + flight;
            raise.wave = _wave;
            _pending.push_back(raise);
        }
        float const fumes = Tune::kFumesPct(_heroic);
        for (Player* player : FightPlayers())
        {
            me->CastSpell(player, SPELL_DW_FUMES, true);
            me->CastSpell(player, SPELL_DW_PLAGUE, true);
            me->CastSpell(player, SPELL_DW_PLAGUE_FLASH, true);
        }
        LogDw("draught", Acore::StringFormat("n={} wave={} raise={} live={} dead-guards={} lying={} fumes={:.0f} "
            "hp={:.1f} t={}", _draughts, _wave, picks.size(), live, dead, lying, fumes, me->GetHealthPct(),
            _clockMs / 1000));
    }

    // A flask landed: the body rises (the trick; or, once no guard lives, a Risen fixed on a player).
    void UpdateRaises()
    {
        for (auto it = _pending.begin(); it != _pending.end();)
        {
            if (_clockMs < it->dueMs)
            {
                ++it;
                continue;
            }
            PendingRaise const raise = *it;
            it = _pending.erase(it);
            if (raise.body < _bodies.size())
                RaiseBody(raise.body, raise.wave);
        }
    }

    void RaiseBody(std::size_t index, uint32 wave)
    {
        Body& b = _bodies[index];
        b.pending = false;
        if (b.gone)
            return;
        DespawnGuid(b.prop);
        DespawnGuid(b.corpse);
        b.prop = ObjectGuid::Empty;
        b.corpse = ObjectGuid::Empty;
        EndCloud(b);
        bool const guardBody = b.kind == BodyKind::Guard;
        Position const at = OnFloor(me, Vec2{ b.at.GetPositionX(), b.at.GetPositionY() }, b.at.GetPositionZ(),
            b.at.GetOrientation());

        Creature* risen = nullptr;
        std::vector<Creature*> const living = LivingGuards();
        if (Creature* guard = PickGuard(living, at))
        {
            HostageTricks::Gnaw* trick = guardBody ? _guards.get() : _inmates.get();
            risen = trick ? trick->Raise(at, guard) : nullptr;
        }
        else
            risen = RaiseFixated(at, guardBody);
        if (!risen)
        {
            LogDw("raise-refused", Acore::StringFormat("body={} kind={}", index, uint32(b.kind)));
            return;
        }
        risen->SetCorpseDelay(Tune::kCorpseSeconds);
        b.risen = risen->GetGUID();
        b.raisedBefore = true;
        _waveOf[risen->GetGUID()] = wave;
        ++_raisedTotal;
        LogDw("raise", Acore::StringFormat("body={} kind={} entry={} health={} wave={} turned={} at=({:.1f}, {:.1f}) "
            "t={}", index, uint32(b.kind), risen->GetEntry(), risen->GetMaxHealth(), wave, _turned ? 1 : 0,
            at.GetPositionX(), at.GetPositionY(), _clockMs / 1000));
    }

    // Rule 43: the guard with the fewest Risen walking to or gnawing him now (both tricks, their own retargets
    // included: R-1-A m3), then the nearest.
    Creature* PickGuard(std::vector<Creature*> const& living, Position const& from)
    {
        if (living.empty())
            return nullptr;
        std::vector<GuardView> views;
        for (Creature* guard : living)
        {
            GuardView v;
            v.at = DungeonKit::PlaneOf(guard);
            v.held = HoldsOn(guard->GetGUID(), _inmates.get()) + HoldsOn(guard->GetGUID(), _guards.get());
            views.push_back(v);
        }
        std::optional<std::size_t> const pick = AssignGuard(views, Vec2{ from.GetPositionX(), from.GetPositionY() });
        return pick ? living[*pick] : nullptr;
    }

    // DW5 after the last guard: the Risen rises (the same look and health) and fixes on a player when it stands.
    Creature* RaiseFixated(Position const& at, bool guardBody)
    {
        uint32 const entry = guardBody ? uint32(NPC_RISEN_STOCKADE_GUARD) : uint32(NPC_RISEN_INMATE);
        TempSummon* risen = me->SummonCreature(entry, at, TEMPSUMMON_MANUAL_DESPAWN);
        if (!risen)
            return nullptr;
        risen->SetReactState(REACT_PASSIVE);
        risen->SetCombatMovement(false);
        uint32 const health = guardBody ? Tune::kRisenGuardHealth : Tune::kRisenInmateHealth(_heroic);
        risen->SetMaxHealth(health);
        risen->SetHealth(health);
        risen->CastSpell(risen, SPELL_DW_RISE, true);
        Mechanic::TrackUnit(me, risen);
        OwnRisen own;
        own.guid = risen->GetGUID();
        own.standMs = _clockMs + Tune::kRiseMs;
        _own.push_back(own);
        return risen;
    }

    struct OwnRisen
    {
        ObjectGuid guid;
        uint64 standMs = 0;
        bool fixed = false;
    };

    // The Risen Dextren raised himself after DW5: each fixes on a player when it stands (a retry while nobody is
    // there).
    void UpdateOwnRisen()
    {
        for (auto it = _own.begin(); it != _own.end();)
        {
            Creature* risen = me->GetMap()->GetCreature(it->guid);
            if (!risen || !risen->IsAlive())
            {
                it = _own.erase(it);
                continue;
            }
            if (!it->fixed && _clockMs >= it->standMs)
            {
                it->fixed = FixateRisen(risen);
                if (it->fixed && _eatYellPending)
                {
                    _eatYellPending = false;
                    Talk(SAY_EAT_THEM);
                }
            }
            ++it;
        }
    }

    bool FixateRisen(Creature* risen)
    {
        auto* ai = risen->IsAIEnabled ? dynamic_cast<npc_stockade_risen_rework*>(risen->AI()) : nullptr;
        if (!ai)
        {
            LogDw("fixate-no-ai", Acore::StringFormat("entry={} (needs npc_stockade_risen_rework)", risen->GetEntry()));
            return true;    // never retried: the data is wrong
        }
        if (ai->Fixating())
            return true;
        return ai->Fixate(me, Tune::kBitePct(_heroic));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // DW5 The Risen turn, and the guards' lines (polled)
    // ----------------------------------------------------------------------------------------------------------------

    void Poll(uint32 diff)
    {
        _pollMs += diff;
        if (_pollMs < Tune::kPollMs)
            return;
        _pollMs = 0;
        std::size_t const living = LivingGuards().size();
        if (living < _lastLiving)
        {
            if (living)
                Talk(SAY_GUARD_DIES);
            LogDw("guard-lost", Acore::StringFormat("living={} t={}", living, _clockMs / 1000));
        }
        _lastLiving = living;
        if (!living && !_turned)
            Turn();
        else if (_turned)
            for (ObjectGuid const& guid : AllRisen())       // stragglers the trick left idle after the turn
                if (Creature* risen = me->GetMap()->GetCreature(guid))
                    if (risen->IsAlive() && !IsRising(guid))
                        FixateRisen(risen);

        // The first Gnaw of each raise: the gnawed guard yells line 20.
        for (ObjectGuid const& guid : AllRisen())
        {
            Creature* risen = me->GetMap()->GetCreature(guid);
            if (!risen || !risen->FindCurrentSpellBySpellId(SPELL_DW_GNAW))
                continue;
            auto const wave = _waveOf.find(guid);
            if (wave == _waveOf.end() || _yelledWaves.count(wave->second))
                continue;
            _yelledWaves.insert(wave->second);
            Creature* guard = me->GetMap()->GetCreature(risen->GetGuidValue(UNIT_FIELD_CHANNEL_OBJECT));
            GuardSays(guard, SAY_GUARD_GNAWED);
        }
    }

    bool IsRising(ObjectGuid guid) const
    {
        for (OwnRisen const& own : _own)
            if (own.guid == guid)
                return !own.fixed && _clockMs < own.standMs;
        return false;
    }

    void Turn()
    {
        _turned = true;
        // Line 4 needs a Risen up: with none (a trio that failed to summon, RB-3) he yells it when the first one
        // stands and fixes on a player (R-1-A n4).
        _eatYellPending = LiveRisenCount() == 0;
        if (!_eatYellPending)
            Talk(SAY_EAT_THEM);
        uint32 fixed = 0;
        for (ObjectGuid const& guid : AllRisen())
            if (Creature* risen = me->GetMap()->GetCreature(guid))
                if (risen->IsAlive() && FixateRisen(risen))
                    ++fixed;
        LogDw("turn", Acore::StringFormat("risen={} fixed={} bite={:.0f} t={}", AllRisen().size(), fixed,
            Tune::kBitePct(_heroic), _clockMs / 1000));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // DW4 Grave Dust and DW7 Strike
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateBeats()
    {
        if (_draughtActive || me->HasUnitState(UNIT_STATE_CASTING))
            return;     // one bar at a time; a due beat stays due
        if (_draughtClock.Due(_clockMs))
        {
            if (StartDraught())
                _draughtClock.Fired(_clockMs, Tune::kDraughtEveryMs);
            else
                _draughtClock.Start(_clockMs, Tune::kRetryMs);
            return;
        }
        if (_dustClock.Due(_clockMs))
        {
            if (StartDust(nullptr))
                _dustClock.Fired(_clockMs, Tune::kDustEveryMs);
            else
                _dustClock.Start(_clockMs, Tune::kRetryMs);
        }
    }

    bool StartDust(Player* forced)
    {
        Player* target = forced;
        if (!target)
        {
            DungeonKit::PickRule rule;
            rule.nonTank = false;       // the tank included (SP DW4)
            target = DungeonKit::PickPlayer(me, rule);
        }
        if (!target)
            return false;
        float const facing = me->GetAngle(target);
        me->StopMoving();
        me->SetFacingTo(facing);
        SpellCastResult const result = me->CastSpell(me, SPELL_DW_GRAVE_DUST_CAST, false);
        if (result != SPELL_CAST_OK)
        {
            LogDw("dust-refused", Acore::StringFormat("result={}", uint32(result)));
            return false;
        }
        Talk(EMOTE_GRAVE_DUST, target);
        // The cone is fixed at the bar's start: a point anchor facing the player's spot then.
        Position const apex(me->GetPositionX(), me->GetPositionY(), me->GetPositionZ(), facing);
        float const pct = Tune::kDustPct(_heroic);
        MechanicRef ref = Mechanic::Zone(me, BossMechanics::Shapes::Cone(BossMechanics::Anchor(apex),
            Tune::kDustAngleDeg, Tune::kDustLengthYd), Ms(Tune::kDustCastMs));
        ref.Damage(pct).TankDamage(pct).Spell(SPELL_DW_GRAVE_DUST).Rider(SPELL_DW_GRAVE_DUST_FEAR).Weakened()
            .Within(DextrenFloorBounds()).Tag(TAG_DW4_GRAVE_DUST);
        Track(ref.Handle());
        ++_dusts;
        LogDw("dust", Acore::StringFormat("target={} tank={} facing={:.2f} pct={:.0f} hp={:.1f} t={}",
            target->GetName(), target == me->GetVictim() ? 1 : 0, facing, pct, me->GetHealthPct(), _clockMs / 1000));
        return true;
    }

    void UpdateStrike(uint32 diff)
    {
        if (_strikeMs > diff)
        {
            _strikeMs -= diff;
            return;
        }
        Unit* victim = me->GetVictim();
        if (!victim || !me->IsWithinMeleeRange(victim))
        {
            _strikeMs = Tune::kRetryMs;
            return;
        }
        me->CastSpell(victim, SPELL_STOCK_STRIKE, false);
        _strikeMs = urand(Tune::kStrikeMinMs, Tune::kStrikeMaxMs);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // DW6 Dust to Dust (heroic)
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateClouds()
    {
        std::vector<std::size_t> queue;
        queue.swap(_cloudQueue);
        for (std::size_t const i : queue)
            if (i < _bodies.size())
                StartCloud(_bodies[i]);
    }

    void StartCloud(Body& b)
    {
        EndCloud(b);
        Position const at = OnFloor(me, Vec2{ b.at.GetPositionX(), b.at.GetPositionY() }, b.at.GetPositionZ());
        TempSummon* stalker = me->SummonCreature(NPC_CLOUD_STALKER, at, TEMPSUMMON_TIMED_DESPAWN,
            Tune::kCloudMs + Tune::kCloudWarnMs + 1000);
        if (!stalker)
            return;
        stalker->CastSpell(stalker, SPELL_DW_DUST_CLOUD, true);
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(stalker), Tune::kCloudRadiusYd,
            Ms(Tune::kCloudWarnMs));
        ref.Damage(Tune::kCloudPct).TankDamage(Tune::kCloudPct).Spell(SPELL_DW_DUST_TO_DUST)
            .Persistent(Ms(Tune::kCloudMs), Ms(Tune::kCloudTickMs)).Within(DextrenFloorBounds()).Tag(TAG_DW6_DUST)
            .OnResolve(OnDextren([](boss_dextren_ward_rework& ai, BossMechanics::ResolveResult const& result)
            {
                ai.CloudPass(result);
            }));
        b.cloud = ref.Handle();
        b.cloudStalker = stalker->GetGUID();
        ++_clouds;
        LogDw("cloud", Acore::StringFormat("n={} at=({:.1f}, {:.1f}) live={} t={}", _clouds, at.GetPositionX(),
            at.GetPositionY(), LiveClouds(), _clockMs / 1000));
    }

    void EndCloud(Body& b)
    {
        if (b.cloud)
            Mechanic::Cancel(me, b.cloud);
        b.cloud = MechanicHandle();
        DespawnGuid(b.cloudStalker);
        b.cloudStalker = ObjectGuid::Empty;
    }

    uint32 LiveClouds() const
    {
        uint32 n = 0;
        for (Body const& b : _bodies)
            n += b.cloud ? 1 : 0;
        return n;
    }

    // A tick: the registry dealt the 20%; the fear lands, never twice on one player within 6 s.
    void CloudPass(BossMechanics::ResolveResult const& result)
    {
        for (ObjectGuid const& guid : result.hits)
        {
            Player* player = ObjectAccessor::GetPlayer(*me, guid);
            if (!CountsAsPlayer(player))
                continue;
            auto const last = _lastCloudFear.find(guid);
            std::optional<uint64> const lastMs = last == _lastCloudFear.end() ? std::nullopt
                : std::optional<uint64>(last->second);
            if (!CloudFearAllowed(lastMs, _clockMs))
                continue;
            me->CastSpell(player, SPELL_DW_GRAVE_DUST_FEAR, true);
            _lastCloudFear[guid] = _clockMs;
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Boss data (SP "Bots"): the Risen above him for damage dealers; Gnaw on the interrupt list; the plague and the
    // fear on the dispel list (rewards); the hostages never a target
    // ----------------------------------------------------------------------------------------------------------------

    void Describe()
    {
        BossMechanics::Descriptor d;
        int8 constexpr kRisenPriority = 2;
        uint8 constexpr kGnawPriority = 2;
        d.targets.emplace_back(uint32(NPC_RISEN_INMATE), kRisenPriority, BossMechanics::Who::Dps);
        d.targets.emplace_back(uint32(NPC_RISEN_STOCKADE_GUARD), kRisenPriority, BossMechanics::Who::Dps);
        d.interrupts.emplace_back(uint32(NPC_RISEN_INMATE), uint32(SPELL_DW_GNAW), kGnawPriority);
        d.interrupts.emplace_back(uint32(NPC_RISEN_STOCKADE_GUARD), uint32(SPELL_DW_GNAW), kGnawPriority);
        d.dispels.push_back(BossMechanics::DispelEntry(SPELL_DW_PLAGUE, 1));
        d.dispels.push_back(BossMechanics::DispelEntry(SPELL_DW_GRAVE_DUST_FEAR, 1));
        d.ignores.emplace_back(uint32(NPC_CAPTURED_GUARD));
        d.ignores.emplace_back(uint32(NPC_CLOUD_STALKER));
        Mechanic::Describe(me, std::move(d));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest stockade dextren` entry points (the numbers are the map's difficulty)
    // ----------------------------------------------------------------------------------------------------------------

    enum class TestMechanic : uint8
    {
        Draught,
        Dust,
    };

    std::string TestFire(TestMechanic mechanic, Player* who)
    {
        if (!me->IsEngaged())
            return "Dextren must be in combat (the picks read his threat list, the mechanics his encounter).";
        Player* forced = CountsAsPlayer(who) ? who : nullptr;
        switch (mechanic)
        {
            case TestMechanic::Draught:
                if (_draughtActive || me->HasUnitState(UNIT_STATE_CASTING))
                    return "He is casting already.";
                if (!StartDraught())
                    return "The bar was refused (see the log).";
                break;
            case TestMechanic::Dust:
                if (_draughtActive || me->HasUnitState(UNIT_STATE_CASTING))
                    return "He is casting already.";
                if (!StartDust(forced))
                    return "Nobody to breathe on.";
                break;
        }
        return {};
    }

    bool HeroicMap() const { return IsHeroicMap(me); }

    std::string TestState()
    {
        std::vector<BodyView> const views = BodyViews();
        uint32 const lying = _heroic ? HeroicLyingCount(views) : uint32(std::count_if(views.begin(), views.end(),
            [](BodyView const& v) { return v.lying; }));
        return Acore::StringFormat("clock={}s heroic={} guards={} risen={} bodies={} lying={} clouds={} draughts={} "
            "raised={} killed={} dusts={} turned={} | {} | {}", _clockMs / 1000, _heroic ? 1 : 0,
            LivingGuards().size(), LiveRisenCount(), _bodies.size(), lying, LiveClouds(), _draughts, _raisedTotal,
            _risenKilled, _dusts, _turned ? 1 : 0, _inmates ? _inmates->Describe() : "inmates: none",
            _guards ? _guards->Describe() : "guards: none");
    }

private:
    // The players on his threat list the fight acts on (pets and the hostages never take a pulse).
    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
        {
            Unit* unit = ref->GetVictim();
            Player* player = unit ? unit->ToPlayer() : nullptr;
            if (!CountsAsPlayer(player) || !player->IsInMap(me))
                continue;
            out.push_back(player);
        }
        return out;
    }

    // His trio's hostages alive and not reported lost (the instance's list, never by distance: RB-3).
    std::vector<Creature*> LivingGuards() const
    {
        return instance ? LivingTrioGuards(instance, TRIO_DEXTREN) : std::vector<Creature*>();
    }

    std::vector<ObjectGuid> AllRisen() const
    {
        std::vector<ObjectGuid> out;
        if (_inmates)
            for (ObjectGuid const& guid : _inmates->Raised())
                out.push_back(guid);
        if (_guards)
            for (ObjectGuid const& guid : _guards->Raised())
                out.push_back(guid);
        for (OwnRisen const& own : _own)
            out.push_back(own.guid);
        return out;
    }

    uint32 LiveRisenCount() const
    {
        uint32 n = 0;
        for (ObjectGuid const& guid : AllRisen())
            if (Creature* risen = me->GetMap()->GetCreature(guid))
                n += risen->IsAlive() ? 1 : 0;
        return n;
    }

    // The live Risen of `trick` walking to or gnawing `victim` now.
    static uint32 HoldsOn(ObjectGuid victim, HostageTricks::Gnaw const* trick)
    {
        if (!trick || !victim)
            return 0;
        uint32 n = 0;
        for (ObjectGuid const& raised : trick->Raised())
            n += HostageTricks::GnawVictimOf(*trick, raised) == victim ? 1 : 0;
        return n;
    }

    // Two tricks: the Risen Inmate (normal 900, heroic 11,875) and, on heroic, the Risen Stockade Guard (35,625).
    void MakeTricks()
    {
        Map* map = me->GetMap();
        ObjectGuid const guid = me->GetGUID();
        auto onEnd = [map, guid](ObjectGuid victim, HostageTricks::Outcome outcome)
        {
            if (boss_dextren_ward_rework* ai = From(map, guid))
                ai->OnGnawEnd(victim, outcome);
        };
        HostageTricks::GnawSpec inmates;
        inmates.bossKey = kKey;
        inmates.within = DextrenFloorBounds();
        inmates.onEnd = onEnd;
        inmates.raisedEntry = NPC_RISEN_INMATE;
        inmates.raisedHealth = Tune::kRisenInmateHealth(_heroic);
        inmates.gnawMs = Tune::kGnawMs;
        inmates.walkSpeedYdPerS = Tune::kRisenSpeedYdPerS;
        inmates.ignoreThreat = true;
        _inmates = HostageTricks::MakeGnaw(me, inmates);

        HostageTricks::GnawSpec guards = inmates;
        guards.raisedEntry = NPC_RISEN_STOCKADE_GUARD;
        guards.raisedHealth = Tune::kRisenGuardHealth;
        _guards = HostageTricks::MakeGnaw(me, guards);

        // Rule 43 across the two tricks: a Risen that retargets also counts the other kind's holds (R-1-A m3).
        HostageTricks::SetGnawPeerHolds(*_inmates, [map, guid](ObjectGuid victim) -> uint32
        {
            boss_dextren_ward_rework* ai = From(map, guid);
            return ai ? HoldsOn(victim, ai->_guards.get()) : 0;
        });
        HostageTricks::SetGnawPeerHolds(*_guards, [map, guid](ObjectGuid victim) -> uint32
        {
            boss_dextren_ward_rework* ai = From(map, guid);
            return ai ? HoldsOn(victim, ai->_inmates.get()) : 0;
        });
    }

    // Rule 39: a guard a Gnaw killed is reported (the instance counts its death too; safe twice).
    void OnGnawEnd(ObjectGuid victim, HostageTricks::Outcome outcome)
    {
        if (outcome == HostageTricks::Outcome::VictimDied && instance)
            if (Creature* guard = me->GetMap()->GetCreature(victim))
                if (uint32 const bit = HostageBitOf(instance, guard); bit < kHostageCount)
                    ReportHostageLost(instance, bit);
        LogDw("gnaw-outcome", Acore::StringFormat("victim={} outcome={} t={}", victim.ToString(),
            HostageTricks::OutcomeName(outcome), _clockMs / 1000));
    }

    template <typename Fn>
    std::function<void(BossMechanics::ResolveResult const&)> OnDextren(Fn fn)
    {
        Map* map = me->GetMap();
        ObjectGuid const guid = me->GetGUID();
        return [map, guid, fn](BossMechanics::ResolveResult const& result)
        {
            if (boss_dextren_ward_rework* ai = From(map, guid))
                fn(*ai, result);
        };
    }

    static boss_dextren_ward_rework* From(Map* map, ObjectGuid guid)
    {
        if (!map)
            return nullptr;
        Creature* boss = map->GetCreature(guid);
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_dextren_ward_rework*>(boss->AI());
    }

    void Track(MechanicHandle handle)
    {
        if (!handle)
            return;
        _live.push_back(handle);
        if (_live.size() > 64)      // the oldest cones resolved long ago
            _live.erase(_live.begin(), _live.begin() + 32);
    }

    // RB-1: the pull's state, undone in one place (reset, evade, death, a new pull). The hall bodies stay (ResetBodies
    // on a reset); Risen, clouds, flasks in the air and every aura of his on a player go.
    void CleanupFight()
    {
        if (_inmates)
            _inmates->Clear();
        if (_guards)
            _guards->Clear();
        for (OwnRisen const& own : _own)
            DespawnGuid(own.guid);
        _own.clear();
        for (Body& b : _bodies)
        {
            EndCloud(b);
            b.pending = false;
            if (b.risen)
                DespawnGuid(b.risen);
            b.risen = ObjectGuid::Empty;
        }
        for (MechanicHandle const& handle : _live)
            Mechanic::Cancel(me, handle);
        _live.clear();
        _pending.clear();
        _cloudQueue.clear();
        _waveOf.clear();
        _yelledWaves.clear();
        _lastCloudFear.clear();
        _draughtClock.Stop();
        _dustClock.Stop();
        _draughtActive = false;
        _draughtEndMs = 0;
        _clockMs = 0;
        _strikeMs = 0;
        _pollMs = 0;
        _wave = 0;
        _draughts = 0;
        _dusts = 0;
        _clouds = 0;
        _raisedTotal = 0;
        _risenKilled = 0;
        _turned = false;
        _eatYellPending = false;
        _lastLiving = 0;
        _arena.Reset();
        if (instance)
            for (uint32 const spell : { uint32(SPELL_DW_PLAGUE), uint32(SPELL_DW_HUNGRY),
                uint32(SPELL_DW_GRAVE_DUST_FEAR) })
                instance->DoRemoveAurasDueToSpellOnPlayers(spell);
    }

    DungeonKit::ArenaGuard _arena;
    std::unique_ptr<HostageTricks::Gnaw> _inmates;
    std::unique_ptr<HostageTricks::Gnaw> _guards;
    BeatClock _draughtClock;
    BeatClock _dustClock;
    std::vector<Body> _bodies;
    std::vector<PendingRaise> _pending;
    std::vector<std::size_t> _cloudQueue;
    std::vector<OwnRisen> _own;
    std::vector<MechanicHandle> _live;
    std::map<ObjectGuid, uint32> _waveOf;           // Risen -> its raise (the guard's line once a raise)
    std::set<uint32> _yelledWaves;
    std::map<ObjectGuid, uint64> _lastCloudFear;
    uint64 _clockMs = 0;
    uint64 _draughtEndMs = 0;
    uint32 _strikeMs = 0;
    uint32 _pollMs = 0;
    uint32 _bodyPollMs = 0;
    uint32 _nextSpot = 0;
    uint32 _wave = 0;
    uint32 _draughts = 0;
    uint32 _dusts = 0;
    uint32 _clouds = 0;
    uint32 _raisedTotal = 0;
    uint32 _risenKilled = 0;
    std::size_t _lastLiving = 0;
    bool _draughtActive = false;
    bool _turned = false;
    bool _eatYellPending = false;
    bool _heroic = false;
    bool _summoningProp = false;
};

namespace
{
    boss_dextren_ward_rework* FindDextrenAI(ChatHandler* handler)
    {
        Creature* boss = StockadeTest::FindBoss(handler, NPC_DEXTREN);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_dextren_ward_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}", "Dextren is not running boss_dextren_ward_rework (check the ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_dextren_ward_rework::TestMechanic mechanic, char const* what)
    {
        boss_dextren_ward_rework* ai = FindDextrenAI(handler);
        if (!ai)
            return false;
        Player* who = handler->GetSession() ? handler->getSelectedPlayerOrSelf() : nullptr;
        std::string const error = ai->TestFire(mechanic, who);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Dextren: {} fired ({}).", what,
            ai->HeroicMap() ? "heroic numbers" : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return StockadeTest::ShowBossInfo(handler, NPC_DEXTREN, BOSS_DEXTREN);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_dextren_ward_rework* ai = FindDextrenAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Dextren: {}", ai->TestState());
        return true;
    }

    bool HandleDraught(ChatHandler* handler)
    {
        return Fire(handler, boss_dextren_ward_rework::TestMechanic::Draught,
            "Morbent's Draught (DW1-DW3: the bar, the flasks, the fumes and plague, the raise)");
    }

    bool HandleDust(ChatHandler* handler)
    {
        return Fire(handler, boss_dextren_ward_rework::TestMechanic::Dust,
            "Grave Dust (DW4: a 15 yd 60 degree cone toward the selected player, else random)");
    }

    // `.dbtest stockade dextren <sub>`: the numbers are the map's difficulty. DW5 comes with the guards' deaths
    // (`.dbtest stockade hostages kill 3`, 4, 5: the poll turns the Risen within 250 ms).
    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",    HandleInfo,    SEC_GAMEMASTER, Console::No },
            { "state",   HandleState,   SEC_GAMEMASTER, Console::No },
            { "draught", HandleDraught, SEC_GAMEMASTER, Console::No },
            { "dust",    HandleDust,    SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_dextren_ward_rework()
{
    RegisterDungeonReworkCreatureAI(boss_dextren_ward_rework, StockadeRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_stockade_risen_rework, StockadeRework::kInstanceScriptName);
    StockadeTest::RegisterBoss("dextren", TestCommands());
}
