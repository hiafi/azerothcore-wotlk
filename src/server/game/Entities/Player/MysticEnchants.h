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

#ifndef AZEROTHCORE_MYSTIC_ENCHANTS_H
#define AZEROTHCORE_MYSTIC_ENCHANTS_H

// Custom: Class Advancement UI H4, enchants with the Evoker pilot
// (.agents/plans/classless-ui/h4-census/H4-BUILD-SPEC.md; rulings 180B-197A, open decisions built as option A behind
// `H4 ruling 1xx`). The Classless realm only (182A).
//
// - The definitions (id, name, item, aura, per clause the talents it needs) are the world tables mystic_enchant and
//   mystic_enchant_clause, generated with the client's MysticEnchantData.lua from one table
//   (apps/dbc-tools/lib/mystic_enchants_data.py, apps/dbc-tools/write_mystic_enchants.py). Loaded here at startup.
// - The library (per account, per realm: 180B) and the slots of the build on (183A, the H5 build's enchants column)
//   are src/server/scripts/Custom/custom_mystic_enchants.cpp. A slotted enchant's aura is on the player while it is
//   active; its clauses check the aura and what they need (190A) through IsClauseActive.
// - The pure rules below take plain values, so they are unit tested without the world
//   (src/test/server/game/Entities/MysticEnchantsTest.cpp).

#include "Define.h"
#include "SavedBuilds.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

class SpellInfo;
class Unit;

namespace MysticEnchants
{
    using SavedBuilds::Code;

    constexpr std::size_t MAX_SLOTS = 6;        // 181: one per 10 levels from 30, 6 at 80
    constexpr uint8 FIRST_SLOT_LEVEL = 30;
    constexpr uint8 LEVELS_PER_SLOT = 10;
    constexpr uint32 MAX_ENCHANT_ID = 0xFFFF;   // account_mystic_enchant.enchant is a SMALLINT UNSIGNED
    constexpr std::size_t MAX_CLAUSES = 32;     // the usable clause mask is 32 bits

    // The enchant ids of the library, the slots and the CMYS protocol (mystic_enchant.id).
    enum Enchant : uint32
    {
        ENCHANT_EVOKER = 1,
    };

    // The Evoker's clauses (1-based, the order of the definitions and of the mask bits).
    enum EvokerClause : uint8
    {
        EVOKER_CLAUSE_PROC_CHANCE = 1,  // +15% chance to trigger Missile Barrage and Brain Freeze (198B)
        EVOKER_CLAUSE_CRIT        = 2,  // Fireball cast with Brain Freeze: a crit stack (H4 ruling 199A, 200A)
        EVOKER_CLAUSE_HASTE       = 3,  // Arcane Missiles cast with Missile Barrage: a haste stack (188A)
    };

    // apps/dbc-tools/source/world/mystic_enchants.py (ids.yaml reservation mystic_enchants).
    enum MysticEnchantSpells : uint32
    {
        SPELL_EVOKER_AURA           = 222220,   // the slotted enchant: hidden passive, EFFECT_0 = proc bonus percent
        SPELL_EVOKER_CRIT           = 222221,   // +2% critical strike chance per stack, 15 s, 5 stacks
        SPELL_EVOKER_HASTE          = 222222,   // +2% haste per stack, 15 s, 5 stacks
        SPELL_MYSTIC_SCROLL         = 222223,   // the scroll's use: teaches the account its enchant
        SPELL_MISSILE_BARRAGE_R1    = 44404,    // the talents the Evoker's first clause raises
        SPELL_BRAIN_FREEZE_R1       = 44546,
    };

    // Slot numbers are 1-based in the protocol and in these rules (slot 1 opens at 30, slot 6 at 80).
    using Slots = std::array<uint32, MAX_SLOTS>;

    // ---- slots by level (181) ----

    // 0 below level 30, then one per 10 levels: 1 at 30, 4 at 60, 5 at 70, 6 at 80.
    constexpr uint8 SlotCount(uint8 level)
    {
        if (level < FIRST_SLOT_LEVEL)
            return 0;

        return uint8(std::min<uint32>(MAX_SLOTS, (level - FIRST_SLOT_LEVEL) / LEVELS_PER_SLOT + 1));
    }

