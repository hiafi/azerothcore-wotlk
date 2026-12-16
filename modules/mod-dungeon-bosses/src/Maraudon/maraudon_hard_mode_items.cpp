/*
 * mod-dungeon-bosses, Maraudon: the hard mode item effects of the Maraudon gear stage (MARG-HM, HANDOFF section 4.3;
 * designer text: docs/dungeons/maraudon-rework.md ## Loot, "Hard mode list", decisions 42 and 43). The spells are
 * apps/dbc-tools/source/items/maraudon_hard_mode_effects.py and the helpers source/npcs/maraudon/hard_mode_items.py;
 * every damage, mana and heal number is data, so nothing here sizes one. Every effect is scaled (budget): each tier
 * above 71 carries its own copies bound to the same scripts, and a script casts its tier's spell by TierSpell. Ids
 * are mirrored in MaraudonHardModeItemsLogic.h; the shared rules are MaraudonItemsCommon.h and the shared engine glue
 * MaraudonItemsEngine.h (MARG-FX's).
 *
 *   spell_mara_item_blade_of_eternal_darkness  218970 Blade (Equip). The wearer's own damaging spell (not an item's)
 *                                              on an enemy a payout may reach, one roll per cast; the data casts the
 *                                              tier's strike and mana.
 *   spell_mara_item_chain_of_the_first_khans   218973 Chain (Equip). The wearer's own attack or damaging spell on an
 *                                              enemy a payout may reach, one roll per cast; the data casts the call.
 *   spell_mara_item_call_of_the_first_khans    218974 the call: a spectral Khan (301381) appears beside the wearer
 *                                              and charges the enemy; the wearer's event queue lands the tier's hit
 *                                              218975 on arrival (at once with no path).
 *   spell_mara_item_bond_of_stone              218976 Bond of Stone (Use). Counts the landed hits taken, at most the
 *                                              cap; when the bond ends the wearer's event queue casts the tier's
 *                                              burst 218977 with the count.
 *   spell_mara_item_shattered_bond             218977 the burst: enemies a payout may reach, the nearest 5; each hit
 *                                              times the count.
 *   spell_mara_item_zaetars_last_breath        218978 Zaetar's Last Breath (Equip). A helpful spell of the wearer's
 *                                              own on an ally the bloom may reach, one roll per cast; then the
 *                                              tier's keeper 218979 on the wearer and the bloom at the ally's feet.
 *   spell_mara_item_zaetars_bloom              218979 the keeper: holds the spot and its flower (301382); each tick
 *                                              the wearer casts the tier's 218980 at the spot.
 *   spell_mara_item_zaetars_bloom_heal         218980 a tick: allies the bloom may reach, in sight of the spot, the
 *                                              nearest 5.
 *   spell_mara_item_mothers_grief              218981 Mother's Grief (Equip). The wearer's own melee hit, one stack per
 *                                              cast; the data casts the tier's Grief.
 *
 * Nothing is cast inside an aura removal: the burst and the Khan's hit wait on the wearer's event queue, which rechecks
 * the map and instance and finds the units again by guid (build LESSONS K1). A replaced flower fades through
 * DespawnOrUnsummon (deferred to the map's next update); the Khan and the flower are timed summons. Every action logs
 * one DEBUG line, "mara-hm-items <effect> ...", in module.dungeonbosses.
 */

#include "Creature.h"
#include "Log.h"
#include "MaraudonHardModeItemsLogic.h"
#include "MaraudonItemsEngine.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "PathGenerator.h"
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
#include <algorithm>
#include <cmath>
#include <list>

using namespace MaraudonHardModeItems;
using namespace MaraudonItemsEngine;

static constexpr char const* kLog = "module.dungeonbosses";
static constexpr char const* kBloomScript = "spell_mara_item_zaetars_bloom";

