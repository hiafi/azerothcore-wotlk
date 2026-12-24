/*
 * mod-dungeon-bosses, Molten Core T1: trash kit A (HANDOFF 3.12, 3.13), on KT-MC's trash frame (Trash.h). The numbers
 * and the pure rules are TrashKitsALogic.h, the data apps/dbc-tools source/npcs/molten_core/trash_a.py and this
 * package's rev.
 *
 *   npc_mcore_molten_giant       Meteor Fists: a hit on its tank that everyone inside shares; Knock Away, no threat cut
 *   npc_mcore_firelord           a Lava Spawn every 15 s; Soul Burn, one Magic dispel every 10 s
 *   npc_mcore_lava_spawn         a Fireball at a random player; alive after 15 s it becomes two (16 at most)
 *   npc_mcore_lava_annihilator   Molten Path: 8 s after one random player, burning ground behind it
 *   npc_mcore_flame_imp          Nova chorus: the swarm casts as one every 8 s, the hit is its living share; the swarm
 *                                is filled up to 2 per player at the pull (section 7 #9 A)
 *   npc_mcore_core_hound         the pack is down inside one 10 s window, or the fallen rise
 *   npc_mcore_ancient_core_hound Kindling: a pool on a player every 15 s; its breath burns the pools it touches away
 *
 * Every shape is registered under ShapeOwner() (the pack's stalker), so a kind takes its own down in OnKindDied; the
 * frame ends whatever is left with the pack. Two of a kind in one pull take turns (KitA::Index, Stagger).
 *
 * The Core Hound's shared death and the Lava Spawn's split follow the stock scripts of this core
 * (src/server/scripts/EasternKingdoms/BlackrockMountain/MoltenCore/molten_core.cpp, npc_mc_core_hound and
 * npc_lava_spawn): the 10 s window, the full health, the 15 s and the 16 are theirs; the code is new.
 */

#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBodies.h"
#include "MoltenCoreKit.h"
#include "MoltenCoreShared.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "Trash.h"
#include "TrashKitsALogic.h"
#include <algorithm>
#include <list>
#include <vector>

namespace
{
    using namespace McTrashA;
    using BossMechanics::Anchor;
    using BossMechanics::MechanicHandle;
    using BossMechanics::MechanicRef;
    using MoltenCoreKit::McTrashAI;
    using MoltenCoreKit::McTrashPackAI;

    // What the kinds of this file share.
    struct KitA : public McTrashAI
    {
        explicit KitA(Creature* creature) : McTrashAI(creature) { }

    protected:
        // Its place among its kind in the pull, the dead counted: 0 leads.
        uint32 Index() const
        {
            McTrashPackAI const* pack = Pack();
            if (!pack)
                return 0;
            uint32 at = 0;
            for (Creature const* c : pack->Members(me->GetEntry()))
            {
                if (c == me)
                    return at;
                ++at;
            }
            return 0;
        }

        uint32 Held() const
        {
            McTrashPackAI const* pack = Pack();
            return pack ? pack->Held() : 0;
        }

        void Log(char const* mechanic, std::string const& detail = {}) const
        {
            McTrashPackAI const* pack = Pack();
            LogFiring(me, kTrashKey, mechanic, pack ? pack->FightMs() : 0, detail);
        }

        bool Casting() const { return me->HasUnitState(UNIT_STATE_CASTING); }

        // Takes one of its shapes down.
        void Drop(MechanicHandle& h)
        {
            if (h)
                Mechanic::Cancel(ShapeOwner(), h);
            h = {};
        }

        // `pct` of the reference row on `target` (the tank row on the tank), by a hit whose amount the script sets.
        void Hit(Player* target, uint32 spell, float pct)
        {
            me->CastCustomSpell(spell, SPELLVALUE_BASE_POINT0, int32(DungeonKit::RefFlatOn(me, target, pct)), target,
                TRIGGERED_FULL_MASK);
        }

        // One more of `entry` beside `me`, on dry floor, in the pack and in the fight. The corpse stays 10 s.
        // `healthPerPlayer` 0: the caller sets its health. A player near enough pulls it inside SummonCreature: it is a
        // member by then (McTrashAI::IsSummonedBy), and AddMember sets the rest up.
        Creature* Raise(uint32 entry, uint32 healthPerPlayer)
        {
            McTrashPackAI* pack = Pack();
            if (!pack)
                return nullptr;
            Position const at = MoltenCoreKit::DrySpot(me, me->GetNearPosition(frand(2.f, 5.f),
                frand(0.f, 2.f * float(M_PI))));
            Creature* add = me->SummonCreature(entry, at, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 10000);
            if (!add)
                return nullptr;
            pack->AddMember(add, healthPerPlayer);
            add->CastSpell(add, SPELL_SPAWN_RISE, true);
            return add;
        }

