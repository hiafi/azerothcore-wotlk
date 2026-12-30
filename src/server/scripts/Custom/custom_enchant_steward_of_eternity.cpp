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

// Custom: classless enchants W10, Steward of Eternity: the scripts (EnchantStewardOfEternity.h). Every effect is gated
// by MysticEnchants::IsClauseActive.

#include "EnchantAllyMarks.h"
#include "EnchantCharges.h"
#include "EnchantDamageStore.h"
#include "EnchantStewardOfEternity.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "PlayerScript.h"
#include "Random.h"
#include "RogueMechanics.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"

namespace
{
    bool HealsActive(Unit const* unit)
    {
        return MysticEnchants::IsClauseActive(unit, MysticEnchants::ENCHANT_STEWARD_OF_ETERNITY,
            MysticEnchants::StewardOfEternity::CLAUSE_HEALS);
    }
}

// 228240 - Steward of Eternity, the slotted enchant. On: full charges of Synchronize and haste on the energy. Off
// (unslot, build swap, logout): everything of it goes. Its proc is Align's heal, which rolls the Missile Barrage
// talent's own chance, the one Arcane Blast gets (Proc Chance and the Evoker's bonus included).
class spell_custom_steward_of_eternity : public AuraScript
{
    PrepareAuraScript(spell_custom_steward_of_eternity);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::StewardOfEternity::SPELL_MISSILE_BARRAGE_BUFF,
            MysticEnchants::StewardOfEternity::SPELL_SYNCHRONIZE_RECHARGE, MysticEnchants::SPELL_MISSILE_BARRAGE_R1 });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* owner = GetUnitOwner();
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        Spell const* spell = eventInfo.GetProcSpell();
        if (!spellInfo || spellInfo->Id != MysticEnchants::StewardOfEternity::SPELL_ALIGN ||
            eventInfo.GetActor() != owner || (spell && spell->IsTriggered()) || !HealsActive(owner))
            return false;

        Aura const* talent = owner->GetAuraOfRankedSpell(MysticEnchants::SPELL_MISSILE_BARRAGE_R1);
        SpellProcEntry const* entry = talent ? sSpellMgr->GetSpellProcEntry(talent->GetId()) : nullptr;
        return entry && roll_chance_f(talent->CalcProcChance(*entry, eventInfo));
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        GetTarget()->CastSpell(GetTarget(), MysticEnchants::StewardOfEternity::SPELL_MISSILE_BARRAGE_BUFF, true,
            nullptr, aurEff);
    }

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::Charges::Fill(GetTarget(), MysticEnchants::StewardOfEternity::SPELL_SYNCHRONIZE_RECHARGE);
        Rogue::EnsureEnergyHaste(GetTarget()->ToPlayer());
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::StewardOfEternity::Clear(GetTarget());
        // Not while the player object goes away; the next login decides again.
        if (GetTarget()->IsInWorld())
            Rogue::EnsureEnergyHaste(GetTarget()->ToPlayer());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_steward_of_eternity::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_steward_of_eternity::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
        AfterEffectApply += AuraEffectApplyFn(spell_custom_steward_of_eternity::HandleApply, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_steward_of_eternity::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 228241 - Align: a Flash Heal that leaves Aligned. Flash Heal's own talent scripts are bound to it too.
class spell_custom_steward_align : public SpellScript
{
    PrepareSpellScript(spell_custom_steward_align);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::StewardOfEternity::SPELL_ALIGNED,
            MysticEnchants::StewardOfEternity::SPELL_TEMPORAL_DISTORTION });
    }

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    SpellCastResult HandleCheckCast()
    {
        return HealsActive(GetCaster()) ? SPELL_CAST_OK : SPELL_FAILED_SPELL_UNAVAILABLE;
    }

    void HandleAfterHit()
    {
        Unit* ally = GetHitUnit();
        if (ally && ally->IsAlive())
            GetCaster()->CastSpell(ally, MysticEnchants::StewardOfEternity::SPELL_ALIGNED, true);
    }

    void HandleAfterCast()
    {
        MysticEnchants::StewardOfEternity::AfterHeal(GetCaster()->ToPlayer(), GetSpellInfo()->Id,
            GetExplTargetUnit(), MysticEnchants::StewardOfEternity::ENERGY_ALIGN);
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_steward_align::HandleCheckCast);
        AfterHit += SpellHitFn(spell_custom_steward_align::HandleAfterHit);
        AfterCast += SpellCastFn(spell_custom_steward_align::HandleAfterCast);
    }
};

