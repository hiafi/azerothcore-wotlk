/*
 * mod-dungeon-bosses, Stormwind Stockade: the item effects of the Stockade gear stage (designer text:
 * docs/dungeons/stormwind-stockade-rework.md ## Loot, approved 2026-11-30). The spells are
 * apps/dbc-tools/source/items/stormwind_stockade_effects.py (the list) and stormwind_stockade_hard_mode_effects.py
 * (Bazil Thredd's hard mode); every damage number is potency, so nothing here sizes a hit. A scaled effect casts its
 * tier's copy (ItemSpellCopies::Resolve, the generated ItemSpellCopies.h): the list items and the Blade. The Lantern
 * and the Whistle are one spell set for every tier. Ids are mirrored in StockadeItemsLogic.h.
 *
 * List effects:
 *   spell_stockade_item_token_of_the_reprieve  216500 Token of the Reprieve (Equip). A heal of the wearer's on a
 *                                              friendly unit (the wearer included) that was below the threshold
 *                                              before the heal; one roll per cast at the aura's chance; the tier's
 *                                              Reprieve 216501 on the wearer.
 *   spell_stockade_item_thandol_span_charge    216503 Thandol Span Charge (Equip). One roll per cast; the tier's fuse
 *                                              216504 on an enemy in combat that carries no fuse of any tier.
 *   spell_stockade_item_thandol_fuse           216504 Thandol Fuse. Burned down or its target dead: the wearer sets
 *                                              off the tier's blast 216505 at the target's spot, next update.
 *   spell_stockade_item_thandol_blast          216505 Thandol Blast. Enemies in combat only, no breakable CC.
 *   spell_stockade_item_smoke_bomb             216506 Thredd's Last Smoke Bomb (Use). Drops the tier's smoke 216507 at
 *                                              the wearer's feet.
 *   spell_stockade_item_smoke_bomb_zone        216507 Smoke Bomb. The smoke holds enemies in combat only, no
 *                                              breakable CC.
 *   spell_stockade_item_prison_shank           216508 Prison Shank (Equip, PROC_TRIGGER_SPELL). One roll per cast;
 *                                              enemies in combat only, no breakable CC.
 * Morbent's Last Draught (216502) and the bleed (216509) are pure data.
 *
 * Hard mode (Bazil Thredd, Storm the Room):
 *   spell_stockade_item_guards_lantern         216520 Stockade Guard's Lantern (Use). Hangs the lantern (look 216523)
 *                                              at the wearer's feet; at once and every second lights the group and
 *                                              its pets near it (216521), Night Blind 216522 the first time; a unit
 *                                              with another lantern's Night Blind is skipped.
 *   spell_stockade_item_guards_lantern_look    216523 the hanging lantern's look: its ground aura admits no unit.
 *   spell_stockade_item_riot_leaders_whistle   216524 Riot Leader's Whistle (Use, and its tier copies). Refused
 *                                              with no holdable enemy; two killable guards (301350, health a share of
 *                                              the wearer's) hold different non-boss enemies (216525) and, every
 *                                              2 sec, have the wearer strike them (the tier's 216529; G3 B + C).
 *   npc_stockade_item_riot_guard               301350 Stockade Guard. Starts nothing, never evades home.
 *   spell_stockade_item_blade_left_in_the_dark 216526 Blade Left in the Dark (Equip). One roll per cast; the tier's
 *                                              mark 216527 on an enemy in combat that carries no mark of any tier.
 *   spell_stockade_item_left_in_the_dark       216527 Left in the Dark. Run out: the living wearer strikes with the
 *                                              tier's 216528, next update.
 *
 * Nothing is cast or destroyed inside an aura removal the engine is still walking (build LESSONS K1): the fuse's blast
 * and the mark's strike wait for the wearer's next update (its own event queue); the guards' despawn is the engine's
 * deferred one. Every payout logs one DEBUG line, "stockade-items <effect> ...", in module.dungeonbosses.
 */

#include "CellImpl.h"
#include "Creature.h"
#include "GameTime.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Group.h"
#include "ItemSpellCopies.h"
#include "Log.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Pet.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "StockadeItemsLogic.h"
#include "TemporarySummon.h"
#include "Unit.h"
#include <algorithm>
#include <array>
#include <list>
#include <vector>

using namespace StockadeItems;

namespace
{
    constexpr char const* kLog = "module.dungeonbosses";

