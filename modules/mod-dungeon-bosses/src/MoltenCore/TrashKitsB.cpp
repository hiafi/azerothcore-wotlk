/*
 * mod-dungeon-bosses, Molten Core T2: trash kit B (HANDOFF 3.12, 3.13), on KT-MC's trash frame (Trash.h). The numbers
 * and the pure rules are TrashKitsBLogic.h, the data apps/dbc-tools source/npcs/molten_core/trash_b.py and this
 * package's rev.
 *
 *   npc_mcore_lava_surger       Surge: a 3 s mark on the farthest player, then a charge down that line that knocks
 *                               everyone on it aside (KT-MC's FarthestCharge)
 *   npc_mcore_molten_destroyer  Massive Tremor: 3 s, a 13 yd circle on it, 50% and a 4 s caster lockout; no Knockdown
 *   npc_mcore_firewalker        Fire Blossom: it roots itself and channels 6 s at one player, each tick harder; the
 *                               target breaks it by getting 30 yd away; no Incite Flames
 *   npc_mcore_flameguard        Cone of Fire: it turns to a random player, 2 s, a 20 yd cone, 50%; no Melt Armor
 *   npc_mcore_lava_elemental    Pyroclast Barrage: 5 yd circles on 1 player in 5, 2 s, 40%
 *   npc_mcore_lava_reaver       Reave: a half circle in front of it, 2 s, 50% (heroic 60%); each Reave stacks Molten
 *                               Strike on its tank, who trades at 3
 *
 * Every shape is registered under ShapeOwner() (the pack's stalker), so a kind takes its own down in OnKindDied; the
 * frame ends whatever is left with the pack. Two of a kind in one pull take turns (KitB::Index, Stagger). The stock
 * SmartAI rows of 11659, 11666, 11667 and 12101 are retired by rev_trash_b_molten_core.sql; 12076 and 12100 had none.
 *
 * Mirrored stock rules: the cadences (Surge every 12 to 15 s, Massive Tremor every 12 s, Fire Blossom every 15 s for
 * 6 s, Cone of Fire every 10 s) are the stock SmartAI rows' of this core (data/sql/base/db_world/smart_scripts.sql,
 * entries 11659, 11666, 11667, 12101; the file is the DB squash commit 49712bd12f by Francesco Borzi, the rows'
 * original authors are not in its history). No code is mirrored.
 */

#include "Creature.h"
#include "DungeonKit.h"
#include "MoltenCoreKit.h"
#include "MoltenCoreShared.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "Trash.h"
#include "TrashKitsBLogic.h"
#include <algorithm>
#include <vector>

namespace
{
    using namespace McTrashB;
    using BossMechanics::Anchor;
    using BossMechanics::MechanicHandle;
    using BossMechanics::MechanicRef;
    using MoltenCoreKit::McTrashAI;
    using MoltenCoreKit::McTrashPackAI;

    // What the kinds of this file share (the shape of T1's KitA).
    struct KitB : public McTrashAI
    {
        explicit KitB(Creature* creature) : McTrashAI(creature) { }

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

        bool Heroic() const
        {
            McTrashPackAI const* pack = Pack();
            return pack && pack->Heroic();
        }

        void Log(char const* mechanic, std::string const& detail = {}) const
        {
            McTrashPackAI const* pack = Pack();
            LogFiring(me, kTrashKey, mechanic, pack ? pack->FightMs() : 0, detail);
        }

        bool Casting() const { return me->HasUnitState(UNIT_STATE_CASTING); }

        // Takes one of its shapes down (only in OnKindDied: in OnPackEnded the pack is closed and ShapeOwner() is
        // the mob).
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

        // Held where it stands: no chase, no turn.
        void Root(bool on)
        {
            if (on == _rooted)
                return;
            _rooted = on;
            me->SetControlled(on, UNIT_STATE_ROOT);
        }

        bool _rooted = false;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Lava Surger 12101
    // ----------------------------------------------------------------------------------------------------------------

    struct npc_mcore_lava_surger : public KitB
    {
        explicit npc_mcore_lava_surger(Creature* creature) : KitB(creature) { }

        enum Events
        {
            EVENT_SURGE = 1
        };

