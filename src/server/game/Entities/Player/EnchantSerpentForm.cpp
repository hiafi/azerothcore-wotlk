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

// Custom: classless enchants W11, Serpent Form: the hook functions called from other files (EnchantSerpentForm.h).

#include "EnchantSerpentForm.h"
#include "CellImpl.h"
#include "DruidMechanics.h"
#include "EnchantAmpChaosBolt.h"
#include "EnchantFormGate.h"
#include "EngagementMechanics.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "RogueMechanics.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include <list>
#include <vector>

namespace MysticEnchants::SerpentForm
{
    bool IsFormActive(Player const* player)
    {
        return IsClauseActive(player, ENCHANT_SERPENT_FORM, CLAUSE_FORM);
    }

    bool StrikesNow(Unit const* unit)
    {
        return FormGate::InForm(unit, SPELL_SERPENT_FORM) && IsClauseActive(unit, ENCHANT_SERPENT_FORM, CLAUSE_FORM);
    }

    float PhysicalDoneMultiplier(Player const* player, SpellInfo const* spellInfo)
    {
        if (!player || !spellInfo || !IsSerpentAbility(spellInfo->Id))
            return 1.0f;

        return PhysicalDone(Druid::GetRankAmount(player, { SPELL_SAVAGE_ROAR_BONUS }, EFFECT_0),
            Druid::GetRankAmount(player, { SPELL_NATURALIST_R2, SPELL_NATURALIST_R1 }, EFFECT_1));
    }

    float CritDamageBonusPct(Unit const* caster, SpellInfo const* spellInfo)
    {
        if (!caster || !spellInfo || !TakesCritDamageBonus(spellInfo->Id))
            return 0.0f;

        return float(Druid::GetRankAmount(caster, { Druid::SPELL_PREDATORY_INSTINCTS_R3,
            Druid::SPELL_PREDATORY_INSTINCTS_R2, Druid::SPELL_PREDATORY_INSTINCTS_R1 }, EFFECT_0));
    }

    float NeutralHitOn(Player* player, Unit* target, SpellInfo const* spellInfo, int32 hit)
    {
        float const taken = float(target->SpellDamageBonusTaken(player, spellInfo, 10000, SPELL_DIRECT_DAMAGE)) /
            10000.0f;
        return NeutralHit(hit, taken, TargetDoneMultiplier(player, target, spellInfo));
    }

    int32 SplashHit(Unit* caster, Unit* victim, SpellInfo const* furyInfo, int32 passed)
    {
        return passed > 0 ? int32(victim->SpellDamageBonusTaken(caster, furyInfo, uint32(passed),
            SPELL_DIRECT_DAMAGE)) : 0;
    }

    int32 BurstHit(Unit* caster, Unit* victim, SpellInfo const* poisonInfo, int32 passed)
    {
        return passed > 0 ? int32(float(victim->SpellDamageBonusTaken(caster, poisonInfo, uint32(passed), DOT)) *
            Rogue::GetHealthClauseMultiplier(caster, victim, poisonInfo)) : 0;
    }

    float TargetDoneMultiplier(Player const* player, Unit const* target, SpellInfo const* spellInfo)
    {
        if (!Druid::IsDruidOrHero(player))
            return 1.0f;

        return Druid::GetFeralDamageDoneMultiplier(player, target, spellInfo, spellInfo->GetSchoolMask());
    }

    void BurstDeadlyPoison(Player* player, Unit* target)
    {
        Aura* poison = target->GetAura(RogueData::SPELL_DEADLY_POISON, player->GetGUID());
        AuraEffect const* ticks = poison ? poison->GetEffect(EFFECT_0) : nullptr;
        if (!ticks)
            return;

        // The amount of a tick holds the stacks and the player's bonuses, not the target's taken modifiers. Read before
        // the aura goes.
        int32 const burst = BurstValue(AmpChaosBolt::Leftover(ticks->GetAmount(),
            AmpChaosBolt::TicksLeft(poison->GetMaxDuration(), ticks->GetAmplitude(), ticks->GetTickNumber())));
        poison->Remove();

        if (burst > 0)
            player->CastCustomSpell(SPELL_VENOMOUS_FURY_BURST, SPELLVALUE_BASE_POINT0, burst, target, true);
    }

    // The living enemies in front of the player within SPLASH_RADIUS, not `target`: splash targets (Engagement),
    // attackable, in sight, and not held by a crowd control that damage breaks. The nearest SPLASH_TARGETS.
    static std::vector<Unit*> FindSplashTargets(Player* player, Unit* target)
    {
        std::list<Unit*> nearby;
        Acore::AnyUnfriendlyUnitInObjectRangeCheck check(player, player, SPLASH_RADIUS);
        Acore::UnitListSearcher<Acore::AnyUnfriendlyUnitInObjectRangeCheck> searcher(player, nearby, check);
        Cell::VisitObjects(player, searcher, SPLASH_RADIUS);

        std::vector<Unit*> found;
        for (Unit* unit : nearby)
            if (unit != target && unit != player && unit->IsAlive() &&
                Engagement::IsSplashTarget(unit, player, target) &&
                player->IsValidAttackTarget(unit) && player->HasInArc(static_cast<float>(M_PI), unit) &&
                !unit->HasBreakableByDamageCrowdControlAura() && player->IsWithinLOSInMap(unit))
                found.push_back(unit);

        std::sort(found.begin(), found.end(), [player](Unit const* a, Unit const* b)
        {
            return player->GetExactDistSq(a) < player->GetExactDistSq(b);
        });
        found.resize(SplashCount(uint32(found.size())));
        return found;
    }

    void Splash(Player* player, Unit* target, SpellInfo const* spellInfo, float neutralHit)
    {
        if (neutralHit <= 0.0f)
            return;

        // The value rides in EFFECT_0 (DieSides 0, so it arrives as passed).
        for (Unit* enemy : FindSplashTargets(player, target))
            if (int32 const value = SplashValue(neutralHit, TargetDoneMultiplier(player, enemy, spellInfo)))
                player->CastCustomSpell(SPELL_VENOMOUS_FURY_SPLASH, SPELLVALUE_BASE_POINT0, value, enemy, true);
    }
}
