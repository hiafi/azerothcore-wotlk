/*
 * mod-dungeon-bosses, Wailing Caverns: the four fang lords' Shared Dream and Fragment contract (WP-S0; handoff section
 * 3.2 items 3 and 9, section 3.7, section 3.5 rules 77 to 79; rulings 27 to 29, 32, 57, 59). S0 declares it and
 * implements the instance side (WailingCavernsKit.cpp); KT-WC's dream kit (src/Kit/DungeonKitDream*) and the four
 * lords' WPs (D1 Anacondra, D3 Cobrahn, D4 Pythas, D7 Serpentis) build on it; D9 reads the same table for Mutanus's
 * portal. After S0 reports it is the orchestrator's: a change is a shared-file request.
 *
 * Who does what:
 *   KT-WC    DreamWorld: phase 2 in and out (only it changes a player's dream phase, rule 77), the Dreaming aura of
 *            the instance's look (DreamLook), the portal as a DungeonKit::ObjectJobs config on GO_DREAM_PORTAL /
 *            GO_NIGHTMARE_PORTAL (kDwellObjectScript; humans 3 s first, then bots by role, never the tank or the only
 *            healer), the release on every end path, dream-only summons (phase 2 or 3), and the Fragment helper: it
 *            spawns NPC_FRAGMENT at FragmentSpot(...) with FragmentHealth(...) when FragmentDue(...), and calls
 *            ReportFragment(...) at every wake of the lord's dream and at the Fragment's death.
 *   a lord   opens his portal on the DreamPlan of FangLordDream (DreamPlanOf / DreamPlanFor: spot, places, window,
 *            dream limit, timers by difficulty), sets the job and its done callback, and asks KT-WC's helper for the
 *            Fragment on heroic. He never writes the Fragment state himself (rule 39: the instance keeps it).
 *   S0       the instance: the Fragment count, carried health (as damage taken), lost bits; a lord's DONE with his
 *            Fragment alive loses it for the run; the group marker (SPELL_NIGHTMARE_FRAGMENT, stacks = count) put on
 *            every player at each kill and again on entering (heroic); the dream look (`.dbtest wailing dream look`).
 *
 * Rules the lords and KT-WC keep (section 3.5): a dream-only shape is eligible `auraSpell DREAMING minStacks 1` and
 * drawn in phase 2, an awake-only shape `excludeAuras {DREAMING}` drawn in phase 1, a both-world shape drawn in phase
 * 3 (rule 78); Druid's Slumber is never interruptible (rule 83); the Fragment is passive, phase 2, 15 yd from the
 * portal's arrival on floor, never a bot's target (s7 #12 A), its health carried by the instance (rule 79); sections
 * apart: a lord reads only his own slot and the instance's Fragment fields (rule 76).
 *
 * Bots and the Fragment (s7 #12 A): bots never attack it; KT-WC's helper gives it no BM target entry, the boss WPs add
 * none, and each lord's descriptor calls DungeonKit::DreamFight::Describe (a BM ignore entry for NPC_FRAGMENT, so a bot
 * never joins a human's attack on it either). The hard mode is human only.
 */

#ifndef MOD_DUNGEON_BOSSES_WAILING_CAVERNS_FANG_LORD_DREAM_H
#define MOD_DUNGEON_BOSSES_WAILING_CAVERNS_FANG_LORD_DREAM_H

#include "Define.h"
#include "DungeonKitDream.h"
#include "Position.h"
#include "WailingCavernsRework.h"
#include <array>
#include <functional>
#include <optional>
#include <string_view>

class Creature;
class InstanceScript;
class Map;
class WorldObject;

namespace WailingCavernsRework
{
    // ----------------------------------------------------------------------------------------------------------------
    // The plan of a lord's dream (WailingCavernsRework.h kDreamPlans), read by difficulty.
    // ----------------------------------------------------------------------------------------------------------------
    struct DreamPlanNow
    {
        uint32 lord = kLordCount;       // FangLord, or kLordCount for Mutanus's portal
        uint32 portalEntry = GO_DREAM_PORTAL;
        Position portal;                // the plan's spot, z on the floor (rule 51: the vmap floor, never mesh z)
        uint32 places = 1;              // 0: no limit (Cobrahn heroic)
        uint32 openMs = kPortalOpenMs;  // the window (10 s); humans alone for the first kPortalHumansFirstMs
        uint32 dreamLimitMs = 12000;    // 0: the whole fight
        uint32 firstMs = 15000;         // the first portal after the pull (0: at the pull)
        uint32 everyMs = 30000;
        bool fragment = false;          // heroic: this dream holds the lord's Fragment now (FragmentDue)
    };

