/*
 * mod-dungeon-bosses, Uldaman D9: Archaedas's hooks (engine side) for the hard mode package D9H (The Makers' Lights,
 * archaedas_hard_mode.cpp; handoff section 3.2 item 7, section 3.7). The Zul'Farrak PoolFight.h / Gnomeregan
 * ThermapluggFight.h shape. Written by WP-D9 (implemented by boss_archaedas_rework.cpp, which also holds the registry
 * functions); after D9 reports it is the orchestrator's. D9H never edits boss_archaedas_rework.cpp and shares only this
 * file. Pure rules and numbers: ArchaedasLogic.h (the same namespace).
 *
 *   ArchaedasFight        what D9 offers the package, valid from his pull to the encounter's end (passed to every hook;
 *                         Archaedas's AI implements it). Find it from anywhere (a marcher's AI, `.dbtest`) with
 *                         UldamanArchaedas::FindArchaedasFight(map): nullptr between pulls.
 *   ArchaedasHardMode     the package's per-pull object. The package registers a factory once, from its AddSC_:
 *                             UldamanArchaedas::RegisterArchaedasHardMode(
 *                                 [](UldamanArchaedas::ArchaedasFight& fight)
 *                                 { return std::make_unique<X>(fight); });
 *
 * Arming (RB-24, section 3.7). At his pull on heroic with the committed flag (DATA_HARD_MODE), D9 asks the registered
 * factory for one object. With one made the pull is The Makers' Lights: D9 sends DATA_HARD_MODE_VERDICT kVerdictArmed
 * (the instance lights the loot bit and writes slot 9 at the kill), sets his health to
 * UldamanRework::Health::kMakersLights (1,066,667), yells line 6 in place of line 0 and runs Mode::HardMode
 * (ArchaedasLogic.h MarchersPerWake: twice heroic's, 6 marchers from the pull, two more at every 20%, so each color's
 * half is heroic's count, ruling 37 and user decision 2 A; heroic's 9 s wakes, Shatterpoints and values). With none
 * made (no package, a normal or unflagged pull, a factory that returns nullptr) the verdict is kVerdictPlain.
 *
 * What D9 runs in every mode, the hard mode included: AR1 the wakes (the lanes, the knockback, the Shatterpoints on
 * heroic and the hard mode), AR2 the Guardians at 70%, AR3 the Warders at 40%, AR4 Tremor, AR5 Hardening, his melee.
 * The package adds HM1 to HM4 on top and colors the marchers through the marcher hooks below.
 *
 * Hook order:
 *   the pull          BossAI's engage (slot 7 is IN_PROGRESS from the altar), D9's encounter, the package made, the
 *                     verdict, the health, the walkers collected (statues, Guardians, Warders: Marchers() is empty
 *                     until the first wake at 8 s), then OnEngage, then the descriptors (D9's, then DescribeExtra),
 *                     then the pull yell and the pull line ("uldaman-build archaedas pull health=1066667 heroic=1
 *                     hardmode=1").
 *   every tick        D9's clocks (the wakes, the marchers' steps and arrivals, the touch poll, the Shatterpoints, the
 *                     Guardians, the Warders and their cracks, Tremor, Hardening), then OnUpdate, then the health marks
 *                     (D9's and the package's thresholds).
 *   his health        OnHealthPct(pct) once per threshold the package named in HealthThresholds (read once, after
 *                     OnEngage), highest first, as his health falls to or under it (HM4's 25%). D9's own marks (70%,
 *                     40%, the 20% steps) are taken in the same tick, before the package's.
 *   a wake            for each statue D9 wakes: OnMarcherWoken(marcher) once the statue has lost its stone and before
 *                     its lane registers (HM2 colors it here); then ConfigureLane(marcher, lane) inside the lane's
 *                     registering statement (HM2: `.Eligible({ colorAura, 0, 0 })` so its own color is safe, its
 *                     color, its tag). After every statue of the wake: the Shatterpoints are planned (heroic and the
 *                     hard mode), each pair asked ShatterAllowed(a, b) (HM2: two different colors only).
 *   a marcher leaves  OnMarcherGone(guid, why): "arrived" (stone again at its lane's end), "shatter", "touched",
 *                     "stopped" (StopMarcher's own why), "lost" (the unit vanished), "end" (the encounter's end). A
 *                     shattered statue re-forms as stone on its post (or the free spot nearest it)
 *                     Tune::kShatterReformMs later (user decision 1 A) with no hook, and can be woken again.
 *   a player touches  every Tune::kTouchPollMs, for each walking marcher and each fight player within Tune::kTouchYd
 *                     (only with a package): OnMarcherTouched(marcher, player); true when the package consumed it
 *                     (HM2's own-color stop): D9 returns the marcher to stone where it stands ("touched" follows).
 *   the end           OnEnd(won) first in D9's cleanup (his death: won; a wipe or an evade: not), with the fight still
 *                     usable; then D9 clears its own handles, auras and walkers (a wipe: every walker home and stone
 *                     again; his death: Destroy Earthen Guards). The package undoes everything of its own in OnEnd (its
 *                     MakersLights helpers' Clear included).
 *
 * Units the package summons come from Summon (despawned by D9's cleanup) and registry handles go to Track (canceled
 * with the fight). Registry owner: D9 (the boss) or a stalker (rule 31). Bot shapes take
 * `.Within(UldamanRework::ArchaedasFloorBounds())` (rule 14) and stay on his floor (rule 39: FightPlayers is his
 * floor). The HM2 lane color: ConfigureLane gets the lane before its commit; a marcher's color glow is the package's
 * aura on the marcher (removed in OnMarcherGone or OnEnd: D9 strips no aura it did not put on).
 */

