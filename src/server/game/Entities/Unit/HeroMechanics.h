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

#ifndef __HEROMECHANICS_H
#define __HEROMECHANICS_H

#include "DatabaseEnvFwd.h"
#include "Define.h"
#include "Duration.h"
#include "Optional.h"
#include "SharedDefines.h"
#include "UnitDefines.h"
#include <algorithm>
#include <map>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

class Player;
class SpellInfo;
class Unit;
struct TalentTabEntry;

/*
 * The Classless Hero, player class 10 (Classless Hero plan, .agents/plans/classless-hero/, section 3.1). The id is the
 * empty class slot (SharedDefines.h keeps `//CLASS_UNK = 10`), so every class-indexed array already has its slot.
 * CLASSMASK_ALL_PLAYABLE stays without bit 512: that keeps random bots off the class and makes the creation table
 * loaders refuse a class 10 mask. The Hero's creation data is its own class 10 rows (playercreateinfo, actions,
 * player_class_stats) plus the classMask 0 skill rows its SkillRaceClassInfo bit 512 lets through; the ChrClasses row
 * and the class tables are dbc-tools data (apps/dbc-tools/source/world/hero_class.py). Scripts: custom_hero.cpp,
 * custom_hero_class.cpp (the class checks and resources, HC3).
 */
namespace Hero
{
    constexpr uint8 CLASS_HERO = 10;

    constexpr bool IsHeroClass(uint8 classId) { return classId == CLASS_HERO; }

    bool IsHero(Unit const* unit);

    // A player whose rune switch, IsClass(CLASS_DEATH_KNIGHT, CLASS_CONTEXT_ABILITY), is false: any class but a Death
    // Knight or a Hero. Its runes are null (or frozen, after the GM rune test), so no rune state may be read.
    bool IsRunelessPlayer(Unit const* unit);

    // The character creation gate (decision 2A): on a Classic realm only a GM account may create a Hero; on a Classless
    // realm (worldserver.conf Custom.Realm.Classless) only the Hero may be created.
    constexpr bool MayCreateCharacter(uint8 classId, bool classlessRealm, bool gameMaster)
    {
        if (classlessRealm)
            return IsHeroClass(classId);

        return !IsHeroClass(classId) || gameMaster;
    }

    // ---- HC9 (ruling 19A): the missing client DLL warning ----

    // How long after a Hero's login the server waits for CMSG_EXT_HELLO before it warns. The server offers the
    // extension when the player enters the world, and a DLL client answers once it has processed that offer, right
    // after its loading screen. The wait runs on the player's event clock, which counts only while the player is in
    // the world: the login loading screen counts (the player is added to the map before the client loads), far teleport
    // loading screens do not.
    constexpr Milliseconds CLIENT_DLL_GRACE = 30s;

    // Whether a Hero's login ends the grace without a DLL: a player with a client (not a headless session) on a server
    // that offers the extension (ClientExtensions.FamilySpellMods.Enable), whose client has not said hello. With the
    // offer off no client can say hello, so nobody is warned. Stock classes are never warned.
    constexpr bool ShouldWarnMissingClientDll(bool hero, bool hasClient, bool extensionOffered, bool saidHello)
    {
        return hero && hasClient && extensionOffered && !saidHello;
    }

    // ---- HC3: how class checks answer for a Hero (plan section 3.5, decision 8A) ----

    // The class kits the IsClass answers key on. A Hero knows a kit when it has any rank of one of the kit's key
    // spells (GetKitKeySpells, below); the rogue kit also counts every rogue energy spell (LoadRogueEnergySpells).
    enum class Kit : uint8
    {
        Rogue,          // Stealth, Pick Pocket or any rogue energy spell: energy haste, combo carry, pick pocket loot
        DruidForm,      // any druid form: the shift-out snare clear, the form crit refresh, energy haste
        Priest,         // Holy Fire: the Divine Fury pre-filter
        Paladin,        // Righteous Fury: dropped on a spec switch
        Shaman,         // Rockbiter Weapon: the totem weapon enchant damage
        Hunter,         // Multi-Shot or Aimed Shot: the Refocus item reset
        Moonglade,      // Teleport: Moonglade: the Moonglade flight master and its quests
        Counterattack,  // Counterattack: a parry lights the hunter parry state instead of Revenge's
        // HC8 (ruling 15A): the relic kits. A Hero knows one while it knows any ability of the class, which is while it
        // holds the class's Hero skill line (HeroAbilities.h, SkillLineForClass). No key spells.
        PaladinLine,    // librams
        DruidLine,      // idols
        ShamanLine,     // totems
        WarlockLine,    // the warlock relic subclass (only deprecated stones use it)
        DeathKnightLine, // sigils
    };

    // The class of a relic kit, CLASS_NONE for a key-spell kit.
    constexpr uint8 KitLineClass(Kit kit)
    {
        switch (kit)
        {
            case Kit::PaladinLine:     return CLASS_PALADIN;
            case Kit::DruidLine:       return CLASS_DRUID;
            case Kit::ShamanLine:      return CLASS_SHAMAN;
            case Kit::WarlockLine:     return CLASS_WARLOCK;
            case Kit::DeathKnightLine: return CLASS_DEATH_KNIGHT;
            default:                   return CLASS_NONE;
        }
    }

    // Cat, Bear and Dire Bear: the forms the Druid attack power formula covers. Not Ghost Wolf, which the stock
    // IsInFeralForm counts.
    constexpr bool IsDruidFeralForm(ShapeshiftForm form)
    {
        return form == FORM_CAT || form == FORM_BEAR || form == FORM_DIREBEAR;
    }

