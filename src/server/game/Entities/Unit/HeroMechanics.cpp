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
#include "Chat.h"
#include "DatabaseEnv.h"
#include "DBCStores.h"
#include "DruidMechanics.h"
#include "EnchantBearGate.h"
#include "HeroAbilities.h"
#include "HeroPets.h"
#include "Log.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "StringFormat.h"
#include "WorldPacket.h"
#include "WorldSession.h"
#include <array>
#include <limits>
#include <string>
#include <vector>

static_assert(Hero::TALENT_STATE_REMOVED == PLAYERSPELL_REMOVED);
static_assert(Hero::TALENT_TAB_DRUID_FERAL == TALENT_TREE_DRUID_FERAL_COMBAT);
static_assert(Hero::STOCK_TALENT_ROW_GATE == MAX_TALENT_RANK, "a stock class keeps the stock row gate");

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

    namespace
    {
        std::string const FocusStateKey = "Hero.StatFocus";

        // A Hero's foci per talent group (StatFocus::None = not chosen) and the Hybrid cache, on the Player itself
        // (Object::CustomData), so it lives and dies with the object: nothing to clean up at logout.
        struct FocusState : DataMap::Base
        {
            std::array<StatFocus, MAX_TALENT_SPECS> Chosen{};
            float AttackPowerBeforeSpellPower = 0.0f;   // melee attack power before the Hybrid's spell power part
            int32 AttackPowerFromSpellPower = 0;        // the Hybrid's spell power part of melee attack power
            bool RefreshingHybrid = false;
            // The mana saved at logout, read at load: Player::LoadFromDB clamps it to the maximum before the focus
            // aura (Intellect: +10% maximum mana) is applied at login, and ApplyFocus gives the rest back.
            Optional<uint32> SavedMana;
        };

        FocusState const* FindFocusState(Player const* player)
        {
            return player->CustomData.Get<FocusState>(FocusStateKey);
        }

        FocusState& GetFocusState(Player* player)
        {
            return *player->CustomData.GetDefault<FocusState>(FocusStateKey);
        }

        StatFocus ChosenFocus(Player const* player)
        {
            FocusState const* state = FindFocusState(player);
            uint8 const group = player->GetActiveSpec();
            return state && group < MAX_TALENT_SPECS ? state->Chosen[group] : StatFocus::None;
        }

        int32 HybridPct(Player const* player, SpellEffIndex effIndex)
        {
            AuraEffect const* effect = player->GetAuraEffect(SPELL_FOCUS_HYBRID, effIndex);
            return effect ? effect->GetAmount() : 0;
        }

        // The character sheet's spell damage (the lowest magic school) before both Hybrid conversions: without the
        // Hybrid's attack power part (both terms read the same cached attack power, so it cancels exactly) and without
        // what a stock attack power to spell power aura (Mental Quickness) reads from the Hybrid's spell power part of
        // the attack power fields, so that part never feeds itself (M1).
        int32 SpellPowerBeforeHybrid(Player* player)
        {
            FocusState const* state = FindFocusState(player);
            int32 const fromSpellPower = state ? state->AttackPowerFromSpellPower : 0;
            int32 const attackPower = player->GetInt32Value(UNIT_FIELD_ATTACK_POWER) +
                player->GetInt32Value(UNIT_FIELD_ATTACK_POWER_MODS);
            float const multiplier = player->GetFloatValue(UNIT_FIELD_ATTACK_POWER_MULTIPLIER);

            int32 lowest = std::numeric_limits<int32>::max();
            for (uint8 school = SPELL_SCHOOL_HOLY; school < MAX_SPELL_SCHOOL; ++school)
            {
                SpellSchoolMask const mask = SpellSchoolMask(1 << school);
                int32 const fromAura = SpellPowerFromHybridAttackPowerPart(attackPower, fromSpellPower, multiplier,
                    player->GetTotalAuraModifierByMiscMask(SPELL_AURA_MOD_SPELL_DAMAGE_OF_ATTACK_POWER, mask));
                lowest = std::min(lowest, player->SpellBaseDamageBonusDone(mask) - fromAura);
            }

            return lowest - HybridSpellPowerFromAttackPower(player);
        }
    }

    StatFocus Focus(Player const* player)
    {
        if (!IsHero(player))
            return StatFocus::None;

        StatFocus const chosen = ChosenFocus(player);
        return chosen != StatFocus::None ? chosen : DEFAULT_STAT_FOCUS;
    }

    bool HasChosenFocus(Player const* player)
    {
        return IsHero(player) && ChosenFocus(player) != StatFocus::None;
    }

    void SetFocus(Player* player, StatFocus focus, bool persist)
    {
        uint8 const group = player ? player->GetActiveSpec() : 0;
        if (!IsHero(player) || !FocusFromId(FocusId(focus)) || group >= MAX_TALENT_SPECS)
            return;

        GetFocusState(player).Chosen[group] = focus;
        if (persist)
        {
            CharacterDatabasePreparedStatement* stmt = CharacterDatabase.GetPreparedStatement(CHAR_REP_HERO_FOCUS);
            stmt->SetData(0, player->GetGUID().GetCounter());
            stmt->SetData(1, group);
            stmt->SetData(2, FocusId(focus));
            CharacterDatabase.Execute(stmt);
        }

        ApplyFocus(player);
    }

    void LoadFocus(Player* player)
    {
        if (!IsHero(player))
            return;

        FocusState& state = GetFocusState(player);
        state.Chosen.fill(StatFocus::None);
        state.SavedMana.reset();

        // One row per stored talent group, or one row with a NULL group when none is stored; every row carries the
        // character's saved mana.
        CharacterDatabasePreparedStatement* stmt = CharacterDatabase.GetPreparedStatement(CHAR_SEL_HERO_FOCUS);
        stmt->SetData(0, player->GetGUID().GetCounter());
        PreparedQueryResult result = CharacterDatabase.Query(stmt);
        if (!result)
            return;

        state.SavedMana = result->Fetch()[0].Get<uint32>();
        do
        {
            Field* fields = result->Fetch();
            if (fields[1].IsNull())
                continue;

            uint8 const group = fields[1].Get<uint8>();
            Optional<StatFocus> const focus = FocusFromId(fields[2].Get<uint8>());
            if (group >= MAX_TALENT_SPECS || !focus)
            {
                LOG_WARN("entities.player", "character_hero_focus: {} has talent group {} focus {}, ignored",
                    player->GetGUID().ToString(), group, fields[2].Get<uint8>());
                continue;
            }

            state.Chosen[group] = *focus;
        } while (result->NextRow());
    }

    void ApplyFocus(Player* player)
    {
        if (!IsHero(player))
            return;

        uint32 const keep = FocusAuraSpell(Focus(player));
        for (uint32 spellId : FOCUS_AURAS)
            if (spellId != keep)
                player->RemoveAurasDueToSpell(spellId);

        if (keep && !player->HasAura(keep))
            player->AddAura(keep, player);

        // The enchant clauses that need a focus, before the stats are summed up (classless enchants W8)
        MysticEnchants::SyncFocusAuras(player);
        RefreshFocusStats(player);

        // The first apply after the load (login): the mana the load clamped to the maximum without the focus aura
        if (FocusState const* state = FindFocusState(player); state && state->SavedMana)
        {
            uint32 const saved = std::min(*state->SavedMana, player->GetMaxPower(POWER_MANA));
            if (saved > player->GetPower(POWER_MANA))
                player->SetPower(POWER_MANA, saved);

            GetFocusState(player).SavedMana.reset();
        }

        SendFocus(player);
    }

    void DeleteFocus(CharacterDatabaseTransaction trans, uint32 guidLow)
    {
        CharacterDatabasePreparedStatement* stmt = CharacterDatabase.GetPreparedStatement(CHAR_DEL_HERO_FOCUS);
        stmt->SetData(0, guidLow);
        trans->Append(stmt);
    }

    StatFocus StoredFocus(Player const* player, uint8 group)
    {
        FocusState const* state = IsHero(player) ? FindFocusState(player) : nullptr;
        return state && group < MAX_TALENT_SPECS ? state->Chosen[group] : StatFocus::None;
    }

    void RestoreFocus(Player* player, uint8 group, StatFocus focus, CharacterDatabaseTransaction trans)
    {
        if (!IsHero(player) || group >= MAX_TALENT_SPECS)
            return;

        GetFocusState(player).Chosen[group] = focus;

        CharacterDatabasePreparedStatement* stmt = nullptr;
        if (focus == StatFocus::None)
        {
            stmt = CharacterDatabase.GetPreparedStatement(CHAR_DEL_HERO_FOCUS_GROUP);
            stmt->SetData(0, player->GetGUID().GetCounter());
            stmt->SetData(1, group);
        }
        else
        {
            stmt = CharacterDatabase.GetPreparedStatement(CHAR_REP_HERO_FOCUS);
            stmt->SetData(0, player->GetGUID().GetCounter());
            stmt->SetData(1, group);
            stmt->SetData(2, FocusId(focus));
        }

        trans->Append(stmt);
        if (group == player->GetActiveSpec())
            ApplyFocus(player);
    }

    void SendFocus(Player* player)
    {
        if (!IsHero(player))
            return;

        WorldSession* session = player->GetSession();
        if (!session || session->IsSocketClosed())
            return;

        WorldPacket data;
        ChatHandler::BuildChatPacket(data, CHAT_MSG_WHISPER, LANG_ADDON, player, player,
            Acore::StringFormat("CABL\tFOCUS;{}", FocusId(Focus(player))));
        player->SendDirectMessage(&data);
    }

    int32 HybridSpellPowerFromAttackPower(Unit const* unit)
    {
        if (!IsHero(unit))
            return 0;

        Player const* player = unit->ToPlayer();
        if (Focus(player) != StatFocus::Hybrid)
            return 0;

        FocusState const* state = FindFocusState(player);
        return state ? HybridConversion(state->AttackPowerBeforeSpellPower, HybridPct(player, EFFECT_0)) : 0;
    }

    void ApplyHybridAttackPower(Player* player, float baseAttackPower, float& attackPowerMod,
        float attackPowerMultiplier, bool ranged)
    {
        if (ranged || !IsHero(player))
            return;

        if (Focus(player) != StatFocus::Hybrid)
        {
            if (FindFocusState(player))
            {
                FocusState& state = GetFocusState(player);
                state.AttackPowerBeforeSpellPower = 0.0f;
                state.AttackPowerFromSpellPower = 0;
            }

            return;
        }

        // Before the cache moves: SpellPowerBeforeHybrid subtracts the part it reads from the old cache
        int32 const spellPower = SpellPowerBeforeHybrid(player);
        FocusState& state = GetFocusState(player);
        state.AttackPowerBeforeSpellPower = std::max(0.0f, (baseAttackPower + attackPowerMod) *
            (1.0f + attackPowerMultiplier));
        state.AttackPowerFromSpellPower = HybridConversion(float(spellPower), HybridPct(player, EFFECT_1));
        attackPowerMod += float(state.AttackPowerFromSpellPower);
    }

    void RefreshHybridAttackPower(Unit* unit)
    {
        if (!IsHero(unit))
            return;

        Player* player = unit->ToPlayer();
        if (Focus(player) != StatFocus::Hybrid)
            return;

        FocusState& state = GetFocusState(player);
        if (state.RefreshingHybrid)
            return;

        int32 const fromSpellPower = HybridConversion(float(SpellPowerBeforeHybrid(player)),
            HybridPct(player, EFFECT_1));
        if (fromSpellPower == state.AttackPowerFromSpellPower)
            return;

        state.RefreshingHybrid = true;
        player->UpdateAttackPowerAndDamage(false);
        state.RefreshingHybrid = false;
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

    void RestoreCoveredForm(Unit* unit, ShapeshiftForm ended)
    {
        if (!IsHero(unit) || !unit->IsInWorld() || unit->IsDuringRemoveFromWorld())
            return;

        // The ending effect is already off this list. Copied: the form's passives are cast below.
        std::vector<AuraEffect const*> effects;
        std::vector<ShapeshiftForm> forms;
        for (AuraEffect const* effect : unit->GetAuraEffectsByType(SPELL_AURA_MOD_SHAPESHIFT))
        {
            effects.push_back(effect);
            forms.push_back(ShapeshiftForm(effect->GetMiscValue()));
        }

        ShapeshiftForm const covered = CoveredForm(true, ended, forms);
        if (covered == FORM_NONE)
            return;

        unit->SetShapeshiftForm(covered);
        // The removal has just stripped every passive bound to a form
        effects.back()->HandleShapeshiftBoosts(unit, true);
        // The Druid hook skips a removal while another form aura is up (druid_hooks.cpp)
        Druid::OnFeralFormChanged(unit->ToPlayer(), true);
        // An enchant slotted while the form was covered
        MysticEnchants::BearGate::Sync(unit->ToPlayer());
    }

    bool IsTankNow(Player const* hero)
    {
        for (uint32 spellId : TANK_AURAS)
            if (hero->HasAura(spellId))
                return true;

        return false;
    }

    bool IsHealerByEnchant(Player const* hero)
    {
        bool const enchanted = std::any_of(std::begin(HEAL_FROM_DAMAGE_AURAS), std::end(HEAL_FROM_DAMAGE_AURAS),
            [hero](uint32 spellId) { return hero->HasAura(spellId); });
        return HealsByEnchant(enchanted, IsTankNow(hero));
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

    uint32 TalentRowGate(Player const* player)
    {
        return TalentRowGateForClass(player ? player->getClass() : uint8(CLASS_NONE));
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
