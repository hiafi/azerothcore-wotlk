/*
 * mod-dungeon-bosses, Wailing Caverns D9: Mutanus the Devourer's hooks (engine side) for the hard mode package D9H
 * (Wake Him All at Once, mutanus_hard_mode.cpp on MutanusHardModeLogic.h; handoff section 3.2 item 9, sections 3.5 D9
 * and D9H, 3.7). The Stockade BazilFight.h / Uldaman ArchaedasFight.h shape. WP-S0 wrote the stub; WP-D9 filled it
 * (the registry functions live in boss_mutanus_the_devourer_rework.cpp) and owns it until it reports, then the
 * orchestrator. D9H never edits D9's files and shares only this one.
 *
 * Arming (RB-24, section 3.7): at EVERY pull D9 sends its verdict (NaralexAwakening.h SendMutanusVerdict). On heroic
 * with the armed flag (DATA_HARD_MODE, the Disciple's option 1) D9 asks the registered factory for one object. With one
 * made the pull is the hard mode: the armed verdict (the instance lights the loot bit and writes slot 9 at the kill),
 * his health set to WailingCavernsRework::Health::kWakeAll (800,000), every heroic rule plus the package's layers. With
 * none made the verdict is plain.
 *
 * What D9 does on the hard mode by itself (the Build spec's HM column for D9's own mechanics, MutanusLogic.h Tune): the
 * lunge 60%, Thundercrack 75%, Terrify 40%, Fed 15% a stack (its own spell, SPELL_FED_HARD_MODE), the waking thorns
 * 6,000 and the ectoplasms 15,000; 2 places and 6 thorns as heroic. D9H adds the echoes and Swallowed Whole only.
 *
 * Swallowed Whole (D9H) through SetSwallowed(true): D9 shuts the portal (no stake), ends any thorn dream without its
 * stake, despawns the pile (waking thorns and living ectoplasms; their keep-away circles go), stops Naralex's
 * Nightmare, the spills and Devour, puts Mutanus at phase mask 3 (kPhaseBoth) so the fight cannot evade, and runs
 * Thundercrack and Terrify in both worlds (everyone is dreaming). D9H enters every player with Dream().Enter(Boss(),
 * player, Milliseconds(0)) (no time limit) and wakes them with Dream().WakeAll / Wake. SetSwallowed(false) puts him
 * back to phase 1, his Nightmare 15 s later and Devour 20 s later; the four echoes, the shrinking circle, the pull-out,
 * the heal to 40% and Gorged are D9H's.
 *
 * Health thresholds (HealthThresholds / OnHealthPct): each threshold fires once per pull on a downward crossing,
 * highest first; RearmAbove(pct) true re-arms it once his health is back above it (the swallow at 20% "comes again at
 * 20%" after the heal to 40%). OnEnd fires once at his death (won), a wipe or an evade, before D9's own cleanup.
 *
 * Texts D9's rev adds for D9H (creature_text 3678, the Disciple; MutanusLogic.h MutanusTexts): group 14 "He has taken
 * Naralex! I will hold the way. Finish it!" (Swallowed Whole, yell) and 15 "I cannot hold it! Out, all of you!" (out of
 * time, yell). Say them with FindDisciple(Boss())->AI()->Talk(...).
 */

#ifndef MOD_DUNGEON_BOSSES_WAILING_CAVERNS_MUTANUS_FIGHT_H
#define MOD_DUNGEON_BOSSES_WAILING_CAVERNS_MUTANUS_FIGHT_H

#include "Define.h"
#include "MechanicRegistry.h"
#include "ObjectGuid.h"
#include "WailingCavernsRework.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

class Creature;
class InstanceScript;
class Map;
class Player;

namespace DungeonKit
{
    class DreamWorld;
}

namespace WailingCavernsMutanus
{
    // D9's encounter, as the hard mode sees it (valid from his pull to the encounter's end).
    class MutanusFight
    {
    public:
        virtual ~MutanusFight() = default;

        virtual Creature* Boss() = 0;
        virtual InstanceScript* Instance() = 0;
        virtual bool Heroic() const = 0;
        virtual bool HardMode() const = 0;              // the package was built at this pull (the armed verdict)
        virtual uint64 ClockMs() const = 0;             // since his pull
        // The players of the fight in either world: alive, in the world, not game masters, in combat with him or
        // dreaming within his chamber.
        virtual std::vector<Player*> FightPlayers() = 0;
        // One INFO line "wailing-caverns-build mutanus <mechanic> hp=<pct> t=<s> <detail>".
        virtual void Log(char const* mechanic, std::string const& detail = {}) = 0;

        // ---- D9's additions for D9H ----
        // The fight's dream (KT-WC's DreamWorld, armed at the pull with Mutanus's spec: Dreaming, the instance's look,
        // phase 2). Enter(Boss(), player, Milliseconds(0)) puts a player in with no time limit; WakeAll ends it.
        virtual DungeonKit::DreamWorld& Dream() = 0;
        // Swallowed Whole on / off (see the header comment). Idempotent; `why` names it in the log line.
        virtual void SetSwallowed(bool on, char const* why) = 0;
        virtual bool Swallowed() const = 0;
        // Things he has eaten this pull (ectoplasms and waking thorns: Devour and the crawl).
        virtual uint32 Eaten() const = 0;
        // His Fed stacks now (the HM spell on the hard mode).
        virtual uint32 FedStacks() const = 0;
        // The pile: the living waking Nightmare Thorns and Nightmare Ectoplasms of this pull.
        virtual std::vector<ObjectGuid> Pile() const = 0;
        // The chamber's bots' bounds (`.Within(...)` for D9H's shapes): NaralexChamberArena with its z band.
        virtual BossMechanics::SpotBounds const& Bounds() const = 0;
    };

    // The package's object for one pull. Every hook has a do-nothing default.
    class MutanusHardMode
    {
    public:
        virtual ~MutanusHardMode() = default;

        virtual void OnEngage(MutanusFight& /*fight*/) { }
        // Every tick of his while engaged (also while he holds with everyone dreaming), after D9's own beats.
        virtual void OnUpdate(MutanusFight& /*fight*/, uint32 /*diff*/) { }
        // His health crossed `pct` downward (each threshold named here, once per pull, highest first).
        virtual std::vector<float> HealthThresholds() const { return {}; }
        virtual void OnHealthPct(MutanusFight& /*fight*/, float /*pct*/) { }
        // True: once his health is back above `pct` the threshold fires again on the next downward crossing.
        virtual bool RearmAbove(float /*pct*/) const { return false; }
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

    // The stand-down (HANDOFF s10 U8 B; D9's Disciple AI in npc_naralex_awakening_rework.cpp defines both, D9H's
    // `.dbtest wailing wakeall standdown` calls them). Offered to `player` now (MutanusHardModeLogic.h
    // StandDownOffered: heroic, the flag armed, Waiting, Mutanus neither fighting nor DONE, never a bot, never in
    // combat). StandDownHardMode clears the flag through the instance (DATA_HARD_MODE_STAND_DOWN; the instance marks
    // the Fragments spent) and logs it; true when the flag is off now.
    bool StandDownOfferedNow(Creature const* disciple, Player const* player);
    bool StandDownHardMode(Creature* disciple, Player* who, char const* how);
}

#endif