        // From OnPackPulled of the kind's leader: the missing ones of `wanted` rise, and the kind's health is shared
        // out over all of them.
        void FillUp(uint32 wanted, Unit* who)
        {
            McTrashPackAI* pack = Pack();
            if (!pack)
                return;
            std::vector<Creature*> all = pack->Living(me->GetEntry());
            std::size_t const stood = all.size();
            if (!stood || stood >= wanted)
                return;
            uint64 const whole = uint64(all.front()->GetMaxHealth()) * stood;
            for (std::size_t i = stood; i < wanted; ++i)
            {
                KitA* beside = dynamic_cast<KitA*>(MoltenCoreKit::TrashAIOf(all[i % stood]));
                Creature* const add = beside ? beside->Raise(me->GetEntry(), 0) : nullptr;
                if (!add)
                    continue;
                add->SetLootMode(0);        // no gold: a big raid earns what stands there
                all.push_back(add);
            }
            for (Creature* c : all)
                DungeonKit::RaidCount::ApplyHealth(c, uint32(std::max<uint64>(1, whole / all.size())));
            for (std::size_t i = stood; i < all.size(); ++i)
            {
                if (who && who->IsAlive() && !all[i]->IsEngaged())
                    all[i]->EngageWithTarget(who);      // nobody has a victim yet for the frame to share
                if (McTrashAI* ai = MoltenCoreKit::TrashAIOf(all[i]))
                    ai->OnPackPulled(who);
            }
            Log("fill-up", Acore::StringFormat("entry={} stood={} now={} health={}", me->GetEntry(), stood, all.size(),
                all.front()->GetMaxHealth()));
        }
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Molten Giant 11658
    // ----------------------------------------------------------------------------------------------------------------

    struct npc_mcore_molten_giant : public KitA
    {
        explicit npc_mcore_molten_giant(Creature* creature) : KitA(creature) { }

        enum Events
        {
            EVENT_FISTS = 1,
            EVENT_KNOCK_AWAY
        };

        float HealthWeight() const override { return kGiantWeight; }

        void DescribeKind(BossMechanics::Descriptor& d) const override
        {
            d.targets.emplace_back(NPC_MOLTEN_GIANT, 1);
        }

        void OnPackPulled(Unit* /*who*/) override
        {
            uint32 const at = Index();
            events.ScheduleEvent(EVENT_FISTS, Milliseconds(Stagger(kFistsFirstMs, kFistsEveryMs, at)));
            events.ScheduleEvent(EVENT_KNOCK_AWAY, Milliseconds(Stagger(kKnockFirstMs, kKnockEveryMs, at)));
        }

        void UpdateKind(uint32 diff) override
        {
            events.Update(diff);
            if (Casting())
                return;
            if (uint32 const event = events.ExecuteEvent())
            {
                if (event == EVENT_FISTS)
                {
                    events.ScheduleEvent(EVENT_FISTS, Milliseconds(kFistsEveryMs));
                    Fists();
                    return;
                }
                events.ScheduleEvent(EVENT_KNOCK_AWAY, Milliseconds(KnockAway() ? kKnockEveryMs : kKnockRetryMs));
            }
            DoMeleeAttackIfReady();
        }

        // The circle follows his tank for 4 s; the hit is one lump, split among everyone inside.
        void Fists()
        {
            Player* const tank = me->GetVictim() ? me->GetVictim()->ToPlayer() : nullptr;
            if (!tank)
                return;
            DungeonKit::CastBar(me, SPELL_FISTS_BAR);
            ObjectGuid const anchor = tank->GetGUID();
            uint32 const bodies = FistsBodies(Held());
            BossMechanics::Ordering order;
            order.roleLast = BossMechanics::Role::Healer;
            MechanicRef ref = Mechanic::Soak(ShapeOwner(), Anchor(tank), kFistsRadius, static_cast<uint8>(bodies),
                Milliseconds(kFistsWarnMs));
            ref.Order(order).HealerWithinTankReach().Tag(TAG_FISTS);
            ref.OnResolve([this, anchor](BossMechanics::ResolveResult const& r) { Land(anchor, r.hits); });
            _fists = ref.Handle();
            Log("fists", Acore::StringFormat("on={} bodies={}", tank->GetName(), bodies));
        }