    // The spell `baseId` for the tier of the spell or aura `spellInfo` (itself a declared spell or a copy).
    uint32 TierSpell(SpellInfo const* spellInfo, uint32 baseId)
    {
        return ItemSpellCopies::Resolve(spellInfo->Id, baseId);
    }

    // True the first time a cast reaches the proc check, false for its later targets (an event without a spell, an
    // auto attack or a periodic tick, is always a first time). Called from DoCheckProc, before the engine's roll.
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

    PayoutTarget StateOf(Unit* wearer, Unit* victim)
    {
        PayoutTarget state;
        state.alive = victim->IsAlive();
        state.attackable = wearer->IsValidAttackTarget(victim);
        state.inCombat = victim->IsInCombat();
        state.breakableCrowdControl = victim->HasBreakableByDamageCrowdControlAura(wearer);
        return state;
    }

    // `unit` carries `baseId` or any tier's copy of it, from anybody (one fuse, one mark per target).
    bool HasAnyTier(Unit const* unit, uint32 baseId)
    {
        bool found = false;
        ForEachTierOf(baseId, [&](uint32 id)
        {
            if (!found && unit->HasAura(id))
                found = true;
        });
        return found;
    }

    MarkEnd EndOf(AuraRemoveMode mode)
    {
        switch (mode)
        {
            case AURA_REMOVE_BY_EXPIRE:
                return MarkEnd::Expired;
            case AURA_REMOVE_BY_DEATH:
                return MarkEnd::Died;
            default:
                return MarkEnd::Other;
        }
    }

    // What the boss rule reads of a unit (StockadeItemsLogic.h IsBoss).
    BossSigns BossSignsOf(Unit const* unit)
    {
        BossSigns signs;
        Creature const* creature = unit->ToCreature();
        if (!creature)
            return signs;
        signs.creature = true;
        signs.worldBoss = creature->isWorldBoss();
        signs.dungeonBoss = creature->IsDungeonBoss();
        CreatureTemplate const* info = creature->GetCreatureTemplate();
        signs.bindsInstance = info && info->HasFlagsExtra(CREATURE_FLAG_EXTRA_INSTANCE_BIND);
        signs.bossScript = creature->IsAIEnabled && dynamic_cast<BossAI const*>(creature->AI()) != nullptr;
        return signs;
    }

    using WhistleGuards = std::array<ObjectGuid, kMaxGuards>;

    // `unit` carries a guard's hold (216525) from a guard that is not one of `ownGuards` (another wearer's Whistle).
    bool HeldByAnotherWhistle(Unit const* unit, WhistleGuards const& ownGuards)
    {
        auto const range = unit->GetAppliedAuras().equal_range(SPELL_WHISTLE_RIOT_TAUNT);
        for (auto itr = range.first; itr != range.second; ++itr)
        {
            ObjectGuid const caster = itr->second->GetBase()->GetCasterGUID();
            if (std::find(ownGuards.begin(), ownGuards.end(), caster) == ownGuards.end())
                return true;
        }
        return false;
    }

    // What the guards' picker reads of `unit` (StockadeItemsLogic.h IsHoldable). The NPC-side rules (immune to NPCs,
    // a threat list, taunt immunity) are read from the unit itself: the guard, a plain NPC, is the one that fights it.
    HoldSigns HoldSignsOf(Unit* wearer, Unit* unit, WhistleGuards const& ownGuards)
    {
        HoldSigns signs;
        signs.creature = unit->IsCreature();
        if (!signs.creature)
            return signs;
        signs.alive = unit->IsAlive();
        signs.inCombatWithWearer = unit->IsInCombatWith(wearer);
        signs.attackable = wearer->IsValidAttackTarget(unit);
        signs.boss = IsBoss(BossSignsOf(unit));
        signs.breakableCrowdControl = unit->HasBreakableByDamageCrowdControlAura(wearer);
        signs.playerControlled = unit->IsControlledByPlayer() || unit->GetCharmerOrOwnerPlayerOrPlayerItself();
        signs.immuneToNpc = unit->HasUnitFlag(UNIT_FLAG_IMMUNE_TO_NPC);
        signs.threatList = unit->CanHaveThreatList();
        if (SpellInfo const* taunt = sSpellMgr->GetSpellInfo(SPELL_WHISTLE_RIOT_TAUNT))
            signs.tauntImmune = unit->IsImmunedToSpellEffect(taunt, EFFECT_0)
                || unit->IsImmunedToSpellEffect(taunt, EFFECT_1);
        signs.heldByAnotherWhistle = HeldByAnotherWhistle(unit, ownGuards);
        return signs;
    }