    constexpr bool IsBearForm(ShapeshiftForm form)
    {
        return form == FORM_BEAR || form == FORM_DIREBEAR;
    }

    /*
     * The Hero's answer to Player::IsClass(playerClass, context). No answer (nullopt) falls back to the class
     * compare, which is false for a Hero. `form` is the Hero's shapeshift form and `knows(Kit)` tells whether it knows
     * a kit; it is only called for the pairs that need it.
     *
     * - (DK, ABILITY): every Hero, from login. It is the rune switch, so every Hero has runes and runic power.
     * - (Warrior, ABILITY): outside Bear and Dire Bear, the warrior rage constants (Warrior::GetRageConstants).
     * - (Rogue / Druid / Priest / Paladin / Shaman / Hunter, ABILITY): knows the kit.
     * - ABILITY_REACTIVE: Hunter knows Counterattack; Warrior and Rogue false. The Warrior pair would add a combo
     *   point on every dodge and clear the combo points when it lapses (Unit.cpp), and Overpower no longer reads it
     *   (it uses the Overpower charge aura).
     * - STATS: the attack power chains (StatSystem.cpp) take the first true branch. Warrior and Hunter answer outside
     *   Cat, Bear and Dire Bear, so melee attack power uses the Warrior formula and ranged the Hunter's; in those
     *   forms both are false and the Druid branch (always true) takes over. Druid has to stay true in every form:
     *   the feral attack power of an equipped weapon is added and removed by the same answer (Player.cpp). The stat
     *   focus (HC12, 100A) moves a Hero's Warrior melee formula to its focus's chain
     *   (MeleeAttackPowerFocusChainBonus, below) instead of changing these answers.
     * - (Druid, TAXI / QUEST): knows Teleport: Moonglade.
     * - EQUIP_RELIC (HC8, ruling 15A): the relic type of each class whose abilities the Hero knows (its relic kit).
     * - EQUIP_SHIELDS (HC8): true for the shield classes; every Hero has the Shield skill from login (ruling 6A).
     * - PET: answered by the Player overload below from the pet the Hero has out (HC7, HeroPets.h), not here.
     * - Every other pair: no answer.
     */
    template <typename KnowsKit>
    Optional<bool> AnswerIsClass(Classes playerClass, ClassContext context, ShapeshiftForm form, KnowsKit&& knows)
    {
        switch (context)
        {
            case CLASS_CONTEXT_ABILITY:
                switch (playerClass)
                {
                    case CLASS_DEATH_KNIGHT: return true;
                    case CLASS_WARRIOR:      return !IsBearForm(form);
                    case CLASS_ROGUE:        return knows(Kit::Rogue);
                    case CLASS_DRUID:        return knows(Kit::DruidForm);
                    case CLASS_PRIEST:       return knows(Kit::Priest);
                    case CLASS_PALADIN:      return knows(Kit::Paladin);
                    case CLASS_SHAMAN:       return knows(Kit::Shaman);
                    case CLASS_HUNTER:       return knows(Kit::Hunter);
                    default:                 return std::nullopt;
                }
            case CLASS_CONTEXT_ABILITY_REACTIVE:
                switch (playerClass)
                {
                    case CLASS_HUNTER:  return knows(Kit::Counterattack);
                    case CLASS_WARRIOR:
                    case CLASS_ROGUE:   return false;
                    default:            return std::nullopt;
                }
            case CLASS_CONTEXT_STATS:
                switch (playerClass)
                {
                    case CLASS_WARRIOR:
                    case CLASS_HUNTER:  return !IsDruidFeralForm(form);
                    case CLASS_DRUID:   return true;
                    default:            return std::nullopt;
                }
            case CLASS_CONTEXT_TAXI:
            case CLASS_CONTEXT_QUEST:
                if (playerClass == CLASS_DRUID)
                    return knows(Kit::Moonglade);

                return std::nullopt;
            case CLASS_CONTEXT_EQUIP_RELIC:
                switch (playerClass)
                {
                    case CLASS_PALADIN:      return knows(Kit::PaladinLine);
                    case CLASS_DRUID:        return knows(Kit::DruidLine);
                    case CLASS_SHAMAN:       return knows(Kit::ShamanLine);
                    case CLASS_WARLOCK:      return knows(Kit::WarlockLine);
                    case CLASS_DEATH_KNIGHT: return knows(Kit::DeathKnightLine);
                    default:                 return std::nullopt;
                }
            case CLASS_CONTEXT_EQUIP_SHIELDS:
                switch (playerClass)
                {
                    case CLASS_WARRIOR:
                    case CLASS_PALADIN:
                    case CLASS_SHAMAN:  return true;
                    default:            return std::nullopt;
                }
            default:
                return std::nullopt;
        }
    }

