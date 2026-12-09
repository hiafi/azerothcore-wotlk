/*
 * mod-dungeon-bosses, Wailing Caverns D9: Mutanus the Devourer's hooks (engine side) for the hard mode package D9H
 * (Wake Him All at Once, mutanus_hard_mode.cpp on MutanusHardModeLogic.h; handoff section 3.2 item 9, sections 3.5 D9
 * and D9H, 3.7). The Stockade BazilFight.h / Uldaman ArchaedasFight.h shape. WP-S0 wrote this stub; WP-D9 fills it
 * (the registry functions live in boss_mutanus_the_devourer_rework.cpp) and owns it until it reports, then the
 * orchestrator. D9H never edits D9's files and shares only this one.
 *
 * Arming (RB-24, section 3.7): at EVERY pull D9 sends its verdict (NaralexAwakening.h SendMutanusVerdict). On heroic
 * with the armed flag (DATA_HARD_MODE, the Disciple's option 1) D9 asks the registered factory for one object. With one
 * made the pull is the hard mode: the armed verdict (the instance lights the loot bit and writes slot 9 at the kill),
 * his health set to WailingCavernsRework::Health::kWakeAll (800,000), every heroic rule plus the package's layers. With
 * none made the verdict is plain.
 *
 * What D9H needs from D9 (section 3.5 D9H; D9 adds the virtuals below as it builds them, each with a do-nothing
 * default on the package side): the phase of the fight, the eat counter (Fed / Gorged), the thorn pile (the waking
 * Nightmare Thorns and ectoplasms), the swallow (Swallowed Whole at 20%: every player into the dream through KT-WC's
 * EnterAll, Mutanus at phase mask 3 for the phase so the fight cannot evade), and the four lords' echo builders
 * (exported by each lord's Logic header: Anacondra's sprout, Pythas's storm, Serpentis's Kill Command, Cobrahn's
 * Serpent Strike) at 80 / 60 / 40 / 20% on staggered 20 s timers.
 */

#ifndef MOD_DUNGEON_BOSSES_WAILING_CAVERNS_MUTANUS_FIGHT_H
#define MOD_DUNGEON_BOSSES_WAILING_CAVERNS_MUTANUS_FIGHT_H

#include "Define.h"
#include "WailingCavernsRework.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

class Creature;
class InstanceScript;
class Map;
class Player;

namespace WailingCavernsMutanus
{
    // D9's encounter, as the hard mode sees it (valid from his pull to the encounter's end). D9 adds the hooks D9H
    // needs (the eat counter, the thorn pile, the swallow) as pure virtuals here.
    class MutanusFight
    {
    public:
        virtual ~MutanusFight() = default;

        virtual Creature* Boss() = 0;
        virtual InstanceScript* Instance() = 0;
        virtual bool Heroic() const = 0;
        virtual bool HardMode() const = 0;              // the package was built at this pull (the armed verdict)
        virtual uint64 ClockMs() const = 0;             // since his pull
        // The players of the fight: on his threat list, alive, in the world, not game masters.
        virtual std::vector<Player*> FightPlayers() = 0;
        // One INFO line "wailing-caverns-build mutanus <mechanic> <detail>".
        virtual void Log(char const* mechanic, std::string const& detail = {}) = 0;
    };

    // The package's object for one pull. Every hook has a do-nothing default.
    class MutanusHardMode
    {
    public:
        virtual ~MutanusHardMode() = default;

        virtual void OnEngage(MutanusFight& /*fight*/) { }
        virtual void OnUpdate(MutanusFight& /*fight*/, uint32 /*diff*/) { }
        // His health crossed `pct` downward (each threshold named here, once per pull, highest first).
        virtual std::vector<float> HealthThresholds() const { return {}; }
        virtual void OnHealthPct(MutanusFight& /*fight*/, float /*pct*/) { }
        // The encounter ends: his death (won), a wipe or an evade. Undo everything here.
        virtual void OnEnd(MutanusFight& /*fight*/, bool /*won*/) { }
        // One line for `.dbtest wailing mutanus state` (and the package's own `state`).
        virtual std::string Describe() const { return {}; }
    };

    using MutanusHardModeFactory = std::function<std::unique_ptr<MutanusHardMode>(MutanusFight& fight)>;

    // D9H, from its AddSC_ function (once; a second call replaces the first; any AddSC_ order).
    void RegisterMutanusHardMode(MutanusHardModeFactory factory);
    // D9, at the pull of the hard mode: the registered package's object (nullptr: none registered, or it opted out).
    std::unique_ptr<MutanusHardMode> CreateMutanusHardMode(MutanusFight& fight);
    // A package is registered (`.dbtest wailing mutanus state`).
    bool MutanusHardModeRegistered();
    // The fight on `map` (nullptr between pulls or off map 43).
    MutanusFight* FindMutanusFight(Map* map);
}

#endif
