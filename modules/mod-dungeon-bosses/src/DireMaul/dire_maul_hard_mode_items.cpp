/*
 * mod-dungeon-bosses, Dire Maul: the hard mode item effects (the Dire Maul gear stage, HANDOFF section 4.3; designer
 * text: docs/dungeons/dire-maul-rework.md ## Loot, "Hard mode lists", hub ruling 117). The spells are
 * apps/dbc-tools/source/items/dire_maul_hard_mode_effects.py; every damage and heal number is potency, so nothing here
 * sizes a hit (the spread deals damage the wearer already took). The scaled effects (scale="budget") carry their own
 * copies on every tier above 71, bound to the same scripts, so a script never casts a family spell by its base id:
 * ItemSpellCopies::Resolve (the generated ItemSpellCopies.h) gives the copy in the tier of the spell or aura it runs
 * for, and the base id on the 71 tier. Link of the Binding Chain and the Cuffs have no copies.
 *
 * DMG-HM1 (Alzzin the Wildshaper, Immol'thar):
 *   spell_dmaul_item_fel_ripe_seed            217090 Fel-ripe Seed (Use). Plants the look-only seed (301356); after
 *                                             the growing time each tick heals the most injured group members and
 *                                             pets around it (217091), at most MaxTargets.
 *   spell_dmaul_item_wildshapers_hide         217092 Wildshaper's Hide (Equip). One roll per cast; a proc casts the
 *                                             tier's 217093 on the wearer.
 *   spell_dmaul_item_wildshapers_shape        217093 Wildshaper's Shape. Shows Alzzin's wolf unless the wearer is
 *                                             shapeshifted, transformed or mounted; undoes it while it still shows.
 *   spell_dmaul_item_felvine_scythe           217094 Felvine Scythe (Equip). One roll per cast; a proc vines the
 *                                             enemy hit (the tier's 217095) unless it carries the wearer's vine.
 *   spell_dmaul_item_felvine                  217095 Felvine. On the target's death the vine jumps with its
 *                                             remaining time, on the wearer's next update.
 *   spell_dmaul_item_link_of_the_binding_chain 217096 Link of the Binding Chain (Use). Absorbs a share of each direct
 *                                             hit and hands it to the spread on the wearer's next update.
 *   spell_dmaul_item_binding_chain            217097 Binding Chain. Deals the held damage over its ticks, straight to
 *                                             health.
 *   spell_dmaul_item_eye_of_immolthar         217098 Eye of Immol'thar (Equip). One roll per damaging cast; a proc
 *                                             opens the tier's 217099 on the enemy hit unless one of the wearer's is
 *                                             open.
 *   spell_dmaul_item_gaze_of_immolthar        217099 Gaze of Immol'thar (the eye). Tick n casts the tier's 217100
 *                                             with a growth of n.
 *   spell_dmaul_item_gaze_of_immolthar_hit    217100 Gaze of Immol'thar (one gaze). Multiplies the hit by its growth.
 *   spell_dmaul_item_summoners_severed_cuffs  217101 Summoner's Severed Cuffs (Equip). One roll per cast of a heal
 *                                             over time; outside the cooldown its aura lands on the most injured
 *                                             other group member near the first target too.
 *
 * DMG-HM2 (King Gordok):
 *   spell_dmaul_item_chorushs_gavel_interrupts 217120 Cho'Rush's Gavel (Equip). A module AllSpellScript, no
 *                                             spell_script_names row: a stopped cast leaves a stamp on its caster;
 *                                             the wearer's own spell with an interrupt effect that hit a unit stamped
 *                                             in the same game tick casts the tier's 217121 on the wearer.
 *   spell_dmaul_item_chain_of_da_court        217122 Chain of Da Court (Equip). One count per cast on one target; the
 *                                             fifth casts the tier's 217123 at it.
 *   spell_dmaul_item_kingslayers_pauldrons    217124 Kingslayer's Pauldrons (Equip). The damage that takes the wearer
 *                                             below the health line from at or above it: 217125, then the lockout
 *                                             217126 once it landed.
 *
 * Nothing is cast, removed or despawned inside an aura removal or a damage callback: the vine's jump, the spread's
 * parts and the replaced seed go through the wearer's own event queue (killed with the wearer), which re-finds every
 * unit by guid and rechecks the map. Every payout logs one DEBUG line, "dmaul-hm-items <effect> ...", in
 * module.dungeonbosses.
 */

#include "CellImpl.h"
#include "Creature.h"
#include "DataMap.h"
#include "DireMaulHardModeItemsLogic.h"
#include "EngagementMechanics.h"
#include "GameTime.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Group.h"
#include "ItemSpellCopies.h"
#include "Log.h"
#include "ObjectAccessor.h"
#include "Pet.h"
#include "Player.h"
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
#include <algorithm>
#include <limits>
#include <list>
#include <vector>

using namespace DireMaulHardModeItems;

namespace
{
    constexpr char const* kLog = "module.dungeonbosses";

    // The grid search around a corpse reaches the jump's radius and this much more (a big enemy's reach).
    float constexpr kSearchMargin = 6.0f;

    uint64 NowMs()
    {
        return static_cast<uint64>(GameTime::GetGameTimeMS().count());
    }