    // The enemies around `wearer` as the guards' picker sees them (`ownGuards`: this Whistle's guards, none for the
    // cast check). Creatures only: a taunt holds no player.
    std::vector<GuardCandidate> GuardCandidates(Unit* wearer, WhistleGuards const& ownGuards = WhistleGuards{})
    {
        std::list<Unit*> found;
        Acore::AnyUnfriendlyUnitInObjectRangeCheck check(wearer, wearer, kWhistleSearchRadius);
        Acore::UnitListSearcher<Acore::AnyUnfriendlyUnitInObjectRangeCheck> searcher(wearer, found, check);
        Cell::VisitObjects(wearer, searcher, kWhistleSearchRadius);

        std::vector<GuardCandidate> candidates;
        for (Unit* unit : found)
        {
            if (!unit->IsCreature())
                continue;
            GuardCandidate candidate;
            candidate.id = unit->GetGUID().GetRawValue();
            candidate.distance = wearer->GetExactDist(unit);
            candidate.holdable = IsHoldable(HoldSignsOf(wearer, unit, ownGuards));
            candidates.push_back(candidate);
        }
        return candidates;
    }

    // The units a lantern may light: the wearer's group (party or raid; the wearer alone without one) and each
    // member's pet, on the wearer's map.
    std::vector<Unit*> LanternUnits(Player* wearer)
    {
        std::vector<Unit*> units;
        auto consider = [&](Player* member)
        {
            if (!member || !member->IsInWorld() || member->GetMap() != wearer->GetMap())
                return;
            units.push_back(member);
            if (Pet* pet = member->GetPet())
                if (pet->IsInWorld())
                    units.push_back(pet);
        };
        if (Group* group = wearer->GetGroup())
        {
            for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
                consider(ref->GetSource());
        }
        else
            consider(wearer);
        return units;
    }
}

// =====================================================================================================================
// Targorr the Dread: Token of the Reprieve

// 216500 Token of the Reprieve (and its tier copies): a heal of the wearer's on a friendly unit that was below the
// threshold (effect 1's amount, percent) before the heal may grant the tier's Reprieve. spell_proc rolls 100% and
// keeps the internal cooldown; the roll at effect 2's chance is here, once per cast.
class spell_stockade_item_token_of_the_reprieve : public AuraScript
{
    PrepareAuraScript(spell_stockade_item_token_of_the_reprieve);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_REPRIEVE) });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        if (!wearer->IsAlive() || eventInfo.GetActor() != wearer)
            return false;
        HealInfo* heal = eventInfo.GetHealInfo();
        if (!heal || !heal->GetTarget() || !wearer->IsFriendlyTo(heal->GetTarget()))
            return false;
        SpellInfo const* healSpell = heal->GetSpellInfo();
        if (!healSpell || healSpell->HasAttribute(SPELL_ATTR3_IGNORE_CASTER_MODIFIERS))
            return false;
        Spell const* spell = eventInfo.GetProcSpell();
        if (spell && spell->m_CastItem)
            return false;   // an item's Use heal (a potion, a healthstone)

        Unit* healed = heal->GetTarget();
        AuraEffect const* threshold = GetEffect(EFFECT_0);
        AuraEffect const* chance = GetEffect(EFFECT_1);
        if (!threshold || !chance)
            return false;
        if (!WasBelowThreshold(healed->GetHealth(), heal->GetEffectiveHeal(), healed->GetMaxHealth(),
            threshold->GetAmount()))
            return false;
        if (!FirstRollOfCast(_rolled, spell))
            return false;
        return roll_chance_i(chance->GetAmount());
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        wearer->CastSpell(wearer, TierSpell(GetSpellInfo(), SPELL_REPRIEVE), true, nullptr, aurEff);
        LOG_DEBUG(kLog, "stockade-items reprieve {} healed {} below the threshold", wearer->GetGUID().ToString(),
            eventInfo.GetActionTarget() ? eventInfo.GetActionTarget()->GetGUID().ToString() : "nobody");
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_stockade_item_token_of_the_reprieve::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_stockade_item_token_of_the_reprieve::HandleProc, EFFECT_0,
            SPELL_AURA_DUMMY);
    }

    CastStamp _rolled;
};