        float HealthWeight() const override { return kSurgerWeight; }

        void DescribeKind(BossMechanics::Descriptor& d) const override
        {
            d.targets.emplace_back(NPC_LAVA_SURGER, 1);
        }

        std::vector<uint32> MarkAuras() const override { return { SPELL_SURGE_MARK }; }

        void OnPackPulled(Unit* /*who*/) override
        {
            events.ScheduleEvent(EVENT_SURGE, Milliseconds(Stagger(kSurgeFirstMs, kSurgeEveryMs, Index())));
        }

        void MovementInform(uint32 type, uint32 id) override { _charge.MovementInform(type, id); }

        void UpdateKind(uint32 diff) override
        {
            events.Update(diff);
            if (_charge.Active())
            {
                if (_charge.Update(ShapeOwner(), me, diff))
                    Log("surge-end");
                return;
            }
            if (Casting())
                return;
            if (events.ExecuteEvent() == EVENT_SURGE)
            {
                bool const went = Surge();
                events.ScheduleEvent(EVENT_SURGE, Milliseconds(went ? kSurgeEveryMs : kSurgeRetryMs));
                if (went)
                    return;
            }
            DoMeleeAttackIfReady();
        }

        // The farthest player it fights and sees, if anyone is 8 yd or more off; one another Surger has marked is never
        // the aim. The wall ray is as long as the lane.
        bool Surge()
        {
            MoltenCoreKit::FarthestChargeSpec spec;
            DungeonKit::LineStrikeSpec& strike = spec.lane.strike;
            strike.width = kSurgeWidthYd;
            strike.overrun = kSurgeOverrunYd;
            strike.excludeSourceEnd = kSurgeSkipYd;
            strike.warn = Milliseconds(kSurgeWarnMs);
            strike.pct = kSurgePct;
            strike.tankPct = kSurgePct;
            strike.school = SPELL_SCHOOL_NORMAL;
            strike.spellId = SPELL_SURGE_HIT;
            strike.weakened = false;
            strike.tag = TAG_SURGE;
            strike.onHit = [this](Unit* hit) { Knock(hit); };
            spec.lane.speed = kSurgeSpeed;
            spec.lane.rayYd = kSurgeMaxYd + kSurgeOverrunYd;
            spec.minYd = kSurgeMinYd;
            spec.maxYd = kSurgeMaxYd;
            spec.markAura = SPELL_SURGE_MARK;
            spec.skip = [this](Player const* player)
            {
                return player->HasAura(SPELL_SURGE_MARK) || !player->IsInCombat() || MoltenCoreKit::IsThrown(player)
                    || !me->IsWithinLOSInMap(player);
            };
            Player* const aim = _charge.Start(ShapeOwner(), me, std::move(spec));
            if (!aim)
                return false;
            DungeonKit::CastBar(me, SPELL_SURGE_BAR);
            Log("surge", Acore::StringFormat("on={} yd={:.0f}", aim->GetName(), me->GetExactDist2d(aim)));
            return true;
        }

        // Everyone on the lane goes aside; never into the lava (the hit still lands).
        void Knock(Unit* hit)
        {
            Player* const player = hit ? hit->ToPlayer() : nullptr;
            if (!player || !player->IsAlive())
                return;
            if (Mechanic::FlightEnd(player, me->GetPosition(), BossMechanics::ClearBehind::Throw(kSurgeKnockYd)).ground
                != BossMechanics::ClearBehind::Ground::Floor)
                return;
            me->CastSpell(player, SPELL_SURGE_KNOCK, true);
        }

        // Its run and its mark end with it; a pack that ends takes the lane down itself.
        void OnKindDied(Unit* /*killer*/) override { _charge.Stop(ShapeOwner(), me); }
        void OnPackEnded(bool /*killed*/) override { _charge.Stop(ShapeOwner(), me); }

    private:
        MoltenCoreKit::FarthestCharge _charge;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Molten Destroyer 11659
    // ----------------------------------------------------------------------------------------------------------------

    struct npc_mcore_molten_destroyer : public KitB
    {
        explicit npc_mcore_molten_destroyer(Creature* creature) : KitB(creature) { }