#ifndef MOD_DUNGEON_BOSSES_ULDAMAN_ARCHAEDAS_FIGHT_H
#define MOD_DUNGEON_BOSSES_ULDAMAN_ARCHAEDAS_FIGHT_H

#include "ArchaedasLogic.h"
#include "BossMechanics.h"
#include "Define.h"
#include "ObjectGuid.h"
#include "Position.h"
#include "UldamanKit.h"
#include "UldamanRework.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class Creature;
class InstanceScript;
class Map;
class Player;
class Unit;
class WorldObject;

namespace UldamanArchaedas
{
    class ArchaedasHardMode;

    // A marcher's lane as the package sees it (ArchaedasFight::MarcherOf).
    struct MarcherInfo
    {
        ObjectGuid guid;
        uint32 entry = 0;               // 7309 Custodian or 7077 Hallshaper (never 301200, the gear's look-alike)
        Position from;
        Position to;
        uint64 walkAtMs = 0;            // ClockMs when it steps down (its lane's warning ends)
        uint64 endAtMs = 0;             // ClockMs when it should reach its end
        bool walking = false;           // stepped down (false: its lane is still being drawn)
        ObjectGuid shatterPartner;      // the marcher it meets at its Shatterpoint (empty: none planned)
        uint64 shatterAtMs = 0;
        BossMechanics::MechanicHandle lane;
    };

    // D9's encounter, as the hard mode sees it (valid from his pull to the encounter's end).
    class ArchaedasFight
    {
    public:
        virtual ~ArchaedasFight() = default;

        virtual Creature* Boss() = 0;
        virtual InstanceScript* Instance() = 0;
        virtual bool Heroic() const = 0;
        virtual bool HardMode() const = 0;              // the package was built at this pull (the armed verdict)
        virtual Mode FightMode() const = 0;             // Normal, Heroic or HardMode (ArchaedasLogic.h)
        virtual uint64 ClockMs() const = 0;             // since his pull
        // The players of the fight: alive, in the world, not game masters, in his chamber on his floor (rule 39).
        virtual std::vector<Player*> FightPlayers() = 0;
        // The lit and walking marchers (statues D9 woke), in wake order.
        virtual std::vector<ObjectGuid> Marchers() const = 0;
        // A lit or walking marcher's lane (nullopt: not one).
        virtual std::optional<MarcherInfo> MarcherOf(ObjectGuid marcher) const = 0;
        // The marchers a wake wakes now (MarchersPerWake of the mode, the 20% steps crossed, 70% crossed).
        virtual uint32 MarchersPerWakeNow() const = 0;
        // Returns a lit or walking marcher to stone where it stands (its lane and Shatterpoint canceled, its partner
        // walks on); OnMarcherGone(guid, why) follows. False: not a lit or walking marcher.
        virtual bool StopMarcher(ObjectGuid marcher, char const* why) = 0;
        // Holds AR1's wakes (true) until released (false); the marchers already out walk on. D9 releases it at the end.
        virtual void HoldWakes(bool hold) = 0;

