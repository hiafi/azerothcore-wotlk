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

// Custom: Classless Hero HC2 - pins the character creation gate (decision 2A). HC3 - the IsClass answer table
// (decision 8A) against a fake Hero: a set of known kits and a shapeshift form.

#include "EnchantAtonement.h"
#include "EnchantCauterizingFlames.h"
#include "EnchantChampionOfJustice.h"
#include "EnchantCryotherapist.h"
#include "EnchantDarkSurgeon.h"
#include "EnchantGroveRanger.h"
#include "EnchantStewardOfEternity.h"
#include "EnchantVampireLord.h"
#include "HeroMechanics.h"
#include "SharedDefines.h"
#include "gtest/gtest.h"
#include <map>
#include <set>
#include <vector>

namespace
{

TEST(HeroMechanicsTest, TheHeroIsClassTen)
{
    EXPECT_EQ(Hero::CLASS_HERO, 10);
    EXPECT_TRUE(Hero::IsHeroClass(10));
    EXPECT_FALSE(Hero::IsHeroClass(CLASS_WARRIOR));
    EXPECT_FALSE(Hero::IsHeroClass(CLASS_DRUID));
}

TEST(HeroMechanicsTest, ClassicRefusesTheHeroToPlayers)
{
    EXPECT_FALSE(Hero::MayCreateCharacter(Hero::CLASS_HERO, false, false));
    for (uint8 classId : { CLASS_WARRIOR, CLASS_PALADIN, CLASS_DEATH_KNIGHT, CLASS_MAGE, CLASS_DRUID })
        EXPECT_TRUE(Hero::MayCreateCharacter(classId, false, false)) << int(classId);
}

TEST(HeroMechanicsTest, ClassicLetsAGameMasterCreateAHero)
{
    EXPECT_TRUE(Hero::MayCreateCharacter(Hero::CLASS_HERO, false, true));
    EXPECT_TRUE(Hero::MayCreateCharacter(CLASS_WARRIOR, false, true));
}

TEST(HeroMechanicsTest, ClasslessOnlyCreatesHeroes)
{
    for (bool gameMaster : { false, true })
    {
        EXPECT_TRUE(Hero::MayCreateCharacter(Hero::CLASS_HERO, true, gameMaster));
        for (uint8 classId : { CLASS_WARRIOR, CLASS_PALADIN, CLASS_DEATH_KNIGHT, CLASS_MAGE, CLASS_DRUID })
            EXPECT_FALSE(Hero::MayCreateCharacter(classId, true, gameMaster)) << int(classId);
    }
}

// ---- HC9 (ruling 19A): the missing client DLL warning ----

TEST(HeroMechanicsTest, HeroWithoutHelloIsWarned)
{
    EXPECT_TRUE(Hero::ShouldWarnMissingClientDll(true, true, true, false));
    EXPECT_FALSE(Hero::ShouldWarnMissingClientDll(true, true, true, true));
}

TEST(HeroMechanicsTest, NoWarningOutsideAHeroWithAClient)
{
    // A stock class, a headless session, or a server that never offers the extension (no client can say hello).
    EXPECT_FALSE(Hero::ShouldWarnMissingClientDll(false, true, true, false));
    EXPECT_FALSE(Hero::ShouldWarnMissingClientDll(true, false, true, false));
    EXPECT_FALSE(Hero::ShouldWarnMissingClientDll(true, true, false, false));
}

// ---- HC3: the IsClass answer table ----

struct FakeHero
{
    std::set<Hero::Kit> kits;
    ShapeshiftForm form = FORM_NONE;

    Optional<bool> Answer(Classes playerClass, ClassContext context) const
    {
        return Hero::AnswerIsClass(playerClass, context, form, [this](Hero::Kit kit) { return kits.count(kit) != 0; });
    }

