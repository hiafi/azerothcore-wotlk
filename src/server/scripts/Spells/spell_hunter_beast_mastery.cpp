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

/*
 * Hunter rework - Beast Mastery spell scripts (hunter-rework.SHARED.md §A4 / §C4, BEAST-MASTERY.md §4, S1a-HANDOFF
 * A1, A3-A7, S1b-HANDOFF B1-B4, B6). Ids come from HunterData:: (long names where a short stem lost, L11) and the
 * Hunter:: aliases in HunterMechanics.h; stock ids the hunter DSL never declares stay named constants below.
 */

#include "CooldownMechanics.h"
#include "CreatureAI.h"
#include "DBCStores.h"
#include "GridDefines.h"
#include "HunterMechanics.h"
#include "Log.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "Pet.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellHistory.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "TemporarySummon.h"
#include "Unit.h"
#include "WorldPacket.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>
#include <list>
#include <unordered_map>
#include <vector>

namespace
{
    // Stock ids the hunter DSL never declares (no HunterData:: name)
    constexpr uint32 SPELL_REPLENISHMENT = 57669;              // stock Replenishment (spell_gen_replenishment)

    // _masks.py PET_BASIC_ATTACK: d2 b23, every pet basic attack (Culling the Herd reads it)
    constexpr uint32 FAMILY_FLAG2_PET_BASIC_ATTACK = 0x800000;

    // Stampede guardians (BEAST-MASTERY §4.6), the generated creature_template names (review m6)
    constexpr std::array<uint32, 8> STAMPEDE_BEAST_ENTRIES = { HunterData::NPC_STAMPEDING_WOLF,
        HunterData::NPC_STAMPEDING_CAT, HunterData::NPC_STAMPEDING_RAPTOR, HunterData::NPC_STAMPEDING_BEAR,
        HunterData::NPC_STAMPEDING_SPIDER, HunterData::NPC_STAMPEDING_BEAST_FEROCITY,
        HunterData::NPC_STAMPEDING_BEAST_TENACITY, HunterData::NPC_STAMPEDING_BEAST_CUNNING };

    // The rank of `ranks` (listed highest first) that `player` knows, else 0. Every BM rank is a passive with aura
    // effects, so ownership is HasAura (L10).
    uint32 GetKnownRank(Player const* player, std::initializer_list<uint32> ranks)
    {
        for (uint32 rank : ranks)
            if (player->HasAura(rank))
                return rank;

        return 0;
    }

    // EFFECT_0 of the known rank of `ranks`, read from its SpellInfo (L10); 0 when no rank is known
    int32 GetKnownRankValue(Player const* player, std::initializer_list<uint32> ranks)
    {
        uint32 const rank = GetKnownRank(player, ranks);
        return rank ? sSpellMgr->AssertSpellInfo(rank)->Effects[EFFECT_0].CalcValue(player) : 0;
    }

    // The hunter Player behind `unit` (the unit itself, or the owner of its pet/guardian), nullptr otherwise.
    Player* GetOwningHunter(Unit* unit)
    {
        Player* player = Hunter::GetOwningPlayer(unit);
        return player && Hunter::IsHunterActor(player) ? player : nullptr;
    }

    // Gives every live Stampede beast the owner controls `spellId` with the given remaining duration. Walks a copy
    // of m_Controlled, because AddAura runs aura hooks that may touch the owner's controlled set (S1b decision 8).
    void ApplyToStampedeBeasts(Player* owner, uint32 spellId, int32 duration)
    {
        std::vector<Unit*> const controlled(owner->m_Controlled.begin(), owner->m_Controlled.end());
        for (Unit* unit : controlled)
        {
            // an unsummoned beast stays a valid pointer until its deferred delete, so check it is still in world
            if (!unit || !unit->IsInWorld() || !unit->IsAlive() ||
                Hunter::GetPassthroughKind(owner, unit) != Hunter::PassthroughKind::StampedeBeast)
                continue;

            if (Aura* aura = owner->AddAura(spellId, unit))
                aura->SetDuration(duration);
        }
    }
}

// 201800 Command I, 201801 Command II - the hunter presses, the pet casts its family's commanded spell (A1)
class spell_hun_command : public SpellScript
{
    PrepareSpellScript(spell_hun_command);

    // hunter-pet-families F0 (CORE-AUDIT 1.3): only the two presses. A commanded spell that is missing is logged at
    // the press (CheckCast) and fails for that family alone; listing every commanded id here would unload Command
    // I/II for every hunter when one family's spell is not deployed.
    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ HunterData::SPELL_COMMAND_I, HunterData::SPELL_COMMAND_II });
    }

    uint8 GetSlot()
    {
        return GetSpellInfo()->Id == HunterData::SPELL_COMMAND_II ? 1 : 0;
    }

    SpellCastResult CheckCast()
    {
        // CR3: only a hunter Player acts
        Player* player = GetCaster()->ToPlayer();
        if (!player || !Hunter::IsHunterActor(player))
            return SPELL_CAST_OK;

        // B16: GetCommandSpell must never see a null pet; a Hero's demon or ghoul has no commands (Classless Hero HC7)
        Pet* pet = player->GetPet();
        if (!pet || pet->getPetType() != HUNTER_PET)
            return SPELL_FAILED_NO_PET;

        uint32 const cmd = Hunter::GetCommandSpell(pet, GetSlot());
        SpellInfo const* cmdInfo = cmd ? sSpellMgr->GetSpellInfo(cmd) : nullptr;
        if (!cmdInfo)
        {
            LOG_ERROR("scripts.hunter", "Command {}: no commanded spell for pet {} (slot {}, command id {})",
                GetSpellInfo()->Id, pet->GetEntry(), uint32(GetSlot()), cmd);
            return SPELL_FAILED_NO_PET;
        }

        return Hunter::CheckPetCanAct(player, GetExplTargetUnit(), cmdInfo);
    }

    void HandleDummy(SpellEffIndex /*effIndex*/)
    {
        Player* player = GetCaster()->ToPlayer();
        if (!player || !Hunter::IsHunterActor(player))
            return;

        Pet* pet = player->GetPet();
        Unit* target = GetHitUnit();
        if (!pet || !target || !pet->IsAlive() || !target->IsAlive() || pet->getPetType() != HUNTER_PET)
            return;

        uint32 const cmd = Hunter::GetCommandSpell(pet, GetSlot());
        if (!cmd)
            return;

        // L6: the target may have died or turned friendly since the cast started
        if (!pet->IsValidAttackTarget(target))
            return;

        // hunter-pet-families F0 (FEASIBILITY 10c, note 6): turn the pet to the target first. A triggered cast never
        // sets facing, so a cone would point wherever the pet faced (after a Kill Command teleport, a charge, or a
        // target that is not its victim). SetOrientation is the instant server-side turn the cone reads;
        // SetFacingToObject tells the clients. A channel also keeps facing its target (GetCommandCastFlags).
        pet->SetOrientation(pet->GetAngle(target));
        pet->SetFacingToObject(target);

        // S1a-5: the press passed CheckPetCanAct, but the triggered pet cast re-checks range strictly (melee reach),
        // so it can still fail at the edge of melee range; log it where the playtest can see it (L17)
        SpellCastResult const result =
            pet->CastSpell(target, cmd, Hunter::GetCommandCastFlags(sSpellMgr->GetSpellInfo(cmd)));
        if (result != SPELL_CAST_OK)
            LOG_ERROR("scripts.hunter", "Command {}: pet {} failed to cast commanded spell {} on {} (result {})",
                GetSpellInfo()->Id, pet->GetEntry(), cmd, target->GetGUID().ToString(), uint32(result));

        Hunter::CommandPetAttack(pet, target);
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_hun_command::CheckCast);
        OnEffectHitTarget += SpellEffectFn(spell_hun_command::HandleDummy, EFFECT_0, SPELL_EFFECT_DUMMY);
    }
};

