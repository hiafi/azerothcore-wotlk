/*
 * mod-dungeon-bosses, Zul'Gurub: the hard mode item effects (the Zul'Gurub gear stage; designer text:
 * docs/dungeons/zul-gurub-rework.md ## Loot, the six "Hard mode" tables). The spells are
 * apps/dbc-tools/source/items/zul_gurub_hard_mode_effects.py; every damage and heal number is potency, so nothing here
 * sizes a hit. Every hard mode item has one tier (81 Epic): no per-tier copies, the scripts cast the base ids. The list
 * effects (zul_gurub_effects.py, 216400-216419) are pure data and have no script here.
 *
 * ZGG-FX1 (Jeklik, Venoxis, Mar'li):
 *   spell_zg_item_wings_of_vengeance         216421 Wings of Vengeance (Equip). One roll per cast; a proc sends the
 *                                            dive 216422 at the enemy just hit, when it is in combat.
 *   spell_zg_item_censer_of_serenity         216425 Censer of Serenity (Equip). One roll per cast of a direct heal;
 *                                            a proc casts 216426 (one poison) on the healed ally, 216427 (the
 *                                            blessed ground) at its feet and the pulse 216432 on the wearer,
 *                                            replacing the wearer's last circle.
 *   spell_zg_item_blessed_ground             216432 Blessed Ground (the pulse). Each pulse heals the most injured
 *                                            group members in the wearer's 216427 circle (216428).
 *   spell_zg_item_broodmothers_silk_leggings 216430 Broodmother's Silk Leggings (Equip). One roll per damaging cast;
 *                                            a proc casts 216431 on the enemy hit (the wearer's last bite ends first).
 *   spell_zg_item_spiderling_bite            216431 Spiderling Bite. Hatches the look-only spiderling (301340) beside
 *                                            the target, bites with it on each tick, and ends with it when the
 *                                            target dies or the wearer dies or leaves combat.
 * Hir'eek's Screech (216420) and Shadra's Spinneret (216429) are pure data.
 *
 * ZGG-FX2 (Thekal, Arlokk, Hakkar):
 *   spell_zg_item_one_roll_per_cast          216450 Shirvallah's Oath (a PROC_TRIGGER_SPELL self buff). A cast
 *                                            reaches the roll once.
 *   spell_zg_item_wound_on_hit               216423 Hethiss's Shed Fang, 216465 Bloodletter's Longbow
 *                                            (PROC_TRIGGER_SPELL on the enemy hit). One roll per cast (a cleave
 *                                            poisons one enemy); only an enemy in combat with no breakable crowd
 *                                            control.
 *   spell_zg_item_bethekks_shroud            216454 Bethekk's Shroud (Equip). In combat the stalk 216455 arms 20 sec
 *                                            after the last ambush; the next landed attack spends it on the ambush
 *                                            216456, or 216480 when ranged attack power is the higher.
 *   spell_zg_item_mark_of_arlokk             216457 Mark of Arlokk (Equip). One roll per cast; a proc marks the
 *                                            enemy hit with 216458 (the wearer's last mark ends first).
 *   spell_zg_item_shadow_panther             216458 Mark of Arlokk (the mark). Brings the look-only panther (301341)
 *                                            beside the target, bites with it on each tick, ends with it.
 *   spell_zg_item_heartspike                 216462 Heartspike of the Blood God (Equip). One roll per damaging cast;
 *                                            a proc casts 216463 on the enemy hit (never a player side unit).
 *   spell_zg_item_corrupted_blood            216463 and 216464 Corrupted Blood. Ends with the wearer's death or
 *                                            combat or the carrier's; the first infection passes 216464 to one
 *                                            nearby engaged enemy a tick, up to its cap; copies never spread.
 *   spell_zg_item_bulwark_of_the_five_loa    216469 Bulwark of the Five Loa (Equip). A block may call one loa aid
 *                                            (216470-216474) at random.
 *   spell_zg_item_loa_aid                    216470-216474 the loa aids. The look-only loa (301342-301346) follows
 *                                            the wearer; Shirvallah pounces the wearer's target (216475).
 *   spell_zg_item_scepter_of_the_soulflayer  216476 Scepter of the Soulflayer (Equip). One roll per cast of a direct
 *                                            heal; a proc siphons the nearest engaged enemy (216477).
 *   spell_zg_item_soul_siphon                216477 Soul Siphon. When it lands, heals the most injured group members
 *                                            around the wearer (216478); a miss heals nobody.
 *
 * ZGG-FX3 (the designer rulings, zul-gurub-gear.QUESTIONS.md):
 *   spell_zg_item_vengeful_dive              216422 Vengeful Dive (G-9 B). Keeps the target and the engaged enemies in
 *                                            a line behind it, at most MaxTargets, and splits the damage among them.
 *   spell_zg_item_tigers_rend                216452 Tiger's Rend (G-12 B). One roll per cast; a proc stacks Gathering
 *                                            Fury 216479 on the wearer, and the third stack Rends the enemy (216453).
 *   spell_zg_item_staff_of_the_blood_pledge  216467 Staff of the Blood Pledge (G-19 B). One roll per cast; a
 *                                            damaging spell's enemy takes 216468, a heal's ally gets 216481.
 * Zin'rokh, Devourer of Worlds is a Chance on hit at 3 ppm (G-18 B): pure data, no script.
 *
 * Every payout logs one DEBUG line, "zg-items <effect> ...", in module.dungeonbosses.
 */

#include "Cell.h"
#include "CellImpl.h"
#include "Creature.h"
#include "DynamicObject.h"
#include "EngagementMechanics.h"
#include "GameTime.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Group.h"
#include "Log.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "TemporarySummon.h"
#include "Unit.h"
#include "ZulGurubHardModeItemsLogic.h"
#include <list>
#include <vector>