    // The spell `baseId` for the tier of the spell or aura `spellInfo` (itself one of the declared spells or a copy).
    uint32 TierSpell(SpellInfo const* spellInfo, uint32 baseId)
    {
        return ItemSpellCopies::Resolve(spellInfo->Id, baseId);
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

    // A player, or any unit a player controls (a pet, a guardian, a charmed player).
    bool PlayerSide(Unit const* unit)
    {
        return unit->IsPlayer() || unit->IsControlledByPlayer();
    }

    // `target` carries `baseId`'s aura of any tier cast by `caster`.
    bool HasTierAura(Unit const* target, uint32 baseId, ObjectGuid caster)
    {
        uint32 ids[kMaxTiers] = {};
        std::size_t const count = TierIdsOf(baseId, ids, kMaxTiers);
        for (std::size_t i = 0; i < count; ++i)
            if (target->HasAura(ids[i], caster))
                return true;
        return false;
    }

    PayoutTarget StateOf(Unit* wearer, Unit* victim, uint32 markBaseId)
    {
        PayoutTarget state;
        state.alive = victim->IsAlive();
        state.attackable = wearer->IsValidAttackTarget(victim);
        state.inCombat = victim->IsInCombat();
        state.breakableCrowdControl = victim->HasBreakableByDamageCrowdControlAura(wearer);
        state.playerSide = PlayerSide(victim);
        state.alreadyMarked = HasTierAura(victim, markBaseId, wearer->GetGUID());
        return state;
    }

    // The units within `range` of a spot (a corpse's), for the grid search.
    struct UnitsNearSpot
    {
        Position spot;
        float range = 0.0f;

        bool operator()(Unit* unit) const
        {
            return unit->IsAlive() && unit->GetExactDist(&spot) <= range + unit->GetCombatReach();
        }
    };

    // The vine's jump (217095), on the wearer's next update: the nearest eligible enemy within `radius` of the corpse
    // spot and in its sight takes the same tier's vine with the remaining time.
    void JumpVine(Player* wearer, Position const& spot, uint32 mapId, uint32 instanceId, uint32 vineId,
        int32 remainingMs, float radius)
    {
        if (!wearer->IsInWorld() || !wearer->IsAlive() || wearer->GetMapId() != mapId
            || wearer->GetInstanceId() != instanceId)
            return;

        std::list<Unit*> nearby;
        UnitsNearSpot check{ spot, radius };
        Acore::UnitListSearcher<UnitsNearSpot> searcher(wearer, nearby, check);
        Cell::VisitObjects(spot.GetPositionX(), spot.GetPositionY(), wearer->GetMap(), searcher,
            radius + kSearchMargin);

        std::vector<Unit*> units;
        std::vector<EnemyCandidate> candidates;
        for (Unit* enemy : nearby)
        {
            if (enemy == wearer)
                continue;
            EnemyCandidate candidate;
            candidate.distance = std::max(0.0f, enemy->GetExactDist(&spot) - enemy->GetCombatReach());
            candidate.alive = enemy->IsAlive();
            candidate.attackable = wearer->IsValidAttackTarget(enemy);
            candidate.engaged = Engagement::IsEngagedWithOwnerOrGroup(enemy, wearer);
            candidate.inSight = enemy->IsWithinLOS(spot.GetPositionX(), spot.GetPositionY(),
                spot.GetPositionZ() + 2.0f);
            candidate.playerSide = PlayerSide(enemy);
            candidate.breakableCrowdControl = enemy->HasBreakableByDamageCrowdControlAura(wearer);
            candidate.alreadyMarked = HasTierAura(enemy, SPELL_FELVINE, wearer->GetGUID());
            units.push_back(enemy);
            candidates.push_back(candidate);
        }
        int const pick = NearestEligible(candidates, radius);
        if (pick < 0)
            return;

        Unit* next = units[std::size_t(pick)];
        wearer->CastSpell(next, vineId, true);
        Aura* vine = next->GetAura(vineId, wearer->GetGUID());
        if (!vine)
            return;
        vine->SetMaxDuration(remainingMs);
        vine->SetDuration(remainingMs);
        LOG_DEBUG(kLog, "dmaul-hm-items felvine {} jumped to {} with {} ms", wearer->GetGUID().ToString(),
            next->GetGUID().ToString(), remainingMs);
    }

    // One injured candidate of a heal pick and the unit behind it.
    struct HealPick
    {
        std::vector<Ally> allies;
        std::vector<Unit*> units;

        void Add(Unit* unit)
        {
            allies.push_back(Ally{ unit->GetGUID().GetRawValue(), uint32(unit->GetHealth()),
                uint32(unit->GetMaxHealth()) });
            units.push_back(unit);
        }

        Unit* UnitOf(uint64 id) const
        {
            for (std::size_t i = 0; i < allies.size(); ++i)
                if (allies[i].id == id)
                    return units[i];
            return nullptr;
        }
    };

    // The group members (the wearer alone without a group) and, with `pets`, their pets, each passed to `consider`.
    template<typename Fn>
    void ForEachGroupUnit(Player* wearer, bool pets, Fn&& consider)
    {
        auto visit = [&](Player* member)
        {
            if (!member)
                return;
            consider(member);
            if (pets)
                if (Pet* pet = member->GetPet())
                    consider(pet);
        };
        if (Group* group = wearer->GetGroup())
        {
            for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
                visit(ref->GetSource());
        }
        else
            visit(wearer);
    }
}

// =====================================================================================================================
// Alzzin the Wildshaper, The Nightmare Grove (DMG-HM1)

// 217090 Fel-ripe Seed (G13 A): the seed at the wearer's feet; from the bloom on, each tick heals the most injured
// group members and their pets within the radius of the seed and in its sight (the wearer counts; walking in or out
// changes nothing), at most MaxTargets, with the tier's 217091. One seed per wearer.
class spell_dmaul_item_fel_ripe_seed : public AuraScript
{
    PrepareAuraScript(spell_dmaul_item_fel_ripe_seed);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_FEL_RIPE_BLOOM) });
    }

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Unit* wearer = GetTarget();
        _spot = wearer->GetFirstCollisionPosition(kSeedDistance, 0.0f);
        _mapId = wearer->GetMapId();
        _instanceId = wearer->GetInstanceId();
        _planted = true;
        uint32 const lifeMs = uint32(std::max(GetMaxDuration(), 0)) + kSeedTailMs;
        if (TempSummon* seed = wearer->SummonCreature(NPC_FEL_RIPE_SEED, _spot, TEMPSUMMON_TIMED_DESPAWN, lifeMs))
        {
            seed->SetReactState(REACT_PASSIVE);
            seed->AttackStop();
            seed->SetControlled(true, UNIT_STATE_ROOT);
            _seed = seed->GetGUID();
        }

        // One seed per wearer: another tier's seed (a swapped trinket) ends on the wearer's next update.
        uint32 const own = GetId();
        uint32 ids[kMaxTiers] = {};
        std::size_t const count = TierIdsOf(SPELL_FEL_RIPE_SEED, ids, kMaxTiers);
        bool other = false;
        for (std::size_t i = 0; i < count; ++i)
            if (ids[i] != own && wearer->HasAura(ids[i]))
                other = true;
        if (!other)
            return;
        wearer->m_Events.AddEventAtOffset([wearer, own]()
        {
            uint32 tierIds[kMaxTiers] = {};
            std::size_t const tiers = TierIdsOf(SPELL_FEL_RIPE_SEED, tierIds, kMaxTiers);
            for (std::size_t i = 0; i < tiers; ++i)
                if (tierIds[i] != own)
                    wearer->RemoveAurasDueToSpell(tierIds[i]);
        }, Milliseconds(1));
    }

    void HandleTick(AuraEffect const* aurEff)
    {
        Player* wearer = GetTarget()->ToPlayer();
        AuraEffect const* grow = GetEffect(EFFECT_1);
        AuraEffect const* bloom = GetEffect(EFFECT_2);
        if (!wearer || !wearer->IsAlive() || !_planted || !grow || !bloom
            || !SeedHeals(aurEff->GetTickNumber(), grow->GetAmount(), bloom->GetAmount()))
            return;
        if (wearer->GetMapId() != _mapId || wearer->GetInstanceId() != _instanceId)
            return;

        float const radius = GetSpellInfo()->Effects[EFFECT_0].CalcRadius(wearer);
        HealPick pick;
        ForEachGroupUnit(wearer, true, [&](Unit* unit)
        {
            if (!unit->IsInWorld() || !unit->IsAlive() || unit->GetMap() != wearer->GetMap()
                || unit->GetExactDist(&_spot) > radius
                || !unit->IsWithinLOS(_spot.GetPositionX(), _spot.GetPositionY(), _spot.GetPositionZ() + 1.0f))
                return;
            pick.Add(unit);
        });

        uint32 const heal = TierSpell(GetSpellInfo(), SPELL_FEL_RIPE_BLOOM);
        std::vector<Ally> const healed = MostInjured(pick.allies, int32(GetSpellInfo()->MaxAffectedTargets));
        for (Ally const& ally : healed)
            if (Unit* unit = pick.UnitOf(ally.id))
                wearer->CastSpell(unit, heal, true, nullptr, aurEff);
        LOG_DEBUG(kLog, "dmaul-hm-items seed {} bloomed on {} allies", wearer->GetGUID().ToString(), healed.size());
    }

    // The seed leaves on the wearer's next update (never inside the removal); a wearer who left the map or logged
    // out leaves it to its own timer (the tail).
    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Unit* wearer = GetTarget();
        ObjectGuid const seedGuid = _seed;
        _seed.Clear();
        if (seedGuid.IsEmpty())
            return;
        wearer->m_Events.AddEventAtOffset([wearer, seedGuid]()
        {
            if (!wearer->IsInWorld())
                return;
            if (Creature* seed = ObjectAccessor::GetCreature(*wearer, seedGuid))
                seed->DespawnOrUnsummon();
        }, Milliseconds(1));
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_dmaul_item_fel_ripe_seed::HandleApply, EFFECT_0,
            SPELL_AURA_PERIODIC_DUMMY, AURA_EFFECT_HANDLE_REAL);
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_dmaul_item_fel_ripe_seed::HandleTick, EFFECT_0,
            SPELL_AURA_PERIODIC_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_dmaul_item_fel_ripe_seed::HandleRemove, EFFECT_0,
            SPELL_AURA_PERIODIC_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }

    ObjectGuid _seed;
    Position _spot;
    uint32 _mapId = 0;
    uint32 _instanceId = 0;
    bool _planted = false;
};

