/*
 * mod-dungeon-bosses, Dire Maul: the list item effects of the Dire Maul gear stage (DMG-FX1; designer text:
 * docs/dungeons/dire-maul-rework.md ## Loot). The spells are apps/dbc-tools/source/items/dire_maul_effects.py; every
 * damage and heal number is potency, so nothing here sizes a hit. A scaled effect casts its tier's copy
 * (ItemSpellCopies::Resolve, the generated ItemSpellCopies.h). Ids are mirrored in DireMaulItemsLogic.h.
 *
 *   spell_dmaul_item_pimgibs_collar      217040 Pimgib's Collar (Equip). One roll per cast of the wearer's own
 *                                        damaging spell on an enemy in combat; casts the tier's imp buff 217041 on
 *                                        the wearer and hands it the enemy hit.
 *   spell_dmaul_item_pimgibs_imp         217041 Pimgib's Imp (the 10 sec buff). The look-only imp 301355 follows the
 *                                        wearer; every 2 sec the wearer casts the tier's Firebolt 217042 at its
 *                                        current target, else at the proc's enemy; the wearer dead or out of combat
 *                                        ends it; the imp leaves with the buff.
 *   spell_dmaul_item_mindtap_talisman    217043 Mindtap Talisman (Equip, PROC_TRIGGER_SPELL). Only spells that cost
 *                                        mana (spell_proc's REQ_MANA_COST also passes rage and energy costs).
 *   spell_dmaul_item_last_call           217047 Last Call (the Bell's Use). A heal whose cast had a cast time spends
 *                                        a charge when it finishes; anything else spends none.
 * Vigilance (217045), Kreeg's Brew (217046), the Counterattack Lodestone (217048-217050) and Razor Gauntlets
 * (217051-217052) are pure data.
 *
 * Nothing is cast or destroyed inside an aura removal (build LESSONS K1): the imp's despawn is the engine's deferred
 * DespawnOrUnsummon. Every payout logs one DEBUG line, "dmaul-items <effect> ...", in module.dungeonbosses.
 */

#include "Creature.h"
#include "DireMaulItemsLogic.h"
#include "GameTime.h"
#include "ItemSpellCopies.h"
#include "Log.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "TemporarySummon.h"
#include "Unit.h"

using namespace DireMaulItems;

namespace
{
    constexpr char const* kLog = "module.dungeonbosses";
    constexpr char const* kImpScriptName = "spell_dmaul_item_pimgibs_imp";

    // The spell `baseId` for the tier of the spell or aura `spellInfo` (itself a declared spell or a copy).
    uint32 TierSpell(SpellInfo const* spellInfo, uint32 baseId)
    {
        return ItemSpellCopies::Resolve(spellInfo->Id, baseId);
    }

    // True the first time a cast reaches the proc check, false for its later targets (an event without a spell is
    // always a first time). Called from DoCheckProc, before the engine's roll.
    bool FirstRollOfCast(CastStamp& rolled, Spell const* spell)
    {
        if (!spell)
            return true;
        CastStamp const now{ spell, spell->GetSpellInfo()->Id, spell->m_cast_count,
            CastMoment(spell->GetDelayStart(), static_cast<uint64>(GameTime::GetGameTimeMS().count())) };
        if (SameCast(rolled, now))
            return false;
        rolled = now;
        return true;
    }

    // A player, or any unit a player controls (a pet, a guardian, a charmed unit).
    bool PlayerSide(Unit const* unit)
    {
        return unit->IsPlayer() || unit->IsControlledByPlayer();
    }

    PayoutTarget StateOf(Unit* wearer, Unit* victim)
    {
        PayoutTarget state;
        if (!victim || !victim->IsInWorld() || victim->GetMap() != wearer->GetMap())
            return state;
        state.exists = true;
        state.alive = victim->IsAlive();
        state.attackable = wearer->IsValidAttackTarget(victim);
        state.inCombat = victim->IsInCombat();
        state.breakableCrowdControl = victim->HasBreakableByDamageCrowdControlAura(wearer);
        state.playerSide = PlayerSide(victim);
        return state;
    }