// 201726 Swipe (command), 201736 Venomous Cloud splash - the splash never re-hits the primary target (A3).
// The area target is eff1 on 201726 and eff0 on 201736, so the hook sits on EFFECT_ALL.
class spell_hun_command_splash : public SpellScript
{
    PrepareSpellScript(spell_hun_command_splash);

    void FilterTargets(std::list<WorldObject*>& targets)
    {
        if (!GetOwningHunter(GetCaster()))
            return;

        Unit* primary = GetExplTargetUnit();
        if (!primary)
            return;

        targets.remove_if([primary](WorldObject* obj)
        {
            return obj == primary;
        });
    }

    void Register() override
    {
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_hun_command_splash::FilterTargets, EFFECT_ALL,
            TARGET_UNIT_DEST_AREA_ENEMY);
    }
};

// hunter-pet-families F0 (PLAN §5.2 `falloff`, ruling 6): every AoE command. Each target other than the primary (the
// command's explicit target) takes COMMAND_AOE_FALLOFF_PCT of its hit; with EffectChainAmplitude 1.0 that is also a
// flat share per chain jump. Bound to Swipe 201726 (was spell_hun_swipe_command_splash); rule 17 exceptions (Leaping
// Tear, Venomous Cloud, Bat, Sporebat) are not bound. Direct damage only: an AoE DoT carries its own rate.
// hunter-pet-families F1 review MAJOR 1: a cone selects by distance from the pet (radius plus the target's bounding
// radius, no combat reach), so a large target the pet melees from its reach (Onyxia: 18 yd) falls outside an 8 yd
// cone. The primary already passed the command's melee range check, so every cone effect gets it back.
// hunter-pet-families F2: the same for an area around the pet (Shell Spin, Thunderstomp, Burrow Attack's pulses), and
// only while the primary is within the spell's largest radius of the pet, reach included: a pulse may land seconds
// after the press, when the primary has moved away.
class spell_hun_command_aoe_falloff : public SpellScript
{
    PrepareSpellScript(spell_hun_command_aoe_falloff);

    // The hit damage of a target accumulates over the spell's damage effects, so only the part each effect adds is
    // scaled (a target two effects reach is not halved twice).
    void HandleDamage(SpellEffIndex /*effIndex*/)
    {
        if (!GetOwningHunter(GetCaster()))
            return;

        Unit* target = GetHitUnit();
        Unit* primary = GetExplTargetUnit();
        if (!primary || !target || target == primary)
            return;

        int32& scaled = _scaledSoFar[target->GetGUID()];
        int32 const added = std::max(GetHitDamage() - scaled, 0);
        scaled += CalculatePct(added, HunterData::COMMAND_AOE_FALLOFF_PCT);
        SetHitDamage(scaled);
    }

    void AddPrimaryToArea(std::list<WorldObject*>& targets)
    {
        Unit* caster = GetCaster();
        Unit* primary = GetExplTargetUnit();
        if (!primary || !GetOwningHunter(caster) || !primary->IsAlive() || !caster->IsValidAttackTarget(primary))
            return;

        if (std::find(targets.begin(), targets.end(), primary) != targets.end())
            return;

        float radius = 0.0f;
        for (SpellEffectInfo const& effect : GetSpellInfo()->GetEffects())
            if (effect.IsEffect() && effect.HasRadius())
                radius = std::max(radius, effect.CalcRadius(caster));

        if (caster->IsWithinCombatRange(primary, radius))
            targets.push_back(primary);
    }

    std::unordered_map<ObjectGuid, int32> _scaledSoFar;

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_hun_command_aoe_falloff::HandleDamage, EFFECT_ALL,
            SPELL_EFFECT_SCHOOL_DAMAGE);

        // Only for the cone and caster-area target types the bound spell uses (an unmatched hook is a boot error), so
        // every F2/F3 cone or pet-centered command inherits it. An area around the target (Swipe, Bubble Burst) has
        // the primary at its center and needs none.
        SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(m_scriptSpellId);
        if (!spellInfo)
            return;

        for (Targets area : { TARGET_UNIT_CONE_ENEMY_24, TARGET_UNIT_CONE_ENEMY_54, TARGET_UNIT_CONE_ENEMY_104,
                 TARGET_UNIT_SRC_AREA_ENEMY })
        {
            bool used = false;
            for (SpellEffectInfo const& effect : spellInfo->GetEffects())
                if (effect.IsEffect() && (effect.TargetA.GetTarget() == area || effect.TargetB.GetTarget() == area))
                    used = true;

            if (used)
                OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(
                    spell_hun_command_aoe_falloff::AddPrimaryToArea, EFFECT_ALL, area);
        }
    }
};

// hunter-pet-families F1 (PLAN §5.2 `execute`, FEASIBILITY 10g): a command that hits harder on a wounded target.
// Carrion Feast. Once per target after every effect, so a spell with two damage effects is scaled once.
class spell_hun_command_execute : public SpellScript
{
    PrepareSpellScript(spell_hun_command_execute);

    void HandleHit()
    {
        Unit* target = GetHitUnit();
        int32 const damage = GetHitDamage();
        if (!GetOwningHunter(GetCaster()) || !target || damage <= 0 ||
            !target->HealthBelowPct(HunterData::COMMAND_EXECUTE_HEALTH_PCT))
            return;

        SetHitDamage(damage + CalculatePct(damage, HunterData::COMMAND_EXECUTE_BONUS_PCT));
    }