// The Khan (G6 A): it appears this far to the wearer's side, runs at this speed, lands its hit at most this long after
// the call, and fades a second after that.
static constexpr float kKhanSpawnDistance = 3.0f;
static constexpr float kKhanSpawnAngle = static_cast<float>(M_PI) / 2.0f;
static constexpr float kKhanSpeed = 30.0f;
static constexpr uint32 kKhanMaxTravelMs = 1500;
static constexpr uint32 kKhanStayMs = kKhanMaxTravelMs + 1000;
// The bloom's flower outlives the keeper's 6 sec by this much (its last tick lands at 6 sec).
static constexpr uint32 kBloomTailMs = 500;

// The length of a path the navigation mesh built (the sum of its legs).
static float PathLength(PathGenerator const& path)
{
    Movement::PointsArray const& points = path.GetPath();
    float length = 0.0f;
    for (std::size_t i = 1; i < points.size(); ++i)
        length += (points[i] - points[i - 1]).length();
    return length;
}

// =====================================================================================================================
// Princess Theradras, Mother of the Centaur (hard mode): Blade of Eternal Darkness

// 218970 Blade of Eternal Darkness (and its tier copies): a landed damaging spell of the wearer's own (the data keeps
// landed harmful spells with damage, no periodic tick, no wand shot), on an enemy alive, attackable, in combat, not
// under a breakable crowd control and never player side; then one roll per cast (EnemyHitRolls: the filters first).
// The data then rolls the 15% and the internal cooldown and casts the tier's strike and mana.
class spell_mara_item_blade_of_eternal_darkness : public AuraScript
{
    PrepareAuraScript(spell_mara_item_blade_of_eternal_darkness);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        return EnemyHitRolls(_rolled, StampOf(eventInfo.GetProcSpell()), CastOf(wearer, eventInfo),
            StateOf(wearer, eventInfo.GetActionTarget()));
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mara_item_blade_of_eternal_darkness::CheckProc);
    }

    CastStamp _rolled;
};

// =====================================================================================================================
// Princess Theradras, Mother of the Centaur (hard mode): Chain of the First Khans

// 218973 Chain of the First Khans (and its tier copies): a landed attack or damaging spell of the wearer's own on an
// enemy a payout may reach; then one roll per cast. The data rolls the 20% and the internal cooldown and casts the
// tier's call on that enemy.
class spell_mara_item_chain_of_the_first_khans : public AuraScript
{
    PrepareAuraScript(spell_mara_item_chain_of_the_first_khans);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        return EnemyHitRolls(_rolled, StampOf(eventInfo.GetProcSpell()), CastOf(wearer, eventInfo),
            StateOf(wearer, eventInfo.GetActionTarget()));
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mara_item_chain_of_the_first_khans::CheckProc);
    }

    CastStamp _rolled;
};

