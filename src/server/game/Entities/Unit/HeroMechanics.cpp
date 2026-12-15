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

// Custom: Classless Hero HC2 - fork file, not upstream.

#include "HeroMechanics.h"
#include "DBCStores.h"
#include "HeroAbilities.h"
#include "HeroPets.h"
#include "Log.h"
#include "Player.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "WorldPacket.h"
#include "WorldSession.h"
#include <vector>

static_assert(Hero::TALENT_STATE_REMOVED == PLAYERSPELL_REMOVED);
static_assert(Hero::TALENT_TAB_DRUID_FERAL == TALENT_TREE_DRUID_FERAL_COMBAT);

namespace Hero
{
    bool IsHero(Unit const* unit)
    {
        return unit && unit->IsPlayer() && IsHeroClass(unit->getClass());
    }

    bool IsRunelessPlayer(Unit const* unit)
    {
        Player const* player = unit ? unit->ToPlayer() : nullptr;
        return player && !player->IsClass(CLASS_DEATH_KNIGHT, CLASS_CONTEXT_ABILITY);
    }

    namespace
    {
        std::vector<uint32> RogueEnergySpells;
    }

    void LoadRogueEnergySpells()
    {
        RogueEnergySpells.clear();
        for (uint32 spellId = 1; spellId < sSpellMgr->GetSpellInfoStoreSize(); ++spellId)
            if (SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(spellId))
                if (spellInfo->SpellFamilyName == SPELLFAMILY_ROGUE && spellInfo->PowerType == POWER_ENERGY)
                    RogueEnergySpells.push_back(spellId);

        LOG_INFO("server.loading", ">> Classless Hero: {} rogue energy spells count for the rogue kit",
            RogueEnergySpells.size());
    }

    std::span<uint32 const> GetRogueEnergySpells()
    {
        return RogueEnergySpells;
    }

    bool KnowsKit(Player const* player, Kit kit)
    {
        if (uint8 lineClass = KitLineClass(kit))
            return player->HasSkill(Abilities::SkillLineForClass(lineClass));

        auto hasSpell = [player](uint32 spellId) { return player->HasSpell(spellId); };
        if (KnowsAnyRank(GetKitKeySpells(kit), hasSpell,
            [](uint32 spellId) { return sSpellMgr->GetNextSpellInChain(spellId); }))
            return true;

        if (kit != Kit::Rogue)
            return false;

        for (uint32 spellId : RogueEnergySpells)
            if (hasSpell(spellId))
                return true;

        return false;
    }

    Optional<bool> AnswerIsClass(Player const* hero, Classes playerClass, ClassContext context)
    {
        // HC7 (ruling 13A): the PET answer follows the pet the Hero has out (HeroPets.h).
        if (context == CLASS_CONTEXT_PET)
            return AnswerPetContext(hero, playerClass);

        return AnswerIsClass(playerClass, context, hero->GetShapeshiftForm(),
            [hero](Kit kit) { return KnowsKit(hero, kit); });
    }

    Optional<bool> OnPlayerIsClass(Player const* player, Classes playerClass, ClassContext context)
    {
        if (!IsHeroClass(player->getClass()))
            return std::nullopt;

        return AnswerIsClass(player, playerClass, context);
    }

    bool OnPlayerHasActivePowerType(Player const* player, Powers power)
    {
        return IsHeroClass(player->getClass()) && HasActivePowerType(power);
    }

    bool KeepsPoolsOnShift(Unit const* unit)
    {
        return IsHero(unit);
    }

    bool GetsRangedWeaponAttackPower(Player const* player)
    {
        return IsHero(player) || player->IsClass(CLASS_HUNTER, CLASS_CONTEXT_STATS);
    }

    float MeleeAttackPowerFocusChainBonus(Player const* player)
    {
        return MeleeAttackPowerFocusChainBonus(Focus(player), float(player->GetLevel()),
            player->GetStat(STAT_STRENGTH), player->GetStat(STAT_AGILITY));
    }

    StatFocus Focus(Player const* player)
    {
        if (!IsHero(player))
            return StatFocus::None;

        return DEFAULT_STAT_FOCUS; // HC12: the stored focus follows (decision 98)
    }

    uint8 GtRowClass(Player const* player)
    {
        return IsHero(player) ? GtRowClassForFocus(Focus(player), player->GetShapeshiftForm()) : player->getClass();
    }