    void Register() override
    {
        OnHit += SpellHitFn(spell_hun_command_execute::HandleHit);
    }
};

// hunter-pet-families F1 (PLAN §5.2 `multihit` / `twohit`, FEASIBILITY 10f): Cackling Frenzy, Swarm, Twin Bite. The
// command itself is the first strike; its DUMMY effect names the strike helper (TriggerSpell) and the follow-up count
// (its value). The pet casts the follow-ups at the target COMMAND_MULTIHIT_INTERVAL_MS apart (the Cluster Bombs
// pattern), scheduled from the cast, so each strike rolls its own hit whatever the first did (review MINOR 1). The
// strikes are command helpers (d2 b22, no kit slot), so Beast Cleave never copies them. A strike is skipped while the
// pet is stunned, feared or confused.
class spell_hun_command_multihit : public SpellScript
{
    PrepareSpellScript(spell_hun_command_multihit);

    bool Validate(SpellInfo const* spellInfo) override
    {
        for (SpellEffectInfo const& effect : spellInfo->GetEffects())
            if (effect.Effect == SPELL_EFFECT_DUMMY && effect.TriggerSpell)
                return ValidateSpellInfo({ effect.TriggerSpell });

        return false;
    }

    void HandleFollowUps()
    {
        Unit* pet = GetCaster();
        Unit* target = GetExplTargetUnit();
        if (!pet || !target || !GetOwningHunter(pet))
            return;

        uint32 strike = 0;
        int32 count = 0;
        for (SpellEffectInfo const& effect : GetSpellInfo()->GetEffects())
            if (effect.Effect == SPELL_EFFECT_DUMMY && effect.TriggerSpell)
            {
                strike = effect.TriggerSpell;
                count = effect.CalcValue(pet);
                break;
            }

        if (!strike || count <= 0)
            return;

        ObjectGuid const targetGuid = target->GetGUID();
        for (int32 i = 1; i <= count; ++i)
        {
            // The event lives in the pet's own event list, which is emptied when the pet leaves the map, so `pet` is
            // valid whenever it runs; the target is looked up again by GUID.
            pet->m_Events.AddEventAtOffset([pet, targetGuid, strike]()
            {
                if (!pet->IsInWorld() || !pet->IsAlive() || pet->HasUnitState(UNIT_STATE_CONTROLLED))
                    return;

                Unit* victim = ObjectAccessor::GetUnit(*pet, targetGuid);
                if (!victim || !victim->IsAlive() || !pet->IsValidAttackTarget(victim))
                    return;

                pet->CastSpell(victim, strike, TRIGGERED_FULL_MASK);
            }, Milliseconds(HunterData::COMMAND_MULTIHIT_INTERVAL_MS * i));
        }
    }

    void Register() override
    {
        AfterCast += SpellCastFn(spell_hun_command_multihit::HandleFollowUps);
    }
};

// hunter-pet-families F2 (PLAN §5.2 `refresh`): Deadly Sting. The command's DUMMY effect names the aura to refresh
// (TriggerSpell): the pet's own copy of it on the target goes back to its full duration, ticks rolled on (the DoT
// rolling of Aura::RefreshTimersWithMods). Nothing happens when the target does not carry it.
class spell_hun_command_refresh : public SpellScript
{
    PrepareSpellScript(spell_hun_command_refresh);

    bool Validate(SpellInfo const* spellInfo) override
    {
        for (SpellEffectInfo const& effect : spellInfo->GetEffects())
            if (effect.Effect == SPELL_EFFECT_DUMMY && effect.TriggerSpell)
                return ValidateSpellInfo({ effect.TriggerSpell });

        return false;
    }

    void HandleRefresh(SpellEffIndex effIndex)
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        uint32 const refreshed = GetSpellInfo()->Effects[effIndex].TriggerSpell;
        if (!caster || !target || !refreshed || !GetOwningHunter(caster))
            return;

        if (Aura* aura = target->GetAura(refreshed, caster->GetGUID()))
            aura->RefreshTimersWithMods();
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_hun_command_refresh::HandleRefresh, EFFECT_ALL, SPELL_EFFECT_DUMMY);
    }
};

// hunter-pet-families F2 (PLAN §5.2 `pulse`): Burrow Attack. The command puts a periodic trigger aura on the pet (not a
// channel: the pet keeps attacking) and the spell script stashes the command's target in the aura script when the aura
// lands. Every tick, the pet casts the pulse (the aura's TriggerSpell, an area around the pet with a DUMMY anchor) at
// that primary, so spell_hun_command_aoe_falloff knows which target takes the full hit. A primary that died, left or
// turned friendly falls back to the pet's victim; with neither the pulse is skipped, and so is a pulse while the pet
// is controlled or pacified.
class spell_hun_command_pulse_aura : public AuraScript
{
    PrepareAuraScript(spell_hun_command_pulse_aura);

    bool Validate(SpellInfo const* spellInfo) override
    {
        for (SpellEffectInfo const& effect : spellInfo->GetEffects())
            if (effect.ApplyAuraName == SPELL_AURA_PERIODIC_TRIGGER_SPELL && effect.TriggerSpell)
                return ValidateSpellInfo({ effect.TriggerSpell });

        return false;
    }

public:
    void SetPrimary(ObjectGuid primary)
    {
        _primary = primary;
    }

private:
    void HandlePulse(AuraEffect const* aurEff)
    {
        PreventDefaultAction();

        // F2 review NIT 1: a pacified pet (Worm's Burrow) does not erupt, so Burrow's threat drop holds.
        Unit* pet = GetTarget();
        if (!pet || !pet->IsAlive() || pet->HasUnitState(UNIT_STATE_CONTROLLED) ||
            pet->HasUnitFlag(UNIT_FLAG_PACIFIED) || !GetOwningHunter(pet))
            return;

        Unit* primary = _primary.IsEmpty() ? nullptr : ObjectAccessor::GetUnit(*pet, _primary);
        if (!primary || !primary->IsAlive() || !pet->IsValidAttackTarget(primary))
            primary = pet->GetVictim();

        if (!primary || !primary->IsAlive() || !pet->IsValidAttackTarget(primary))
            return;

        pet->CastSpell(primary, aurEff->GetSpellInfo()->Effects[aurEff->GetEffIndex()].TriggerSpell,
            TRIGGERED_FULL_MASK, nullptr, aurEff);
    }

    ObjectGuid _primary;

