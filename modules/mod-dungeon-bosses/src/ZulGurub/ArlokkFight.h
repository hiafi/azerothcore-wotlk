/*
 * mod-dungeon-bosses, Zul'Gurub D5: High Priestess Arlokk's hard mode hooks (engine side). WP-D5 owns this file (the
 * Scarlet Monastery ThalnosFight.h pattern, HANDOFF section 3.5 rule 32; D2's VenoxisFight.h shape).
 *
 * The hard mode, Bethekk (WP-D5H, heroic only; SPEC "Hard mode", AR13-AR17, rulings 104, 106-108; HANDOFF section
 * 3.7.5), fights on D5's AI, boss_arlokk_rework, without editing it. Two interfaces:
 *
 *   ArlokkHardMode    D5H's per-pull object. D5H registers a factory once, from AddSC_zg_arlokk_hard_mode:
 *                         ZgArlokk::RegisterArlokkHardMode([](Creature*) { return std::make_unique<X>(); },
 *                             ZgArlokkHardMode::kHealthPerPlayer);
 *                     The health per player is read by the raid frame before the pull's object exists (HealthPerPlayer
 *                     runs inside the frame's pull), so it is registered beside the factory. On every pull the frame
 *                     calls a hard mode (heroic, the offering latched: RaidBossAI::HardMode()), D5 asks the factory for
 *                     one and calls its hooks; on any other pull none is made (a latched pull with no factory runs the
 *                     plain heroic and logs a warning).
 *   ArlokkFight       what D5's AI offers the hard mode during the pull (passed to every hook).
 *
 * What D5 does on a hard mode pull: the frame's pull line (hardmode=1), the loot bit and the kill slot (the instance);
 * the heroic kit (phase 1 is "everything in the heroic", ruling 106); the hard enrage at the hook's EnrageMs (8:00 for
 * D5H); the burst at the hook's BurstPct (50%). The hooks for phase 1 and 2:
 *
 *   - the endless pack (ruling 106): OwnsPack() true and D5 summons no cycle pack; D5H calls SpawnProwler on its own
 *     10 s clock (the hunt included). ScreenThroughHunt() true keeps the screen ring on the Mark through the hunt and
 *     takes its holders out of the search (BM-Z2 ExceptScreens).
 *   - every prowler's death: OnProwlerDied after D5's own burst (D5H's 5% to the whole raid).
 *   - phase 2, Bethekk (ruling 104): D5 does NOT end the fight at zero on its own: the frame's death is the engine's,
 *     so the phase change is D5H's lethal intercept in OnDamageTaken (clamp the damage, then SuspendKit(true),
 *     EndHunt, DespawnPack(false), ClearMarks and its own Bethekk). With the kit suspended D5 starts no beat (no Mark,
 *     screen, pack, Pain, Gouge, leap, vanish or strike); the gongs, the arena and the frame keep running. The kill is
 *     D5H's too (the frame's OnKill and loot run when Arlokk herself dies).
 *
 * Hook order: OnEngage after D5's own pull (descriptor, gongs, the first cycle). OnUpdate every AI tick in combat after
 * D5's beats; OnBeat on the frame's 1 s beat after D5's. OnCycleStart after D5 has marked and screened a cycle.
 * OnVanish after she hid (and the clones); OnStrike after a strike resolved and before the next cycle starts.
 * OnDamageTaken from DamageTaken after D5's own hidden-boss rule. ConfigureDescriptor before D5's descriptor is set at
 * the pull and on every RefreshDescriptor. OnSummoned for every unit she summons. OnEnd from D5's OnFightEnd (death,
 * evade, reset; `died` on the kill), before D5 cancels its handles and the frame despawns the summons: undo every
 * change made to her here.
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_ARLOKK_FIGHT_H
#define MOD_DUNGEON_BOSSES_ZG_ARLOKK_FIGHT_H

#include "ArlokkLogic.h"
#include "BossMechanics.h"
#include "Define.h"
#include "ObjectGuid.h"
#include "Position.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

class Creature;
class Player;
class Unit;
class WorldObject;

namespace ZgArlokk
{
    class ArlokkHardMode;

    // D5's AI, as the hard mode sees it during one pull.
    class ArlokkFight
    {
    public:
        virtual ~ArlokkFight() = default;

        virtual Creature* Arlokk() = 0;
        virtual bool Heroic() const = 0;
        // The pull's hard mode object (nullptr on a pull without it, or out of combat): D5H's `.dbtest zg arlokkhm`
        // reaches it through her AI (dynamic_cast<ZgArlokk::ArlokkFight*>(boss->AI())).
        virtual ArlokkHardMode* ActiveHardMode() = 0;
        // ms since the pull (the frame's clock).
        virtual uint32 FightMs() const = 0;
        // The frame's held count and 1 per k of it (rule 11).
        virtual uint32 Held() const = 0;
        virtual uint32 Targets(uint32 perK) const = 0;
        // The cycle (0 at the pull), the ms into it, the phase, and whether she has been found this hunt.
        virtual uint32 Cycle() const = 0;
        virtual uint32 CycleMs() const = 0;
        virtual Phase CurrentPhase() const = 0;
        virtual bool Found() const = 0;
        // Rule 14: alive, not game masters, on the plaza's floor.
        virtual std::vector<Player*> FightPlayers() = 0;
        // This cycle's Marks (AR1) and the live prowlers.
        virtual std::vector<ObjectGuid> Marks() const = 0;
        virtual std::vector<ObjectGuid> Prowlers() const = 0;

        // ---- the kit ----
        // One Zulian Prowler (15,000 at the test scale) from the next side's entry point, hidden, hunting a Mark.
        virtual Creature* SpawnProwler(char const* why) = 0;
        // Every live prowler dies (`burst`: with its heroic Shadow Burst) or despawns. Returns how many.
        virtual uint32 DespawnPack(bool burst, char const* why) = 0;
        // Ends a hunt now: she is shown and back in troll form, the clones go, the search and the strike's shapes are
        // cancelled, no strike lands. A no-op outside a hunt.
        virtual void EndHunt(char const* why) = 0;
        // No new D5 beat while suspended (the cycle's Mark, screen, pack, Pain, Gouge, leaps, vanish, strike); a
        // resumed kit starts a fresh cycle at once.
        virtual void SuspendKit(bool suspend, char const* why) = 0;
        virtual bool KitSuspended() const = 0;
        // Takes every Mark of Arlokk off (the players stay alive and unmarked until the next cycle).
        virtual void ClearMarks(char const* why) = 0;
        // A registry handle cancelled with the attempt.
        virtual void Track(BossMechanics::MechanicHandle handle) = 0;
        // A unit of the attempt not summoned by her: despawned with the attempt.
        virtual void TrackSummon(Creature* summon) = 0;
        // The plaza's bot bounds (its outline with the floor's z band).
        virtual BossMechanics::SpotBounds const& PlazaBounds() const = 0;
        // Re-sets her descriptor now (ConfigureDescriptor runs again).
        virtual void RefreshDescriptor() = 0;
        // Her creature_text line `group` (Texts; D5H's own groups after kLastText), aimed at `target` when given.
        virtual void Say(uint8 group, WorldObject const* target = nullptr) = 0;
        // One INFO line "zg arlokk <mechanic> <detail>" in module.dungeonbosses.
        virtual void Log(char const* mechanic, std::string const& detail = {}) = 0;
    };

    // D5H's hard mode for one pull. Every hook has a do-nothing default.
    class ArlokkHardMode
    {
    public:
        virtual ~ArlokkHardMode() = default;

        virtual void OnEngage(ArlokkFight& /*fight*/) { }
        virtual void OnUpdate(ArlokkFight& /*fight*/, uint32 /*diff*/) { }
        virtual void OnBeat(ArlokkFight& /*fight*/) { }
        virtual void OnCycleStart(ArlokkFight& /*fight*/, uint32 /*cycle*/) { }
        virtual void OnVanish(ArlokkFight& /*fight*/) { }
        virtual void OnStrike(ArlokkFight& /*fight*/, Strike /*strike*/, bool /*found*/) { }
        // From DamageTaken: phase 2 clamps a lethal hit here.
        virtual void OnDamageTaken(ArlokkFight& /*fight*/, Unit* /*attacker*/, uint32& /*damage*/) { }
        virtual void OnSummoned(ArlokkFight& /*fight*/, Creature* /*summon*/) { }
        // After D5's own Shadow Burst (heroic) was set at `at`.
        virtual void OnProwlerDied(ArlokkFight& /*fight*/, Creature* /*prowler*/, Position const& /*at*/) { }
        // Ruling 106: the endless pack is the hard mode's (D5 summons no cycle pack).
        virtual bool OwnsPack(ArlokkFight const& /*fight*/) const { return false; }
        // The screen stays on the Mark through the hunt; its holders do not search.
        virtual bool ScreenThroughHunt(ArlokkFight const& /*fight*/) const { return false; }
        // AR12: the burst's percent (SPEC: 50% on hard mode).
        virtual float BurstPct(ArlokkFight const& /*fight*/) const { return Tune::kBurstPct; }
        // AR18: the hard enrage's time (ms after the pull; SPEC: 8:00 on hard mode).
        virtual uint32 EnrageMs(ArlokkFight const& /*fight*/) const { return Tune::kEnrageMs; }
        virtual void ConfigureDescriptor(ArlokkFight& /*fight*/, BossMechanics::Descriptor& /*d*/) { }
        // Death (`died`), evade or reset. Undo every change made to her here.
        virtual void OnEnd(ArlokkFight& /*fight*/, bool /*died*/) { }
        // One line for `.dbtest zg arlokk state`.
        virtual std::string StateLine() const { return {}; }
    };

    using ArlokkHardModeFactory = std::function<std::unique_ptr<ArlokkHardMode>(Creature* boss)>;

    // D5H, from its AddSC_ function (once; a second call replaces the first). `healthPerPlayer`: the hard mode's
    // health per player at the pull (0: the heroic's).
    void RegisterArlokkHardMode(ArlokkHardModeFactory factory, uint32 healthPerPlayer);
    // D5: a factory is registered.
    bool HasArlokkHardMode();
    // D5, at the pull of a hard mode fight: its health per player (0 when nothing is registered).
    uint32 ArlokkHardModeHealthPerPlayer();
    // D5, at a hard mode pull: nullptr when nothing is registered.
    std::unique_ptr<ArlokkHardMode> CreateArlokkHardMode(Creature* boss);
}

#endif
