/*
 * mod-dungeon-bosses, Stormwind Stockade: the Gnaw hostage trick (HostageTricks.h), Dextren's (WP-D3; handoff section
 * 3.5 D3 digest, DW1-DW2; section 4.1 "Order": built before the rest of his fight so D6H's Bottle Man can use it). Its
 * numbers come from the spec the caller passes (Dextren's own, D6H's for the Bottle Man's Raised Rioter); its spell ids
 * and the small pure rules live in DextrenLogic.h.
 *
 *   Raise   the raised entry summoned at `from` by the owner (TEMPSUMMON_MANUAL_DESPAWN, the owner's summon list; a
 *           BossAI owner puts it in combat with the zone), passive with combat movement off, the spec's health when
 *           set, the rise look (SPELL_DW_RISE), counted as a unit of the owner's encounter (the bots' kick list). It
 *           stands for kRiseMs, attackable, then walks.
 *   Walk    DungeonKit::Chaser at the spec's speed (honoring slows; a stun or a toss holds it 1 s; MovePoint legs
 *           re-aimed every 250 ms, never a victimless MoveChase: rule 32), no threat fixate, taunt immune: it ignores
 *           the group (rule 19, SP "ignores threat and taunts"). Arrival: 2 yd from its victim.
 *   Gnaw    the 8 s Physical channel on the victim (SPELL_DW_GNAW, kickable, its own unit: rule 26). A kick or a stun
 *           ends the channel: it starts again from 0 when the stun is over (SP "an interrupt or a stun resets its 8
 *           sec"); knocked more than kGnawLeashYd away it walks back. At completion the victim dies through
 *           DealDamage(..., skipCombat = true) (rule 30): onEnd(victim, VictimDied).
 *   Retarget  its victim dead (its own Gnaw or another's), it takes another: a bound hostage's trio
 *           (StockadeRework::LivingTrioGuards, never by distance: RB-3), else any living victim this trick was given;
 *           the fewest held first (with the owner's other tricks' holds, SetGnawPeerHolds), then the nearest (rule
 *           43). None left: it stands idle and the owner may drive it
 *           (Dextren's DW5 fixate).
 *   Outcomes  once per round (a round = one victim assignment): Saved (the raised unit died, its victim alive),
 *           VictimDied, Stopped (Stop: HM4 Shield Bash; it walks back and starts again), Cleared (Clear while running).
 *
 * The raised unit must run a passive AI that never attacks on its own (npc_stockade_risen_rework in
 * boss_dextren_ward_rework.cpp, or any AI that keeps REACT_PASSIVE); D6H's Raised Rioter 301533 can bind the same
 * ScriptName. One INFO line per firing: "stockade-build <bossKey> gnaw-<event> ...".
 */

#include "HostageTricks.h"
#include "HostageTrickGnaw.h"
#include "BossMechanics.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "DextrenLogic.h"
#include "DungeonKit.h"
#include "DungeonKitChase.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Spell.h"
#include "StockadeKit.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "Unit.h"
#include <algorithm>
#include <limits>
#include <memory>
#include <utility>

namespace HostageTricks
{
    namespace
    {
        using namespace StockadeDextren;

        enum class Step : uint8
        {
            Rising,     // summoned, the rise look; attackable; still
            Walking,    // the Chaser runs at the victim
            Gnawing,    // in reach: the channel runs (or waits for a stun to end)
            Idle,       // no victim left: the owner drives it
        };

        char const* StepName(Step step)
        {
            switch (step)
            {
                case Step::Rising:
                    return "rising";
                case Step::Walking:
                    return "walking";
                case Step::Gnawing:
                    return "gnawing";
                case Step::Idle:
                    return "idle";
                default:
                    return "?";
            }
        }

        struct Entry
        {
            ObjectGuid raised;
            ObjectGuid victim;
            uint32 trio = StockadeRework::kTrioCount;   // the victim's trio when it is a bound hostage
            Step step = Step::Rising;
            uint32 stepMs = 0;
            bool roundOpen = false;     // a victim is assigned and its outcome not reported yet
            bool arrived = false;       // the Chaser's arrival callback
            bool channelOn = false;     // we started the channel and have not seen it end
            uint32 gnawMs = 0;          // the running channel's elapsed time
            uint32 retryMs = 0;         // a refused cast tries again after this
            uint32 restarts = 0;
            DungeonKit::Chaser chase;
        };