    void Register() override
    {
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_hun_command_pulse_aura::HandlePulse, EFFECT_ALL,
            SPELL_AURA_PERIODIC_TRIGGER_SPELL);
    }
};

class spell_hun_command_pulse : public SpellScript
{
    PrepareSpellScript(spell_hun_command_pulse);

    // The aura lands on the pet (TargetA 1); the command's target is the explicit target the DUMMY anchor keeps.
    void HandleStash()
    {
        Unit* pet = GetCaster();
        Unit* primary = GetExplTargetUnit();
        if (!pet || !primary || GetHitUnit() != pet)
            return;

        if (Aura* aura = GetHitAura())
            if (spell_hun_command_pulse_aura* script =
                aura->GetScript<spell_hun_command_pulse_aura>("spell_hun_command_pulse"))
                script->SetPrimary(primary->GetGUID());
    }

    void Register() override
    {
        AfterHit += SpellHitFn(spell_hun_command_pulse::HandleStash);
    }
};

// 34026 Kill Command (second class; PET's spell_hun_kill_command_rework stays) - Bestial Wrath cut, Spiked Collar
// extras, Beast Cleave copy (A4)
class spell_hun_kill_command_bm : public SpellScript
{
    PrepareSpellScript(spell_hun_kill_command_bm);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ Hunter::SPELL_BESTIAL_WRATH, HunterData::SPELL_SPIKED_COLLAR_STRIKE,
            HunterData::SPELL_BEAST_CLEAVE_BUFF, HunterData::SPELL_BEAST_CLEAVE_STRIKE,
            HunterData::SPELL_SPIKED_COLLAR_201829 });
    }

    // Once per cast (L9)
    void HandleAfterCast()
    {
        Player* player = GetCaster()->ToPlayer();
        if (!Hunter::IsHunterActor(player))
            return;

        Hunter::ReduceSpellCooldown(player, Hunter::SPELL_BESTIAL_WRATH, HunterData::KILL_COMMAND_BW_REDUCTION_MS);
    }

    // Casts `strikeId` from the hunter at every enemy around `target`, each for `pct` percent of `damage`
    static void CopyHit(Player* player, Unit* target, uint32 strikeId, int32 damage, int32 pct, float radius,
        uint32 maxTargets)
    {
        std::vector<Unit*> targets;
        Hunter::CollectBmSplashTargets(player, player, target, radius, maxTargets, targets);
        for (Unit* extra : targets)
            player->CastCustomSpell(strikeId, SPELLVALUE_BASE_POINT0, CalculatePct(damage, pct), extra,
                TRIGGERED_FULL_MASK);
    }

    void HandleAfterHit()
    {
        Player* player = GetCaster()->ToPlayer();
        if (!Hunter::IsHunterActor(player))
            return;

        // the final amount (BM §0 contradiction 2)
        int32 const damage = GetHitDamage();
        Unit* target = GetHitUnit();
        if (damage <= 0 || !target)
            return;

        // Spiked Collar 3/3: the share is read from the rank spell (L10)
        if (player->HasAura(HunterData::SPELL_SPIKED_COLLAR_201829))
        {
            int32 const pct = sSpellMgr->AssertSpellInfo(HunterData::SPELL_SPIKED_COLLAR_201829)
                ->Effects[EFFECT_1].CalcValue(player);
            CopyHit(player, target, HunterData::SPELL_SPIKED_COLLAR_STRIKE, damage, pct,
                HunterData::SPIKED_COLLAR_RADIUS_YD, HunterData::SPIKED_COLLAR_MAX_TARGETS);
        }

        // Beast Cleave: the hunter's marker has no eff1, the share lives on the helper's SpellInfo (B5). The Spiked
        // Collar extras above are separate casts and are never copied.
        if (player->HasAura(HunterData::SPELL_BEAST_CLEAVE_BUFF))
        {
            int32 const pct = sSpellMgr->AssertSpellInfo(HunterData::SPELL_BEAST_CLEAVE_BUFF)
                ->Effects[EFFECT_1].CalcValue(player);
            CopyHit(player, target, HunterData::SPELL_BEAST_CLEAVE_STRIKE, damage, pct,
                HunterData::BEAST_CLEAVE_RADIUS_YD, 0);
        }
    }

    void Register() override
    {
        AfterCast += SpellCastFn(spell_hun_kill_command_bm::HandleAfterCast);
        AfterHit += SpellHitFn(spell_hun_kill_command_bm::HandleAfterHit);
    }
};

// 201806 Beast Cleave - the pet's (and, from S1b, the beasts') copy splashes its hits (A5); the pet's share follows
// its family type (hunter-pet-families ruling 24)
class spell_hun_beast_cleave : public AuraScript
{
    PrepareAuraScript(spell_hun_beast_cleave);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ HunterData::SPELL_BEAST_CLEAVE_STRIKE });
    }

    // A gate that decides "no copy" lives here, so no internal cooldown starts on a no-op (L6)
    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* owner = GetUnitOwner();
        if (!owner || owner->IsPlayer() || !GetOwningHunter(owner))
            return false;

        DamageInfo* damageInfo = eventInfo.GetDamageInfo();
        if (!damageInfo || damageInfo->GetDamage() == 0 || !eventInfo.GetActionTarget())
            return false;

        if (eventInfo.GetTypeMask() & PROC_FLAG_DONE_PERIODIC)
            return false;

        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        return !spellInfo || !Hunter::IsBeastCleaveExcluded(spellInfo);
    }

    // hunter-pet-families ruling 24: the hunter's own pet copies by its family type. A Stampede beast keeps the plain
    // share (it is a guardian, not the pet); the hunter's Kill Command copy never comes through here.
    static float GetPetTypeScale(Player const* hunter, Unit const* actor)
    {
        if (Hunter::GetPassthroughKind(hunter, actor) != Hunter::PassthroughKind::Pet)
            return 1.0f;

        switch (Hunter::GetPetType(actor))
        {
            case Hunter::PetType::Ferocity:
                return HunterData::BEAST_CLEAVE_PET_FEROCITY_SCALE;
            case Hunter::PetType::Tenacity:
                return HunterData::BEAST_CLEAVE_PET_TENACITY_SCALE;
            case Hunter::PetType::Cunning:
                return HunterData::BEAST_CLEAVE_PET_CUNNING_SCALE;
            default:
                return 1.0f;
        }
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();

        Unit* actor = eventInfo.GetActor();
        Unit* victim = eventInfo.GetActionTarget();
        DamageInfo* damageInfo = eventInfo.GetDamageInfo();
        Player* hunter = GetOwningHunter(actor);
        if (!actor || !victim || !damageInfo || !hunter)
            return;

        int32 const damage = int32(damageInfo->GetDamage());
        int32 const share = aurEff->GetAmount();
        if (damage <= 0 || share <= 0)
            return;

        int32 const copy = int32(CalculatePct(float(damage), float(share) * GetPetTypeScale(hunter, actor)));
        if (copy <= 0)
            return;

        std::vector<Unit*> targets;
        Hunter::CollectBmSplashTargets(hunter, actor, victim, HunterData::BEAST_CLEAVE_RADIUS_YD, 0, targets);
        for (Unit* extra : targets)
            actor->CastCustomSpell(HunterData::SPELL_BEAST_CLEAVE_STRIKE, SPELLVALUE_BASE_POINT0, copy, extra,
                TRIGGERED_FULL_MASK);
    }

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        // B5: AddAura gives a beast both effects; unguarded, every copy would re-add to every beast forever
        Unit* owner = GetUnitOwner();
        if (!owner || !owner->IsPlayer())
            return;

        Player* player = owner->ToPlayer();
        if (!Hunter::IsHunterActor(player))
            return;

        ApplyToStampedeBeasts(player, HunterData::SPELL_BEAST_CLEAVE_BUFF, GetAura()->GetDuration());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_hun_beast_cleave::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_hun_beast_cleave::HandleProc, EFFECT_1, SPELL_AURA_DUMMY);
        AfterEffectApply += AuraEffectApplyFn(spell_hun_beast_cleave::HandleApply, EFFECT_0, SPELL_AURA_DUMMY,
            AURA_EFFECT_HANDLE_REAL_OR_REAPPLY_MASK);
    }
};