        enum Events
        {
            EVENT_TREMOR = 1
        };

        float HealthWeight() const override { return kDestroyerWeight; }

        void DescribeKind(BossMechanics::Descriptor& d) const override
        {
            d.targets.emplace_back(NPC_MOLTEN_DESTROYER, 1);
        }

        void OnPackPulled(Unit* /*who*/) override
        {
            events.ScheduleEvent(EVENT_TREMOR, Milliseconds(Stagger(kTremorFirstMs, kTremorEveryMs, Index())));
        }

        void UpdateKind(uint32 diff) override
        {
            events.Update(diff);
            if (Casting())
                return;
            if (events.ExecuteEvent() == EVENT_TREMOR)
            {
                events.ScheduleEvent(EVENT_TREMOR, Milliseconds(kTremorEveryMs));
                Tremor();
                return;
            }
            DoMeleeAttackIfReady();
        }

        // A circle on it that follows it for 3 s. Its own tank cannot step out and takes it as everyone does.
        void Tremor()
        {
            DungeonKit::CastBar(me, SPELL_TREMOR_BAR);
            MechanicRef ref = Mechanic::Circle(ShapeOwner(), Anchor(me), kTremorRadius, Milliseconds(kTremorWarnMs));
            ref.Damage(kTremorPct).TankDamage(kTremorPct).Spell(SPELL_TREMOR_HIT).Rider(SPELL_TREMOR_LOCK)
                .Color(BossMechanics::Color::Red).Tag(TAG_TREMOR);
            _tremor = ref.Handle();
            Log("tremor", Acore::StringFormat("pct={:.0f}", kTremorPct));
        }

        void OnKindDied(Unit* /*killer*/) override { Drop(_tremor); }
        void OnPackEnded(bool /*killed*/) override { _tremor = {}; }

    private:
        MechanicHandle _tremor;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Firewalker 11666
    // ----------------------------------------------------------------------------------------------------------------

    struct npc_mcore_firewalker : public KitB
    {
        explicit npc_mcore_firewalker(Creature* creature) : KitB(creature) { }

        enum Events
        {
            EVENT_BLOSSOM = 1
        };

        float HealthWeight() const override { return kFirewalkerWeight; }

        void DescribeKind(BossMechanics::Descriptor& d) const override
        {
            d.targets.emplace_back(NPC_FIREWALKER, 2);      // its channel roots it and holds a player: first down
        }

        std::vector<uint32> MarkAuras() const override { return { SPELL_BLOSSOM_CHANNEL }; }

        void OnPackPulled(Unit* /*who*/) override
        {
            _channeling = false;
            if (McTrashPackAI* pack = Pack())
                pack->StripAtEnd(SPELL_BLOSSOM_CHANNEL);
            events.ScheduleEvent(EVENT_BLOSSOM, Milliseconds(Stagger(kBlossomFirstMs, kBlossomEveryMs, Index())));
        }

        void UpdateKind(uint32 diff) override
        {
            events.Update(diff);
            Tick(diff);
            if (_channeling || Casting())
                return;
            if (events.ExecuteEvent() == EVENT_BLOSSOM)
            {
                bool const went = Blossom();
                events.ScheduleEvent(EVENT_BLOSSOM, Milliseconds(went ? kBlossomEveryMs : kBlossomRetryMs));
                if (went)
                    return;
            }
            DoMeleeAttackIfReady();
        }