// 217092 Wildshaper's Hide: landed attacks may give the Wildshaper's shape (the tier's 217093). One roll per cast.
class spell_dmaul_item_wildshapers_hide : public AuraScript
{
    PrepareAuraScript(spell_dmaul_item_wildshapers_hide);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_WILDSHAPERS_SHAPE) });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        if (!victim || victim == wearer || !wearer->IsAlive())
            return false;
        return FirstRollOfCast(_rolled, eventInfo.GetProcSpell());
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        wearer->CastSpell(wearer, TierSpell(GetSpellInfo(), SPELL_WILDSHAPERS_SHAPE), true, nullptr, aurEff);
        LOG_DEBUG(kLog, "dmaul-hm-items hide {} took the wildshape", wearer->GetGUID().ToString());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_dmaul_item_wildshapers_hide::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_dmaul_item_wildshapers_hide::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }

    CastStamp _rolled;
};

// 217093 Wildshaper's Shape (hub ruling 117): a look only. Alzzin's wolf shows unless the wearer is shapeshifted,
// transformed or mounted; on removal it is undone while it still shows (a form taken meanwhile keeps its own model).
class spell_dmaul_item_wildshapers_shape : public AuraScript
{
    PrepareAuraScript(spell_dmaul_item_wildshapers_shape);

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Unit* wearer = GetTarget();
        _shown = ShowWildshape(wearer->GetShapeshiftForm() != FORM_NONE, wearer->HasAuraType(SPELL_AURA_TRANSFORM),
            wearer->IsMounted());
        if (_shown)
            wearer->SetDisplayId(kWildshapeDisplayId);
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Unit* wearer = GetTarget();
        if (UndoWildshape(_shown, wearer->GetDisplayId()))
            wearer->RestoreDisplayId();
        _shown = false;
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_dmaul_item_wildshapers_shape::HandleApply, EFFECT_0,
            SPELL_AURA_MOD_RATING, AURA_EFFECT_HANDLE_REAL);
        AfterEffectRemove += AuraEffectRemoveFn(spell_dmaul_item_wildshapers_shape::HandleRemove, EFFECT_0,
            SPELL_AURA_MOD_RATING, AURA_EFFECT_HANDLE_REAL);
    }

    bool _shown = false;
};