// 19574 Bestial Wrath (the stock spell_hun_bestial_wrath SpellScript stays bound) - The Beast Within and the
// Stampede beasts' copies (A6)
class spell_hun_bestial_wrath_bm : public AuraScript
{
    PrepareAuraScript(spell_hun_bestial_wrath_bm);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ HunterData::SPELL_THE_BEAST_WITHIN, HunterData::SPELL_THE_BEAST_WITHIN_201855,
            HunterData::SPELL_THE_BEAST_WITHIN_201856, HunterData::SPELL_THE_BEAST_WITHIN_201857 });
    }

    // The hunter whose real pet carries this aura (a beast's copy is skipped, so no recursion), else nullptr
    Player* GetRealPetOwner() const
    {
        Unit* caster = GetCaster();
        Player* owner = caster ? caster->ToPlayer() : nullptr;
        if (!owner || !Hunter::IsHunterActor(owner))
            return nullptr;

        Unit* target = GetUnitOwner();
        return target && owner->GetPet() == target ? owner : nullptr;
    }

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Player* owner = GetRealPetOwner();
        if (!owner)
            return;

        // The Beast Within: the highest known rank (5/10/15), read from the rank spell (L10). S1a-4: it lasts as long
        // as Bestial Wrath has left, so a pet_aura reload on resummon doesn't restart it at full duration.
        // An AuraDuration of 0 means "the DBC duration" (Spell.cpp), so a spent Bestial Wrath casts nothing.
        int32 const duration = GetAura()->GetDuration();
        for (uint32 rank : { HunterData::SPELL_THE_BEAST_WITHIN_201857, HunterData::SPELL_THE_BEAST_WITHIN_201856,
                 HunterData::SPELL_THE_BEAST_WITHIN_201855 })
        {
            if (duration == 0)
                break;

            if (!owner->HasAura(rank))
                continue;

            int32 const amount = sSpellMgr->AssertSpellInfo(rank)->Effects[EFFECT_0].CalcValue(owner);
            CustomSpellValues values;
            values.AddSpellMod(SPELLVALUE_BASE_POINT1, amount);
            values.AddSpellMod(SPELLVALUE_AURA_DURATION, duration);
            owner->CastCustomSpell(HunterData::SPELL_THE_BEAST_WITHIN, values, owner, TRIGGERED_FULL_MASK);
            break;
        }

        if (duration != 0)
            ApplyToStampedeBeasts(owner, Hunter::SPELL_BESTIAL_WRATH, duration);
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Player* owner = GetRealPetOwner();
        if (!owner)
            return;

        // dispelled, cancelled or killed: The Beast Within goes with it; a natural expiry lets both end together
        AuraApplication const* application = GetTargetApplication();
        if (application && application->GetRemoveMode() != AURA_REMOVE_BY_EXPIRE)
            owner->RemoveAurasDueToSpell(HunterData::SPELL_THE_BEAST_WITHIN);
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_hun_bestial_wrath_bm::HandleApply, EFFECT_1,
            SPELL_AURA_MOD_DAMAGE_PERCENT_DONE, AURA_EFFECT_HANDLE_REAL);
        AfterEffectRemove += AuraEffectRemoveFn(spell_hun_bestial_wrath_bm::HandleRemove, EFFECT_1,
            SPELL_AURA_MOD_DAMAGE_PERCENT_DONE, AURA_EFFECT_HANDLE_REAL);
    }
};

// 201812 The Beast Within (Mastery) - Kill Command gains Mastery x eff1 % damage, refreshed every second (A7; GS5 M3:
// the factor, 150%, is eff1's amount, applied before rounding)
class spell_hun_tbw_mastery : public AuraScript
{
    PrepareAuraScript(spell_hun_tbw_mastery);

    static int32 GetMasteryAmount(Unit const* owner)
    {
        Player const* player = owner ? owner->ToPlayer() : nullptr;
        return player ? int32(std::lround(Hunter::GetBeastMasteryPetMasteryPct(player))) : 0;
    }

    void CalculateAmount(AuraEffect const* /*aurEff*/, int32& amount, bool& canBeRecalculated)
    {
        Unit* owner = GetUnitOwner();
        if (!owner || !owner->IsPlayer())
            return;

        amount = GetMasteryAmount(owner);
        canBeRecalculated = true;
    }

    void HandlePeriodic(AuraEffect const* /*aurEff*/)
    {
        Unit* owner = GetUnitOwner();
        if (!owner || !owner->IsPlayer())
            return;

        AuraEffect* modEffect = GetEffect(EFFECT_0);
        if (!modEffect || modEffect->GetAuraType() != SPELL_AURA_ADD_PCT_MODIFIER)
            return;

        // Changing the amount re-sends the spell mod to the client, so only do it when the rounded value moved
        int32 const amount = GetMasteryAmount(owner);
        if (amount != modEffect->GetAmount())
            modEffect->ChangeAmount(amount, false);
    }