    // The key spells, as first ranks (stock ids unless noted): KnowsKit checks every rank of each chain.
    enum KitKeySpells : uint32
    {
        SPELL_STEALTH               = 1784,
        SPELL_PICK_POCKET           = 921,
        SPELL_SINISTER_STRIKE       = 1752,
        SPELL_EVISCERATE            = 2098,
        SPELL_CAT_FORM              = 768,
        SPELL_BEAR_FORM             = 5487,     // form 8 on this server (druid-rework FERAL 0.16)
        SPELL_DIRE_BEAR_FORM        = 9634,
        SPELL_BESTIAL_FURY          = 200425,   // custom: the talent form, FORM_BEAR
        SPELL_TRAVEL_FORM           = 783,
        SPELL_AQUATIC_FORM          = 1066,
        SPELL_MOONKIN_FORM          = 24858,
        SPELL_TREE_OF_LIFE          = 33891,
        SPELL_FLIGHT_FORM           = 33943,
        SPELL_SWIFT_FLIGHT_FORM     = 40120,
        SPELL_SERPENT_FORM          = 228261,   // custom: classless enchants W11, a cat form an enchant teaches
        SPELL_WORGEN_FORM           = 228281,   // custom: the same
        SPELL_HOLY_FIRE             = 14914,
        SPELL_RIGHTEOUS_FURY        = 25780,
        SPELL_ROCKBITER_WEAPON      = 8017,
        SPELL_MULTI_SHOT            = 2643,
        SPELL_AIMED_SHOT            = 19434,
        SPELL_TELEPORT_MOONGLADE    = 18960,
        SPELL_COUNTERATTACK         = 19306,    // talent replaced by Mantis Strike (hunter rework), kept for a GM learn
    };

    inline constexpr uint32 ROGUE_KIT[] = { SPELL_STEALTH, SPELL_PICK_POCKET, SPELL_SINISTER_STRIKE, SPELL_EVISCERATE };
    inline constexpr uint32 DRUID_FORM_KIT[] = { SPELL_CAT_FORM, SPELL_BEAR_FORM, SPELL_DIRE_BEAR_FORM,
        SPELL_BESTIAL_FURY, SPELL_TRAVEL_FORM, SPELL_AQUATIC_FORM, SPELL_MOONKIN_FORM, SPELL_TREE_OF_LIFE,
        SPELL_FLIGHT_FORM, SPELL_SWIFT_FLIGHT_FORM, SPELL_SERPENT_FORM, SPELL_WORGEN_FORM };
    inline constexpr uint32 PRIEST_KIT[] = { SPELL_HOLY_FIRE };
    inline constexpr uint32 PALADIN_KIT[] = { SPELL_RIGHTEOUS_FURY };
    inline constexpr uint32 SHAMAN_KIT[] = { SPELL_ROCKBITER_WEAPON };
    inline constexpr uint32 HUNTER_KIT[] = { SPELL_MULTI_SHOT, SPELL_AIMED_SHOT };
    inline constexpr uint32 MOONGLADE_KIT[] = { SPELL_TELEPORT_MOONGLADE };
    inline constexpr uint32 COUNTERATTACK_KIT[] = { SPELL_COUNTERATTACK };

    constexpr std::span<uint32 const> GetKitKeySpells(Kit kit)
    {
        switch (kit)
        {
            case Kit::Rogue:         return ROGUE_KIT;
            case Kit::DruidForm:     return DRUID_FORM_KIT;
            case Kit::Priest:        return PRIEST_KIT;
            case Kit::Paladin:       return PALADIN_KIT;
            case Kit::Shaman:        return SHAMAN_KIT;
            case Kit::Hunter:        return HUNTER_KIT;
            case Kit::Moonglade:     return MOONGLADE_KIT;
            case Kit::Counterattack: return COUNTERATTACK_KIT;
            case Kit::PaladinLine:
            case Kit::DruidLine:
            case Kit::ShamanLine:
            case Kit::WarlockLine:
            case Kit::DeathKnightLine:
                return {};
        }

        return {};
    }

    // True when the player has any rank of any chain that starts at one of `firstRanks`. A higher rank learned alone
    // (a GM .learn) leaves the first rank out of the spell map, so each chain is walked.
    template <typename HasSpell, typename NextRank>
    bool KnowsAnyRank(std::span<uint32 const> firstRanks, HasSpell&& hasSpell, NextRank&& nextRank)
    {
        for (uint32 firstRank : firstRanks)
            for (uint32 spellId = firstRank; spellId; spellId = nextRank(spellId))
                if (hasSpell(spellId))
                    return true;

        return false;
    }

    // Review fix (MEDIUM 4): every rank of every SPELLFAMILY_ROGUE spell that costs energy, so a Hero that picked
    // Backstab, Garrote or Slice and Dice alone still knows the rogue kit. Built once from the spell store at
    // startup (custom_hero_class.cpp); every id is a rank, so it is checked as is, without a chain walk.
    void LoadRogueEnergySpells();
    std::span<uint32 const> GetRogueEnergySpells();

    bool KnowsKit(Player const* player, Kit kit);

    // AnswerIsClass for a Hero player (the caller has checked IsHero). The PET context answers from the pet it has out
    // (Hero::AnswerPetContext, HC7).
    Optional<bool> AnswerIsClass(Player const* hero, Classes playerClass, ClassContext context);

    // The OnPlayerIsClass answer: no answer for any class but the Hero (the Classic guarantee), else AnswerIsClass.
    Optional<bool> OnPlayerIsClass(Player const* player, Classes playerClass, ClassContext context);

    // Weapon scaling's ranged attack power from the ranged-slot weapon (Player::_ApplyItemBonuses): a hunter's
    // (IsClass(CLASS_HUNTER, CLASS_CONTEXT_STATS)) and every Hero's. Equip and unequip must get the same answer, and a
    // Hero's STATS answer changes with its form.
    bool GetsRangedWeaponAttackPower(Player const* player);

    // ---- stat focus (HC12, rulings 93A, 95, 99C-107A) ----