// 217094 Felvine Scythe: landed attacks may vine the enemy hit (the tier's 217095). One roll per cast; an enemy in
// combat with no breakable crowd control, never player side, carrying no vine of the wearer's (any tier).
class spell_dmaul_item_felvine_scythe : public AuraScript
{
    PrepareAuraScript(spell_dmaul_item_felvine_scythe);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_FELVINE) });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        if (!victim || victim == wearer || !wearer->IsAlive())
            return false;
        if (!FirstRollOfCast(_rolled, eventInfo.GetProcSpell()))
            return false;
        return PayoutReaches(StateOf(wearer, victim, SPELL_FELVINE));
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        if (!victim)
            return;
        wearer->CastSpell(victim, TierSpell(GetSpellInfo(), SPELL_FELVINE), true, nullptr, aurEff);
        LOG_DEBUG(kLog, "dmaul-hm-items scythe {} vined {}", wearer->GetGUID().ToString(),
            victim->GetGUID().ToString());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_dmaul_item_felvine_scythe::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_dmaul_item_felvine_scythe::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }

    CastStamp _rolled;
};

// 217095 Felvine: when the target dies with a tick of time left, the vine jumps on the wearer's next update (never
// inside the removal) with its remaining time, to the nearest eligible enemy within effect 2's radius of the corpse.
class spell_dmaul_item_felvine : public AuraScript
{
    PrepareAuraScript(spell_dmaul_item_felvine);

    void HandleRemove(AuraEffect const* aurEff, AuraEffectHandleModes /*mode*/)
    {
        Unit* caster = GetCaster();
        Player* wearer = caster ? caster->ToPlayer() : nullptr;
        Unit* corpse = GetTarget();
        bool const died = GetTargetApplication()->GetRemoveMode() == AURA_REMOVE_BY_DEATH;
        bool const sameMap = wearer && wearer->IsInWorld() && wearer->GetMap() == corpse->GetMap();
        int32 const remainingMs = GetDuration();
        if (!VineJumps(died, wearer && wearer->IsAlive(), sameMap, remainingMs, aurEff->GetAmplitude()))
            return;

        Position const spot = corpse->GetPosition();
        uint32 const mapId = corpse->GetMapId();
        uint32 const instanceId = corpse->GetInstanceId();
        uint32 const vineId = GetId();
        float const radius = GetSpellInfo()->Effects[EFFECT_1].CalcRadius(wearer);
        wearer->m_Events.AddEventAtOffset([wearer, spot, mapId, instanceId, vineId, remainingMs, radius]()
        {
            JumpVine(wearer, spot, mapId, instanceId, vineId, remainingMs, radius);
        }, Milliseconds(1));
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_dmaul_item_felvine::HandleRemove, EFFECT_0,
            SPELL_AURA_PERIODIC_DAMAGE, AURA_EFFECT_HANDLE_REAL);
    }
};

// =====================================================================================================================
// Immol'thar, Chain Him Yourselves (DMG-HM1)