        void Land(ObjectGuid anchor, std::vector<ObjectGuid> const& inside)
        {
            _fists = {};
            if (!me->IsAlive())
                return;
            std::vector<Unit*> takers;
            for (ObjectGuid const& guid : inside)
                if (Player* p = ObjectAccessor::GetPlayer(*me, guid); p && p->IsAlive())
                    takers.push_back(p);
            if (takers.empty())
                if (Player* p = ObjectAccessor::GetPlayer(*me, anchor); p && p->IsAlive())
                    takers.push_back(p);
            for (auto const& [guid, amount] : DungeonKit::SplitShares(me, takers, FistsTotalPct(Held())))
                if (Player* p = ObjectAccessor::GetPlayer(*me, guid))
                    me->CastCustomSpell(SPELL_FISTS_SHARE, SPELLVALUE_BASE_POINT0, int32(amount), p,
                        TRIGGERED_FULL_MASK);
            Log("fists-land", Acore::StringFormat("inside={} of={}", takers.size(), FistsBodies(Held())));
        }

        // Never into the lava: it waits until his tank has floor behind them.
        bool KnockAway()
        {
            Player* const tank = me->GetVictim() ? me->GetVictim()->ToPlayer() : nullptr;
            if (!tank || !me->IsWithinMeleeRange(tank))
                return false;
            if (Mechanic::FlightEnd(tank, me->GetPosition(), BossMechanics::ClearBehind::Throw(kKnockYards)).ground
                != BossMechanics::ClearBehind::Ground::Floor)
                return false;
            me->CastSpell(tank, SPELL_KNOCK_AWAY, true);
            Log("knock-away", tank->GetName());
            return true;
        }

        void OnKindDied(Unit* /*killer*/) override { Drop(_fists); }
        void OnPackEnded(bool /*killed*/) override { _fists = {}; }

    private:
        MechanicHandle _fists;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Firelord 11668 and its Lava Spawns
    // ----------------------------------------------------------------------------------------------------------------

    struct npc_mcore_firelord : public KitA
    {
        explicit npc_mcore_firelord(Creature* creature) : KitA(creature) { }

        enum Events
        {
            EVENT_SPAWN = 1,
            EVENT_SOUL_BURN
        };

        float HealthWeight() const override { return kFirelordWeight; }

        void DescribeKind(BossMechanics::Descriptor& d) const override
        {
            d.targets.emplace_back(NPC_LAVA_SPAWN, 3);
            d.targets.emplace_back(NPC_FIRELORD, 2);
            d.dispels.emplace_back(SPELL_SOUL_BURN, 3, true);
        }

        void OnPackPulled(Unit* /*who*/) override
        {
            uint32 const at = Index();
            if (McTrashPackAI* pack = Pack())
                pack->StripAtEnd(SPELL_SOUL_BURN);
            events.ScheduleEvent(EVENT_SPAWN, Milliseconds(Stagger(kSpawnFirstMs, kSpawnEveryMs, at)));
            events.ScheduleEvent(EVENT_SOUL_BURN, Milliseconds(Stagger(kSoulBurnFirstMs, kSoulBurnEveryMs, at)));
        }

        void UpdateKind(uint32 diff) override
        {
            events.Update(diff);
            if (uint32 const event = events.ExecuteEvent())
            {
                if (event == EVENT_SPAWN)
                {
                    events.ScheduleEvent(EVENT_SPAWN, Milliseconds(kSpawnEveryMs));
                    Spawn();
                }
                else
                {
                    events.ScheduleEvent(EVENT_SOUL_BURN, Milliseconds(kSoulBurnEveryMs));
                    SoulBurn();
                }
            }
            DoMeleeAttackIfReady();
        }

        void Spawn()
        {
            McTrashPackAI* pack = Pack();
            if (!pack)
                return;
            std::size_t const living = pack->Living(NPC_LAVA_SPAWN).size();
            Creature* add = SpawnFits(living) ? Raise(NPC_LAVA_SPAWN, SpawnHealth(pack->Heroic())) : nullptr;
            if (McTrashAI* ai = MoltenCoreKit::TrashAIOf(add))
                ai->OnPackPulled(me->GetVictim());
            Log("spawn", Acore::StringFormat("rose={} living={}", add ? 1 : 0, living + (add ? 1 : 0)));
        }

