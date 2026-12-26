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

// Custom: classless enchants W2, Verdant Convergence: the scripts (EnchantVerdantConvergence.h). Every effect is gated
// by MysticEnchants::IsClauseActive.

#include "EnchantEclipse.h"
#include "EnchantVerdantConvergence.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "Unit.h"

// 226620 - the enchant aura: going off takes Dawn away (which puts a set-aside Sunburst cooldown back).
class spell_enchant_verdant_convergence_enchant : public AuraScript
{
    PrepareAuraScript(spell_enchant_verdant_convergence_enchant);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GetTarget()->RemoveAurasDueToSpell(MysticEnchants::VerdantConvergence::SPELL_DAWN);
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_enchant_verdant_convergence_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 226621 - clause 1: an Earth Shock hit triggers Solar Eclipse through the shared trigger, which keeps the talent, the
// one side at a time and the 30 s per side. The row is family 0 (direct spell damage, HIT phase); this keeps Earth
// Shock, any rank, and a twin of it.
class spell_enchant_verdant_convergence_solar : public AuraScript
{
    PrepareAuraScript(spell_enchant_verdant_convergence_solar);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        if (!spellInfo || MysticEnchants::OriginalOf(spellInfo->GetFirstRankSpell()->Id) !=
            MysticEnchants::VerdantConvergence::SPELL_EARTH_SHOCK)
            return false;

        return MysticEnchants::IsClauseActive(GetTarget(), MysticEnchants::ENCHANT_VERDANT_CONVERGENCE,
            MysticEnchants::VerdantConvergence::CLAUSE_SOLAR);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        MysticEnchants::Eclipse::TryTrigger(GetTarget(), MysticEnchants::Eclipse::Side::Solar);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_enchant_verdant_convergence_solar::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_enchant_verdant_convergence_solar::HandleProc, EFFECT_0,
            SPELL_AURA_DUMMY);
    }
};

// 226622 - Sunburst. EFFECT_1 is the splash: the target is not one of its 4, and the nearest to the target are kept.
// After the cast, a cooldown it started is noted; with none (a Dawn cast), the client is set straight.
class spell_enchant_verdant_convergence_sunburst : public SpellScript
{
    PrepareSpellScript(spell_enchant_verdant_convergence_sunburst);

    void FilterSplash(std::list<WorldObject*>& targets)
    {
        Unit* target = GetExplTargetUnit();
        if (target)
            targets.remove(target);

        if (targets.size() <= MysticEnchants::VerdantConvergence::SPLASH_TARGETS)
            return;

        if (target)
            targets.sort(Acore::ObjectDistanceOrderPred(target));

        targets.resize(MysticEnchants::VerdantConvergence::SPLASH_TARGETS);
    }

    void HandleAfterCast()
    {
        if (Player* player = GetCaster()->ToPlayer())
            MysticEnchants::VerdantConvergence::OnSunburstCast(player);
    }

    void Register() override
    {
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(
            spell_enchant_verdant_convergence_sunburst::FilterSplash, EFFECT_1, TARGET_UNIT_DEST_AREA_ENEMY);
        AfterCast += SpellCastFn(spell_enchant_verdant_convergence_sunburst::HandleAfterCast);
    }
};

// 226623 - clause 3's clock: every 0.5 s it reads how long Lunar Eclipse has been up and grants the Dawns owed, one per
// 4 s of it. The count is this aura's, reset whenever no Lunar Eclipse is up (a side comes back after 30 s at the
// soonest, so there is always a look without one in between). While the clause is not usable, Dawn is taken away.
class spell_enchant_verdant_convergence_dawn_clock : public AuraScript
{
    PrepareAuraScript(spell_enchant_verdant_convergence_dawn_clock);

    uint8 _grantedThisLunar = 0;

    void HandleTick(AuraEffect const* /*aurEff*/)
    {
        Player* player = GetTarget()->ToPlayer();
        if (!player)
            return;

        if (!MysticEnchants::IsClauseActive(player, MysticEnchants::ENCHANT_VERDANT_CONVERGENCE,
            MysticEnchants::VerdantConvergence::CLAUSE_DAWN))
        {
            _grantedThisLunar = 0;
            player->RemoveAurasDueToSpell(MysticEnchants::VerdantConvergence::SPELL_DAWN);
            return;
        }

        Aura const* lunar = player->GetAura(MysticEnchants::Eclipse::SPELL_ECLIPSE_LUNAR);
        if (!lunar)
        {
            _grantedThisLunar = 0;
            return;
        }

        uint32 const elapsed = MysticEnchants::VerdantConvergence::ElapsedMs(lunar->GetMaxDuration(),
            lunar->GetDuration());
        if (uint8 const due = MysticEnchants::VerdantConvergence::DawnsDue(elapsed, _grantedThisLunar))
        {
            _grantedThisLunar += due;
            MysticEnchants::VerdantConvergence::GrantDawn(player, due);
        }
    }

    void Register() override
    {
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_enchant_verdant_convergence_dawn_clock::HandleTick, EFFECT_0,
            SPELL_AURA_PERIODIC_DUMMY);
    }
};

// 226624 - Dawn: coming on sets a running Sunburst cooldown aside, going off (any way) puts it back. The charges are
// taken by Player::RemoveSpellMods, one per Sunburst cast.
class spell_enchant_verdant_convergence_dawn : public AuraScript
{
    PrepareAuraScript(spell_enchant_verdant_convergence_dawn);

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        if (Player* player = GetTarget()->ToPlayer())
            MysticEnchants::VerdantConvergence::HoldCooldown(player);
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        if (Player* player = GetTarget()->ToPlayer())
            MysticEnchants::VerdantConvergence::RestoreCooldown(player);
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_enchant_verdant_convergence_dawn::HandleApply, EFFECT_0,
            SPELL_AURA_ADD_PCT_MODIFIER, AURA_EFFECT_HANDLE_REAL);
        AfterEffectRemove += AuraEffectRemoveFn(spell_enchant_verdant_convergence_dawn::HandleRemove, EFFECT_0,
            SPELL_AURA_ADD_PCT_MODIFIER, AURA_EFFECT_HANDLE_REAL);
    }
};

// Dawn is not saved, so the cooldown it holds aside goes back before the logout save.
class Custom_EnchantVerdantConvergence : public PlayerScript
{
public:
    Custom_EnchantVerdantConvergence() : PlayerScript("Custom_EnchantVerdantConvergence",
        { PLAYERHOOK_ON_BEFORE_LOGOUT }) { }

    void OnPlayerBeforeLogout(Player* player) override
    {
        player->RemoveAurasDueToSpell(MysticEnchants::VerdantConvergence::SPELL_DAWN);
    }
};

void AddSC_custom_enchant_verdant_convergence()
{
    RegisterSpellScript(spell_enchant_verdant_convergence_enchant);
    RegisterSpellScript(spell_enchant_verdant_convergence_solar);
    RegisterSpellScript(spell_enchant_verdant_convergence_sunburst);
    RegisterSpellScript(spell_enchant_verdant_convergence_dawn_clock);
    RegisterSpellScript(spell_enchant_verdant_convergence_dawn);
    new Custom_EnchantVerdantConvergence();
}
