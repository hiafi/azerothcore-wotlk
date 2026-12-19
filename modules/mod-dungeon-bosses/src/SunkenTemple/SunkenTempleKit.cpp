/*
 * mod-dungeon-bosses, Sunken Temple: SunkenTempleKit.h's engine half (KT-ST, P10 DefenderPowers). Mirrored stock code
 * (AGENTS.md credit rule): none. The shapes follow this repository's own kit: RegistryHit (DungeonKitFields.h) for the
 * unavoidable hits, BarLatch for the bars, AddStacks for the bleed, Mol'dar's Door (Dire Maul) for the front judge.
 */

#include "SunkenTempleKit.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitFields.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <algorithm>
#include <cmath>
#include <vector>

using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace SunkenTempleKit
{
    namespace
    {
        uint32 constexpr kFightLongMs = 3600000;    // a held power's shapes: the fight long (Stop cancels them)
        float constexpr kForkPickYd = 100.f;        // Forked Lightning's first target: a present player within this
        uint32 constexpr kTagBase = 0x53440000;     // "SD": the driver's bar tags, + PowerIndex

        // Present (rule 146's rule outside the dream: in the world on the owner's map, alive, no GM).
        bool Counts(Creature const* owner, Player const* p)
        {
            return p && p->IsInWorld() && p->IsAlive() && !p->IsGameMaster() && p->GetMap() == owner->GetMap();
        }

        std::vector<Player*> PresentWithin(Creature const* owner, float yd)
        {
            std::vector<Player*> out;
            if (!owner || !owner->IsInWorld())
                return out;
            for (auto const& ref : owner->GetMap()->GetPlayers())
                if (Player* p = ref.GetSource(); Counts(owner, p) && owner->GetDistance(p) <= yd)
                    out.push_back(p);
            return out;
        }

        bool Known(uint32 spellId)
        {
            return spellId && sSpellMgr->GetSpellInfo(spellId);
        }

        // Removes `spellId` cast by `owner` from every player on its map. Returns how many lost it.
        uint32 StripFromMap(Creature* owner, uint32 spellId)
        {
            if (!owner || !owner->IsInWorld() || !spellId)
                return 0;
            uint32 n = 0;
            for (auto const& ref : owner->GetMap()->GetPlayers())
                if (Player* p = ref.GetSource(); p && p->HasAura(spellId, owner->GetGUID()))
                {
                    p->RemoveAurasDueToSpell(spellId, owner->GetGUID());
                    ++n;
                }
            return n;
        }

        bool IsBarPower(DefenderPower p)
        {
            return p == DefenderPower::Frailty || p == DefenderPower::Volley;
        }

        Cadence CadenceOf(DefenderKit const& kit, DefenderPower p)
        {
            switch (p)
            {
                case DefenderPower::RendingStrikes:
                    return kit.rending.cadence;
                case DefenderPower::Frailty:
                    return kit.frailty.cadence;
                case DefenderPower::ForkedLightning:
                    return kit.fork.cadence;
                case DefenderPower::Volley:
                    return kit.volley.cadence;
                case DefenderPower::HealingWard:
                    return kit.ward.cadence;
                default:
                    return {};
            }
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Gasher: Rending Strikes
    // ----------------------------------------------------------------------------------------------------------------
    uint32 RendingStrike(Creature* owner, RendingValues const& values, Unit* victim)
    {
        if (!owner || !owner->IsAlive())
            return 0;
        if (!victim)
            victim = owner->GetVictim();
        if (!victim || !victim->IsAlive() || !values.bleedSpell)
            return 0;
        if (Known(values.strikeSpell))
            owner->CastSpell(victim, values.strikeSpell, true);
        uint32 const cap = values.maxStacks ? values.maxStacks : 255u;
        return DungeonKit::AddStacks(victim, values.bleedSpell, 1, owner, cap);
    }

    uint32 ClearRending(Creature* owner, RendingValues const& values)
    {
        return StripFromMap(owner, values.bleedSpell);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Zul'Lor: Frailty
    // ----------------------------------------------------------------------------------------------------------------
    uint32 Frailty(Creature* owner, FrailtyValues const& values)
    {
        if (!owner || !owner->IsAlive() || !Known(values.debuffSpell))
            return 0;
        uint32 n = 0;
        for (Player* p : PresentWithin(owner, values.radiusYd))
            if (owner->AddAura(values.debuffSpell, p))
                ++n;
        return n;
    }

    DungeonKit::BarSpec FrailtyBar(FrailtyValues const& values, uint32 tag)
    {
        return DungeonKit::BarSpec{ .spell = values.castSpell, .tag = tag, .name = "frailty", .kickable = false };
    }

    uint32 ClearFrailty(Creature* owner, FrailtyValues const& values)
    {
        return StripFromMap(owner, values.debuffSpell);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Zolo: Forked Lightning
    // ----------------------------------------------------------------------------------------------------------------
    GuidSet ForkedLightning(Creature* owner, ForkValues const& values, Player* first)
    {
        GuidSet hit;
        if (!owner || !owner->IsAlive())
            return hit;
        std::vector<Player*> const players = PresentWithin(owner, kForkPickYd);
        if (players.empty())
            return hit;
        std::size_t firstIndex = players.size();
        for (std::size_t i = 0; first && i < players.size(); ++i)
            if (players[i] == first)
                firstIndex = i;
        if (firstIndex == players.size())
            firstIndex = urand(0, uint32(players.size() - 1));
        std::vector<ForkPoint> points;
        points.reserve(players.size());
        for (Player* p : players)
            points.push_back({ { p->GetPositionX(), p->GetPositionY() }, p->GetPositionZ() });
        for (std::size_t i : ForkChain(points, firstIndex, values.forkYd, values.zBandYd))
            hit.insert(players[i]->GetGUID());
        if (Known(values.spell))
            owner->CastSpell(players[firstIndex], values.spell, true);
        DungeonKit::RegistryHitSpec spec;
        spec.pct = values.pct;
        spec.school = values.school;
        spec.spellId = values.resolveSpell;
        spec.weakened = false;          // unavoidable: the Spread keeps it to one player
        spec.tag = values.tag;
        DungeonKit::RegistryHit(owner, hit, spec);
        return hit;
    }

    MechanicHandle RaiseForkSpread(Creature* owner, ForkValues const& values, BossMechanics::SpotBounds const* bounds)
    {
        if (!owner || !owner->IsInWorld())
            return {};
        MechanicRef ref = Mechanic::Spread(owner, values.forkYd, Milliseconds(0));
        ref.Persistent(Milliseconds(kFightLongMs), Milliseconds(1000)).NoTelegraph().Tag(values.tag);
        if (bounds)
            ref.Within(*bounds);        // rule 12: the bots' spread spots stay on the floor
        return ref.Handle();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Loro: Shield Wall
    // ----------------------------------------------------------------------------------------------------------------
    void ShieldWallDamage(Creature* owner, Unit* attacker, uint32& damage, ShieldWallValues const& values)
    {
        if (!owner || !attacker || attacker == owner || !damage)
            return;
        float const arc = values.arcDeg * DungeonKit::kPi / 180.f;
        damage = ShieldWallScaled(damage, owner->isInFront(attacker, arc), values.reducePct);
    }

    MechanicHandle RaiseShieldWall(Creature* owner, ShieldWallValues const& values,
        BossMechanics::SpotBounds const* bounds)
    {
        if (!owner || !owner->IsInWorld())
            return {};
        if (Known(values.lookAura))
            owner->CastSpell(owner, values.lookAura, true);
        // The bots' rule: everyone but the tank out of his front (no damage, no marker: Mol'dar's Door).
        MechanicRef ref = Mechanic::Cone(owner, owner, values.arcDeg, values.judgeRadiusYd, Milliseconds(0),
            BossMechanics::TankExempt::Yes);
        ref.FollowFacing().Persistent(Milliseconds(kFightLongMs), Milliseconds(values.judgeTickMs)).NoTelegraph()
            .Tag(values.tag);
        if (bounds)
            ref.Within(*bounds);        // rule 12: the step out of his front stays on the floor
        return ref.Handle();
    }

    void LowerShieldWall(Creature* owner, MechanicHandle& judge, ShieldWallValues const& values)
    {
        if (owner && judge)
            Mechanic::Cancel(owner, judge);
        judge = {};
        if (owner && values.lookAura)
            owner->RemoveAurasDueToSpell(values.lookAura);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Hukku: Shadow Bolt Volley
    // ----------------------------------------------------------------------------------------------------------------
    MechanicHandle Volley(Creature* owner, VolleyValues const& values)
    {
        if (!owner || !owner->IsAlive())
            return {};
        GuidSet targets;
        for (Player* p : PresentWithin(owner, values.rangeYd))
            targets.insert(p->GetGUID());
        if (targets.empty())
            return {};
        DungeonKit::RegistryHitSpec spec;
        spec.pct = values.pct;
        spec.tankPct = values.pct;      // the tank the same % of the tank row
        spec.school = values.school;
        spec.spellId = values.resolveSpell;
        spec.weakened = false;          // the kick is the answer
        spec.tag = values.tag;
        return DungeonKit::RegistryHit(owner, targets, spec);
    }

    DungeonKit::BarSpec VolleyBar(VolleyValues const& values, uint32 tag)
    {
        return DungeonKit::BarSpec{ .spell = values.castSpell, .tag = tag, .name = "volley", .kickable = true };
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Mijan: Healing Ward
    // ----------------------------------------------------------------------------------------------------------------
    Creature* HealingWard(Creature* owner, WardValues const& values)
    {
        if (!owner || !owner->IsAlive() || !values.wardEntry)
            return nullptr;
        Position const at = owner->GetNearPosition(values.spawnYd, float(rand_norm()) * DungeonKit::kTwoPi);
        TempSummon* ward = values.lifeMs
            ? owner->SummonCreature(values.wardEntry, at, TEMPSUMMON_TIMED_DESPAWN, values.lifeMs)
            : owner->SummonCreature(values.wardEntry, at, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 5000);
        if (!ward)
            return nullptr;
        ward->SetReactState(REACT_PASSIVE);
        ward->SetControlled(true, UNIT_STATE_ROOT);
        if (values.wardHealth)
        {
            ward->SetMaxHealth(values.wardHealth);
            ward->SetHealth(values.wardHealth);
        }
        ward->SetInCombatWithZone();
        return ward;
    }

    uint32 WardHeal(Creature* owner, Creature* ward, WardValues const& values)
    {
        if (!owner || !owner->IsAlive() || !ward || !ward->IsAlive())
            return 0;
        uint32 const amount = WardHealAmount(owner->GetMaxHealth(), values.healPct);
        if (!amount)
            return 0;
        if (Known(values.healSpell))
        {
            int32 const bp = int32(amount);
            ward->CastCustomSpell(owner, values.healSpell, &bp, nullptr, nullptr, true);
        }
        else
            owner->ModifyHealth(int32(amount));
        return amount;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The bots' entries
    // ----------------------------------------------------------------------------------------------------------------
    void DescribePower(BossMechanics::Descriptor& d, DefenderPower power, DefenderKit const& kit, uint32 casterEntry)
    {
        switch (power)
        {
            case DefenderPower::Frailty:
                if (kit.frailty.debuffSpell)
                    d.dispels.push_back(BossMechanics::DispelEntry(kit.frailty.debuffSpell,
                        kit.frailty.dispelPriority));
                break;
            case DefenderPower::Volley:
                if (kit.volley.castSpell)
                    d.interrupts.push_back(BossMechanics::InterruptEntry(casterEntry, kit.volley.castSpell,
                        kit.volley.kickPriority, Milliseconds(kit.volley.cadence.everyMs)));
                break;
            case DefenderPower::HealingWard:
                if (kit.ward.wardEntry)
                    d.targets.push_back(BossMechanics::TargetEntry(kit.ward.wardEntry, kit.ward.targetPriority,
                        BossMechanics::Who::Dps));
                break;
            default:
                break;      // Rending (tank healing), Fork and Shield Wall (registry shapes)
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // DefenderPowers
    // ----------------------------------------------------------------------------------------------------------------
    void DefenderPowers::Log(char const* what, std::string const& detail) const
    {
        DungeonKit::LogMechanic(_dungeon.c_str(), _who.c_str(), what, detail);
    }

    void DefenderPowers::Arm(Creature* owner, DefenderKit const& kit, uint8 powers, char const* who,
        char const* dungeon)
    {
        if (_armed)
            Stop(owner, "re-arm");
        _kit = kit;
        _who = who ? who : "defender";
        _dungeon = dungeon ? dungeon : SunkenTempleRework::kLogDungeon;
        _clocks = {};
        _wards.clear();
        _counters = {};
        _scale = nullptr;
        _mirror.Clear();
        _judge = {};
        _spread = {};
        _nowMs = 0;
        _pollMs = 0;
        _held = 0;
        _bars = DungeonKit::BarLatch(_dungeon.c_str(), _who.c_str());     // its log names this owner
        _armed = true;
        Log("powers-armed", Acore::StringFormat("mask={}", uint32(powers)));
        for (std::size_t i = 0; i < kDefenderPowerCount; ++i)
            if (powers & (1u << i))
                Take(owner, static_cast<DefenderPower>(i));
    }

    bool DefenderPowers::Take(Creature* owner, DefenderPower power, std::optional<uint32> firstMs)
    {
        if (!_armed || PowerIndex(power) >= kDefenderPowerCount || Holds(power))
            return false;
        _held |= PowerBit(power);
        Cadence c = CadenceOf(_kit, power);
        if (firstMs)
            c.firstMs = *firstMs;
        if (power != DefenderPower::ShieldWall)
            _clocks[PowerIndex(power)].Arm(_nowMs, c);
        BossMechanics::SpotBounds const* bounds = _bounds ? &*_bounds : nullptr;
        if (power == DefenderPower::ShieldWall)
            _judge = RaiseShieldWall(owner, _kit.wall, bounds);
        if (power == DefenderPower::ForkedLightning && _kit.fork.botSpread)
            _spread = RaiseForkSpread(owner, _kit.fork, bounds);
        if (owner)
        {
            uint32 const entry = owner->GetEntry();
            DefenderKit const& kit = _kit;
            auto const describe = [&kit, power, entry](BossMechanics::Descriptor& d)
            {
                DescribePower(d, power, kit, entry);
            };
            Mechanic::EditDescriptor(owner, describe);
            // The descriptor owner the bots read there, alive only (RF-1A MJ-1): a dead mirror's encounter is ended,
            // and an edit would make a new one on the corpse.
            Creature* mirror = _mirror ? ObjectAccessor::GetCreature(*owner, _mirror) : nullptr;
            if (mirror && mirror->IsAlive())
                Mechanic::EditDescriptor(mirror, describe);
            else
                _mirror.Clear();
        }
        Log("power-taken", Acore::StringFormat("power={} first={}ms every={}ms held={}", PowerName(power), c.firstMs,
            c.everyMs, uint32(_held)));
        return true;
    }

    void DefenderPowers::Update(Creature* owner, uint32 diff)
    {
        if (!_armed || !owner || !owner->IsAlive())
            return;
        _nowMs += diff;
        if (auto r = _bars.Check(owner))
            OnBarEnded(owner, *r);
        TickWards(owner, diff);
        _pollMs += diff;
        if (_pollMs < kPollMs)
            return;
        _pollMs = 0;
        for (std::size_t i = 0; i < kDefenderPowerCount; ++i)
            if ((_held & (1u << i)) && _clocks[i].Due(_nowMs))
                Fire(owner, static_cast<DefenderPower>(i));
    }

    void DefenderPowers::Fire(Creature* owner, DefenderPower power)
    {
        PowerClock& clock = _clocks[PowerIndex(power)];
        uint32 const i = PowerIndex(power);
        if (IsBarPower(power))
        {
            if (_bars.Busy(owner))
            {
                clock.Delay(_nowMs, kRetryMs);
                return;
            }
            DungeonKit::BarSpec const spec = power == DefenderPower::Frailty ? FrailtyBar(_kit.frailty, kTagBase + i)
                : VolleyBar(_kit.volley, kTagBase + i);
            DungeonKit::BarStart const s = _bars.Start(owner, nullptr, spec);
            if (s == DungeonKit::BarStart::Started)
                clock.Fired(_nowMs);
            else
                clock.Delay(_nowMs, DungeonKit::BarLatch::RetryMs(spec));
            return;
        }
        switch (power)
        {
            case DefenderPower::RendingStrikes:
            {
                uint32 const stacks = RendingStrike(owner, _kit.rending);
                if (!stacks)
                {
                    clock.Delay(_nowMs, kRetryMs);
                    return;
                }
                _counters.maxBleed = std::max(_counters.maxBleed, stacks);
                break;
            }
            case DefenderPower::ForkedLightning:
            {
                ForkValues fork = _kit.fork;
                if (_scale)
                    fork.pct = _scale(fork.pct);
                GuidSet const hit = ForkedLightning(owner, fork);
                if (hit.empty())
                {
                    clock.Delay(_nowMs, kRetryMs);
                    return;
                }
                _counters.forkHits += uint32(hit.size());
                Log("forked-lightning", Acore::StringFormat("hit={}", hit.size()));
                break;
            }
            case DefenderPower::HealingWard:
            {
                Creature* ward = HealingWard(owner, _kit.ward);
                if (!ward)
                {
                    clock.Delay(_nowMs, kRetryMs);
                    return;
                }
                _wards[ward->GetGUID()] = 0;
                ++_counters.wardsUp;
                Log("healing-ward", Acore::StringFormat("wards={}", _wards.size()));
                break;
            }
            default:
                return;
        }
        ++_counters.fired[i];
        clock.Fired(_nowMs);
    }

    void DefenderPowers::OnSpellCast(Creature* owner, SpellInfo const* spell)
    {
        if (!_armed)
            return;
        if (auto r = _bars.OnSpellCast(owner, spell))
            OnBarEnded(owner, *r);
    }

    void DefenderPowers::OnSpellFailed(Creature* owner, SpellInfo const* spell)
    {
        if (!_armed)
            return;
        if (auto r = _bars.OnSpellFailed(owner, spell))
            OnBarEnded(owner, *r);
    }

    void DefenderPowers::OnBarEnded(Creature* owner, DungeonKit::BarResult const& r)
    {
        if (r.tag < kTagBase || r.tag >= kTagBase + kDefenderPowerCount)
            return;
        DefenderPower const power = static_cast<DefenderPower>(r.tag - kTagBase);
        if (r.Landed())
        {
            if (power == DefenderPower::Frailty)
                Log("frailty", Acore::StringFormat("hit={}", Frailty(owner, _kit.frailty)));
            else
            {
                VolleyValues volley = _kit.volley;
                if (_scale)
                    volley.pct = _scale(volley.pct);
                Log("volley", Acore::StringFormat("ok={} pct={:.1f}", Volley(owner, volley) ? 1 : 0, volley.pct));
            }
            ++_counters.fired[PowerIndex(power)];
            return;
        }
        if (r.CountsAsKick())
            ++_counters.kicks;
        if (r.retryMs)
            _clocks[PowerIndex(power)].Delay(_nowMs, r.retryMs);
    }

    void DefenderPowers::TickWards(Creature* owner, uint32 diff)
    {
        if (_wards.empty())
            return;
        uint32 const tickMs = std::max<uint32>(250, _kit.ward.tickMs);
        for (auto it = _wards.begin(); it != _wards.end();)
        {
            Creature* ward = ObjectAccessor::GetCreature(*owner, it->first);
            if (!ward || !ward->IsAlive())
            {
                it = _wards.erase(it);      // killed, or its life ran out
                continue;
            }
            it->second += diff;
            while (it->second >= tickMs)
            {
                it->second -= tickMs;
                _counters.wardHeal += WardHeal(owner, ward, _kit.ward);
            }
            ++it;
        }
    }

    void DefenderPowers::DamageTaken(Creature* owner, Unit* attacker, uint32& damage) const
    {
        if (_armed && Holds(DefenderPower::ShieldWall))
            ShieldWallDamage(owner, attacker, damage, _kit.wall);
    }

    uint32 DefenderPowers::ClearBleed(Creature* owner)
    {
        if (!_armed || !Holds(DefenderPower::RendingStrikes))
            return 0;
        uint32 const n = ClearRending(owner, _kit.rending);
        Log("bleed-cleared", Acore::StringFormat("units={}", n));
        return n;
    }

    void DefenderPowers::MirrorDescriptorTo(Creature* owner, Creature* mirror)
    {
        _mirror.Clear();
        if (!_armed || !owner || !mirror || mirror == owner || !mirror->IsAlive())
            return;
        _mirror = mirror->GetGUID();
        uint32 const entry = owner->GetEntry();
        DefenderKit const& kit = _kit;
        uint8 const held = _held;
        Mechanic::EditDescriptor(mirror, [&kit, held, entry](BossMechanics::Descriptor& d)
        {
            for (std::size_t i = 0; i < kDefenderPowerCount; ++i)
                if (held & (1u << i))
                    DescribePower(d, static_cast<DefenderPower>(i), kit, entry);
        });
        Log("powers-mirror", Acore::StringFormat("mirror={} held={}", mirror->GetEntry(), uint32(held)));
    }

    void DefenderPowers::DescribePowers(BossMechanics::Descriptor& d, uint32 casterEntry) const
    {
        for (std::size_t i = 0; i < kDefenderPowerCount; ++i)
            if (_held & (1u << i))
                DescribePower(d, static_cast<DefenderPower>(i), _kit, casterEntry);
    }

    std::string DefenderPowers::Summary() const
    {
        std::string powers;
        for (std::size_t i = 0; i < kDefenderPowerCount; ++i)
            if (_held & (1u << i))
                powers += (powers.empty() ? "" : ",") + std::string(kDefenderPowerNames[i]);
        auto const& f = _counters.fired;
        return Acore::StringFormat("powers={} fired={}/{}/{}/{}/{}/{} kicks={} wards={} wardHeal={} forkHits={} "
            "maxBleed={}", powers.empty() ? "none" : powers, f[0], f[1], f[2], f[3], f[4], f[5], _counters.kicks,
            _counters.wardsUp, _counters.wardHeal, _counters.forkHits, _counters.maxBleed);
    }

    void DefenderPowers::Stop(Creature* owner, char const* why)
    {
        if (!_armed)
            return;
        if (owner && owner->IsInWorld())
        {
            if (owner->IsAlive())
                _bars.Cancel(owner);
            if (_spread)
                Mechanic::Cancel(owner, _spread);
            LowerShieldWall(owner, _judge, _kit.wall);
            for (auto const& [guid, ms] : _wards)
                if (Creature* ward = ObjectAccessor::GetCreature(*owner, guid))
                    ward->DespawnOrUnsummon();
            ClearRending(owner, _kit.rending);
            ClearFrailty(owner, _kit.frailty);
        }
        Log("powers-summary", Acore::StringFormat("why={} {}", why ? why : "-", Summary()));
        _bars.Reset();
        _wards.clear();
        _spread = {};
        _judge = {};
        _scale = nullptr;
        _mirror.Clear();
        _held = 0;
        _armed = false;
    }
}
