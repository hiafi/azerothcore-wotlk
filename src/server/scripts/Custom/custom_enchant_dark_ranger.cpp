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

// Custom: classless enchants W5, Dark Ranger: the scripts (EnchantDarkRanger.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantDarkRanger.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"

// 227250 - Dark Ranger, the slotted enchant. Its Shadow Shells do not outlive it.
class spell_custom_dark_ranger_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_dark_ranger_enchant);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::DarkRanger::Clear(GetTarget());
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_dark_ranger_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 227251 Shadow Arrow, 227252 Blood Arrow: cast only while the arrow's clause is usable and a bow, gun, crossbow or
// wand is in the ranged slot. Shadow Arrow's Contagion is spell_warl_corruption_affliction, bound beside this one.
class spell_custom_dark_ranger_taught : public SpellScript
{
    PrepareSpellScript(spell_custom_dark_ranger_taught);

    SpellCastResult HandleCheckCast()
    {
        return MysticEnchants::DarkRanger::CheckTaughtCast(GetCaster(), GetSpellInfo());
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_dark_ranger_taught::HandleCheckCast);
    }
};

// 227253 - Shadow Artillery. Needs 3 Shadow Shells (and clause 3, a ranged weapon); spends them and restores 35% of
// base mana. Each target rolls its own hit; each target's hit and DoT are its share of the enemies the blast found
// (EnchantDarkRanger.h FalloffAmount). OnHit runs before the crit and the target's taken modifiers, so the share
// applies to the whole hit; the DoT is already on the target then, its amount set once (no recalculation later).
class spell_custom_shadow_artillery : public SpellScript
{
    PrepareSpellScript(spell_custom_shadow_artillery);

    uint32 _enemies = 1;

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::DarkRanger::SPELL_SHADOW_SHELLS });
    }

    SpellCastResult HandleCheckCast()
    {
        return MysticEnchants::DarkRanger::CheckTaughtCast(GetCaster(), GetSpellInfo());
    }

    // The two effects share their targets, so the core selects them once, for EFFECT_0.
    void CountTargets(std::list<WorldObject*>& targets)
    {
        _enemies = std::max<uint32>(1, uint32(targets.size()));
    }

    void HandleHit()
    {
        SetHitDamage(MysticEnchants::DarkRanger::FalloffAmount(GetHitDamage(), _enemies));

        if (Aura* aura = GetHitAura())
            if (AuraEffect* dot = aura->GetEffect(EFFECT_1))
                if (dot->GetCasterGUID() == GetCaster()->GetGUID())
                    dot->SetAmount(MysticEnchants::DarkRanger::FalloffAmount(dot->GetAmount(), _enemies));
    }

    void HandleAfterCast()
    {
        MysticEnchants::DarkRanger::OnArtilleryCast(GetCaster());
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_shadow_artillery::HandleCheckCast);
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_custom_shadow_artillery::CountTargets,
            EFFECT_0, TARGET_UNIT_DEST_AREA_ENEMY);
        OnHit += SpellHitFn(spell_custom_shadow_artillery::HandleHit);
        AfterCast += SpellCastFn(spell_custom_shadow_artillery::HandleAfterCast);
    }
};

// Hunter shots and both arrows grant a Shadow Shell (clause 3), on cast, never a triggered one.
class custom_enchant_dark_ranger_cast : public PlayerScript
{
public:
    custom_enchant_dark_ranger_cast()
        : PlayerScript("custom_enchant_dark_ranger_cast", { PLAYERHOOK_ON_SPELL_CAST })
    {
    }

    void OnPlayerSpellCast(Player* player, Spell* spell, bool /*skipCheck*/) override
    {
        MysticEnchants::DarkRanger::OnSpellCast(player, spell);
    }
};

void AddSC_custom_enchant_dark_ranger()
{
    RegisterSpellScript(spell_custom_dark_ranger_enchant);
    RegisterSpellScript(spell_custom_dark_ranger_taught);
    RegisterSpellScript(spell_custom_shadow_artillery);
    new custom_enchant_dark_ranger_cast();
}