    void RefreshFocusStats(Player* player)
    {
        if (IsHero(player))
            player->UpdateAllStats();
    }

    void RefreshFormRows(Unit* unit)
    {
        if (!IsHero(unit))
            return;

        Player* player = unit->ToPlayer();
        player->UpdateAllCritPercentages();
        player->UpdateDodgePercentage();
    }

    bool IsTankNow(Player const* hero)
    {
        for (uint32 spellId : TANK_AURAS)
            if (hero->HasAura(spellId))
                return true;

        return false;
    }

    Classes ArchetypeClass(Player const* hero)
    {
        return ArchetypeForFocus(Focus(hero));
    }

    uint8 StandInClass(Unit const* unit)
    {
        if (!unit)
            return 0;

        return IsHero(unit) ? uint8(ArchetypeClass(unit->ToPlayer())) : unit->getClass();
    }

    uint8 HealerProcClass(Unit const* unit)
    {
        if (!IsHero(unit))
            return unit ? unit->getClass() : 0;

        for (Classes healerClass : { CLASS_DRUID, CLASS_PALADIN, CLASS_PRIEST, CLASS_SHAMAN })
            if (unit->IsClass(healerClass, CLASS_CONTEXT_ABILITY))
                return healerClass;

        return StandInClass(unit);
    }

    uint8 HealingTranceClass(Unit const* unit, SpellInfo const* procSpell)
    {
        if (!IsHero(unit))
            return unit ? unit->getClass() : 0;

        if (!procSpell)
            return CLASS_NONE;

        switch (procSpell->SpellFamilyName)
        {
            case SPELLFAMILY_DRUID:   return CLASS_DRUID;
            case SPELLFAMILY_PALADIN: return CLASS_PALADIN;
            case SPELLFAMILY_PRIEST:  return CLASS_PRIEST;
            case SPELLFAMILY_SHAMAN:  return CLASS_SHAMAN;
            default:                  return CLASS_NONE;
        }
    }

    bool IsCalledAsClass(Unit const* unit, uint8 classId)
    {
        return IsHero(unit) && classId != CLASS_DEATH_KNIGHT && !IsHeroClass(classId) &&
            unit->IsClass(Classes(classId), CLASS_CONTEXT_ABILITY);
    }

    bool IsMeleeNow(Player const* hero)
    {
        return IsMeleeRole(IsTankNow(hero), hero->GetShapeshiftForm(), ArchetypeClass(hero));
    }

    bool MayLearnTalentTab(Player const* player, TalentTabEntry const* tab)
    {
        return player && tab && MayLearnTalentTabMask(player->getClass(), tab->ClassMask);
    }

    uint32 SpecTab(Player const* hero, uint8 specIdx)
    {
        std::vector<LearnedTalent> const learned = TalentsInSpec(hero->GetTalentMap(), specIdx,
            [](uint32 spellId) -> Optional<LearnedTalent>
            {
                TalentSpellPos const* talentPos = GetTalentSpellPos(spellId);
                if (!talentPos)
                    return std::nullopt;

                TalentEntry const* talentInfo = sTalentStore.LookupEntry(talentPos->talent_id);
                if (!talentInfo)
                    return std::nullopt;

                return LearnedTalent{ talentPos->talent_id, talentInfo->TalentTab, uint8(talentPos->rank + 1) };
            });

        if (learned.empty())
            return 0;

        std::map<uint32, uint32> const points = PointsPerTab(learned);
        return PickSpecTab(
            [](uint8 classId, uint8 page) { return GetTalentTabPages(classId)[page]; },
            [&points](uint32 tab)
            {
                auto itr = points.find(tab);
                return itr != points.end() ? itr->second : 0u;
            });
    }

    void SendEnergyBetweenTicks(Player* player, uint32 energy, uint32 regenTimerCount, uint32 regenTimer)
    {
        if (!IsHero(player) || player->getPowerType() == POWER_ENERGY)
            return;

        if (!CrossesEnergySendStep(regenTimerCount, regenTimer))
            return;

        WorldSession* session = player->GetSession();
        if (!session || session->IsSocketClosed())
            return;

        WorldPacket data(SMSG_POWER_UPDATE, 8 + 1 + 4);
        data << player->GetPackGUID();
        data << uint8(POWER_ENERGY);
        data << uint32(energy);
        session->SendPacket(&data);
    }