        // Anyone it can still lose within 28 yd, a tank only when alone: it roots itself and channels 6 s. The hits
        // are its own, one a second (2%, 4% ... 10%); the registry's circle on it is the sixth hit (12%) and what the
        // bots read: the target alone is eligible, and it must be out of the 30 yd.
        bool Blossom()
        {
            DungeonKit::PickRule rule = FightRule(kBlossomPickYd);
            rule.tankIfAlone = true;
            for (Player* p : MoltenCoreKit::LivingPlayers(me, kBlossomPickYd))
                if (p->HasAura(SPELL_BLOSSOM_CHANNEL))      // another Firewalker's
                    rule.exclude.push_back(p->GetGUID().GetRawValue());
            Player* const target = DungeonKit::PickPlayer(me, rule);
            if (!target)
                return false;
            Root(true);
            if (me->CastSpell(target, SPELL_BLOSSOM_CHANNEL, false) != SPELL_CAST_OK)
            {
                Root(false);
                return false;
            }
            _target = target->GetGUID();
            _tick = 0;
            _tickInMs = kBlossomTickMs;
            _channelMs = 0;
            _channeling = true;
            BossMechanics::Eligibility who;
            who.carriers.insert(target->GetGUID());
            MechanicRef ref = Mechanic::Circle(ShapeOwner(), Anchor(me), kBlossomBreakYd, Milliseconds(kBlossomMs));
            ref.Eligible(who).NoFillTimer().Damage(BlossomPct(kBlossomTicks)).TankDamage(BlossomPct(kBlossomTicks))
                .Spell(SPELL_BLOSSOM_END).Color(BossMechanics::Color::Orange).Tag(TAG_BLOSSOM);
            _circle = ref.Handle();
            Log("blossom", Acore::StringFormat("on={} yd={:.0f}", target->GetName(), me->GetExactDist2d(target)));
            return true;
        }

        // Every second of the channel: broken at 30 yd, else harder than the last.
        void Tick(uint32 diff)
        {
            if (!_channeling)
                return;
            _channelMs += diff;
            Spell const* const cast = me->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
            if (BlossomCutShort(cast && cast->GetSpellInfo()->Id == SPELL_BLOSSOM_CHANNEL, _channelMs))
            {
                EndBlossom("cut-short", true);
                return;
            }
            _tickInMs = _tickInMs > diff ? _tickInMs - diff : 0;
            if (_tickInMs)
                return;
            _tickInMs = kBlossomTickMs;
            ++_tick;
            Player* const target = ObjectAccessor::GetPlayer(*me, _target);
            if (!target || !target->IsAlive())
            {
                EndBlossom("target-gone", true);
                return;
            }
            float const yd = me->GetExactDist2d(target);
            if (BlossomBroken(yd))
            {
                EndBlossom("broken", true, yd);
                return;
            }
            if (_tick >= kBlossomTicks)
            {
                EndBlossom("done", false, yd);      // the circle lands the sixth hit itself
                return;
            }
            Hit(target, SPELL_BLOSSOM_TICK, BlossomPct(_tick));
            Log("blossom-tick", Acore::StringFormat("tick={} pct={:.0f} yd={:.0f}", _tick, BlossomPct(_tick), yd));
        }

        void EndBlossom(char const* why, bool dropCircle, float yd = 0.f)
        {
            _channeling = false;
            if (dropCircle)
                Drop(_circle);
            _circle = {};
            if (Player* target = ObjectAccessor::GetPlayer(*me, _target))
                target->RemoveAurasDueToSpell(SPELL_BLOSSOM_CHANNEL, me->GetGUID());
            if (me->IsAlive())
                me->InterruptNonMeleeSpells(false);
            Root(false);
            Log("blossom-end", Acore::StringFormat("why={} tick={} yd={:.0f}", why, _tick, yd));
        }

        void OnKindDied(Unit* /*killer*/) override
        {
            if (_channeling)
                EndBlossom("died", true);
        }

        void OnPackEnded(bool /*killed*/) override
        {
            _channeling = false;
            _circle = {};
            Root(false);
        }

    private:
        ObjectGuid _target;
        MechanicHandle _circle;
        uint32 _tick = 0;
        uint32 _tickInMs = 0;
        uint32 _channelMs = 0;
        bool _channeling = false;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Flameguard 11667
    // ----------------------------------------------------------------------------------------------------------------

    struct npc_mcore_flameguard : public KitB
    {
        explicit npc_mcore_flameguard(Creature* creature) : KitB(creature) { }

        enum Events
        {
            EVENT_CONE = 1
        };

        float HealthWeight() const override { return kFlameguardWeight; }

        void DescribeKind(BossMechanics::Descriptor& d) const override
        {
            d.targets.emplace_back(NPC_FLAMEGUARD, 1);
        }

        void OnPackPulled(Unit* /*who*/) override
        {
            _holdMs = 0;
            events.ScheduleEvent(EVENT_CONE, Milliseconds(Stagger(kConeFirstMs, kConeEveryMs, Index())));
        }

