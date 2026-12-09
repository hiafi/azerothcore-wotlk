/*
 * mod-dungeon-bosses, Wailing Caverns: the hard mode item effects (the Wailing Caverns gear stage, WCG-HM, HANDOFF
 * section 4.3; designer text: docs/dungeons/wailing-caverns-rework.md ## Loot, "Hard mode: Mutanus the Devourer, Wake
 * Him All at Once", ruling 64). The spells are apps/dbc-tools/source/items/wailing_caverns_hard_mode_effects.py; every
 * damage and heal number is potency, so nothing here sizes a hit. The scaled effects (scale="budget") carry their own
 * copies on every tier above 71, bound to the same scripts, so a script never casts a family spell by its base id:
 * ItemSpellCopies::Resolve (the generated ItemSpellCopies.h) gives the copy in the tier of the spell or aura it runs
 * for, and the base id on the 71 tier. Waking Light (218611) is pure data: no script.
 *
 *   spell_wc_item_fragment_of_nightmare      218605 Fragment of Nightmare (Equip). One roll per damaging cast on an
 *                                            enemy in combat; a proc tears the tier's 218606 loose at the target's
 *                                            feet and, the look's duration later on the wearer's event queue, bursts
 *                                            the tier's 218607 at that spot (the wearer may be dead, the target gone).
 *   spell_wc_item_fragment_of_nightmare_look 218606 the torn fragment's ground look: admits no unit.
 *   spell_wc_item_nightmare_burst            218607 Nightmare Burst. Enemies alive, in combat, no breakable crowd
 *                                            control, never player side, in sight of the spot.
 *   spell_wc_item_devourers_maw              218608 The Devourer's Maw (Equip). One roll per melee cast, never on a
 *                                            player side victim; a proc casts the tier's Devour 218609 and Fed 218610
 *                                            on the wearer (the engine stacks Fed and refreshes it).
 *
 * Nothing is cast inside an aura removal or a damage callback: the burst waits on the wearer's own event queue (killed
 * with the wearer when it leaves the world), which rechecks the map instance. Every payout logs one DEBUG line,
 * "wc-hm-items <effect> ...", in module.dungeonbosses.
 */

#include "GameTime.h"
#include "ItemSpellCopies.h"
#include "Log.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"
#include "WailingCavernsHardModeItemsLogic.h"
#include <list>

using namespace WailingCavernsHardModeItems;

namespace
{
    constexpr char const* kLog = "module.dungeonbosses";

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

    PayoutTarget StateOf(Unit* wearer, Unit* victim)
    {
        PayoutTarget state;
        state.alive = victim->IsAlive();
        state.attackable = wearer->IsValidAttackTarget(victim);
        state.inCombat = victim->IsInCombat();
        state.breakableCrowdControl = victim->HasBreakableByDamageCrowdControlAura(wearer);
        state.playerSide = PlayerSide(victim);
        return state;
    }
}

// =====================================================================================================================
// Mutanus the Devourer, Wake Him All at Once: Fragment of Nightmare

// 218605 Fragment of Nightmare (and its tier copies): a landed damaging spell may tear a fragment loose at the
// target's feet. One roll per cast; only an enemy alive, in combat, not under a breakable crowd control, never player
// side. The spot is the target's position now; the burst follows the look's duration later, from the wearer's event
// queue (never from inside this proc), whatever became of the target or the wearer's health.
class spell_wc_item_fragment_of_nightmare : public AuraScript
{
    PrepareAuraScript(spell_wc_item_fragment_of_nightmare);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_FRAGMENT_LOOK),
            TierSpell(spellInfo, SPELL_NIGHTMARE_BURST) });
    }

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

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        if (!victim)
            return;

        uint32 const look = TierSpell(GetSpellInfo(), SPELL_FRAGMENT_LOOK);
        uint32 const burst = TierSpell(GetSpellInfo(), SPELL_NIGHTMARE_BURST);
        SpellInfo const* lookInfo = sSpellMgr->GetSpellInfo(look);
        int32 const waitMs = FragmentWaitMs(lookInfo ? lookInfo->GetDuration() : 0);

        FragmentFuse fuse;
        fuse.spot = FragmentSpot{ victim->GetPositionX(), victim->GetPositionY(), victim->GetPositionZ() };
        fuse.mapId = wearer->GetMapId();
        fuse.instanceId = wearer->GetInstanceId();
        ObjectGuid const targetGuid = victim->GetGUID();

        wearer->CastSpell(fuse.spot.x, fuse.spot.y, fuse.spot.z, look, true, nullptr, aurEff);
        LOG_DEBUG(kLog, "wc-hm-items fragment {} tore a fragment at ({:.1f}, {:.1f}) under {}",
            wearer->GetGUID().ToString(), fuse.spot.x, fuse.spot.y, targetGuid.ToString());

        wearer->m_Events.AddEventAtOffset([wearer, fuse, burst, targetGuid]()
        {
            FuseEnd end;
            end.wearerInWorld = wearer->IsInWorld();
            end.wearerMapId = wearer->GetMapId();
            end.wearerInstanceId = wearer->GetInstanceId();
            end.wearerAlive = wearer->IsAlive();
            if (!FragmentBursts(fuse, end))
                return;
            wearer->CastSpell(fuse.spot.x, fuse.spot.y, fuse.spot.z, burst, true);
            LOG_DEBUG(kLog, "wc-hm-items burst {} at ({:.1f}, {:.1f}), wearer alive {}, torn under {}",
                wearer->GetGUID().ToString(), fuse.spot.x, fuse.spot.y, end.wearerAlive, targetGuid.ToString());
        }, Milliseconds(waitMs));
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_wc_item_fragment_of_nightmare::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_wc_item_fragment_of_nightmare::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }

    CastStamp _rolled;
};