        // On anyone, his tank too; never on one who still burns.
        void SoulBurn()
        {
            DungeonKit::PickRule rule = FightRule(kSoulBurnYards);
            rule.nonTank = false;
            for (Player* p : MoltenCoreKit::LivingPlayers(me, kSoulBurnYards))
                if (p->HasAura(SPELL_SOUL_BURN))
                    rule.exclude.push_back(p->GetGUID().GetRawValue());
            Player* target = DungeonKit::PickPlayer(me, rule);
            if (!target)
                return;
            me->CastSpell(target, SPELL_SOUL_BURN, true);
            Log("soul-burn", target->GetName());
        }

        std::vector<uint32> MarkAuras() const override { return { SPELL_SOUL_BURN }; }
    };

    struct npc_mcore_lava_spawn : public KitA
    {
        explicit npc_mcore_lava_spawn(Creature* creature) : KitA(creature) { }

        enum Events
        {
            EVENT_FIREBALL = 1,
            EVENT_SPLIT
        };

        static constexpr uint8 EMOTE_SPLIT = 0;

        // From whoever raised it.
        void OnPackPulled(Unit* /*who*/) override
        {
            events.ScheduleEvent(EVENT_FIREBALL, Milliseconds(kFireballFirstMs));
            events.ScheduleEvent(EVENT_SPLIT, Milliseconds(kSplitMs));
        }

        void UpdateKind(uint32 diff) override
        {
            events.Update(diff);
            if (Casting())
                return;
            if (uint32 const event = events.ExecuteEvent())
            {
                if (event == EVENT_SPLIT)
                {
                    events.ScheduleEvent(EVENT_SPLIT, Milliseconds(kSplitMs));
                    Split();
                }
                else
                {
                    events.ScheduleEvent(EVENT_FIREBALL, Milliseconds(kFireballEveryMs));
                    DungeonKit::PickRule rule = FightRule(kFireballYards);
                    rule.nonTank = false;
                    if (Player* target = DungeonKit::PickPlayer(me, rule))
                    {
                        me->CastSpell(target, SPELL_FIREBALL, false);
                        return;
                    }
                }
            }
            DoMeleeAttackIfReady();
        }

        // Two of them, both whole: this one and a new one.
        void Split()
        {
            McTrashPackAI* pack = Pack();
            if (!pack || !SpawnFits(pack->Living(NPC_LAVA_SPAWN).size()))
                return;
            Creature* other = Raise(NPC_LAVA_SPAWN, SpawnHealth(pack->Heroic()));
            if (!other)
                return;
            Talk(EMOTE_SPLIT);
            me->SetFullHealth();
            if (McTrashAI* ai = MoltenCoreKit::TrashAIOf(other))
                ai->OnPackPulled(me->GetVictim());
            Log("split", Acore::StringFormat("living={}", pack->Living(NPC_LAVA_SPAWN).size()));
        }
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Lava Annihilator 11665
    // ----------------------------------------------------------------------------------------------------------------

    struct npc_mcore_lava_annihilator : public KitA
    {
        explicit npc_mcore_lava_annihilator(Creature* creature) : KitA(creature) { }

        enum Events
        {
            EVENT_PATH = 1
        };

        float HealthWeight() const override { return kAnnihilatorWeight; }

        void DescribeKind(BossMechanics::Descriptor& d) const override
        {
            d.targets.emplace_back(NPC_LAVA_ANNIHILATOR, 1);
        }

        std::vector<uint32> MarkAuras() const override { return { SPELL_PATH_MARK }; }

        void OnPackPulled(Unit* /*who*/) override
        {
            MoltenCoreKit::PoolSpec ground;
            ground.radius = kPathRadius;
            ground.pct = kPathPct;
            ground.lifeMs = kPathLifeMs;
            ground.burnSpell = SPELL_PATH_BURN;
            ground.lookSpell = SPELL_PATH_LOOK;
            ground.tag = TAG_PATH_BURN;
            _ground.Configure(std::move(ground));
            events.ScheduleEvent(EVENT_PATH, Milliseconds(Stagger(kPathFirstMs, kPathEveryMs, Index())));
        }

        void UpdateKind(uint32 diff) override
        {
            Creature* const owner = ShapeOwner();
            events.Update(diff);
            _runner.Update(owner, diff);
            _ground.Update(owner, diff);
            if (events.ExecuteEvent() == EVENT_PATH)
            {
                events.ScheduleEvent(EVENT_PATH, Milliseconds(kPathEveryMs));
                Path();
            }
            // A patch for every step it has walked.
            if (_runner.Active() && me->GetExactDist2d(&_last) >= kPathStepYd)
            {
                _last = me->GetPosition();
                _ground.Drop(owner, _last);
            }
            DoMeleeAttackIfReady();
        }