using namespace ZulGurubHardModeItems;

namespace
{
    constexpr char const* kLog = "module.dungeonbosses";

    uint64 NowMs()
    {
        return static_cast<uint64>(GameTime::GetGameTimeMS().count());
    }

    CastStamp StampOf(Spell const* spell)
    {
        if (!spell)
            return CastStamp{};
        return CastStamp{ spell, spell->GetSpellInfo()->Id, spell->m_cast_count,
            CastMoment(spell->GetDelayStart(), NowMs()) };
    }

    // True the first time a cast reaches the proc check, false for its later targets (an auto attack, with no spell,
    // is always a first time). Called from DoCheckProc, before the engine's chance roll.
    bool FirstRollOfCast(CastStamp& rolled, Spell const* spell)
    {
        CastStamp const now = StampOf(spell);
        if (SameCast(rolled, now))
            return false;
        rolled = now;
        return true;
    }

    // A player, or any unit a player controls (a pet, a guardian, a charmed player): never a target of an item payout
    // that picks or spreads on its own.
    bool PlayerSide(Unit const* unit)
    {
        return unit->IsPlayer() || unit->IsControlledByPlayer();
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

    // The group members (the wearer alone without a group) within `radius` of `center` and in its sight, players
    // only (never a pet), as the pick's input; MostInjured drops the unhurt and the dead.
    std::vector<Ally> AlliesAround(Player* wearer, WorldObject const* center, float radius)
    {
        std::vector<Ally> allies;
        auto consider = [&](Player* member)
        {
            if (!member || !member->IsInWorld() || !member->IsAlive() || member->GetMap() != center->GetMap()
                || !center->IsWithinDistInMap(member, radius) || !center->IsWithinLOSInMap(member))
                return;
            allies.push_back(Ally{ member->GetGUID().GetRawValue(), member->GetHealth(), member->GetMaxHealth() });
        };
        if (Group* group = wearer->GetGroup())
        {
            for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
                consider(ref->GetSource());
        }
        else
            consider(wearer);
        return allies;
    }
}

// =====================================================================================================================
// Jeklik

// 216421 Wings of Vengeance: landed attacks may send a bat diving at the target.
class spell_zg_item_wings_of_vengeance : public AuraScript
{
    PrepareAuraScript(spell_zg_item_wings_of_vengeance);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_VENGEFUL_DIVE });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        if (!victim || victim == wearer || !wearer->IsAlive())
            return false;
        if (!FirstRollOfCast(_rolled, eventInfo.GetProcSpell()))
            return false;
        // Strict: a hit that applies a breakable crowd control of its own (Gouge) gets no dive to break it.
        return PayoutReaches(StateOf(wearer, victim), true);
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        if (!victim)
            return;

        wearer->CastSpell(victim, SPELL_VENGEFUL_DIVE, true, nullptr, aurEff);
        LOG_DEBUG(kLog, "zg-items wings {} dove at {}", wearer->GetGUID().ToString(), victim->GetGUID().ToString());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_zg_item_wings_of_vengeance::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_zg_item_wings_of_vengeance::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }

    CastStamp _rolled;
};

// 216422 Vengeful Dive (G-9 B): the area search around the target (targets 53 / 16, the line's length as radius)
// keeps the target and the enemies in a line behind it from the wearer that are fighting the wearer or the group, at
// most MaxTargets in all; the damage is split evenly among them, so a pack never multiplies the payout.
class spell_zg_item_vengeful_dive : public SpellScript
{
    PrepareSpellScript(spell_zg_item_vengeful_dive);

    void SelectLine(std::list<WorldObject*>& targets)
    {
        Player* wearer = GetCaster() ? GetCaster()->ToPlayer() : nullptr;
        Unit* primary = GetExplTargetUnit();
        if (!wearer || !primary)
        {
            targets.clear();
            _hits = 0;
            return;
        }

        float const length = GetSpellInfo()->Effects[EFFECT_0].CalcRadius(wearer);
        LineSpot const from{ wearer->GetPositionX(), wearer->GetPositionY() };
        LineSpot const at{ primary->GetPositionX(), primary->GetPositionY() };
        std::vector<DiveCandidate> others;
        for (WorldObject* object : targets)
        {
            Unit* enemy = object->ToUnit();
            if (!enemy || enemy == primary || enemy == wearer)
                continue;
            EnemyCandidate candidate;
            candidate.distance = primary->GetDistance(enemy);   // edge to edge; BehindInLine does the line itself
            candidate.alive = enemy->IsAlive();
            candidate.attackable = wearer->IsValidAttackTarget(enemy);
            candidate.engaged = Engagement::IsEngagedWithOwnerOrGroup(enemy, wearer);
            candidate.inSight = primary->IsWithinLOSInMap(enemy);
            candidate.playerSide = PlayerSide(enemy);
            candidate.breakableCrowdControl = enemy->HasBreakableByDamageCrowdControlAura(wearer);
            DiveCandidate other;
            other.id = enemy->GetGUID().GetRawValue();
            other.eligible = EnemyEligible(candidate, length);
            other.behind = BehindInLine(from, at, LineSpot{ enemy->GetPositionX(), enemy->GetPositionY() },
                enemy->GetCombatReach(), length);
            others.push_back(other);
        }

        std::vector<std::uint64_t> const hits = DiveTargets(primary->GetGUID().GetRawValue(), others,
            std::int32_t(GetSpellInfo()->MaxAffectedTargets));
        std::list<WorldObject*> kept{ primary };
        for (std::size_t i = 1; i < hits.size(); ++i)
            for (WorldObject* object : targets)
                if (object->GetGUID().GetRawValue() == hits[i])
                    kept.push_back(object);
        targets.swap(kept);
        _hits = targets.size();
    }

    void SplitDamage()
    {
        SetHitDamage(DiveShare(GetHitDamage(), _hits));
    }

