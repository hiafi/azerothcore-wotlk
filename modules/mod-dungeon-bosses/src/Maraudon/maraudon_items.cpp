/*
 * mod-dungeon-bosses, Maraudon: the list item effects of the Maraudon gear stage (MARG-FX, HANDOFF section 4.1;
 * designer text: docs/dungeons/maraudon-rework.md ## Loot, decision 42). The spells are
 * apps/dbc-tools/source/items/maraudon_effects.py and the mine source/npcs/maraudon/items.py; every damage and heal
 * number is potency (the mana an amount the copies scale), so nothing here sizes a hit. Every effect is
 * scale="budget": its tier copies run the same scripts, so a script never casts a family spell by its base id
 * (TierSpell, ItemSpellCopies::Resolve through the generated ItemSpellCopies.h, gives the tier's copy). Ids are
 * mirrored in MaraudonItemsLogic.h; the shared rules are MaraudonItemsCommon.h and the engine glue
 * MaraudonItemsEngine.h (shared with maraudon_hard_mode_items.cpp).
 *
 *   spell_mara_item_satyrs_lash                 218947, 218949, 218951, 218955, 218940: the hit procs (one class,
 *   spell_mara_item_claw_of_celebras            spell_mara_item_hit_proc, registered under each item's name). The
 *   spell_mara_item_gatorbite_axe               wearer's own landed hit (melee for the four weapons, attacks and
 *   spell_mara_item_princess_theradras_scepter  damaging spells for the Dud Detonator: the proc rows) on an enemy a
 *   spell_mara_item_dud_detonator               payout may reach, one roll per cast; the data triggers the tier's
 *                                               payout (218948, 218950, 218952, 218956, 218941).
 *   spell_mara_item_dud_detonator_drop          218941 the drop: the mine (301380) at the enemy's feet; the fuse (the
 *                                               drop's duration) later, from the wearer's event queue, the mine shows
 *                                               218943 and the wearer casts the tier's 218942 at the spot.
 *   spell_mara_item_dud_detonator_blast         218942 the blast: enemies a payout may reach, in sight of the spot,
 *                                               the nearest MaxTargets (5).
 *   spell_mara_item_keepers_lucid_charm         218944 the Use: the party area keeps the wearer and players of its
 *                                               group or raid, alive, never hostile or charmed.
 *   spell_mara_item_shardling_core              218945 (Equip, a TAKEN proc on a dodge or parry): the wearer alive, the
 *                                               attacker an enemy a payout may reach; the data flings the tier's
 *                                               218946.
 *   spell_mara_item_fist_of_stone               218953 (Equip, PROC_TRIGGER_SPELL_WITH_VALUE): a helpful spell of the
 *                                               wearer's own on an ally a helpful payout may reach, one roll per cast;
 *                                               the data casts 218954 with the tier's mana.
 * The other payouts (218943, 218946, 218948, 218950, 218952, 218954, 218956) are pure data.
 *
 * Nothing is cast inside an aura removal or a damage calculation: the hit procs, the shard and the mana cast through
 * their proc data; the mine is set from the drop's own effect handler (the Blackguard's Signet shape) and the blast
 * waits for the wearer's event queue (build LESSONS K1: the mine's guid stored and found again, the map and instance
 * checked). Every mine logs one DEBUG line, "mara-items dud detonator ...", in module.dungeonbosses.
 */

#include "Creature.h"
#include "Log.h"
#include "MaraudonItemsEngine.h"
#include "MaraudonItemsLogic.h"
#include "ObjectAccessor.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "TemporarySummon.h"
#include "Unit.h"
#include <list>

using namespace MaraudonItems;
using namespace MaraudonItemsEngine;

static constexpr char const* kLog = "module.dungeonbosses";

// =====================================================================================================================
// Lord Vyletongue, Celebras the Cursed, Rotgrip, Tinkerer Gizlock, Princess Theradras: the hit procs