    // What Player::IsClass returns: the answer, or the class compare (always false for a Hero).
    bool IsClass(Classes playerClass, ClassContext context) const
    {
        return Answer(playerClass, context).value_or(false);
    }
};

FakeHero HeroInForm(ShapeshiftForm form)
{
    FakeHero hero;
    hero.form = form;
    return hero;
}

constexpr Classes ALL_CLASSES[] = { CLASS_WARRIOR, CLASS_PALADIN, CLASS_HUNTER, CLASS_ROGUE, CLASS_PRIEST,
    CLASS_DEATH_KNIGHT, CLASS_SHAMAN, CLASS_MAGE, CLASS_WARLOCK, CLASS_DRUID };

TEST(HeroMechanicsTest, EveryHeroHasRunesInEveryForm)
{
    for (ShapeshiftForm form : { FORM_NONE, FORM_CAT, FORM_DIREBEAR, FORM_BATTLESTANCE, FORM_SHADOW })
        EXPECT_TRUE(HeroInForm(form).IsClass(CLASS_DEATH_KNIGHT, CLASS_CONTEXT_ABILITY)) << int(form);
}

TEST(HeroMechanicsTest, AbilityFollowsTheKnownKit)
{
    struct Row { Classes playerClass; Hero::Kit kit; };
    for (Row row : { Row{ CLASS_ROGUE, Hero::Kit::Rogue }, Row{ CLASS_DRUID, Hero::Kit::DruidForm },
                     Row{ CLASS_PRIEST, Hero::Kit::Priest }, Row{ CLASS_PALADIN, Hero::Kit::Paladin },
                     Row{ CLASS_SHAMAN, Hero::Kit::Shaman }, Row{ CLASS_HUNTER, Hero::Kit::Hunter } })
    {
        EXPECT_FALSE(FakeHero{}.IsClass(row.playerClass, CLASS_CONTEXT_ABILITY)) << int(row.playerClass);
        EXPECT_TRUE(FakeHero{ { row.kit } }.IsClass(row.playerClass, CLASS_CONTEXT_ABILITY)) << int(row.playerClass);
    }

    // A kit answers only its own class.
    FakeHero rogue{ { Hero::Kit::Rogue } };
    EXPECT_FALSE(rogue.IsClass(CLASS_DRUID, CLASS_CONTEXT_ABILITY));
    EXPECT_FALSE(rogue.IsClass(CLASS_PRIEST, CLASS_CONTEXT_ABILITY));
}

TEST(HeroMechanicsTest, MageAndWarlockAbilityHaveNoAnswer)
{
    std::set<Hero::Kit> everything = { Hero::Kit::Rogue, Hero::Kit::DruidForm, Hero::Kit::Priest, Hero::Kit::Paladin,
        Hero::Kit::Shaman, Hero::Kit::Hunter, Hero::Kit::Moonglade, Hero::Kit::Counterattack };
    EXPECT_FALSE(FakeHero{ everything }.Answer(CLASS_MAGE, CLASS_CONTEXT_ABILITY).has_value());
    EXPECT_FALSE(FakeHero{ everything }.Answer(CLASS_WARLOCK, CLASS_CONTEXT_ABILITY).has_value());
}

TEST(HeroMechanicsTest, WarriorRageConstantsOutsideBear)
{
    for (ShapeshiftForm form : { FORM_NONE, FORM_BATTLESTANCE, FORM_DEFENSIVESTANCE, FORM_BERSERKERSTANCE, FORM_CAT })
        EXPECT_TRUE(HeroInForm(form).IsClass(CLASS_WARRIOR, CLASS_CONTEXT_ABILITY)) << int(form);

    EXPECT_FALSE(HeroInForm(FORM_BEAR).IsClass(CLASS_WARRIOR, CLASS_CONTEXT_ABILITY));
    EXPECT_FALSE(HeroInForm(FORM_DIREBEAR).IsClass(CLASS_WARRIOR, CLASS_CONTEXT_ABILITY));
}

TEST(HeroMechanicsTest, ReactiveStates)
{
    // No combo point on a dodge (warrior), Riposte lights on a dodge (rogue, as rogue_hooks.cpp answers).
    FakeHero hero{ { Hero::Kit::Rogue, Hero::Kit::Hunter } };
    EXPECT_EQ(hero.Answer(CLASS_WARRIOR, CLASS_CONTEXT_ABILITY_REACTIVE), Optional<bool>(false));
    EXPECT_EQ(hero.Answer(CLASS_ROGUE, CLASS_CONTEXT_ABILITY_REACTIVE), Optional<bool>(false));

    // A parry lights the hunter parry state only for Counterattack.
    EXPECT_FALSE(hero.IsClass(CLASS_HUNTER, CLASS_CONTEXT_ABILITY_REACTIVE));
    EXPECT_TRUE(FakeHero{ { Hero::Kit::Counterattack } }.IsClass(CLASS_HUNTER, CLASS_CONTEXT_ABILITY_REACTIVE));
}

// The StatSystem.cpp attack power chains take the first true branch, in this order. These are copies of
// Player::UpdateAttackPowerAndDamage (StatSystem.cpp:367-404 at HC3): a merge that touches those lines must update
// them, or these tests keep passing against the old order.
char const* MeleeApBranch(FakeHero const& hero)
{
    if (hero.IsClass(CLASS_PALADIN, CLASS_CONTEXT_STATS) || hero.IsClass(CLASS_DEATH_KNIGHT, CLASS_CONTEXT_STATS) ||
        hero.IsClass(CLASS_WARRIOR, CLASS_CONTEXT_STATS))
        return "warrior";

    if (hero.IsClass(CLASS_HUNTER, CLASS_CONTEXT_STATS) || hero.IsClass(CLASS_SHAMAN, CLASS_CONTEXT_STATS) ||
        hero.IsClass(CLASS_ROGUE, CLASS_CONTEXT_STATS))
        return "hunter";

    if (hero.IsClass(CLASS_DRUID, CLASS_CONTEXT_STATS))
        return "druid";

    return "none";
}

char const* RangedApBranch(FakeHero const& hero)
{
    if (hero.IsClass(CLASS_HUNTER, CLASS_CONTEXT_STATS))
        return "hunter";

    if (hero.IsClass(CLASS_ROGUE, CLASS_CONTEXT_STATS) || hero.IsClass(CLASS_WARRIOR, CLASS_CONTEXT_STATS))
        return "rogue";

    if (hero.IsClass(CLASS_DRUID, CLASS_CONTEXT_STATS))
        return "druid";

    return "agility";
}

TEST(HeroMechanicsTest, AttackPowerChains)
{
    for (ShapeshiftForm form : { FORM_NONE, FORM_BATTLESTANCE, FORM_MOONKIN, FORM_GHOSTWOLF, FORM_SHADOW })
    {
        EXPECT_STREQ(MeleeApBranch(HeroInForm(form)), "warrior") << int(form);
        EXPECT_STREQ(RangedApBranch(HeroInForm(form)), "hunter") << int(form);
    }

    for (ShapeshiftForm form : { FORM_CAT, FORM_BEAR, FORM_DIREBEAR })
    {
        EXPECT_STREQ(MeleeApBranch(HeroInForm(form)), "druid") << int(form);
        EXPECT_STREQ(RangedApBranch(HeroInForm(form)), "druid") << int(form);
    }
}

TEST(HeroMechanicsTest, MeleeAttackPowerFollowsTheFocusChain)
{
    using Hero::StatFocus;
    // Stock classes (no focus) keep their own chain: +0 on the Warrior branch.
    static_assert(Hero::MeleeAttackPowerFocusChainBonus(StatFocus::None, 60.0f, 123.0f, 369.0f) == 0.0f);

    auto const warriorChain = [](float level, float str) { return level * 3.0f + str * 2.0f - 20.0f; };
    auto const rogueChain = [](float level, float str, float agi) { return level * 2.0f + str + agi - 20.0f; };
    auto const heroAp = [&](StatFocus focus, float level, float str, float agi)
    {
        return warriorChain(level, str) + Hero::MeleeAttackPowerFocusChainBonus(focus, level, str, agi);
    };

    // 100A, level 60, the HC11 census twins. Strength: the Warrior chain (Prot 914, as a stock warrior).
    EXPECT_FLOAT_EQ(heroAp(StatFocus::Strength, 60.0f, 377.0f, 127.0f), 914.0f);
    // Agility and Hybrid (105B): the Rogue chain, also where it is lower than the Warrior chain.
    EXPECT_FLOAT_EQ(heroAp(StatFocus::Agility, 60.0f, 123.0f, 369.0f), 592.0f);
    EXPECT_FLOAT_EQ(heroAp(StatFocus::Hybrid, 60.0f, 123.0f, 369.0f), rogueChain(60.0f, 123.0f, 369.0f));
    EXPECT_FLOAT_EQ(heroAp(StatFocus::Agility, 60.0f, 377.0f, 127.0f), rogueChain(60.0f, 377.0f, 127.0f));
    // Intellect and Spirit: the caster chain, Str - 10.
    EXPECT_FLOAT_EQ(heroAp(StatFocus::Intellect, 60.0f, 120.0f, 130.0f), 110.0f);
    EXPECT_FLOAT_EQ(heroAp(StatFocus::Spirit, 80.0f, 174.0f, 189.0f), 164.0f);
}

TEST(HeroMechanicsTest, DruidStatsHoldsInEveryForm)
{
    // Player::_ApplyItemBonuses adds and removes a weapon's feral attack power under this answer.
    for (ShapeshiftForm form : { FORM_NONE, FORM_CAT, FORM_DIREBEAR, FORM_BATTLESTANCE })
        EXPECT_TRUE(HeroInForm(form).IsClass(CLASS_DRUID, CLASS_CONTEXT_STATS)) << int(form);

    // Mental Quickness (Shaman or Paladin) and the caster branch stay off.
    for (Classes playerClass : { CLASS_SHAMAN, CLASS_PALADIN, CLASS_MAGE, CLASS_PRIEST, CLASS_WARLOCK, CLASS_ROGUE,
                                 CLASS_DEATH_KNIGHT })
        EXPECT_FALSE(FakeHero{}.IsClass(playerClass, CLASS_CONTEXT_STATS)) << int(playerClass);
}

TEST(HeroMechanicsTest, MoongladeNeedsTheTeleport)
{
    for (ClassContext context : { CLASS_CONTEXT_TAXI, CLASS_CONTEXT_QUEST })
    {
        EXPECT_FALSE(FakeHero{ { Hero::Kit::DruidForm } }.IsClass(CLASS_DRUID, context));
        EXPECT_TRUE(FakeHero{ { Hero::Kit::Moonglade } }.IsClass(CLASS_DRUID, context));
        EXPECT_FALSE(FakeHero{ { Hero::Kit::Moonglade } }.IsClass(CLASS_DEATH_KNIGHT, context));
    }
}

TEST(HeroMechanicsTest, ClassOnlyContextsHaveNoAnswer)
{
    // Ebon Hold start, teleports, graveyards, talent points, pets, armor, weapon swap, trainers. (Relics and shields
    // answer since HC8, below.)
    FakeHero hero{ { Hero::Kit::Rogue, Hero::Kit::DruidForm, Hero::Kit::Hunter, Hero::Kit::Moonglade } };
    for (ClassContext context : { CLASS_CONTEXT_NONE, CLASS_CONTEXT_INIT, CLASS_CONTEXT_TELEPORT, CLASS_CONTEXT_SKILL,
                                  CLASS_CONTEXT_TALENT_POINT_CALC, CLASS_CONTEXT_PET, CLASS_CONTEXT_PET_CHARM,
                                  CLASS_CONTEXT_EQUIP_ARMOR_CLASS, CLASS_CONTEXT_WEAPON_SWAP, CLASS_CONTEXT_GRAVEYARD,
                                  CLASS_CONTEXT_CLASS_TRAINER })
        for (Classes playerClass : ALL_CLASSES)
            EXPECT_FALSE(hero.Answer(playerClass, context).has_value()) << int(context) << " " << int(playerClass);
}

// ---- HC8: relics and shields (ruling 15A) ----

TEST(HeroMechanicsTest, RelicsFollowTheClassAbilitiesTheHeroKnows)
{
    struct Row { Classes playerClass; Hero::Kit kit; };
    Row const rows[] = { { CLASS_PALADIN, Hero::Kit::PaladinLine }, { CLASS_DRUID, Hero::Kit::DruidLine },
                         { CLASS_SHAMAN, Hero::Kit::ShamanLine }, { CLASS_WARLOCK, Hero::Kit::WarlockLine },
                         { CLASS_DEATH_KNIGHT, Hero::Kit::DeathKnightLine } };
    for (Row row : rows)
    {
        EXPECT_FALSE(FakeHero{}.IsClass(row.playerClass, CLASS_CONTEXT_EQUIP_RELIC)) << int(row.playerClass);
        EXPECT_TRUE(FakeHero{ { row.kit } }.IsClass(row.playerClass, CLASS_CONTEXT_EQUIP_RELIC))
            << int(row.playerClass);
        EXPECT_EQ(Hero::KitLineClass(row.kit), row.playerClass);
        EXPECT_TRUE(Hero::GetKitKeySpells(row.kit).empty());
    }

    // A relic kit answers only its own relic type, and the ability kits (Righteous Fury, a druid form) are not relic
    // kits: in game the Hero holds the class line whenever it knows such a spell, so both kits come together there.
    FakeHero paladin{ { Hero::Kit::PaladinLine, Hero::Kit::Paladin, Hero::Kit::DruidForm } };
    EXPECT_TRUE(paladin.IsClass(CLASS_PALADIN, CLASS_CONTEXT_EQUIP_RELIC));
    for (Classes other : { CLASS_DRUID, CLASS_SHAMAN, CLASS_WARLOCK, CLASS_DEATH_KNIGHT })
        EXPECT_FALSE(paladin.IsClass(other, CLASS_CONTEXT_EQUIP_RELIC)) << int(other);

    // Classes without a relic type: no answer.
    for (Classes other : { CLASS_WARRIOR, CLASS_HUNTER, CLASS_ROGUE, CLASS_PRIEST, CLASS_MAGE })
        EXPECT_FALSE(paladin.Answer(other, CLASS_CONTEXT_EQUIP_RELIC).has_value()) << int(other);

    // The key-spell kits have no line class.
    for (Hero::Kit kit : { Hero::Kit::Rogue, Hero::Kit::DruidForm, Hero::Kit::Paladin, Hero::Kit::Moonglade })
        EXPECT_EQ(Hero::KitLineClass(kit), CLASS_NONE);
}

TEST(HeroMechanicsTest, EveryHeroCarriesAShield)
{
    for (Classes shieldClass : { CLASS_WARRIOR, CLASS_PALADIN, CLASS_SHAMAN })
        EXPECT_TRUE(FakeHero{}.IsClass(shieldClass, CLASS_CONTEXT_EQUIP_SHIELDS)) << int(shieldClass);

    for (Classes other : { CLASS_HUNTER, CLASS_ROGUE, CLASS_PRIEST, CLASS_DEATH_KNIGHT, CLASS_MAGE, CLASS_WARLOCK,
                           CLASS_DRUID })
        EXPECT_FALSE(FakeHero{}.Answer(other, CLASS_CONTEXT_EQUIP_SHIELDS).has_value()) << int(other);
}

TEST(HeroMechanicsTest, KnowsIsAskedOnlyWhenNeeded)
{
    int calls = 0;
    auto counting = [&calls](Hero::Kit) { ++calls; return true; };
    Hero::AnswerIsClass(CLASS_DEATH_KNIGHT, CLASS_CONTEXT_ABILITY, FORM_NONE, counting);
    Hero::AnswerIsClass(CLASS_WARRIOR, CLASS_CONTEXT_STATS, FORM_NONE, counting);
    Hero::AnswerIsClass(CLASS_WARRIOR, CLASS_CONTEXT_ABILITY, FORM_NONE, counting);
    EXPECT_EQ(calls, 0);
}

TEST(HeroMechanicsTest, FeralFormsAreCatAndBears)
{
    EXPECT_TRUE(Hero::IsDruidFeralForm(FORM_CAT));
    EXPECT_TRUE(Hero::IsDruidFeralForm(FORM_BEAR));
    EXPECT_TRUE(Hero::IsDruidFeralForm(FORM_DIREBEAR));
    EXPECT_FALSE(Hero::IsDruidFeralForm(FORM_GHOSTWOLF));
    EXPECT_FALSE(Hero::IsDruidFeralForm(FORM_MOONKIN));
    EXPECT_FALSE(Hero::IsDruidFeralForm(FORM_NONE));
}

TEST(HeroMechanicsTest, ActivePowers)
{
    EXPECT_TRUE(Hero::HasActivePowerType(POWER_RAGE));
    EXPECT_TRUE(Hero::HasActivePowerType(POWER_ENERGY));
    EXPECT_TRUE(Hero::HasActivePowerType(POWER_RUNIC_POWER));
    EXPECT_TRUE(Hero::HasActivePowerType(POWER_MANA));
    EXPECT_FALSE(Hero::HasActivePowerType(POWER_FOCUS));
    EXPECT_FALSE(Hero::HasActivePowerType(POWER_HAPPINESS));
    EXPECT_FALSE(Hero::HasActivePowerType(POWER_RUNE));
}

TEST(HeroMechanicsTest, EveryKitHasKeySpells)
{
    std::set<uint32> seen;
    for (Hero::Kit kit : { Hero::Kit::Rogue, Hero::Kit::DruidForm, Hero::Kit::Priest, Hero::Kit::Paladin,
                           Hero::Kit::Shaman, Hero::Kit::Hunter, Hero::Kit::Moonglade, Hero::Kit::Counterattack })
    {
        EXPECT_FALSE(Hero::GetKitKeySpells(kit).empty()) << int(kit);
        for (uint32 spellId : Hero::GetKitKeySpells(kit))
            EXPECT_TRUE(seen.insert(spellId).second) << spellId;
    }
}

// A fake rank chain 100 -> 101 -> 102 and 200 -> 201, for the rank walk KnowsKit runs on each key spell.
uint32 NextRank(uint32 spellId)
{
    switch (spellId)
    {
        case 100: return 101;
        case 101: return 102;
        case 200: return 201;
        default:  return 0;
    }
}

bool KnowsAny(std::set<uint32> const& known, std::initializer_list<uint32> firstRanks)
{
    std::vector<uint32> const ranks(firstRanks);
    return Hero::KnowsAnyRank(ranks, [&known](uint32 spellId) { return known.contains(spellId); }, NextRank);
}

TEST(HeroMechanicsTest, KnowsAnyRankWalksTheChain)
{
    // A higher rank learned alone (a GM .learn) still counts, and so does the first rank.
    EXPECT_TRUE(KnowsAny({ 102 }, { 100 }));
    EXPECT_TRUE(KnowsAny({ 101 }, { 100 }));
    EXPECT_TRUE(KnowsAny({ 100 }, { 100 }));
    // The second key spell's chain counts too.
    EXPECT_TRUE(KnowsAny({ 201 }, { 100, 200 }));
    // Nothing on any chain, or a spell off every chain.
    EXPECT_FALSE(KnowsAny({}, { 100, 200 }));
    EXPECT_FALSE(KnowsAny({ 300 }, { 100, 200 }));
    EXPECT_FALSE(KnowsAny({ 201 }, { 100 }));
    EXPECT_FALSE(KnowsAny({ 100 }, {}));
}

TEST(HeroMechanicsTest, KnowsAnyRankStopsAtTheFirstHit)
{
    int asked = 0;
    std::vector<uint32> const ranks{ 100, 200 };
    EXPECT_TRUE(Hero::KnowsAnyRank(ranks, [&asked](uint32 spellId) { ++asked; return spellId == 101; }, NextRank));
    EXPECT_EQ(asked, 2);
}

// Decision 33B: a Hero's off-bar energy goes out about five times a second, once per 200 ms step of the regen count.
TEST(HeroMechanicsTest, EnergySendStepsEveryTwoHundredMilliseconds)
{
    static_assert(Hero::ENERGY_SEND_STEP_MS == 200);

    EXPECT_FALSE(Hero::CrossesEnergySendStep(150, 50));   // 100 -> 150
    EXPECT_TRUE(Hero::CrossesEnergySendStep(210, 20));    // 190 -> 210
    EXPECT_TRUE(Hero::CrossesEnergySendStep(400, 10));    // 390 -> 400, the boundary itself
    EXPECT_FALSE(Hero::CrossesEnergySendStep(399, 10));   // 389 -> 399
    EXPECT_TRUE(Hero::CrossesEnergySendStep(250, 300));   // a long update from 0
    EXPECT_FALSE(Hero::CrossesEnergySendStep(0, 0));

    // A 10 ms update rate over one 2 s regen tick: ten sends, the last one the tick itself (which Regenerate sends
    // anyway, so the Hero send never runs there).
    int sends = 0;
    for (uint32 count = 10; count <= 2000; count += 10)
        sends += Hero::CrossesEnergySendStep(count, 10) ? 1 : 0;
    EXPECT_EQ(sends, 10);
}

TEST(HeroMechanicsTest, ArchetypeFollowsTheFocus)
{
    // 107A, with the 99C default (Strength).
    EXPECT_EQ(Hero::ArchetypeForFocus(Hero::DEFAULT_STAT_FOCUS), CLASS_WARRIOR);
    EXPECT_EQ(Hero::ArchetypeForFocus(Hero::StatFocus::Strength), CLASS_WARRIOR);
    EXPECT_EQ(Hero::ArchetypeForFocus(Hero::StatFocus::Agility), CLASS_ROGUE);
    EXPECT_EQ(Hero::ArchetypeForFocus(Hero::StatFocus::Intellect), CLASS_MAGE);
    EXPECT_EQ(Hero::ArchetypeForFocus(Hero::StatFocus::Spirit), CLASS_PRIEST);
    EXPECT_EQ(Hero::ArchetypeForFocus(Hero::StatFocus::Hybrid), CLASS_SHAMAN);
}

TEST(HeroMechanicsTest, MeleeRoleFromTankFormOrArchetype)
{
    EXPECT_TRUE(Hero::IsMeleeRole(true, FORM_NONE, CLASS_MAGE));          // a tank is melee whatever its stats
    EXPECT_TRUE(Hero::IsMeleeRole(false, FORM_CAT, CLASS_MAGE));
    EXPECT_TRUE(Hero::IsMeleeRole(false, FORM_DIREBEAR, CLASS_MAGE));
    EXPECT_TRUE(Hero::IsMeleeRole(false, FORM_NONE, CLASS_WARRIOR));
    EXPECT_TRUE(Hero::IsMeleeRole(false, FORM_NONE, CLASS_ROGUE));
    EXPECT_TRUE(Hero::IsMeleeRole(false, FORM_NONE, CLASS_SHAMAN));     // the Hybrid focus
    EXPECT_FALSE(Hero::IsMeleeRole(false, FORM_NONE, CLASS_MAGE));
    EXPECT_FALSE(Hero::IsMeleeRole(false, FORM_NONE, CLASS_PRIEST));
    EXPECT_FALSE(Hero::IsMeleeRole(false, FORM_MOONKIN, CLASS_MAGE));
}

TEST(HeroMechanicsTest, TankAurasLeaveOutBestialFury)
{
    for (uint32 spellId : Hero::TANK_AURAS)
        EXPECT_NE(spellId, uint32(Hero::SPELL_BESTIAL_FURY));
}

// Classless enchants W8 (tank and healer wave, decision 9)
TEST(HeroMechanicsTest, AHealFromDamageEnchantMakesAHealerUnlessItTanks)
{
    EXPECT_TRUE(Hero::HealsByEnchant(true, false));
    EXPECT_FALSE(Hero::HealsByEnchant(true, true));
    EXPECT_FALSE(Hero::HealsByEnchant(false, false));
    EXPECT_FALSE(Hero::HealsByEnchant(false, true));

    std::set<uint32> const expected = {
        MysticEnchants::Atonement::SPELL_ATONEMENT_AURA,
        MysticEnchants::CauterizingFlames::SPELL_CAUTERIZING_FLAMES_AURA,
        MysticEnchants::Cryotherapist::SPELL_CRYOTHERAPIST_AURA,
        MysticEnchants::VampireLord::SPELL_VAMPIRE_LORD_AURA,
        MysticEnchants::GroveRanger::SPELL_GROVE_RANGER_AURA,
        MysticEnchants::DarkSurgeon::SPELL_DARK_SURGEON_AURA,
        MysticEnchants::ChampionOfJustice::SPELL_CHAMPION_OF_JUSTICE_AURA,
        MysticEnchants::StewardOfEternity::SPELL_STEWARD_OF_ETERNITY_AURA,
    };
    std::set<uint32> const listed(std::begin(Hero::HEAL_FROM_DAMAGE_AURAS), std::end(Hero::HEAL_FROM_DAMAGE_AURAS));
    EXPECT_EQ(listed, expected);
}

// HC10, ruling 77B: a Hero may learn in any stock class's tab; no one else gets past the stock class-mask check here.
TEST(HeroMechanicsTest, AHeroMayLearnEveryStockClassTab)
{
    for (uint8 classId = CLASS_WARRIOR; classId <= CLASS_DRUID; ++classId)
    {
        if (Hero::IsHeroClass(classId))
            continue;

        uint32 const tabMask = 1u << (classId - 1);
        EXPECT_TRUE(Hero::MayLearnTalentTabMask(Hero::CLASS_HERO, tabMask)) << int(classId);
        // A stock class asked about another class's tab: still refused (LearnTalent only asks after its own check).
        uint8 const other = classId == CLASS_WARRIOR ? CLASS_MAGE : CLASS_WARRIOR;
        EXPECT_FALSE(Hero::MayLearnTalentTabMask(other, tabMask)) << int(classId);
    }
}

TEST(HeroMechanicsTest, AHeroMayNotLearnATabNoStockClassOwns)
{
    EXPECT_FALSE(Hero::MayLearnTalentTabMask(Hero::CLASS_HERO, 0));            // the pet talent tabs
    EXPECT_FALSE(Hero::MayLearnTalentTabMask(Hero::CLASS_HERO, 1u << 9));      // a class 10 tab (there is none)
}

TEST(HeroMechanicsTest, AHeroNeedsTwoPointsPerTalentRow)
{
    // Systems.md section 11 (ruled 2026-10-27, built in classless-ui H1): row 10 opens at 20 points for a Hero.
    EXPECT_EQ(Hero::TalentRowGateForClass(Hero::CLASS_HERO), 2u);
    EXPECT_EQ(Hero::TalentRowGateForClass(CLASS_NONE), 5u); // TalentRowGate's answer for no player
}

TEST(HeroMechanicsTest, EveryStockClassKeepsTheStockTalentRowGate)
{
    for (uint8 classId : { CLASS_WARRIOR, CLASS_PALADIN, CLASS_HUNTER, CLASS_ROGUE, CLASS_PRIEST, CLASS_DEATH_KNIGHT,
        CLASS_SHAMAN, CLASS_MAGE, CLASS_WARLOCK, CLASS_DRUID })
        EXPECT_EQ(Hero::TalentRowGateForClass(classId), 5u) << int(classId); // MAX_TALENT_RANK
}

namespace SpecTabs
{
    // The 30 stock tabs: class c, page p is tab 1000 + c * 10 + p, except the real TalentTab ids named below.
    constexpr uint32 ARMS = 161;
    constexpr uint32 FURY = 164;
    constexpr uint32 PALADIN_HOLY = 382;
    constexpr uint32 DRUID_FERAL = 281;
    constexpr uint32 DRUID_RESTORATION = 282;