    void Register() override
    {
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_zg_item_vengeful_dive::SelectLine, EFFECT_0,
            TARGET_UNIT_DEST_AREA_ENEMY);
        OnHit += SpellHitFn(spell_zg_item_vengeful_dive::SplitDamage);
    }

    std::size_t _hits = 0;
};

// =====================================================================================================================
// Venoxis

// 216425 Censer of Serenity: a direct heal may cleanse a poison and bless the ground under the healed ally.
class spell_zg_item_censer_of_serenity : public AuraScript
{
    PrepareAuraScript(spell_zg_item_censer_of_serenity);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_SERENE_CLEANSE, SPELL_BLESSED_GROUND, SPELL_BLESSED_GROUND_PULSE,
            SPELL_BLESSED_GROUND_HEAL });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        HealInfo const* heal = eventInfo.GetHealInfo();
        SpellInfo const* healSpell = heal ? heal->GetSpellInfo() : nullptr;
        if (!healSpell || !GetTarget()->IsPlayer() || !GetTarget()->IsAlive())
            return false;

        Spell const* spell = eventInfo.GetProcSpell();
        HealEvent event;
        event.spellId = healSpell->Id;
        event.amount = heal->GetEffectiveHeal();
        event.hasTarget = eventInfo.GetActionTarget() != nullptr;
        event.fromItem = spell && spell->m_CastItem;
        event.ignoresCasterModifiers = healSpell->HasAttribute(SPELL_ATTR3_IGNORE_CASTER_MODIFIERS);
        if (!CenserRolls(event))
            return false;
        return FirstRollOfCast(_rolled, spell);
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        Unit* healed = eventInfo.GetActionTarget();
        if (!healed || !healed->IsInWorld())
            return;

        wearer->CastSpell(healed, SPELL_SERENE_CLEANSE, true, nullptr, aurEff);
        // One circle per wearer: the new one replaces the last (the internal cooldown already outlasts it).
        wearer->RemoveDynObject(SPELL_BLESSED_GROUND);
        wearer->RemoveAurasDueToSpell(SPELL_BLESSED_GROUND);
        wearer->RemoveAurasDueToSpell(SPELL_BLESSED_GROUND_PULSE);
        wearer->CastSpell(healed->GetPositionX(), healed->GetPositionY(), healed->GetPositionZ(), SPELL_BLESSED_GROUND,
            true, nullptr, aurEff);
        // The pulse is its own spell: the circle's area aura reaching the wearer would replace a 216427 unit aura.
        wearer->CastSpell(wearer, SPELL_BLESSED_GROUND_PULSE, true, nullptr, aurEff);
        LOG_DEBUG(kLog, "zg-items censer {} blessed the ground at {}", wearer->GetGUID().ToString(),
            healed->GetGUID().ToString());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_zg_item_censer_of_serenity::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_zg_item_censer_of_serenity::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }

    CastStamp _rolled;
};

// 216432 Blessed Ground (the pulse): each pulse of the wearer's aura heals the most injured group members in the
// wearer's 216427 circle.
class spell_zg_item_blessed_ground : public AuraScript
{
    PrepareAuraScript(spell_zg_item_blessed_ground);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_BLESSED_GROUND_HEAL });
    }

    void HandlePulse(AuraEffect const* aurEff)
    {
        Player* wearer = GetTarget()->ToPlayer();
        if (!wearer || !wearer->IsAlive())
            return;
        DynamicObject* zone = wearer->GetDynObject(SPELL_BLESSED_GROUND);
        if (!zone)
            return;

        std::vector<Ally> const picks = MostInjured(AlliesAround(wearer, zone, zone->GetRadius()),
            aurEff->GetAmount());
        for (Ally const& pick : picks)
            if (Player* ally = ObjectAccessor::GetPlayer(*wearer, ObjectGuid(pick.id)))
                wearer->CastSpell(ally, SPELL_BLESSED_GROUND_HEAL, true, nullptr, aurEff);
        LOG_DEBUG(kLog, "zg-items blessed ground {} healed {}", wearer->GetGUID().ToString(), picks.size());
    }

    void Register() override
    {
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_zg_item_blessed_ground::HandlePulse, EFFECT_0,
            SPELL_AURA_PERIODIC_DUMMY);
    }
};

// =====================================================================================================================
// Mar'li

// 216430 Broodmother's Silk Leggings: a damaging spell may hatch a spiderling that bites the target.
class spell_zg_item_broodmothers_silk_leggings : public AuraScript
{
    PrepareAuraScript(spell_zg_item_broodmothers_silk_leggings);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_SPIDERLING_BITE });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        if (!victim || victim == wearer || !wearer->IsAlive() || !wearer->IsInCombat())
            return false;
        if (!FirstRollOfCast(_rolled, eventInfo.GetProcSpell()))
            return false;
        return PayoutReaches(StateOf(wearer, victim), true);
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        if (!victim)
            return;

        // One spiderling per wearer: the last bite (and its spiderling) ends first, on whichever enemy it was.
        if (Unit* last = ObjectAccessor::GetUnit(*wearer, _lastVictim))
            last->RemoveAura(SPELL_SPIDERLING_BITE, wearer->GetGUID());
        wearer->CastSpell(victim, SPELL_SPIDERLING_BITE, true, nullptr, aurEff);
        _lastVictim = victim->GetGUID();
        LOG_DEBUG(kLog, "zg-items silk {} hatched a spiderling on {}", wearer->GetGUID().ToString(),
            victim->GetGUID().ToString());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_zg_item_broodmothers_silk_leggings::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_zg_item_broodmothers_silk_leggings::HandleProc, EFFECT_0,
            SPELL_AURA_DUMMY);
    }

    CastStamp _rolled;
    ObjectGuid _lastVictim;
};

