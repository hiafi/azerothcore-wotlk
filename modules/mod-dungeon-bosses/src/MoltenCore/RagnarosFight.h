/*
 * mod-dungeon-bosses, Molten Core D10: Ragnaros's hooks (engine side) for the hard mode package D10H, the seven
 * runes (ragnaros_hard_mode.cpp; HANDOFF 3.2 item 5, 3.7 D10H, 3.11; docs/dungeons/molten-core-ragnaros-rework.md
 * "Hard mode"). WP-S0 wrote the stub, D10 filled it; D10 owns the RagnarosFight half (its implementation and the
 * registry live in boss_ragnaros_rework.cpp), D10H the SevenRunesPackage half. D10H never edits
 * boss_ragnaros_rework.cpp: everything it needs is a hook or a fight call below; a missing one is a request in its
 * report. Pure rules and numbers: RagnarosLogic.h (D10) and SevenRunesLogic.h (D10H).
 *
 *   RagnarosFight      what D10's AI offers during one pull (passed to every hook). From anywhere (an add's AI,
 *                      `.dbtest mc runes`): McRagnaros::FindRagnarosFight(map), nullptr between pulls.
 *   SevenRunesPackage  D10H's per-pull object. D10H registers a factory once, from its AddSC_:
 *                          McRagnaros::RegisterSevenRunes(
 *                              [](McRagnaros::RagnarosFight& fight) { return std::make_unique<X>(fight); });
 *
 * Arming (HANDOFF 3.11, "Ragnaros's latch"). The instance latches the held brands when his slot goes IN_PROGRESS;
 * MoltenCoreRework::IsHardModePull is true when all seven are in the latch, on heroic. The raid frame reads it at the
 * pull (RaidBossAI::HardMode()) and lights the loot bit; D10 then asks for one package (none registered: the plain
 * heroic, one warning line). The seven brands fire through the whole heroic fight as for any raid that holds them
 * (KT-MC's director); the package adds what follows it.
 *
 * The rise. The blow that would kill him in a hard mode pull does not: D10's DamageTaken asks OnFatalBlow, and while it
 * returns true he keeps 1 health. D10H starts the phase from there: StopStages, then its own second bar (150,000 health
 * per player), the runes and the Living Flame. His death in the phase is an ordinary death (OnKill: loot, embers, the
 * brand chest; the kill slot by the instance).
 *
 * Order. Pull: the slot goes IN_PROGRESS (the instance latches), the frame's count, health and pull line, D10's OnPull
 * (OnEngage last in it), then the brand director begins: Brands() has no fight yet in OnEngage, so talk to it from
 * OnUpdate. Every update: D10's fight, then OnUpdate. OnFatalBlow runs inside the damage hook: note the blow and act in
 * the next OnUpdate, never there (StopStages, Summon and SetBar included). While he is under the lava no blow kills him
 * and OnFatalBlow is not asked. End: the brand director stops, D10's own things go, OnEnd, then the frame strips the
 * auras and takes every summon away.
 *
 * Threads: one map's thread only. The factory is set at load.
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_RAGNAROS_FIGHT_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_RAGNAROS_FIGHT_H

#include "BossMechanics.h"
#include "Define.h"
#include "Position.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class Creature;
class Map;
class Player;
class Unit;

namespace DungeonKit
{
    class RaidBossAI;
}

namespace MoltenCoreKit
{
    class BrandDirector;
}

namespace McRagnaros
{
    class SevenRunesPackage;

    // ----------------------------------------------------------------------------------------------------------------
    // D10's half: the fight
    // ----------------------------------------------------------------------------------------------------------------
    class RagnarosFight
    {
    public:
        virtual ~RagnarosFight() = default;

        virtual Creature* Ragnaros() = 0;
        // The raid frame: InFight, Heroic, HardMode, FightMs, Held, Clamped, Targets, ApplyAddHealth, LootChest.
        virtual DungeonKit::RaidBossAI& Frame() = 0;
        // This pull's package (nullptr: none).
        virtual SevenRunesPackage* Package() = 0;
        // The seven carried brands (Brands.h: BeginTurning, StopCarried).
        virtual MoltenCoreKit::BrandDirector& Brands() = 0;

        // Alive, not a game master, in his room, the tank included: the picks' pool.
        virtual std::vector<Player*> FightPlayers() = 0;

        // Sulfuras in the floor after a Smash: where, and for how long yet (nullopt: not in the floor). Kress's pool is
        // turned on him when it is laid inside this circle.
        struct Hammer
        {
            Position at;
            float radius = 0.f;
            uint32 leftMs = 0;
        };
        virtual std::optional<Hammer> HammerInFloor() const = 0;
        // The next Smash's landing on the fight's clock (Frame().FightMs()).
        virtual uint32 NextSmashAtMs() const = 0;

        // The phase starts: no more Splitting Blow, Magma Trap, Engulfing Flames or Seeds; the Sons, the traps and the
        // Molten Elementals go, a meteor left burns out. Smash, Wrath, Hand, Burning Wound and Magma Blast go on.
        virtual void StopStages(char const* why) = 0;
        virtual bool StagesStopped() const = 0;
        // 1 to 3; an intermission still belongs to the stage before it.
        virtual uint32 Stage() const = 0;
        // Under the lava (an intermission): not attackable.
        virtual bool Submerged() const = 0;
        // A new bar, full: `healthPerPlayer` x the clamped held count x the test scale.
        virtual void SetBar(uint32 healthPerPlayer) = 0;

        // A unit for the package, despawned with the fight (`despawnMs` 0: until then).
        virtual Creature* Summon(uint32 entry, Position const& at, uint32 despawnMs = 0, bool zoneInCombat = true) = 0;
        // A registry handle ended with the fight.
        virtual void Track(BossMechanics::MechanicHandle handle) = 0;
        // Sets his descriptor again now (DescribeExtra runs again).
        virtual void RefreshDescriptor() = 0;
        // One INFO line "mc ragnaros <mechanic> hp=<pct> t=<s> <detail>".
        virtual void Log(char const* mechanic, std::string const& detail = {}) = 0;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // D10H's half: the package. Every hook has a do-nothing default (the plain heroic fight).
    // ----------------------------------------------------------------------------------------------------------------
    class SevenRunesPackage
    {
    public:
        virtual ~SevenRunesPackage() = default;

        // After D10's engage.
        virtual void OnEngage(RagnarosFight& /*fight*/) { }
        // Every update in the fight, after D10's own.
        virtual void OnUpdate(RagnarosFight& /*fight*/, uint32 /*diff*/) { }
        // A blow at or over his health. True: he keeps 1 health and does not die (the heroic bar is spent: the rise).
        // False: he dies of it (the phase's bar is spent).
        virtual bool OnFatalBlow(RagnarosFight& /*fight*/, Unit* /*attacker*/) { return false; }
        // A Smash landed: Kress holds its turn for this, and fires 1 s later.
        virtual void OnSmashLanded(RagnarosFight& /*fight*/, RagnarosFight::Hammer const& /*hammer*/) { }
        // A unit of the fight died, his own or the package's.
        virtual void OnAddDied(RagnarosFight& /*fight*/, Creature* /*add*/, Unit* /*killer*/) { }
        // Extra entries for the bots' boss data.
        virtual void DescribeExtra(RagnarosFight& /*fight*/, BossMechanics::Descriptor& /*d*/) { }
        // The fight ends: his death (`won`), a wipe, an evade or a reset. Undo everything here.
        virtual void OnEnd(RagnarosFight& /*fight*/, bool /*won*/) { }
        // One line for `.dbtest mc runes state`.
        virtual std::string Describe() const { return {}; }
    };

    using SevenRunesFactory = std::function<std::unique_ptr<SevenRunesPackage>(RagnarosFight& fight)>;

    // D10H, once from its AddSC_ (a second call replaces the first; any AddSC_ order).
    void RegisterSevenRunes(SevenRunesFactory factory);
    bool SevenRunesRegistered();
    // D10, at a hard mode pull (nullptr: none registered).
    std::unique_ptr<SevenRunesPackage> CreateSevenRunes(RagnarosFight& fight);
    // The fight on `map` (nullptr between pulls or off map 409).
    RagnarosFight* FindRagnarosFight(Map* map);
}

#endif