        Player* Prey() const
        {
            DungeonKit::PickRule rule = FightRule(kPathPickYards);
            rule.tankIfAlone = true;
            for (Player* p : MoltenCoreKit::LivingPlayers(me, kPathPickYards))
                if (p->HasAura(SPELL_PATH_MARK))        // another Annihilator's
                    rule.exclude.push_back(p->GetGUID().GetRawValue());
            return DungeonKit::PickPlayer(me, rule);
        }

        void Path()
        {
            Player* const prey = Prey();
            if (!prey)
                return;
            MoltenCoreKit::RunnerSpec run;
            run.chase.speed = kPathSpeed;
            run.chase.life = Milliseconds(kPathMs);
            run.chase.endOnArrive = false;
            run.markAura = SPELL_PATH_MARK;
            run.tag = TAG_PATH_FLEE;
            run.pickNext = [this](Creature* /*chaser*/) -> Unit* { return Prey(); };
            _last = me->GetPosition();
            bool const runs = _runner.Start(ShapeOwner(), me, prey, std::move(run));
            Log("path", Acore::StringFormat("on={} runs={}", prey->GetName(), runs ? 1 : 0));
        }

        void OnKindDied(Unit* /*killer*/) override { Clear(); }     // its fire goes out with it
        void OnPackEnded(bool /*killed*/) override { Clear(); }

    private:
        void Clear()
        {
            Creature* const owner = ShapeOwner();
            _runner.Stop(owner);
            _ground.Clear(owner);
        }

        MoltenCoreKit::FixatedRunner _runner;
        MoltenCoreKit::LavaPools _ground;
        Position _last;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Flame Imp 11669
    // ----------------------------------------------------------------------------------------------------------------

    struct npc_mcore_flame_imp : public KitA
    {
        explicit npc_mcore_flame_imp(Creature* creature) : KitA(creature) { }

        float HealthWeight() const override { return kImpWeight; }

        void DescribeKind(BossMechanics::Descriptor& d) const override
        {
            d.targets.push_back(BossMechanics::TargetEntry(NPC_FLAME_IMP, 1).AoeOk());
        }

        void OnPackPulled(Unit* who) override
        {
            _beat = 0;
            _sung = 0;
            _winds = false;
            uint32 const swarm = SwarmSize(Held());
            ScaleMelee(SwarmMelee(swarm));
            if (Index() == 0)
                FillUp(swarm, who);
        }

        void UpdateKind(uint32 /*diff*/) override
        {
            McTrashPackAI* const pack = Pack();
            if (!pack)
                return;
            uint32 const now = pack->FightMs();
            if (uint32 const beat = ChorusBeat(now); beat != _beat)
            {
                _beat = beat;
                _winds = false;
            }
            if (_sung < _beat && Leads(*pack))
                Chorus(*pack);
            if (!_winds && ChorusWindsUp(now))
            {
                _winds = true;
                DungeonKit::CastBar(me, SPELL_NOVA_BAR);
            }
            DoMeleeAttackIfReady();
        }

        // The hit is one, whatever the swarm: the leader deals it for all, and the whole swarm knows the beat is sung,
        // so the next leader neither sings it again nor misses it when this one dies.
        void Chorus(McTrashPackAI const& pack)
        {
            std::vector<Creature*> const swarm = pack.Living(NPC_FLAME_IMP);
            for (Creature* c : swarm)
                if (auto* imp = dynamic_cast<npc_mcore_flame_imp*>(MoltenCoreKit::TrashAIOf(c)))
                    imp->_sung = _beat;
            std::size_t const alive = swarm.size();
            float const pct = ChorusPct(alive, SwarmSize(pack.Held()));
            std::vector<Player*> const players = Fighters(kChorusYards);
            for (Player* p : players)
                Hit(p, SPELL_NOVA_HIT, pct);
            Log("chorus", Acore::StringFormat("imps={} pct={:.1f} hit={}", alive, pct, players.size()));
        }

        void OnPackEnded(bool /*killed*/) override { ScaleMelee(1.f); }

    private:
        bool Leads(McTrashPackAI const& pack) const
        {
            std::vector<Creature*> const living = pack.Living(NPC_FLAME_IMP);
            return !living.empty() && living.front() == me;
        }