        class GnawTrick final : public Gnaw
        {
        public:
            GnawTrick(Creature* owner, GnawSpec spec)
                : _owner(owner ? owner->GetGUID() : ObjectGuid::Empty), _map(owner ? owner->GetMap() : nullptr),
                  _spec(std::move(spec))
            {
                // The channel's DBC duration is Tune::kGnawMs: a longer Gnaw would end in the engine first.
                if (!_spec.gnawMs || _spec.gnawMs > Tune::kGnawMs)
                    _spec.gnawMs = Tune::kGnawMs;
                if (_spec.walkSpeedYdPerS <= 0.f)
                    _spec.walkSpeedYdPerS = Tune::kRisenSpeedYdPerS;
            }

            Creature* Raise(Position const& from, Unit* victim) override
            {
                Creature* owner = Owner();
                if (!owner || !owner->IsInWorld() || !owner->IsAlive() || !_spec.raisedEntry || !victim
                    || !victim->IsAlive() || !victim->IsInWorld() || victim->GetMap() != owner->GetMap())
                    return nullptr;
                TempSummon* raised = owner->SummonCreature(_spec.raisedEntry, from, TEMPSUMMON_MANUAL_DESPAWN);
                if (!raised)
                {
                    Log("gnaw-refused", Acore::StringFormat("entry={} at=({:.1f}, {:.1f})", _spec.raisedEntry,
                        from.GetPositionX(), from.GetPositionY()));
                    return nullptr;
                }
                Puppet(raised);
                if (_spec.raisedHealth)
                {
                    raised->SetMaxHealth(_spec.raisedHealth);
                    raised->SetHealth(_spec.raisedHealth);
                }
                raised->CastSpell(raised, SPELL_DW_RISE, true);
                Mechanic::TrackUnit(owner, raised);
                if (_spec.raiseText && owner->IsAIEnabled && owner->AI())
                    owner->AI()->Talk(*_spec.raiseText);

                auto entry = std::make_unique<Entry>();
                entry->raised = raised->GetGUID();
                Assign(*entry, victim);
                entry->step = Step::Rising;
                Log("gnaw-raise", Acore::StringFormat("entry={} health={} at=({:.1f}, {:.1f}) victim={}",
                    raised->GetEntry(), raised->GetMaxHealth(), from.GetPositionX(), from.GetPositionY(),
                    victim->GetGUID().ToString()));
                _entries.push_back(std::move(entry));
                ++_raises;
                return raised;
            }

            std::vector<ObjectGuid> Raised() const override
            {
                std::vector<ObjectGuid> out;
                for (auto const& e : _entries)
                    if (Creature* raised = CreatureOf(e->raised))
                        if (raised->IsAlive())
                            out.push_back(e->raised);
                return out;
            }

            void Stop(ObjectGuid raisedGuid, char const* why) override
            {
                for (auto& e : _entries)
                {
                    if (e->raised != raisedGuid)
                        continue;
                    Creature* raised = CreatureOf(e->raised);
                    if (!raised || !raised->IsAlive() || e->step == Step::Idle)
                        return;
                    EndChannel(*e, raised);
                    EndRound(*e, Outcome::Stopped);
                    Log("gnaw-stopped", Acore::StringFormat("raised={} why={}", e->raised.ToString(),
                        why ? why : "-"));
                    // "that round stopped (it walks back to its victim and starts again)"
                    if (::Unit* victim = VictimUnit(*e))
                    {
                        e->roundOpen = true;
                        StartWalk(*e, raised, victim);
                    }
                    else
                        Retarget(*e, raised);
                    return;
                }
            }

            void Update(uint32 diff) override
            {
                for (auto it = _entries.begin(); it != _entries.end();)
                {
                    Entry& e = **it;
                    Creature* raised = CreatureOf(e.raised);
                    if (!raised || !raised->IsAlive() || !raised->IsInWorld())
                    {
                        // Dead or gone: its victim alive is the group's job done (Saved).
                        if (e.roundOpen)
                        {
                            ::Unit* victim = VictimUnit(e);
                            EndRound(e, victim && victim->IsAlive() ? Outcome::Saved : Outcome::VictimDied);
                        }
                        if (raised)
                            e.chase.Stop(raised);
                        Log("gnaw-end", Acore::StringFormat("raised={} step={} restarts={}", e.raised.ToString(),
                            StepName(e.step), e.restarts));
                        it = _entries.erase(it);
                        continue;
                    }
                    UpdateEntry(e, raised, diff);
                    ++it;
                }
            }