    // The lord's plan (`lord` < kLordCount); nullptr otherwise.
    DreamPlan const* DreamPlanOf(uint32 lord);
    // The plan as `me` (the lord, or any unit on his map) fights it now: the difficulty's places, limit and timers,
    // the portal's floor z, and whether the Fragment is due. Mutanus: pass kLordCount (the red portal, D9's spot).
    DreamPlanNow DreamPlanFor(WorldObject const* me, uint32 lord);
    // The FangLord of a boss entry (3671, 3669, 3670, 3673); nullopt for anyone else.
    std::optional<uint32> LordOfEntry(uint32 entry);

    // ----------------------------------------------------------------------------------------------------------------
    // The dream look (s7 #25 A): KT-WC's Dreaming aura variant by index (0 screen effect 282, 1 382, 2 123); the
    // instance keeps it (DATA_DREAM_LOOK, `.dbtest wailing dream look <n>`). 0 without an instance.
    // ----------------------------------------------------------------------------------------------------------------
    uint32 DreamLook(WorldObject const* any);

    // ----------------------------------------------------------------------------------------------------------------
    // The Fragments (the instance's state; heroic only). `any` is any object on the map (the lord, the Fragment, a
    // stalker). All of these are safe off map 43 (they answer "none" and do nothing).
    // ----------------------------------------------------------------------------------------------------------------
    // The Fragment should stand in the lord's dream now: heroic, not killed, not lost, the lord not DONE.
    bool FragmentDue(WorldObject const* any, uint32 lord);
    // Its carried health (30,000 down; 0 when not due). Spawn it at this health.
    uint32 FragmentHealth(WorldObject const* any, uint32 lord);
    // Killed so far (0 to 4: the marker's stacks).
    uint32 FragmentCount(WorldObject const* any);
    // The Fragment reports (KT-WC's helper): `healthLeft` at every wake of the dream (its body then despawns), 0 at
    // its death. The instance keeps the lower health, counts a kill once, re-marks every player, saves, and logs
    // "wailing-caverns-build <lord> fragment <carried|killed> health=<n> count=<c>". A report the rules refuse (not
    // heroic, the lord DONE, already killed or lost) is logged and ignored.
    void ReportFragment(WorldObject const* reporter, uint32 lord, uint32 healthLeft);

    // Where the Fragment stands: 15 yd from the portal's arrival (`arrival`, where a dreamer appears: the portal's
    // spot), on floor of the lord's room and z band, the first floor bearing from a uniform random start (rule 82,
    // RB-103); clearance 2 yd. With no floor bearing it falls back to the arrival itself (logged).
    Position FragmentSpot(Map* map, uint32 lord, Position const& arrival);

    // ================================================================================================================
    // KT-WC: the shared dream kit (src/Kit/DungeonKitDream.h) wired to this contract. A lord holds one
    // DungeonKit::DreamFight built by LordDreamFight and calls its end paths (the kit header's example); D7's Soothe is
    // a DungeonKit::ClickJobs job from SootheJob; D4's rod and D9's thorns are DungeonKit::ObjectJobs jobs made dream
    // jobs by DreamJob; D3's heroic doors are a DungeonKit::DreamCrossing from CobrahnCrossing; every registry shape
    // takes its world with ApplyDreamSide (rule 78).
    // ================================================================================================================