    uint32 TabOf(uint8 classId, uint8 page)
    {
        if (classId == CLASS_WARRIOR && page == 0)
            return ARMS;
        if (classId == CLASS_WARRIOR && page == 1)
            return FURY;
        if (classId == CLASS_PALADIN && page == 0)
            return PALADIN_HOLY;
        if (classId == CLASS_DRUID && page == 1)
            return DRUID_FERAL;
        if (classId == CLASS_DRUID && page == 2)
            return DRUID_RESTORATION;
        return 1000 + classId * 10 + page;
    }

    uint32 PickFrom(std::vector<Hero::LearnedTalent> const& talents, std::set<uint32>* asked = nullptr)
    {
        std::map<uint32, uint32> const points = Hero::PointsPerTab(talents);
        return Hero::PickSpecTab(TabOf, [&](uint32 tab)
        {
            if (asked)
                asked->insert(tab);
            auto itr = points.find(tab);
            return itr != points.end() ? itr->second : 0u;
        });
    }
}

TEST(HeroMechanicsTest, SpecTabWalksAllThirtyStockTabs)
{
    std::set<uint32> asked;
    EXPECT_EQ(SpecTabs::PickFrom({}, &asked), 0u);     // no points: no spec
    EXPECT_EQ(asked.size(), 30u);                       // ten classes, three pages, the Hero's own slot skipped
    EXPECT_EQ(asked.count(1000 + Hero::CLASS_HERO * 10), 0u);
}

TEST(HeroMechanicsTest, SpecTabIsTheTabWithTheMostPoints)
{
    // A healer-profile Hero: Restoration 13, Feral 5, Arms 7 (another class's tree).
    std::vector<Hero::LearnedTalent> talents = {
        { 1, SpecTabs::DRUID_RESTORATION, 5 }, { 2, SpecTabs::DRUID_RESTORATION, 5 },
        { 3, SpecTabs::DRUID_RESTORATION, 3 }, { 4, SpecTabs::DRUID_FERAL, 5 },
        { 5, SpecTabs::ARMS, 5 }, { 6, SpecTabs::ARMS, 2 },
    };
    EXPECT_EQ(SpecTabs::PickFrom(talents), SpecTabs::DRUID_RESTORATION);

    // More points in another class's tree move the spec there: Arms 14, Restoration 13.
    talents.push_back({ 7, SpecTabs::ARMS, 5 });
    talents.push_back({ 8, SpecTabs::ARMS, 2 });
    EXPECT_EQ(SpecTabs::PickFrom(talents), SpecTabs::ARMS);
}

TEST(HeroMechanicsTest, SpecTabTieKeepsTheEarlierClassThenPage)
{
    // Equal points: the lower class id wins (Warrior before Paladin), then the lower page (Arms before Fury).
    EXPECT_EQ(SpecTabs::PickFrom({ { 1, SpecTabs::PALADIN_HOLY, 5 }, { 2, SpecTabs::FURY, 5 } }), SpecTabs::FURY);
    EXPECT_EQ(SpecTabs::PickFrom({ { 1, SpecTabs::FURY, 5 }, { 2, SpecTabs::ARMS, 5 } }), SpecTabs::ARMS);
    EXPECT_EQ(SpecTabs::PickFrom({ { 1, SpecTabs::DRUID_RESTORATION, 3 }, { 2, SpecTabs::PALADIN_HOLY, 3 } }),
        SpecTabs::PALADIN_HOLY);
}

TEST(HeroMechanicsTest, PointsPerTabCountsATalentOnceAtItsHighestRank)
{
    std::vector<Hero::LearnedTalent> const talents = {
        { 1, SpecTabs::ARMS, 1 }, { 1, SpecTabs::ARMS, 3 }, { 1, SpecTabs::ARMS, 2 },   // one talent, three rows
        { 2, SpecTabs::ARMS, 2 }, { 3, SpecTabs::FURY, 4 },
    };
    std::map<uint32, uint32> const points = Hero::PointsPerTab(talents);
    EXPECT_EQ(points.at(SpecTabs::ARMS), 5u);
    EXPECT_EQ(points.at(SpecTabs::FURY), 4u);
    EXPECT_EQ(points.size(), 2u);
    EXPECT_EQ(SpecTabs::PickFrom(talents), SpecTabs::ARMS);
}

namespace SpecFilter
{
    // Stands in for PlayerTalent: State is a PlayerSpellState value, specMask one bit per talent group.
    struct FakeTalent
    {
        uint8 State = 0;
        uint8 specMask = 0;
        bool IsInSpec(uint8 spec) { return specMask & (1 << spec); }
    };

