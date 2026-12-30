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

// Custom: classless enchants W11, a form an enchant teaches - when the form ends with the enchant still slotted, on a
// real Player (EnchantFormGate.h). Two listeners on one form, as Curse of Arugal registers them.

#include "EnchantFormGate.h"
#include "IntegrationTestFixture.h"
#include "SpellAuras.h"
#include "SpellInfoTestHelper.h"
#include "gtest/gtest.h"
#include <memory>
#include <vector>

namespace
{
using namespace MysticEnchants;

constexpr uint32 ENCHANT_AURA = 900101;
constexpr uint32 FORM = 900102;

bool FormClause = true;
bool BonusClause = true;

class EnchantFormGateEndTest : public IntegrationTestFixture
{
protected:
    void SetUp() override
    {
        IntegrationTestFixture::SetUp();
        FormClause = true;
        BonusClause = true;

        // Listeners are never removed: once for the whole run.
        static bool const registered = []
        {
            FormGate::Register({ ENCHANT_AURA, [](Player const*) { return FormClause; }, FORM });
            FormGate::Register({ ENCHANT_AURA, [](Player const*) { return BonusClause; }, FORM });
            return true;
        }();
        ASSERT_TRUE(registered);

        _duration.Duration[0] = -1;
        _duration.Duration[1] = -1;
        _duration.Duration[2] = -1;
        _player = CreateTestPlayer();
    }

    void TearDown() override
    {
        _player->RemoveAllAuras();
        IntegrationTestFixture::TearDown();
    }

    void Give(uint32 spellId)
    {
        _spells.push_back(SpellInfoBuilder()
            .WithId(spellId)
            .WithEffect(0, SPELL_EFFECT_APPLY_AURA, SPELL_AURA_DUMMY)
            .BuildUnique());
        _spells.back()->DurationEntry = &_duration;
        ASSERT_NE(_player->AddAura(_spells.back().get(), 0x1, _player), nullptr);
    }

    TestPlayer* _player = nullptr;
    SpellDurationEntry _duration{};
    std::vector<std::unique_ptr<SpellInfo>> _spells;
};

TEST_F(EnchantFormGateEndTest, TheLostClauseEndsTheForm)
{
    Give(ENCHANT_AURA);
    Give(FORM);
    FormGate::EndLostForms(_player);
    EXPECT_TRUE(_player->HasAura(FORM));

    FormClause = false;
    FormGate::EndLostForms(_player);
    EXPECT_FALSE(_player->HasAura(FORM));
    EXPECT_TRUE(_player->HasAura(ENCHANT_AURA));
}

// Worgen Form without Shadowform: the Shadow damage listener is off, the form stays.
TEST_F(EnchantFormGateEndTest, ABonusOfTheFormHasNoSay)
{
    Give(ENCHANT_AURA);
    Give(FORM);
    BonusClause = false;
    FormGate::EndLostForms(_player);
    EXPECT_TRUE(_player->HasAura(FORM));
}

// The aura scripts call Sync in the middle of a login or a build load, when the clause may not be readable yet.
TEST_F(EnchantFormGateEndTest, SyncNeverEndsTheFormAndNorDoesAFormWithoutItsEnchant)
{
    Give(FORM);
    FormClause = false;
    FormGate::EndLostForms(_player);        // a saved form at login, before the enchant's aura
    EXPECT_TRUE(_player->HasAura(FORM));

    Give(ENCHANT_AURA);
    FormGate::Sync(_player);
    EXPECT_TRUE(_player->HasAura(FORM));
}
}
