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

// Custom: classless enchants W6, Storm Crusader: the hook functions called from other files (EnchantRetEnh.h).

#include "EnchantRetEnh.h"
#include "EnchantStormstrike.h"
#include "MysticEnchants.h"
#include "PaladinMechanics.h"
#include "Player.h"
#include "ShamanMechanics.h"
#include "SpellAuras.h"
#include "Generated/PaladinData.h"

namespace MysticEnchants::RetEnh
{
    namespace
    {
        // Improved Judgements' capstone marker gives +1 to the next seal stack grant from any source and is spent by
        // that grant (Paladin::ModifyStackGainRet). As Marked for Judgement's grant (W5, EnchantMmRet.cpp), the
        // enchant's grant neither spends it nor takes its +1: the marker is lifted for the one call and put back with
        // the time it had left. AddSealStacks never makes a marker (only a Judgement unleash does).
        uint8 AddSealStacksKeepingMarker(Player* player, uint8 count, bool crit)
        {
            int32 markerLeft = 0;
            if (Aura* marker = player->GetAura(PaladinData::SPELL_IMPROVED_JUDGEMENTS_MARKER))
            {
                markerLeft = marker->GetDuration();
                player->RemoveAura(marker);
            }

            // Conviction's 2-on-crit is keyed on four paladin ids, so it never reads a Stormstrike.
            uint8 const gained = Paladin::AddSealStacks(player, count, SPELL_STORMSTRIKE, crit);

            if (markerLeft != 0)
                if (Aura* marker = player->AddAura(PaladinData::SPELL_IMPROVED_JUDGEMENTS_MARKER, player))
                    if (markerLeft > 0)
                        marker->SetDuration(markerLeft);

            return gained;
        }
    }

    void OnStormstrikeLanded(Stormstrike::Landed const& landed)
    {
        Player* player = landed.shaman;
        if (!player || !player->IsAlive())
            return;

        uint8 const stacks = SealStacksFromStormstrike(Paladin::GetActiveSeal(player) != Paladin::SealType::None);
        if (!stacks || !IsClauseActive(player, ENCHANT_RET_ENH, CLAUSE_SEAL))
            return;

        AddSealStacksKeepingMarker(player, stacks, landed.AnyCrit());
    }

    void OnArtOfWarProc(Player* player)
    {
        if (!player || !player->IsAlive() || !IsClauseActive(player, ENCHANT_RET_ENH, CLAUSE_ART_OF_WAR))
            return;

        uint8 const stacks = MaelstromFromArtOfWar(Shaman::HasMaelstromWeaponTalent(player));
        for (uint8 i = 0; i < stacks; ++i)
            player->CastSpell(player, SPELL_MAELSTROM_WEAPON_BUFF, true);
    }
}