    // The stat focus a Hero picks: its choice, not its talent tree, sets its melee attack power chain, its gt rows,
    // its dodge values and its stand-in class. None only for a stock class: a Hero that never picked has Strength
    // (99C).
    enum class StatFocus : uint8
    {
        None,
        Strength,
        Agility,
        Intellect,
        Spirit,
        Hybrid,
    };

    inline constexpr StatFocus DEFAULT_STAT_FOCUS = StatFocus::Strength; // 99C

    // A Hero's melee attack power outside Cat, Bear and Dire Bear is its focus's stock chain (100A, 105B):
    // Strength the Warrior chain (level * 3 + Str * 2 - 20), Agility and Hybrid the Rogue chain
    // (level * 2 + Str + Agi - 20), Intellect and Spirit the caster chain (Str - 10).
    // Player::UpdateAttackPowerAndDamage adds this to the Warrior branch, the one a Hero takes there (STATS above): the
    // focus's chain minus the Warrior chain. Stock Warriors, Paladins and Death Knights (StatFocus::None) add 0.
    constexpr float MeleeAttackPowerFocusChainBonus(StatFocus focus, float level, float strength, float agility)
    {
        switch (focus)
        {
            case StatFocus::Agility:
            case StatFocus::Hybrid:
                return agility - strength - level;
            case StatFocus::Intellect:
            case StatFocus::Spirit:
                return 10.0f - strength - level * 3.0f;
            default:
                return 0.0f;
        }
    }

    float MeleeAttackPowerFocusChainBonus(Player const* player);

    // The class whose melee crit row (per Agility and its base), dodge ratio and dodge values (base dodge,
    // crit-to-dodge, dodge cap, diminishing k) a Hero reads: Strength = Warrior, Agility = Rogue (95),
    // Intellect = Mage, Spirit = Priest (101A, 102A), Hybrid = Shaman (105B). In Cat, Bear and Dire Bear the Druid's,
    // whatever the focus, as the attack power takes the Druid branch there (106A). Spell crit, parry and miss keep
    // the class 10 rows.
    constexpr uint8 GtRowClassForFocus(StatFocus focus, ShapeshiftForm form)
    {
        if (IsDruidFeralForm(form))
            return CLASS_DRUID;

        switch (focus)
        {
            case StatFocus::Strength:  return CLASS_WARRIOR;
            case StatFocus::Agility:   return CLASS_ROGUE;
            case StatFocus::Intellect: return CLASS_MAGE;
            case StatFocus::Spirit:    return CLASS_PRIEST;
            case StatFocus::Hybrid:    return CLASS_SHAMAN;
            default:                   return CLASS_HERO;
        }
    }

    // Decision 35A, ruled 107A: the stock class a Hero stands in for where content keys on a class (stat flasks and
    // trinkets, boss copies of a player's kit) is its focus's class. Temporary: the bosses that use it get redesigned.
    constexpr Classes ArchetypeForFocus(StatFocus focus)
    {
        switch (focus)
        {
            case StatFocus::Agility:   return CLASS_ROGUE;
            case StatFocus::Intellect: return CLASS_MAGE;
            case StatFocus::Spirit:    return CLASS_PRIEST;
            case StatFocus::Hybrid:    return CLASS_SHAMAN;
            default:                   return CLASS_WARRIOR;
        }
    }

    // The class a player's melee crit and dodge lookups index by: its own class, or for a Hero GtRowClassForFocus.
    uint8 GtRowClass(Player const* player);
    // A focus change moves AP, crit, dodge, mana and regen at once: every cached stat is recomputed.
    void RefreshFocusStats(Player* player);
    // A shapeshift moves a Hero in or out of the Druid rows (106A): its crit and dodge are recomputed.
    void RefreshFormRows(Unit* unit);

    // ---- the form left when a Stealth form ends (W10) ----

    // A Shadow Dance, Stealth or Vanish (all FORM_STEALTH) does not remove the stance or form it is used in
    // (HandleAuraModShapeshift spares the rogue family), and stock resets the form only when no form aura is left. So a
    // Hero kept the Stealth form, and its Ambush, after the end. `stillUp` is the form of every form aura still up,
    // oldest first; the newest is the form the player is back in. FORM_NONE: nothing to restore, stock already did it
    // (also for every other class, and for any other ending form).
    constexpr ShapeshiftForm CoveredForm(bool hero, ShapeshiftForm ended, std::span<ShapeshiftForm const> stillUp)
    {
        return hero && ended == FORM_STEALTH && !stillUp.empty() ? stillUp.back() : FORM_NONE;
    }

    // Puts a Hero back in CoveredForm, with that form's passives. HandleAuraModShapeshift, on a form aura's removal,
    // before Player::InitDataForForm and RefreshFormRows.
    void RestoreCoveredForm(Unit* unit, ShapeshiftForm ended);

    // ---- the stored focus (HC12 rulings 96B, 97A, 98, 99C) ----

    // Focus ids on the wire (the CABL "FOCUS" message) and in characters.character_hero_focus.focus are the enum
    // values: 1 Strength, 2 Agility, 3 Intellect, 4 Spirit, 5 Hybrid. Anything else is not a focus.
    constexpr Optional<StatFocus> FocusFromId(uint32 id)
    {
        if (id < uint32(StatFocus::Strength) || id > uint32(StatFocus::Hybrid))
            return std::nullopt;

        return StatFocus(id);
    }

    constexpr uint8 FocusId(StatFocus focus) { return uint8(focus); }