// 216431 Spiderling Bite: the wearer's own spiderling bites on every tick and leaves when the bite ends. The damage
// itself is the aura's periodic tick (potency), untouched here.
class spell_zg_item_spiderling_bite : public AuraScript
{
    PrepareAuraScript(spell_zg_item_spiderling_bite);

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Unit* wearer = GetCaster();
        Unit* target = GetTarget();
        if (!wearer || !target->IsInWorld())
            return;

        Position const beside = target->GetFirstCollisionPosition(SpiderlingDistance(target->GetCombatReach()),
            target->GetRelativeAngle(wearer));
        TempSummon* spiderling = wearer->SummonCreature(NPC_BROODMOTHERS_SPIDERLING, beside, TEMPSUMMON_TIMED_DESPAWN,
            kSpiderlingStayMs);
        if (!spiderling)
            return;
        spiderling->SetReactState(REACT_PASSIVE);
        spiderling->AttackStop();
        spiderling->SetFacingToObject(target);
        spiderling->GetMotionMaster()->MoveChase(target);
        _spiderling = spiderling->GetGUID();
    }

    void HandleTick(AuraEffect const* /*aurEff*/)
    {
        Unit* wearer = GetCaster();
        Unit* target = GetTarget();
        if (!SpiderlingStays(wearer && wearer->IsAlive(), wearer && wearer->IsInCombat(), target->IsAlive()))
        {
            PreventDefaultAction();
            SetDuration(0);
            return;
        }

        if (Creature* spiderling = ObjectAccessor::GetCreature(*target, _spiderling))
        {
            spiderling->SetFacingToObject(target);
            spiderling->HandleEmoteCommand(EMOTE_ONESHOT_ATTACK1H);
        }
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        if (Creature* spiderling = ObjectAccessor::GetCreature(*GetTarget(), _spiderling))
            spiderling->DespawnOrUnsummon();
        _spiderling.Clear();
        LOG_DEBUG(kLog, "zg-items spiderling on {} ended", GetTarget()->GetGUID().ToString());
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_zg_item_spiderling_bite::HandleApply, EFFECT_0,
            SPELL_AURA_PERIODIC_DAMAGE, AURA_EFFECT_HANDLE_REAL);
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_zg_item_spiderling_bite::HandleTick, EFFECT_0,
            SPELL_AURA_PERIODIC_DAMAGE);
        AfterEffectRemove += AuraEffectRemoveFn(spell_zg_item_spiderling_bite::HandleRemove, EFFECT_0,
            SPELL_AURA_PERIODIC_DAMAGE, AURA_EFFECT_HANDLE_REAL);
    }

    ObjectGuid _spiderling;
};

// =====================================================================================================================
// ZGG-FX2: Thekal, Arlokk and Hakkar

namespace
{
    // The nearest enemy within `radius` of `from` that NearestEligible accepts (alive, attackable, fighting the
    // wearer or the group, in sight of `from`, no breakable crowd control, never a player side unit; with `spread`,
    // not already carrying the wearer's Corrupted Blood). `from` itself is never picked. One search of the radius.
    Unit* PickNearestEnemy(Player* wearer, WorldObject* from, float radius, bool spread)
    {
        std::list<Unit*> nearby;
        Acore::AnyUnfriendlyUnitInObjectRangeCheck check(from, wearer, radius);
        Acore::UnitListSearcher<Acore::AnyUnfriendlyUnitInObjectRangeCheck> searcher(from, nearby, check);
        Cell::VisitObjects(from, searcher, radius);

        std::vector<Unit*> units;
        std::vector<EnemyCandidate> candidates;
        for (Unit* enemy : nearby)
        {
            if (enemy == from || enemy == wearer)
                continue;
            EnemyCandidate candidate;
            candidate.id = enemy->GetGUID().GetRawValue();
            candidate.distance = from->GetDistance(enemy);
            candidate.alive = enemy->IsAlive();
            candidate.attackable = wearer->IsValidAttackTarget(enemy);
            candidate.engaged = Engagement::IsEngagedWithOwnerOrGroup(enemy, wearer);
            candidate.inSight = from->IsWithinLOSInMap(enemy);
            candidate.playerSide = PlayerSide(enemy);
            candidate.breakableCrowdControl = enemy->HasBreakableByDamageCrowdControlAura(wearer);
            candidate.carriesBlood = spread && (enemy->HasAura(SPELL_CORRUPTED_BLOOD, wearer->GetGUID())
                || enemy->HasAura(SPELL_CORRUPTED_BLOOD_SPREAD, wearer->GetGUID()));
            units.push_back(enemy);
            candidates.push_back(candidate);
        }
        int const pick = NearestEligible(candidates, radius);
        return pick < 0 ? nullptr : units[std::size_t(pick)];
    }
}

// 216450 Shirvallah's Oath: a PROC_TRIGGER_SPELL self buff. A cast reaches the spell_proc roll once (an area spell or
// a chain heal that crits several targets adds one stack).
class spell_zg_item_one_roll_per_cast : public AuraScript
{
    PrepareAuraScript(spell_zg_item_one_roll_per_cast);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        if (!GetTarget()->IsAlive() || !eventInfo.GetActionTarget())
            return false;
        return FirstRollOfCast(_rolled, eventInfo.GetProcSpell());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_zg_item_one_roll_per_cast::CheckProc);
    }

    CastStamp _rolled;
};

// 216423 Hethiss's Shed Fang and 216465 Bloodletter's Longbow: PROC_TRIGGER_SPELL payouts on the enemy hit. One roll
// per cast (a cleave or a Multi-Shot rolls for its first target only, ZGG-R m3), and only on an enemy alive,
// attackable, in combat and not under a crowd control damage breaks (a poison or a bleed ticks later).
class spell_zg_item_wound_on_hit : public AuraScript
{
    PrepareAuraScript(spell_zg_item_wound_on_hit);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        if (!victim || victim == wearer || !wearer->IsAlive())
            return false;
        if (!FirstRollOfCast(_rolled, eventInfo.GetProcSpell()))
            return false;
        return PayoutReaches(StateOf(wearer, victim), true);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_zg_item_wound_on_hit::CheckProc);
    }

    CastStamp _rolled;
};