    void Register() override
    {
        DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_hun_tbw_mastery::CalculateAmount, EFFECT_0,
            SPELL_AURA_ADD_PCT_MODIFIER);
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_hun_tbw_mastery::HandlePeriodic, EFFECT_1,
            SPELL_AURA_PERIODIC_DUMMY);
    }
};

// 34466/34467/34468 Serpent's Swiftness - Steady Shot's Nature hit, and at
// Serpent's Swiftness 3/3 a Kill Command cut per Steady Shot cast (S1b B1, BEAST-MASTERY §4.2, §7.1). Every bound
// rank has eff0 aura DUMMY. 34468's spell_proc row has phase 0x3 (CAST + HIT), the others 0x2 (HIT), so the two
// branches are told apart by the event's phase in both hooks (L9).
class spell_hun_steady_shot_nature : public AuraScript
{
    PrepareAuraScript(spell_hun_steady_shot_nature);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ HunterData::SPELL_STEADY_SHOT, HunterData::SPELL_KILL_COMMAND,
            HunterData::SPELL_STEADY_SHOT_NATURE, HunterData::SPELL_SERPENT_S_SWIFTNESS,
            HunterData::SPELL_SERPENT_S_SWIFTNESS_34467, HunterData::SPELL_SERPENT_S_SWIFTNESS_34468 });
    }

    Player* GetHunter() const
    {
        Unit* owner = GetUnitOwner();
        Player* player = owner ? owner->ToPlayer() : nullptr;
        return Hunter::IsHunterActor(player) ? player : nullptr;
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        if (!spellInfo || spellInfo->Id != HunterData::SPELL_STEADY_SHOT)
            return false;

        Player* player = GetHunter();
        if (!player)
            return false;

        uint32 const phase = eventInfo.GetSpellPhaseMask();

        // CAST (34468's row only): the Kill Command cut, once per Steady Shot cast; there is no DamageInfo here
        if (phase & PROC_SPELL_PHASE_CAST)
            return GetId() == HunterData::SPELL_SERPENT_S_SWIFTNESS_34468;

        if (phase & PROC_SPELL_PHASE_HIT)
        {
            DamageInfo* damageInfo = eventInfo.GetDamageInfo();
            if (!damageInfo || damageInfo->GetDamage() == 0)
                return false;

            // L6: the "does this proc act" gate lives here, not in the handler (review m4)
            Unit* victim = damageInfo->GetVictim();
            if (!victim || !victim->IsAlive() || !player->IsValidAttackTarget(victim))
                return false;

            return true;
        }

        return false;
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();

        Player* player = GetHunter();
        if (!player)
            return;

        uint32 const phase = eventInfo.GetSpellPhaseMask();
        if (phase & PROC_SPELL_PHASE_CAST)
        {
            // 1000 ms, real seconds (34468 eff2, L10)
            int32 const cut = sSpellMgr->AssertSpellInfo(HunterData::SPELL_SERPENT_S_SWIFTNESS_34468)
                ->Effects[EFFECT_2].CalcValue(player);
            if (cut > 0)
                Hunter::ReduceSpellCooldown(player, HunterData::SPELL_KILL_COMMAND, uint32(cut));
            return;
        }

        if (!(phase & PROC_SPELL_PHASE_HIT))
            return;

        DamageInfo* damageInfo = eventInfo.GetDamageInfo();
        Unit* victim = damageInfo ? damageInfo->GetVictim() : nullptr;
        if (!victim || !victim->IsAlive())
            return;

        int32 const pct = GetKnownRankValue(player, { HunterData::SPELL_SERPENT_S_SWIFTNESS_34468,
            HunterData::SPELL_SERPENT_S_SWIFTNESS_34467, HunterData::SPELL_SERPENT_S_SWIFTNESS });
        if (pct <= 0)
            return;

        // The pre-armor figure: damage + cleanDamage (armor loss, block, resilience) + absorb + resist. On a crit the
        // armor came off before the crit doubling (Unit.cpp CalculateSpellDamageTaken), so the armor loss is added
        // once more (B10; exact for a x2 crit, 0-verify 4.3). The block is taken out of that second term, so a
        // blocked crit doesn't count its block twice (review m3); resilience (PvP only) still does.
        uint32 pre = damageInfo->GetUnmitigatedDamage();
        if (eventInfo.GetHitMask() & PROC_HIT_CRITICAL)
        {
            uint32 const notArmor = damageInfo->GetDamage() + damageInfo->GetAbsorb() + damageInfo->GetResist() +
                damageInfo->GetBlock();
            if (pre > notArmor)
                pre += pre - notArmor;
        }

        int32 const damage = CalculatePct(int32(pre), pct);
        if (damage <= 0)
            return;

        player->CastCustomSpell(HunterData::SPELL_STEADY_SHOT_NATURE, SPELLVALUE_BASE_POINT0, damage, victim,
            TRIGGERED_FULL_MASK);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_hun_steady_shot_nature::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_hun_steady_shot_nature::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

// 53256/53259/53260 Cobra Strikes - a Steady Shot cast (CAST row, 10/20/30% x Proc Chance) resets Arcane Shot only;
// Explosive Shot keeps its shared category entry (S1b B2, BEAST-MASTERY §0.11, §7.1)
class spell_hun_cobra_strikes_bm : public AuraScript
{
    PrepareAuraScript(spell_hun_cobra_strikes_bm);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ HunterData::SPELL_ARCANE_SHOT });
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();

        Unit* owner = GetUnitOwner();
        Player* player = owner ? owner->ToPlayer() : nullptr;
        if (!Hunter::IsHunterActor(player))
            return;

        CooldownMechanics::ResetSpellCooldown(player, HunterData::SPELL_ARCANE_SHOT);
    }

    void Register() override
    {
        OnEffectProc += AuraEffectProcFn(spell_hun_cobra_strikes_bm::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

// 3044 Arcane Shot (second class; SHARED's spell_hun_shot_mana stays) - Stomp: the pet stomps at the target once per
// Arcane Shot cast, Cobra Strikes resets included, from any pet distance (S1b B3, BEAST-MASTERY §4.7)
class spell_hun_arcane_shot_bm : public SpellScript
{
    PrepareSpellScript(spell_hun_arcane_shot_bm);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ HunterData::SPELL_STOMP_PET, HunterData::SPELL_STOMP_TALENT });
    }

    void HandleAfterCast()
    {
        Player* player = GetCaster() ? GetCaster()->ToPlayer() : nullptr;
        if (!player || !Hunter::IsHunterActor(player) || !player->HasAura(HunterData::SPELL_STOMP_TALENT))
            return;

        Pet* pet = player->GetPet();
        Unit* target = GetExplTargetUnit();
        if (!pet || !target || !target->IsAlive())
            return;

        // Kill Command's rule: no pet range, the stomp lands at the target. CheckPetCanAct ignores the target when
        // petSpell is null, so the hostility check is our own (L6)
        if (Hunter::CheckPetCanAct(player, target, nullptr) != SPELL_CAST_OK || !pet->IsValidAttackTarget(target))
            return;

        pet->CastSpell(target, HunterData::SPELL_STOMP_PET, TRIGGERED_FULL_MASK);
    }

    void Register() override
    {
        AfterCast += SpellCastFn(spell_hun_arcane_shot_bm::HandleAfterCast);
    }
};

