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

// Custom: classless enchants W3, Demonic Persistence: the hook functions called from other files
// (EnchantDemonicPersistence.h).

#include "EnchantDemonicPersistence.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "DataMap.h"
#include "EnchantAmpLavaLash.h"
#include "GameTime.h"
#include "MysticEnchants.h"
#include "Pet.h"
#include "Player.h"
#include "SpellHistory.h"
#include "SpellMgr.h"
#include "WarlockMechanics.h"
#include <vector>

namespace MysticEnchants::DemonicPersistence
{
    namespace
    {
        constexpr char const* CUT_KEY = "MysticEnchants.DemonicPersistence.Cut";

        // The last cut, for the once-per-second limit. Lives as long as the Player object (a logout clears it).
        struct CutData : public DataMap::Base
        {
            bool cutBefore = false;
            uint32 lastCutMs = 0;
        };

        bool IsWildImp(Unit const* unit)
        {
            return unit &&
                (unit->GetEntry() == Warlock::NPC_WILD_IMP || unit->GetEntry() == Warlock::NPC_IMP_GANG_BOSS);
        }

        // The main demon: the pet, when it is one (a Hero's pet may be a beast). Never a Wild Imp.
        Unit* MainDemon(Player const* player)
        {
            Pet* pet = player->GetPet();
            return pet && pet->IsAlive() && pet->GetCreatureType() == CREATURE_TYPE_DEMON ? pet : nullptr;
        }
    }

    void OnImpSpellCrit(Unit* attacker)
    {
        if (!IsWildImp(attacker))
            return;

        Player* player = attacker->GetCharmerOrOwnerPlayerOrPlayerItself();
        if (!player || player == attacker || !IsClauseActive(player, ENCHANT_DEMONIC_PERSISTENCE, CLAUSE_CUT) ||
            !player->GetSpellHistory()->HasCooldown(SPELL_HAND_OF_GULDAN))
            return;

        CutData* data = player->CustomData.GetDefault<CutData>(CUT_KEY);
        uint32 const now = uint32(GameTime::GetGameTimeMS().count());
        if (!CanCut(data->cutBefore, data->lastCutMs, now))
            return;

        data->cutBefore = true;
        data->lastCutMs = now;
        AmpLavaLash::CutCooldownPastGcd(player, sSpellMgr->GetSpellInfo(SPELL_HAND_OF_GULDAN), SPELL_HAND_OF_GULDAN,
            CUT_MS, ENCHANT_DEMONIC_PERSISTENCE, CLAUSE_CUT);
    }

    bool CanSacrifice(Player const* player)
    {
        return player && IsClauseActive(player, ENCHANT_DEMONIC_PERSISTENCE, CLAUSE_SACRIFICE) &&
            Warlock::CountWildImps(player) > 0;
    }

    void Sacrifice(Player* player, Unit* target)
    {
        if (!player || !target)
            return;

        // A copy: DoAction(SACRIFICE) despawns the imp, which changes m_Controlled.
        std::vector<Creature*> const imps = Warlock::GetWildImps(player);
        if (imps.empty())
            return;

        std::vector<uint32> energies;
        energies.reserve(imps.size());
        for (Creature* imp : imps)
            energies.push_back(imp->AI() ? imp->AI()->GetData(Warlock::DATA_WILD_IMP_ENERGY) : 0);

        Creature* imp = imps[WeakestIndex(energies)];
        if (!imp->AI())
            return;

        // The Demonic Empowerment despawn (no explosion, no roll of its own); the roll is an Implosion's.
        imp->AI()->DoAction(Warlock::ACTION_WILD_IMP_SACRIFICE);
        player->CastSpell(target, SPELL_DEMONIC_SACRIFICE, true);
        if (Unit* demon = MainDemon(player))
            player->AddAura(SPELL_DEMONIC_PERSISTENCE_BUFF, demon);   // a stack, and the duration refreshed
        Warlock::OnWildImpDespawn(player, Warlock::WildImpDespawnReason::Implosion);
    }

    void OnRemove(Player* player)
    {
        if (Pet* pet = player ? player->GetPet() : nullptr)
            pet->RemoveAurasDueToSpell(SPELL_DEMONIC_PERSISTENCE_BUFF, player->GetGUID());
    }
}