        // Its template's swing x `factor`.
        void ScaleMelee(float factor)
        {
            if (_swingMax <= 0.f)
            {
                _swingMin = me->GetWeaponDamageRange(BASE_ATTACK, MINDAMAGE);
                _swingMax = me->GetWeaponDamageRange(BASE_ATTACK, MAXDAMAGE);
            }
            me->SetBaseWeaponDamage(BASE_ATTACK, MINDAMAGE, _swingMin * factor);
            me->SetBaseWeaponDamage(BASE_ATTACK, MAXDAMAGE, _swingMax * factor);
            me->UpdateDamagePhysical(BASE_ATTACK);
        }

        uint32 _beat = 0;           // the last this imp saw, and the last the swarm sang
        uint32 _sung = 0;
        bool _winds = false;
        float _swingMin = 0.f;
        float _swingMax = 0.f;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Core Hound 11671
    // ----------------------------------------------------------------------------------------------------------------

    struct npc_mcore_core_hound : public KitA
    {
        explicit npc_mcore_core_hound(Creature* creature) : KitA(creature), _body(BodySpec()) { }

        enum Events
        {
            EVENT_BITE = 1
        };

        enum Emotes : uint8
        {
            EMOTE_SMOLDER = 0,
            EMOTE_REIGNITE = 1
        };

        float HealthWeight() const override { return kHoundWeight; }
        bool IsBody() const override { return _body.Fallen(); }

        void OnPackPulled(Unit* who) override
        {
            _window.Reset();
            events.ScheduleEvent(EVENT_BITE, Milliseconds(kBiteFirstMs));
            if (Index() != 0)
                return;
            FillUp(HoundPack(Held()), who);
            if (McTrashPackAI* pack = Pack())
                pack->StripAtEnd(SPELL_SERRATED_BITE);
            // The bots bring all of them down level, hold each at 10%, then burst.
            BossMechanics::KillTogetherSpec together;
            if (McTrashPackAI const* pack = Pack())
                for (Creature const* c : pack->Members(NPC_CORE_HOUND))
                    together.units.push_back(c->GetGUID());
            if (together.units.size() < 2 || together.units.size() > kHoundsMax)
                return;
            together.floorPct = 10.f;
            together.evenPct = 5.f;
            together.levelHoldPct = 15.f;
            Mechanic::EditDescriptor(ShapeOwner(), [&together](BossMechanics::Descriptor& d)
            {
                Mechanic::AddKillTogether(d, together);
            });
        }

        void UpdateKind(uint32 diff) override
        {
            if (Watch(diff) || _body.Fallen())
                return;
            events.Update(diff);
            if (events.ExecuteEvent() == EVENT_BITE)
            {
                events.ScheduleEvent(EVENT_BITE, Milliseconds(kBiteEveryMs));
                if (Unit* victim = me->GetVictim(); victim && me->IsWithinMeleeRange(victim))
                    me->CastSpell(victim, SPELL_SERRATED_BITE, true);
            }
            DoMeleeAttackIfReady();
        }

        // Out of a pull, and once the pack is over, it dies as anything does.
        void DamageTaken(Unit* /*attacker*/, uint32& damage, DamageEffectType /*type*/,
            SpellSchoolMask /*school*/) override
        {
            if (Pack())
                _body.Intercept(me, damage);
        }

        void OnPackEnded(bool /*killed*/) override
        {
            _body.Reset(me);
            _window.Reset();
        }

    private:
        static DungeonKit::HeldBodySpec BodySpec()
        {
            DungeonKit::HeldBodySpec spec;
            spec.holds = 255;
            spec.revivePct = kHoundRisePct;
            spec.dungeon = kLogDungeon;
            spec.boss = kTrashKey;
            spec.onFall = [](Creature* body) { body->AI()->Talk(EMOTE_SMOLDER); };
            spec.onRevive = [](Creature* body)
            {
                body->AI()->Talk(EMOTE_REIGNITE);
                body->CastSpell(body, SPELL_HOUND_RISE, true);
            };
            return spec;
        }