            void Clear() override
            {
                std::vector<std::unique_ptr<Entry>> entries;
                entries.swap(_entries);     // safe twice; nothing below can reach this list again
                for (auto& e : entries)
                {
                    Creature* raised = CreatureOf(e->raised);
                    if (raised)
                    {
                        e->chase.Stop(raised);
                        EndChannel(*e, raised);
                    }
                    if (e->roundOpen)
                        EndRound(*e, Outcome::Cleared);
                    if (raised && raised->IsInWorld())
                        raised->DespawnOrUnsummon();
                }
                _victims.clear();
            }

            // HostageTrickGnaw.h: the victim a raised unit holds now (rule 43 for the owner).
            ObjectGuid VictimOf(ObjectGuid raisedGuid) const
            {
                for (auto const& e : _entries)
                {
                    if (e->raised != raisedGuid)
                        continue;
                    Creature* raised = CreatureOf(e->raised);
                    if (!raised || !raised->IsAlive() || e->step == Step::Idle)
                        return ObjectGuid::Empty;
                    return e->victim;
                }
                return ObjectGuid::Empty;
            }

            void SetPeerHolds(GnawPeerHolds holds) { _peerHolds = std::move(holds); }

            std::string Describe() const override
            {
                uint32 counts[4] = { 0, 0, 0, 0 };
                for (auto const& e : _entries)
                    ++counts[uint32(e->step)];
                return Acore::StringFormat("gnaw: entry={} raises={} kills={} live={} rising={} walking={} gnawing={} "
                    "idle={}", _spec.raisedEntry, _raises, _kills, _entries.size(), counts[0], counts[1], counts[2],
                    counts[3]);
            }

        private:
            Creature* Owner() const { return _map && _owner ? _map->GetCreature(_owner) : nullptr; }
            Creature* CreatureOf(ObjectGuid guid) const { return _map && guid ? _map->GetCreature(guid) : nullptr; }

            ::Unit* VictimUnit(Entry const& e) const
            {
                if (!_map || !e.victim)
                    return nullptr;
                Creature* owner = Owner();
                if (owner)
                    return ObjectAccessor::GetUnit(*owner, e.victim);
                return _map->GetCreature(e.victim);
            }

            void Log(char const* mechanic, std::string const& detail) const
            {
                DungeonKit::LogMechanic(StockadeRework::kLogDungeon, _spec.bossKey, mechanic, detail);
            }

            // Passive, no combat movement, nothing to chase: the trick moves it.
            static void Puppet(Creature* raised)
            {
                raised->SetReactState(REACT_PASSIVE);
                raised->AttackStop();
                raised->SetCombatMovement(false);
                raised->StopMoving();
                raised->GetMotionMaster()->Clear();
                raised->GetMotionMaster()->MoveIdle();
            }

            void Assign(Entry& e, ::Unit* victim)
            {
                e.victim = victim->GetGUID();
                e.roundOpen = true;
                e.trio = StockadeRework::kTrioCount;
                if (Creature* hostage = victim->ToCreature())
                    if (InstanceScript* instance = StockadeRework::StockadeInstance(hostage))
                        if (uint32 const bit = StockadeRework::HostageBitOf(instance, hostage);
                            bit < StockadeRework::kHostageCount)
                            e.trio = StockadeRework::TrioOfBit(bit);
                if (std::find(_victims.begin(), _victims.end(), e.victim) == _victims.end())
                    _victims.push_back(e.victim);
            }

            void EndRound(Entry& e, Outcome outcome)
            {
                if (!e.roundOpen)
                    return;
                e.roundOpen = false;
                if (_spec.onEnd)
                {
                    auto const onEnd = _spec.onEnd;     // a copy: the callback may touch this trick
                    onEnd(e.victim, outcome);
                }
            }

            static void EndChannel(Entry& e, Creature* raised)
            {
                if (e.channelOn && raised->FindCurrentSpellBySpellId(SPELL_DW_GNAW))
                    raised->InterruptSpell(CURRENT_CHANNELED_SPELL);
                e.channelOn = false;
                e.gnawMs = 0;
            }