    ImpCandidate CandidateOf(Unit* wearer, Unit* unit)
    {
        ImpCandidate candidate;
        candidate.state = StateOf(wearer, unit);
        candidate.inRange = candidate.state.exists && wearer->IsWithinDistInMap(unit, kFireboltRange);
        return candidate;
    }

    bool CastFromItem(Spell const* spell)
    {
        return spell && spell->m_CastItem;
    }
}

// =====================================================================================================================
// Lethtendris (Pimgib): Pimgib's Collar

// 217041 Pimgib's Imp (and its tier copies), the 10 sec buff on the wearer: the look-only imp follows the wearer and
// every tick the wearer casts the tier's Firebolt at its current target, else at the enemy the proc hit.
class spell_dmaul_item_pimgibs_imp : public AuraScript
{
    PrepareAuraScript(spell_dmaul_item_pimgibs_imp);

public:
    // The Collar's proc (a new imp, or a refresh of the buff while the imp is out): remember the proc's enemy, bring
    // the imp if it is not out, and re-arm its own timer to the refreshed buff.
    void Called(ObjectGuid fallback)
    {
        _fallback = fallback;
        Unit* wearer = GetUnitOwner();  // called from the Collar's proc, outside this aura's own hooks
        if (!wearer || !wearer->IsInWorld())
            return;
        uint32 const stayMs = ImpStayMs(GetDuration());
        if (Creature* imp = ObjectAccessor::GetCreature(*wearer, _imp))
        {
            if (TempSummon* summon = imp->ToTempSummon())
                summon->SetTimer(stayMs);
            return;
        }
        BringImp(wearer, stayMs);
    }

private:
    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_PIMGIBS_FIREBOLT) });
    }

    void BringImp(Unit* wearer, uint32 stayMs)
    {
        Position const beside = wearer->GetFirstCollisionPosition(kImpFollowDistance, kImpFollowAngle);
        TempSummon* imp = wearer->SummonCreature(NPC_PIMGIBS_IMP, beside, TEMPSUMMON_TIMED_DESPAWN, stayMs);
        if (!imp)
            return;
        imp->SetReactState(REACT_PASSIVE);
        imp->AttackStop();
        imp->GetMotionMaster()->MoveFollow(wearer, kImpFollowDistance, kImpFollowAngle);
        _imp = imp->GetGUID();
        LOG_DEBUG(kLog, "dmaul-items pimgib {} called an imp", wearer->GetGUID().ToString());
    }

    void HandleTick(AuraEffect const* aurEff)
    {
        Unit* wearer = GetTarget();
        if (!ImpStays(wearer->IsAlive(), wearer->IsInCombat()))
        {
            SetDuration(0);
            return;
        }

        Creature* imp = ObjectAccessor::GetCreature(*wearer, _imp);
        if (!imp)
        {
            // A wearer that changed maps (or an imp gone early): one imp per wearer, brought back beside it.
            BringImp(wearer, ImpStayMs(GetDuration()));
            imp = ObjectAccessor::GetCreature(*wearer, _imp);
        }

        Unit* selected = ObjectAccessor::GetUnit(*wearer, wearer->GetTarget());
        Unit* fallback = ObjectAccessor::GetUnit(*wearer, _fallback);
        Unit* victim = nullptr;
        switch (PickImpTarget(CandidateOf(wearer, selected), CandidateOf(wearer, fallback)))
        {
            case ImpPick::Selected:
                victim = selected;
                break;
            case ImpPick::Fallback:
                victim = fallback;
                break;
            default:
                return;
        }

        if (imp)
        {
            imp->SetFacingToObject(victim);
            imp->HandleEmoteCommand(EMOTE_ONESHOT_SPELL_CAST);
        }
        wearer->CastSpell(victim, TierSpell(GetSpellInfo(), SPELL_PIMGIBS_FIREBOLT), true, nullptr, aurEff);
        LOG_DEBUG(kLog, "dmaul-items pimgib {} firebolt at {}", wearer->GetGUID().ToString(),
            victim->GetGUID().ToString());
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        if (Creature* imp = ObjectAccessor::GetCreature(*GetTarget(), _imp))
            imp->DespawnOrUnsummon();   // deferred: the engine removes it on its next update
        _imp.Clear();
        _fallback.Clear();
        LOG_DEBUG(kLog, "dmaul-items pimgib {} imp left", GetTarget()->GetGUID().ToString());
    }

    void Register() override
    {
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_dmaul_item_pimgibs_imp::HandleTick, EFFECT_0,
            SPELL_AURA_PERIODIC_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_dmaul_item_pimgibs_imp::HandleRemove, EFFECT_0,
            SPELL_AURA_PERIODIC_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }

    ObjectGuid _imp;
    ObjectGuid _fallback;
};

