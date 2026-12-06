/*
 * mod-dungeon-bosses, Zul'Gurub D4: High Priest Thekal's hard mode hooks (engine side). WP-D4 owns this file (the
 * Scarlet Monastery ThalnosFight.h pattern).
 *
 * The hard mode, Tigers (WP-D4H, heroic only; SPEC "Hard mode", rulings 86, 95-97; HANDOFF section 3.7.4, rule 32),
 * fights on D4's AI, boss_thekal_rework, without editing it. Three interfaces:
 *
 *   ThekalHardMode      D4H's per-pull object. D4H registers a factory once, from AddSC_zg_thekal_hard_mode:
 *                           ZgThekal::RegisterThekalHardMode([](Creature*) { return std::make_unique<X>(); });
 *                       On every pull the raid frame calls a hard mode pull (heroic, the offering latched: HardMode()),
 *                       D4 asks the factory for one and calls its hooks; on any other pull none is made (a hard mode
 *                       pull with no factory runs the plain heroic and logs a warning).
 *   ThekalFight         what D4's AI offers the hard mode during the pull (passed to every hook).
 *   ThekalIdleHook      D4H, out of combat: called every AI tick while he is alive and not engaged (the altar's lit
 *                       look on him, if D4H wants one). Registered once with RegisterThekalIdleHook.
 *
 * What D4 does on a hard mode pull: phase 1 is the heroic's (ruling 97) on the health HealthPerPlayer returns (70,000,
 * 57,000 and 66,000: an exception to "hard mode at least heroic", ruling 98); the frame sets the loot bit and logs
 * hardmode=1. When all three lie dead together D4 calls OnAllDown: true hands phase 2 to the hard mode (D4 does not
 * raise the tiger, does not kill the zealots, and runs none of its tiger kit; the oath book is closed). From then on
 * a lethal hit on any of the three goes to OnLethal first (the tigers' oath), and D4's beats call OnBeat / OnUpdate.
 *
 * Hook order: OnEngage after D4's own pull work (health set, descriptor set, parks registered). HealthPerPlayer is
 * read at the pull for each member (0: D4's heroic value). OnAllDown once, when the third member falls. OnLethal from
 * DamageTaken of any member after OnAllDown returned true (true: handled; D4 lets the damage through otherwise).
 * OnBeat every second in combat after D4's beat; OnUpdate every AI tick after D4's. ConfigureDescriptor before D4's
 * descriptor is set and on every RefreshDescriptor. OnSummoned for every unit Thekal summons. OnEnd from D4's end of
 * the fight (kill, wipe, evade, reset; `died` on the kill), before the frame despawns the summons: undo every change
 * made here (displays, auras, flags on the three). D4 then resets the zealots (a respawn when dead) and cancels every
 * handle passed to Track; units passed to TrackSummon are despawned.
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_THEKAL_FIGHT_H
#define MOD_DUNGEON_BOSSES_ZG_THEKAL_FIGHT_H

#include "BossMechanics.h"
#include "Define.h"
#include "ThekalLogic.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

class Creature;
class Player;
class Unit;
class WorldObject;

namespace ZgThekal
{
    class ThekalHardMode;

    // The mechanics D4 fires on demand (FireNow; `.dbtest zg thekal fire <name>`).
    enum class Kit : uint8
    {
        Blessing,       // TK3 on the next member in turn
        Bladestorm,     // TK4 (Thekal, phase 1)
        Prayer,         // TK5 (Lor'Khan, phase 1)
        Shadowstrike,   // TK6 (Zath, phase 1)
        Smite,          // TK7
        GreatHeal,      // TK8
        Cleave,         // TK9
        Silence,        // TK9
        Pounce,         // TK11 (phase 2)
        ForcePunch,     // TK12
        Roar,           // TK13
        Guardians,      // a Guardian pack
        Maul,           // TK16 (heroic)
        SpiritLorkhan,  // TK17 Lor'Khan's spirit with the Prayer on Thekal
        SpiritZath,     // TK17 Zath's spirit with Shadowstrike
        Count
    };

    inline constexpr char const* kKitNames[] = { "blessing", "bladestorm", "prayer", "shadowstrike", "smite",
        "greatheal", "cleave", "silence", "pounce", "punch", "roar", "guardians", "maul", "spiritlorkhan",
        "spiritzath" };
    static_assert(sizeof(kKitNames) / sizeof(kKitNames[0]) == size_t(Kit::Count), "a name for every Kit");

    // D4's AI, as the hard mode sees it during one pull.
    class ThekalFight
    {
    public:
        virtual ~ThekalFight() = default;

        virtual Creature* Thekal() = 0;
        // The member's body (Thekal, or the zealot by its instance slot), alive or dead; nullptr when not on the map.
        virtual Creature* Body(Member m) = 0;
        virtual bool Heroic() const = 0;
        // The pull's hard mode object (nullptr on a pull without it, or out of combat).
        virtual ThekalHardMode* ActiveHardMode() = 0;
        // ms since the pull (the raid frame's clock).
        virtual uint32 FightMs() const = 0;
        // The held count (unclamped) and 1 per k of it, clamped 10-40 (rule 11).
        virtual uint32 Held() const = 0;
        virtual uint32 Targets(uint32 perK) const = 0;
        // The players of the fight: alive, not game masters, in the hall (rule 14).
        virtual std::vector<Player*> FightPlayers() = 0;
        // 1: the three; 2: the rise to the tiger; 3: the tiger (or the hard mode's phase 2).
        virtual uint8 Phase() const = 0;
        virtual OathBook const& Oath() const = 0;

        // ---- bodies ----
        // Max health = perPlayer x the clamped held count x the test scale, at `pct` percent (100: full).
        virtual void SetBodyHealth(Creature* body, uint32 perPlayer, float pct) = 0;
        // A member's "lies dead" look and state (unselectable, passive, kneeling) or its return to the fight.
        virtual void LayDown(Creature* body) = 0;
        virtual void StandUp(Creature* body, uint32 health) = 0;

        // ---- the kit ----
        // Fires one of D4's mechanics now; `forced`: that player as the (first) target. False when refused.
        virtual bool FireNow(Kit mechanic, Player* forced) = 0;
        // A registry handle cancelled with the attempt.
        virtual void Track(BossMechanics::MechanicHandle handle) = 0;
        // A unit of the attempt not summoned by Thekal: despawned at the attempt's end.
        virtual void TrackSummon(Creature* summon) = 0;
        // Re-sets his descriptor now (ConfigureDescriptor runs again).
        virtual void RefreshDescriptor() = 0;
        // A creature_text line of `speaker` (Thekal's ZgThekal::TextsThekal, a zealot's TextsZealot).
        virtual void Say(Creature* speaker, uint8 group, WorldObject const* target = nullptr) = 0;
        // One INFO line "zg thekal <mechanic> <detail>" in module.dungeonbosses.
        virtual void FightLog(char const* mechanic, std::string const& detail = {}) = 0;
    };

    // D4H's hard mode for one pull. Every hook has a do-nothing default.
    class ThekalHardMode
    {
    public:
        virtual ~ThekalHardMode() = default;

        virtual void OnEngage(ThekalFight& /*fight*/) { }
        // Phase 1 health per player for member `m` (0: D4's heroic value).
        virtual uint32 HealthPerPlayer(ThekalFight const& /*fight*/, Member /*m*/) const { return 0; }
        // All three lie dead together: true takes phase 2 (D4 raises no tiger and runs none of its tiger kit).
        virtual bool OnAllDown(ThekalFight& /*fight*/) { return false; }
        // A lethal hit on member `m` after OnAllDown returned true. True: handled (D4 lets the damage through when
        // false: that member dies for real).
        virtual bool OnLethal(ThekalFight& /*fight*/, Member /*m*/, Creature* /*body*/, uint32& /*damage*/)
        {
            return false;
        }
        virtual void OnBeat(ThekalFight& /*fight*/) { }
        virtual void OnUpdate(ThekalFight& /*fight*/, uint32 /*diff*/) { }
        virtual void OnSummoned(ThekalFight& /*fight*/, Creature* /*summon*/) { }
        virtual void ConfigureDescriptor(ThekalFight& /*fight*/, BossMechanics::Descriptor& /*d*/) { }
        virtual void OnEnd(ThekalFight& /*fight*/, bool /*died*/) { }
    };

    using ThekalHardModeFactory = std::function<std::unique_ptr<ThekalHardMode>(Creature* boss)>;
    using ThekalIdleHook = std::function<void(Creature* boss)>;

    // D4H, from its AddSC_ function (once; a second call replaces the first).
    void RegisterThekalHardMode(ThekalHardModeFactory factory);
    void RegisterThekalIdleHook(ThekalIdleHook hook);
    // D4: the branch exists (a factory is registered).
    bool HasThekalHardMode();
    // D4, at a hard mode pull: nullptr when nothing is registered.
    std::unique_ptr<ThekalHardMode> CreateThekalHardMode(Creature* boss);
}

#endif
