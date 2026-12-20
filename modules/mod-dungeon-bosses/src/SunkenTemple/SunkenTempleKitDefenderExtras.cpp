/*
 * mod-dungeon-bosses, Sunken Temple: SunkenTempleKitDefenderExtras.h's engine half (F-1a; the code is D8's kept stock
 * kits from defenders_sunken_temple.cpp, moved here unchanged in behavior so D8's statue AI and D7H's pit AI share
 * it). Mirrored stock code (AGENTS.md credit rule): none (the stock SmartAI cadences re-expressed by D8).
 */

#include "SunkenTempleKitDefenderExtras.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitMath.h"
#include "ObjectAccessor.h"
#include "Random.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "SunkenTempleRework.h"
#include "TemporarySummon.h"
#include <utility>

using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
namespace D = Defenders;

namespace SunkenTempleKit
{
    namespace
    {
        Milliseconds Ms(uint64 ms)
        {
            return Milliseconds(ms);
        }

        // D8's bars (the DefenderPowers driver owns Frailty's and the Volley's). Kickable: the kick is the reward.
        constexpr DungeonKit::BarSpec kBoltBar{ .spell = D::SPELL_BOLT_BAR, .tag = D::TAG_BAR_BOLT,
            .name = "shadow-bolt", .kickable = true };
        constexpr DungeonKit::BarSpec kWaveBar{ .spell = D::SPELL_WAVE_BAR, .tag = D::TAG_BAR_WAVE,
            .name = "healing-wave", .kickable = true };

        Creature* SummonAdd(Creature* owner, uint32 entry, Position const& at, TempSummonType type, uint32 lifeMs,
            uint32 health)
        {
            Creature* add = owner->SummonCreature(entry, at, type, lifeMs);
            if (!add)
                return nullptr;
            if (health)
            {
                add->SetMaxHealth(health);
                add->SetHealth(health);
            }
            return add;
        }

        // Rule 19: an add picks the tank first.
        void SendAtTank(Creature* owner, Creature* add)
        {
            Unit* tank = owner->GetVictim();
            if (add && tank && add->IsAIEnabled)
                add->AI()->AttackStart(tank);
        }
    }

    void DefenderExtras::Log(char const* what, std::string const& detail) const
    {
        if (_hooks.log)
            _hooks.log(what, detail);
    }

    void DefenderExtras::Arm(Creature* owner, uint8 extras, bool heroic, BossMechanics::SpotBounds bounds,
        DefenderExtrasHooks hooks)
    {
        if (_armed)
            Stop(owner);
        _hooks = std::move(hooks);
        _bars = DungeonKit::BarLatch(SunkenTempleRework::kLogDungeon, _hooks.barKey.c_str());
        _bounds = std::move(bounds);
        _extras = extras;
        _heroic = heroic;
        _c = {};
        _fightMs = 0;
        _cleaveAt = D::Tune::kCleaveFirstMs;
        _totemAt = D::Tune::kTotemFirstMs;
        _slamAt = D::Tune::kSlamEveryMs;
        _guardiansAt = D::Tune::kGuardiansAtMs;
        _boltAt = D::Tune::kBoltFirstMs;
        _waveAt = 0;
        _renewAt = D::Tune::kRenewFirstMs;
        _ceilingLogged = false;
        _armed = true;
    }

    void DefenderExtras::Describe(BossMechanics::Descriptor& d, uint32 casterEntry, uint8 extras)
    {
        if (extras & D::EXTRA_BOLT)
            d.interrupts.push_back(BossMechanics::InterruptEntry(casterEntry, D::SPELL_BOLT_BAR, D::Tune::kKickBolt,
                Ms(D::Tune::kBoltEveryMs)));
        if (extras & D::EXTRA_WAVE)
            d.interrupts.push_back(BossMechanics::InterruptEntry(casterEntry, D::SPELL_WAVE_BAR, D::Tune::kKickWave,
                Ms(D::Tune::kWaveEveryMs)));
        if (extras & D::EXTRA_TOTEM)
        {
            d.targets.push_back(BossMechanics::TargetEntry(D::NPC_SKELETON_TOTEM, D::Tune::kTargetTotem,
                BossMechanics::Who::Dps));
            d.targets.push_back(BossMechanics::TargetEntry(D::NPC_SKELETON, D::Tune::kTargetSkeleton,
                BossMechanics::Who::Dps));
        }
        if (extras & D::EXTRA_GUARDIANS)
            for (uint32 guardian : D::kGuardianEntries)
                d.targets.push_back(BossMechanics::TargetEntry(guardian, D::Tune::kTargetGuardian,
                    BossMechanics::Who::Dps));
    }