// 228243 - Time-bind, the button: puts the bond on the ally.
class spell_custom_steward_time_bind : public SpellScript
{
    PrepareSpellScript(spell_custom_steward_time_bind);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::StewardOfEternity::SPELL_TIME_BOUND,
            MysticEnchants::StewardOfEternity::SPELL_TIME_BIND_HOT });
    }

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    SpellCastResult HandleCheckCast()
    {
        return HealsActive(GetCaster()) ? SPELL_CAST_OK : SPELL_FAILED_SPELL_UNAVAILABLE;
    }

    void HandleDummy(SpellEffIndex /*effIndex*/)
    {
        MysticEnchants::StewardOfEternity::Bind(GetCaster()->ToPlayer(), GetHitUnit());
    }

    void HandleAfterCast()
    {
        MysticEnchants::StewardOfEternity::AfterHeal(GetCaster()->ToPlayer(), GetSpellInfo()->Id,
            GetExplTargetUnit(), MysticEnchants::StewardOfEternity::ENERGY_TIME_BIND);
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_steward_time_bind::HandleCheckCast);
        OnEffectHitTarget += SpellEffectFn(spell_custom_steward_time_bind::HandleDummy, EFFECT_0,
            SPELL_EFFECT_DUMMY);
        AfterCast += SpellCastFn(spell_custom_steward_time_bind::HandleAfterCast);
    }
};

// 228244 - Time-bound: EFFECT_0 holds the damage its bearer took (EnchantDamageStore.h). It pays when its time is up,
// and before a new Time-bind (Bind ends it the same way). Death, a cancel and the enchant's end pay nothing.
class spell_custom_steward_time_bound : public AuraScript
{
    PrepareAuraScript(spell_custom_steward_time_bound);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::StewardOfEternity::SPELL_TIME_BIND_HOT,
            MysticEnchants::StewardOfEternity::SPELL_EMPOWERED_RENEW_HEAL });
    }

    void HandleRemove(AuraEffect const* store, AuraEffectHandleModes /*mode*/)
    {
        Unit* caster = GetCaster();
        if (caster && MysticEnchants::DamageStore::Pays(false,
            GetTargetApplication()->GetRemoveMode() == AURA_REMOVE_BY_EXPIRE))
            MysticEnchants::StewardOfEternity::PayBond(caster, GetTarget(), store->GetAmount());
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_steward_time_bound::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 228246 - Synchronize, the cast. A charge goes in OnCast, after the check at the end of the cast. Missile Barrage's
// own row never sees a positive cast on the caster, so the script spends it: noted before the cast, gone after it, when
// the channel's length and interval have taken its cut.
class spell_custom_steward_synchronize : public SpellScript
{
    PrepareSpellScript(spell_custom_steward_synchronize);

    bool _hadBarrage = false;

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    SpellCastResult HandleCheckCast()
    {
        return HealsActive(GetCaster()) ? SPELL_CAST_OK : SPELL_FAILED_SPELL_UNAVAILABLE;
    }

    void HandleBeforeCast()
    {
        _hadBarrage = GetCaster()->HasAura(MysticEnchants::StewardOfEternity::SPELL_MISSILE_BARRAGE_BUFF);
    }

    void HandleOnCast()
    {
        MysticEnchants::Charges::Spend(GetCaster(), MysticEnchants::StewardOfEternity::SPELL_SYNCHRONIZE_RECHARGE);
    }

    void HandleAfterCast()
    {
        Player* player = GetCaster()->ToPlayer();
        if (_hadBarrage)
        {
            MysticEnchants::OnMissileBarrageMissiles(player);
            // As spell_mage_missile_barrage_proc: the tier 8 bonus may keep it.
            AuraEffect const* keeps = player->GetAuraEffect(MysticEnchants::StewardOfEternity::SPELL_MAGE_T8_4P,
                EFFECT_0);
            if (!keeps || !roll_chance_i(keeps->GetAmount()))
                player->RemoveAurasDueToSpell(MysticEnchants::StewardOfEternity::SPELL_MISSILE_BARRAGE_BUFF);
        }

        MysticEnchants::StewardOfEternity::AfterHeal(player, GetSpellInfo()->Id, nullptr,
            MysticEnchants::StewardOfEternity::ENERGY_SYNCHRONIZE);
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_steward_synchronize::HandleCheckCast);
        BeforeCast += SpellCastFn(spell_custom_steward_synchronize::HandleBeforeCast);
        OnCast += SpellCastFn(spell_custom_steward_synchronize::HandleOnCast);
        AfterCast += SpellCastFn(spell_custom_steward_synchronize::HandleAfterCast);
    }
};