            void StartWalk(Entry& e, Creature* raised, ::Unit* victim)
            {
                e.step = Step::Walking;
                e.stepMs = 0;
                e.arrived = false;
                e.channelOn = false;
                e.gnawMs = 0;
                if (raised->GetExactDist2d(victim) <= Tune::kGnawReachYd)
                {
                    e.arrived = true;
                    return;
                }
                DungeonKit::ChaserSpec spec;
                spec.speed = _spec.walkSpeedYdPerS;
                spec.honorSlows = true;
                spec.reach = Tune::kGnawReachYd;
                spec.endOnArrive = true;
                spec.tauntImmune = _spec.ignoreThreat;
                spec.fixate = false;
                Entry* self = &e;   // the entry outlives its Chaser (both live in this trick's list)
                spec.onArrive = [self](Creature*, ::Unit*) { self->arrived = true; };
                if (!e.chase.Start(raised, victim, spec, Owner()))
                    e.arrived = raised->GetExactDist2d(victim) <= Tune::kGnawLeashYd;
            }

            // The next victim (rule 43): the victim's trio when it was a bound hostage, else this trick's victims; the
            // fewest held by another entry, then the nearest. None: idle.
            void Retarget(Entry& e, Creature* raised)
            {
                e.chase.Stop(raised);
                std::vector<::Unit*> candidates;
                InstanceScript* instance = StockadeRework::StockadeInstance(raised);
                if (e.trio < StockadeRework::kTrioCount && instance)
                {
                    for (Creature* guard : StockadeRework::LivingTrioGuards(instance, e.trio))
                        candidates.push_back(guard);
                }
                else if (Creature* owner = Owner())
                {
                    for (ObjectGuid const& guid : _victims)
                        if (::Unit* unit = ObjectAccessor::GetUnit(*owner, guid))
                            if (unit->IsAlive() && unit->IsInWorld())
                                candidates.push_back(unit);
                }
                std::vector<GuardView> views;
                for (::Unit* unit : candidates)
                {
                    GuardView v;
                    v.at = DungeonKit::PlaneOf(unit);
                    for (auto const& other : _entries)
                        if (other.get() != &e && other->victim == unit->GetGUID() && other->step != Step::Idle)
                            ++v.held;
                    if (_peerHolds)
                    {
                        auto const peerHolds = _peerHolds;  // a copy: the callback may reach the owner
                        v.held += peerHolds(unit->GetGUID());
                    }
                    views.push_back(v);
                }
                std::optional<std::size_t> const pick = AssignGuard(views, DungeonKit::PlaneOf(raised));
                if (!pick)
                {
                    e.step = Step::Idle;
                    e.victim = ObjectGuid::Empty;
                    e.roundOpen = false;
                    raised->StopMoving();
                    Log("gnaw-idle", Acore::StringFormat("raised={} (no victim left)", e.raised.ToString()));
                    return;
                }
                ::Unit* victim = candidates[*pick];
                Assign(e, victim);
                Log("gnaw-retarget", Acore::StringFormat("raised={} victim={}", e.raised.ToString(),
                    victim->GetGUID().ToString()));
                StartWalk(e, raised, victim);
            }

            void UpdateEntry(Entry& e, Creature* raised, uint32 diff)
            {
                e.stepMs += diff;
                if (e.step == Step::Idle)
                    return;
                ::Unit* victim = VictimUnit(e);
                bool const victimOk = victim && victim->IsAlive() && victim->IsInWorld()
                    && victim->GetMap() == raised->GetMap();
                if (e.step == Step::Rising)
                {
                    if (e.stepMs < Tune::kRiseMs)
                        return;
                    if (victimOk)
                        StartWalk(e, raised, victim);
                    else
                    {
                        EndRound(e, Outcome::VictimDied);
                        Retarget(e, raised);
                    }
                    return;
                }
                if (!victimOk)
                {
                    // Another Risen's Gnaw (or a GM) took it first: this round is lost too.
                    EndChannel(e, raised);
                    EndRound(e, Outcome::VictimDied);
                    Retarget(e, raised);
                    return;
                }
                if (e.step == Step::Walking)
                {
                    if (!e.arrived && !e.chase.Active())
                        StartWalk(e, raised, victim);   // a refused chase tries again (a toss, a root)
                    e.chase.Update(raised, diff);
                    if (!e.arrived)
                        return;
                    e.chase.Stop(raised);
                    e.step = Step::Gnawing;
                    e.stepMs = 0;
                    e.channelOn = false;
                    e.retryMs = 0;
                }
                UpdateGnaw(e, raised, victim, diff);
            }