        void UpdateKind(uint32 diff) override
        {
            events.Update(diff);
            if (_holdMs)
            {
                _holdMs = _holdMs > diff ? _holdMs - diff : 0;
                if (!_holdMs)
                    Root(false);
                return;
            }
            if (Casting())
                return;
            if (events.ExecuteEvent() == EVENT_CONE)
            {
                bool const went = Cone();
                events.ScheduleEvent(EVENT_CONE, Milliseconds(went ? kConeEveryMs : kConeRetryMs));
                if (went)
                    return;
            }
            DoMeleeAttackIfReady();
        }

        // It turns to a random player within the cone's reach (its tank only when alone) and stands there for the
        // 2 s. Its own tank is spared, as in any frontal.
        bool Cone()
        {
            DungeonKit::PickRule rule = FightRule(kConeYd);
            rule.tankIfAlone = true;
            Player* const target = DungeonKit::PickPlayer(me, rule);
            if (!target)
                return false;
            me->StopMoving();
            me->SetFacingToObject(target);
            Root(true);
            _holdMs = kConeHoldMs;
            DungeonKit::CastBar(me, SPELL_CONE_BAR);
            MechanicRef ref = Mechanic::Cone(ShapeOwner(), me, kConeArcDeg, kConeYd, Milliseconds(kConeWarnMs),
                BossMechanics::TankExempt::Yes);
            ref.Damage(kConePct).TankDamage(kConePct).School(SPELL_SCHOOL_FIRE).Spell(SPELL_CONE_HIT)
                .Color(BossMechanics::Color::Orange).Tag(TAG_CONE);
            _cone = ref.Handle();
            Log("cone", Acore::StringFormat("on={} yd={:.0f}", target->GetName(), me->GetExactDist2d(target)));
            return true;
        }

        void OnKindDied(Unit* /*killer*/) override { Drop(_cone); }

        void OnPackEnded(bool /*killed*/) override
        {
            _cone = {};
            _holdMs = 0;
            Root(false);
        }

    private:
        MechanicHandle _cone;
        uint32 _holdMs = 0;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Lava Elemental 12076
    // ----------------------------------------------------------------------------------------------------------------

    struct npc_mcore_lava_elemental : public KitB
    {
        explicit npc_mcore_lava_elemental(Creature* creature) : KitB(creature) { }

        enum Events
        {
            EVENT_BARRAGE = 1
        };

        float HealthWeight() const override { return kElementalWeight; }

        void DescribeKind(BossMechanics::Descriptor& d) const override
        {
            d.targets.emplace_back(NPC_LAVA_ELEMENTAL, 1);
        }

        void OnPackPulled(Unit* /*who*/) override
        {
            events.ScheduleEvent(EVENT_BARRAGE, Milliseconds(Stagger(kBarrageFirstMs, kBarrageEveryMs, Index())));
        }

        void UpdateKind(uint32 diff) override
        {
            events.Update(diff);
            if (Casting())
                return;
            if (events.ExecuteEvent() == EVENT_BARRAGE)
            {
                events.ScheduleEvent(EVENT_BARRAGE, Milliseconds(kBarrageEveryMs));
                if (Barrage())
                    return;
            }
            DoMeleeAttackIfReady();
        }

        // A rock on the spot of 1 player in 5, the tank among them: a 5 yd circle that lands in 2 s. Weakened.
        bool Barrage()
        {
            DungeonKit::PickRule rule = FightRule(kBarrageYd);
            rule.nonTank = false;
            std::vector<Player*> const targets = DungeonKit::PickPlayers(me, rule, BarrageTargets(Held()));
            if (targets.empty())
                return false;
            DungeonKit::CastBar(me, SPELL_BARRAGE_BAR);
            _circles.clear();
            for (Player* p : targets)
            {
                MechanicRef ref = Mechanic::Circle(ShapeOwner(), Anchor(p->GetPosition()), kBarrageRadius,
                    Milliseconds(kBarrageWarnMs));
                ref.Damage(kBarragePct).TankDamage(kBarragePct).Weakened().Spell(SPELL_BARRAGE_HIT)
                    .Color(BossMechanics::Color::Red).Tag(TAG_BARRAGE);
                _circles.push_back(ref.Handle());
            }
            Log("barrage", Acore::StringFormat("circles={} held={}", targets.size(), Held()));
            return true;
        }