// 218974 Call of the First Khans (and its tier copies), on the enemy: a spectral Khan (a look) appears beside the
// wearer and charges along the navigation mesh's path; the hit (the tier's 218975) is the wearer's, cast from the
// wearer's event queue when the Khan arrives (KhanArrivalMs), or at once when no full path exists, if the wearer is
// still on that map and instance and the enemy still one a payout may reach (KhanLands).
class spell_mara_item_call_of_the_first_khans : public SpellScript
{
    PrepareSpellScript(spell_mara_item_call_of_the_first_khans);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_CHARGE_OF_THE_FIRST_KHAN) });
    }

    void HandleCall(SpellEffIndex /*effIndex*/)
    {
        Unit* wearer = GetCaster();
        Unit* enemy = GetHitUnit();
        if (!wearer || !enemy)
            return;

        uint32 const hitId = TierSpell(GetSpellInfo(), SPELL_CHARGE_OF_THE_FIRST_KHAN);
        Position const from = wearer->GetFirstCollisionPosition(kKhanSpawnDistance, kKhanSpawnAngle);
        bool hasPath = false;
        float length = 0.0f;
        if (TempSummon* khan = wearer->SummonCreature(NPC_SPECTRAL_KHAN, from, TEMPSUMMON_TIMED_DESPAWN, kKhanStayMs))
        {
            khan->SetReactState(REACT_PASSIVE);
            khan->SetFacingToObject(enemy);
            PathGenerator path(khan);
            bool const built = path.CalculatePath(enemy->GetPositionX(), enemy->GetPositionY(), enemy->GetPositionZ());
            hasPath = KhanHasPath(built, path.GetPathType());
            if (hasPath)
            {
                length = PathLength(path);
                khan->GetMotionMaster()->MoveCharge(path, kKhanSpeed);
            }
        }

        uint32 const delay = KhanArrivalMs(length, kKhanSpeed, hasPath, kKhanMaxTravelMs);
        ObjectGuid const enemyGuid = enemy->GetGUID();
        Place const place = PlaceOf(wearer);
        wearer->m_Events.AddEventAtOffset([wearer, enemyGuid, place, hitId]()
        {
            Unit* target = ObjectAccessor::GetUnit(*wearer, enemyGuid);
            if (!KhanLands(StillThere(wearer, place), StateOf(wearer, target)))
                return;

            wearer->CastSpell(target, hitId, true);
            LOG_DEBUG(kLog, "mara-hm-items khan {} charged {}", wearer->GetGUID().ToString(),
                target->GetGUID().ToString());
        }, Milliseconds(delay));
        LOG_DEBUG(kLog, "mara-hm-items khan {} called at {} (path {}, {} ms)", wearer->GetGUID().ToString(),
            enemyGuid.ToString(), hasPath, delay);
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_mara_item_call_of_the_first_khans::HandleCall, EFFECT_0,
            SPELL_EFFECT_DUMMY);
    }
};

// =====================================================================================================================
// Princess Theradras, Mother of the Centaur (hard mode): Bond of Stone

// 218976 Bond of Stone (and its tier copies), the Use's aura on the wearer: each landed hit taken while it holds (the
// data's TAKEN flags and hit mask) adds one to the count while the wearer lives, at most effect 2's amount (G24 A).
// When the aura goes, however it goes, the wearer's event queue casts the tier's burst with the count (never inside
// the removal: build LESSONS K1), if the bond took a hit and the wearer is still on that map and instance.
class spell_mara_item_bond_of_stone : public AuraScript
{
    PrepareAuraScript(spell_mara_item_bond_of_stone);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_SHATTERED_BOND) });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        return BondCountsHit(GetTarget()->IsAlive(), eventInfo.GetHitMask());
    }

    void HandleHit(AuraEffect const* aurEff, ProcEventInfo& /*eventInfo*/)
    {
        _hits = NextBondCount(_hits, aurEff->GetAmount());
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Unit* wearer = GetTarget();
        int32 const hits = _hits;
        if (hits <= 0)
            return;

        uint32 const burstId = TierSpell(GetSpellInfo(), SPELL_SHATTERED_BOND);
        Place const place = PlaceOf(wearer);
        wearer->m_Events.AddEventAtOffset([wearer, place, burstId, hits]()
        {
            if (!BurstFires(hits, StillThere(wearer, place)))
                return;

            wearer->CastCustomSpell(wearer, burstId, nullptr, &hits, nullptr, true);
            LOG_DEBUG(kLog, "mara-hm-items bond of stone {} shattered after {} hits", wearer->GetGUID().ToString(),
                hits);
        }, Milliseconds(0));
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mara_item_bond_of_stone::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_mara_item_bond_of_stone::HandleHit, EFFECT_1, SPELL_AURA_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_mara_item_bond_of_stone::HandleRemove, EFFECT_0,
            SPELL_AURA_MOD_DAMAGE_PERCENT_TAKEN, AURA_EFFECT_HANDLE_REAL);
    }

    int32 _hits = 0;
};