// 216452 Tiger's Rend (G-12 B): a landed melee hit may add a Gathering Fury stack (216479) on the wearer; the proc that
// brings it to its cap spends the stacks on Savage Rend (216453) on the enemy hit. One roll per cast, and only on an
// enemy alive, attackable, in combat and not under a crowd control damage breaks.
class spell_zg_item_tigers_rend : public AuraScript
{
    PrepareAuraScript(spell_zg_item_tigers_rend);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_GATHERING_FURY, SPELL_SAVAGE_REND });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        if (!victim || victim == wearer || !wearer->IsAlive())
            return false;
        if (!FirstRollOfCast(_rolled, eventInfo.GetProcSpell()))
            return false;
        return PayoutReaches(StateOf(wearer, victim), true);
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        if (!victim)
            return;

        wearer->CastSpell(wearer, SPELL_GATHERING_FURY, true, nullptr, aurEff);
        Aura const* fury = wearer->GetAura(SPELL_GATHERING_FURY);
        if (!fury || !RendReleases(fury->GetStackAmount(), fury->GetSpellInfo()->StackAmount))
            return;

        wearer->RemoveAurasDueToSpell(SPELL_GATHERING_FURY);
        wearer->CastSpell(victim, SPELL_SAVAGE_REND, true, nullptr, aurEff);
        LOG_DEBUG(kLog, "zg-items rend {} rent {}", wearer->GetGUID().ToString(), victim->GetGUID().ToString());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_zg_item_tigers_rend::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_zg_item_tigers_rend::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }

    CastStamp _rolled;
};

// 216454 Bethekk's Shroud (G-13 B and C): in combat, the stalk (216455) arms once the re-arm seconds (effect 2's
// amount) have passed since the last ambush, whatever the wearer does; out of combat it goes. The next landed attack
// on an enemy in combat spends it on the ambush, on melee (216456) or ranged (216480) attack power, whichever is
// higher, and restarts the clock.
class spell_zg_item_bethekks_shroud : public AuraScript
{
    PrepareAuraScript(spell_zg_item_bethekks_shroud);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_BETHEKKS_STALK, SPELL_BETHEKKS_AMBUSH, SPELL_BETHEKKS_AMBUSH_RANGED });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        return wearer->IsAlive() && eventInfo.GetActionTarget() && wearer->HasAura(SPELL_BETHEKKS_STALK);
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        // Strict: a Blind or a Gouge that just landed keeps the stalk instead of breaking on the ambush.
        if (!victim || victim == wearer || !LandedHit(eventInfo.GetHitMask())
            || !PayoutReaches(StateOf(wearer, victim), true))
            return;

        uint32 const ambush = AmbushFor(wearer->GetTotalAttackPowerValue(BASE_ATTACK),
            wearer->GetTotalAttackPowerValue(RANGED_ATTACK));
        wearer->RemoveAurasDueToSpell(SPELL_BETHEKKS_STALK);
        wearer->CastSpell(victim, ambush, true, nullptr, aurEff);
        _lastAmbushMs = NowMs();
        LOG_DEBUG(kLog, "zg-items shroud {} ambushed {} ({})", wearer->GetGUID().ToString(),
            victim->GetGUID().ToString(), ambush);
    }

    void HandleClock(AuraEffect const* aurEff)
    {
        Unit* wearer = GetTarget();
        bool const inCombat = wearer->IsAlive() && wearer->IsInCombat();
        if (!inCombat)
        {
            wearer->RemoveAurasDueToSpell(SPELL_BETHEKKS_STALK);
            return;
        }
        if (!wearer->HasAura(SPELL_BETHEKKS_STALK) && StalkArms(inCombat, NowMs(), _lastAmbushMs, aurEff->GetAmount()))
            wearer->CastSpell(wearer, SPELL_BETHEKKS_STALK, true, nullptr, aurEff);
    }

    // Taking the Shroud off takes the stalk with it.
    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GetTarget()->RemoveAurasDueToSpell(SPELL_BETHEKKS_STALK);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_zg_item_bethekks_shroud::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_zg_item_bethekks_shroud::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_zg_item_bethekks_shroud::HandleClock, EFFECT_1,
            SPELL_AURA_PERIODIC_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_zg_item_bethekks_shroud::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }

    uint64 _lastAmbushMs = 0;
};

// 216457 Mark of Arlokk: an attack or damaging spell may mark the enemy hit; the wearer's last mark ends first.
class spell_zg_item_mark_of_arlokk : public AuraScript
{
    PrepareAuraScript(spell_zg_item_mark_of_arlokk);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_MARK_OF_ARLOKK_MARK });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        if (!victim || victim == wearer || !wearer->IsAlive() || !wearer->IsInCombat())
            return false;
        if (!FirstRollOfCast(_rolled, eventInfo.GetProcSpell()))
            return false;
        return PayoutReaches(StateOf(wearer, victim), true);
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        if (!victim)
            return;

        // One panther per wearer: the last mark (and its panther) ends first, on whichever enemy it was.
        if (Unit* last = ObjectAccessor::GetUnit(*wearer, _lastVictim))
            last->RemoveAura(SPELL_MARK_OF_ARLOKK_MARK, wearer->GetGUID());
        wearer->CastSpell(victim, SPELL_MARK_OF_ARLOKK_MARK, true, nullptr, aurEff);
        _lastVictim = victim->GetGUID();
        LOG_DEBUG(kLog, "zg-items mark {} marked {}", wearer->GetGUID().ToString(), victim->GetGUID().ToString());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_zg_item_mark_of_arlokk::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_zg_item_mark_of_arlokk::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }

    CastStamp _rolled;
    ObjectGuid _lastVictim;
};

