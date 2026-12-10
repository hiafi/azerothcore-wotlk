/*
 * mod-dungeon-bosses: the tank trinket effects (tank trinket effects stage 1, 2026-12-10; user pick A for all three).
 * The spells are apps/dbc-tools/source/items/gnomeregan_effects.py; the shield's absorb is potency, so nothing here
 * sizes it. A scaled effect casts its tier's copy (ItemSpellCopies::Resolve, the generated ItemSpellCopies.h). Ids are
 * mirrored in TankTrinketsLogic.h. Heart of the Scale and Deadman's Hand are pure data (no script).
 *
 *   spell_gnomer_item_ringside_bell  214248 Ringside Bell (Equip, DUMMY with a TAKEN_DAMAGE proc). A hit that leaves
 *                                    the wearer alive below the threshold (effect 1's amount) while Ringing Ears
 *                                    (214250) is not up rings it: the wearer gets Ringing Ears and casts the tier's
 *                                    214249 (Saved by the Bell) on itself.
 * Saved by the Bell (214249) and Ringing Ears (214250) are pure data.
 *
 * Every payout logs one DEBUG line, "tank-trinkets <effect> ...", in module.dungeonbosses.
 */

#include "ItemSpellCopies.h"
#include "Log.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "TankTrinketsLogic.h"
#include "Unit.h"

using namespace TankTrinkets;

static constexpr char const* kLog = "module.dungeonbosses";

// =====================================================================================================================
// Gnomeregan: Ringside Bell

// 214248 (and its tier copies), on the wearer: any damage taken (a boss's triggered spell too: TRIGGERED_CAN_PROC)
// that leaves the wearer alive below the threshold, with no Ringing Ears up, rings the bell. The wearer gets the
// lockout first, then casts its tier's shield on itself. The DUMMY's default proc does nothing useful, so it is
// prevented.
class spell_gnomer_item_ringside_bell : public AuraScript
{
    PrepareAuraScript(spell_gnomer_item_ringside_bell);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_SAVED_BY_THE_BELL, SPELL_RINGING_EARS });
    }

    bool CheckProc(ProcEventInfo& /*eventInfo*/)
    {
        Unit* wearer = GetTarget();
        AuraEffect const* threshold = GetEffect(EFFECT_0);
        if (!threshold)
            return false;

        BellState state;
        state.wearerAlive = wearer->IsAlive();
        state.belowThreshold = wearer->HealthBelowPct(threshold->GetAmount());
        state.ringingEars = wearer->HasAura(SPELL_RINGING_EARS);
        return BellRings(state);
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        wearer->CastSpell(wearer, SPELL_RINGING_EARS, true);
        wearer->CastSpell(wearer, ItemSpellCopies::Resolve(GetSpellInfo()->Id, SPELL_SAVED_BY_THE_BELL), true, nullptr,
            aurEff);
        LOG_DEBUG(kLog, "tank-trinkets ringside bell rang for {}", wearer->GetGUID().ToString());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_gnomer_item_ringside_bell::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_gnomer_item_ringside_bell::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

void AddSC_tank_trinkets()
{
    RegisterSpellScript(spell_gnomer_item_ringside_bell);
}