        // The first hound of the pack that is not dead keeps the clock, lying or standing. True: they are all dead.
        bool Watch(uint32 diff)
        {
            McTrashPackAI const* pack = Pack();
            if (!pack)
                return false;
            std::vector<npc_mcore_core_hound*> hounds;
            for (Creature* c : pack->Members(NPC_CORE_HOUND))
                if (c->IsAlive())
                    if (auto* ai = dynamic_cast<npc_mcore_core_hound*>(MoltenCoreKit::TrashAIOf(c)))
                        hounds.push_back(ai);
            if (hounds.empty() || hounds.front() != this)
                return false;
            std::size_t const fallen = std::count_if(hounds.begin(), hounds.end(),
                [](npc_mcore_core_hound const* ai) { return ai->_body.Fallen(); });
            uint32 const before = _window.Ms();
            switch (_window.Step(diff, hounds.size(), fallen))
            {
                case HoundVerdict::Wait:
                    return false;
                case HoundVerdict::AllDead:
                    Log("pack-dead", Acore::StringFormat("hounds={} window={}", hounds.size(), before));
                    for (auto it = hounds.rbegin(); it != hounds.rend(); ++it)     // the one that asks goes last
                        (*it)->_body.Finish((*it)->me);
                    return true;
                case HoundVerdict::Rise:
                    Log("pack-rises", Acore::StringFormat("fallen={} of={}", fallen, hounds.size()));
                    for (npc_mcore_core_hound* ai : hounds)
                        ai->_body.Revive(ai->me);
                    return false;
            }
            return false;
        }

        DungeonKit::HeldBody _body;
        HoundWindow _window;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Ancient Core Hound 11673
    // ----------------------------------------------------------------------------------------------------------------

    struct npc_mcore_ancient_core_hound : public KitA
    {
        explicit npc_mcore_ancient_core_hound(Creature* creature) : KitA(creature) { }

        enum Events
        {
            EVENT_KINDLING = 1,
            EVENT_BREATH,
            EVENT_VICIOUS_BITE
        };

        float HealthWeight() const override { return kAncientWeight; }

        void DescribeKind(BossMechanics::Descriptor& d) const override
        {
            d.targets.emplace_back(NPC_ANCIENT_CORE_HOUND, 1);
            // Its tank turns it so that the breath takes as many pools as it can.
            d.frontalAims.emplace_back(MoltenCoreKit::NPC_KIT_STALKER);
        }

        std::vector<uint32> MarkAuras() const override { return { SPELL_KINDLING_MARK }; }

        void OnPackPulled(Unit* /*who*/) override
        {
            _landed = false;
            MoltenCoreKit::PoolSpec pool;
            pool.radius = kPoolRadius;
            pool.pct = kPoolPct;
            pool.lifeMs = kPoolLifeMs;
            pool.burnSpell = SPELL_KINDLING_BURN;
            pool.tag = TAG_KINDLING_POOL;
            pool.onDrop = [this](uint32 id, Position const& at) { Watched(id, at); };
            _pools.Configure(std::move(pool));
            uint32 const at = Index();
            events.ScheduleEvent(EVENT_KINDLING, Milliseconds(Stagger(kKindlingFirstMs, kKindlingEveryMs, at)));
            events.ScheduleEvent(EVENT_BREATH, Milliseconds(Stagger(kBreathFirstMs, kBreathEveryMs, at)));
            events.ScheduleEvent(EVENT_VICIOUS_BITE, Milliseconds(kViciousFirstMs));
        }

        void UpdateKind(uint32 diff) override
        {
            Creature* const owner = ShapeOwner();
            _pools.Update(owner, diff);
            if (_landed)
            {
                _landed = false;
                BurnPools();
            }
            events.Update(diff);
            if (Casting())
                return;
            switch (events.ExecuteEvent())
            {
                case EVENT_KINDLING:
                    events.ScheduleEvent(EVENT_KINDLING, Milliseconds(kKindlingEveryMs));
                    Kindling();
                    break;
                case EVENT_BREATH:
                    events.ScheduleEvent(EVENT_BREATH, Milliseconds(kBreathEveryMs));
                    Breath();
                    return;
                case EVENT_VICIOUS_BITE:
                    events.ScheduleEvent(EVENT_VICIOUS_BITE, Milliseconds(kViciousEveryMs));
                    if (Unit* victim = me->GetVictim(); victim && me->IsWithinMeleeRange(victim))
                        me->CastSpell(victim, kStockViciousBite, false);
                    break;
                default:
                    break;
            }
            DoMeleeAttackIfReady();
        }

        void Kindling()
        {
            DungeonKit::PickRule rule = FightRule(kBreathYards + 10.f);     // where the breath can still take the pool
            rule.tankIfAlone = true;
            Player* const target = DungeonKit::PickPlayer(me, rule);
            if (!target)
                return;
            _mark = _pools.Mark(ShapeOwner(), target, kKindlingMarkMs, SPELL_KINDLING_MARK, TAG_KINDLING_MARK);
            Log("kindling", Acore::StringFormat("on={} pools={}", target->GetName(), _pools.Count()));
        }

