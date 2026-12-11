/*
 * mod-dungeon-bosses, the shared dungeon kit: BarLatch's engine half (DungeonKitBarLatch.h, Razorfen Kraul KT-RFK H6).
 * tests/kit_bar_latch_test.cpp pins the order of the calls below (arm before CastSpell, disarm before the interrupt,
 * the live-spell check in Busy and Check).
 */

#include "DungeonKitBarLatch.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "SpellHistory.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "StringFormat.h"
#include "Unit.h"

namespace DungeonKit
{
    BarStart BarLatch::Start(Creature* me, Unit* target, BarSpec const& spec, int32 const* bp0)
    {
        if (!me || !me->IsAlive())
            return BarStart::Refused;
        SpellInfo const* info = sSpellMgr->GetSpellInfo(spec.spell);
        if (!info)
        {
            LogMechanic(_dungeon, _boss, "bar-refused", Acore::StringFormat("bar={} spell={} (no such spell)",
                spec.name, spec.spell));
            return BarStart::Refused;
        }
        if (_armed)
        {
            if (me->FindCurrentSpellBySpellId(_spec.spell))
                return BarStart::Busy;
            // A stale bar the boss never checked: cleared here (no result: its retry is the boss's next Start).
            LogMechanic(_dungeon, _boss, "bar-lost", Acore::StringFormat("bar={} (found stale at the next start)",
                _spec.name));
            Unarm();
        }
        if (me->HasUnitState(UNIT_STATE_CASTING))
            return BarStart::Busy;
        bool const locked = me->GetSpellHistory()->IsSchoolLocked(info->GetSchoolMask());
        if (NoteLock(locked))
            LogMechanic(_dungeon, _boss, "bar-locked", Acore::StringFormat(
                "bar={} (school locked by a kick; waits, one line a lockout)", spec.name));
        if (locked)
            return BarStart::Locked;

        std::uint32_t const serial = Arm(spec, target ? target->GetGUID().GetRawValue() : 0);
        SpellCastResult const r = bp0 ? me->CastCustomSpell(target, spec.spell, bp0, nullptr, nullptr, false)
            : me->CastSpell(target, spec.spell, false);
        if (r != SPELL_CAST_OK)
        {
            Refused(serial);
            LogMechanic(_dungeon, _boss, "bar-refused", Acore::StringFormat("bar={} result={}", spec.name,
                uint32(r)));
            return BarStart::Refused;
        }
        Started(serial);
        return BarStart::Started;
    }

    std::optional<BarResult> BarLatch::Check(Creature* me)
    {
        if (!_armed || !me)
            return std::nullopt;
        char const* const name = _spec.name;
        std::optional<BarResult> const r = Lost(me->FindCurrentSpellBySpellId(_spec.spell) != nullptr,
            me->IsAlive());
        if (r && r->end == BarEnd::Lost)
            LogMechanic(_dungeon, _boss, "bar-lost", Acore::StringFormat(
                "bar={} (the cast ended without landing; retry in {}ms, no kick)", name, r->retryMs));
        return r;
    }

    bool BarLatch::Busy(Creature const* me) const
    {
        if (!me)
            return false;
        return Busy(me->HasUnitState(UNIT_STATE_CASTING), _armed && me->FindCurrentSpellBySpellId(_spec.spell));
    }

    std::optional<BarResult> BarLatch::OnSpellCast(Creature* /*me*/, SpellInfo const* spell)
    {
        if (!spell)
            return std::nullopt;
        return Landed(spell->Id);
    }

    std::optional<BarResult> BarLatch::OnSpellFailed(Creature* me, SpellInfo const* spell)
    {
        if (!spell || !me || !_armed)
            return std::nullopt;
        // A kick locks the school before it interrupts (Spell::EffectInterruptCast): locked now = kicked now.
        bool const locked = me->GetSpellHistory()->IsSchoolLocked(spell->GetSchoolMask());
        char const* const name = _spec.name;
        std::optional<BarResult> const r = Failed(spell->Id, me->IsAlive(), locked);
        if (!r || r->end == BarEnd::Died)
            return r;
        LogMechanic(_dungeon, _boss, r->end == BarEnd::Kicked ? "bar-kicked" : "bar-interrupted",
            Acore::StringFormat("bar={} counts={} retry={}ms", name, r->CountsAsKick() ? 1 : 0, r->retryMs));
        return r;
    }

    void BarLatch::Cancel(Creature* me)
    {
        if (!_armed)
            return;
        uint32 const spell = _spec.spell;
        Unarm();    // first: the interrupt's OnSpellFailed then finds no bar (no kick, no result)
        if (me && me->IsAlive() && me->FindCurrentSpellBySpellId(spell))
            me->InterruptNonMeleeSpells(false, spell);
    }
}