// 228246 - Synchronize, the channel: heals every marked ally per tick and holds the time of Aligned. Its end spends
// what the whole channel used, as spell_mage_arcane_missiles does.
class spell_custom_steward_synchronize_aura : public AuraScript
{
    PrepareAuraScript(spell_custom_steward_synchronize_aura);

    bool _hadPotency = false;
    bool _hadBarrage = false;

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::StewardOfEternity::SPELL_SYNCHRONIZE_HEAL,
            MysticEnchants::StewardOfEternity::SPELL_ALIGNED });
    }

    void HandleApply(AuraEffect const* aurEff, AuraEffectHandleModes /*mode*/)
    {
        Unit* target = GetTarget();
        _hadPotency = target->HasAura(MysticEnchants::StewardOfEternity::SPELL_ARCANE_POTENCY_R1) ||
            target->HasAura(MysticEnchants::StewardOfEternity::SPELL_ARCANE_POTENCY_R2);
        _hadBarrage = target->HasAura(MysticEnchants::StewardOfEternity::SPELL_MISSILE_BARRAGE_BUFF);
        MysticEnchants::AllyMarks::BeginFreeze(target, MysticEnchants::StewardOfEternity::SPELL_ALIGNED,
            aurEff->GetAmplitude());
    }

    void HandlePeriodic(AuraEffect const* /*aurEff*/)
    {
        PreventDefaultAction();
        Player* player = GetTarget()->ToPlayer();
        if (!player)
            return;

        MysticEnchants::AllyMarks::HoldFreeze(player);
        MysticEnchants::StewardOfEternity::Synchronize(player);
    }

    void HandleRemove(AuraEffect const* aurEff, AuraEffectHandleModes /*mode*/)
    {
        Unit* target = GetTarget();
        MysticEnchants::AllyMarks::EndFreeze(target);
        target->RemoveAurasDueToSpell(MysticEnchants::StewardOfEternity::SPELL_ARCANE_MASTERY);
        if (_hadPotency)
        {
            target->RemoveAurasDueToSpell(MysticEnchants::StewardOfEternity::SPELL_ARCANE_POTENCY_R1);
            target->RemoveAurasDueToSpell(MysticEnchants::StewardOfEternity::SPELL_ARCANE_POTENCY_R2);
        }

        if (_hadBarrage && target->HasAura(MysticEnchants::StewardOfEternity::SPELL_MAGE_T10_2P))
            target->CastSpell(target, MysticEnchants::StewardOfEternity::SPELL_MAGE_T10_2P_HASTE, true, nullptr,
                aurEff);
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_custom_steward_synchronize_aura::HandleApply, EFFECT_0,
            SPELL_AURA_PERIODIC_DUMMY, AURA_EFFECT_HANDLE_REAL_OR_REAPPLY_MASK);
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_custom_steward_synchronize_aura::HandlePeriodic, EFFECT_0,
            SPELL_AURA_PERIODIC_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_steward_synchronize_aura::HandleRemove, EFFECT_0,
            SPELL_AURA_PERIODIC_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 228247, 228252 - the heal of one ally in a tick of Synchronize or a wave of Eternity: EFFECT_1 carries its percent.
