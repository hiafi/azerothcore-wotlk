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

// Custom: classless enchants W3, the twins in the last exact-id checks (EnchantTwins.h): the copy side of Lightning
// Overload. Conflagrate's side is MysticEnchants::Twins::FindDot, called from spell_warl_conflagrate.

#include "EnchantTwins.h"
#include "ScriptMgr.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"

// 202591, 202592, 202593 - the Lightning Overload copies, a second binding beside spell_sha_ele_overload_copy. A copy
// cast for a twin of its parent carries the twin's id in effect 2's value (MysticEnchants::Twins::CastOverloadCopy);
// its hit, done and taken bonuses in and before the crit, is then scaled from the original's to the twin's
// (CopyScaleOf), so it stays 65% of the twin's hit. A copy cast for the original carries 0 and is left alone.
class spell_custom_enchant_twin_overload_copy : public SpellScript
{
    PrepareSpellScript(spell_custom_enchant_twin_overload_copy);

    void HandleHit()
    {
        int32 const parent = GetSpellValue()->EffectBasePoints[EFFECT_1];
        int32 const damage = GetHitDamage();
        if (parent <= 0 || damage <= 0)
            return;

        float const scale = MysticEnchants::Twins::CopyScaleOf(uint32(parent));
        if (scale != 1.0f)
            SetHitDamage(int32(float(damage) * scale));
    }

    void Register() override
    {
        OnHit += SpellHitFn(spell_custom_enchant_twin_overload_copy::HandleHit);
    }
};

void AddSC_custom_enchant_twins()
{
    RegisterSpellScript(spell_custom_enchant_twin_overload_copy);
}
