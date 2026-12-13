/*
 * mod-dungeon-bosses, Razorfen Downs: the dungeon's own kit (handoff section 3.1, section 3.11): the shared patterns
 * not promoted to src/Kit. WP-S0 owns P3, P6 and P8 here; KT-RFD owns the climb (P9, RazorfenDownsClimb.h, re-exported
 * below). The pure halves are RazorfenDownsKitLogic.h and RazorfenDownsClimbLogic.h. Owned by S0 and KT-RFD until they
 * report, then by the orchestrator (a WP asks for a change in its report). Never write a local copy of these.
 *
 *   P3  CarriedDrop      a carried circle with a drop rule (Mordresh's Fireball, Glutton's Bile, Tuten'kash's tug bait,
 *                        Ragglesnout's mark): a Zone circle anchored on the carrier for `carryMs` with a DropSpotRule
 *                        built from the spec's presets. A carried shape never hits its carrier (BM); the WP lands the
 *                        hit at the end (the circle's resolve, or its own spell at the carrier's spot).
 *                            RazorfenDownsKit::CarriedDropSpec spec;
 *                            spec.radiusYd = 5.f; spec.carryMs = 3000; spec.room = ArenaFor(SLOT_MORDRESH);
 *                            spec.away = true; spec.bounds = FloorBounds(SLOT_MORDRESH); spec.tag = TAG_FIREBALL;
 *                            RazorfenDownsKit::AvoidUnits(spec, unlitSkeletons, 3.f);     // Avoid(units)
 *                            MechanicRef ref = RazorfenDownsKit::CarriedDrop(me, target, spec);
 *                            ref.Damage(pct).Spell(SPELL_FIREBALL_LAND);                   // the WP's own terms
 *                            Track(ref.Handle());
 *                        Presets: Avoid(units) AvoidUnits / Avoid(points) AvoidPoints, Prefer(points) PreferPoints
 *                        (an enterable spot names its Zone's mechanic id), Edge (spec.edge), Away (spec.away).
 *   P6  Feast            the boss eats for stacks (the Idol's Devour, Glutton's Feeding): PickFood (pure) picks the
 *                        meal; Feast::Begin walks the boss to it (FeastHow::BossWalks) or pulls the food in
 *                        (FeastHow::FoodPulled, MovePoint on the food); within reachYd it eats for mealMs; then the
 *                        meal: `healPct` of his maximum health, one `stackSpell` cast on himself (triggered) below the
 *                        cap, onMeal (the WP consumes the food: kill, despawn, the corpse's ability). Feast never
 *                        stops the boss's melee or other timers: the WP pauses what it must while Active().
 *   P8  PreHeal          the pre-heal on an emote (Glutton's Bite, the Idol's Belch): a HealUntilEntry for the emote's
 *                        aura in the owner's descriptor (once per aura): bots heal a carrier of that aura on to `pct`.
 *                        The WP puts the aura on the target at the emote and takes it off at the hit.
 *   P9  Climb            KT-RFD's (RazorfenDownsClimb.h): The Long Cold's Cast Down.
 *
 * P1 wiring note (a cast bar with a kick; every boss but Glutton): no helper here. Hold one DungeonKit::BarLatch per
 * caster (src/Kit/DungeonKitBarLatch.h, its header shows the four call sites: Check every tick before the gate, Busy
 * before any other cast, OnSpellCast / OnSpellFailed from the AI hooks, Cancel on evade, Reset at death) and put
 * one BossMechanics::InterruptEntry(casterEntry, spellId, priority) per kickable bar in the boss's descriptor
 * (d.interrupts), so bots kick it. Only a cast worth stopping gets an entry (user rule); the RFK Halmgar and Charlga
 * files are the precedent.
 *
 * Lambdas kept by these helpers capture guids only, never a Unit*.
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_KIT_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_KIT_H

#include "BossMechanics.h"
#include "Define.h"
#include "MechanicRegistry.h"
#include "ObjectGuid.h"
#include "Position.h"
#include "RazorfenDownsClimb.h"
#include "RazorfenDownsKitLogic.h"
#include "RazorfenDownsRework.h"
#include <functional>
#include <optional>
#include <string>
#include <vector>

class Creature;
class Unit;

namespace RazorfenDownsKit
{
    // ----------------------------------------------------------------------------------------------------------------
    // P3: the carried drop
    // ----------------------------------------------------------------------------------------------------------------
    struct CarriedDropSpec
    {
        float radiusYd = 5.f;
        uint32 carryMs = 3000;                          // the circle rides the carrier this long
        std::optional<RazorfenDownsRework::Arena> room; // the drop rule's room (its polygons' first region)
        bool edge = false;                              // Edge: toward the room's rim
        bool away = false;                              // Away: a tie-breaker away from the group
        float maxRangeYd = 0.f;                         // from the owner; 0 = no limit
        std::vector<BossMechanics::DropSpotRule::Circle> avoid;
        std::vector<BossMechanics::DropSpotRule::Circle> prefer;
        std::optional<BossMechanics::SpotBounds> bounds;    // hard bounds (rule 14): FloorBounds(slot)
        BossMechanics::Color color = BossMechanics::Color::Red;
        uint32 tag = 0;                                 // the WP's drill tag (0: none)
    };

    // Avoid(units): a circle of `radiusYd` round each living unit (a null or dead one is skipped).
    void AvoidUnits(CarriedDropSpec& spec, std::vector<Unit*> const& units, float radiusYd);
    void AvoidPoints(CarriedDropSpec& spec, std::vector<Position> const& points, float radiusYd);
    // Prefer(points): `enterable` the mechanic id of a Zone on the spot the carrier may step into (0: land beside).
    void PreferPoints(CarriedDropSpec& spec, std::vector<Position> const& points, float radiusYd,
        uint32 enterable = 0);

    // The spec's DropSpotRule (room, edge, away, max range, avoid, prefer, bounds).
    BossMechanics::DropSpotRule DropRule(CarriedDropSpec const& spec);

    // The carried circle: Mechanic::Circle anchored on `carrier` for carryMs with DropRule, the bounds, the color and
    // the tag. An invalid ref when the owner or carrier is missing.
    BossMechanics::MechanicRef CarriedDrop(Unit* owner, Unit* carrier, CarriedDropSpec const& spec);

    // ----------------------------------------------------------------------------------------------------------------
    // P6: the feast
    // ----------------------------------------------------------------------------------------------------------------
    uint32 constexpr kFeastPointId = 47201;     // the MovePoint id of a feast's walk (MovementInform)

    enum class FeastHow : uint8
    {
        BossWalks,      // the boss walks to the food (MovePoint)
        FoodPulled,     // the food is moved to the boss (MovePoint on the food creature)
    };

    struct FeastSpec
    {
        FeastTuning tuning;
        FeastHow how = FeastHow::BossWalks;
        uint32 stackSpell = 0;              // cast on the boss (triggered) at each meal below the cap; 0: none
        std::string logPrefix = "rfd feast";
        // Capture guids only.
        std::function<void(Creature* boss, Creature* food)> onStart;    // Begin
        std::function<void(Creature* boss, Creature* food)> onArrive;   // the eating starts
        std::function<void(Creature* boss, Creature* food)> onMeal;     // after the heal and the stack
        std::function<void(Creature* boss, ObjectGuid food)> onFail;    // the food vanished or the walk timed out
    };

    class Feast
    {
    public:
        // Starts a meal on `food` (false: no boss or food, or a meal already running). The stacks carry over meals
        // until ResetStacks (the WP's reset).
        bool Begin(Creature* boss, Creature* food, FeastSpec const& spec);
        void Update(Creature* boss, uint32 diff);
        // Ends the meal now (no heal, no stack). The boss's movement is the WP's.
        void Stop();

        bool Active() const { return _clock.Active(); }
        bool Eating() const { return _clock.Phase() == FeastPhase::Eating; }
        ObjectGuid Food() const { return _food; }
        uint32 Stacks() const { return _stacks.Stacks(); }
        void ResetStacks() { _stacks.Reset(); }

    private:
        void Fail(Creature* boss, char const* why);

        FeastSpec _spec;
        FeastClock _clock;
        FeastStacks _stacks;
        ObjectGuid _food;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // P8: the pre-heal on an emote
    // ----------------------------------------------------------------------------------------------------------------
    // A HealUntilEntry for `emoteAura` in `owner`'s descriptor (replaces an earlier one for the same aura).
    void PreHeal(Unit* owner, uint32 emoteAura, float pct = 95.f);
    void ClearPreHeal(Unit* owner, uint32 emoteAura);
}

#endif
