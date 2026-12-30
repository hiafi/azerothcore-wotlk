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

// Custom: classless enchants W10, Forbidden Technique: the scripts (EnchantForbiddenTechnique.h). Every effect is
// gated by MysticEnchants::IsClauseActive.

#include "EnchantForbiddenTechnique.h"
#include "Player.h"
#include "PlayerScript.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"

// 228200 - the enchant aura: going off (unslot, logout) ends Forbidden Dance, which brings the player back if that is
// safe.
class spell_custom_forbidden_technique_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_forbidden_technique_enchant);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::ForbiddenTechnique::EndDance(GetTarget());
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_forbidden_technique_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 228201 - Forbidden Technique, the shot. AfterHit runs only for a target the spell really hit (no miss, immune or
// evade), with its damage dealt, so a killed target is dead here.
class spell_custom_forbidden_technique_shot : public SpellScript
{
    PrepareSpellScript(spell_custom_forbidden_technique_shot);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::ForbiddenTechnique::SPELL_FORBIDDEN_DANCE,
            MysticEnchants::ForbiddenTechnique::SPELL_AMBUSH_TELEPORT,
            MysticEnchants::ForbiddenTechnique::SPELL_SHADOW_DANCE });
    }

    SpellCastResult HandleCheckCast()
    {
        return MysticEnchants::ForbiddenTechnique::CheckCast(GetCaster(), GetSpellInfo());
    }

    void HandleAfterHit()
    {
        MysticEnchants::ForbiddenTechnique::OnShotHit(GetCaster() ? GetCaster()->ToPlayer() : nullptr, GetHitUnit(),
            GetSpellInfo());
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_forbidden_technique_shot::HandleCheckCast);
        AfterHit += SpellHitFn(spell_custom_forbidden_technique_shot::HandleAfterHit);
    }
};

// 228202 - Forbidden Dance: its end, by time, a right click, the enchant going off, death or a map change.
class spell_custom_forbidden_dance : public AuraScript
{
    PrepareAuraScript(spell_custom_forbidden_dance);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::ForbiddenTechnique::OnDanceRemoved(GetTarget()->ToPlayer(),
            GetTargetApplication()->GetRemoveMode() == AURA_REMOVE_BY_DEATH);
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_forbidden_dance::HandleRemove, EFFECT_0,
            SPELL_AURA_ADD_FLAT_MODIFIER, AURA_EFFECT_HANDLE_REAL);
    }
};

// 8676 - Ambush: each landed one during Forbidden Dance makes the Shadow throw a Dusk Dagger. Does nothing without
// that aura (Classic rogues and creatures cast Ambush too).
class spell_custom_forbidden_technique_ambush : public SpellScript
{
    PrepareSpellScript(spell_custom_forbidden_technique_ambush);

    void HandleAfterHit()
    {
        MysticEnchants::ForbiddenTechnique::OnAmbushHit(GetCaster() ? GetCaster()->ToPlayer() : nullptr, GetSpell(),
            GetHitUnit());
    }

    void Register() override
    {
        AfterHit += SpellHitFn(spell_custom_forbidden_technique_ambush::HandleAfterHit);
    }
};

// No Forbidden Dance on a map its Shadow is not on. On arrival, not at the start of the teleport: there the player
// still stands on the old map and the way back would look safe.
class custom_enchant_forbidden_technique_map : public PlayerScript
{
public:
    custom_enchant_forbidden_technique_map()
        : PlayerScript("custom_enchant_forbidden_technique_map", { PLAYERHOOK_ON_MAP_CHANGED })
    {
    }

    void OnPlayerMapChanged(Player* player) override
    {
        MysticEnchants::ForbiddenTechnique::EndDance(player);
    }
};

void AddSC_custom_enchant_forbidden_technique()
{
    RegisterSpellScript(spell_custom_forbidden_technique_enchant);
    RegisterSpellScript(spell_custom_forbidden_technique_shot);
    RegisterSpellScript(spell_custom_forbidden_dance);
    RegisterSpellScript(spell_custom_forbidden_technique_ambush);
    new custom_enchant_forbidden_technique_map();
}
