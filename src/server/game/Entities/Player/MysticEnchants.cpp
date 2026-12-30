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

// Custom: Class Advancement UI H4 and the classless enchants P1: the definitions, the clause gates and what an enchant
// puts on a player (MysticEnchants.h).

#include "MysticEnchants.h"
#include "DatabaseEnv.h"
#include "EnchantFormGate.h"
#include "EnchantWornItems.h"
#include "Field.h"
#include "HeroAbilities.h"
#include "HeroMechanics.h"
#include "Log.h"
#include "Player.h"
#include "QueryResult.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Unit.h"
#include <iterator>

namespace MysticEnchants
{
    // Filled once at startup on the world thread, read-only afterwards (the map threads read it in proc rolls).
    static std::vector<Definition> Definitions;
    static std::unordered_map<uint32, std::size_t> DefinitionIndex; // by enchant id, into Definitions
    static EnchantSpellMap AddedSpells;                             // by spell
    static std::vector<uint32> TaughtSpells;                        // the taught ones of AddedSpells

    static Definition* MutableDefinition(uint32 id)
    {
        auto itr = DefinitionIndex.find(id);
        return itr != DefinitionIndex.end() ? &Definitions[itr->second] : nullptr;
    }

    static bool IsValidRequirement(uint8 kind, uint32 value)
    {
        switch (RequirementKind(kind))
        {
            case RequirementKind::Spell:
                return sSpellMgr->GetSpellInfo(value) != nullptr;
            case RequirementKind::OffhandWeapon:
            case RequirementKind::Shield:
            case RequirementKind::Polearm:
            case RequirementKind::ClothChest:
                return value == 0;
            case RequirementKind::Enchant:
                return FindDefinition(value) != nullptr;
            case RequirementKind::StatFocus:
                return std::find(std::begin(Hero::FOCUS_AURAS), std::end(Hero::FOCUS_AURAS), value) !=
                    std::end(Hero::FOCUS_AURAS);
        }

        return false;
    }

    static void LoadClauseRequirements()
    {
        QueryResult result = WorldDatabase.Query("SELECT `enchant`, `clause`, `group`, `kind`, `requirement` FROM "
            "`mystic_enchant_clause` ORDER BY `enchant`, `clause`, `group`, `kind`, `requirement`");
        if (!result)
            return;

        do
        {
            Field* fields = result->Fetch();
            uint32 const id = fields[0].Get<uint32>();
            uint8 const clause = fields[1].Get<uint8>();
            uint8 const group = fields[2].Get<uint8>();
            uint8 const kind = fields[3].Get<uint8>();
            uint32 const value = fields[4].Get<uint32>();
            Definition* definition = MutableDefinition(id);
            if (!definition || clause < 1 || clause > definition->clauses.size() || group < 1)
            {
                LOG_ERROR("sql.sql", "mystic_enchant_clause: enchant {} clause {} group {} does not exist, skipped", id,
                    clause, group);
                continue;
            }

            // The group stays even when its requirement is refused: it is then never met (ClauseUsable).
            ClauseRequirements& groups = definition->clauses[clause - 1];
            if (groups.size() < group)
                groups.resize(group);

            if (!IsValidRequirement(kind, value))
            {
                LOG_ERROR("sql.sql", "mystic_enchant_clause: enchant {} clause {} group {} has an invalid requirement "
                    "(kind {}, {}), skipped", id, clause, group, kind, value);
                continue;
            }

            groups[group - 1].push_back({ RequirementKind(kind), value });
        } while (result->NextRow());
    }

    static void LoadClauseAuras()
    {
        QueryResult result = WorldDatabase.Query("SELECT `enchant`, `clause`, `aura` FROM `mystic_enchant_clause_aura` "
            "ORDER BY `enchant`, `clause`");
        if (!result)
            return;

        do
        {
            Field* fields = result->Fetch();
            uint32 const id = fields[0].Get<uint32>();
            uint8 const clause = fields[1].Get<uint8>();
            uint32 const aura = fields[2].Get<uint32>();
            Definition* definition = MutableDefinition(id);
            if (!definition || clause < 1 || clause > definition->clauses.size() || !sSpellMgr->GetSpellInfo(aura))
            {
                LOG_ERROR("sql.sql", "mystic_enchant_clause_aura: enchant {} clause {} aura {} is invalid, skipped", id,
                    clause, aura);
                continue;
            }

            definition->clauseAuras.push_back({ clause, aura });
        } while (result->NextRow());
    }

