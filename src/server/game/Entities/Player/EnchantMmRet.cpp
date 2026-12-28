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

// Custom: classless enchants W5, Marked for Judgement: the hook functions called from other files (EnchantMmRet.h).

#include "EnchantMmRet.h"
#include "HunterMechanics.h"
#include "MysticEnchants.h"
#include "PaladinMechanics.h"
#include "Player.h"
#include "Spell.h"
#include "SpellAuras.h"
#include "SpellInfo.h"

namespace MysticEnchants::MmRet
{
    namespace
    {
        constexpr Hunter::Mark MARKS[] = { Hunter::Mark::Sniper, Hunter::Mark::Viper, Hunter::Mark::Falcon };

        // Improved Judgements' capstone marker gives +1 to the next seal stack grant from any source and is spent by
        // that grant (Paladin::ModifyStackGainRet). The enchant's grant must neither spend it nor take its +1, so the
        // marker is lifted for the one call and put back with the time it had left. AddSealStacks never makes a
        // marker (only a Judgement unleash does, OnJudgementCastRet), so nothing is forged either.
        uint8 AddSealStacksKeepingMarker(Player* player, uint8 count)
        {
            int32 markerLeft = 0;
            if (Aura* marker = player->GetAura(PaladinData::SPELL_IMPROVED_JUDGEMENTS_MARKER))
            {
                markerLeft = marker->GetDuration();
                player->RemoveAura(marker);
            }

            // Not a crit: Conviction's 2-on-crit is keyed on four paladin ids, so it never reads an Aimed Shot.
            uint8 const gained = Paladin::AddSealStacks(player, count, SPELL_AIMED_SHOT, false);

            if (markerLeft != 0)
                if (Aura* marker = player->AddAura(PaladinData::SPELL_IMPROVED_JUDGEMENTS_MARKER, player))
                    if (markerLeft > 0)
                        marker->SetDuration(markerLeft);

            return gained;
        }
    }

    void OnAimedShotMarksSpent(Player* player, uint32 spellId, Hunter::MarkSnapshot const& spent)
    {
        if (!player || OriginalOf(spellId) != SPELL_AIMED_SHOT)
            return;

        uint32 stacks = 0;
        for (Hunter::Mark mark : MARKS)
            stacks += spent.Stacks(mark);

        uint8 const seals = SealStacksForMarksSpent(stacks);
        if (!seals || Paladin::GetActiveSeal(player) == Paladin::SealType::None)
            return;

        if (!IsClauseActive(player, ENCHANT_MM_RET, CLAUSE_SEALS))
            return;

        AddSealStacksKeepingMarker(player, seals);
    }

    void OnPlayerSpellCast(Player* player, Spell const* spell)
    {
        if (!player || !spell || OriginalOf(spell->GetSpellInfo()->Id) != SPELL_JUDGEMENT || spell->IsTriggered())
            return;

        if (!IsClauseActive(player, ENCHANT_MM_RET, CLAUSE_JUDGEMENT))
            return;

        // The cast hook fires before the spell's effects (Spell.cpp OnPlayerSpellCast), as the hunter's own favored
        // gain does (Hunter::OnHunterSpellCast); only the primary unit target counts.
        Unit* target = spell->m_targets.GetUnitTarget();
        if (!target || target == player || !player->IsValidAttackTarget(target))
            return;

        for (Hunter::Mark mark : MARKS)
            if (uint8 const gain = JudgementMarkGain(Hunter::HasMark(player, target, mark)))
                Hunter::AddMarkStacks(player, target, mark, gain);
    }
}