// =====================================================================================================================
// Kam Deepfury: Thandol Span Charge

// 216503 Thandol Span Charge (and its tier copies): a landed attack may light the tier's fuse on the enemy hit. One
// roll per cast; only an enemy in combat, not under a breakable crowd control and carrying no fuse of any tier.
class spell_stockade_item_thandol_span_charge : public AuraScript
{
    PrepareAuraScript(spell_stockade_item_thandol_span_charge);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_THANDOL_FUSE) });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        if (!victim || victim == wearer || !wearer->IsAlive())
            return false;
        if (!FirstRollOfCast(_rolled, eventInfo.GetProcSpell()))
            return false;
        return PayoutReaches(StateOf(wearer, victim)) && !HasAnyTier(victim, SPELL_THANDOL_FUSE);
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        if (!victim)
            return;
        wearer->CastSpell(victim, TierSpell(GetSpellInfo(), SPELL_THANDOL_FUSE), true, nullptr, aurEff);
        LOG_DEBUG(kLog, "stockade-items thandol {} lit a fuse on {}", wearer->GetGUID().ToString(),
            victim->GetGUID().ToString());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_stockade_item_thandol_span_charge::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_stockade_item_thandol_span_charge::HandleProc, EFFECT_0,
            SPELL_AURA_DUMMY);
    }

    CastStamp _rolled;
};

// 216504 Thandol Fuse (and its tier copies), on the enemy: burned down, or its target dead with it, the wearer sets
// off the tier's blast at the target's spot on the wearer's next update (never inside the removal). The wearer may
// be dead (the blast is castable while dead); it must still be on the same map instance.
class spell_stockade_item_thandol_fuse : public AuraScript
{
    PrepareAuraScript(spell_stockade_item_thandol_fuse);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_THANDOL_BLAST) });
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        if (!FuseBlasts(EndOf(GetTargetApplication()->GetRemoveMode())))
            return;
        Unit* wearer = GetCaster();
        Unit* target = GetTarget();
        if (!wearer || !wearer->IsInWorld() || wearer->GetMap() != target->GetMap())
            return;

        Position const spot = target->GetPosition();
        uint32 const blast = TierSpell(GetSpellInfo(), SPELL_THANDOL_BLAST);
        uint32 const mapId = wearer->GetMapId();
        uint32 const instanceId = wearer->GetInstanceId();
        wearer->m_Events.AddEventAtOffset([wearer, spot, blast, mapId, instanceId]()
        {
            if (!wearer->IsInWorld() || wearer->GetMapId() != mapId || wearer->GetInstanceId() != instanceId)
                return;
            wearer->CastSpell(spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(), blast, true);
            LOG_DEBUG(kLog, "stockade-items thandol {} blast at ({:.1f}, {:.1f})", wearer->GetGUID().ToString(),
                spot.GetPositionX(), spot.GetPositionY());
        }, Milliseconds(1));
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_stockade_item_thandol_fuse::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 216505 Thandol Blast (and its tier copies): the area keeps enemies already in combat and not under a crowd control
// that damage breaks (a blast never pulls a pack or breaks a sheep).
class spell_stockade_item_thandol_blast : public SpellScript
{
    PrepareSpellScript(spell_stockade_item_thandol_blast);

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
    }

    void Register() override
    {
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_stockade_item_thandol_blast::FilterTargets,
            EFFECT_0, TARGET_UNIT_DEST_AREA_ENEMY);
    }
};

// =====================================================================================================================
// Bazil Thredd: Thredd's Last Smoke Bomb

// 216506 Thredd's Last Smoke Bomb (and its tier copies), the Use: a positive buff on the wearer (so the bots press
// it); the smoke itself is the tier's 216507, dropped at the wearer's feet once the Use is cast.
class spell_stockade_item_smoke_bomb : public SpellScript
{
    PrepareSpellScript(spell_stockade_item_smoke_bomb);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_SMOKE_BOMB_ZONE) });
    }

    void HandleAfterCast()
    {
        Unit* wearer = GetCaster();
        if (!wearer)
            return;
        wearer->CastSpell(wearer, TierSpell(GetSpellInfo(), SPELL_SMOKE_BOMB_ZONE), true);
        LOG_DEBUG(kLog, "stockade-items smoke bomb {} dropped the smoke", wearer->GetGUID().ToString());
    }

    void Register() override
    {
        AfterCast += SpellCastFn(spell_stockade_item_smoke_bomb::HandleAfterCast);
    }
};

