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

// Custom: classless enchants W7, Crimson Champion: the scripts (EnchantCrimsonChampion.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantBlockHook.h"
#include "EnchantCrimsonChampion.h"
#include "EngagementMechanics.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include <list>

// 227720 - Crimson Champion, the slotted enchant. Its charges do not outlive it. The blocks are
// spell_custom_enchant_block_hook on the same aura.
class spell_custom_crimson_champion_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_crimson_champion_enchant);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::CrimsonChampion::Clear(GetTarget());
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_crimson_champion_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 23922 Shield Slam (beside spell_warr_shield_slam), 53600 Shield of Righteousness. Both are instant, and OnCast is the
// first hook after the last cast check (BeforeCast can run before one), so a refused cast spends nothing and a dodged
// one still spends. Crimson Burst waits for AfterCast: it may not kill the target before the spender's own hit, and by
// then the target is in combat.
class spell_custom_crimson_champion_spender : public SpellScript
{
    PrepareSpellScript(spell_custom_crimson_champion_spender);

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    void HandleCast()
    {
        _spent = MysticEnchants::CrimsonChampion::OnSpenderCast(GetCaster()->ToPlayer(),
            MysticEnchants::OriginalOf(GetSpellInfo()->Id), GetSpell()->IsTriggered());
    }

    void HandleAfterCast()
    {
        if (_spent)
            GetCaster()->CastSpell(GetCaster(), MysticEnchants::CrimsonChampion::SPELL_CRIMSON_BURST, true);
    }

    void Register() override
    {
        OnCast += SpellCastFn(spell_custom_crimson_champion_spender::HandleCast);
        AfterCast += SpellCastFn(spell_custom_crimson_champion_spender::HandleAfterCast);
    }

private:
    bool _spent = false;
};

// 227723 - Crimson Burst: enemies in combat with anyone, not just the player (an enemy on the healer is one a tank
// wants to hit), and splash targets (Engagement), so it can open a fight.
class spell_custom_crimson_burst : public SpellScript
{
    PrepareSpellScript(spell_custom_crimson_burst);

    void FilterTargets(std::list<WorldObject*>& targets)
    {
        Unit* caster = GetCaster();
        targets.remove_if([caster](WorldObject* object)
        {
            Unit const* unit = object->ToUnit();
            return !unit || (!unit->IsInCombat() && !Engagement::IsSplashTarget(unit, caster, nullptr));
        });
    }

    void Register() override
    {
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_custom_crimson_burst::FilterTargets, EFFECT_0,
            TARGET_UNIT_SRC_AREA_ENEMY);
    }
};

void AddSC_custom_enchant_crimson_champion()
{
    RegisterSpellScript(spell_custom_crimson_champion_enchant);
    RegisterSpellScript(spell_custom_crimson_champion_spender);
    RegisterSpellScript(spell_custom_crimson_burst);

    MysticEnchants::BlockHook::Register({ MysticEnchants::CrimsonChampion::SPELL_CRIMSON_CHAMPION_AURA,
        &MysticEnchants::CrimsonChampion::IsBlockClauseActive, &MysticEnchants::CrimsonChampion::OnBlock });
}