    // The visible aura of each focus (apps/dbc-tools/source/world/hero_focus.py): applied by the server from the
    // stored focus at login, on a spec swap and on a change, never learned or cast by the player; one at a time, not
    // cancelable, kept through death, never saved (SPELL_ATTR0_CU_AURA_CANNOT_BE_SAVED). Its tooltip states the rules.
    // Intellect and Spirit carry their mana and spell power effects; Hybrid's two DUMMY amounts are the conversion
    // percents the server reads (HybridSpellPowerFromAttackPower, ApplyHybridAttackPower); the rest is text.
    enum HeroFocusSpells : uint32
    {
        SPELL_FOCUS_STRENGTH        = 222200,
        SPELL_FOCUS_AGILITY         = 222201,
        SPELL_FOCUS_INTELLECT       = 222202,
        SPELL_FOCUS_SPIRIT          = 222203,
        SPELL_FOCUS_HYBRID          = 222204,
    };

    inline constexpr uint32 FOCUS_AURAS[] = { SPELL_FOCUS_STRENGTH, SPELL_FOCUS_AGILITY, SPELL_FOCUS_INTELLECT,
        SPELL_FOCUS_SPIRIT, SPELL_FOCUS_HYBRID };

    constexpr uint32 FocusAuraSpell(StatFocus focus)
    {
        switch (focus)
        {
            case StatFocus::Strength:  return SPELL_FOCUS_STRENGTH;
            case StatFocus::Agility:   return SPELL_FOCUS_AGILITY;
            case StatFocus::Intellect: return SPELL_FOCUS_INTELLECT;
            case StatFocus::Spirit:    return SPELL_FOCUS_SPIRIT;
            case StatFocus::Hybrid:    return SPELL_FOCUS_HYBRID;
            default:                   return 0;
        }
    }

    // A CABL request body (fields split on ';' like the other CABL commands): "FOCUS;<id>" sets the focus, a bare
    // "FOCUS" asks for it (answered with FOCUS;<id> only). IsFocus tells a focus request from any other command;
    // IsQuery marks the bare "FOCUS"; Focus is empty for a query and for a missing, malformed or out-of-range id.
    struct FocusRequest
    {
        bool IsFocus = false;
        bool IsQuery = false;
        Optional<StatFocus> Focus;
    };

    constexpr FocusRequest ParseFocusRequest(std::string_view body)
    {
        constexpr std::string_view verb = "FOCUS";
        if (body.substr(0, verb.size()) != verb || (body.size() > verb.size() && body[verb.size()] != ';'))
            return {};

        if (body.size() == verb.size())
            return { true, true, std::nullopt };

        if (body.size() == verb.size() + 1 || body.size() > verb.size() + 4)
            return { true, false, std::nullopt };

        uint32 id = 0;
        for (char c : body.substr(verb.size() + 1))
        {
            if (c < '0' || c > '9')
                return { true, false, std::nullopt };

            id = id * 10 + uint32(c - '0');
        }

        return { true, false, FocusFromId(id) };
    }

    // The active talent group's stored focus, else DEFAULT_STAT_FOCUS (99C); StatFocus::None for a stock class.
    StatFocus Focus(Player const* player);
    // Whether the active talent group has a stored (or, for a dpssim actor, a memory-only) focus.
    bool HasChosenFocus(Player const* player);
    // Stores `focus` for the active talent group (each group keeps its own, ruling 98), swaps the focus aura,
    // recomputes the stats and tells the client. persist = false keeps it in memory only (dpssim actors, which must
    // never write the characters DB). Heroes only; a stock class or StatFocus::None is ignored. The caller checks
    // combat (97A: out of combat, instant, free).
    void SetFocus(Player* player, StatFocus focus, bool persist = true);
    // Reads the character's stored foci and saved mana (OnPlayerLoadFromDB, before the stats are first read in the
    // world).
    void LoadFocus(Player* player);
    // The active group's focus aura, stats and the client message (login, spec swap, SetFocus). The first call after
    // LoadFocus also restores the saved mana the load clamped to the maximum before the focus aura raised it.
    void ApplyFocus(Player* player);
    // The characters DB rows of a deleted character.
    void DeleteFocus(CharacterDatabaseTransaction trans, uint32 guidLow);
    // Classless UI H5 (saved builds): the focus a talent group has stored, StatFocus::None when it never picked one (or
    // for a stock class, or a group out of range).
    StatFocus StoredFocus(Player const* player, uint8 group);
    // H5: stores a talent group's focus as a saved build had it, StatFocus::None included (no pick: reads Strength),
    // the row change appended to `trans` (the build swap's transaction). The active group's aura and stats follow at
    // once. Heroes only; a group out of range is ignored.
    void RestoreFocus(Player* player, uint8 group, StatFocus focus, CharacterDatabaseTransaction trans);
    // Server -> client "CABL\tFOCUS;<id>" (a LANG_ADDON whisper to self, as custom_hero_abilities.cpp sends). Heroes
    // with a client only.
    void SendFocus(Player* player);

    // ---- the Hybrid focus conversions (105B, clarification 2 = A) ----

    // `pct` percent of the other pool, read BEFORE that pool's own conversion is added, so neither conversion feeds
    // the other (no loop, no double count). 0 for an empty pool.
    constexpr int32 HybridConversion(float otherPoolBeforeConversion, int32 pct)
    {
        if (otherPoolBeforeConversion <= 0.0f || pct <= 0)
            return 0;

        return int32(otherPoolBeforeConversion * float(pct) / 100.0f);
    }