    static void LoadAddedSpells()
    {
        QueryResult result = WorldDatabase.Query("SELECT `enchant`, `spell`, `original`, `taught`, `class` FROM "
            "`mystic_enchant_spell` ORDER BY `enchant`, `spell`");
        if (!result)
            return;

        do
        {
            Field* fields = result->Fetch();
            EnchantSpell added;
            added.enchant = fields[0].Get<uint32>();
            added.spell = fields[1].Get<uint32>();
            added.original = fields[2].Get<uint32>();
            added.taught = fields[3].Get<uint8>() != 0;
            added.classId = fields[4].Get<uint8>();
            Definition* definition = MutableDefinition(added.enchant);
            if (!definition || !sSpellMgr->GetSpellInfo(added.spell) ||
                (added.original && !sSpellMgr->GetSpellInfo(added.original)))
            {
                LOG_ERROR("sql.sql", "mystic_enchant_spell: enchant {} spell {} (original {}) is invalid, skipped",
                    added.enchant, added.spell, added.original);
                continue;
            }

            if (added.taught)
            {
                definition->taughtSpells.push_back(added.spell);
                TaughtSpells.push_back(added.spell);
            }

            AddedSpells.emplace(added.spell, added);
        } while (result->NextRow());
    }

    void LoadDefinitions()
    {
        Definitions.clear();
        DefinitionIndex.clear();
        AddedSpells.clear();
        TaughtSpells.clear();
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
            DefinitionIndex.emplace(definition.id, Definitions.size());
            Definitions.push_back(std::move(definition));
        } while (result->NextRow());