    // The level slot `slot` (1-6) opens at.
    constexpr uint8 SlotUnlockLevel(std::size_t slot)
    {
        return uint8(FIRST_SLOT_LEVEL + (slot - 1) * LEVELS_PER_SLOT);
    }

    // The level the next slot opens at, 0 when all six are open (the CFG message).
    constexpr uint8 NextUnlockLevel(uint8 level)
    {
        uint8 const open = SlotCount(level);
        return open >= MAX_SLOTS ? 0 : SlotUnlockLevel(open + 1);
    }

    // ---- the build's slots text: "<id>,<id>,0,..." ----

    // One entry per slot, 0 = empty. An empty text (a build saved before H4) is six empty slots; fewer than six
    // entries leave the rest empty; more than six, an id over 65535 or anything not a number does not parse.
    inline std::optional<Slots> ParseSlots(std::string_view text)
    {
        Slots slots{};
        std::vector<std::string_view> const items = SavedBuilds::SplitItems(text, ',');
        if (items.size() > MAX_SLOTS)
            return std::nullopt;

        for (std::size_t slot = 0; slot < items.size(); ++slot)
        {
            std::optional<uint32> const id = SavedBuilds::ParseNumber(items[slot]);
            if (!id || *id > MAX_ENCHANT_ID)
                return std::nullopt;

            slots[slot] = *id;
        }

        return slots;
    }

    // Always six entries.
    inline std::string SerializeSlots(Slots const& slots)
    {
        std::string text;
        for (std::size_t slot = 0; slot < MAX_SLOTS; ++slot)
        {
            if (slot)
                text += ',';

            text += std::to_string(slots[slot]);
        }

        return text;
    }

    // ---- the slot rules (197A, 207A) ----

    // H4 ruling 207A: the same enchant in another slot of the build (the slot being changed does not count).
    inline bool SlottedElsewhere(Slots const& slots, std::size_t slot, uint32 id)
    {
        for (std::size_t other = 1; other <= MAX_SLOTS; ++other)
            if (other != slot && slots[other - 1] == id)
                return true;

        return false;
    }

    // SLOT;<slot>;<id>, after the edit rules (SavedBuilds::CheckEdit). 197A: any library enchant fits any open slot,
    // whether or not the character can use its clauses. Slotting an enchant into the slot that already holds it is Ok.
    constexpr Code CheckSlot(Slots const& slots, uint32 slot, uint32 id, uint8 level, bool inLibrary)
    {
        if (slot < 1 || slot > MAX_SLOTS)
            return Code::BadSlot;

        if (!id || !inLibrary)
            return Code::NotInLibrary;

        if (slot > SlotCount(level))
            return Code::SlotLocked;

        for (std::size_t other = 1; other <= MAX_SLOTS; ++other)
            if (other != slot && slots[other - 1] == id)
                return Code::AlreadySlotted;

        return Code::Ok;
    }

    // UNSLOT;<slot>: any slot may be emptied, a locked one too (it keeps its entry until the level is reached).
    constexpr Code CheckUnslot(uint32 slot)
    {
        return slot < 1 || slot > MAX_SLOTS ? Code::BadSlot : Code::Ok;
    }

    // The enchants that are on: the open slots' ids (a slot beyond the level's count is kept but inactive), each once,
    // that `inLibrary(id)` accepts (an enchant a GM unlearned stays in the text but is off), in slot order.
    template <typename InLibrary>
    std::vector<uint32> ActiveEnchants(Slots const& slots, uint8 level, InLibrary&& inLibrary)
    {
        std::vector<uint32> active;
        uint8 const open = SlotCount(level);
        for (std::size_t slot = 0; slot < open; ++slot)
        {
            uint32 const id = slots[slot];
            if (id && inLibrary(id) && std::find(active.begin(), active.end(), id) == active.end())
                active.push_back(id);
        }

        return active;
    }

    // ---- clauses (190A, 197A) ----