// 217040 Pimgib's Collar (and its tier copies): the wearer's own landed damaging spell may call the imp. One roll per
// cast; only an enemy in combat, not under a breakable crowd control and not on a player's side.
class spell_dmaul_item_pimgibs_collar : public AuraScript
{
    PrepareAuraScript(spell_dmaul_item_pimgibs_collar);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_PIMGIBS_IMP) });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        if (!victim || victim == wearer)
            return false;
        Spell const* spell = eventInfo.GetProcSpell();
        if (!CollarCounts(eventInfo.GetActor() == wearer, wearer->IsAlive(), CastFromItem(spell),
            StateOf(wearer, victim)))
            return false;
        return FirstRollOfCast(_rolled, spell);
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        if (!victim)
            return;
        uint32 const impBuff = TierSpell(GetSpellInfo(), SPELL_PIMGIBS_IMP);
        wearer->CastSpell(wearer, impBuff, true, nullptr, aurEff);
        if (Aura* buff = wearer->GetAura(impBuff, wearer->GetGUID()))
            if (spell_dmaul_item_pimgibs_imp* imp = buff->GetScript<spell_dmaul_item_pimgibs_imp>(kImpScriptName))
                imp->Called(victim->GetGUID());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_dmaul_item_pimgibs_collar::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_dmaul_item_pimgibs_collar::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }

    CastStamp _rolled;
};

// =====================================================================================================================
// Magister Kalendris: Mindtap Talisman

// 217043 Mindtap Talisman (and its tier copies): only the wearer's own spells that cost mana (not rage, energy or
// runic power) and are not an item's. The cast phase fires once per cast; the data rolls the chance and the internal
// cooldown and triggers the tier's 217044.
class spell_dmaul_item_mindtap_talisman : public AuraScript
{
    PrepareAuraScript(spell_dmaul_item_mindtap_talisman);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        if (!spellInfo || eventInfo.GetActor() != wearer || !wearer->IsAlive())
            return false;
        return CostsMana(spellInfo->PowerType, spellInfo->ManaCost, spellInfo->ManaCostPercentage,
            CastFromItem(eventInfo.GetProcSpell()));
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_dmaul_item_mindtap_talisman::CheckProc);
    }
};

// =====================================================================================================================
// Stomper Kreeg: Last Call Bell

// 217047 Last Call: the buff's 3 charges go only to heals whose cast had a cast time (G2 A); the engine drops a
// charge on each accepted proc and ends the buff with the last. The casting speed itself is the aura's own effect.
class spell_dmaul_item_last_call : public AuraScript
{
    PrepareAuraScript(spell_dmaul_item_last_call);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        Spell const* spell = eventInfo.GetProcSpell();
        if (!spellInfo || !spell || eventInfo.GetActor() != wearer)
            return false;
        LastCallCast cast;
        cast.heals = spellInfo->HasEffect(SPELL_EFFECT_HEAL) || spellInfo->HasAura(SPELL_AURA_PERIODIC_HEAL);
        cast.castTimeMs = spell->GetCastTime();
        cast.channeled = spellInfo->IsChanneled();
        cast.fromItem = CastFromItem(spell);
        cast.triggered = spell->IsTriggered();
        bool const spends = SpendsLastCallCharge(cast);
        if (spends)
            LOG_DEBUG(kLog, "dmaul-items last call {} spent a charge on {}", wearer->GetGUID().ToString(),
                spellInfo->Id);
        return spends;
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_dmaul_item_last_call::CheckProc);
    }
};

void AddSC_dire_maul_items()
{
    RegisterSpellScript(spell_dmaul_item_pimgibs_imp);
    RegisterSpellScript(spell_dmaul_item_pimgibs_collar);
    RegisterSpellScript(spell_dmaul_item_mindtap_talisman);
    RegisterSpellScript(spell_dmaul_item_last_call);
}