            void UpdateGnaw(Entry& e, Creature* raised, ::Unit* victim, uint32 diff)
            {
                if (e.channelOn)
                {
                    e.gnawMs += diff;
                    bool const live = raised->FindCurrentSpellBySpellId(SPELL_DW_GNAW) != nullptr;
                    if (GnawComplete(e.gnawMs, _spec.gnawMs))
                    {
                        Kill(e, raised, victim);
                        return;
                    }
                    if (live)
                        return;
                    // A kick or a stun ended it early: it starts again from 0 (SP DW2).
                    e.channelOn = false;
                    e.gnawMs = 0;
                    ++e.restarts;
                    Log("gnaw-restart", Acore::StringFormat("raised={} restarts={} stunned={}", e.raised.ToString(),
                        e.restarts, raised->HasUnitState(UNIT_STATE_STUNNED) ? 1 : 0));
                }
                // Waiting to (re)start: not under a stun, a fear or a toss; knocked away, walk back.
                if (raised->HasUnitState(UNIT_STATE_LOST_CONTROL) || raised->HasUnitState(UNIT_STATE_CASTING))
                    return;
                if (raised->GetExactDist2d(victim) > Tune::kGnawLeashYd)
                {
                    StartWalk(e, raised, victim);
                    return;
                }
                if (e.retryMs > diff)
                {
                    e.retryMs -= diff;
                    return;
                }
                raised->StopMoving();
                raised->SetFacingToObject(victim);
                SpellCastResult const result = raised->CastSpell(victim, SPELL_DW_GNAW, false);
                if (result != SPELL_CAST_OK)
                {
                    e.retryMs = Tune::kRetryMs;     // rule 15: retry in 1 s
                    Log("gnaw-cast-refused", Acore::StringFormat("raised={} result={}", e.raised.ToString(),
                        uint32(result)));
                    return;
                }
                e.channelOn = true;
                e.gnawMs = 0;
                Log("gnaw-start", Acore::StringFormat("raised={} victim={} restarts={}", e.raised.ToString(),
                    victim->GetGUID().ToString(), e.restarts));
            }

            void Kill(Entry& e, Creature* raised, ::Unit* victim)
            {
                e.channelOn = false;
                e.gnawMs = 0;
                if (raised->FindCurrentSpellBySpellId(SPELL_DW_GNAW))
                    raised->InterruptSpell(CURRENT_CHANNELED_SPELL);
                // Rule 30: hazard damage on a friendly unit never counts as a player's or the group's combat.
                ::Unit::DealDamage(raised, victim, victim->GetHealth(), nullptr, DIRECT_DAMAGE,
                    SPELL_SCHOOL_MASK_NORMAL, nullptr, false, false, nullptr, true);
                ++_kills;
                Log("gnaw-kill", Acore::StringFormat("raised={} victim={} dead={}", e.raised.ToString(),
                    victim->GetGUID().ToString(), victim->IsAlive() ? 0 : 1));
                EndRound(e, Outcome::VictimDied);
                Retarget(e, raised);
            }

            ObjectGuid _owner;
            Map* _map = nullptr;
            GnawSpec _spec;
            std::vector<std::unique_ptr<Entry>> _entries;
            std::vector<ObjectGuid> _victims;   // every victim this trick was given (the fallback pool)
            GnawPeerHolds _peerHolds;           // the owner's other tricks' holds (HostageTrickGnaw.h)
            uint32 _raises = 0;
            uint32 _kills = 0;
        };
    }

    std::unique_ptr<Gnaw> MakeGnaw(Creature* owner, GnawSpec const& spec)
    {
        return std::make_unique<GnawTrick>(owner, spec);
    }

    ObjectGuid GnawVictimOf(Gnaw const& trick, ObjectGuid raised)
    {
        auto const* gnaw = dynamic_cast<GnawTrick const*>(&trick);
        return gnaw ? gnaw->VictimOf(raised) : ObjectGuid::Empty;
    }

    void SetGnawPeerHolds(Gnaw& trick, GnawPeerHolds holds)
    {
        if (auto* gnaw = dynamic_cast<GnawTrick*>(&trick))
            gnaw->SetPeerHolds(std::move(holds));
    }
}
