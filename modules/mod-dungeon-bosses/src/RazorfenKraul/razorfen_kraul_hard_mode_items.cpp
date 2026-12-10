/*
 * mod-dungeon-bosses, Razorfen Kraul: the hard mode item effects (the Razorfen Kraul gear stage, RKG-HM, HANDOFF
 * section 4.3; designer text: docs/dungeons/razorfen-kraul-rework.md ## Loot, "Hard mode: Charlga Razorflank, The
 * Plagued Well", ruling 36). The spells are apps/dbc-tools/source/items/razorfen_kraul_hard_mode_effects.py; every
 * damage number is potency, so nothing here sizes a hit. The Jawbone (scale="budget") carries its own copies on every
 * tier above 71, bound to the same scripts, so a script never casts a family spell by its base id:
 * ItemSpellCopies::Resolve (the generated ItemSpellCopies.h) gives the copy in the tier of the spell or aura it runs
 * for, and the base id on the 71 tier. The Bulwark of the Boar God (218692, Swollen 218693) is pure data: no script.
 *
 *   spell_rfk_item_jawbone_of_the_risen_crone  218690 Jawbone of the Risen Crone (Equip). One roll per damaging cast
 *                                              on an enemy in combat, no well of this wearer still open; a proc opens
 *                                              the tier's Tainted Well 218691 at the target's position.
 *   spell_rfk_item_tainted_well                218691 the well: enemies alive, in combat, no breakable crowd control,
 *                                              never player side, in sight of the well.
 *   spell_rfk_item_vial_of_tainted_blood       218694 Vial of Tainted Blood (Use). Once the damage buff landed, the
 *                                              wearer's event queue casts the burn 218695 on the wearer one update
 *                                              later.
 *
 * Nothing is cast inside an aura callback: the burn waits on the wearer's own event queue (killed with the wearer when
 * it leaves the world), which rechecks the map instance. Every payout logs one DEBUG line, "rfk-hm-items <effect>
 * ...", in module.dungeonbosses.
 */

#include "DynamicObject.h"
#include "GameTime.h"
#include "ItemSpellCopies.h"
#include "Log.h"
#include "RazorfenKraulHardModeItemsLogic.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"

using namespace RazorfenKraulHardModeItems;

static constexpr char const* kLog = "module.dungeonbosses";

static uint64 NowMs()
{
    return static_cast<uint64>(GameTime::GetGameTimeMS().count());
}

// The spell `baseId` for the tier of the spell or aura `spellInfo` (itself one of the declared spells or a copy).
static uint32 TierSpell(SpellInfo const* spellInfo, uint32 baseId)
{
    return ItemSpellCopies::Resolve(spellInfo->Id, baseId);
}

static CastStamp StampOf(Spell const* spell)
{
    if (!spell)
        return CastStamp{};

    return CastStamp{ spell, spell->GetSpellInfo()->Id, spell->m_cast_count,
        CastMoment(spell->GetDelayStart(), NowMs()) };
}

// True the first time a cast reaches the proc check, false for its later targets. Called from DoCheckProc, before
// the engine's chance roll.
static bool FirstRollOfCast(CastStamp& rolled, Spell const* spell)
{
    CastStamp const now = StampOf(spell);
    if (SameCast(rolled, now))
        return false;

    rolled = now;
    return true;
}

// A player, or any unit a player controls (a pet, a guardian, a charmed player).
static bool PlayerSide(Unit const* unit)
{
    return unit->IsPlayer() || unit->IsControlledByPlayer();
}

static PayoutTarget StateOf(Unit* wearer, Unit* victim)
{
    PayoutTarget state;
    state.alive = victim->IsAlive();
    state.attackable = wearer->IsValidAttackTarget(victim);
    state.inCombat = victim->IsInCombat();
    state.breakableCrowdControl = victim->HasBreakableByDamageCrowdControlAura(wearer);
    state.playerSide = PlayerSide(victim);
    return state;
}

// =====================================================================================================================
// Charlga Razorflank, The Plagued Well: Jawbone of the Risen Crone

