/*
 * This file is part of the AzerothCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

// Custom: classless enchants W3, Legacy of the Arcanist: the scripts (EnchantLegacyOfTheArcanist.h). Every effect is
// gated by MysticEnchants::IsClauseActive.

#include "EnchantLegacyOfTheArcanist.h"
#include "EngagementMechanics.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "Unit.h"
#include <list>

namespace
{
    // The schools of the damage a proc dealt (a school switched at the cast counts as dealt), else the spell's.
    uint32 HitSchoolMask(ProcEventInfo& eventInfo)
    {
        if (DamageInfo const* damage = eventInfo.GetDamageInfo())
            return uint32(damage->GetSchoolMask());

        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        return spellInfo ? uint32(spellInfo->GetSchoolMask()) : 0;
    }
}

// 226880 - the enchant aura and its proc (family-0 row: every direct spell hit, no ticks, no triggered spells): a
// Meteor per school of the hit that is past its 8 sec limit.
class spell_custom_legacy_of_the_arcanist_aura : public AuraScript
{
    PrepareAuraScript(spell_custom_legacy_of_the_arcanist_aura);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::LegacyOfTheArcanist::SPELL_ARCANE_METEOR,
            MysticEnchants::LegacyOfTheArcanist::SPELL_FIRE_METEOR,
            MysticEnchants::LegacyOfTheArcanist::SPELL_FROST_METEOR,
            MysticEnchants::LegacyOfTheArcanist::SPELL_NATURE_METEOR });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* owner = GetUnitOwner();
        Unit* target = eventInfo.GetActionTarget();
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        if (eventInfo.GetActor() != owner || !spellInfo || !target || target == owner || !target->IsAlive() ||
            !owner->IsValidAttackTarget(target))
            return false;

        return MysticEnchants::LegacyOfTheArcanist::CanCallAny(owner->ToPlayer(), spellInfo->Id,
            HitSchoolMask(eventInfo));
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        MysticEnchants::LegacyOfTheArcanist::Call(GetTarget()->ToPlayer(), eventInfo.GetActionTarget(),
            eventInfo.GetSpellInfo()->Id, HitSchoolMask(eventInfo));
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_legacy_of_the_arcanist_aura::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_legacy_of_the_arcanist_aura::HandleProc, EFFECT_0,
            SPELL_AURA_DUMMY);
    }
};

// 7268 - Arcane Missiles' missile (another binding): its hits are triggered by the player's own channel, so the row
// above never sees them; each hit counts as an Arcane spell's.
class spell_custom_legacy_of_the_arcanist_missile : public SpellScript
{
    PrepareSpellScript(spell_custom_legacy_of_the_arcanist_missile);

    void HandleAfterHit()
    {
        Player* player = GetCaster() ? GetCaster()->ToPlayer() : nullptr;
        Unit* target = GetHitUnit();
        if (!player || !target || !target->IsAlive())
            return;

        MysticEnchants::LegacyOfTheArcanist::Call(player, target, GetSpellInfo()->Id,
            uint32(GetSpellInfo()->GetSchoolMask()));
    }

    void Register() override
    {
        AfterHit += SpellHitFn(spell_custom_legacy_of_the_arcanist_missile::HandleAfterHit);
    }
};

// 226881-226884 - the Meteors: EFFECT_0 hits the target, EFFECT_1 up to 4 other splash targets (Engagement) within
// 8 yards of it, the nearest first.
class spell_custom_legacy_of_the_arcanist_meteor : public SpellScript
{
    PrepareSpellScript(spell_custom_legacy_of_the_arcanist_meteor);

    void FilterSplash(std::list<WorldObject*>& targets)
    {
        Unit* caster = GetCaster();
        Unit* main = GetExplTargetUnit();
        targets.remove_if([caster, main](WorldObject* object)
        {
            Unit* unit = object->ToUnit();
            return !unit || unit == main || !Engagement::IsSplashTarget(unit, caster, main);
        });

        if (main)
            targets.sort([main](WorldObject const* a, WorldObject const* b)
            {
                return a->GetExactDistSq(main) < b->GetExactDistSq(main);
            });

        std::size_t const limit = MysticEnchants::LegacyOfTheArcanist::SplashLimit();
        if (targets.size() > limit)
            targets.resize(limit);
    }

    // The Meteors carry NO_THREAT, so a hit does not start the fight
    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        if (missInfo == SPELL_MISS_NONE)
            Engagement::StartFight(GetCaster(), GetHitUnit());
    }

    void Register() override
    {
        BeforeHit += BeforeSpellHitFn(spell_custom_legacy_of_the_arcanist_meteor::HandleBeforeHit);
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(
            spell_custom_legacy_of_the_arcanist_meteor::FilterSplash, EFFECT_1, TARGET_UNIT_DEST_AREA_ENEMY);
    }
};

void AddSC_custom_enchant_legacy_of_the_arcanist()
{
    RegisterSpellScript(spell_custom_legacy_of_the_arcanist_aura);
    RegisterSpellScript(spell_custom_legacy_of_the_arcanist_missile);
    RegisterSpellScript(spell_custom_legacy_of_the_arcanist_meteor);
}
