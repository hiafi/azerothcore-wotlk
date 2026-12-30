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
// `H4 ruling 1xx`), and the system of the classless enchants P1 (.agents/plans/classless-fusions/census-p1/
// SYSTEM-DESIGN.md). The Classless realm only (182A). Each P1 pilot has its own Enchant<Pilot>.{h,cpp} next to this
// file and its scripts in src/server/scripts/Custom/custom_enchant_<pilot>.cpp.
//
// - The definitions (id, name, item, aura, per clause what it needs and its own aura, the spells the enchant adds) are
//   the world tables mystic_enchant, mystic_enchant_clause, mystic_enchant_clause_aura and mystic_enchant_spell,
//   generated with the client's MysticEnchantData.lua from one table (apps/dbc-tools/lib/mystic_enchants_data.py,
//   apps/dbc-tools/write_mystic_enchants.py). Loaded here at startup.
// - The library (per account, per realm: 180B) and the slots of the build on (183A, the H5 build's enchants column)
//   are src/server/scripts/Custom/custom_mystic_enchants.cpp. While an enchant is on, its aura and its clause auras
//   are on the player and the player knows its taught spells (temporary, never saved); its clauses check the aura and
//   what they need (190A) through IsClauseActive.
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
#include <unordered_map>
#include <utility>
#include <vector>