// In OnHit, before the critical strike and the overheal are counted.
class spell_custom_steward_heal : public SpellScript
{
    PrepareSpellScript(spell_custom_steward_heal);

    void HandleHit()
    {
        SetHitHeal(MysticEnchants::StewardOfEternity::ScaleHeal(GetHitHeal(),
            GetSpellValue()->EffectBasePoints[EFFECT_1]));
    }

    void Register() override
    {
        OnHit += SpellHitFn(spell_custom_steward_heal::HandleHit);
    }
};

// 228251 - Eternity: EFFECT_0's amount is the percent its waves heal more.
class spell_custom_steward_eternity : public AuraScript
{
    PrepareAuraScript(spell_custom_steward_eternity);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::StewardOfEternity::SPELL_ETERNITY_WAVE });
    }

    void HandlePeriodic(AuraEffect const* aurEff)
    {
        PreventDefaultAction();
        if (Player* player = GetTarget()->ToPlayer())
            MysticEnchants::StewardOfEternity::EternityWave(player, aurEff->GetAmount());
    }

    void Register() override
    {
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_custom_steward_eternity::HandlePeriodic, EFFECT_0,
            SPELL_AURA_PERIODIC_DUMMY);
    }
};

// 59887, 59888, 59889 - Borrowed Time: "your next spell" is a cast of the player. Its row takes any positive magic cast,
// and the two heals above count as one so that Divine Aegis sees them; they never spend it.
class spell_custom_steward_borrowed_time : public AuraScript
{
    PrepareAuraScript(spell_custom_steward_borrowed_time);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        return !spellInfo || (spellInfo->Id != MysticEnchants::StewardOfEternity::SPELL_SYNCHRONIZE_HEAL &&
            spellInfo->Id != MysticEnchants::StewardOfEternity::SPELL_ETERNITY_WAVE);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_steward_borrowed_time::CheckProc);
    }
};

class StewardOfEternityPlayerScript : public PlayerScript
{
public:
    StewardOfEternityPlayerScript() : PlayerScript("StewardOfEternityPlayerScript",
        { PLAYERHOOK_ON_UPDATE, PLAYERHOOK_ON_PLAYER_JUST_DIED, PLAYERHOOK_ON_LOGOUT }) { }

    // Runs after the spells of the update and right before the energy regeneration, so it sees every 0, a spent bar and
    // a drained one alike. The one notice point of "your energy reached 0".
    void OnPlayerUpdate(Player* player, uint32 /*diff*/) override
    {
        MysticEnchants::StewardOfEternity::ReleaseAtZeroEnergy(player);
    }

    // Death takes the player's own buffs; the marks are on others.
    void OnPlayerJustDied(Player* player) override
    {
        if (MysticEnchants::StewardOfEternity::IsSteward(player))
            MysticEnchants::StewardOfEternity::ClearMarks(player);
    }

    // The aura's own removal comes when the player is out of the world and finds no ally any more.
    void OnPlayerLogout(Player* player) override
    {
        if (MysticEnchants::StewardOfEternity::IsSteward(player))
            MysticEnchants::StewardOfEternity::Clear(player);
    }
};

void AddSC_custom_enchant_steward_of_eternity()
{
    RegisterSpellScript(spell_custom_steward_of_eternity);
    RegisterSpellScript(spell_custom_steward_align);
    RegisterSpellScript(spell_custom_steward_time_bind);
    RegisterSpellScript(spell_custom_steward_time_bound);
    RegisterSpellAndAuraScriptPair(spell_custom_steward_synchronize, spell_custom_steward_synchronize_aura);
    RegisterSpellScript(spell_custom_steward_heal);
    RegisterSpellScript(spell_custom_steward_eternity);
    RegisterSpellScript(spell_custom_steward_borrowed_time);
    new StewardOfEternityPlayerScript();
    MysticEnchants::DamageStore::Register(MysticEnchants::StewardOfEternity::SPELL_TIME_BOUND, EFFECT_0);
}
