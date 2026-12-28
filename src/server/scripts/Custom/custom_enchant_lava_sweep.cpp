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

// Custom: classless enchants W6, Lava Sweep: the scripts (EnchantLavaSweep.h). Every effect is gated by
// MysticEnchants::IsClauseActive. The shared cooldown is MysticEnchants::LavaSweep::OnCooldownStarted
// (Player::ApplyCustomCooldownRules), the Volcanic Eruption reset OnLavaLashReset, Molten Lash's cut OnLashCooldownCut.

#include "EnchantLavaSweep.h"
#include "Generated/ShamanData.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "ShamanMechanics.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "Unit.h"

// 227471 - Lava Sweep (counts as Lava Lash). Cast only while the clause is usable. One weapon effect on the cone: the
// explicit target takes it whole (EFFECT_0, 200%), every other enemy the enchant aura's EFFECT_0 percent of weapon
// damage; then the Flametongue and one-hander bonuses. Each target rolls its own hit; OnHit runs before the crit and
// the target's taken modifiers, so the scaling covers the whole hit.
class spell_custom_lava_sweep : public SpellScript
{
    PrepareSpellScript(spell_custom_lava_sweep);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::LavaSweep::SPELL_LAVA_SWEEP_AURA });
    }

    SpellCastResult HandleCheckCast()
    {
        return MysticEnchants::LavaSweep::IsActive(GetCaster()) ? SPELL_CAST_OK : SPELL_FAILED_SPELL_UNAVAILABLE;
    }

    // The cone is measured from the caster; a large target in melee range can stand past its edge. The target the
    // cast was checked on (range, facing) is always struck.
    void AddMainTarget(std::list<WorldObject*>& targets)
    {
        Unit* main = GetExplTargetUnit();
        if (main && main != GetCaster() && main->IsAlive() &&
            std::find(targets.begin(), targets.end(), main) == targets.end())
            targets.push_back(main);
    }

    void HandleHit()
    {
        using namespace MysticEnchants::LavaSweep;
        Unit* caster = GetCaster();
        Player* player = caster ? caster->ToPlayer() : nullptr;
        if (!player || !IsActive(player))
            return;

        AuraEffect const* others = player->GetAuraEffect(SPELL_LAVA_SWEEP_AURA, EFFECT_0);
        AuraEffect const* flametongue = player->GetAuraEffect(SPELL_LAVA_SWEEP_AURA, EFFECT_1);
        AuraEffect const* oneHander = player->GetAuraEffect(SPELL_LAVA_SWEEP_AURA, EFFECT_2);
        if (!others || !flametongue || !oneHander)
            return;

        SetHitDamage(HitDamage(GetHitDamage(), GetHitUnit() == GetExplTargetUnit(),
            GetSpellInfo()->Effects[EFFECT_0].CalcValue(), others->GetAmount(),
            Shaman::GetActiveImbue(player) == ShamanData::SPELL_FLAMETONGUE_WEAPON, flametongue->GetAmount(),
            HasOneHander(player), oneHander->GetAmount()));
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_lava_sweep::HandleCheckCast);
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_custom_lava_sweep::AddMainTarget, EFFECT_0,
            TARGET_UNIT_CONE_ENEMY_104);
        OnHit += SpellHitFn(spell_custom_lava_sweep::HandleHit);
    }
};

void AddSC_custom_enchant_lava_sweep()
{
    RegisterSpellScript(spell_custom_lava_sweep);
}