    // The usable clause mask (bit 0 = clause 1): a clause is usable when it needs nothing, or when the character owns
    // any rank of any spell it names (`owns(firstRankSpell)`). The same mask colors the client's tooltip (LIB) and
    // gates the effects (IsClauseActive).
    template <typename Owns>
    uint32 ClauseMask(std::span<std::vector<uint32> const> clauses, Owns&& owns)
    {
        uint32 mask = 0;
        for (std::size_t clause = 0; clause < clauses.size() && clause < MAX_CLAUSES; ++clause)
        {
            std::vector<uint32> const& needs = clauses[clause];
            if (needs.empty() || std::any_of(needs.begin(), needs.end(), owns))
                mask |= 1u << clause;
        }

        return mask;
    }

    constexpr bool HasClause(uint32 mask, uint8 clause)
    {
        return clause >= 1 && clause <= MAX_CLAUSES && (mask & (1u << (clause - 1)));
    }

    // ---- the proc chance bonus (186A; H4 ruling 198B ruled 15%) ----

    // An enchant's "+N% chance to trigger" multiplies the chance like Proc Chance does: listed x (1 + Proc Chance) x
    // (1 + N/100). A negative N counts as 0.
    constexpr float ProcChanceMultiplier(int32 bonusPct)
    {
        return 1.0f + float(std::max<int32>(bonusPct, 0)) / 100.0f;
    }

    // ---- CMYS bodies ----

    // "LIB;<part>/<parts>;<id>:<mask>,..." as many parts as `maxBody` needs; at least one (an empty library still names
    // its parts).
    inline std::vector<std::string> LibraryBodies(std::span<std::pair<uint32, uint32> const> entries,
                                                  std::size_t maxBody)
    {
        // "LIB;" + "<part>/<parts>;" (up to three digits each)
        std::size_t const header = 4 + 3 + 1 + 3 + 1;
        std::vector<std::string> payloads(1);
        for (auto const& [id, mask] : entries)
        {
            std::string const item = std::to_string(id) + ':' + std::to_string(mask);
            std::string& current = payloads.back();
            if (!current.empty() && header + current.size() + 1 + item.size() > maxBody)
                payloads.push_back(item);
            else
            {
                if (!current.empty())
                    current += ',';

                current += item;
            }
        }

        std::vector<std::string> bodies;
        for (std::size_t i = 0; i < payloads.size(); ++i)
            bodies.push_back("LIB;" + std::to_string(i + 1) + '/' + std::to_string(payloads.size()) + ';' +
                payloads[i]);

        return bodies;
    }

    // ---- the world side (MysticEnchants.cpp) ----

    struct Definition
    {
        uint32 id = 0;
        std::string name;
        uint32 item = 0;                            // the scroll that teaches it
        uint32 aura = 0;                            // on the player while the enchant is slotted and on
        std::vector<std::vector<uint32>> clauses;   // per clause, the first-rank spells any one of which it needs
    };

    // Reads mystic_enchant and mystic_enchant_clause (world thread, at startup); afterwards read-only.
    void LoadDefinitions();

    Definition const* FindDefinition(uint32 id);
    Definition const* FindDefinitionByItem(uint32 item);
    std::vector<Definition> const& AllDefinitions();

    // Whether the unit owns any rank of `firstRankSpell`: its aura (a passive talent rank is never in the spell map,
    // custom-spells.md), or for a player a learned rank.
    bool OwnsAnyRank(Unit const* unit, uint32 firstRankSpell);

    // The clauses `unit` can use, by what it owns now.
    uint32 UsableClauseMask(Unit const* unit, Definition const& definition);

    // 190A: the clause works for `unit`: the enchant's aura is on it and it owns what the clause names.
    bool IsClauseActive(Unit const* unit, uint32 enchantId, uint8 clause);

    // Aura::CalcProcChance: the enchant bonus on the roll of `procAura` (a Missile Barrage or Brain Freeze talent rank
    // under the Evoker's first clause), 1 otherwise. The percent is the Evoker aura's EFFECT_0.
    float ProcChanceBonusMultiplier(Unit const* caster, SpellInfo const* procAura);

    // spell_mage.cpp: a Fireball that spent Brain Freeze (clause 2), Arcane Missiles that spent Missile Barrage
    // (clause 3). Each adds a stack of its buff when the clause is active.
    void OnBrainFreezeFireball(Unit* caster);
    void OnMissileBarrageMissiles(Unit* caster);
}

#endif