// 217097 Binding Chain: the held damage, dealt over the ticks left (the rest on the last), straight to health
// (SELF_DAMAGE: no armor, no absorb, no damage taken modifiers), and it can kill.
class spell_dmaul_item_binding_chain : public AuraScript
{
    PrepareAuraScript(spell_dmaul_item_binding_chain);

public:
    // A part held back by 217096, handed over on the wearer's next update after the aura was (re)cast.
    void AddHeldPart(uint32 part)
    {
        int32 const amplitude = GetSpellInfo()->Effects[EFFECT_0].Amplitude;
        uint32 const ticks = amplitude > 0 ? uint32(std::max(GetMaxDuration(), 0) / amplitude) : 1u;
        _spread = AddPart(_spread, part, ticks);
    }

private:
    void HandleTick(AuraEffect const* aurEff)
    {
        Unit* wearer = GetTarget();
        bool const last = GetDuration() < aurEff->GetAmplitude();
        uint64 const amount = SpreadTickAmount(_spread, last);
        _spread = AfterTick(_spread, amount);
        if (amount == 0 || !wearer->IsAlive())
            return;

        uint32 const damage = uint32(std::min<uint64>(amount, std::numeric_limits<uint32>::max()));
        SpellInfo const* spellInfo = GetSpellInfo();
        wearer->SendSpellNonMeleeDamageLog(wearer, spellInfo, damage, spellInfo->GetSchoolMask(), 0, 0, false, 0);
        LOG_DEBUG(kLog, "dmaul-hm-items binding chain {} took {}", wearer->GetGUID().ToString(), damage);
        Unit::DealDamage(wearer, wearer, damage, nullptr, SELF_DAMAGE, spellInfo->GetSchoolMask(), spellInfo, false);
    }

    void Register() override
    {
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_dmaul_item_binding_chain::HandleTick, EFFECT_0,
            SPELL_AURA_PERIODIC_DUMMY);
    }

    Spread _spread;
};

namespace
{
    // The wearer's next update after a hit was held back: (re)cast the spread and hand it the part.
    void HoldPart(Unit* wearer, uint32 part)
    {
        if (!wearer->IsInWorld() || !wearer->IsAlive())
            return;
        wearer->CastSpell(wearer, SPELL_BINDING_CHAIN, true);
        Aura* chain = wearer->GetAura(SPELL_BINDING_CHAIN, wearer->GetGUID());
        if (!chain)
            return;
        if (auto* script = chain->GetScript<spell_dmaul_item_binding_chain>("spell_dmaul_item_binding_chain"))
            script->AddHeldPart(part);
        LOG_DEBUG(kLog, "dmaul-hm-items link {} held {}", wearer->GetGUID().ToString(), part);
    }

    HitKind KindOf(DamageEffectType type)
    {
        switch (type)
        {
            case DIRECT_DAMAGE:
                return HitKind::Direct;
            case SPELL_DIRECT_DAMAGE:
                return HitKind::SpellDirect;
            case DOT:
                return HitKind::Periodic;
            default:
                return HitKind::Other;
        }
    }
}

// 217096 Link of the Binding Chain (G14 A): an unlimited absorb that takes effect 2's share of each direct hit (melee,
// ranged or spell; not a periodic tick, not the wearer's own damage) and hands what it really absorbed to the spread
// on the wearer's next update (never inside the damage callback).
class spell_dmaul_item_link_of_the_binding_chain : public AuraScript
{
    PrepareAuraScript(spell_dmaul_item_link_of_the_binding_chain);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_BINDING_CHAIN });
    }

    void CalcAmount(AuraEffect const* /*aurEff*/, int32& amount, bool& /*canBeRecalculated*/)
    {
        amount = -1;    // unlimited: the script sizes each absorb
    }

    void Absorb(AuraEffect* /*aurEff*/, DamageInfo& dmgInfo, uint32& absorbAmount)
    {
        absorbAmount = 0;
        Unit* wearer = GetTarget();
        AuraEffect const* share = GetEffect(EFFECT_1);
        if (!share || !SpreadTakes(KindOf(dmgInfo.GetDamageType()), dmgInfo.GetAttacker() == wearer))
            return;
        absorbAmount = SpreadPart(dmgInfo.GetDamage(), share->GetAmount());
    }

    void AfterAbsorb(AuraEffect* /*aurEff*/, DamageInfo& /*dmgInfo*/, uint32& absorbAmount)
    {
        if (absorbAmount == 0)
            return;
        Unit* wearer = GetTarget();
        uint32 const part = absorbAmount;
        wearer->m_Events.AddEventAtOffset([wearer, part]()
        {
            HoldPart(wearer, part);
        }, Milliseconds(1));
    }

    void Register() override
    {
        DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_dmaul_item_link_of_the_binding_chain::CalcAmount, EFFECT_0,
            SPELL_AURA_SCHOOL_ABSORB);
        OnEffectAbsorb += AuraEffectAbsorbFn(spell_dmaul_item_link_of_the_binding_chain::Absorb, EFFECT_0);
        AfterEffectAbsorb += AuraEffectAbsorbFn(spell_dmaul_item_link_of_the_binding_chain::AfterAbsorb, EFFECT_0);
    }
};