        LoadClauseRequirements();
        LoadClauseAuras();
        LoadAddedSpells();
        LOG_INFO("server.loading", ">> Loaded {} mystic enchants with {} added spells", Definitions.size(),
            AddedSpells.size());
    }

    void SetDefinitionsForTest(std::vector<Definition> definitions)
    {
        Definitions = std::move(definitions);
        DefinitionIndex.clear();
        for (std::size_t index = 0; index < Definitions.size(); ++index)
            DefinitionIndex.emplace(Definitions[index].id, index);
    }

    Definition const* FindDefinition(uint32 id)
    {
        return MutableDefinition(id);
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

    bool MeetsRequirement(Unit const* unit, Requirement const& requirement)
    {
        switch (requirement.kind)
        {
            case RequirementKind::Spell:
                return OwnsAnyRank(unit, requirement.value);
            case RequirementKind::OffhandWeapon:
                return unit->haveOffhandWeapon();
            case RequirementKind::Enchant:
            {
                Definition const* needed = FindDefinition(requirement.value);
                return needed && unit->HasAura(needed->aura);
            }
            case RequirementKind::Shield:
                return WornItems::HasShield(unit->ToPlayer());
            case RequirementKind::StatFocus:
                return unit->HasAura(requirement.value);    // on a Hero with that focus only (Hero::ApplyFocus)
            case RequirementKind::Polearm:
                return WornItems::HasPolearm(unit->ToPlayer());
            case RequirementKind::ClothChest:
                return WornItems::HasClothChest(unit->ToPlayer());
        }

        return false;
    }

    uint32 UsableClauseMask(Unit const* unit, Definition const& definition)
    {
        return ClauseMask(definition.clauses,
            [unit](Requirement const& requirement) { return MeetsRequirement(unit, requirement); });
    }

    bool IsClauseActive(Unit const* unit, uint32 enchantId, uint8 clause)
    {
        Definition const* definition = unit ? FindDefinition(enchantId) : nullptr;
        if (!definition || clause < 1 || clause > definition->clauses.size() || !unit->HasAura(definition->aura))
            return false;

        return ClauseUsable(definition->clauses[clause - 1],
            [unit](Requirement const& requirement) { return MeetsRequirement(unit, requirement); });
    }

    uint32 OriginalOf(uint32 spellId)
    {
        return OriginalIn(AddedSpells, spellId);
    }

    bool IsTaughtSpell(uint32 spellId)
    {
        auto const itr = AddedSpells.find(spellId);
        return itr != AddedSpells.end() && itr->second.taught;
    }

    // ---- what an enchant puts on a player ----

    static bool KnowsTemporarily(Player const* player, uint32 spell)
    {
        auto const itr = player->GetSpellMap().find(spell);
        return itr != player->GetSpellMap().end() && itr->second->State == PLAYERSPELL_TEMPORARY;
    }

    // Known in every talent group and never saved. addSpell sends the one learn packet itself (learnSpell would send a
    // second).
    static void Teach(Player* player, uint32 spell)
    {
        // A permanent copy that was unlearned and not saved yet (a GM's .learn, then .unlearn): _addSpell would make it
        // permanent again, so its row goes now and the entry becomes a temporary one.
        auto const old = player->GetSpellMap().find(spell);
        bool const wasRemoved = old != player->GetSpellMap().end() && old->second->State == PLAYERSPELL_REMOVED;
        player->addSpell(spell, SPEC_MASK_ALL, true, true);
        if (!wasRemoved)
            return;

        auto const itr = player->GetSpellMap().find(spell);
        if (itr == player->GetSpellMap().end())
            return;

        itr->second->State = PLAYERSPELL_TEMPORARY;
        CharacterDatabasePreparedStatement* stmt =
            CharacterDatabase.GetPreparedStatement(CHAR_DEL_CHAR_SPELL_BY_SPELL);
        stmt->SetData(0, player->GetGUID().GetCounter());
        stmt->SetData(1, spell);
        CharacterDatabase.Execute(stmt);
    }

    static bool ApplyTaughtChange(Player* player, TaughtChange const& change)
    {
        if (change.teach.empty() && change.remove.empty())
            return false;

        for (uint32 spell : change.remove)
            player->removeSpell(spell, SPEC_MASK_ALL, true);

        for (uint32 spell : change.teach)
            Teach(player, spell);

        // A Hero's class lines follow the spells it knows, these too. At the load the lines are not read yet; the login
        // syncs them.
        if (player->IsInWorld())
            Hero::Abilities::SyncLines(player);

        return true;
    }

    bool SetTaughtSpells(Player* player, std::span<Definition const* const> on)
    {
        std::vector<uint32> wanted;
        for (Definition const* definition : on)
            wanted.insert(wanted.end(), definition->taughtSpells.begin(), definition->taughtSpells.end());

        return ApplyTaughtChange(player, ChangeTaught(wanted, TaughtSpells,
            [player](uint32 spell) { return player->HasSpell(spell); },
            [player](uint32 spell) { return KnowsTemporarily(player, spell); }));
    }

    static bool IsClauseAuraOn(Player const* player, Definition const& definition, ClauseAura const& clauseAura)
    {
        return ClauseAuraOn(definition.clauses[clauseAura.clause - 1],
            [player](Requirement const& requirement) { return MeetsRequirement(player, requirement); });
    }

    // The enchant's aura and its clause auras.
    static std::vector<uint32> EnchantAuras(Definition const& definition)
    {
        std::vector<uint32> auras{ definition.aura };
        for (ClauseAura const& clauseAura : definition.clauseAuras)
            auras.push_back(clauseAura.aura);

        return auras;
    }

    // Those of them `player` has while the enchant is on.
    static std::vector<uint32> WantedAuras(Player const* player, Definition const& definition)
    {
        std::vector<uint32> auras{ definition.aura };
        for (ClauseAura const& clauseAura : definition.clauseAuras)
            if (IsClauseAuraOn(player, definition, clauseAura))
                auras.push_back(clauseAura.aura);

        return auras;
    }

    static bool AddMissingAuras(Player* player, std::vector<uint32> const& auras)
    {
        bool changed = false;
        for (uint32 aura : auras)
        {
            if (player->HasAura(aura))
                continue;

            player->AddAura(aura, player);
            changed = true;
        }

        return changed;
    }

    bool SetEnchants(Player* player, std::span<Definition const* const> on)
    {
        std::vector<uint32> wanted;
        for (Definition const* definition : on)
        {
            std::vector<uint32> const auras = WantedAuras(player, *definition);
            wanted.insert(wanted.end(), auras.begin(), auras.end());
        }

        bool changed = false;
        for (Definition const& definition : Definitions)
        {
            for (uint32 aura : EnchantAuras(definition))
            {
                if (std::find(wanted.begin(), wanted.end(), aura) != wanted.end() || !player->HasAura(aura))
                    continue;

                player->RemoveAurasDueToSpell(aura);
                changed = true;
            }
        }

        if (SetTaughtSpells(player, on))
        {
            changed = true;
            player->AutoUnequipOffhandIfNeed();     // without Hoplite's spell the shield leaves a polearm
        }

        if (AddMissingAuras(player, wanted))
            changed = true;

        FormGate::Sync(player);     // a respec or a build change can turn a form's clause on or off in the form
        FormGate::EndLostForms(player);     // here only: spells, talents and enchants are all in place
        return changed;
    }

    void ForceEnchant(Player* actor, Definition const& definition)
    {
        // Nothing to remove: the actor keeps the enchants forced before.
        ApplyTaughtChange(actor, ChangeTaught(definition.taughtSpells, {},
            [actor](uint32 spell) { return actor->HasSpell(spell); }, [](uint32) { return false; }));
        AddMissingAuras(actor, WantedAuras(actor, definition));
    }

    bool SyncFocusAuras(Player* player)
    {
        bool changed = false;
        for (Definition const& definition : Definitions)
        {
            for (ClauseAura const& clauseAura : definition.clauseAuras)
            {
                if (!NeedsFocus(definition.clauses[clauseAura.clause - 1]) || !player->HasAura(definition.aura))
                    continue;

                if (IsClauseAuraOn(player, definition, clauseAura))
                    changed = AddMissingAuras(player, { clauseAura.aura }) || changed;
                else if (player->HasAura(clauseAura.aura))
                {
                    player->RemoveAurasDueToSpell(clauseAura.aura);
                    changed = true;
                }
            }
        }

        return changed;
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