// 218690 Jawbone of the Risen Crone (and its tier copies): a landed damaging spell may open a Tainted Well under the
// target. One roll per cast; only an enemy alive, in combat, not under a breakable crowd control, never player side,
// and only when no well of this wearer is still open. The spot is the target's position now; the well stays there.
class spell_rfk_item_jawbone_of_the_risen_crone : public AuraScript
{
    PrepareAuraScript(spell_rfk_item_jawbone_of_the_risen_crone);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_TAINTED_WELL) });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        if (!victim || victim == wearer || !wearer->IsAlive())
            return false;

        if (!FirstRollOfCast(_rolled, eventInfo.GetProcSpell()))
            return false;

        if (!MayOpenWell(NowMs(), _wellEndsMs))
            return false;

        return PayoutReaches(StateOf(wearer, victim));
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        if (!victim)
            return;

        uint32 const well = TierSpell(GetSpellInfo(), SPELL_TAINTED_WELL);
        WellSpot const spot{ victim->GetPositionX(), victim->GetPositionY(), victim->GetPositionZ() };
        wearer->CastSpell(spot.x, spot.y, spot.z, well, true, nullptr, aurEff);
        if (!wearer->GetDynObject(well))
            return;

        SpellInfo const* wellInfo = sSpellMgr->GetSpellInfo(well);
        _wellEndsMs = WellEndsAt(NowMs(), wellInfo ? wellInfo->GetDuration() : 0);
        LOG_DEBUG(kLog, "rfk-hm-items jawbone {} opened a well at ({:.1f}, {:.1f}) under {}",
            wearer->GetGUID().ToString(), spot.x, spot.y, victim->GetGUID().ToString());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_rfk_item_jawbone_of_the_risen_crone::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_rfk_item_jawbone_of_the_risen_crone::HandleProc, EFFECT_0,
            SPELL_AURA_DUMMY);
    }

    CastStamp _rolled;
    uint64 _wellEndsMs = 0;
};

// 218691 Tainted Well (and its tier copies): the dynobject keeps enemies alive, attackable, already in combat, not
// under a crowd control that damage breaks, never player side, and in sight of the well (the spell ignores line of
// sight, so the engine's own check from the dynobject is skipped and made here). Rerun at every target update: a unit
// that stops passing loses the aura.
class spell_rfk_item_tainted_well : public AuraScript
{
    PrepareAuraScript(spell_rfk_item_tainted_well);

    bool CheckAreaTarget(Unit* target)
    {
        Unit* wearer = GetCaster();
        DynamicObject* well = GetDynobjOwner();
        if (!wearer || !well || !target || target == wearer)
            return false;

        return WellHolds(StateOf(wearer, target), well->IsWithinLOSInMap(target));
    }

    void Register() override
    {
        DoCheckAreaTarget += AuraCheckAreaTargetFn(spell_rfk_item_tainted_well::CheckAreaTarget);
    }
};

// =====================================================================================================================
// Charlga Razorflank, The Plagued Well: Vial of Tainted Blood

// 218694 Vial of Tainted Blood: the Use's damage buff. When it has landed, the wearer's event queue casts the burn
// 218695 on the wearer one update later (never inside this aura callback), if the wearer is still in the world, alive
// and on the map instance it drank on. The burn is its own aura: clicking the buff off leaves it running.
class spell_rfk_item_vial_of_tainted_blood : public AuraScript
{
    PrepareAuraScript(spell_rfk_item_vial_of_tainted_blood);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_TAINTED_BLOOD });
    }

    void AfterApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Unit* wearer = GetTarget();
        BurnStart const start{ wearer->GetMapId(), wearer->GetInstanceId() };
        wearer->m_Events.AddEventAtOffset([wearer, start]()
        {
            BurnLanding now;
            now.wearerInWorld = wearer->IsInWorld();
            now.wearerAlive = wearer->IsAlive();
            now.wearerMapId = wearer->GetMapId();
            now.wearerInstanceId = wearer->GetInstanceId();
            if (!BurnLands(start, now))
                return;

            wearer->CastSpell(wearer, SPELL_TAINTED_BLOOD, true);
            LOG_DEBUG(kLog, "rfk-hm-items vial {} drank: the burn {}", wearer->GetGUID().ToString(),
                wearer->HasAura(SPELL_TAINTED_BLOOD, wearer->GetGUID()) ? "landed" : "failed");
        }, Milliseconds(0));
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_rfk_item_vial_of_tainted_blood::AfterApply, EFFECT_0,
            SPELL_AURA_MOD_DAMAGE_PERCENT_DONE, AURA_EFFECT_HANDLE_REAL);
    }
};

void AddSC_razorfen_kraul_hard_mode_items()
{
    RegisterSpellScript(spell_rfk_item_jawbone_of_the_risen_crone);
    RegisterSpellScript(spell_rfk_item_tainted_well);
    RegisterSpellScript(spell_rfk_item_vial_of_tainted_blood);
}