        void OnKindDied(Unit* /*killer*/) override
        {
            for (MechanicHandle& h : _circles)
                Drop(h);
            _circles.clear();
        }

        void OnPackEnded(bool /*killed*/) override { _circles.clear(); }

    private:
        std::vector<MechanicHandle> _circles;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Lava Reaver 12100
    // ----------------------------------------------------------------------------------------------------------------

    struct npc_mcore_lava_reaver : public KitB
    {
        explicit npc_mcore_lava_reaver(Creature* creature) : KitB(creature) { }

        enum Events
        {
            EVENT_REAVE = 1
        };

        float HealthWeight() const override { return kReaverWeight; }

        void DescribeKind(BossMechanics::Descriptor& d) const override
        {
            d.targets.emplace_back(NPC_LAVA_REAVER, 1);
            d.tauntSwaps.emplace_back(NPC_LAVA_REAVER, uint32(SPELL_MOLTEN_STRIKE), uint8(kStrikeSwapStacks));
        }

        void OnPackPulled(Unit* /*who*/) override
        {
            _landed = false;
            _reaves = 0;
            if (McTrashPackAI* pack = Pack())
                pack->StripAtEnd(SPELL_MOLTEN_STRIKE);
            events.ScheduleEvent(EVENT_REAVE, Milliseconds(Stagger(kReaveFirstMs, kReaveEveryMs, Index())));
        }

        void UpdateKind(uint32 diff) override
        {
            events.Update(diff);
            if (_landed)
            {
                _landed = false;
                Strike();
            }
            if (Casting())
                return;
            if (events.ExecuteEvent() == EVENT_REAVE)
            {
                events.ScheduleEvent(EVENT_REAVE, Milliseconds(kReaveEveryMs));
                Reave();
                return;
            }
            DoMeleeAttackIfReady();
        }

        // A half circle in front of it. Its own tank is spared the cut and pays with the stack that follows.
        void Reave()
        {
            float const pct = ReavePct(Heroic());
            DungeonKit::CastBar(me, SPELL_REAVE_BAR);
            MechanicRef ref = Mechanic::Cone(ShapeOwner(), me, kReaveArcDeg, kReaveYd, Milliseconds(kReaveWarnMs),
                BossMechanics::TankExempt::Yes);
            ref.Damage(pct).TankDamage(pct).Spell(SPELL_REAVE_HIT).Color(BossMechanics::Color::Orange)
                .HoldTankFacing(me).Tag(TAG_REAVE);
            ref.OnResolve([this](BossMechanics::ResolveResult const&) { _landed = true; });
            _reave = ref.Handle();
            Log("reave", Acore::StringFormat("pct={:.0f}", pct));
        }

        // The tick after the cut: one more stack on whoever has it now.
        void Strike()
        {
            _reave = {};
            Unit* const victim = me->GetVictim();
            if (!victim || !victim->IsPlayer() || !me->IsAlive())
                return;
            me->CastSpell(victim, SPELL_MOLTEN_STRIKE, true);
            ++_reaves;
            Aura const* aura = victim->GetAura(SPELL_MOLTEN_STRIKE);
            Log("strike", Acore::StringFormat("on={} stacks={} reaves={}", victim->GetName(),
                aura ? uint32(aura->GetStackAmount()) : 0u, _reaves));
        }

        void OnKindDied(Unit* /*killer*/) override { Drop(_reave); }

        void OnPackEnded(bool /*killed*/) override
        {
            _reave = {};
            _landed = false;
        }

    private:
        MechanicHandle _reave;
        uint32 _reaves = 0;
        bool _landed = false;
    };
}

void AddSC_mcore_trash_kits_b()
{
    RegisterDungeonReworkCreatureAI(npc_mcore_lava_surger, kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_mcore_molten_destroyer, kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_mcore_firewalker, kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_mcore_flameguard, kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_mcore_lava_elemental, kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_mcore_lava_reaver, kInstanceScriptName);
}