// 216458 Mark of Arlokk (the mark): the wearer's shadow panther bites on every tick and leaves when the mark ends. The
// damage itself is the aura's periodic tick (potency), untouched here.
class spell_zg_item_shadow_panther : public AuraScript
{
    PrepareAuraScript(spell_zg_item_shadow_panther);

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Unit* wearer = GetCaster();
        Unit* target = GetTarget();
        if (!wearer || !target->IsInWorld())
            return;

        Position const beside = target->GetFirstCollisionPosition(SpiderlingDistance(target->GetCombatReach()),
            target->GetRelativeAngle(wearer));
        TempSummon* panther = wearer->SummonCreature(NPC_SHADOW_PANTHER, beside, TEMPSUMMON_TIMED_DESPAWN,
            kPantherStayMs);
        if (!panther)
            return;
        panther->SetReactState(REACT_PASSIVE);
        panther->AttackStop();
        panther->SetFacingToObject(target);
        panther->GetMotionMaster()->MoveChase(target);
        _panther = panther->GetGUID();
    }

    void HandleTick(AuraEffect const* /*aurEff*/)
    {
        Unit* wearer = GetCaster();
        Unit* target = GetTarget();
        if (!PantherStays(wearer && wearer->IsAlive(), wearer && wearer->IsInCombat(), target->IsAlive()))
        {
            PreventDefaultAction();
            SetDuration(0);
            return;
        }

        if (Creature* panther = ObjectAccessor::GetCreature(*target, _panther))
        {
            panther->SetFacingToObject(target);
            panther->HandleEmoteCommand(EMOTE_ONESHOT_ATTACK1H);
        }
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        if (Creature* panther = ObjectAccessor::GetCreature(*GetTarget(), _panther))
            panther->DespawnOrUnsummon();
        _panther.Clear();
        LOG_DEBUG(kLog, "zg-items mark on {} ended", GetTarget()->GetGUID().ToString());
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_zg_item_shadow_panther::HandleApply, EFFECT_0,
            SPELL_AURA_PERIODIC_DAMAGE, AURA_EFFECT_HANDLE_REAL);
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_zg_item_shadow_panther::HandleTick, EFFECT_0,
            SPELL_AURA_PERIODIC_DAMAGE);
        AfterEffectRemove += AuraEffectRemoveFn(spell_zg_item_shadow_panther::HandleRemove, EFFECT_0,
            SPELL_AURA_PERIODIC_DAMAGE, AURA_EFFECT_HANDLE_REAL);
    }

    ObjectGuid _panther;
};

// 216462 Heartspike of the Blood God: a damaging spell may give the enemy hit Corrupted Blood (216463). Never a
// player or a unit a player controls, never an enemy out of combat or under a crowd control damage breaks.
class spell_zg_item_heartspike : public AuraScript
{
    PrepareAuraScript(spell_zg_item_heartspike);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_CORRUPTED_BLOOD, SPELL_CORRUPTED_BLOOD_SPREAD });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        if (!victim || victim == wearer || !wearer->IsPlayer() || !wearer->IsAlive() || !wearer->IsInCombat())
            return false;
        if (!FirstRollOfCast(_rolled, eventInfo.GetProcSpell()))
            return false;
        return BloodTakes(StateOf(wearer, victim), PlayerSide(victim));
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        if (!victim)
            return;

        wearer->CastSpell(victim, SPELL_CORRUPTED_BLOOD, true, nullptr, aurEff);
        LOG_DEBUG(kLog, "zg-items heartspike {} infected {}", wearer->GetGUID().ToString(),
            victim->GetGUID().ToString());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_zg_item_heartspike::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_zg_item_heartspike::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }

    CastStamp _rolled;
};

// 216463 and 216464 Corrupted Blood. Each tick ends the blood unless the wearer and the carrier are both alive and in
// combat. The first infection (216463) also passes a spread copy (216464) to the nearest eligible enemy within its
// effect 2 radius of the carrier, one a tick, up to its effect 2 amount; a copy never spreads (linear).
class spell_zg_item_corrupted_blood : public AuraScript
{
    PrepareAuraScript(spell_zg_item_corrupted_blood);

    void HandleTick(AuraEffect const* aurEff)
    {
        Unit* caster = GetCaster();
        Player* wearer = caster ? caster->ToPlayer() : nullptr;
        Unit* carrier = GetTarget();
        if (!BloodStays(wearer && wearer->IsAlive(), wearer && wearer->IsInCombat(), carrier->IsAlive(),
            carrier->IsInCombat(), PlayerSide(carrier)))
        {
            PreventDefaultAction();
            SetDuration(0);
            return;
        }

        AuraEffect const* cap = GetEffect(EFFECT_1);
        if (!cap || !BloodJumps(GetId(), _jumps, cap->GetAmount()))
            return;
        float const radius = GetSpellInfo()->Effects[EFFECT_1].CalcRadius(wearer);
        if (Unit* next = PickNearestEnemy(wearer, carrier, radius, true))
        {
            wearer->CastSpell(next, SPELL_CORRUPTED_BLOOD_SPREAD, true, nullptr, aurEff);
            ++_jumps;
            LOG_DEBUG(kLog, "zg-items corrupted blood {} jumped to {} ({})", carrier->GetGUID().ToString(),
                next->GetGUID().ToString(), _jumps);
        }
    }

    void Register() override
    {
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_zg_item_corrupted_blood::HandleTick, EFFECT_0,
            SPELL_AURA_PERIODIC_DAMAGE);
    }

    int32 _jumps = 0;
};