    namespace
    {
        enum ArmorProficiency : uint32
        {
            SPELL_PLATE_MAIL_PROFICIENCY = 750,
            SPELL_MAIL_PROFICIENCY       = 8737,
            SPELL_LEATHER_PROFICIENCY    = 9077,
            SPELL_SHIELD_PROFICIENCY     = 9116,
            SPELL_DUAL_WIELD             = 674,
            SPELL_PARRY                  = 3127,   // Defense line 95, whose SkillRaceClassInfo row has the Hero bit
        };

        struct ArmorGrant
        {
            uint32 classId;
            uint32 skillId;
            uint32 spellId;
        };

        ArmorGrant const ArmorGrants[] =
        {
            { CLASS_WARRIOR,    SKILL_PLATE_MAIL, SPELL_PLATE_MAIL_PROFICIENCY },
            { CLASS_PALADIN,    SKILL_PLATE_MAIL, SPELL_PLATE_MAIL_PROFICIENCY },
            { CLASS_HUNTER,     SKILL_MAIL,       SPELL_MAIL_PROFICIENCY       },
            { CLASS_SHAMAN,     SKILL_MAIL,       SPELL_MAIL_PROFICIENCY       },
            { CLASS_HERO,       SKILL_LEATHER,    SPELL_LEATHER_PROFICIENCY    },
            { CLASS_HERO,       SKILL_MAIL,       SPELL_MAIL_PROFICIENCY       },
            { CLASS_HERO,       SKILL_PLATE_MAIL, SPELL_PLATE_MAIL_PROFICIENCY },
            { CLASS_HERO,       SKILL_SHIELD,     SPELL_SHIELD_PROFICIENCY     },
            { CLASS_HERO,       SKILL_DUAL_WIELD, SPELL_DUAL_WIELD             },
        };

        struct WeaponProficiency
        {
            uint32 skillId;
            uint32 spellId;
        };

        // Weapon-skill proficiency spells (SPELL_EFFECT_PROFICIENCY on ITEM_CLASS_WEAPON), built once.
        std::vector<WeaponProficiency> const& GetWeaponProficiencies()
        {
            static std::vector<WeaponProficiency> const proficiencies = []
            {
                std::vector<WeaponProficiency> result;
                for (SkillLineAbilityEntry const* ability : sSkillLineAbilityStore)
                {
                    if (!ability)
                        continue;

                    SkillLineEntry const* skill = sSkillLineStore.LookupEntry(ability->SkillLine);
                    if (!skill || skill->categoryId != SKILL_CATEGORY_WEAPON)
                        continue;

                    SpellInfo const* spell = sSpellMgr->GetSpellInfo(ability->Spell);
                    if (!spell || spell->EquippedItemClass != ITEM_CLASS_WEAPON)
                        continue;

                    // The proficiency effect is not always first: e.g. 2H Axes is WEAPON, then PROFICIENCY.
                    bool hasProficiency = false;
                    for (SpellEffectInfo const& effect : spell->GetEffects())
                        hasProficiency |= effect.IsEffect(SPELL_EFFECT_PROFICIENCY);

                    if (!hasProficiency)
                        continue;

                    result.push_back({ ability->SkillLine, ability->Spell });
                }
                return result;
            }();
            return proficiencies;
        }
    }

    void GrantLoginProficiencies(Player* player)
    {
        for (WeaponProficiency const& proficiency : GetWeaponProficiencies())
        {
            if (player->HasSpell(proficiency.spellId))
                continue;

            if (!GetSkillRaceClassInfo(proficiency.skillId, player->getRace(), player->getClass()))
                continue;

            if (!player->HasSkill(proficiency.skillId))
                player->LearnDefaultSkill(proficiency.skillId, 0);

            player->learnSpell(proficiency.spellId);
        }

        for (ArmorGrant const& grant : ArmorGrants)
        {
            if (grant.classId != player->getClass() || player->HasSpell(grant.spellId))
                continue;

            if (!GetSkillRaceClassInfo(grant.skillId, player->getRace(), player->getClass()))
                continue;

            if (!player->HasSkill(grant.skillId))
                player->LearnDefaultSkill(grant.skillId, 0);

            player->learnSpell(grant.spellId);
        }

        // Every Hero can parry (ruling 84B): Parry is a warrior, paladin, hunter, rogue and DK trainer spell that is
        // not a selectable ability
        if (IsHero(player) && !player->HasSpell(SPELL_PARRY))
            player->learnSpell(SPELL_PARRY);
    }
}