// 217098 Eye of Immol'thar: landed damaging spells may open an eye over the enemy hit (the tier's 217099). One roll
// per cast; an enemy in combat with no breakable crowd control, never player side, with no open eye of the wearer's.
class spell_dmaul_item_eye_of_immolthar : public AuraScript
{
    PrepareAuraScript(spell_dmaul_item_eye_of_immolthar);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_GAZE_OF_IMMOLTHAR) });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        if (!victim || victim == wearer || !wearer->IsAlive())
            return false;
        if (!FirstRollOfCast(_rolled, eventInfo.GetProcSpell()))
            return false;
        return PayoutReaches(StateOf(wearer, victim, SPELL_GAZE_OF_IMMOLTHAR));
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        if (!victim)
            return;
        wearer->CastSpell(victim, TierSpell(GetSpellInfo(), SPELL_GAZE_OF_IMMOLTHAR), true, nullptr, aurEff);
        LOG_DEBUG(kLog, "dmaul-hm-items eye {} opened on {}", wearer->GetGUID().ToString(),
            victim->GetGUID().ToString());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_dmaul_item_eye_of_immolthar::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_dmaul_item_eye_of_immolthar::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }

    CastStamp _rolled;
};

// 217099 Gaze of Immol'thar (the eye): tick n casts the tier's 217100 at the target with a growth of n (effect 2's
// value), while the wearer is alive on the target's map and the target alive and attackable.
class spell_dmaul_item_gaze_of_immolthar : public AuraScript
{
    PrepareAuraScript(spell_dmaul_item_gaze_of_immolthar);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_GAZE_OF_IMMOLTHAR_HIT) });
    }

    void HandleTick(AuraEffect const* aurEff)
    {
        Unit* wearer = GetCaster();
        Unit* target = GetTarget();
        if (!wearer)
            return;
        bool const sameMap = wearer->IsInWorld() && wearer->GetMap() == target->GetMap();
        if (!GazeLands(wearer->IsAlive(), sameMap, target->IsAlive(), wearer->IsValidAttackTarget(target)))
            return;

        int32 const amplitude = aurEff->GetAmplitude();
        int32 const ticks = amplitude > 0 ? std::max(GetMaxDuration(), 0) / amplitude : 0;
        int32 const growth = GazeGrowth(aurEff->GetTickNumber(), ticks);
        wearer->CastCustomSpell(target, TierSpell(GetSpellInfo(), SPELL_GAZE_OF_IMMOLTHAR_HIT), nullptr, &growth,
            nullptr, true, nullptr, aurEff);
    }

    void Register() override
    {
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_dmaul_item_gaze_of_immolthar::HandleTick, EFFECT_0,
            SPELL_AURA_PERIODIC_DUMMY);
    }
};

// 217100 Gaze of Immol'thar (one gaze): effect 2 carries the growth; the hit is multiplied by it before crit and
// mitigation (OnHit runs before the damage is dealt).
class spell_dmaul_item_gaze_of_immolthar_hit : public SpellScript
{
    PrepareSpellScript(spell_dmaul_item_gaze_of_immolthar_hit);

    void HandleGrowth(SpellEffIndex /*effIndex*/)
    {
        _growth = std::max(GetEffectValue(), 1);
    }

    void HandleHit()
    {
        if (_growth > 1)
            SetHitDamage(GetHitDamage() * _growth);
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_dmaul_item_gaze_of_immolthar_hit::HandleGrowth, EFFECT_1,
            SPELL_EFFECT_DUMMY);
        OnHit += SpellHitFn(spell_dmaul_item_gaze_of_immolthar_hit::HandleHit);
    }

    int32 _growth = 1;
};

// 217101 Summoner's Severed Cuffs (G15 A): a heal over time the wearer casts lands on a second injured ally too.
// One roll per cast; outside the cooldown, that spell's periodic heal effects only (AddAura with their effect mask:
// never the direct heal, nor a marker or self buff effect the spell also carries) go on the most injured other group
// member within effect 1's reach of the first target and in its sight, not carrying that heal from the wearer. The
// cooldown (effect 2) starts only when a copy lands; a copy raises no proc.
class spell_dmaul_item_summoners_severed_cuffs : public AuraScript
{
    PrepareAuraScript(spell_dmaul_item_summoners_severed_cuffs);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        Unit* target = eventInfo.GetActionTarget();
        Spell const* spell = eventInfo.GetProcSpell();
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        if (!target || !spell || !spellInfo || !wearer->IsPlayer() || !wearer->IsAlive())
            return false;
        if (!CuffsReady(NowMs(), _readyAtMs))
            return false;

        HotCast cast;
        cast.ownCast = eventInfo.GetActor() == wearer;
        cast.triggered = spell->IsTriggered();
        cast.fromItem = spell->m_CastItem != nullptr;
        cast.appliesHealOverTime = spellInfo->HasAura(SPELL_AURA_PERIODIC_HEAL);
        cast.friendlyTarget = wearer->IsFriendlyTo(target);
        if (!CuffsCopies(cast))
            return false;
        return FirstRollOfCast(_rolled, spell);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Player* wearer = GetTarget()->ToPlayer();
        Unit* first = eventInfo.GetActionTarget();
        SpellInfo const* hot = eventInfo.GetSpellInfo();
        AuraEffect const* reachEff = GetEffect(EFFECT_0);
        AuraEffect const* cooldownEff = GetEffect(EFFECT_1);
        if (!wearer || !first || !hot || !reachEff || !cooldownEff)
            return;

        float const reach = float(reachEff->GetAmount());
        HealPick pick;
        ForEachGroupUnit(wearer, false, [&](Unit* unit)
        {
            if (unit == first || !unit->IsInWorld() || !unit->IsAlive() || unit->GetMap() != first->GetMap()
                || !first->IsWithinDistInMap(unit, reach) || !first->IsWithinLOSInMap(unit)
                || unit->HasAura(hot->Id, wearer->GetGUID()))
                return;
            pick.Add(unit);
        });

