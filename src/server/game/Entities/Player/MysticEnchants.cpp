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

// Custom: Class Advancement UI H4, enchants: the definitions and the clause gates (MysticEnchants.h).

#include "MysticEnchants.h"
#include "DatabaseEnv.h"
#include "Field.h"
#include "Log.h"
#include "QueryResult.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Unit.h"

namespace MysticEnchants
{
    // Filled once at startup on the world thread, read-only afterwards (the map threads read it in proc rolls).
    static std::vector<Definition> Definitions;

    void LoadDefinitions()
    {
        Definitions.clear();
        QueryResult result = WorldDatabase.Query("SELECT `id`, `name`, `item`, `aura`, `clauses` FROM `mystic_enchant` "
            "ORDER BY `id`");
        if (!result)
        {
            LOG_INFO("server.loading", ">> Loaded 0 mystic enchants (table mystic_enchant empty or missing)");
            return;
        }

        do
        {
            Field* fields = result->Fetch();
            Definition definition;
            definition.id = fields[0].Get<uint32>();
            definition.name = fields[1].Get<std::string>();
            definition.item = fields[2].Get<uint32>();
            definition.aura = fields[3].Get<uint32>();
            uint8 const clauses = fields[4].Get<uint8>();
            if (!definition.id || definition.id > MAX_ENCHANT_ID || clauses > MAX_CLAUSES ||
                !sSpellMgr->GetSpellInfo(definition.aura))
            {
                LOG_ERROR("sql.sql", "mystic_enchant: enchant {} has an invalid row (aura {}, {} clauses), skipped",
                    definition.id, definition.aura, clauses);
                continue;
            }

            definition.clauses.resize(clauses);
            Definitions.push_back(std::move(definition));
        } while (result->NextRow());

        if (QueryResult needs = WorldDatabase.Query("SELECT `enchant`, `clause`, `requirement` FROM "
            "`mystic_enchant_clause` ORDER BY `enchant`, `clause`, `requirement`"))
        {
            do
            {
                Field* fields = needs->Fetch();
                uint32 const id = fields[0].Get<uint32>();
                uint8 const clause = fields[1].Get<uint8>();
                uint32 const spell = fields[2].Get<uint32>();
                auto itr = std::find_if(Definitions.begin(), Definitions.end(),
                    [id](Definition const& definition) { return definition.id == id; });
                if (itr == Definitions.end() || clause < 1 || clause > itr->clauses.size() ||
                    !sSpellMgr->GetSpellInfo(spell))
                {
                    LOG_ERROR("sql.sql", "mystic_enchant_clause: enchant {} clause {} requirement {} is invalid, "
                        "skipped", id, clause, spell);
                    continue;
                }

                itr->clauses[clause - 1].push_back(spell);
            } while (needs->NextRow());
        }

        LOG_INFO("server.loading", ">> Loaded {} mystic enchants", Definitions.size());
    }

    Definition const* FindDefinition(uint32 id)
    {
        auto itr = std::find_if(Definitions.begin(), Definitions.end(),
            [id](Definition const& definition) { return definition.id == id; });
        return itr != Definitions.end() ? &*itr : nullptr;
    }

    Definition const* FindDefinitionByItem(uint32 item)
    {
        auto itr = std::find_if(Definitions.begin(), Definitions.end(),
            [item](Definition const& definition) { return item && definition.item == item; });
        return itr != Definitions.end() ? &*itr : nullptr;
    }

    std::vector<Definition> const& AllDefinitions()
    {
        return Definitions;
    }

    bool OwnsAnyRank(Unit const* unit, uint32 firstRankSpell)
    {
        for (uint32 rank = firstRankSpell; rank; rank = sSpellMgr->GetNextSpellInChain(rank))
            if (unit->HasAura(rank) || unit->HasSpell(rank))
                return true;

        return false;
    }

    uint32 UsableClauseMask(Unit const* unit, Definition const& definition)
    {
        return ClauseMask(definition.clauses, [unit](uint32 spell) { return OwnsAnyRank(unit, spell); });
    }

    bool IsClauseActive(Unit const* unit, uint32 enchantId, uint8 clause)
    {
        Definition const* definition = unit ? FindDefinition(enchantId) : nullptr;
        if (!definition || !unit->HasAura(definition->aura))
            return false;

        return HasClause(UsableClauseMask(unit, *definition), clause);
    }

    float ProcChanceBonusMultiplier(Unit const* caster, SpellInfo const* procAura)
    {
        if (!caster || !procAura)
            return 1.0f;

        uint32 const firstRank = procAura->GetFirstRankSpell()->Id;
        if (firstRank != SPELL_MISSILE_BARRAGE_R1 && firstRank != SPELL_BRAIN_FREEZE_R1)
            return 1.0f;

        AuraEffect const* bonus = caster->GetAuraEffect(SPELL_EVOKER_AURA, EFFECT_0);
        if (!bonus || !IsClauseActive(caster, ENCHANT_EVOKER, EVOKER_CLAUSE_PROC_CHANCE))
            return 1.0f;

        return ProcChanceMultiplier(bonus->GetAmount());
    }

    void OnBrainFreezeFireball(Unit* caster)
    {
        if (IsClauseActive(caster, ENCHANT_EVOKER, EVOKER_CLAUSE_CRIT))
            caster->CastSpell(caster, SPELL_EVOKER_CRIT, true);
    }

    void OnMissileBarrageMissiles(Unit* caster)
    {
        if (IsClauseActive(caster, ENCHANT_EVOKER, EVOKER_CLAUSE_HASTE))
            caster->CastSpell(caster, SPELL_EVOKER_HASTE, true);
    }
}