    constexpr uint8 STATE_UNCHANGED = 0;
    constexpr uint8 STATE_NEW = 2;
}

TEST(HeroMechanicsTest, TalentsInSpecSkipsRemovedOtherGroupAndUnknownTalents)
{
    using SpecFilter::FakeTalent;
    FakeTalent unchanged{ SpecFilter::STATE_UNCHANGED, 0b01 };
    FakeTalent fresh{ SpecFilter::STATE_NEW, 0b11 };
    FakeTalent removed{ Hero::TALENT_STATE_REMOVED, 0b01 };
    FakeTalent otherGroup{ SpecFilter::STATE_UNCHANGED, 0b10 };
    FakeTalent unknown{ SpecFilter::STATE_UNCHANGED, 0b01 };
    std::map<uint32, FakeTalent*> const talentMap = {
        { 100, &unchanged }, { 200, &fresh }, { 300, &removed }, { 400, &otherGroup }, { 500, &unknown },
        { 600, nullptr },
    };

    // Spell id s is talent s / 100 in the Arms tab at rank 1; spell 500 is not a talent rank spell.
    auto learnedOf = [](uint32 spellId) -> Optional<Hero::LearnedTalent>
    {
        if (spellId == 500)
            return std::nullopt;

        return Hero::LearnedTalent{ spellId / 100, SpecTabs::ARMS, 1 };
    };

    std::set<uint32> ids;
    for (Hero::LearnedTalent const& talent : Hero::TalentsInSpec(talentMap, 0, learnedOf))
        ids.insert(talent.talentId);

    EXPECT_EQ(ids, (std::set<uint32>{ 1, 2 }));

    ids.clear();
    for (Hero::LearnedTalent const& talent : Hero::TalentsInSpec(talentMap, 1, learnedOf))
        ids.insert(talent.talentId);

    EXPECT_EQ(ids, (std::set<uint32>{ 2, 4 }));
}

TEST(HeroMechanicsTest, AuraRoleOnlyWithNoSpecAndFeralTanksByAura)
{
    // Ruling 78A: the 34A read answers melee and caster only while the Hero has no spec.
    EXPECT_TRUE(Hero::UsesAuraRole(0));
    EXPECT_FALSE(Hero::UsesAuraRole(SpecTabs::ARMS));
    EXPECT_FALSE(Hero::UsesAuraRole(SpecTabs::DRUID_FERAL));

    // The tank read also keeps a Feral Hero, so its Bestial Fury (FORM_BEAR, not a tank aura) never tanks.
    EXPECT_TRUE(Hero::UsesAuraTankRole(0));
    EXPECT_TRUE(Hero::UsesAuraTankRole(SpecTabs::DRUID_FERAL));
    EXPECT_EQ(Hero::TALENT_TAB_DRUID_FERAL, SpecTabs::DRUID_FERAL);
    EXPECT_FALSE(Hero::UsesAuraTankRole(SpecTabs::ARMS));
    EXPECT_FALSE(Hero::UsesAuraTankRole(SpecTabs::DRUID_RESTORATION));
    EXPECT_FALSE(Hero::UsesAuraTankRole(SpecTabs::PALADIN_HOLY));
}

TEST(HeroMechanicsTest, StatFocusPicksTheGtRowClass)
{
    using Hero::StatFocus;
    // 95: Strength reads the Warrior rows, Agility the Rogue rows; 101A Mage and Priest; 105B Shaman.
    EXPECT_EQ(Hero::GtRowClassForFocus(StatFocus::Strength, FORM_NONE), CLASS_WARRIOR);
    EXPECT_EQ(Hero::GtRowClassForFocus(StatFocus::Agility, FORM_NONE), CLASS_ROGUE);
    EXPECT_EQ(Hero::GtRowClassForFocus(StatFocus::Intellect, FORM_NONE), CLASS_MAGE);
    EXPECT_EQ(Hero::GtRowClassForFocus(StatFocus::Spirit, FORM_MOONKIN), CLASS_PRIEST);
    EXPECT_EQ(Hero::GtRowClassForFocus(StatFocus::Hybrid, FORM_GHOSTWOLF), CLASS_SHAMAN);

    // 106A: Cat, Bear and Dire Bear read the Druid rows whatever the focus.
    for (ShapeshiftForm form : { FORM_CAT, FORM_BEAR, FORM_DIREBEAR })
        for (StatFocus focus : { StatFocus::Strength, StatFocus::Agility, StatFocus::Intellect, StatFocus::Hybrid })
            EXPECT_EQ(Hero::GtRowClassForFocus(focus, form), CLASS_DRUID) << int(form) << ' ' << int(focus);

    // Never reached for a Hero (Focus answers the 99C default); a safe answer all the same.
    EXPECT_EQ(Hero::GtRowClassForFocus(StatFocus::None, FORM_NONE), Hero::CLASS_HERO);
}

TEST(HeroMechanicsTest, FocusIdsRoundTripOnTheWire)
{
    using Hero::StatFocus;
    // 1 Strength, 2 Agility, 3 Intellect, 4 Spirit, 5 Hybrid: the CABL ids and the character_hero_focus values
    for (StatFocus focus : { StatFocus::Strength, StatFocus::Agility, StatFocus::Intellect, StatFocus::Spirit,
                             StatFocus::Hybrid })
    {
        Optional<StatFocus> const back = Hero::FocusFromId(Hero::FocusId(focus));
        ASSERT_TRUE(back.has_value()) << int(focus);
        EXPECT_EQ(*back, focus);
        EXPECT_NE(Hero::FocusAuraSpell(focus), 0u);
    }

    EXPECT_EQ(Hero::FocusId(StatFocus::Strength), 1);
    EXPECT_EQ(Hero::FocusId(StatFocus::Hybrid), 5);
    EXPECT_FALSE(Hero::FocusFromId(0).has_value());
    EXPECT_FALSE(Hero::FocusFromId(6).has_value());
    EXPECT_FALSE(Hero::FocusFromId(255).has_value());
    EXPECT_EQ(Hero::FocusAuraSpell(StatFocus::None), 0u);

    // One aura per focus, all different (a swap removes every other one)
    std::set<uint32> const auras(std::begin(Hero::FOCUS_AURAS), std::end(Hero::FOCUS_AURAS));
    EXPECT_EQ(auras.size(), 5u);
    EXPECT_EQ(Hero::FocusAuraSpell(StatFocus::Hybrid), uint32(Hero::SPELL_FOCUS_HYBRID));
}

TEST(HeroMechanicsTest, FocusRequestParse)
{
    using Hero::StatFocus;
    Hero::FocusRequest request = Hero::ParseFocusRequest("FOCUS;3");
    EXPECT_TRUE(request.IsFocus);
    EXPECT_FALSE(request.IsQuery);
    ASSERT_TRUE(request.Focus.has_value());
    EXPECT_EQ(*request.Focus, StatFocus::Intellect);

    request = Hero::ParseFocusRequest("FOCUS;5");
    ASSERT_TRUE(request.Focus.has_value());
    EXPECT_EQ(*request.Focus, StatFocus::Hybrid);

    // A bare FOCUS asks for the current focus (L4): a query, no id
    request = Hero::ParseFocusRequest("FOCUS");
    EXPECT_TRUE(request.IsFocus);
    EXPECT_TRUE(request.IsQuery);
    EXPECT_FALSE(request.Focus.has_value());

    // A focus request with a bad id: INVALID
    for (char const* body : { "FOCUS;", "FOCUS;0", "FOCUS;6", "FOCUS;x", "FOCUS;1;2", "FOCUS;-1", "FOCUS;00001",
                              "FOCUS;1 " })
    {
        request = Hero::ParseFocusRequest(body);
        EXPECT_TRUE(request.IsFocus) << body;
        EXPECT_FALSE(request.IsQuery) << body;
        EXPECT_FALSE(request.Focus.has_value()) << body;
    }

    // Any other command is not a focus request
    for (char const* body : { "HELLO", "GET", "LEARN;100", "FOCUSX;1", "FOCUS\t1", "FOCUS?", "focus;1", "" })
        EXPECT_FALSE(Hero::ParseFocusRequest(body).IsFocus) << body;
}

TEST(HeroMechanicsTest, HybridConversionReadsTheOtherPoolBeforeItsOwn)
{
    // 105B, clarification 2 = A: 1,000 attack power and 400 spell power before the conversions give 500 spell power
    // and 200 attack power. Neither reads the other's converted total, so the result is final (no loop).
    float const attackPower = 1000.0f;
    float const spellPower = 400.0f;
    int32 const spellPowerFromAttackPower = Hero::HybridConversion(attackPower, 50);
    int32 const attackPowerFromSpellPower = Hero::HybridConversion(spellPower, 50);
    EXPECT_EQ(spellPowerFromAttackPower, 500);
    EXPECT_EQ(attackPowerFromSpellPower, 200);

    // Recomputing from the totals minus each own part gives the same parts again (a fixed point after one step).
    float const attackPowerTotal = attackPower + attackPowerFromSpellPower;
    float const spellPowerTotal = spellPower + spellPowerFromAttackPower;
    EXPECT_EQ(Hero::HybridConversion(attackPowerTotal - attackPowerFromSpellPower, 50), spellPowerFromAttackPower);
    EXPECT_EQ(Hero::HybridConversion(spellPowerTotal - spellPowerFromAttackPower, 50), attackPowerFromSpellPower);

    // Rounds down; an empty or negative pool and a zero percent (no Hybrid aura) give nothing.
    EXPECT_EQ(Hero::HybridConversion(101.0f, 50), 50);
    EXPECT_EQ(Hero::HybridConversion(0.0f, 50), 0);
    EXPECT_EQ(Hero::HybridConversion(-40.0f, 50), 0);
    EXPECT_EQ(Hero::HybridConversion(1000.0f, 0), 0);
}

TEST(HeroMechanicsTest, HybridWithMentalQuicknessHoldsOneFixedPoint)
{
    // Review M1: 1,000 melee attack power before the Hybrid's part, 400 gear spell power, Mental Quickness rank 3
    // (25% of attack power as spell power, aura 237) and the Hybrid's 50/50. Each pass mirrors one attack power
    // update: Unit::SpellBaseDamageBonusDone reads the attack power fields (the Hybrid's part included), and the
    // spell-power-to-attack-power conversion subtracts the Hybrid's own spell power part and what Mental Quickness
    // took from the attack power part. The part stays 50% x (400 + 25% x 1,000) = 325 on every pass.
    int32 const attackPowerBefore = 1000;
    int32 const gearSpellPower = 400;
    int32 const mentalQuickness = 25;
    for (float multiplier : { 0.0f, 0.1f })
    {
        int32 fromSpellPower = 0;
        float const totalBefore = attackPowerBefore * (1.0f + multiplier);
        int32 const spellPowerFromAttackPower = Hero::HybridConversion(totalBefore, 50);
        int32 const expected = Hero::HybridConversion(gearSpellPower + int32(totalBefore * 25.0f / 100.0f), 50);
        for (int pass = 0; pass < 6; ++pass)
        {
            int32 const attackPowerFields = attackPowerBefore + fromSpellPower;
            int32 const sheetSpellPower = gearSpellPower +
                int32(attackPowerFields * (1.0f + multiplier) * float(mentalQuickness) / 100.0f) +
                spellPowerFromAttackPower;
            int32 const spellPowerBefore = sheetSpellPower - spellPowerFromAttackPower -
                Hero::SpellPowerFromHybridAttackPowerPart(attackPowerFields, fromSpellPower, multiplier,
                    mentalQuickness);
            fromSpellPower = Hero::HybridConversion(float(spellPowerBefore), 50);
            EXPECT_EQ(fromSpellPower, expected) << "multiplier " << multiplier << " pass " << pass;
        }
    }

    // No aura, no part, or a negative attack power: nothing to take back.
    EXPECT_EQ(Hero::SpellPowerFromHybridAttackPowerPart(1325, 325, 0.0f, 0), 0);
    EXPECT_EQ(Hero::SpellPowerFromHybridAttackPowerPart(1000, 0, 0.0f, 25), 0);
    EXPECT_EQ(Hero::SpellPowerFromHybridAttackPowerPart(1325, 325, 0.0f, 25), 81);
    EXPECT_EQ(Hero::SpellPowerFromHybridAttackPowerPart(-50, 325, 0.0f, 25), 0);
}

TEST(HeroMechanicsTest, TheDefaultFocusIsStrength)
{
    // 99C: a Hero that never picked reads Strength (the Warrior chain and rows)
    EXPECT_EQ(Hero::DEFAULT_STAT_FOCUS, Hero::StatFocus::Strength);
    EXPECT_EQ(Hero::FocusAuraSpell(Hero::DEFAULT_STAT_FOCUS), uint32(Hero::SPELL_FOCUS_STRENGTH));
}

TEST(HeroMechanicsTest, AnEndingStealthFormGivesTheCoveredFormBack)
{
    std::vector<ShapeshiftForm> const none;
    std::vector<ShapeshiftForm> const stance = { FORM_BATTLESTANCE };
    std::vector<ShapeshiftForm> const cat = { FORM_CAT };
    // Stealth ends inside a Shadow Dance started from Battle Stance: the Dance is the newer one and still holds
    std::vector<ShapeshiftForm> const stanceAndDance = { FORM_BATTLESTANCE, FORM_STEALTH };

    EXPECT_EQ(Hero::CoveredForm(true, FORM_STEALTH, stance), FORM_BATTLESTANCE);
    EXPECT_EQ(Hero::CoveredForm(true, FORM_STEALTH, cat), FORM_CAT);
    EXPECT_EQ(Hero::CoveredForm(true, FORM_STEALTH, stanceAndDance), FORM_STEALTH);
    // Nothing covered: the stock reset already set no form
    EXPECT_EQ(Hero::CoveredForm(true, FORM_STEALTH, none), FORM_NONE);
    // Another form ending, or a stock class: stock only
    EXPECT_EQ(Hero::CoveredForm(true, FORM_CAT, stance), FORM_NONE);
    EXPECT_EQ(Hero::CoveredForm(false, FORM_STEALTH, stance), FORM_NONE);
}

}
