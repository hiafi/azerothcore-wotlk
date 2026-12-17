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

#ifndef AZEROTHCORE_SAVED_BUILDS_H
#define AZEROTHCORE_SAVED_BUILDS_H

// Custom: Class Advancement UI H5, saved builds (.agents/plans/classless-ui/h5-census/H5-BUILD-SPEC.md, rulings
// 151-161, decisions 162A-168A, marked `H5 ruling 16xA`). The pure rules: names, the
// count, the swap / delete checks, the blob formats of the character_saved_build row, the BL message, the glyph fit and
// the load's fixpoint loop. They take plain values, so they are unit tested without a Player
// (src/test/server/game/Entities/SavedBuildsTest.cpp). The Player side is src/server/scripts/Custom/
// custom_saved_builds.cpp.

#include "Define.h"
#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace SavedBuilds
{
    constexpr std::size_t MAX_BUILDS = 5;            // 153A
    constexpr std::size_t MAX_NAME_BYTES = 24;
    constexpr uint32 MAX_BUILD_ID = 255;             // ids 1-255, never reused while the row lives
    constexpr std::size_t GLYPH_SLOTS = 6;           // MAX_GLYPH_SLOT_INDEX
    constexpr uint32 MAX_BUTTONS = 144;              // MAX_ACTION_BUTTONS
    constexpr uint32 MAX_BUTTON_ACTION = 0x00FFFFFF; // ACTION_BUTTON_ACTION's 24 bits
    constexpr uint32 MAX_TALENT_RANKS = 5;           // MAX_TALENT_RANK

    // H5 ruling 164A: the "Change Build" cast (the spell's CastingTimeIndex 6, as stock Activate Spec), told to the
    // client in CFG. The cast time itself is the spell's (apps/dbc-tools/source/world/saved_builds.py).
    constexpr uint32 CAST_MS = 5000;

    // H5 ruling 162A: every player character starts with one build of this name, holding whatever the live group holds.
    constexpr std::string_view FIRST_BUILD_NAME = "Build 1";

    // H5 ruling 168A: the name a converted second talent group is saved under (made unique with " 2", " 3", ...).
    constexpr std::string_view CONVERTED_BUILD_NAME = "Second Spec";

    // BR codes (the CBLD protocol, custom_saved_builds.cpp).
    enum class Code : uint8
    {
        Ok              = 0,
        InCombat        = 1,
        BossDead        = 2,    // inside a dungeon or raid whose first boss died (154A)
        Battleground    = 3,    // H5 ruling 167A: a battleground or arena match in progress
        Dead            = 4,
        Limit           = 5,    // 153A
        Unknown         = 6,
        BadName         = 7,
        DuplicateName   = 8,
        AlreadyOn       = 9,
        DeleteActive    = 10,   // H5 ruling 165A: the build on cannot be deleted (swap first)
        CastFailed      = 11,
        NoGearSet       = 12,
        Interrupted     = 13,
        Disabled        = 14,
        DeleteLast      = 15,   // H5 ruling 165A: the last build cannot be deleted
        Mounted         = 16,   // on a flight path or flying (stock Activate Spec fails; a ground mount dismounts)
        Damaged         = 17,   // the build's row has a column that does not parse (kept as read for a GM to repair)
        NotActive       = 18,   // Class Advancement UI H6 (208A): only the build on can be reset
        Casting         = 19,   // H6 review L3: a reset or a talent removal while a spell is being cast
        Busy            = 20,
        Malformed       = 21,
        // Classless UI H4, the CMYS enchant slots (MysticEnchants.h); 1-4, 16, 20 and 21 above mean the same there.
        NotInLibrary    = 30,   // the account has not learned the enchant on this realm
        SlotLocked      = 31,   // 181: the slot opens at a higher level
        BadSlot         = 32,   // not a slot number (1-6)
        AlreadySlotted  = 33,   // H4 ruling 207A: the same enchant in another slot of the build
        EnchantsOff     = 34,   // Custom.MysticEnchants.Enable is 0, or not the Classless realm
    };

    // RST reasons (156): why a saved build could not load whole and was reset.
    enum class ResetReason : uint8
    {
        TalentChanged   = 1,    // a talent is gone or changed (data, tree rules)
        AbilityGone     = 2,    // a bought ability is no longer in the table
        OverBudget      = 3,    // ability point cost or a category cap over the budget
        LevelTooLow     = 4,    // the build needs more talent points or a higher level than the character has
    };

    struct TalentRank
    {
        uint32 talent = 0;      // Talent.dbc id
        uint32 rank = 0;        // 1-based

        bool operator==(TalentRank const&) const = default;
    };

    struct ActionEntry
    {
        uint32 button = 0;
        uint32 action = 0;
        uint32 type = 0;

        bool operator==(ActionEntry const&) const = default;
    };

    using Glyphs = std::array<uint32, GLYPH_SLOTS>;

    // What a build holds (151A, 161A). A Hero has purchases and a focus, a stock class glyphs.
    struct BuildData
    {
        std::vector<TalentRank> talents;
        std::vector<uint32> purchases;  // one member spell per H3 purchase, in learn order
        std::vector<ActionEntry> actions;
        uint8 focus = 0;                // Hero::StatFocus id, 0 = never picked (reads Strength, 99C)
        Glyphs glyphs{};
        std::string enchants;           // H4 (183A): the build's enchant slots, "<id>,..." (MysticEnchants.h)
    };

    // The four text columns of a character_saved_build row, as stored.
    struct RawColumns
    {
        std::string talents;
        std::string purchases;
        std::string actions;
        std::string glyphs;
    };

    // One character_saved_build row. The active row's data is not authoritative: the build on is the live talent group,
    // and its row is written only when it is swapped out. Its enchants are the exception: they have no stock table, so
    // the active row's column is their only copy, written at every slot change (H4).
    struct Build
    {
        uint8 id = 0;
        uint8 sortOrder = 0;
        std::string name;
        bool active = false;
        BuildData data;
        std::string equipmentSet;       // an Equipment Manager set name, empty = none (157A)
        // A row with a text column that did not parse: its four text columns as read. The build is refused (Damaged)
        // and its row is written back with these texts, never with an empty build, until a GM repairs it.
        std::optional<RawColumns> damaged;
    };

    // ---- lookups ----

    inline Build const* FindBuild(std::span<Build const> builds, uint32 id)
    {
        auto itr = std::find_if(builds.begin(), builds.end(), [id](Build const& build) { return build.id == id; });
        return itr != builds.end() ? &*itr : nullptr;
    }

    inline Build const* ActiveBuild(std::span<Build const> builds)
    {
        auto itr = std::find_if(builds.begin(), builds.end(), [](Build const& build) { return build.active; });
        return itr != builds.end() ? &*itr : nullptr;
    }

    // Exactly one active build: the first active row stays active, the rest are cleared; with none, the first row.
    // Returns whether anything changed. Sorts by (sortOrder, id), the saved order.
    inline bool Normalize(std::vector<Build>& builds)
    {
        std::sort(builds.begin(), builds.end(), [](Build const& a, Build const& b)
        {
            return a.sortOrder != b.sortOrder ? a.sortOrder < b.sortOrder : a.id < b.id;
        });

        bool changed = false;
        bool seen = false;
        for (Build& build : builds)
        {
            if (build.active && seen)
            {
                build.active = false;
                changed = true;
            }

            seen = seen || build.active;
        }

        if (!seen && !builds.empty())
        {
            builds.front().active = true;
            changed = true;
        }

        return changed;
    }

    // The lowest id no row holds, 0 when all 255 are taken.
    inline uint8 NextBuildId(std::span<Build const> builds)
    {
        for (uint32 id = 1; id <= MAX_BUILD_ID; ++id)
            if (!FindBuild(builds, id))
                return uint8(id);

        return 0;
    }

    // After the last row in the saved order (capped at 255).
    inline uint8 NextSortOrder(std::span<Build const> builds)
    {
        uint32 last = 0;
        for (Build const& build : builds)
            last = std::max<uint32>(last, build.sortOrder);

        return uint8(std::min<uint32>(last + 1, 255));
    }

    // ---- names ----

    // Leading and trailing spaces and tabs removed.
    inline std::string_view TrimName(std::string_view name)
    {
        std::size_t const first = name.find_first_not_of(" \t");
        if (first == std::string_view::npos)
            return {};

        std::size_t const last = name.find_last_not_of(" \t");
        return name.substr(first, last - first + 1);
    }

    // 1-24 bytes, no control characters and none of `; : , |` (the protocol's separators, and `|` starts a FontString
    // escape). Bytes 0x80 and up (UTF-8) are allowed.
    inline bool IsValidName(std::string_view trimmed)
    {
        if (trimmed.empty() || trimmed.size() > MAX_NAME_BYTES)
            return false;

        return std::none_of(trimmed.begin(), trimmed.end(), [](char c)
        {
            unsigned char const byte = static_cast<unsigned char>(c);
            return byte < 0x20 || byte == 0x7F || c == ';' || c == ':' || c == ',' || c == '|';
        });
    }

    // Case-insensitive for ASCII letters, byte for byte otherwise.
    inline bool SameName(std::string_view a, std::string_view b)
    {
        auto const lower = [](char c) { return c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c; };
        return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(),
            [&](char x, char y) { return lower(x) == lower(y); });
    }

    // A new or renamed build's name: Ok with the trimmed name in `out`, BadName or DuplicateName. `exceptId` is the
    // build being renamed (its own name is no duplicate), 0 for a new build.
    inline Code CheckName(std::string_view raw, std::span<Build const> builds, uint32 exceptId, std::string& out)
    {
        std::string_view const trimmed = TrimName(raw);
        if (!IsValidName(trimmed))
            return Code::BadName;

        for (Build const& build : builds)
            if (build.id != exceptId && SameName(build.name, trimmed))
                return Code::DuplicateName;

        out = std::string(trimmed);
        return Code::Ok;
    }

    // `base`, else "base 2", "base 3", ... (trimmed to fit 24 bytes), the first no build holds.
    inline std::string UniqueName(std::string_view base, std::span<Build const> builds)
    {
        auto const taken = [&](std::string_view name)
        {
            return std::any_of(builds.begin(), builds.end(), [&](Build const& b) { return SameName(b.name, name); });
        };

        std::string name(base.substr(0, MAX_NAME_BYTES));
        for (uint32 n = 2; taken(name) && n <= MAX_BUILD_ID + 1; ++n)
        {
            std::string const suffix = ' ' + std::to_string(n);
            name = std::string(base.substr(0, MAX_NAME_BYTES - suffix.size())) + suffix;
        }

        return name;
    }

    // ---- the checks ----

    // NEW: 153A, 5 builds.
    constexpr Code CheckNew(std::size_t count)
    {
        return count >= MAX_BUILDS ? Code::Limit : Code::Ok;
    }

    // H5 ruling 168A: a converted second talent group is kept as a build only while a slot is free; otherwise it is
    // dropped and the player told which talents were lost.
    constexpr bool KeepsConvertedGroup(std::size_t count)
    {
        return CheckNew(count) == Code::Ok;
    }

    // DELETE (H5 ruling 165A: anywhere, in combat too; never the build on, never the last build). A delete waits while
    // a load is pending (the cast's target must stay).
    inline Code CheckDelete(std::span<Build const> builds, uint32 id, bool loadPending)
    {
        Build const* build = FindBuild(builds, id);
        if (!build)
            return Code::Unknown;

        if (builds.size() <= 1)
            return Code::DeleteLast;

        if (build->active)
            return Code::DeleteActive;

        if (loadPending)
            return Code::Busy;

        return Code::Ok;
    }

    // What LOAD and the cast's OnCheckCast look at (154A), as plain values.
    struct SwapState
    {
        bool enabled = true;            // Custom.SavedBuilds.Enable
        bool targetExists = false;
        bool targetActive = false;
        bool loadPending = false;       // another load is pending (LOAD only; the cast's own check passes false)
        bool teleportingFar = false;    // SaveToDB would only queue: refused like a busy request
        bool alive = true;
        bool inCombat = false;
        bool battlegroundRunning = false;
        bool bossDead = false;          // a dungeon or raid with a completed encounter
        bool targetDamaged = false;     // the target row did not parse
        bool flying = false;            // on a flight path, or in the air (a ground mount is dismounted instead)
    };

    // H5 ruling 167A: a running battleground or arena match refuses; the waiting room does not (stock dual spec rule).
    constexpr Code CheckSwap(SwapState const& state)
    {
        if (!state.enabled)
            return Code::Disabled;

        if (!state.targetExists)
            return Code::Unknown;

        if (state.targetActive)
            return Code::AlreadyOn;

        if (state.targetDamaged)
            return Code::Damaged;

        if (state.loadPending || state.teleportingFar)
            return Code::Busy;

        if (!state.alive)
            return Code::Dead;

        if (state.inCombat)
            return Code::InCombat;

        if (state.flying)
            return Code::Mounted;

        if (state.battlegroundRunning)
            return Code::Battleground;

        if (state.bossDead)
            return Code::BossDead;

        return Code::Ok;
    }

    // What an edit of the build on looks at (H4, 183A: the enchant slots): the swap rules of 154A without a target or a
    // cast. Free, so nothing is spent; a load in progress or a far teleport is busy.
    struct EditState
    {
        bool loadPending = false;
        bool teleportingFar = false;
        bool alive = true;
        bool inCombat = false;
        bool flying = false;
        bool battlegroundRunning = false;
        bool bossDead = false;
    };

    // The sibling of CheckSwap, in the same order.
    constexpr Code CheckEdit(EditState const& state)
    {
        if (state.loadPending || state.teleportingFar)
            return Code::Busy;

        if (!state.alive)
            return Code::Dead;

        if (state.inCombat)
            return Code::InCombat;

        if (state.flying)
            return Code::Mounted;

        if (state.battlegroundRunning)
            return Code::Battleground;

        if (state.bossDead)
            return Code::BossDead;

        return Code::Ok;
    }

    // ---- 156: why a build could not load whole ----

    // `levelTooLow`: the build's talent ranks exceed the character's talent points, or an ability is above its level;
    // `talentChanged`: a talent entry is gone or no longer valid; `abilityGone`: a purchase spell left the table. Else
    // the leftovers failed the cost or cap rules.
    constexpr ResetReason PickResetReason(bool levelTooLow, bool talentChanged, bool abilityGone)
    {
        if (levelTooLow)
            return ResetReason::LevelTooLow;

        if (talentChanged)
            return ResetReason::TalentChanged;

        if (abilityGone)
            return ResetReason::AbilityGone;

        return ResetReason::OverBudget;
    }

    constexpr uint32 TalentRankTotal(std::span<TalentRank const> talents)
    {
        uint32 total = 0;
        for (TalentRank const& talent : talents)
            total += talent.rank;

        return total;
    }

    // ---- the load's fixpoint loop ----

    struct Leftovers
    {
        std::vector<TalentRank> talents;
        std::vector<uint32> purchases;

        [[nodiscard]] bool empty() const { return talents.empty() && purchases.empty(); }
    };

    // Talents (sorted by tab, row, column by the caller) and purchases (in saved order) need each other: a talent
    // ability needs its tree's 2N points, a Mage talent can depend on a bought talent ability. Each pass learns every
    // talent `learnTalent(talent)` now accepts, then buys every purchase `buyPurchase(spell)` now accepts; the passes
    // repeat until one makes no progress. What is left could not load (156).
    template <typename LearnTalent, typename BuyPurchase>
    Leftovers LoadFixpoint(std::vector<TalentRank> talents, std::vector<uint32> purchases, LearnTalent&& learnTalent,
                           BuyPurchase&& buyPurchase)
    {
        bool progress = true;
        while (progress && (!talents.empty() || !purchases.empty()))
        {
            progress = false;
            std::erase_if(talents, [&](TalentRank const& talent)
            {
                bool const learned = learnTalent(talent);
                progress = progress || learned;
                return learned;
            });

            std::erase_if(purchases, [&](uint32 spell)
            {
                bool const bought = buyPurchase(spell);
                progress = progress || bought;
                return bought;
            });
        }

        return { std::move(talents), std::move(purchases) };
    }

    // ---- glyphs (161A, H5 ruling 166A) ----

    // The level a glyph socket opens at (Spell::EffectApplyGlyph): 0 and 1 at 15, 3 at 30, 2 at 50, 4 at 70, 5 at 80.
    constexpr uint8 GlyphSocketLevel(std::size_t slot)
    {
        switch (slot)
        {
            case 0:
            case 1:
                return 15;
            case 2:
                return 50;
            case 3:
                return 30;
            case 4:
                return 70;
            case 5:
                return 80;
            default:
                return 255;
        }
    }

    // Which of a build's glyphs load: the socket is open at `level`, `fits(slot, glyph)` (the glyph exists and its type
    // matches the slot's) and no earlier slot holds the same glyph (SPELL_FAILED_UNIQUE_GLYPH). H5 ruling 166A: a glyph
    // that does not fit is left out (reported), the rest load; it never resets the build.
    struct GlyphFit
    {
        Glyphs load{};                  // 0 for an empty or dropped slot
        std::vector<uint32> dropped;    // the glyphs left out, in slot order
    };

    template <typename Fits>
    GlyphFit FitGlyphs(Glyphs const& glyphs, uint8 level, Fits&& fits)
    {
        GlyphFit fit;
        for (std::size_t slot = 0; slot < GLYPH_SLOTS; ++slot)
        {
            uint32 const glyph = glyphs[slot];
            if (!glyph)
                continue;

            bool const duplicate = std::find(fit.load.begin(), fit.load.end(), glyph) != fit.load.end();
            if (level < GlyphSocketLevel(slot) || duplicate || !fits(slot, glyph))
                fit.dropped.push_back(glyph);
            else
                fit.load[slot] = glyph;
        }

        return fit;
    }

    // ---- blob formats (the character_saved_build text columns) ----

    inline std::optional<uint32> ParseNumber(std::string_view text)
    {
        uint32 value = 0;
        auto const [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
        if (text.empty() || error != std::errc() || end != text.data() + text.size())
            return std::nullopt;

        return value;
    }

    // Splits on `separator`; an empty text has no items.
    inline std::vector<std::string_view> SplitItems(std::string_view text, char separator)
    {
        std::vector<std::string_view> items;
        if (text.empty())
            return items;

        std::size_t start = 0;
        while (true)
        {
            std::size_t const end = text.find(separator, start);
            items.push_back(text.substr(start, end == std::string_view::npos ? std::string_view::npos : end - start));
            if (end == std::string_view::npos)
                break;

            start = end + 1;
        }

        return items;
    }

    // "<talentId>:<rank>,..." (rank 1-5).
    inline std::string SerializeTalents(std::span<TalentRank const> talents)
    {
        std::string text;
        for (TalentRank const& talent : talents)
        {
            if (!text.empty())
                text += ',';

            text += std::to_string(talent.talent) + ':' + std::to_string(talent.rank);
        }

        return text;
    }

    inline std::optional<std::vector<TalentRank>> ParseTalents(std::string_view text)
    {
        std::vector<TalentRank> talents;
        for (std::string_view item : SplitItems(text, ','))
        {
            std::vector<std::string_view> const parts = SplitItems(item, ':');
            if (parts.size() != 2)
                return std::nullopt;

            std::optional<uint32> const talent = ParseNumber(parts[0]);
            std::optional<uint32> const rank = ParseNumber(parts[1]);
            if (!talent || !*talent || !rank || *rank < 1 || *rank > MAX_TALENT_RANKS)
                return std::nullopt;

            talents.push_back({ *talent, *rank });
        }

        return talents;
    }

    // "<spellId>,..." in learn order.
    inline std::string SerializePurchases(std::span<uint32 const> purchases)
    {
        std::string text;
        for (uint32 spell : purchases)
        {
            if (!text.empty())
                text += ',';

            text += std::to_string(spell);
        }

        return text;
    }

    inline std::optional<std::vector<uint32>> ParsePurchases(std::string_view text)
    {
        std::vector<uint32> purchases;
        for (std::string_view item : SplitItems(text, ','))
        {
            std::optional<uint32> const spell = ParseNumber(item);
            if (!spell || !*spell)
                return std::nullopt;

            purchases.push_back(*spell);
        }

        return purchases;
    }

    // "<button>:<action>:<type>,..." (button < 144, action 24 bits, type a byte).
    inline std::string SerializeActions(std::span<ActionEntry const> actions)
    {
        std::string text;
        for (ActionEntry const& action : actions)
        {
            if (!text.empty())
                text += ',';

            text += std::to_string(action.button) + ':' + std::to_string(action.action) + ':' +
                std::to_string(action.type);
        }

        return text;
    }

    inline std::optional<std::vector<ActionEntry>> ParseActions(std::string_view text)
    {
        std::vector<ActionEntry> actions;
        for (std::string_view item : SplitItems(text, ','))
        {
            std::vector<std::string_view> const parts = SplitItems(item, ':');
            if (parts.size() != 3)
                return std::nullopt;

            std::optional<uint32> const button = ParseNumber(parts[0]);
            std::optional<uint32> const action = ParseNumber(parts[1]);
            std::optional<uint32> const type = ParseNumber(parts[2]);
            if (!button || *button >= MAX_BUTTONS || !action || *action > MAX_BUTTON_ACTION || !type || *type > 0xFF)
                return std::nullopt;

            actions.push_back({ *button, *action, *type });
        }

        return actions;
    }

    // "a,b,c,d,e,f": always six GlyphProperties ids, 0 for an empty slot.
    inline std::string SerializeGlyphs(Glyphs const& glyphs)
    {
        std::string text;
        for (std::size_t slot = 0; slot < GLYPH_SLOTS; ++slot)
        {
            if (slot)
                text += ',';

            text += std::to_string(glyphs[slot]);
        }

        return text;
    }

    // An empty text is six empty slots (a row written before any glyph); anything else must hold exactly six numbers.
    inline std::optional<Glyphs> ParseGlyphs(std::string_view text)
    {
        Glyphs glyphs{};
        if (text.empty())
            return glyphs;

        std::vector<std::string_view> const items = SplitItems(text, ',');
        if (items.size() != GLYPH_SLOTS)
            return std::nullopt;

        for (std::size_t slot = 0; slot < GLYPH_SLOTS; ++slot)
        {
            std::optional<uint32> const glyph = ParseNumber(items[slot]);
            if (!glyph || *glyph > 0xFFFF)
                return std::nullopt;

            glyphs[slot] = *glyph;
        }

        return glyphs;
    }

    // The text columns into `data`: false (and `data` unchanged) when any column does not parse.
    inline bool ParseColumns(RawColumns const& raw, BuildData& data)
    {
        std::optional<std::vector<TalentRank>> talents = ParseTalents(raw.talents);
        std::optional<std::vector<uint32>> purchases = ParsePurchases(raw.purchases);
        std::optional<std::vector<ActionEntry>> actions = ParseActions(raw.actions);
        std::optional<Glyphs> const glyphs = ParseGlyphs(raw.glyphs);
        if (!talents || !purchases || !actions || !glyphs)
            return false;

        data.talents = std::move(*talents);
        data.purchases = std::move(*purchases);
        data.actions = std::move(*actions);
        data.glyphs = *glyphs;
        return true;
    }

    // ---- action bars ----

    // The buttons a load could not place (a spell unknown at that moment, e.g. a talent ability after a 156 reset) go
    // back into the build's stored bars when it is swapped out, on every slot the player left empty, so the layout is
    // not lost (sorted by button).
    inline void MergeSkippedActions(std::vector<ActionEntry>& actions, std::span<ActionEntry const> skipped)
    {
        for (ActionEntry const& entry : skipped)
            if (std::none_of(actions.begin(), actions.end(),
                [&](ActionEntry const& held) { return held.button == entry.button; }))
                actions.push_back(entry);

        std::sort(actions.begin(), actions.end(),
            [](ActionEntry const& a, ActionEntry const& b) { return a.button < b.button; });
    }

    // ---- CBLD bodies ----

    // "BL;<part>/<parts>;<activeId>;<id>:<hasGear>:<name>,..." in saved order, as many parts as `maxBody` needs; at
    // least one (an empty list still names the parts).
    inline std::vector<std::string> BuildListBodies(std::span<Build const> builds, std::size_t maxBody)
    {
        Build const* active = ActiveBuild(builds);
        std::string const activeId = std::to_string(active ? active->id : 0);
        // "BL;" + "<part>/<parts>;" (up to three digits each) + "<activeId>;"
        std::size_t const header = 3 + 3 + 1 + 3 + 1 + activeId.size() + 1;

        std::vector<std::string> payloads(1);
        for (Build const& build : builds)
        {
            std::string const item = std::to_string(build.id) + ':' + (build.equipmentSet.empty() ? '0' : '1') + ':' +
                build.name;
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
            bodies.push_back("BL;" + std::to_string(i + 1) + '/' + std::to_string(payloads.size()) + ';' + activeId +
                ';' + payloads[i]);

        return bodies;
    }
}

#endif