// 218947 Satyr's Lash, 218949 Claw of Celebras, 218951 Gatorbite Axe, 218955 Princess Theradras' Scepter, 218940 Dud
// Detonator (and their tier copies): the wearer's own landed hit may land the item's payout on the enemy hit. The
// payout rule first, then one roll per cast (HitProcRolls: a cleave, a Multi-Shot or an Arcane Explosion rolls for its
// first enemy that passes; Blizzard's ticks are triggered casts and never proc). The data rolls the chance and the
// internal cooldown and triggers the tier's payout.
class spell_mara_item_hit_proc : public AuraScript
{
    PrepareAuraScript(spell_mara_item_hit_proc);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        return HitProcRolls(_rolled, StampOf(eventInfo.GetProcSpell()), CastOf(wearer, eventInfo),
            StateOf(wearer, eventInfo.GetActionTarget()));
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mara_item_hit_proc::CheckProc);
    }

    CastStamp _rolled;
};

// =====================================================================================================================
// Tinkerer Gizlock: Dud Detonator's mine

// 218941 (and its tier copies), on the enemy hit: the mine appears at the enemy's feet (its position at the hit: the
// mine stays where it fell) and the fuse (this spell's duration) later the wearer's event queue sets it off: the mine
// shows the explosion and the wearer casts this tier's blast at the spot. The event lives in the wearer's own queue,
// so it dies with the wearer (logout, removal) and the captured pointer never outlives it; a wearer that left the map
// or instance sets off nothing.
class spell_mara_item_dud_detonator_drop : public SpellScript
{
    PrepareSpellScript(spell_mara_item_dud_detonator_drop);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_DUD_BLAST), SPELL_DUD_BLAST_LOOK });
    }

    void HandleDrop(SpellEffIndex /*effIndex*/)
    {
        Unit* wearer = GetCaster();
        Unit* victim = GetHitUnit();
        if (!wearer || !victim)
            return;

        uint32 const fuseMs = FuseMs(GetSpellInfo()->GetDuration());
        uint32 const blastId = TierSpell(GetSpellInfo(), SPELL_DUD_BLAST);
        Position const spot = victim->GetPosition();
        ObjectGuid mineGuid;
        if (TempSummon* mine = wearer->SummonCreature(NPC_DUD_MINE, spot, TEMPSUMMON_TIMED_DESPAWN,
            MineLifeMs(fuseMs)))
        {
            mine->SetReactState(REACT_PASSIVE);
            mineGuid = mine->GetGUID();
        }

        Place const set = PlaceOf(wearer);
        LOG_DEBUG(kLog, "mara-items dud detonator {} drops a mine at ({:.1f}, {:.1f}, {:.1f}): blast {} in {} ms",
            wearer->GetGUID().ToString(), spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(), blastId,
            fuseMs);
        wearer->m_Events.AddEventAtOffset([wearer, spot, set, blastId, mineGuid]()
        {
            if (!StillThere(wearer, set))
                return;

            if (Creature* mine = ObjectAccessor::GetCreature(*wearer, mineGuid))
                mine->CastSpell(mine, SPELL_DUD_BLAST_LOOK, true);
            wearer->CastSpell(spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(), blastId, true);
        }, Milliseconds(fuseMs));
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_mara_item_dud_detonator_drop::HandleDrop, EFFECT_0,
            SPELL_EFFECT_DUMMY);
    }
};

// 218942 (and its tier copies), at the mine's spot: enemies alive, attackable, in combat, not under a crowd control
// damage breaks, never player side, in sight of the spot (the spell ignores line of sight, so the engine's check from
// the wearer is skipped: Stockade m1); then the nearest MaxTargets (5), so the engine's random cut has nothing left.
class spell_mara_item_dud_detonator_blast : public SpellScript
{
    PrepareSpellScript(spell_mara_item_dud_detonator_blast);

    void FilterTargets(std::list<WorldObject*>& targets)
    {
        Unit* wearer = GetCaster();
        WorldLocation const* spot = GetExplTargetDest();
        if (!wearer || !spot)
        {
            targets.clear();
            return;
        }

        targets.remove_if([wearer, spot](WorldObject* object)
        {
            Unit* unit = object->ToUnit();
            return !unit || !AreaEnemyHolds(StateOf(wearer, unit),
                unit->IsWithinLOS(spot->GetPositionX(), spot->GetPositionY(), spot->GetPositionZ()));
        });
        KeepNearest(targets, *spot, GetSpellInfo()->MaxAffectedTargets);
        LOG_DEBUG(kLog, "mara-items dud detonator {} blast hits {}", wearer->GetGUID().ToString(), targets.size());
    }

