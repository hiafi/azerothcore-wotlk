/*
 * mod-dungeon-bosses, the shared dungeon kit: the control-kind counter's engine part (DungeonKitControlCount.h; Dire
 * Maul WP-KT-DM, F62).
 */

#include "DungeonKitControlCount.h"
#include "BossMechanics.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "MechanicControlRules.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include <string>

namespace DungeonKit
{
    // The kit's kinds are mod-boss-mechanics' kinds (BM-D2): one order, one bit layout, one set of worth values.
    static_assert(ControlKindBit(ControlKindId::Slow) == BossMechanics::ControlBit(BossMechanics::ControlKind::Slow));
    static_assert(ControlKindBit(ControlKindId::Root) == BossMechanics::ControlBit(BossMechanics::ControlKind::Root));
    static_assert(ControlKindBit(ControlKindId::Stun) == BossMechanics::ControlBit(BossMechanics::ControlKind::Stun));
    static_assert(ControlKindBit(ControlKindId::Knockback)
        == BossMechanics::ControlBit(BossMechanics::ControlKind::Knockback));
    static_assert(ControlKindBit(ControlKindId::Taunt)
        == BossMechanics::ControlBit(BossMechanics::ControlKind::Taunt));
    static_assert(kControlKindCount == BossMechanics::kControlKinds);
    static_assert(kControlKindAll == BossMechanics::kAllControlBits);
    static_assert(kWorthSpent == BossMechanics::kControlSpent && kWorthHalf == BossMechanics::kControlHalf
        && kWorthFull == BossMechanics::kControlFull);

    namespace
    {
        std::string KindsLabel(uint8 kinds)
        {
            std::string out;
            for (std::size_t k = 0; k < kControlKindCount; ++k)
            {
                if (!(kinds & (1u << k)))
                    continue;
                if (!out.empty())
                    out += '+';
                out += kControlKindNames[k];
            }
            return out.empty() ? std::string("none") : out;
        }

        // Spell::EffectKnockBack's own refusal of a creature (a vehicle that is not a beast and a passenger aside).
        bool CoreVoidsPush(Creature const* owner)
        {
            return owner->isWorldBoss() || owner->IsDungeonBoss() || owner->IsImmuneToKnockback()
                || owner->GetCreatureType() == CREATURE_TYPE_GIANT;
        }
    }

    void ControlCounter::Arm(Creature* owner, ControlCounterSpec spec)
    {
        _spec = std::move(spec);
        _count.SetRule(_spec.rule);
        _count.Reset();
        _armed = true;
        SyncWorth(owner);
        if (owner)
            LogMechanic(_spec.dungeon, _spec.boss, "control-armed", Acore::StringFormat("entry={} guid={} sync={}",
                _spec.entry, _spec.guid, KindsLabel(_spec.syncKinds)));
    }

    void ControlCounter::NewChase(Creature* owner)
    {
        _count.Reset();
        SyncWorth(owner);
        if (owner && _armed)
            LogMechanic(_spec.dungeon, _spec.boss, "control-reset");
    }

    void ControlCounter::SyncWorth(Creature* owner) const
    {
        if (!owner || !owner->IsInWorld() || (!_spec.entry && !_spec.guid) || !_spec.syncKinds)
            return;
        std::array<uint8, kControlKindCount> worth{};
        for (std::size_t k = 0; k < kControlKindCount; ++k)
            worth[k] = _count.WorthOf(static_cast<ControlKindId>(k));
        uint32 const entry = _spec.entry;
        uint64 const guid = _spec.guid;
        uint8 const kinds = _spec.syncKinds;
        Mechanic::EditDescriptor(owner, [entry, guid, kinds, worth](BossMechanics::Descriptor& d)
        {
            for (std::size_t k = 0; k < kControlKindCount; ++k)
                if (kinds & (1u << k))
                    BossMechanics::Desc::SetControlWorth(d, entry, guid, static_cast<BossMechanics::ControlKind>(k),
                        worth[k]);
        });
    }

    std::optional<ControlVerdict> ControlCounter::OnSpellHit(Creature* owner, Unit* caster, SpellInfo const* spell)
    {
        if (!_armed || !owner || !caster || !spell || caster == owner || !caster->IsControlledByPlayer())
            return std::nullopt;
        uint8 const kinds = BossMechanics::ControlKindsOf(spell);
        if (!kinds)
            return std::nullopt;

        Aura* aura = owner->GetAura(spell->Id, caster->GetGUID());
        uint32 const landedMs = aura && aura->GetDuration() > 0 ? uint32(aura->GetDuration()) : 0;
        ControlVerdict const v = _count.Use(kinds, landedMs);

        std::string what = "none";
        if (aura && v.hasAuraKind)
        {
            if (!v.auraMs)
            {
                owner->RemoveAurasDueToSpell(spell->Id, caster->GetGUID());
                what = "removed";
            }
            else if (v.auraMs < landedMs)
            {
                ShortenAura(owner, spell->Id, caster->GetGUID(), Milliseconds(v.auraMs));
                what = Acore::StringFormat("cut {}->{}ms", landedMs, v.auraMs);
            }
            else
                what = Acore::StringFormat("kept {}ms", landedMs);
        }
        if (v.kinds & ControlKindBit(ControlKindId::Knockback))
        {
            if (!CoreVoidsPush(owner))
            {
                if (v.knockbackPct < 100)
                    what += Acore::StringFormat(" push-by-core(not cut, {}%)", v.knockbackPct);
            }
            else if (_spec.scriptKnockback && v.knockbackPct)
            {
                PushByScript(owner, caster, spell, v.knockbackPct);
                what += Acore::StringFormat(" push {}%", v.knockbackPct);
            }
        }

        LogMechanic(_spec.dungeon, _spec.boss, "control", Acore::StringFormat("spell={} by={} kinds={} shrugged={} "
            "aura={} taunt={}ms fresh={}", spell->Id, caster->GetName(), KindsLabel(v.kinds), KindsLabel(v.shrugged),
            what, v.tauntMs, KindsLabel(_count.FreshBits())));
        SyncWorth(owner);
        if (_spec.onUse)
            _spec.onUse(caster, v);
        return v;
    }

    void ControlCounter::PushByScript(Creature* owner, Unit* caster, SpellInfo const* spell, uint8 pct) const
    {
        if (owner->HasUnitState(UNIT_STATE_ROOT) || owner->GetVehicle())
            return;
        for (SpellEffectInfo const& effect : spell->Effects)
        {
            if (effect.Effect != SPELL_EFFECT_KNOCK_BACK)
                continue;
            float const scale = float(pct) / 100.f;
            float const speedXY = float(effect.MiscValue) * 0.1f * scale;
            float const speedZ = float(effect.CalcValue(caster)) * 0.1f * scale;
            if (speedXY <= 0.1f && speedZ <= 0.1f)
                return;
            if (owner->IsNonMeleeSpellCast(true))
                owner->InterruptNonMeleeSpells(true);
            owner->KnockbackFrom(caster->GetPositionX(), caster->GetPositionY(), speedXY, speedZ);
            return;
        }
    }
}