    void DefenderExtras::Describe(Creature* owner) const
    {
        if (!owner || !_extras)
            return;
        uint32 const entry = owner->GetEntry();
        uint8 const extras = _extras;
        Mechanic::EditDescriptor(owner, [entry, extras](BossMechanics::Descriptor& d)
        {
            Describe(d, entry, extras);
        });
    }

    void DefenderExtras::CheckBars(Creature* owner)
    {
        if (!_armed || !owner)
            return;
        if (auto r = _bars.Check(owner))
            OnBarEnded(owner, *r);
    }

    void DefenderExtras::Update(Creature* owner, uint32 diff)
    {
        if (!_armed || !owner || !owner->IsAlive())
            return;
        _fightMs += diff;
        CheckBars(owner);
        UpdateTotems(owner, diff);
    }

    void DefenderExtras::Act(Creature* owner)
    {
        if (!_armed || !owner || !owner->IsAlive())
            return;
        if ((_extras & D::EXTRA_GUARDIANS) && _guardiansAt && _fightMs >= _guardiansAt)
        {
            _guardiansAt = 0;       // once a pull
            SummonGuardians(owner);
            return;
        }
        if ((_extras & D::EXTRA_CLEAVE) && _fightMs >= _cleaveAt)
        {
            Cleave(owner);
            return;
        }
        if ((_extras & D::EXTRA_TOTEM) && _fightMs >= _totemAt)
        {
            Totem(owner);
            return;
        }
        if ((_extras & D::EXTRA_SLAM) && _fightMs >= _slamAt && ShieldSlam(owner))
            return;
        if ((_extras & D::EXTRA_WAVE) && D::WaveDue(owner->GetHealthPct(), _fightMs, _waveAt))
        {
            StartWave(owner);
            return;
        }
        if ((_extras & D::EXTRA_RENEW) && _fightMs >= _renewAt)
        {
            Renew(owner);
            return;
        }
        if ((_extras & D::EXTRA_BOLT) && _fightMs >= _boltAt)
            StartBolt(owner);
    }

    void DefenderExtras::OnSpellCast(Creature* owner, SpellInfo const* spell)
    {
        if (!_armed)
            return;
        if (auto r = _bars.OnSpellCast(owner, spell))
            OnBarEnded(owner, *r);
    }

    void DefenderExtras::OnSpellFailed(Creature* owner, SpellInfo const* spell)
    {
        if (!_armed)
            return;
        if (auto r = _bars.OnSpellFailed(owner, spell))
            OnBarEnded(owner, *r);
    }

    void DefenderExtras::OnAddDied(Creature* summon)
    {
        if (!summon)
            return;
        ++_c.addsKilled;
        _totems.erase(summon->GetGUID());
        _skeletons.erase(summon->GetGUID());
        Log("add-died", Acore::StringFormat("entry={} killed={}", summon->GetEntry(), _c.addsKilled));
    }

    void DefenderExtras::Stop(Creature* owner)
    {
        if (owner && owner->IsInWorld())
        {
            for (MechanicHandle const& h : _handles)
                Mechanic::Cancel(owner, h);
            if (owner->IsAlive())
                _bars.Cancel(owner);
        }
        _handles.clear();
        _bars.Reset();
        _totems.clear();
        _skeletons.clear();
        _ceilingLogged = false;
        _armed = false;
    }

    // Zul'Lor: a cone on his tank (the tank row on the tank; a non-tank in front takes the Weakened hit).
    void DefenderExtras::Cleave(Creature* owner)
    {
        _cleaveAt = _fightMs + D::Tune::kCleaveEveryMs;
        float const pct = D::Tune::kCleavePct(_heroic);
        float const tankPct = D::Tune::kCleaveTankPct(_heroic);
        MechanicRef cone = Mechanic::Cone(owner, owner, D::Tune::kCleaveArcDeg, D::Tune::kCleaveLengthYd,
            Ms(D::Tune::kCleaveWarnMs), BossMechanics::TankExempt::Yes);
        if (!cone.IsValid())
        {
            _cleaveAt = _fightMs + D::Tune::kRetryMs;
            return;
        }
        cone.Damage(pct).TankDamage(tankPct).School(SPELL_SCHOOL_NORMAL).Spell(D::SPELL_CLEAVE).Weakened()
            .Within(_bounds).Tag(D::TAG_CLEAVE);
        _handles.push_back(cone.Handle());
        ++_c.cleaves;
        Log("cleave", Acore::StringFormat("n={} pct={:.0f} tank={:.0f} tag={}", _c.cleaves, pct, tankPct,
            uint32(D::TAG_CLEAVE)));
    }