// 216507 Smoke Bomb (and its tier copies), the ground aura: it holds enemies in combat and not under a crowd control
// that damage breaks, re-checked on every area update (a smoke never pulls).
class spell_stockade_item_smoke_bomb_zone : public AuraScript
{
    PrepareAuraScript(spell_stockade_item_smoke_bomb_zone);

    bool CheckAreaTarget(Unit* target)
    {
        Unit* wearer = GetCaster();
        return wearer && target && target != wearer && PayoutReaches(StateOf(wearer, target));
    }

    void Register() override
    {
        DoCheckAreaTarget += AuraCheckAreaTargetFn(spell_stockade_item_smoke_bomb_zone::CheckAreaTarget);
    }
};

// =====================================================================================================================
// Bruegal Ironknuckle: Prison Shank

// 216508 Prison Shank (and its tier copies), a PROC_TRIGGER_SPELL on the enemy hit: one roll per cast (a cleave
// bleeds one enemy), only an enemy alive, attackable, in combat and not under a breakable crowd control.
class spell_stockade_item_prison_shank : public AuraScript
{
    PrepareAuraScript(spell_stockade_item_prison_shank);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        if (!victim || victim == wearer || !wearer->IsAlive())
            return false;
        if (!FirstRollOfCast(_rolled, eventInfo.GetProcSpell()))
            return false;
        return PayoutReaches(StateOf(wearer, victim));
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_stockade_item_prison_shank::CheckProc);
    }

    CastStamp _rolled;
};

// =====================================================================================================================
// Hard mode: Stockade Guard's Lantern

// 216520 Stockade Guard's Lantern, the Use (one spell for every tier): hang the lantern at the wearer's feet (the look
// 216523) and, at once and every second, light each group member and pet alive within the radius of the spot and in
// its sight (216521). A unit with Night Blind is lit only when this lantern gave it; one lit for the first time gets
// Night Blind 216522 from the wearer, and is lit and remembered only once that Night Blind landed. The spot's sight
// is the check: the light and Night Blind ignore the wearer's line of sight (AttributesEx2 0x4).
class spell_stockade_item_guards_lantern : public AuraScript
{
    PrepareAuraScript(spell_stockade_item_guards_lantern);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_LANTERN_LIGHT, SPELL_LANTERN_NIGHT_BLIND, SPELL_LANTERN_LOOK });
    }

    void HandleApply(AuraEffect const* aurEff, AuraEffectHandleModes /*mode*/)
    {
        Unit* wearer = GetTarget();
        _spot = wearer->GetPosition();
        _hung = true;
        wearer->CastSpell(_spot.GetPositionX(), _spot.GetPositionY(), _spot.GetPositionZ(), SPELL_LANTERN_LOOK, true);
        LOG_DEBUG(kLog, "stockade-items lantern {} hung", wearer->GetGUID().ToString());
        Light(aurEff);
    }

    void HandlePeriodic(AuraEffect const* aurEff)
    {
        Light(aurEff);
    }

    void Light(AuraEffect const* /*aurEff*/)
    {
        Player* wearer = GetTarget()->ToPlayer();
        if (!wearer || !wearer->IsAlive() || !_hung)
            return;

        float const radius = GetSpellInfo()->Effects[EFFECT_0].CalcRadius(wearer);
        for (Unit* unit : LanternUnits(wearer))
        {
            if (!unit->IsAlive() || unit->GetExactDist(&_spot) > radius
                || !unit->IsWithinLOS(_spot.GetPositionX(), _spot.GetPositionY(), _spot.GetPositionZ()))
                continue;
            uint64 const id = unit->GetGUID().GetRawValue();
            bool const ours = _memory.Lit(id);
            if (!CanLight(unit->HasAura(SPELL_LANTERN_NIGHT_BLIND), ours))
                continue;
            if (!ours)
            {
                wearer->CastSpell(unit, SPELL_LANTERN_NIGHT_BLIND, true);
                if (!unit->HasAura(SPELL_LANTERN_NIGHT_BLIND, wearer->GetGUID()))
                    continue;   // Night Blind failed: neither lit nor remembered, so no second lantern lights it too
                _memory.Remember(id);
                LOG_DEBUG(kLog, "stockade-items lantern {} lit {}", wearer->GetGUID().ToString(),
                    unit->GetGUID().ToString());
            }
            wearer->CastSpell(unit, SPELL_LANTERN_LIGHT, true);
        }
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_stockade_item_guards_lantern::HandleApply, EFFECT_0,
            SPELL_AURA_PERIODIC_DUMMY, AURA_EFFECT_HANDLE_REAL);
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_stockade_item_guards_lantern::HandlePeriodic, EFFECT_0,
            SPELL_AURA_PERIODIC_DUMMY);
    }

    Position _spot;
    bool _hung = false;
    LanternMemory _memory;
};