// 216467 Staff of the Blood Pledge (G-19 B): a landed spell may call Hakkar's Favor, a payout that follows the cast.
// A heal that restored health sends the heal 216481 to the healed ally; a damaging spell sends the Shadow burst 216468
// at the enemy hit (in combat, no breakable crowd control, never a player side unit). One roll per cast.
class spell_zg_item_staff_of_the_blood_pledge : public AuraScript
{
    PrepareAuraScript(spell_zg_item_staff_of_the_blood_pledge);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_HAKKARS_FAVOR, SPELL_HAKKARS_FAVOR_HEAL });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        Unit* target = eventInfo.GetActionTarget();
        if (!target || !wearer->IsPlayer() || !wearer->IsAlive())
            return false;

        Spell const* spell = eventInfo.GetProcSpell();
        if (HealInfo const* heal = eventInfo.GetHealInfo())
        {
            SpellInfo const* healSpell = heal->GetSpellInfo();
            HealEvent event;
            event.spellId = healSpell ? healSpell->Id : 0;
            event.amount = heal->GetEffectiveHeal();
            event.hasTarget = true;
            event.fromItem = spell && spell->m_CastItem;
            event.ignoresCasterModifiers = healSpell && healSpell->HasAttribute(SPELL_ATTR3_IGNORE_CASTER_MODIFIERS);
            if (!PledgeHealRolls(event) || !target->IsAlive())
                return false;
            return FirstRollOfCast(_rolled, spell);
        }

        if (target == wearer || !FirstRollOfCast(_rolled, spell))
            return false;
        return PledgeStrikes(StateOf(wearer, target), PlayerSide(target));
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        Unit* target = eventInfo.GetActionTarget();
        if (!target)
            return;

        uint32 const favor = eventInfo.GetHealInfo() ? SPELL_HAKKARS_FAVOR_HEAL : SPELL_HAKKARS_FAVOR;
        wearer->CastSpell(target, favor, true, nullptr, aurEff);
        LOG_DEBUG(kLog, "zg-items pledge {} favor {} on {}", wearer->GetGUID().ToString(), favor,
            target->GetGUID().ToString());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_zg_item_staff_of_the_blood_pledge::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_zg_item_staff_of_the_blood_pledge::HandleProc, EFFECT_0,
            SPELL_AURA_DUMMY);
    }

    CastStamp _rolled;
};

// 216469 Bulwark of the Five Loa: a blocked hit may call one of the five loa (216470-216474) at random.
class spell_zg_item_bulwark_of_the_five_loa : public AuraScript
{
    PrepareAuraScript(spell_zg_item_bulwark_of_the_five_loa);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_SHIRVALLAHS_AID, SPELL_BETHEKKS_AID, SPELL_HETHISS_AID, SPELL_HIREEKS_AID,
            SPELL_SHADRAS_AID });
    }

    bool CheckProc(ProcEventInfo& /*eventInfo*/)
    {
        Unit* wearer = GetTarget();
        return wearer->IsPlayer() && wearer->IsAlive() && wearer->IsInCombat();
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        uint32 const aid = LoaAidForRoll(urand(0, kLoaCount - 1));
        wearer->CastSpell(wearer, aid, true, nullptr, aurEff);
        LOG_DEBUG(kLog, "zg-items bulwark {} called {}", wearer->GetGUID().ToString(), aid);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_zg_item_bulwark_of_the_five_loa::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_zg_item_bulwark_of_the_five_loa::HandleProc, EFFECT_0,
            SPELL_AURA_DUMMY);
    }
};

// 216470-216474 the five loa aids: the look-only loa follows the wearer for the aid and leaves when it ends or the
// wearer dies or leaves combat. Shirvallah's pulse also pounces the wearer's target (216475).
class spell_zg_item_loa_aid : public AuraScript
{
    PrepareAuraScript(spell_zg_item_loa_aid);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_TIGERS_POUNCE });
    }

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Unit* wearer = GetTarget();
        uint32 const entry = LoaCreatureFor(GetId());
        if (!entry || !wearer->IsInWorld())
            return;

        Position const behind = wearer->GetFirstCollisionPosition(kLoaFollowDistance, float(M_PI));
        TempSummon* loa = wearer->SummonCreature(entry, behind, TEMPSUMMON_TIMED_DESPAWN, kLoaStayMs);
        if (!loa)
            return;
        loa->SetReactState(REACT_PASSIVE);
        loa->AttackStop();
        loa->GetMotionMaster()->MoveFollow(wearer, kLoaFollowDistance, float(M_PI));
        _loa = loa->GetGUID();
    }

    void HandlePulse(AuraEffect const* aurEff)
    {
        Unit* wearer = GetTarget();
        if (!LoaStays(wearer->IsAlive(), wearer->IsInCombat()))
        {
            SetDuration(0);
            return;
        }
        if (GetId() != SPELL_SHIRVALLAHS_AID)
            return;

        Unit* victim = wearer->GetVictim();
        if (!victim || PlayerSide(victim) || !PayoutReaches(StateOf(wearer, victim), true))
            return;
        wearer->CastSpell(victim, SPELL_TIGERS_POUNCE, true, nullptr, aurEff);
        if (Creature* loa = ObjectAccessor::GetCreature(*wearer, _loa))
        {
            loa->SetFacingToObject(victim);
            loa->HandleEmoteCommand(EMOTE_ONESHOT_ATTACK1H);
        }
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        if (Creature* loa = ObjectAccessor::GetCreature(*GetTarget(), _loa))
            loa->DespawnOrUnsummon();
        _loa.Clear();
        LOG_DEBUG(kLog, "zg-items loa {} left {}", GetId(), GetTarget()->GetGUID().ToString());
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_zg_item_loa_aid::HandleApply, EFFECT_1,
            SPELL_AURA_PERIODIC_DUMMY, AURA_EFFECT_HANDLE_REAL);
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_zg_item_loa_aid::HandlePulse, EFFECT_1,
            SPELL_AURA_PERIODIC_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_zg_item_loa_aid::HandleRemove, EFFECT_1,
            SPELL_AURA_PERIODIC_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }

    ObjectGuid _loa;
};