    // Zolo: a totem beside him (passive, rooted) that raises a skeleton every 5 s for 60 s.
    void DefenderExtras::Totem(Creature* owner)
    {
        _totemAt = _fightMs + D::Tune::kTotemEveryMs;
        Position const at = owner->GetNearPosition(D::Tune::kTotemSpawnYd, float(rand_norm()) * DungeonKit::kTwoPi);
        Creature* totem = SummonAdd(owner, D::NPC_SKELETON_TOTEM, at, TEMPSUMMON_TIMED_OR_DEAD_DESPAWN,
            D::Tune::kTotemLifeMs, D::Tune::kTotemHealth(_heroic));
        if (!totem)
        {
            _totemAt = _fightMs + D::Tune::kRetryMs;
            return;
        }
        totem->SetReactState(REACT_PASSIVE);
        totem->SetControlled(true, UNIT_STATE_ROOT);
        _totems[totem->GetGUID()] = 0;
        ++_c.totems;
        Log("skeleton-totem", Acore::StringFormat("n={} tag={}", _c.totems, uint32(D::TAG_TOTEM)));
    }

    uint32 DefenderExtras::SkeletonsAlive(Creature* owner)
    {
        uint32 n = 0;
        for (auto it = _skeletons.begin(); it != _skeletons.end();)
        {
            Creature* c = ObjectAccessor::GetCreature(*owner, *it);
            if (!c || !c->IsAlive())
            {
                it = _skeletons.erase(it);
                continue;
            }
            ++n;
            ++it;
        }
        return n;
    }

    void DefenderExtras::UpdateTotems(Creature* owner, uint32 diff)
    {
        for (auto it = _totems.begin(); it != _totems.end();)
        {
            Creature* totem = ObjectAccessor::GetCreature(*owner, it->first);
            if (!totem || !totem->IsAlive())
            {
                it = _totems.erase(it);
                continue;
            }
            it->second += diff;
            if (it->second >= D::Tune::kRaiseEveryMs)
            {
                uint32 const alive = SkeletonsAlive(owner);
                if (D::MayRaise(it->second, alive))
                    RaiseSkeleton(owner, totem);
                else
                {
                    ++_c.skeletonCeiling;
                    if (!_ceilingLogged)
                        Log("skeleton-ceiling", Acore::StringFormat("alive={} ceiling={}", alive,
                            D::Tune::kSkeletonCeiling));
                    _ceilingLogged = true;
                }
                it->second = 0;
            }
            ++it;
        }
    }

    void DefenderExtras::RaiseSkeleton(Creature* owner, Creature* totem)
    {
        Position const at = totem->GetNearPosition(2.f, float(rand_norm()) * DungeonKit::kTwoPi);
        Creature* skeleton = SummonAdd(owner, D::NPC_SKELETON, at, TEMPSUMMON_TIMED_OR_DEAD_DESPAWN,
            D::Tune::kSkeletonLifeMs, D::Tune::kSkeletonHealth(_heroic));
        if (!skeleton)
            return;
        _skeletons.insert(skeleton->GetGUID());
        SendAtTank(owner, skeleton);
        ++_c.skeletons;
        _ceilingLogged = false;
        Log("skeleton", Acore::StringFormat("n={}", _c.skeletons));
    }

    // Loro: Shield Slam on his tank while the tank casts (the stock trigger), at most every 8 s.
    bool DefenderExtras::ShieldSlam(Creature* owner)
    {
        Unit* victim = owner->GetVictim();
        if (!victim || !victim->IsNonMeleeSpellCast(false))
            return false;
        _slamAt = _fightMs + D::Tune::kSlamEveryMs;
        owner->CastSpell(victim, D::SPELL_SHIELD_SLAM, true);
        ++_c.slams;
        Log("shield-slam", Acore::StringFormat("n={} target={} tag={}", _c.slams, victim->GetName(),
            uint32(D::TAG_LIVE)));
        return true;
    }

    // Hukku: the three Guardians at 3 s, once, sent at his tank (rule 19).
    void DefenderExtras::SummonGuardians(Creature* owner)
    {
        uint32 n = 0;
        for (std::size_t i = 0; i < D::kGuardianEntries.size(); ++i)
        {
            float const angle = DungeonKit::kTwoPi * float(i) / float(D::kGuardianEntries.size());
            Position const at = owner->GetNearPosition(D::Tune::kGuardianSpawnYd, angle);
            Creature* guardian = SummonAdd(owner, D::kGuardianEntries[i], at, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 5000,
                D::Tune::kGuardianHealth(_heroic));
            if (!guardian)
                continue;
            SendAtTank(owner, guardian);
            ++n;
        }
        _c.guardians += n;
        Log("guardians", Acore::StringFormat("n={} tag={}", n, uint32(D::TAG_GUARDIANS)));
    }