// 216523 Stockade Guard's Lantern, the hanging lantern's look: the ground aura admits no unit, so the light stays on
// the ground and no ally carries an empty icon beside Lantern Light (the light itself is 216521 from the Use's pulse).
class spell_stockade_item_guards_lantern_look : public AuraScript
{
    PrepareAuraScript(spell_stockade_item_guards_lantern_look);

    bool CheckAreaTarget(Unit* /*target*/)
    {
        return false;
    }

    void Register() override
    {
        DoCheckAreaTarget += AuraCheckAreaTargetFn(spell_stockade_item_guards_lantern_look::CheckAreaTarget);
    }
};

// =====================================================================================================================
// Hard mode: Riot Leader's Whistle

// 216524 Riot Leader's Whistle, the cast check (G11 A): refused unless a holdable enemy (StockadeItemsLogic.h
// GuardCandidate) is near the wearer, so the 3 min is never wasted.
class spell_stockade_item_riot_leaders_whistle : public SpellScript
{
    PrepareSpellScript(spell_stockade_item_riot_leaders_whistle);

    SpellCastResult CheckCast()
    {
        Unit* wearer = GetCaster();
        if (!wearer || !AnyHoldable(GuardCandidates(wearer)))
            return SPELL_FAILED_NO_VALID_TARGETS;
        return SPELL_CAST_OK;
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_stockade_item_riot_leaders_whistle::CheckCast);
    }
};