    // The spell power a stock attack-power-to-spell-power aura (SPELL_AURA_MOD_SPELL_DAMAGE_OF_ATTACK_POWER, Mental
    // Quickness) derives from the Hybrid's spell power part of the melee attack power: what that aura's `pct` gives
    // from the attack power fields (`attackPower` = base + mods, Unit::GetTotalAttackPowerValue) minus what it would
    // give without the part. Same arithmetic as Unit::SpellBaseDamageBonusDone, so subtracting it from the sheet spell
    // damage leaves exactly the spell power before the Hybrid's attack power part: the conversion cannot feed itself.
    constexpr int32 SpellPowerFromHybridAttackPowerPart(int32 attackPower, int32 attackPowerFromSpellPower,
        float attackPowerMultiplier, int32 pct)
    {
        if (pct == 0 || attackPowerFromSpellPower == 0)
            return 0;

        auto const fromAura = [attackPowerMultiplier, pct](int32 ap)
        {
            float const total = ap < 0 ? 0.0f : ap * (1.0f + attackPowerMultiplier);
            return int32(total * float(pct) / 100.0f);
        };

        return fromAura(attackPower) - fromAura(attackPower - attackPowerFromSpellPower);
    }

    // Spell power (damage and healing, every school) from attack power: the Hybrid aura's effect 0 percent (50) of
    // the melee attack power total, level part included, before ApplyHybridAttackPower's part (cached at the last
    // melee attack power update). 0 for anyone else. Unit::SpellBaseDamageBonusDone / SpellBaseHealingBonusDone.
    int32 HybridSpellPowerFromAttackPower(Unit const* unit);
    // Attack power from spell power: the Hybrid aura's effect 1 percent (50) of the character sheet's spell damage
    // (the lowest of the six magic schools, gear, Intellect, Spirit and auras) before HybridSpellPowerFromAttackPower's
    // part and before what a stock attack power to spell power aura reads from this part
    // (SpellPowerFromHybridAttackPowerPart), added to the melee attack power mods (so attack power percent auras
    // scale it like gear attack power).
    // Player::UpdateAttackPowerAndDamage, after the script hook, melee only.
    void ApplyHybridAttackPower(Player* player, float baseAttackPower, float& attackPowerMod,
        float attackPowerMultiplier, bool ranged);
    // Spell power changed (stats, gear, auras): a Hybrid's melee attack power is updated when its spell power part
    // moved. The attack power update refreshes the spell power fields in turn (the Hero branch of
    // UpdateAttackPowerAndDamage); a guard stops that refresh from coming back here.
    void RefreshHybridAttackPower(Unit* unit);

    // Ruling 11aB, decision 11 (every pool at once) and ruling 23A: mana, rage, energy and runic power are all
    // active for a Hero in any form, besides the form's own power. Rage comes from melee dealt and damage taken and
    // decays out of combat; energize effects reach energy and runic power outside Cat Form and without a rune spend,
    // and mana in a warrior stance, where a Hero still casts mana spells (review MEDIUM 1).
    constexpr bool HasActivePowerType(Powers power)
    {
        return power == POWER_MANA || power == POWER_RAGE || power == POWER_ENERGY || power == POWER_RUNIC_POWER;
    }

    // The OnPlayerHasActivePowerType answer: false for any class but the Hero, so the stock rule decides.
    bool OnPlayerHasActivePowerType(Player const* player, Powers power);

    // Ruling 24B (and the same for energy entering Cat): a Hero keeps its pooled rage and energy across any shift.
    // Entering a stance or Bear doesn't zero rage (Unit::setPowerType), entering Cat doesn't zero energy, and
    // leaving a stance doesn't cap rage to the Stance Mastery amount (HandleAuraModShapeshift). Stock classes keep
    // the stock resets.
    bool KeepsPoolsOnShift(Unit const* unit);

    // ---- HC5: the Hero's role and stand-in class (decisions 34A, 35A) ----

    // Decision 34A: a Hero with no talent spec (GetSpec 0: no points spent, ruling 78A) has its role read from what it
    // is doing now: it tanks while one of this server's tank auras is up (docs/Systems.md section 2; the same list as
    // Honor Among Thieves' tank skip in RogueMechanics.cpp, plus Enforcer Stance). Bear Form is form 8 on this server;
    // Bestial Fury (FORM_BEAR, a DPS form) is deliberately not a tank aura. A talented Hero follows the stock
    // TALENT_TREE_* switches, except that a Feral Hero's tank answer stays this read (UsesAuraTankRole), so its
    // Bestial Fury never tanks; a stock Feral druid's switch still counts FORM_BEAR.
    enum HeroRoleSpells : uint32
    {
        SPELL_DEFENSIVE_STANCE      = 71,
        SPELL_BLOOD_PRESENCE        = 48266,
        SPELL_DARK_APOTHEOSIS       = 200835,   // the warlock tank form
        SPELL_ROCKBITER_TANK        = 202200,   // the tank child aura of the Rockbiter Weapon imbue
        SPELL_ENFORCER_STANCE       = 203720,
    };

    inline constexpr uint32 TANK_AURAS[] = { SPELL_DEFENSIVE_STANCE, SPELL_BEAR_FORM, SPELL_DIRE_BEAR_FORM,
        SPELL_RIGHTEOUS_FURY, SPELL_BLOOD_PRESENCE, SPELL_DARK_APOTHEOSIS, SPELL_ROCKBITER_TANK,
        SPELL_ENFORCER_STANCE };