// 218977 Shattered Bond (and its tier copies): effect 2 carries the count (read at launch, once per cast); each
// enemy's hit is multiplied by it before crit and mitigation (OnHit runs before the damage is dealt, the Dire Maul Gaze
// precedent). The hit keeps enemies a payout may reach (the engine checks the sight from the wearer, the burst's
// center), the nearest 5 (MaxTargets). The DUMMY is on the wearer: its hit deals nothing (no damage to multiply).
class spell_mara_item_shattered_bond : public SpellScript
{
    PrepareSpellScript(spell_mara_item_shattered_bond);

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
            return !unit || !PayoutReaches(StateOf(wearer, unit));
        });
        KeepNearest(targets, *wearer, GetSpellInfo()->MaxAffectedTargets);
    }

    void HandleCount(SpellEffIndex /*effIndex*/)
    {
        _hits = GetEffectValue();
    }

    void HandleHit()
    {
        SetHitDamage(BurstDamage(GetHitDamage(), _hits));
    }

    void Register() override
    {
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_mara_item_shattered_bond::FilterTargets,
            EFFECT_0, TARGET_UNIT_SRC_AREA_ENEMY);
        OnEffectLaunch += SpellEffectFn(spell_mara_item_shattered_bond::HandleCount, EFFECT_1, SPELL_EFFECT_DUMMY);
        OnHit += SpellHitFn(spell_mara_item_shattered_bond::HandleHit);
    }

    int32 _hits = 1;
};

// =====================================================================================================================
// Princess Theradras, Mother of the Centaur (hard mode): Zaetar's Last Breath

// 218979 Zaetar's Bloom (and its tier copies), the keeper on the wearer: it holds one spot (one bloom per wearer).
// Plant moves the spot to the ally's feet and sets the flower there (the old one fades); each tick the wearer casts
// the tier's heal at the spot while it is in world on the spot's map and instance (BloomTicks).
class spell_mara_item_zaetars_bloom : public AuraScript
{
    PrepareAuraScript(spell_mara_item_zaetars_bloom);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_ZAETARS_BLOOM_HEAL) });
    }

public:
    void Plant(Unit const* ally)
    {
        Unit* wearer = GetUnitOwner();
        if (!wearer || !ally)
            return;

        if (Creature* old = ObjectAccessor::GetCreature(*wearer, _flower))
            old->DespawnOrUnsummon();   // deferred: the engine removes it on its next update
        _flower.Clear();

        _spot.Relocate(ally->GetPositionX(), ally->GetPositionY(), ally->GetPositionZ(), ally->GetOrientation());
        bool const replaced = PlantBloom(_plot, PlaceOf(wearer));
        uint32 const stay = uint32(std::max(GetMaxDuration(), 0)) + kBloomTailMs;
        if (TempSummon* flower = wearer->SummonCreature(NPC_ZAETARS_BLOOM, _spot, TEMPSUMMON_TIMED_DESPAWN, stay))
        {
            flower->SetReactState(REACT_PASSIVE);
            _flower = flower->GetGUID();
        }
        LOG_DEBUG(kLog, "mara-hm-items zaetar {} bloomed at {} (replaced {})", wearer->GetGUID().ToString(),
            ally->GetGUID().ToString(), replaced);
    }

private:
    void HandleTick(AuraEffect const* aurEff)
    {
        Unit* wearer = GetTarget();
        if (!BloomTicks(_plot, wearer->IsInWorld(), PlaceOf(wearer)))
            return;

        wearer->CastSpell(_spot.GetPositionX(), _spot.GetPositionY(), _spot.GetPositionZ(),
            TierSpell(GetSpellInfo(), SPELL_ZAETARS_BLOOM_HEAL), true, nullptr, aurEff);
    }

    void Register() override
    {
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_mara_item_zaetars_bloom::HandleTick, EFFECT_0,
            SPELL_AURA_PERIODIC_DUMMY);
    }

    BloomPlot _plot;
    Position _spot;
    ObjectGuid _flower;
};