// 216524 Riot Leader's Whistle (and its tier copies), the aura (user ruling G3 B + C, 2026-12-05): two guards beside
// the wearer for the aura's time, each with effect 3's percent of the wearer's maximum health (killable); every second
// each living guard keeps its enemy while it stays holdable, else takes the nearest holdable one the other guard does
// not hold, and re-taunts it (216525, cast by the guard); every 2 sec a guard in melee reach of its enemy has the
// wearer strike it with the tier's 216529 (the wearer's attack power, scaled per tier; it ignores the wearer's line
// of sight, the guard's melee reach is the check). A guard with nothing to hold follows the wearer; a dead guard stays
// dead and holds nothing, so the living one can take its enemy. The guards leave with the aura (expiry, death,
// cancel).
class spell_stockade_item_riot_leaders_whistle_aura : public AuraScript
{
    PrepareAuraScript(spell_stockade_item_riot_leaders_whistle_aura);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ SPELL_WHISTLE_RIOT_TAUNT, TierSpell(spellInfo, SPELL_WHISTLE_RIOT_STRIKE) });
    }

    void HandleApply(AuraEffect const* aurEff, AuraEffectHandleModes /*mode*/)
    {
        Unit* wearer = GetTarget();
        if (!wearer->IsAlive())
            return;

        AuraEffect const* count = GetEffect(EFFECT_1);
        std::size_t const guards = count ? std::min<std::size_t>(std::size_t(std::max(count->GetAmount(), 0)),
            kMaxGuards) : kMaxGuards;
        uint32 const stay = uint32(std::max(GetMaxDuration(), 0)) + kGuardTailMs;
        AuraEffect const* share = GetEffect(EFFECT_2);
        uint32 const health = GuardHealth(wearer->GetMaxHealth(), share ? share->GetAmount() : 0);
        for (std::size_t i = 0; i < guards; ++i)
        {
            float const side = (i == 0 ? 1.0f : -1.0f) * kGuardSideAngle;
            Position const pos = wearer->GetFirstCollisionPosition(kGuardSpawnDistance, side);
            TempSummon* guard = wearer->SummonCreature(NPC_WHISTLE_RIOT_GUARD, pos, TEMPSUMMON_TIMED_DESPAWN, stay);
            if (!guard)
                continue;
            guard->SetFaction(wearer->GetFaction());
            guard->SetReactState(REACT_PASSIVE);
            // create health is the base the engine rebuilds max health from (a later UpdateMaxHealth keeps the share)
            guard->SetCreateHealth(health);
            guard->SetStatFlatModifier(UNIT_MOD_HEALTH, BASE_VALUE, static_cast<float>(health));
            guard->UpdateMaxHealth();
            guard->SetHealth(guard->GetMaxHealth());
            guard->GetMotionMaster()->MoveFollow(wearer, kGuardSpawnDistance, side);
            _guards[i] = guard->GetGUID();
        }
        LOG_DEBUG(kLog, "stockade-items whistle {} called {} guards of {} health", wearer->GetGUID().ToString(), guards,
            health);
        Hold(aurEff);
    }

    void HandlePeriodic(AuraEffect const* aurEff)
    {
        Hold(aurEff);
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Unit* wearer = GetTarget();
        for (ObjectGuid const& guid : _guards)
            if (Creature* guard = ObjectAccessor::GetCreature(*wearer, guid))
                guard->DespawnOrUnsummon();     // deferred: the engine removes it on its next update
        _guards = {};
        _holds = GuardHolds{};
    }

    void Hold(AuraEffect const* aurEff)
    {
        Unit* wearer = GetTarget();
        if (!wearer->IsAlive())
            return;

        bool const strike = RiotStrikeThisTick(aurEff->GetTickNumber());
        uint32 const strikeId = TierSpell(GetSpellInfo(), SPELL_WHISTLE_RIOT_STRIKE);
        std::array<Creature*, kMaxGuards> guards{};
        bool active[kMaxGuards] = {};
        for (std::size_t i = 0; i < kMaxGuards; ++i)
        {
            Creature* guard = _guards[i].IsEmpty() ? nullptr : ObjectAccessor::GetCreature(*wearer, _guards[i]);
            if (guard && guard->IsAlive())
            {
                guards[i] = guard;
                active[i] = true;
            }
        }
        AssignHolds(_holds, GuardCandidates(wearer, _guards), active);
        for (std::size_t i = 0; i < kMaxGuards; ++i)
        {
            Creature* guard = guards[i];
            if (!guard)
                continue;
            Unit* enemy = _holds.hold[i] ? ObjectAccessor::GetUnit(*wearer, ObjectGuid(_holds.hold[i])) : nullptr;
            if (!enemy)
            {
                if (guard->GetVictim())
                {
                    guard->AttackStop();
                    float const side = (i == 0 ? 1.0f : -1.0f) * kGuardSideAngle;
                    guard->GetMotionMaster()->MoveFollow(wearer, kGuardSpawnDistance, side);
                }
                continue;
            }
            guard->CastSpell(enemy, SPELL_WHISTLE_RIOT_TAUNT, true);
            if (guard->GetVictim() != enemy && guard->IsAIEnabled)
                guard->AI()->AttackStart(enemy);
            if (strike && guard->IsWithinMeleeRange(enemy))
            {
                wearer->CastSpell(enemy, strikeId, true, nullptr, aurEff);
                LOG_DEBUG(kLog, "stockade-items whistle {} guard {} struck {}", wearer->GetGUID().ToString(), i,
                    enemy->GetGUID().ToString());
            }
        }
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_stockade_item_riot_leaders_whistle_aura::HandleApply, EFFECT_0,
            SPELL_AURA_PERIODIC_DUMMY, AURA_EFFECT_HANDLE_REAL);
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_stockade_item_riot_leaders_whistle_aura::HandlePeriodic,
            EFFECT_0, SPELL_AURA_PERIODIC_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_stockade_item_riot_leaders_whistle_aura::HandleRemove, EFFECT_0,
            SPELL_AURA_PERIODIC_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }

    WhistleGuards _guards{};
    GuardHolds _holds;
};

// 301350 Stockade Guard, the Whistle's guard (G3 C): killable (its health is set by the Whistle), its own swings deal
// nothing (DamageModifier 0; its real damage is the wearer's Riot Strike), it starts no fight on its own (passive;
// the Whistle picks its enemy) and an evade sends it back to the wearer, never home.
struct npc_stockade_item_riot_guard : public ScriptedAI
{
    npc_stockade_item_riot_guard(Creature* creature) : ScriptedAI(creature)
    {
        me->SetReactState(REACT_PASSIVE);
    }