    // Hukku: Shadow Bolt at his tank, a kickable 3 s bar.
    void DefenderExtras::StartBolt(Creature* owner)
    {
        Unit* victim = owner->GetVictim();
        if (!victim)
        {
            _boltAt = _fightMs + D::Tune::kRetryMs;
            return;
        }
        if (_bars.Start(owner, victim, kBoltBar) == DungeonKit::BarStart::Started)
            _boltAt = _fightMs + D::Tune::kBoltEveryMs;
        else
            _boltAt = _fightMs + DungeonKit::BarLatch::RetryMs(kBoltBar);
    }

    // Mijan: Healing Wave below half health, a kickable 3 s bar on himself.
    void DefenderExtras::StartWave(Creature* owner)
    {
        if (_bars.Start(owner, nullptr, kWaveBar) == DungeonKit::BarStart::Started)
            _waveAt = _fightMs + D::Tune::kWaveEveryMs;
        else
            _waveAt = _fightMs + DungeonKit::BarLatch::RetryMs(kWaveBar);
    }

    // Mijan: Renew on the most hurt ally within 40 yd below 90% (himself, and the hook's allies: his guards).
    void DefenderExtras::Renew(Creature* owner)
    {
        _renewAt = _fightMs + D::Tune::kRenewEveryMs;
        std::vector<Creature*> allies{ owner };
        if (_hooks.renewAllies)
            for (Creature* a : _hooks.renewAllies())
                if (a && a != owner && a->IsAlive() && owner->IsWithinDistInMap(a, D::Tune::kRenewRangeYd))
                    allies.push_back(a);
        std::vector<float> pcts;
        pcts.reserve(allies.size());
        for (Creature* a : allies)
            pcts.push_back(a->GetHealthPct());
        std::optional<std::size_t> const pick = D::RenewPick(pcts, D::Tune::kRenewBelowPct);
        if (!pick)
        {
            _renewAt = _fightMs + D::Tune::kRetryMs * 4;   // nobody hurt yet: look again in 2 s
            return;
        }
        Creature* target = allies[*pick];
        int32 const tick = int32(D::PctOf(target->GetMaxHealth(), D::Tune::kRenewTickPct(_heroic)));
        owner->CastCustomSpell(D::SPELL_RENEW, SPELLVALUE_BASE_POINT0, tick, target, TRIGGERED_FULL_MASK);
        ++_c.renews;
        Log("renew", Acore::StringFormat("n={} target={} tick={} tag={}", _c.renews, target->GetName(), tick,
            uint32(D::TAG_LIVE)));
    }

    void DefenderExtras::OnBarEnded(Creature* owner, DungeonKit::BarResult const& r)
    {
        switch (r.tag)
        {
            case D::TAG_BAR_BOLT:
                if (r.Landed())
                {
                    Unit* target = ObjectAccessor::GetUnit(*owner, ObjectGuid(r.target));
                    if (target && target->IsAlive())
                    {
                        owner->CastSpell(target, D::SPELL_BOLT, true);
                        ++_c.bolts;
                    }
                }
                else if (r.CountsAsKick())
                {
                    ++_c.boltKicks;
                    Log("shadow-bolt-kicked", Acore::StringFormat("kicks={}", _c.boltKicks));
                }
                else if (r.retryMs)
                    _boltAt = _fightMs + r.retryMs;
                break;
            case D::TAG_BAR_WAVE:
                if (r.Landed())
                {
                    int32 const heal = int32(D::PctOf(owner->GetMaxHealth(), D::Tune::kWaveHealPct(_heroic)));
                    owner->CastCustomSpell(D::SPELL_WAVE, SPELLVALUE_BASE_POINT0, heal, owner, TRIGGERED_FULL_MASK);
                    ++_c.waves;
                    Log("healing-wave", Acore::StringFormat("n={} heal={} tag={}", _c.waves, heal,
                        uint32(D::TAG_LIVE)));
                }
                else if (r.CountsAsKick())
                {
                    ++_c.waveKicks;
                    Log("healing-wave-kicked", Acore::StringFormat("kicks={}", _c.waveKicks));
                }
                else if (r.retryMs)
                    _waveAt = _fightMs + r.retryMs;
                break;
            default:
                break;
        }
    }
}