        uint8 healMask = 0;
        for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
            if (hot->Effects[i].IsAura(SPELL_AURA_PERIODIC_HEAL))
                healMask |= uint8(1 << i);
        Unit* ally = pick.UnitOf(CuffsPick(pick.allies));
        if (!ally || !healMask)
            return;
        if (!wearer->AddAura(hot, healMask, ally))
            return;
        _readyAtMs = CuffsReadyAt(NowMs(), cooldownEff->GetAmount());
        LOG_DEBUG(kLog, "dmaul-hm-items cuffs {} copied {} to {}", wearer->GetGUID().ToString(), hot->Id,
            ally->GetGUID().ToString());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_dmaul_item_summoners_severed_cuffs::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_dmaul_item_summoners_severed_cuffs::HandleProc, EFFECT_0,
            SPELL_AURA_DUMMY);
    }

    CastStamp _rolled;
    uint64 _readyAtMs = 0;
};

// =====================================================================================================================
// King Gordok, Da Court (DMG-HM2)

namespace
{
    // The stamp a stopped cast leaves on its caster (the key stays within the small-string buffer).
    constexpr char const* kInterruptStampKey = "dmaul_gavel";

    struct InterruptStampData : public DataMap::Base
    {
        InterruptStamp stamp;
    };

    // The wearer's Cho'Rush's Gavel aura of any tier: its spell id, or 0 (unique-equipped: one at most).
    uint32 GavelTierOf(Unit const* wearer)
    {
        uint32 ids[kMaxTiers] = {};
        std::size_t const count = TierIdsOf(SPELL_CHORUSHS_GAVEL, ids, kMaxTiers);
        for (std::size_t i = 0; i < count; ++i)
            if (wearer->HasAura(ids[i], wearer->GetGUID()))
                return ids[i];
        return 0;
    }

    // True when a unit `spell` hit (no miss) carries a stamp of this game tick; every such stamp is spent (one credit
    // per stopped cast).
    bool SpendStampOfHitTarget(Spell* spell, Unit* caster, uint64 nowMs)
    {
        bool found = false;
        for (TargetInfo const& info : *spell->GetUniqueTargetInfo())
        {
            if (info.missCondition != SPELL_MISS_NONE)
                continue;
            Unit* target = ObjectAccessor::GetUnit(*caster, info.targetGUID);
            if (!target)
                continue;
            InterruptStampData* data = target->CustomData.Get<InterruptStampData>(kInterruptStampKey);
            if (!data || !StampedThisTick(data->stamp, nowMs))
                continue;
            data->stamp = InterruptStamp{};
            found = true;
        }
        return found;
    }
}

// 217120 Cho'Rush's Gavel (G11 A). No proc flag reports an interrupt (PROC_HIT_INTERRUPT is unused) and the
// per-spell precedents (spell_warr_pummel_fury) bind one spell each, so two global hooks do it with no core edit. A
// cast that is cancelled the way Spell::EffectInterruptCast cancels one (not by its own caster; silenceable, with the
// interrupt flag of its kind) leaves a stamp of the game tick on its caster. Spell::_cast runs the interrupt effect in
// its launch phase and calls OnSpellCast at its end, in the same tick: the wearer's own spell with an interrupt effect
// that hit a stamped unit casts the tier's 217121 on the wearer (a later interrupt refreshes it; no internal
// cooldown). A pet's interrupt has the pet as its caster and counts nothing. The cast happens at the end of
// Spell::_cast, never inside an aura removal or a damage callback.
// Known limit (DMG-R n4): an interrupt spell with travel time (Speed > 0) lands its effect on a later tick than its
// OnSpellCast, so it finds no stamp and is never credited. Every stock and reworked player interrupt is instant with
// no speed today; a new one with a speed needs a stamp window or a hit hook here.
class spell_dmaul_item_chorushs_gavel_interrupts : public AllSpellScript
{
public:
    spell_dmaul_item_chorushs_gavel_interrupts() : AllSpellScript("spell_dmaul_item_chorushs_gavel_interrupts",
        { ALLSPELLHOOK_ON_CAST_CANCEL, ALLSPELLHOOK_ON_CAST }) { }

    void OnSpellCastCancel(Spell* /*spell*/, Unit* caster, SpellInfo const* spellInfo, bool bySelf) override
    {
        if (bySelf || !caster || !spellInfo)
            return;
        CancelledCast cast;
        cast.bySelf = bySelf;
        cast.channeled = spellInfo->IsChanneled();
        cast.preventionSilence = spellInfo->PreventionType == SPELL_PREVENTION_TYPE_SILENCE;
        cast.interruptFlag = (spellInfo->InterruptFlags & SPELL_INTERRUPT_FLAG_INTERRUPT) != 0;
        cast.channelInterruptFlag = (spellInfo->ChannelInterruptFlags & CHANNEL_INTERRUPT_FLAG_INTERRUPT) != 0;
        cast.playerSide = PlayerSide(caster);
        if (!StampsInterrupt(cast))
            return;
        caster->CustomData.GetDefault<InterruptStampData>(kInterruptStampKey)->stamp =
            InterruptStamp{ NowMs(), spellInfo->Id };
    }