    void EnterEvadeMode(EvadeReason /*why*/) override
    {
        me->AttackStop();
        if (TempSummon* summon = me->ToTempSummon())
            if (Unit* wearer = summon->GetSummonerUnit())
                me->GetMotionMaster()->MoveFollow(wearer, kGuardSpawnDistance, kGuardSideAngle);
    }

    void UpdateAI(uint32 /*diff*/) override
    {
        if (!me->GetVictim())
            return;
        DoMeleeAttackIfReady();
    }
};

// =====================================================================================================================
// Hard mode: Blade Left in the Dark

// 216526 Blade Left in the Dark (and its tier copies): a landed melee hit may mark the enemy with the tier's mark. One
// roll per cast; only an enemy in combat, not under a breakable crowd control and carrying no mark of any tier.
class spell_stockade_item_blade_left_in_the_dark : public AuraScript
{
    PrepareAuraScript(spell_stockade_item_blade_left_in_the_dark);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_BLADE_MARK) });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        if (!victim || victim == wearer || !wearer->IsAlive())
            return false;
        if (!FirstRollOfCast(_rolled, eventInfo.GetProcSpell()))
            return false;
        return PayoutReaches(StateOf(wearer, victim)) && !HasAnyTier(victim, SPELL_BLADE_MARK);
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        if (!victim)
            return;
        wearer->CastSpell(victim, TierSpell(GetSpellInfo(), SPELL_BLADE_MARK), true, nullptr, aurEff);
        LOG_DEBUG(kLog, "stockade-items blade {} marked {}", wearer->GetGUID().ToString(),
            victim->GetGUID().ToString());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_stockade_item_blade_left_in_the_dark::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_stockade_item_blade_left_in_the_dark::HandleProc, EFFECT_0,
            SPELL_AURA_DUMMY);
    }

    CastStamp _rolled;
};

// 216527 Left in the Dark (and its tier copies), on the enemy: run out on a living target, the living wearer on the
// same map strikes it with the tier's 216528 on the wearer's next update (never inside the removal).
class spell_stockade_item_left_in_the_dark : public AuraScript
{
    PrepareAuraScript(spell_stockade_item_left_in_the_dark);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_BLADE_STRIKE) });
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Unit* wearer = GetCaster();
        Unit* target = GetTarget();
        bool const sameMap = wearer && wearer->IsInWorld() && wearer->GetMap() == target->GetMap();
        if (!MarkStrikes(EndOf(GetTargetApplication()->GetRemoveMode()), wearer && wearer->IsAlive(), sameMap))
            return;

        ObjectGuid const targetGuid = target->GetGUID();
        uint32 const strike = TierSpell(GetSpellInfo(), SPELL_BLADE_STRIKE);
        wearer->m_Events.AddEventAtOffset([wearer, targetGuid, strike]()
        {
            if (!wearer->IsInWorld() || !wearer->IsAlive())
                return;
            Unit* victim = ObjectAccessor::GetUnit(*wearer, targetGuid);
            if (!victim || !victim->IsAlive() || !wearer->IsValidAttackTarget(victim))
                return;
            wearer->CastSpell(victim, strike, true);
            LOG_DEBUG(kLog, "stockade-items blade {} struck {} from the shadows", wearer->GetGUID().ToString(),
                victim->GetGUID().ToString());
        }, Milliseconds(1));
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_stockade_item_left_in_the_dark::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

void AddSC_stockade_items()
{
    RegisterSpellScript(spell_stockade_item_token_of_the_reprieve);
    RegisterSpellScript(spell_stockade_item_thandol_span_charge);
    RegisterSpellScript(spell_stockade_item_thandol_fuse);
    RegisterSpellScript(spell_stockade_item_thandol_blast);
    RegisterSpellScript(spell_stockade_item_smoke_bomb);
    RegisterSpellScript(spell_stockade_item_smoke_bomb_zone);
    RegisterSpellScript(spell_stockade_item_prison_shank);
    RegisterSpellScript(spell_stockade_item_guards_lantern);
    RegisterSpellScript(spell_stockade_item_guards_lantern_look);
    RegisterSpellAndAuraScriptPair(spell_stockade_item_riot_leaders_whistle,
        spell_stockade_item_riot_leaders_whistle_aura);
    RegisterCreatureAI(npc_stockade_item_riot_guard);
    RegisterSpellScript(spell_stockade_item_blade_left_in_the_dark);
    RegisterSpellScript(spell_stockade_item_left_in_the_dark);
}