    // Tank and healer wave, decision 9 (classless enchants W8): the auras of the enchants whose damage heals allies. A
    // Hero with one slotted reads as a healer (Player::HasHealSpec), whatever its talents, unless it tanks.
    // HeroMechanicsTest pins them to the enchants' own headers.
    inline constexpr uint32 HEAL_FROM_DAMAGE_AURAS[] = {
        226380,     // Atonement
        227780,     // Cauterizing Flames
        227800,     // Cryotherapist
        227820,     // Vampire Lord
        227840,     // Grove Ranger
        227860,     // Dark Surgeon
        228220,     // Champion of Justice
        228240,     // Steward of Eternity
    };

    constexpr bool HealsByEnchant(bool enchanted, bool tank)
    {
        return enchanted && !tank;
    }

    // Melee while tanking, in Cat, Bear or Dire Bear, or when the stand-in class is a melee one (the Hybrid focus's
    // Shaman included). The damage-dealer
    // reads (Player::HasMeleeSpec, HasCasterSpec) leave a tanking Hero out, as they do a stock tank.
    constexpr bool IsMeleeRole(bool tank, ShapeshiftForm form, Classes archetype)
    {
        return tank || IsDruidFeralForm(form) || archetype == CLASS_WARRIOR || archetype == CLASS_ROGUE ||
            archetype == CLASS_SHAMAN;
    }

    // The callers have checked IsHero.
    bool IsTankNow(Player const* hero);
    bool IsHealerByEnchant(Player const* hero);
    Classes ArchetypeClass(Player const* hero);
    bool IsMeleeNow(Player const* hero);

    // ---- talents (HC10) ----

    // Ruling 77B: a Hero may learn talents in any stock class's trees (the class-mask half of classless-ui H1; the row
    // gate and the point checks stay stock). A tab no stock class owns (the pet talent tabs, ClassMask 0) stays
    // refused. Player::LearnTalent asks this only after its own class-mask check failed, so a stock class never gets
    // here with a true answer.
    constexpr bool MayLearnTalentTabMask(uint8 classId, uint32 tabClassMask)
    {
        return IsHeroClass(classId) && (tabClassMask & CLASSMASK_ALL_PLAYABLE) != 0;
    }

    bool MayLearnTalentTab(Player const* player, TalentTabEntry const* tab);

    // Systems.md section 11 (ruled 2026-10-27; built in classless-ui H1): a Hero's talent row N needs 2N points
    // spent in that tree, so a row 10 capstone opens at 20 points. Every stock class keeps the stock 5N
    // (MAX_TALENT_RANK points per row; HeroMechanics.cpp checks the two agree). No cap on how many classes' trees a
    // Hero uses (ruling 112A): the gate and the point total are the limit.
    inline constexpr uint32 HERO_TALENT_ROW_GATE = 2;
    inline constexpr uint32 STOCK_TALENT_ROW_GATE = 5;

    constexpr uint32 TalentRowGateForClass(uint8 classId)
    {
        return IsHeroClass(classId) ? HERO_TALENT_ROW_GATE : STOCK_TALENT_ROW_GATE;
    }

    // The points per row for this player: Player::LearnTalent, the talent window's plan check and its CFG reply.
    uint32 TalentRowGate(Player const* player);

    // Ruling 78A (decision 16A): a Hero's spec is the talent tab it has spent the most points in, across all 30 stock
    // tabs (three per class). Tab ids are unique per class, so a TALENT_TREE_* switch downstream (HasTankSpec and its
    // siblings, Vezax) works without a class read. Hurley's Feral term is druid-gated (getClass() == CLASS_DRUID), so
    // it never matches a Hero; its separate bearHero term covers one. 0 while the Hero has no points.
    struct LearnedTalent
    {
        uint32 talentId = 0;
        uint32 tabId = 0;
        uint8 rank = 0;     // 1-based: the points the talent holds
    };

    // PLAYERSPELL_REMOVED and TALENT_TREE_DRUID_FERAL_COMBAT (Player.h, static_assert in HeroMechanics.cpp).
    inline constexpr uint8 TALENT_STATE_REMOVED = 3;
    inline constexpr uint32 TALENT_TAB_DRUID_FERAL = 281;

    // The talents of group `specIdx` that count toward a spec, from Player::GetTalentMap() (spell id -> PlayerTalent*):
    // a null entry, a removed one (PLAYERSPELL_REMOVED, kept until the next save) and one outside the group are
    // skipped, and so is a spell `learnedOf(spellId)` does not resolve (std::nullopt).
    template <typename TalentMap, typename LearnedOf>
    std::vector<LearnedTalent> TalentsInSpec(TalentMap const& talents, uint8 specIdx, LearnedOf&& learnedOf)
    {
        std::vector<LearnedTalent> learned;
        for (auto const& [spellId, talent] : talents)
        {
            if (!talent || uint8(talent->State) == TALENT_STATE_REMOVED || !talent->IsInSpec(specIdx))
                continue;

            if (Optional<LearnedTalent> const entry = learnedOf(spellId))
                learned.push_back(*entry);
        }

        return learned;
    }

