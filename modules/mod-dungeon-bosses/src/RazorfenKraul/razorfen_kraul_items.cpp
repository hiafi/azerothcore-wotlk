/*
 * mod-dungeon-bosses, Razorfen Kraul: the list item effects of the Razorfen Kraul gear stage (RKG-FX, HANDOFF section
 * 4.1; designer text: docs/dungeons/razorfen-kraul-rework.md ## Loot, ruling 36). The spells are
 * apps/dbc-tools/source/items/razorfen_kraul_effects.py; every damage number is potency, so nothing here sizes a hit.
 * The Flask and the Tusk (scale="budget") carry their own copies on every tier but the Heroic one, bound to the same
 * scripts; their payouts are cast by the data (PROC_TRIGGER_SPELL names each tier's own payout), so no script here
 * casts a family spell. Ids are mirrored in RazorfenKraulItemsLogic.h.
 *
 *   spell_rfk_item_volatile_flask          218660 Volatile Flask (Equip, PROC_TRIGGER_SPELL). One roll per cast of the
 *                                          wearer's own damaging spell on an enemy in combat; the data triggers the
 *                                          tier's 218661 on it.
 *   spell_rfk_item_ramtusks_broken_tusk    218662 Ramtusk's Broken Tusk (Equip, PROC_TRIGGER_SPELL). One roll per cast
 *                                          of the wearer's own landed melee hit; the data triggers the tier's 218663
 *                                          on the wearer.
 *   spell_rfk_item_draught_of_the_boar_god 218664 Blood of the Boar God (the Draught's Use). Once the healing buff
 *                                          landed, the wearer's event queue casts the burn 218665 on the wearer one
 *                                          update later.
 *
 * Nothing is cast inside an aura callback: the burn waits on the wearer's own event queue (killed with the wearer when
 * it leaves the world), which rechecks the map instance. The burn logs one DEBUG line, "rfk-items <effect> ...", in
 * module.dungeonbosses.
 */

#include "GameTime.h"
#include "Log.h"
#include "RazorfenKraulItemsLogic.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"

using namespace RazorfenKraulItems;

static constexpr char const* kLog = "module.dungeonbosses";

// True the first time a cast reaches the proc check, false for its later targets (an event without a spell is always a
// first time). Called from DoCheckProc, before the engine's roll.
static bool FirstRollOfCast(CastStamp& rolled, Spell const* spell)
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
static bool PlayerSide(Unit const* unit)
{
    return unit->IsPlayer() || unit->IsControlledByPlayer();
}

static PayoutTarget StateOf(Unit* wearer, Unit* victim)
{
    PayoutTarget state;
    if (!victim || !victim->IsInWorld() || victim->GetMap() != wearer->GetMap() || victim == wearer)
        return state;

    state.exists = true;
    state.alive = victim->IsAlive();
    state.attackable = wearer->IsValidAttackTarget(victim);
    state.inCombat = victim->IsInCombat();
    state.breakableCrowdControl = victim->HasBreakableByDamageCrowdControlAura(wearer);
    state.playerSide = PlayerSide(victim);
    return state;
}

static ProcCast CastOf(Unit* wearer, ProcEventInfo& eventInfo)
{
    Spell const* spell = eventInfo.GetProcSpell();
    ProcCast cast;
    cast.actorIsWearer = eventInfo.GetActor() == wearer;
    cast.wearerAlive = wearer->IsAlive();
    cast.fromItem = spell && spell->m_CastItem;
    return cast;
}

// =====================================================================================================================
// Roogug

// 218660 Volatile Flask (and its tier copies): the wearer's own landed damaging spell may ignite the enemy hit. One
// roll per cast (an area spell rolls for its first enemy that passes); only an enemy alive, in combat, not under a
// breakable crowd control and not on a player's side. The data rolls the chance and the internal cooldown and triggers
// the tier's 218661.
class spell_rfk_item_volatile_flask : public AuraScript
{
    PrepareAuraScript(spell_rfk_item_volatile_flask);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        if (!VolatileFlaskCounts(CastOf(wearer, eventInfo), StateOf(wearer, eventInfo.GetActionTarget())))
            return false;

        return FirstRollOfCast(_rolled, eventInfo.GetProcSpell());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_rfk_item_volatile_flask::CheckProc);
    }

    CastStamp _rolled;
};

// =====================================================================================================================
// Overlord Ramtusk

// 218662 Ramtusk's Broken Tusk (and its tier copies): the wearer's own landed melee swing or melee ability may fill it
// with Ramtusk's Fury. One roll per cast (a cleave or a Whirlwind rolls once; each auto attack is its own attempt). The
// data rolls the chance and the internal cooldown and triggers the tier's 218663 on the wearer.
class spell_rfk_item_ramtusks_broken_tusk : public AuraScript
{
    PrepareAuraScript(spell_rfk_item_ramtusks_broken_tusk);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        if (!BrokenTuskCounts(CastOf(GetTarget(), eventInfo)))
            return false;

        return FirstRollOfCast(_rolled, eventInfo.GetProcSpell());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_rfk_item_ramtusks_broken_tusk::CheckProc);
    }

    CastStamp _rolled;
};

// =====================================================================================================================
// Charlga Razorflank

// 218664 Blood of the Boar God (the Draught of the Boar God's Use): the healing buff. When it has landed, the wearer's
// event queue casts the burn 218665 on the wearer one update later (never inside this aura callback), if the wearer is
// still in the world, alive and on the map instance it drank on. The burn is its own aura: clicking the buff off
// leaves it running.
class spell_rfk_item_draught_of_the_boar_god : public AuraScript
{
    PrepareAuraScript(spell_rfk_item_draught_of_the_boar_god);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_BOAR_GODS_BURN });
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

            wearer->CastSpell(wearer, SPELL_BOAR_GODS_BURN, true);
            LOG_DEBUG(kLog, "rfk-items draught {} drank: the burn {}", wearer->GetGUID().ToString(),
                wearer->HasAura(SPELL_BOAR_GODS_BURN, wearer->GetGUID()) ? "landed" : "failed");
        }, Milliseconds(0));
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_rfk_item_draught_of_the_boar_god::AfterApply, EFFECT_0,
            SPELL_AURA_MOD_HEALING_DONE_PERCENT, AURA_EFFECT_HANDLE_REAL);
    }
};

void AddSC_razorfen_kraul_items()
{
    RegisterSpellScript(spell_rfk_item_volatile_flask);
    RegisterSpellScript(spell_rfk_item_ramtusks_broken_tusk);
    RegisterSpellScript(spell_rfk_item_draught_of_the_boar_god);
}