// 201809 Hunter Pet Talent Procs, on the real pet (owner-added, ApplyBmPetAuras) - Culling the Herd on a basic
// attack crit, the Improved Aspect of the Viper capstone on a basic or command crit (S1b B4, BEAST-MASTERY §4.9).
// The spell_proc row already limits it to crits of d2 b22 | b23 spells; neither effect rolls (deterministic).
class spell_hun_bm_pet_procs : public AuraScript
{
    PrepareAuraScript(spell_hun_bm_pet_procs);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ HunterData::SPELL_CULLING_THE_HERD_BUFF, SPELL_REPLENISHMENT,
            HunterData::SPELL_IMPROVED_ASPECT_OF_THE_VIPER_201831, HunterData::SPELL_CULLING_THE_HERD,
            HunterData::SPELL_CULLING_THE_HERD_201842, HunterData::SPELL_CULLING_THE_HERD_201843 });
    }

    static bool IsBasicAttack(SpellInfo const* spellInfo)
    {
        return spellInfo->SpellFamilyName == SPELLFAMILY_HUNTER &&
            (spellInfo->SpellFamilyFlags[2] & FAMILY_FLAG2_PET_BASIC_ATTACK);
    }

    static uint32 GetCullingTheHerdRank(Player const* owner)
    {
        return GetKnownRank(owner, { HunterData::SPELL_CULLING_THE_HERD_201843,
            HunterData::SPELL_CULLING_THE_HERD_201842, HunterData::SPELL_CULLING_THE_HERD });
    }

    // The hunter who added 201809 (the aura's caster, L5), while the aura's pet is still his and nobody else charms it
    // (review m2: a mind-controlled pet must not feed its charmer, nor its owner). The owner's own possession (Eyes
    // of the Beast) still counts.
    Player* GetRealOwner() const
    {
        Unit* caster = GetCaster();
        Player* owner = caster ? caster->ToPlayer() : nullptr;
        if (!owner || !Hunter::IsHunterActor(owner))
            return nullptr;

        Unit* unit = GetUnitOwner();
        Pet* pet = unit ? unit->ToPet() : nullptr;
        if (!pet || pet->GetOwner() != owner)
            return nullptr;

        ObjectGuid const charmer = pet->GetCharmerGUID();
        return charmer.IsEmpty() || charmer == owner->GetGUID() ? owner : nullptr;
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        if (!spellInfo)
            return false;

        Player* owner = GetRealOwner();
        if (!owner)
            return false;

        return (IsBasicAttack(spellInfo) && GetCullingTheHerdRank(owner)) ||
            owner->HasAura(HunterData::SPELL_IMPROVED_ASPECT_OF_THE_VIPER_201831);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();

        Unit* pet = GetUnitOwner();
        Player* owner = GetRealOwner();
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        if (!pet || !owner || !spellInfo)
            return;

        // Culling the Herd (basic attacks only): 201808 is target 1, so it always lands on its caster; the hunter
        // and the pet each cast their own copy (B4)
        if (IsBasicAttack(spellInfo))
        {
            if (uint32 const rank = GetCullingTheHerdRank(owner))
            {
                int32 const amount = sSpellMgr->AssertSpellInfo(rank)->Effects[EFFECT_0].CalcValue(owner);
                if (amount > 0)
                {
                    owner->CastCustomSpell(HunterData::SPELL_CULLING_THE_HERD_BUFF, SPELLVALUE_BASE_POINT0, amount,
                        owner, TRIGGERED_FULL_MASK);
                    pet->CastCustomSpell(HunterData::SPELL_CULLING_THE_HERD_BUFF, SPELLVALUE_BASE_POINT0, amount, pet,
                        TRIGGERED_FULL_MASK);
                }
            }
        }

        // Improved Aspect of the Viper 2/2 capstone (basic or command crit, per target on area commands, F23)
        if (owner->HasAura(HunterData::SPELL_IMPROVED_ASPECT_OF_THE_VIPER_201831))
        {
            owner->EnergizeBySpell(owner, HunterData::SPELL_IMPROVED_ASPECT_OF_THE_VIPER_201831,
                CalculatePct(owner->GetMaxPower(POWER_MANA), HunterData::IAOTV_CAPSTONE_MANA_PCT), POWER_MANA);
            owner->CastSpell(owner, SPELL_REPLENISHMENT, true);
        }
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_hun_bm_pet_procs::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_hun_bm_pet_procs::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

// 201802 Stampede - three guardians of the pet's family attack the target for 15 s (S1b B6, BEAST-MASTERY §4.4,
// PET §9.1). The warlock spell_warl_summon_infernal shape, summoned inline (no meteor delay). No follow motion and
// no AttackStart here: npc_hun_stampede_beast starts its own chase from the GUID it is given (S1b decision 7).
class spell_hun_stampede : public SpellScript
{
    PrepareSpellScript(spell_hun_stampede);

    bool Validate(SpellInfo const* spellInfo) override
    {
        if (!ValidateSpellInfo({ HunterData::SPELL_BESTIAL_WRATH, HunterData::SPELL_BEAST_CLEAVE_BUFF }))
            return false;

        if (!sSummonPropertiesStore.LookupEntry(spellInfo->Effects[EFFECT_0].MiscValueB))
        {
            LOG_ERROR("scripts.hunter", "spell_hun_stampede: spell {} has no SummonProperties {}", spellInfo->Id,
                spellInfo->Effects[EFFECT_0].MiscValueB);
            return false;
        }

        for (uint32 entry : STAMPEDE_BEAST_ENTRIES)
        {
            if (!sObjectMgr->GetCreatureTemplate(entry))
            {
                LOG_ERROR("scripts.hunter", "spell_hun_stampede: creature_template {} does not exist", entry);
                return false;
            }
        }

        return true;
    }

    SpellCastResult CheckCast()
    {
        // CR3: only a hunter Player acts
        Player* player = GetCaster()->ToPlayer();
        if (!player || !Hunter::IsHunterActor(player))
            return SPELL_CAST_OK;

        // a Hero's demon, ghoul or elemental calls no beasts (Classless Hero HC7)
        Pet* pet = player->GetPet();
        if (!pet || !pet->IsAlive() || pet->getPetType() != HUNTER_PET)
            return SPELL_FAILED_NO_PET;

        Unit* target = GetExplTargetUnit();
        if (!target || !target->IsAlive() || !player->IsValidAttackTarget(target))
            return SPELL_FAILED_BAD_TARGETS;

        return SPELL_CAST_OK;
    }

    // Copies the player's `spellId` aura on the pet to `beast` with the pet's remaining duration. S1a's recursion
    // guards make this safe: Bestial Wrath's apply hook skips a non-pet, Beast Cleave's returns on a non-Player.
    static void CopyPetAura(Player* player, Pet* pet, Unit* beast, uint32 spellId)
    {
        // a spent aura (0 ms left) is not copied: the copy would expire on the next update (review m5)
        Aura const* petAura = pet->GetAura(spellId, player->GetGUID());
        if (!petAura || petAura->GetDuration() == 0)
            return;

        if (Aura* copy = player->AddAura(spellId, beast))
            copy->SetDuration(petAura->GetDuration());
    }

    void HandleSummon(SpellEffIndex effIndex)
    {
        PreventHitDefaultEffect(effIndex);

        Player* player = GetCaster() ? GetCaster()->ToPlayer() : nullptr;
        if (!player || !Hunter::IsHunterActor(player))
            return;

        Pet* pet = player->GetPet();
        WorldLocation const* dest = GetHitDest();
        if (!pet || !dest || !pet->GetCreatureTemplate() || pet->getPetType() != HUNTER_PET)
            return;

        SpellInfo const* spellInfo = GetSpellInfo();
        uint32 const spellId = spellInfo->Id;
        uint32 const entry = Hunter::GetStampedeEntry(pet->GetCreatureTemplate()->family);
        SummonPropertiesEntry const* properties =
            sSummonPropertiesStore.LookupEntry(spellInfo->Effects[effIndex].MiscValueB);
        if (!properties)
            return;

        int32 duration = spellInfo->GetDuration();
        player->ApplySpellMod(spellId, SPELLMOD_DURATION, duration);

        // The spell's dest only carries coordinates (its map id stays invalid, bugs log "Summon Infernal summons
        // nothing"), so the map is the player's
        Map* map = player->GetMap();
        Position const center = *dest;
        Unit* target = GetExplTargetUnit();

        std::vector<TempSummon*> beasts;
        for (int32 i = 0; i < HunterData::STAMPEDE_BEAST_COUNT; ++i)
        {
            // evenly on a STAMPEDE_SPREAD_YD ring around the dest, ground height from the player's map
            float const angle = player->GetOrientation() + 2.0f * float(M_PI) * float(i) /
                float(HunterData::STAMPEDE_BEAST_COUNT);
            float x = center.GetPositionX() + HunterData::STAMPEDE_SPREAD_YD * std::cos(angle);
            float y = center.GetPositionY() + HunterData::STAMPEDE_SPREAD_YD * std::sin(angle);
            float z = center.GetPositionZ();
            Acore::NormalizeMapCoord(x);
            Acore::NormalizeMapCoord(y);
            player->UpdateGroundPositionZ(x, y, z);

            // each beast faces the target (else the ring's center), not outward along its ring angle (review MN-4)
            Position spot(x, y, z);
            spot.SetOrientation(target ? spot.GetAbsoluteAngle(target) : spot.GetAbsoluteAngle(center));

            TempSummon* beast = map->SummonCreature(entry, spot, properties, duration, player, spellId);
            if (!beast)
                continue;

            if (properties->Category == SUMMON_CATEGORY_ALLY)
                beast->SetFaction(player->GetFaction());

            // The beast is in m_Controlled once SummonCreature has returned (L4)
            Hunter::RefreshPetPassthrough(player, beast);
            CopyPetAura(player, pet, beast, HunterData::SPELL_BESTIAL_WRATH);
            CopyPetAura(player, pet, beast, HunterData::SPELL_BEAST_CLEAVE_BUFF);

            if (target && target->IsAlive() && beast->AI())
                beast->AI()->SetGUID(target->GetGUID());

            beasts.push_back(beast);
        }

        if (beasts.empty())
            return;

        // The spell's own SPELL_SUMMON combat-log line (Spell::ExecuteLogEffectSummonObject) was skipped along with
        // the default effect; damage meters need it to credit the beasts' damage to the hunter. Same layout as
        // Spell::SendLogExecute.
        WorldPacket data(SMSG_SPELLLOGEXECUTE, 8 + 4 + 4 + 4 + 4 + 8 * beasts.size());
        data << player->GetPackGUID();
        data << uint32(spellId);
        data << uint32(1);                              // effect count
        data << uint32(SPELL_EFFECT_SUMMON);
        data << uint32(beasts.size());                  // target count
        for (TempSummon* beast : beasts)
            data << beast->GetPackGUID();
        player->SendMessageToSet(&data, true);
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_hun_stampede::CheckCast);
        OnEffectHit += SpellEffectFn(spell_hun_stampede::HandleSummon, EFFECT_0, SPELL_EFFECT_SUMMON);
    }
};

void AddSC_hunter_beast_mastery_spell_scripts()
{
    RegisterSpellScript(spell_hun_command);
    RegisterSpellScript(spell_hun_command_splash);
    RegisterSpellScript(spell_hun_command_aoe_falloff);
    RegisterSpellScript(spell_hun_command_execute);
    RegisterSpellScript(spell_hun_command_multihit);
    RegisterSpellScript(spell_hun_command_refresh);
    RegisterSpellAndAuraScriptPair(spell_hun_command_pulse, spell_hun_command_pulse_aura);
    RegisterSpellScript(spell_hun_kill_command_bm);
    RegisterSpellScript(spell_hun_beast_cleave);
    RegisterSpellScript(spell_hun_bestial_wrath_bm);
    RegisterSpellScript(spell_hun_tbw_mastery);
    // S1b
    RegisterSpellScript(spell_hun_steady_shot_nature);
    RegisterSpellScript(spell_hun_cobra_strikes_bm);
    RegisterSpellScript(spell_hun_arcane_shot_bm);
    RegisterSpellScript(spell_hun_bm_pet_procs);
    RegisterSpellScript(spell_hun_stampede);
}
