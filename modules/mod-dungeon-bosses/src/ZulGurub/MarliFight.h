/*
 * mod-dungeon-bosses, Zul'Gurub D3: High Priestess Mar'li's hard mode hooks (engine side). WP-D3 owns this file (the
 * Scarlet Monastery ThalnosFight.h pattern).
 *
 * The hard mode, Two bodies (WP-D3H, heroic only; SPEC "Hard mode" ML15-ML20, HANDOFF section 3.7.3, rule 32), fights
 * on D3's AI, boss_marli_rework, without editing it. Three interfaces:
 *
 *   MarliHardMode   D3H's per-pull object. D3H registers a factory once, from AddSC_zg_marli_hard_mode:
 *                       ZgMarli::RegisterMarliHardMode([](Creature*) { return std::make_unique<X>(); });
 *                   On every pull that is a hard mode pull (the raid frame's HardMode(): heroic and the offering
 *                   latched by the instance) D3 asks the factory for one, before the frame reads the health (so
 *                   HealthPerPlayer can answer the shared bar's 335,000), and calls its hooks; on any other pull none
 *                   is made (a hard mode pull with no factory runs the plain heroic and logs a warning).
 *   MarliFight      what D3's AI offers the hard mode during the pull (passed to every hook).
 *   MarliIdleHook   D3H, out of combat: called every AI tick while she is alive and not engaged (a look while the
 *                   offering is armed). Registered once with RegisterMarliIdleHook.
 *
 * What D3 does on a hard mode pull by itself: nothing hard mode specific. The heroic kit runs (wraps 1 per 5 on the
 * 50 s grid, the brood 1 per 3, Egg carriers, the mixed wave, the mother feeds, To the nest, lanes 1 per 5) until the
 * hard mode changes it through Switches():
 *
 *   priestessTransforms = false    she stays a troll at the wraps (the Avatar is the spider: SetSpiderCaster)
 *   spiderKitAlways = true         Corrosive Poison, Poison Shock and Web Spray run from the pull, not only between a
 *                                  wrap and the last cocoon (they come from SpiderCaster(): the Avatar's position and
 *                                  its victim)
 *   trollKitAlways = true          Volley, Drain Life and Enlarge on the grid whatever the form (the priestess)
 *   volley = false                 from 40%: the Volley stops (D3H fires Poison Shock on 1 per 5 itself: FireNow)
 *   webSpray, motherFeeds, toTheNest, webbers = false     from 40% (ruling 78)
 *   hardEnrageMs = 480000          8:00 (ruling 80)
 *   nest                           SetNestPoint: the cocoons' drag target and the brood's hatch point (the hard mode
 *                                  nest at the best disc, section 7 #20 A)
 *
 * The mother feeds (ML13) is Mar'li's own move (D3 walks her to a cocoon); on a hard mode pull D3 only bites and feeds
 * with her when SpiderCaster() is Mar'li herself: the Avatar's feeding is D3H's (WrapPlayers, Cocoons, Passenger give
 * it the cocoons).
 *
 * Hook order: the factory in HealthPerPlayer (at the pull, before the health is set); OnEngage after D3's own pull
 * (beats, descriptor, the pull yell); OnUpdate every AI tick in combat before D3's beats; OnBeat each second;
 * OnDamageTaken from DamageTaken (the shared bar, with the hit's damage type); OnWrap after each wrap's cocoons;
 * OnSummoned / OnSummonDied for her summons; ConfigureDescriptor before D3 sets her descriptor (at the pull and
 * every RefreshDescriptor); OnEnd first in D3's end (death, evade, reset, GM; `died` on the kill), before D3 ejects
 * the cocoons and the frame despawns every summon: undo every change made to her here. Units passed to TrackSummon
 * and handles passed to Track go with D3's end.
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_MARLI_FIGHT_H
#define MOD_DUNGEON_BOSSES_ZG_MARLI_FIGHT_H

#include "BossMechanics.h"
#include "Define.h"
#include "MarliLogic.h"
#include "Position.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

class Creature;
class Player;
class Unit;
class WorldObject;
enum DamageEffectType : uint8;

namespace ZgMarli
{
    class MarliHardMode;

    // The mechanics D3 fires on demand (FireNow; `.dbtest zg marli <mech>`).
    enum class Kit : uint8
    {
        Wrap,           // ML1/ML2 the wrap (spider form, cocoons, the brood 1 s later)
        Brood,          // ML3 one wrap's brood now (the current wrap count)
        WebSpray,       // ML4
        Corrosive,      // ML5 one stack on the spider caster's victim
        PoisonShock,    // ML6 (`forced`: that player)
        Volley,         // ML7
        DrainLife,      // ML8 (`forced`: that player)
        Enlarge,        // ML8
        MotherFeeds,    // ML13 (H)
        MixedWave,      // ML10-ML12 (H)
        HardEnrage,     // ML20
    };

    char const* KitName(Kit kit);

    // Parts of D3's kit the hard mode switches (read every time they would fire).
    struct KitSwitches
    {
        bool wraps = true;                  // the 50 s grid's wraps
        bool priestessTransforms = true;    // she takes spider form at a wrap and back after the last cocoon
        bool spiderKitAlways = false;       // Corrosive, Shock, Spray beats from the pull (not only as the spider)
        bool trollKitAlways = false;        // the troll beats whatever the form
        bool volley = true;
        bool corrosive = true;
        bool poisonShock = true;
        bool webSpray = true;
        bool motherFeeds = true;            // (H)
        bool toTheNest = true;              // (H)
        bool mixedWave = true;              // (H)
        bool webbers = true;                // (H) the mixed wave's Webbers
        bool eggCarriers = true;            // (H)
        uint32 hardEnrageMs = Tune::kHardEnrageMs;
    };

    // D3's AI, as the hard mode sees it during one pull.
    class MarliFight
    {
    public:
        virtual ~MarliFight() = default;

        virtual Creature* Marli() = 0;
        virtual bool IsHeroicFight() const = 0;
        virtual MarliHardMode* ActiveHardMode() = 0;
        // ms since the pull (the frame's clock).
        virtual uint32 ElapsedMs() const = 0;
        // The frame's held count and its 1 per k (rule 11: re-read per cast).
        virtual uint32 HeldCount() const = 0;
        virtual uint32 PerK(uint32 perK) const = 0;
        // The players of the fight: alive, not game masters, within Tune::kFightYd of her, not wrapped (rule 14).
        virtual std::vector<Player*> FightPlayers() = 0;

        // ---- the kit ----
        virtual KitSwitches& Switches() = 0;
        // The spider kit's caster: Mar'li (nullptr restores her) or the Avatar. Corrosive, the Spray's origin and the
        // mother feeds read it.
        virtual void SetSpiderCaster(Creature* caster) = 0;
        virtual Creature* SpiderCaster() = 0;
        // The spider kit is running now (between a wrap and the last cocoon, or always with spiderKitAlways).
        virtual bool SpiderKitActive() const = 0;
        virtual Position NestPoint() const = 0;
        virtual void SetNestPoint(Position const& nest) = 0;
        // Fires one of D3's mechanics now as the fight would; `forced`: that player as the target where one is
        // picked. False when refused (nobody to target, casting, not heroic for a heroic piece).
        virtual bool FireNow(Kit kit, Player* forced = nullptr) = 0;
        // Wraps these players in cocoons now (no yell, no brood); `atNest`: the cocoons stand at the nest point and
        // are never dragged (the brood is on them at once). Returns how many were wrapped.
        virtual uint32 WrapPlayers(std::vector<Player*> const& players, bool atNest) = 0;
        // `count` brood units (Spawn of Mar'li) at `at` (scattered), Full Grown when `fullGrown`.
        virtual uint32 HatchBrood(uint32 count, Position const& at, bool fullGrown, char const* why) = 0;
        // The closed cocoons now and their passengers (nullptr: gone).
        virtual std::vector<Creature*> Cocoons() = 0;
        virtual Player* Passenger(Creature* cocoon) = 0;

        // ---- units and bookkeeping ----
        // A unit of the hard mode's that fights for her (the Avatar): every fight player engaged with it, and the
        // registry counts it as a unit of her encounter.
        virtual void JoinFight(Creature* unit) = 0;
        // A registry handle cancelled with the attempt (D3's end).
        virtual void Track(BossMechanics::MechanicHandle handle) = 0;
        // A unit of the attempt not summoned by her: despawned by D3's end.
        virtual void TrackSummon(Creature* summon) = 0;
        // Sets her descriptor again now (ConfigureDescriptor runs again).
        virtual void RefreshDescriptor() = 0;
        // Her creature_text group (ZgMarli::Texts; D3H's from kFirstHardModeText), aimed at `target` when given.
        virtual void Say(uint8 group, WorldObject const* target = nullptr) = 0;
        // One INFO line "zg marli <mechanic> <detail>" (with her health percent: LS Z62).
        virtual void FightLog(char const* mechanic, std::string const& detail = {}) = 0;
    };

    // D3H's hard mode for one pull. Every hook has a do-nothing default.
    class MarliHardMode
    {
    public:
        virtual ~MarliHardMode() = default;

        // Health per player at the pull (the frame's HealthPerPlayer; `heroic` is D3's 215,000). The shared bar's.
        virtual uint32 HealthPerPlayer(uint32 heroic) const { return heroic; }
        // After D3's pull.
        virtual void OnEngage(MarliFight& /*fight*/) { }
        // Every AI tick in combat, before D3's beats.
        virtual void OnUpdate(MarliFight& /*fight*/, uint32 /*diff*/) { }
        // The 1 s beat.
        virtual void OnBeat(MarliFight& /*fight*/) { }
        // From DamageTaken (the shared bar: SharedHealthPool).
        virtual void OnDamageTaken(MarliFight& /*fight*/, Unit* /*attacker*/, uint32& /*damage*/,
            DamageEffectType /*type*/) { }
        // After a wrap's cocoons (the grid's or FireNow's): the players wrapped.
        virtual void OnWrap(MarliFight& /*fight*/, std::vector<Player*> const& /*wrapped*/) { }
        virtual void OnSummoned(MarliFight& /*fight*/, Creature* /*summon*/) { }
        virtual void OnSummonDied(MarliFight& /*fight*/, Creature* /*summon*/, Unit* /*killer*/) { }
        // Before D3 sets her descriptor (D3's entries are in `d`).
        virtual void ConfigureDescriptor(MarliFight& /*fight*/, BossMechanics::Descriptor& /*d*/) { }
        // Death (`died`), evade, reset or a GM end. Undo every change made to her here.
        virtual void OnEnd(MarliFight& /*fight*/, bool /*died*/) { }
    };

    using MarliHardModeFactory = std::function<std::unique_ptr<MarliHardMode>(Creature* boss)>;
    using MarliIdleHook = std::function<void(Creature* boss)>;

    // D3H, from its AddSC_ function (once; a second call replaces the first).
    void RegisterMarliHardMode(MarliHardModeFactory factory);
    void RegisterMarliIdleHook(MarliIdleHook hook);
    // D3: the branch exists (a factory is registered).
    bool HasMarliHardMode();
    // D3, at a hard mode pull: nullptr when nothing is registered.
    std::unique_ptr<MarliHardMode> CreateMarliHardMode(Creature* boss);
}

#endif