    // KT-WC's spell slice kSpellsKit (219440-219469; DT apps/dbc-tools/source/npcs/wailing_caverns/kit.py, pinned
    // both sides by tests/kit_dream_test.cpp and the DT test).
    enum KitDreamSpells : uint32
    {
        SPELL_DREAMING              = 219440,   // phase 2 (aura 261 misc 2) and the ghost SV 14991: rule 78's DREAMING
        SPELL_DREAM_OVERLAY_GREEN   = 219441,   // look 0: screen effect 282 (s10 #25 A, the default)
        SPELL_DREAM_OVERLAY_SOFT    = 219442,   // look 1: screen effect 382 (about 45%)
        SPELL_DREAM_OVERLAY_DARK    = 219443,   // look 2: screen effect 123 (a dark 52%)
        SPELL_DREAM_WAKE            = 219444,   // a clean wake's look (SV 58)
        SPELL_ENTER_THE_DREAM       = 219445,   // the portal's use: instant; its hidden 2 s aura is the job's marker
        SPELL_SOOTHE_THE_BEAST      = 219446,   // the click job's 2 s cast on a pet's dream twin (D7, s10 #8 A)
        SPELL_STEP_INTO_THE_LIGHT   = 219447,   // the Waking Light's use (D3 heroic): instant, its aura the marker
    };

    inline std::array<uint32, kDreamLookCount> constexpr kDreamOverlays{ { SPELL_DREAM_OVERLAY_GREEN,
        SPELL_DREAM_OVERLAY_SOFT, SPELL_DREAM_OVERLAY_DARK } };

    // The overlay of a look index (DreamLook): 0, 1, 2; anything else reads as 0.
    constexpr uint32 DreamOverlayOf(uint32 look)
    {
        return kDreamOverlays[look < kDreamLookCount ? look : 0];
    }

    // The log key of a lord (kLordKeys) or Mutanus (kLordCount).
    inline char const* DreamBossKey(uint32 lord)
    {
        return lord < kLordCount ? kLordKeys[lord] : "mutanus";
    }

    // The world of a lord's dream (or Mutanus's, kLordCount): Dreaming, the instance's look, phase 2, the plan's
    // limit, the clean wake look.
    inline DungeonKit::DreamSpec LordDreamSpec(WorldObject const* me, DreamPlanNow const& plan)
    {
        DungeonKit::DreamSpec spec;
        spec.aura = SPELL_DREAMING;
        spec.overlay = DreamOverlayOf(DreamLook(me));
        spec.overlays.assign(kDreamOverlays.begin(), kDreamOverlays.end());
        spec.phaseMask = kPhaseDream;
        spec.limit = Milliseconds(plan.dreamLimitMs);
        spec.wakeLook = SPELL_DREAM_WAKE;
        spec.dungeon = kLogDungeon;
        spec.boss = DreamBossKey(plan.lord);
        return spec;
    }

    // The portal of a plan: its places, its 10 s window, humans alone for 3 s, then the bots on the shared anchor by
    // the kit's order (ranged DPS first, never the tank or the only awake healer; rule 77).
    inline DungeonKit::DreamPortalSpec LordPortalSpec(DreamPlanNow const& plan)
    {
        DungeonKit::DreamPortalSpec spec;
        spec.places = plan.places;
        spec.open = Milliseconds(plan.openMs);
        spec.humansFirst = Milliseconds(kPortalHumansFirstMs);
        spec.useSpell = SPELL_ENTER_THE_DREAM;
        spec.anchorEntry = NPC_DREAM_PORTAL_ANCHOR;
        spec.dreamLimit = Milliseconds(plan.dreamLimitMs);
        spec.dungeon = kLogDungeon;
        spec.boss = DreamBossKey(plan.lord);
        spec.name = "dream-portal";
        return spec;
    }

    // A lord's whole dream (or Mutanus's, kLordCount: no Fragment): arm it at the pull with DreamFight::Arm, open each
    // portal with DreamFight::OpenPortal(me, plan.portal) (the Fragment stands up at FragmentSpot when FragmentDue),
    // and the kit reports the Fragment at every wake (ReportFragment, 0 at its death; a lord's death only despawns it:
    // the instance loses it at his DONE). `me` is the lord: the lambdas capture it, the AI owns the bundle.
    inline DungeonKit::DreamFightSpec LordDreamFight(Creature* me, uint32 lord)
    {
        DreamPlanNow const plan = DreamPlanFor(me, lord);
        DungeonKit::DreamFightSpec spec;
        spec.dream = LordDreamSpec(me, plan);
        spec.portal = LordPortalSpec(plan);
        spec.portalEntry = plan.portalEntry;
        if (lord < kLordCount)
        {
            spec.carried.entry = NPC_FRAGMENT;
            spec.carried.phaseMask = kPhaseDream;
            spec.carried.carried = [me, lord]() { return FragmentHealth(me, lord); };
            spec.carried.report = [me, lord](uint32 health, DungeonKit::CarriedEnd end)
            {
                if (end != DungeonKit::CarriedEnd::Lost)
                    ReportFragment(me, lord, end == DungeonKit::CarriedEnd::Killed ? 0 : health);
            };
            spec.carried.dungeon = kLogDungeon;
            spec.carried.boss = DreamBossKey(lord);
            spec.carried.name = "fragment";
            spec.carriedDue = [me, lord]() { return FragmentDue(me, lord); };
            spec.carriedSpot = [me, lord](Position const& arrival)
            {
                return FragmentSpot(me->GetMap(), lord, arrival);
            };
        }
        return spec;
    }