    // Points per tab id. A talent listed more than once counts once, at its highest rank (Player::GetSpec's rule).
    inline std::map<uint32, uint32> PointsPerTab(std::span<LearnedTalent const> talents)
    {
        std::map<uint32, std::pair<uint32, uint8>> byTalent;    // talent id -> (tab id, highest rank)
        for (LearnedTalent const& talent : talents)
        {
            auto [itr, inserted] = byTalent.try_emplace(talent.talentId, talent.tabId, talent.rank);
            if (!inserted)
                itr->second.second = std::max(itr->second.second, talent.rank);
        }

        std::map<uint32, uint32> points;
        for (auto const& [talentId, tabAndRank] : byTalent)
            points[tabAndRank.first] += tabAndRank.second;

        return points;
    }

    // The tab with the most points. The walk order is class id 1-11 (the Hero's own 10 skipped), then tab page 0-2;
    // a tie keeps the earlier tab in that order (a Warrior tab before a Paladin one, Arms before Fury). `tabOf(class,
    // page)` is the tab id of that page (0 for none, GetTalentTabPages), `pointsOf(tab)` its points.
    template <typename TabOf, typename PointsOf>
    uint32 PickSpecTab(TabOf&& tabOf, PointsOf&& pointsOf)
    {
        uint32 bestTab = 0;
        uint32 bestPoints = 0;
        for (uint8 classId = CLASS_WARRIOR; classId <= CLASS_DRUID; ++classId)
        {
            if (IsHeroClass(classId))
                continue;

            for (uint8 page = 0; page < 3; ++page)
            {
                uint32 const tab = tabOf(classId, page);
                if (!tab)
                    continue;

                uint32 const points = pointsOf(tab);
                if (points > bestPoints)
                {
                    bestTab = tab;
                    bestPoints = points;
                }
            }
        }

        return bestTab;
    }

    // Player::GetSpec for a Hero: the PickSpecTab answer for the talents of talent group `specIdx`. The caller has
    // checked IsHero.
    uint32 SpecTab(Player const* hero, uint8 specIdx);

    // Ruling 78A: Player::HasMeleeSpec and HasCasterSpec use the 34A read only while the Hero has no spec (tab 0);
    // HasTankSpec also for a Feral spec (decision 34A above). The callers have checked IsHero.
    constexpr bool UsesAuraRole(uint32 specTab)
    {
        return specTab == 0;
    }

    constexpr bool UsesAuraTankRole(uint32 specTab)
    {
        return UsesAuraRole(specTab) || specTab == TALENT_TAB_DRUID_FERAL;
    }

    // The class content keyed on a class should use: ArchetypeClass for a Hero player, else the unit's own class
    // (0 for null). Stock classes and creatures are unchanged.
    uint8 StandInClass(Unit const* unit);

    // The class healer item procs keyed on the target's class use (Lower City Prayerbook, the paladin and shaman T3
    // 6-piece; decision 36A): for a Hero, the first healer kit it knows (Druid, Paladin, Priest, Shaman), else its
    // StandInClass; for anyone else its own class.
    uint8 HealerProcClass(Unit const* unit);

    // The healing trance class of the Eye of Gruul and Soul Preserver procs (decision 36A): for a Hero, the class of
    // the procced heal's spell family (a trance only discounts its own family's spells), else CLASS_NONE; for anyone
    // else its own class.
    uint8 HealingTranceClass(Unit const* unit, SpellInfo const* procSpell);

    // Nefarian's class calls (decision 37B): a Hero is called as each class whose kit it knows (the ABILITY answer),
    // never as a Death Knight (every Hero answers that pair: it is the rune switch), Mage or Warlock (no kit answer),
    // or its own class id. False for anyone but a Hero.
    bool IsCalledAsClass(Unit const* unit, uint8 classId);

    // Decision 33B: a Hero's energy reaches its own client about five times a second while energy is not its display
    // power. The server regenerates energy every update but only sends it on the 2 s regen tick (Player::Regenerate);
    // the client predicts the display power alone, so the Hero's thin energy bar (HeroUI.lua, ElvUI HeroPowers) stepped
    // every 2 s. A stock rogue or druid has energy as its display power (or no energy), so nothing changes for it.
    constexpr uint32 ENERGY_SEND_STEP_MS = 200;

    // True when this regen update crosses a ENERGY_SEND_STEP_MS boundary of the regen timer count: `countAfter` is
    // m_regenTimerCount after this update's time was added, `elapsed` that time.
    constexpr bool CrossesEnergySendStep(uint32 countAfter, uint32 elapsed)
    {
        uint32 countBefore = countAfter > elapsed ? countAfter - elapsed : 0;
        return countAfter / ENERGY_SEND_STEP_MS != countBefore / ENERGY_SEND_STEP_MS;
    }

    // Called from Player::Regenerate(POWER_ENERGY) on an update that changed energy without the 2 s send. Sends
    // SMSG_POWER_UPDATE to the Hero's own client only (not the nearby players), and only when the player is a Hero
    // with a client (bots have no socket), energy is not its display power, and the update crosses a send step.
    void SendEnergyBetweenTicks(Player* player, uint32 energy, uint32 regenTimerCount, uint32 regenTimer);

    // The login proficiency grants for every class (Custom_WeaponProficiency's OnPlayerLogin calls this; a sim actor
    // or bot that never logs in can call it too). Every weapon skill the player's SkillRaceClassInfo rows allow, Plate
    // for Warrior and Paladin and Mail for Hunter and Shaman from level 1, and for a Hero (decision 6A) Leather, Mail,
    // Plate, Shield, Dual Wield (28A) and Parry (84B). Known spells are skipped, so it is safe to call again (after a
    // ClearSpells).
    void GrantLoginProficiencies(Player* player);
}

#endif