// 218606 the torn fragment's look (and its tier copies): a ground aura that marks nobody (Stockade n5).
class spell_wc_item_fragment_of_nightmare_look : public AuraScript
{
    PrepareAuraScript(spell_wc_item_fragment_of_nightmare_look);

    bool CheckAreaTarget(Unit* /*target*/)
    {
        return false;
    }

    void Register() override
    {
        DoCheckAreaTarget += AuraCheckAreaTargetFn(spell_wc_item_fragment_of_nightmare_look::CheckAreaTarget);
    }
};

// 218607 Nightmare Burst (and its tier copies): the circle keeps enemies alive, attackable, already in combat, not
// under a crowd control that damage breaks, never player side, and in sight of the spot (the spell ignores the
// wearer's sight: the wearer may be far away or dead).
class spell_wc_item_nightmare_burst : public SpellScript
{
    PrepareSpellScript(spell_wc_item_nightmare_burst);

    void FilterTargets(std::list<WorldObject*>& targets)
    {
        Unit* wearer = GetCaster();
        WorldLocation const* spot = GetExplTargetDest();
        if (!wearer || !spot)
        {
            targets.clear();
            return;
        }
        float const x = spot->GetPositionX();
        float const y = spot->GetPositionY();
        float const z = spot->GetPositionZ();
        targets.remove_if([wearer, x, y, z](WorldObject* object)
        {
            Unit* unit = object->ToUnit();
            return !unit || !BurstHits(StateOf(wearer, unit), unit->IsWithinLOS(x, y, z));
        });
    }

    void Register() override
    {
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_wc_item_nightmare_burst::FilterTargets,
            EFFECT_0, TARGET_UNIT_DEST_AREA_ENEMY);
    }
};

// =====================================================================================================================
// Mutanus the Devourer, Wake Him All at Once: The Devourer's Maw

// 218608 The Devourer's Maw (and its tier copies): a landed melee hit may Devour. One roll per cast, from a living
// wearer, never on a player side victim; a proc heals the wearer (the tier's 218609) and adds a stack of the tier's Fed
// 218610. Fed is a plain stacking aura: the engine adds the stack up to its cap and refreshes the duration.
class spell_wc_item_devourers_maw : public AuraScript
{
    PrepareAuraScript(spell_wc_item_devourers_maw);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_DEVOUR), TierSpell(spellInfo, SPELL_FED) });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        if (!victim || victim == wearer || !wearer->IsAlive())
            return false;
        if (!FirstRollOfCast(_rolled, eventInfo.GetProcSpell()))
            return false;
        DevourRoll roll;
        roll.hasVictim = true;
        roll.victimIsWearer = false;
        roll.wearerAlive = true;
        roll.victimPlayerSide = PlayerSide(victim);
        return DevourMayRoll(roll);
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        uint32 const fed = TierSpell(GetSpellInfo(), SPELL_FED);
        SpellInfo const* fedInfo = sSpellMgr->GetSpellInfo(fed);
        Aura const* current = wearer->GetAura(fed, wearer->GetGUID());
        uint8 const before = current ? current->GetStackAmount() : 0;
        uint8 const expected = FedStacksAfterDevour(before, fedInfo ? uint8(fedInfo->StackAmount) : 0);

        wearer->CastSpell(wearer, TierSpell(GetSpellInfo(), SPELL_DEVOUR), true, nullptr, aurEff);
        wearer->CastSpell(wearer, fed, true, nullptr, aurEff);
        LOG_DEBUG(kLog, "wc-hm-items devour {} healed and fed, {} -> {} stacks", wearer->GetGUID().ToString(),
            uint32(before), uint32(expected));
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_wc_item_devourers_maw::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_wc_item_devourers_maw::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }

    CastStamp _rolled;
};

void AddSC_wailing_caverns_hard_mode_items()
{
    RegisterSpellScript(spell_wc_item_fragment_of_nightmare);
    RegisterSpellScript(spell_wc_item_fragment_of_nightmare_look);
    RegisterSpellScript(spell_wc_item_nightmare_burst);
    RegisterSpellScript(spell_wc_item_devourers_maw);
}