    // An in-dream Use job (D4's rod, D9's thorns): the bots' Soak eligible Dreaming, anchor and markers in phase 2.
    // Place the object with DreamFight::World().SummonDreamObject; the object's ScriptName is kDwellObjectScript.
    inline DungeonKit::ObjectJobSpec DreamJob(DungeonKit::ObjectJobSpec spec)
    {
        if (!spec.anchorEntry)
            spec.anchorEntry = NPC_DREAM_PORTAL_ANCHOR;
        if (spec.dungeon == std::string_view("kit"))
            spec.dungeon = kLogDungeon;
        return DungeonKit::DreamJobSpec(std::move(spec), SPELL_DREAMING, kPhaseDream);
    }

    // D7's Soothe the Beast (s10 #8 A): humans click the pet's dream twin (npc_spellclick_spells: the twin's entry,
    // SPELL_SOOTHE_THE_BEAST, cast_flags 1, user_type 0) for a 2 s cast; dreaming bots hold a 2 s Soak on the twin,
    // drawn in the dream. The twin is selectable; the kit sets its spellclick flag while the job is open.
    inline DungeonKit::ClickJobSpec SootheJob(std::function<void(Player* taker, Creature* twin)> onDone)
    {
        DungeonKit::ClickJobSpec spec;
        spec.clickSpell = SPELL_SOOTHE_THE_BEAST;
        spec.useRangeYd = 10.f;
        spec.dwell = Milliseconds(2000);
        spec.radius = 3.f;
        spec.who.auraSpell = SPELL_DREAMING;
        spec.who.minStacks = 1;
        spec.phaseMask = kPhaseDream;
        spec.onDone = std::move(onDone);
        spec.dungeon = kLogDungeon;
        spec.boss = kLordKeys[LORD_SERPENTIS];
        spec.name = "soothe";
        return spec;
    }

    // D3's heroic doors (F35): the portal and the Waking Light; D3 sets stacksOf (the terror of the player's world)
    // and onCross (the cleanse and the Shudder); the kit's default plan (two DPS dream, cross at 4 stacks, the healer
    // every 15 s, the tank straight back).
    inline DungeonKit::CrossingSpec CobrahnCrossing()
    {
        DungeonKit::CrossingSpec spec;
        spec.portalUseSpell = SPELL_ENTER_THE_DREAM;
        spec.lightUseSpell = SPELL_STEP_INTO_THE_LIGHT;
        spec.anchorEntry = NPC_DREAM_PORTAL_ANCHOR;
        spec.dungeon = kLogDungeon;
        spec.boss = kLordKeys[LORD_COBRAHN];
        return spec;
    }

    // Rule 78 on a registry shape, in the registering statement (in place of Eligible): awake only, dream only, both.
    inline void ApplyDreamSide(BossMechanics::MechanicRef& ref, DungeonKit::DreamSide side,
        BossMechanics::Eligibility base = {})
    {
        DungeonKit::ApplySide(ref, side, SPELL_DREAMING, kPhaseDream, std::move(base));
    }

    // Sunken Temple KT-ST F49: the both-world hit moved to the kit (DungeonKit::HitBothWorlds, DungeonKitDream.h);
    // re-exported here with this dungeon's Dreaming aura and phase for Cobrahn's Shudder and Anacondra's Volley.
    inline BossMechanics::MechanicHandle HitBothWorlds(Unit* owner, GuidSet const& targets, float pct, uint32 spellId,
        uint8 school, uint32 tag)
    {
        return DungeonKit::HitBothWorlds(owner, targets, pct, spellId, school, tag, SPELL_DREAMING, kPhaseDream);
    }
}

#endif