        // The frontal spares his tank, who takes half of it as a hit of its own: he has to stand there.
        void Breath()
        {
            DungeonKit::CastBar(me, SPELL_BREATH_BAR);
            MechanicRef ref = Mechanic::Cone(ShapeOwner(), me, kBreathDeg, kBreathYards, Milliseconds(kBreathWarnMs),
                BossMechanics::TankExempt::Yes);
            ref.Damage(kBreathPct).TankDamage(kBreathPct).School(SPELL_SCHOOL_FIRE).Spell(SPELL_BREATH_HIT)
                .HoldTankFacing(me).Tag(TAG_BREATH);
            ref.OnResolve([this](BossMechanics::ResolveResult const&)
            {
                _landed = true;
                _facing = me->GetOrientation();
            });
            _breath = ref.Handle();
            Log("breath", Acore::StringFormat("pools={}", _pools.Count()));
        }

        // The tick after the breath: every pool it touched is gone, any dog's, and each costs the whole raid.
        void BurnPools()
        {
            _breath = {};
            McTrashPackAI const* pack = Pack();
            if (!pack)
                return;
            if (Unit* victim = me->GetVictim(); victim && victim->IsPlayer() && me->IsWithinMeleeRange(victim))
                me->CastSpell(victim, SPELL_BREATH_TANK, true);
            uint32 burnt = 0;
            Creature* const owner = ShapeOwner();
            for (Creature* c : pack->Living(NPC_ANCIENT_CORE_HOUND))
            {
                auto* ai = dynamic_cast<npc_mcore_ancient_core_hound*>(MoltenCoreKit::TrashAIOf(c));
                if (!ai)
                    continue;
                for (MoltenCoreKit::PoolSpot const& pool : ai->_pools.All())
                {
                    if (!BreathTouches(me->GetPositionX(), me->GetPositionY(), _facing, pool.at.x, pool.at.y,
                        pool.radius))
                        continue;
                    ai->_pools.Remove(owner, pool.id);
                    ++burnt;
                    Position at(pool.at.x, pool.at.y, me->GetPositionZ());
                    me->UpdateGroundPositionZ(at.m_positionX, at.m_positionY, at.m_positionZ);
                    if (Creature* look = me->SummonCreature(MoltenCoreKit::NPC_KIT_STALKER, at,
                        TEMPSUMMON_TIMED_DESPAWN, 3000))
                        look->CastSpell(look, SPELL_DETONATE_LOOK, true);
                }
            }
            if (burnt)
                for (Player* p : Fighters(kDetonateYards))
                    Hit(p, SPELL_DETONATE_HIT, kDetonatePct * float(burnt));
            Log("breath-land", Acore::StringFormat("burnt={} left={}", burnt, _pools.Count()));
        }

        void OnKindDied(Unit* /*killer*/) override
        {
            Drop(_mark);
            Drop(_breath);
            _pools.Clear(ShapeOwner());
        }

        void OnPackEnded(bool /*killed*/) override
        {
            _mark = {};
            _breath = {};
            _landed = false;
            _pools.Clear(ShapeOwner());
        }

    private:
        // The pool's look joins the encounter, so a bot tank can aim the breath at it.
        void Watched(uint32 /*id*/, Position const& at)
        {
            Creature* const owner = ShapeOwner();
            std::list<Creature*> looks;
            owner->GetCreatureListWithEntryInGrid(looks, MoltenCoreKit::NPC_KIT_STALKER, 100.f);
            for (Creature* look : looks)
                if (look->GetExactDist2d(&at) < 0.5f)
                    Mechanic::TrackUnit(owner, look);
        }

        MoltenCoreKit::LavaPools _pools;
        MechanicHandle _mark;
        MechanicHandle _breath;
        bool _landed = false;
        float _facing = 0.f;        // the dog's, as the breath landed
    };
}

void AddSC_mcore_trash_kits_a()
{
    RegisterDungeonReworkCreatureAI(npc_mcore_molten_giant, kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_mcore_firelord, kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_mcore_lava_spawn, kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_mcore_lava_annihilator, kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_mcore_flame_imp, kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_mcore_core_hound, kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_mcore_ancient_core_hound, kInstanceScriptName);
}