        // ---- Plumbing ----
        // A unit for the fight (manual despawn unless `despawnMs`), despawned by D9's cleanup; never zoned into combat.
        // nullptr: refused.
        virtual Creature* Summon(uint32 entry, Position const& at, uint32 despawnMs = 0) = 0;
        // A registry handle canceled with the fight.
        virtual void Track(BossMechanics::MechanicHandle handle) = 0;
        // Describe the boss again (DescribeExtra included).
        virtual void RefreshDescriptors() = 0;
        // `pct` of the reference row (the tank row on the tank) with Archaedas as the owner (rule 2).
        virtual uint32 RefFlatOn(Unit const* target, float pct) = 0;
        // His creature_text group (the hard mode's own: 7 to 10, SP HM1 to HM4); `target` for $n.
        virtual void Say(uint8 group, WorldObject const* target = nullptr) = 0;
        // One INFO line "uldaman-build archaedas <mechanic> <detail>".
        virtual void Log(char const* mechanic, std::string const& detail = {}) = 0;
    };

    // The package's object for one pull. Every hook has a do-nothing default.
    class ArchaedasHardMode
    {
    public:
        virtual ~ArchaedasHardMode() = default;

        virtual void OnEngage(ArchaedasFight& /*fight*/) { }
        virtual void OnUpdate(ArchaedasFight& /*fight*/, uint32 /*diff*/) { }
        // His health crossed `pct` downward (each threshold named here, once per pull, highest first).
        virtual std::vector<float> HealthThresholds() const { return {}; }
        virtual void OnHealthPct(ArchaedasFight& /*fight*/, float /*pct*/) { }
        // A statue woke: it has lost its stone, its lane is not registered yet (color it here).
        virtual void OnMarcherWoken(ArchaedasFight& /*fight*/, Creature* /*marcher*/) { }
        // Inside the lane's registering statement (before its commit): eligibility, color, tag.
        virtual void ConfigureLane(ArchaedasFight& /*fight*/, Creature* /*marcher*/,
            BossMechanics::MechanicRef& /*lane*/)
        {
        }
        // A Shatterpoint between these two may be planned (both lit or walking).
        virtual bool ShatterAllowed(ArchaedasFight& /*fight*/, ObjectGuid /*a*/, ObjectGuid /*b*/) { return true; }
        virtual void OnMarcherGone(ArchaedasFight& /*fight*/, ObjectGuid /*marcher*/, char const* /*why*/) { }
        // A player reached a walking marcher: true when the package consumed it (D9 returns the marcher to stone).
        virtual bool OnMarcherTouched(ArchaedasFight& /*fight*/, Creature* /*marcher*/, Player* /*player*/)
        {
            return false;
        }
        // The encounter ends: his death (won), a wipe or an evade. Undo everything here.
        virtual void OnEnd(ArchaedasFight& /*fight*/, bool /*won*/) { }
        // Extra entries for the bots' boss data; D9's are already in `d`.
        virtual void DescribeExtra(ArchaedasFight& /*fight*/, BossMechanics::Descriptor& /*d*/) { }
        // One line for `.dbtest uldaman archaedas state` (and the package's own `state`).
        virtual std::string Describe() const { return {}; }
    };

    using ArchaedasHardModeFactory = std::function<std::unique_ptr<ArchaedasHardMode>(ArchaedasFight& fight)>;

    // D9H, from its AddSC_ function (once; a second call replaces the first; any AddSC_ order).
    void RegisterArchaedasHardMode(ArchaedasHardModeFactory factory);
    // D9, at the pull of the hard mode: the registered package's object (nullptr: none registered, or it opted out).
    std::unique_ptr<ArchaedasHardMode> CreateArchaedasHardMode(ArchaedasFight& fight);
    // A package is registered (`.dbtest uldaman archaedas state`).
    bool ArchaedasHardModeRegistered();
    // The fight on `map` (nullptr between pulls or off map 70).
    ArchaedasFight* FindArchaedasFight(Map* map);
}

#endif