    void OnSpellCast(Spell* spell, Unit* caster, SpellInfo const* spellInfo, bool /*skipCheck*/) override
    {
        // The cheap tests first: this runs for every cast in the world.
        if (!spell || !caster || !spellInfo || !caster->IsPlayer()
            || !spellInfo->HasEffect(SPELL_EFFECT_INTERRUPT_CAST))
            return;
        uint32 const gavel = GavelTierOf(caster);
        InterruptCredit credit;
        credit.casterIsPlayer = true;
        credit.casterAlive = caster->IsAlive();
        credit.wearsGavel = gavel != 0;
        credit.spellInterrupts = true;
        credit.hitStampedTarget = credit.wearsGavel && credit.casterAlive
            && SpendStampOfHitTarget(spell, caster, NowMs());
        if (!GavelCredits(credit))
            return;
        caster->CastSpell(caster, ItemSpellCopies::Resolve(gavel, SPELL_ORDER_IN_DA_COURT), true);
        LOG_DEBUG(kLog, "dmaul-hm-items gavel {} interrupted with {}", caster->GetGUID().ToString(), spellInfo->Id);
    }
};

// 217122 Chain of Da Court (G16 A): one counter per wearer. A landed hit (one per cast) on the counted target adds
// one, one on another target restarts the count there; the fifth (effect 1's amount) casts the tier's 217123 at that
// target and the count starts again. Misses raise no event; a player side unit counts nothing; the strike is
// triggered and suppresses its caster's procs, so it never counts.
class spell_dmaul_item_chain_of_da_court : public AuraScript
{
    PrepareAuraScript(spell_dmaul_item_chain_of_da_court);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_CHAIN_LASH) });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        if (!victim || victim == wearer || !wearer->IsAlive() || PlayerSide(victim))
            return false;
        return FirstRollOfCast(_rolled, eventInfo.GetProcSpell());
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        if (!victim)
            return;
        ChainStep const step = CountChainHit(_count, victim->GetGUID().GetRawValue(), aurEff->GetAmount());
        _count = step.next;
        if (!step.strike || !victim->IsAlive() || !wearer->IsValidAttackTarget(victim))
            return;
        wearer->CastSpell(victim, TierSpell(GetSpellInfo(), SPELL_CHAIN_LASH), true, nullptr, aurEff);
        LOG_DEBUG(kLog, "dmaul-hm-items chain {} lashed {}", wearer->GetGUID().ToString(),
            victim->GetGUID().ToString());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_dmaul_item_chain_of_da_court::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_dmaul_item_chain_of_da_court::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }

    CastStamp _rolled;
    ChainCount _count;
};

// 217124 Kingslayer's Pauldrons (G17 A): the damage that leaves the wearer alive below effect 1's health line from at
// or above it, not while the lockout 217126 is on: 217125 on the wearer, then the lockout once the guard landed.
class spell_dmaul_item_kingslayers_pauldrons : public AuraScript
{
    PrepareAuraScript(spell_dmaul_item_kingslayers_pauldrons);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_KINGSLAYERS_DEFIANCE, SPELL_DEFIANCE_SPENT });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        DamageInfo const* damage = eventInfo.GetDamageInfo();
        AuraEffect const* line = GetEffect(EFFECT_0);
        if (!wearer->IsAlive() || !damage || !line)
            return false;
        return PauldronsTrigger(wearer->GetHealth(), damage->GetDamage(), wearer->GetMaxHealth(), line->GetAmount(),
            wearer->HasAura(SPELL_DEFIANCE_SPENT));
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        wearer->CastSpell(wearer, SPELL_KINGSLAYERS_DEFIANCE, true, nullptr, aurEff);
        // The lockout is written only once the guard is on (HANDOFF section 4: a remembered state only after the aura
        // landed).
        if (!wearer->HasAura(SPELL_KINGSLAYERS_DEFIANCE))
            return;
        wearer->CastSpell(wearer, SPELL_DEFIANCE_SPENT, true, nullptr, aurEff);
        LOG_DEBUG(kLog, "dmaul-hm-items pauldrons {} guarded at {}/{}", wearer->GetGUID().ToString(),
            wearer->GetHealth(), wearer->GetMaxHealth());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_dmaul_item_kingslayers_pauldrons::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_dmaul_item_kingslayers_pauldrons::HandleProc, EFFECT_0,
            SPELL_AURA_DUMMY);
    }
};

void AddSC_dire_maul_hard_mode_items()
{
    RegisterSpellScript(spell_dmaul_item_fel_ripe_seed);
    RegisterSpellScript(spell_dmaul_item_wildshapers_hide);
    RegisterSpellScript(spell_dmaul_item_wildshapers_shape);
    RegisterSpellScript(spell_dmaul_item_felvine_scythe);
    RegisterSpellScript(spell_dmaul_item_felvine);
    RegisterSpellScript(spell_dmaul_item_link_of_the_binding_chain);
    RegisterSpellScript(spell_dmaul_item_binding_chain);
    RegisterSpellScript(spell_dmaul_item_eye_of_immolthar);
    RegisterSpellScript(spell_dmaul_item_gaze_of_immolthar);
    RegisterSpellScript(spell_dmaul_item_gaze_of_immolthar_hit);
    RegisterSpellScript(spell_dmaul_item_summoners_severed_cuffs);
    // DMG-HM2: King Gordok
    new spell_dmaul_item_chorushs_gavel_interrupts();
    RegisterSpellScript(spell_dmaul_item_chain_of_da_court);
    RegisterSpellScript(spell_dmaul_item_kingslayers_pauldrons);
}