// 218978 Zaetar's Last Breath (and its tier copies): a landed helpful spell of the wearer's own (not an item's, not a
// self-only spell) on a living friendly unit that is the wearer or a player of its group or raid, never hostile or
// charmed; then one roll per cast (BloomRolls: the filters first). The data rolls the 20% and the internal cooldown;
// the proc casts the tier's keeper on the wearer itself (the default cast is prevented: it would not know the spot)
// and plants the bloom at the ally's feet.
class spell_mara_item_zaetars_last_breath : public AuraScript
{
    PrepareAuraScript(spell_mara_item_zaetars_last_breath);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_ZAETARS_BLOOM) });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        return BloomRolls(_rolled, StampOf(eventInfo.GetProcSpell()), HelpfulOf(wearer, eventInfo),
            AllyOf(wearer, eventInfo.GetActionTarget()));
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        Unit* ally = eventInfo.GetActionTarget();
        if (!ally)
            return;

        uint32 const keeperId = TierSpell(GetSpellInfo(), SPELL_ZAETARS_BLOOM);
        wearer->CastSpell(wearer, keeperId, true, nullptr, aurEff);
        if (Aura* keeper = wearer->GetAura(keeperId))
            if (auto* script = keeper->GetScript<spell_mara_item_zaetars_bloom>(kBloomScript))
                script->Plant(ally);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mara_item_zaetars_last_breath::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_mara_item_zaetars_last_breath::HandleProc, EFFECT_0,
            SPELL_AURA_PROC_TRIGGER_SPELL);
    }

    CastStamp _rolled;
};

// 218980 Zaetar's Bloom (a tick, and its tier copies): allies the bloom may reach (AllyReaches) that the spot can see
// (the heal ignores line of sight, so the engine's check from the wearer is skipped), the nearest to the spot first,
// at most the spell's MaxTargets (5).
class spell_mara_item_zaetars_bloom_heal : public SpellScript
{
    PrepareSpellScript(spell_mara_item_zaetars_bloom_heal);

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
            return !unit || !BloomHealHolds(AllyOf(wearer, unit),
                unit->IsWithinLOS(spot->GetPositionX(), spot->GetPositionY(), spot->GetPositionZ()));
        });
        KeepNearest(targets, *spot, GetSpellInfo()->MaxAffectedTargets);
    }

    void Register() override
    {
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_mara_item_zaetars_bloom_heal::FilterTargets,
            EFFECT_0, TARGET_UNIT_DEST_AREA_ALLY);
    }
};

// =====================================================================================================================
// Princess Theradras, Mother of the Centaur (hard mode): Mother's Grief

// 218981 Mother's Grief (and its tier copies): a landed melee hit of the wearer's own (not an item's spell), the
// wearer alive; one stack per cast (GriefRolls). The data casts the tier's Grief on the wearer: a stack, up to 5,
// each refreshing the 4 sec.
class spell_mara_item_mothers_grief : public AuraScript
{
    PrepareAuraScript(spell_mara_item_mothers_grief);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        return GriefRolls(_rolled, StampOf(eventInfo.GetProcSpell()), CastOf(GetTarget(), eventInfo));
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_mara_item_mothers_grief::CheckProc);
    }

    CastStamp _rolled;
};

void AddSC_maraudon_hard_mode_items()
{
    RegisterSpellScript(spell_mara_item_blade_of_eternal_darkness);
    RegisterSpellScript(spell_mara_item_chain_of_the_first_khans);
    RegisterSpellScript(spell_mara_item_call_of_the_first_khans);
    RegisterSpellScript(spell_mara_item_bond_of_stone);
    RegisterSpellScript(spell_mara_item_shattered_bond);
    RegisterSpellScript(spell_mara_item_zaetars_bloom);
    RegisterSpellScript(spell_mara_item_zaetars_last_breath);
    RegisterSpellScript(spell_mara_item_zaetars_bloom_heal);
    RegisterSpellScript(spell_mara_item_mothers_grief);
}