class Player;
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
        ENCHANT_EVOKER              = 1,
        // Classless enchants P1 (apps/dbc-tools/lib/mystic_enchants_p1/)
        ENCHANT_PURE_SHADOW         = 2,
        ENCHANT_DEEPENING_SHADOW    = 3,
        ENCHANT_PIERCING_SHADOW     = 4,
        ENCHANT_QUICKENED_FURY      = 5,
        ENCHANT_FROZEN_CHAOS        = 6,
        ENCHANT_ARUGAL              = 7,
        ENCHANT_HARBINGER           = 8,
        ENCHANT_ICE_LASH            = 9,
        ENCHANT_ATONEMENT           = 10,
        // Classless enchants W1 (apps/dbc-tools/lib/mystic_enchants_w1/): ten caster enchants, then the eight spell
        // amplifiers
        ENCHANT_MIDNIGHT_FLAMES         = 11,
        ENCHANT_HOT_HANDS               = 12,
        ENCHANT_WARDEN                  = 13,
        ENCHANT_SNOWBLIND               = 14,
        ENCHANT_FINGERS_OF_DEATH        = 15,
        ENCHANT_CONSUMED_BY_FIRE        = 16,
        ENCHANT_CONTROLLED_BURN         = 17,
        ENCHANT_FROST_BOMB              = 18,
        ENCHANT_BURNING_DARKNESS        = 19,
        ENCHANT_HARBINGER_OF_FLAME      = 20,
        ENCHANT_AMP_SHADOW_BOLT         = 21,
        ENCHANT_AMP_ARCANE_MISSILES     = 22,
        ENCHANT_AMP_FROSTBOLT           = 23,
        ENCHANT_AMP_CHAOS_BOLT          = 24,
        ENCHANT_AMP_HAUNT               = 25,
        ENCHANT_AMP_WRATH               = 26,
        ENCHANT_AMP_LAVA_LASH           = 27,
        ENCHANT_AMP_SMITE               = 28,
        // Classless enchants W2 (apps/dbc-tools/lib/mystic_enchants_w2/): seven caster enchants, then the three spell
        // amplifiers
        ENCHANT_ASTRAL_BOMBER           = 29,
        ENCHANT_VERDANT_CONVERGENCE     = 30,
        ENCHANT_WINTER_SOLSTICE         = 31,
        ENCHANT_PROPHET_OF_WRATH        = 32,
        ENCHANT_TWILIGHT_PARAGON        = 33,
        ENCHANT_SOLAR_FLARE             = 34,
        ENCHANT_ENDLESS_AGONY           = 35,
        ENCHANT_AMP_ICE_LANCE           = 36,
        ENCHANT_AMP_PYROBLAST           = 37,
        ENCHANT_AMP_HOLY_FIRE           = 38,
        // Classless enchants W3 (apps/dbc-tools/lib/mystic_enchants_w3/): eight caster enchants, then the two spell
        // amplifiers
        ENCHANT_ARCANE_THUNDER_SEER     = 39,
        ENCHANT_HYDROMANCER             = 40,
        ENCHANT_ELEMENTAL_DESTRUCTION   = 41,
        ENCHANT_RIGHTEOUS_FLAMES        = 42,
        ENCHANT_HOLY_ASCENSION          = 43,
        ENCHANT_ECHOING_LIGHT           = 44,
        ENCHANT_DEMONIC_PERSISTENCE     = 45,
        ENCHANT_LEGACY_OF_THE_ARCANIST  = 46,
        ENCHANT_AMP_LIGHTNING_BOLT      = 47,
        ENCHANT_AMP_EXORCISM            = 48,
        // Classless enchants W4 (apps/dbc-tools/lib/mystic_enchants_w4/): the melee wave's batch 4, seven engines, then
        // the two epics
        ENCHANT_MASTER_OF_SHADOWS       = 49,
        ENCHANT_BLOOD_AND_GUTS          = 50,
        ENCHANT_FURY_OF_THE_TITANS      = 51,
        ENCHANT_WARRIORS_EDGE           = 52,
        ENCHANT_DRAGON_WARRIOR          = 53,
        ENCHANT_WIND_RAGER              = 54,
        ENCHANT_BLOOD_FOR_THE_BLOOD_GOD = 55,
        ENCHANT_TITANIC_MUTILATE        = 56,
        ENCHANT_FURY_FROST              = 57,
        // Classless enchants W5 (apps/dbc-tools/lib/mystic_enchants_w5/): the melee wave's batch 5 (hunters and pets),
        // six engines, then the epic
        ENCHANT_ARCANE_GUNSLINGER       = 58,
        ENCHANT_FLASHPOINT_OPERATIVE    = 59,
        ENCHANT_DARK_RANGER             = 60,
        ENCHANT_LOCUST_RANGER           = 61,
        ENCHANT_BEAST_AND_BLADE         = 62,
        ENCHANT_FIRE_WATCH              = 63,
        ENCHANT_MM_RET                  = 64,
        // Classless enchants W6 (apps/dbc-tools/lib/mystic_enchants_w6/): the melee wave's batch 6 (paladin, shaman
        // and hybrids), six engines, then the four epics
        ENCHANT_TEMPLAR_OF_FLAME        = 65,
        ENCHANT_ELEMENTAL_ASSASSIN      = 66,
        ENCHANT_KNIGHT_OF_THE_ECLIPSE   = 67,
        ENCHANT_WHITE_WALKER            = 68,
        ENCHANT_SPELL_SHREDDER          = 69,
        ENCHANT_ONE_WITH_THE_LIGHT      = 70,
        ENCHANT_LAVA_SWEEP              = 71,
        ENCHANT_STORMBORN               = 72,
        ENCHANT_MOLTEN_EARTH            = 73,
        ENCHANT_RET_ENH                 = 74,
        // Classless enchants W7 (apps/dbc-tools/lib/mystic_enchants_w7/): the tank and healer wave's batch 1, the four
        // tank engines
        ENCHANT_STORMHAMMER             = 75,
        ENCHANT_CRIMSON_CHAMPION        = 76,
        ENCHANT_CORRUPTED_BEAR_FORM     = 77,
        ENCHANT_CARNAGE_INCARNATE       = 78,
        // Classless enchants W8 (apps/dbc-tools/lib/mystic_enchants_w8/): the tank and healer wave's batch 2, five
        // healers by damage, then the two priest epics
        ENCHANT_CAUTERIZING_FLAMES      = 79,
        ENCHANT_CRYOTHERAPIST           = 80,
        ENCHANT_VAMPIRE_LORD            = 81,
        ENCHANT_GROVE_RANGER            = 82,
        ENCHANT_DARK_SURGEON            = 83,
        ENCHANT_HOLY_RADIANCE           = 84,
        ENCHANT_DOMINANT_WORD_SHIELD    = 85,
        // Classless enchants W9 (apps/dbc-tools/lib/mystic_enchants_w9/): the tank and healer wave's batch 3, four
        // Nature healer engines, then four epics
        ENCHANT_ORACLE_OF_THE_ECLIPSE   = 86,
        ENCHANT_DISCIPLE_OF_THE_TIDES   = 87,
        ENCHANT_SEED_OF_LIFE            = 88,
        ENCHANT_OVERFLOW                = 89,
        ENCHANT_LOW_TIDE                = 90,
        ENCHANT_BLOOMING_GROWTH         = 91,
        ENCHANT_MENDING_TIDE            = 92,
        ENCHANT_TIDECALLER              = 93,
        // Classless enchants W10 (apps/dbc-tools/lib/mystic_enchants_w10/): the first of the hard seven, three engines
        ENCHANT_FORBIDDEN_TECHNIQUE     = 94,
        ENCHANT_CHAMPION_OF_JUSTICE     = 95,
        ENCHANT_STEWARD_OF_ETERNITY     = 96,
        // Classless enchants W11 (apps/dbc-tools/lib/mystic_enchants_w11/): the last four of the hard seven
        ENCHANT_SERPENT_FORM            = 97,
        ENCHANT_CURSE_OF_ARUGAL         = 98,
        ENCHANT_HOPLITE                 = 99,
        ENCHANT_THERMAL_VOID            = 100,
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

    // mystic_enchant_clause.kind (apps/dbc-tools/lib/mystic_enchants_types.py KIND_*).
    enum class RequirementKind : uint8
    {
        Spell         = 0,  // any rank of the spell is owned; value = its first rank
        OffhandWeapon = 1,  // a weapon in the off hand (a shield or held item is not one); value 0
        Enchant       = 2,  // that enchant is on; value = its id
        Shield        = 3,  // a shield in the off hand, not broken or disarmed; value 0
        StatFocus     = 4,  // the Hero has that stat focus; value = its aura (Hero::FOCUS_AURAS)
        Polearm       = 5,  // a polearm in the main hand, not broken or disarmed; value 0
        ClothChest    = 6,  // a cloth chest piece, not broken; value 0
    };

    struct Requirement
    {
        RequirementKind kind = RequirementKind::Spell;
        uint32 value = 0;

        bool operator==(Requirement const&) const = default;
    };

    using RequirementGroup = std::vector<Requirement>;          // any one of them meets the group
    using ClauseRequirements = std::vector<RequirementGroup>;   // every group must be met; no group: always usable

    // `meets(requirement)` says whether the character meets one. A group with no requirement (every row of it was
    // invalid at the load) is never met, so a broken row turns its clause off, not on.
    template <typename Meets>
    bool ClauseUsable(ClauseRequirements const& groups, Meets&& meets)
    {
        return std::all_of(groups.begin(), groups.end(), [&meets](RequirementGroup const& group)
        {
            return std::any_of(group.begin(), group.end(), meets);
        });
    }

    // Whether a clause needs a stat focus (stage W8): its clause aura then follows the focus (ClauseAuraOn).
    inline bool GroupNeedsFocus(RequirementGroup const& group)
    {
        return std::any_of(group.begin(), group.end(),
            [](Requirement const& requirement) { return requirement.kind == RequirementKind::StatFocus; });
    }

    inline bool NeedsFocus(ClauseRequirements const& groups)
    {
        return std::any_of(groups.begin(), groups.end(), GroupNeedsFocus);
    }

    // Whether a clause's own aura is on while the enchant is on: always, usable or not, except that a clause that needs
    // a stat focus has it only while that focus is on (stage W8). Its other needs are not asked: nothing tells the
    // server at once when they change. A group whose rows were all invalid turns the aura off, as it does the clause.
    template <typename Meets>
    bool ClauseAuraOn(ClauseRequirements const& groups, Meets&& meets)
    {
        return std::all_of(groups.begin(), groups.end(), [&meets](RequirementGroup const& group)
        {
            if (!group.empty() && !GroupNeedsFocus(group))
                return true;

            return std::any_of(group.begin(), group.end(), meets);
        });
    }

    // The usable clause mask (bit 0 = clause 1). It colors the client's tooltip (LIB); the effects are gated by the
    // same rule (IsClauseActive).
    template <typename Meets>
    uint32 ClauseMask(std::span<ClauseRequirements const> clauses, Meets&& meets)
    {
        uint32 mask = 0;
        for (std::size_t clause = 0; clause < clauses.size() && clause < MAX_CLAUSES; ++clause)
            if (ClauseUsable(clauses[clause], meets))
                mask |= 1u << clause;

        return mask;
    }

    constexpr bool HasClause(uint32 mask, uint8 clause)
    {
        return clause >= 1 && clause <= MAX_CLAUSES && (mask & (1u << (clause - 1)));
    }

    // ---- added spells ----

    // A mystic_enchant_spell row: a spell an enchant adds.
    struct EnchantSpell
    {
        uint32 enchant = 0;
        uint32 spell = 0;
        uint32 original = 0;    // the spell it counts as, 0 = none
        bool taught = false;    // the player knows it while the enchant is on; else a helper no one knows
        uint8 classId = 0;      // taught: the class whose tab it is on
    };

    using EnchantSpellMap = std::unordered_map<uint32, EnchantSpell>;   // by spell

    // The spell `spellId` counts as: the original of an added spell, else itself.
    inline uint32 OriginalIn(EnchantSpellMap const& added, uint32 spellId)
    {
        auto const itr = added.find(spellId);
        return itr != added.end() && itr->second.original ? itr->second.original : spellId;
    }

    struct TaughtChange
    {
        std::vector<uint32> teach;
        std::vector<uint32> remove;
    };

    // What to change so that, of the spells enchants teach (`taught`), the character knows `wanted`: teach each wanted
    // one it does not know (`known(spell)`), remove each other one it knows only through an enchant
    // (`temporary(spell)`; a spell it also knows permanently stays).
    template <typename Known, typename Temporary>
    TaughtChange ChangeTaught(std::span<uint32 const> wanted, std::span<uint32 const> taught, Known&& known,
                              Temporary&& temporary)
    {
        auto const contains = [](auto const& spells, uint32 spell)
        {
            return std::find(spells.begin(), spells.end(), spell) != spells.end();
        };

        TaughtChange change;
        for (uint32 spell : taught)
            if (!contains(wanted, spell) && temporary(spell))
                change.remove.push_back(spell);

        for (uint32 spell : wanted)
            if (!known(spell) && !contains(change.teach, spell))
                change.teach.push_back(spell);

        return change;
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

    struct ClauseAura
    {
        uint8 clause = 0;   // 1-based
        uint32 aura = 0;
    };

    struct Definition
    {
        uint32 id = 0;
        std::string name;
        uint32 item = 0;                            // the scroll that teaches it
        uint32 aura = 0;                            // on the player while the enchant is slotted and on
        std::vector<ClauseRequirements> clauses;    // per clause, what it needs
        std::vector<ClauseAura> clauseAuras;        // the clauses' own auras: on while the enchant is on (ClauseAuraOn)
        std::vector<uint32> taughtSpells;           // known while the enchant is on
    };

    // Reads the mystic_enchant* tables (world thread, at startup); afterwards read-only.
    void LoadDefinitions();

    // Unit tests: these instead of the tables; empty takes them away.
    void SetDefinitionsForTest(std::vector<Definition> definitions);

    Definition const* FindDefinition(uint32 id);
    Definition const* FindDefinitionByItem(uint32 item);
    std::vector<Definition> const& AllDefinitions();

    // Whether the unit owns any rank of `firstRankSpell`: its aura (a passive talent rank is never in the spell map,
    // custom-spells.md), or for a player a learned rank.
    bool OwnsAnyRank(Unit const* unit, uint32 firstRankSpell);

    // Whether `unit` meets one requirement now.
    bool MeetsRequirement(Unit const* unit, Requirement const& requirement);

    // The clauses `unit` can use, by what it owns now.
    uint32 UsableClauseMask(Unit const* unit, Definition const& definition);

    // 190A: the clause (1-based) works for `unit`: the enchant's aura is on it and it meets what the clause needs.
    // False for a null unit. Every effect of an enchant starts with this check.
    bool IsClauseActive(Unit const* unit, uint32 enchantId, uint8 clause);

    // The spell an enchant's added spell counts as (Ice Lash: Lava Lash), any other id itself. One hash lookup; safe on
    // the map threads. For exact-id checks that must accept the added spell.
    uint32 OriginalOf(uint32 spellId);

    // A spell some enchant teaches.
    bool IsTaughtSpell(uint32 spellId);

    // Makes `on` the player's enchants: their auras, clause auras and taught spells replace every other enchant's.
    // Returns whether anything changed.
    bool SetEnchants(Player* player, std::span<Definition const* const> on);

    // Puts the clause auras that need a stat focus on or off by the focus the player has now, for the enchants that are
    // on (stage W8). Hero::ApplyFocus calls it at every focus change. Returns whether anything changed.
    bool SyncFocusAuras(Player* player);

    // The taught spells of SetEnchants alone, for the load before the spells are read (no aura may be added yet).
    bool SetTaughtSpells(Player* player, std::span<Definition const* const> on);

    // The test path (`.mystic force`, mod-dpssim's DpsSim.Enchants): turns one more enchant on for a headless actor
    // until it logs out, without the realm check (a sim runs with the Classic realm's settings), library or slots.
    void ForceEnchant(Player* actor, Definition const& definition);

    // Aura::CalcProcChance: the enchant bonus on the roll of `procAura` (a Missile Barrage or Brain Freeze talent rank
    // under the Evoker's first clause), 1 otherwise. The percent is the Evoker aura's EFFECT_0.
    float ProcChanceBonusMultiplier(Unit const* caster, SpellInfo const* procAura);

    // spell_mage.cpp: a Fireball that spent Brain Freeze (clause 2), Arcane Missiles that spent Missile Barrage
    // (clause 3). Each adds a stack of its buff when the clause is active.
    void OnBrainFreezeFireball(Unit* caster);
    void OnMissileBarrageMissiles(Unit* caster);
}

#endif
