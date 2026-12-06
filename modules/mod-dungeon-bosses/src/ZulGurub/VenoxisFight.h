/*
 * mod-dungeon-bosses, Zul'Gurub D2: High Priest Venoxis's hard mode hooks (engine side). WP-D2 owns this file (the
 * Scarlet Monastery ThalnosFight.h pattern, HANDOFF section 3.5 rule 32).
 *
 * The hard mode, Serenity (WP-D2H, heroic only; SPEC "Hard mode", VX11-VX13, rulings 55-60; HANDOFF section 3.7.2),
 * fights on D2's AI, boss_venoxis_rework, without editing it. Two interfaces:
 *
 *   VenoxisHardMode   D2H's per-pull object. D2H registers a factory once, from AddSC_zg_venoxis_hard_mode:
 *                         ZgVenoxis::RegisterVenoxisHardMode([](Creature*) { return std::make_unique<X>(); },
 *                             ZgVenoxisHardMode::kHealthPerPlayer);
 *                     The health per player is read by the raid frame before the pull's object exists (HealthPerPlayer
 *                     runs inside the frame's pull), so it is registered beside the factory. On every pull the frame
 *                     calls a hard mode (heroic, the offering latched: RaidBossAI::HardMode()), D2 asks the factory for
 *                     one and calls its hooks; on any other pull none is made (a latched pull with no factory runs the
 *                     plain heroic and logs a warning).
 *   VenoxisFight      what D2's AI offers the hard mode during the pull (passed to every hook).
 *
 * What D2 does on a hard mode pull: the frame's pull line (hardmode=1), the loot bit and the kill slot (the instance);
 * the heroic kit (the heroic's seven mechanics, ruling 55: "the heroic at hard mode health"); the hard enrage at the
 * hook's EnrageMs (8:30 for D2H). D2 does NOT end the fight at zero on its own: the frame's death is the engine's, so
 * the Molt (VX11) is D2H's lethal intercept in OnDamageTaken (clamp the damage, run the Molt, raise him to 40%).
 *
 * Hook order: OnEngage after D2's own pull (timers, descriptor, cobras). OnUpdate every AI tick in combat after D2's
 * beats; OnBeat on the frame's 1 s beat after D2's. OnSnake once at the change (30%), after D2's own change.
 * OnDamageTaken from DamageTaken (the Molt). ConfigureDescriptor before D2's descriptor is set at the pull and on every
 * RefreshDescriptor. OnSummoned for every unit he summons. OnEnd from D2's OnFightEnd (death, evade, reset; `died` on
 * the kill), before D2 cancels its handles and the frame despawns the summons: undo every change made to him here.
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_VENOXIS_FIGHT_H
#define MOD_DUNGEON_BOSSES_ZG_VENOXIS_FIGHT_H

#include "BossMechanics.h"
#include "Define.h"
#include "ObjectGuid.h"
#include "Position.h"
#include "VenoxisLogic.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class Creature;
class Player;
class Unit;
class WorldObject;

namespace ZgVenoxis
{
    class VenoxisHardMode;

    // A cloud or pool on the floor (VX4, VX8, VX10; D2H's acid pools). Ids are D2's own (stable for the fight).
    struct CloudView
    {
        uint32 id = 0;
        Position at;
        float radius = Tune::kCloudRadiusYd;
        bool pool = false;              // a Caustic Fire pool, a spill or a hard mode pool (not a priest's cloud)
        uint32 bornMs = 0;              // FightMs() when it went live
        ObjectGuid stalker;             // its look (NPC_GROUND wearing SPELL_POISON_CLOUD_LOOK)
    };

    // D2's AI, as the hard mode sees it during one pull.
    class VenoxisFight
    {
    public:
        virtual ~VenoxisFight() = default;

        virtual Creature* Venoxis() = 0;
        virtual bool Heroic() const = 0;
        // The pull's hard mode object (nullptr on a pull without it, or out of combat): D2H's `.dbtest zg venoxishm`
        // reaches it through his AI (dynamic_cast<ZgVenoxis::VenoxisFight*>(boss->AI())).
        virtual VenoxisHardMode* ActiveHardMode() = 0;
        // ms since the pull (the frame's clock).
        virtual uint32 FightMs() const = 0;
        // The frame's held count and 1 per k of it (rule 11).
        virtual uint32 Held() const = 0;
        virtual uint32 Targets(uint32 perK) const = 0;
        virtual Phase CurrentPhase() const = 0;
        // Rule 14: alive, not game masters, within Tune::kFightRangeYd of him and on his floor.
        virtual std::vector<Player*> FightPlayers() = 0;

        // ---- VX1 Venom (every stack is his: one aura per player) ----
        virtual uint32 VenomOf(Unit const* target) const = 0;
        // Adds `delta` stacks (negative removes; capped at Tune::kVenomMaxStacks). Returns the new count.
        virtual uint32 AddVenom(Unit* target, int32 delta, char const* why) = 0;
        // Removes every stack; returns how many went.
        virtual uint32 ClearVenom(Unit* target, char const* why) = 0;

        // ---- clouds and pools (one registry ZoneSet: 10% and 1 Venom a second inside) ----
        virtual std::vector<CloudView> Clouds() const = 0;
        // A cloud live now at `at` (no nudge, no marker); `pool` marks a pool. Returns its id (0: refused).
        virtual uint32 AddCloud(Position const& at, float radius, bool pool, char const* why) = 0;
        // D2H's growth (rule 26: the caller caps it): the circle is replaced at the new radius (same id, same look).
        virtual bool ResizeCloud(uint32 cloudId, float radius) = 0;
        virtual bool RemoveCloud(uint32 cloudId, char const* why) = 0;
        // Every cloud a circle of `radius` at `at` touches is burned away (heroic: Consecrated ground where each was).
        // Returns how many.
        virtual uint32 BurnCloudsTouching(Position const& at, float radius, char const* why) = 0;

        // ---- the kit ----
        // Heals him `maxPct` of his maximum health times the share of the raid inside (VX3's rule; D2H's Blessing).
        virtual uint32 HealByShare(float maxPct, uint32 inside, char const* why) = 0;
        // `count` Parasitic Serpents (15,000 each at the test scale) near `at`, on the off tank first (rule 17).
        virtual void SummonSerpents(Position const& at, uint32 count, char const* why) = 0;
        // VX7 Poison Nova's interval from now on (D2H's Acid Splash: 2 s sooner each time).
        virtual void SetPoisonNovaEveryMs(uint32 ms) = 0;
        virtual uint32 PoisonNovaEveryMs() const = 0;
        // No new D2 beat (spit, nova, fire, caustic, serpents, renew, thrash) until FightMs() >= `untilMs` (the
        // Molt's 4 s cast); due beats stay due and fire after it.
        virtual void HoldKit(uint32 untilMs) = 0;
        // A registry handle cancelled with the attempt.
        virtual void Track(BossMechanics::MechanicHandle handle) = 0;
        // A unit of the attempt not summoned by him: despawned with the attempt.
        virtual void TrackSummon(Creature* summon) = 0;
        // The shelf's bot bounds (the arena circle with its z band).
        virtual BossMechanics::SpotBounds const& ShelfBounds() const = 0;
        // The bot tank's spot (D2's tank park, renewed now): the best disc by default; nullopt parks nobody, so BM's
        // drag-out takes him off the pools (D2H's Serenity, whose acid pools land where he stands).
        virtual void SetTankSpot(std::optional<Position> spot) = 0;
        // Re-sets his descriptor now (ConfigureDescriptor runs again).
        virtual void RefreshDescriptor() = 0;
        // His creature_text line `group` (Texts; D2H's own groups after kLastText), aimed at `target` when given.
        virtual void Say(uint8 group, WorldObject const* target = nullptr) = 0;
        // One INFO line "zg venoxis <mechanic> <detail>" in module.dungeonbosses.
        virtual void Log(char const* mechanic, std::string const& detail = {}) = 0;
    };

    // D2H's hard mode for one pull. Every hook has a do-nothing default.
    class VenoxisHardMode
    {
    public:
        virtual ~VenoxisHardMode() = default;

        virtual void OnEngage(VenoxisFight& /*fight*/) { }
        virtual void OnUpdate(VenoxisFight& /*fight*/, uint32 /*diff*/) { }
        virtual void OnBeat(VenoxisFight& /*fight*/) { }
        // Once, at the change to the snake (30%), after D2's own change.
        virtual void OnSnake(VenoxisFight& /*fight*/) { }
        // From DamageTaken: the Molt clamps a lethal hit here.
        virtual void OnDamageTaken(VenoxisFight& /*fight*/, Unit* /*attacker*/, uint32& /*damage*/) { }
        virtual void OnSummoned(VenoxisFight& /*fight*/, Creature* /*summon*/) { }
        // VX14: the hard enrage's time (ms after the pull; SPEC: 8:30 on hard mode).
        virtual uint32 EnrageMs(VenoxisFight const& /*fight*/) const { return Tune::kEnrageMs; }
        virtual void ConfigureDescriptor(VenoxisFight& /*fight*/, BossMechanics::Descriptor& /*d*/) { }
        // Death (`died`), evade or reset. Undo every change made to him here.
        virtual void OnEnd(VenoxisFight& /*fight*/, bool /*died*/) { }
        // One line for `.dbtest zg venoxis state`.
        virtual std::string StateLine() const { return {}; }
    };

    using VenoxisHardModeFactory = std::function<std::unique_ptr<VenoxisHardMode>(Creature* boss)>;

    // D2H, from its AddSC_ function (once; a second call replaces the first). `healthPerPlayer`: the hard mode's
    // health per player at the pull (0: the heroic's).
    void RegisterVenoxisHardMode(VenoxisHardModeFactory factory, uint32 healthPerPlayer);
    // D2: a factory is registered.
    bool HasVenoxisHardMode();
    // D2, at the pull of a hard mode fight: its health per player (0 when nothing is registered).
    uint32 VenoxisHardModeHealthPerPlayer();
    // D2, at a hard mode pull: nullptr when nothing is registered.
    std::unique_ptr<VenoxisHardMode> CreateVenoxisHardMode(Creature* boss);
}

#endif