// 216476 Scepter of the Soulflayer: a direct heal may siphon the nearest enemy fighting the wearer or the group and
// heal the most injured group members around the wearer.
class spell_zg_item_scepter_of_the_soulflayer : public AuraScript
{
    PrepareAuraScript(spell_zg_item_scepter_of_the_soulflayer);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_SOUL_SIPHON, SPELL_SOUL_SIPHON_HEAL });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        HealInfo const* heal = eventInfo.GetHealInfo();
        SpellInfo const* healSpell = heal ? heal->GetSpellInfo() : nullptr;
        Unit* wearer = GetTarget();
        if (!healSpell || !wearer->IsPlayer() || !wearer->IsAlive() || !wearer->IsInCombat())
            return false;

        Spell const* spell = eventInfo.GetProcSpell();
        HealEvent event;
        event.spellId = healSpell->Id;
        event.amount = heal->GetEffectiveHeal();
        event.hasTarget = eventInfo.GetActionTarget() != nullptr;
        event.fromItem = spell && spell->m_CastItem;
        event.ignoresCasterModifiers = healSpell->HasAttribute(SPELL_ATTR3_IGNORE_CASTER_MODIFIERS);
        if (!SoulflayerRolls(event))
            return false;
        return FirstRollOfCast(_rolled, spell);
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        Player* wearer = GetTarget()->ToPlayer();
        if (!wearer)
            return;

        float const radius = GetSpellInfo()->Effects[EFFECT_0].CalcRadius(wearer);
        Unit* enemy = PickNearestEnemy(wearer, wearer, radius, false);
        if (!enemy)
        {
            LOG_DEBUG(kLog, "zg-items soulflayer {} found no enemy", wearer->GetGUID().ToString());
            return;
        }

        // The heal waits for the siphon to land (spell_zg_item_soul_siphon): a resisted or immune siphon heals
        // nobody.
        wearer->CastSpell(enemy, SPELL_SOUL_SIPHON, true, nullptr, aurEff);
        LOG_DEBUG(kLog, "zg-items soulflayer {} siphoned {}", wearer->GetGUID().ToString(),
            enemy->GetGUID().ToString());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_zg_item_scepter_of_the_soulflayer::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_zg_item_scepter_of_the_soulflayer::HandleProc, EFFECT_0,
            SPELL_AURA_DUMMY);
    }

    CastStamp _rolled;
};

// 216477 Soul Siphon: when the siphon lands, heal the most injured group members around the wearer with 216478 (the
// count and the reach are the wearer's Scepter aura's effect 1 amount and radius).
class spell_zg_item_soul_siphon : public SpellScript
{
    PrepareSpellScript(spell_zg_item_soul_siphon);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_SCEPTER_OF_THE_SOULFLAYER, SPELL_SOUL_SIPHON_HEAL });
    }

    void HandleHit(SpellEffIndex /*effIndex*/)
    {
        Player* wearer = GetCaster() ? GetCaster()->ToPlayer() : nullptr;
        if (!wearer || !wearer->IsAlive() || GetHitUnit() == wearer)
            return;
        AuraEffect const* scepter = wearer->GetAuraEffect(SPELL_SCEPTER_OF_THE_SOULFLAYER, EFFECT_0);
        if (!scepter)
            return;

        float const radius = scepter->GetSpellInfo()->Effects[EFFECT_0].CalcRadius(wearer);
        std::vector<Ally> const picks = MostInjured(AlliesAround(wearer, wearer, radius), scepter->GetAmount());
        for (Ally const& pick : picks)
            if (Player* ally = ObjectAccessor::GetPlayer(*wearer, ObjectGuid(pick.id)))
                wearer->CastSpell(ally, SPELL_SOUL_SIPHON_HEAL, true, nullptr, scepter);
        LOG_DEBUG(kLog, "zg-items soulflayer {} healed {}", wearer->GetGUID().ToString(), picks.size());
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_zg_item_soul_siphon::HandleHit, EFFECT_0, SPELL_EFFECT_SCHOOL_DAMAGE);
    }
};

void AddSC_zg_hard_mode_items()
{
    RegisterSpellScript(spell_zg_item_wings_of_vengeance);
    RegisterSpellScript(spell_zg_item_vengeful_dive);
    RegisterSpellScript(spell_zg_item_censer_of_serenity);
    RegisterSpellScript(spell_zg_item_blessed_ground);
    RegisterSpellScript(spell_zg_item_broodmothers_silk_leggings);
    RegisterSpellScript(spell_zg_item_spiderling_bite);
    RegisterSpellScript(spell_zg_item_one_roll_per_cast);
    RegisterSpellScript(spell_zg_item_wound_on_hit);
    RegisterSpellScript(spell_zg_item_tigers_rend);
    RegisterSpellScript(spell_zg_item_bethekks_shroud);
    RegisterSpellScript(spell_zg_item_mark_of_arlokk);
    RegisterSpellScript(spell_zg_item_shadow_panther);
    RegisterSpellScript(spell_zg_item_heartspike);
    RegisterSpellScript(spell_zg_item_staff_of_the_blood_pledge);
    RegisterSpellScript(spell_zg_item_corrupted_blood);
    RegisterSpellScript(spell_zg_item_bulwark_of_the_five_loa);
    RegisterSpellScript(spell_zg_item_loa_aid);
    RegisterSpellScript(spell_zg_item_scepter_of_the_soulflayer);
    RegisterSpellScript(spell_zg_item_soul_siphon);
}