    void Register() override
    {
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_mara_item_dud_detonator_blast::FilterTargets,
            EFFECT_0, TARGET_UNIT_DEST_AREA_ENEMY);
    }
};

// =====================================================================================================================
// Celebras the Cursed: Keeper's Lucid Charm

// 218944 (and its tier copies), the Use: the engine's party area (the wearer's party within the radius) is cut to the
// wearer and players of its group or raid, alive, never hostile to the wearer, never charmed (CharmReaches): a pet, a
// guardian or a mind-controlled member gets no heal.
class spell_mara_item_keepers_lucid_charm : public SpellScript
{
    PrepareSpellScript(spell_mara_item_keepers_lucid_charm);

    void FilterTargets(std::list<WorldObject*>& targets)
    {
        Unit* wearer = GetCaster();
        if (!wearer)
        {
            targets.clear();
            return;
        }

        targets.remove_if([wearer](WorldObject* object)
        {
            Unit* unit = object->ToUnit();
            return !unit || !CharmReaches(AllyOf(wearer, unit));
        });
    }

    void Register() override
    {
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_mara_item_keepers_lucid_charm::FilterTargets,
            EFFECT_0, TARGET_UNIT_CASTER_AREA_PARTY);
    }
};

// =====================================================================================================================
// Landslide: Shardling Core, Fist of Stone

// 218945 (and its tier copies), on the wearer: a melee hit taken that the wearer dodged or parried, from an attacker
// a payout may reach (never a player or a unit a player controls), the wearer alive (ShardFlies). The data's 3 sec
// internal cooldown throttles it and its PROC_TRIGGER_SPELL flings the tier's shard at the attacker (on a taken proc
// the engine's trigger target is the actor).
class spell_mara_item_shardling_core : public AuraScript
{
    PrepareAuraScript(spell_mara_item_shardling_core);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        return ShardFlies(wearer->IsAlive(), eventInfo.GetHitMask(), StateOf(wearer, eventInfo.GetActor()));
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mara_item_shardling_core::CheckProc);
    }
};

// 218953 (and its tier copies), on the wearer: a landed helpful spell of the wearer's own (not an item's, not a
// self-only spell) on a living friendly unit that is the wearer or a player of its group or raid, never hostile or
// charmed; then one roll per cast (HelpfulProcRolls: the filters first). The data rolls the 20% and the 10 sec internal
// cooldown and casts 218954 with this tier's mana (PROC_TRIGGER_SPELL_WITH_VALUE); its effect gives it to the wearer.
class spell_mara_item_fist_of_stone : public AuraScript
{
    PrepareAuraScript(spell_mara_item_fist_of_stone);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        return HelpfulProcRolls(_rolled, StampOf(eventInfo.GetProcSpell()), HelpfulOf(wearer, eventInfo),
            AllyOf(wearer, eventInfo.GetActionTarget()));
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mara_item_fist_of_stone::CheckProc);
    }

    CastStamp _rolled;
};

void AddSC_maraudon_items()
{
    RegisterSpellScriptWithArgs(spell_mara_item_hit_proc, "spell_mara_item_satyrs_lash");
    RegisterSpellScriptWithArgs(spell_mara_item_hit_proc, "spell_mara_item_claw_of_celebras");
    RegisterSpellScriptWithArgs(spell_mara_item_hit_proc, "spell_mara_item_gatorbite_axe");
    RegisterSpellScriptWithArgs(spell_mara_item_hit_proc, "spell_mara_item_princess_theradras_scepter");
    RegisterSpellScriptWithArgs(spell_mara_item_hit_proc, "spell_mara_item_dud_detonator");
    RegisterSpellScript(spell_mara_item_dud_detonator_drop);
    RegisterSpellScript(spell_mara_item_dud_detonator_blast);
    RegisterSpellScript(spell_mara_item_keepers_lucid_charm);
    RegisterSpellScript(spell_mara_item_shardling_core);
    RegisterSpellScript(spell_mara_item_fist_of_stone);
}
