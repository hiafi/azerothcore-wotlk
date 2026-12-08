/*
 * mod-dungeon-bosses, Dire Maul D9: Immol'thar's hooks (engine side) for the hard mode package D9H (Chain Him
 * Yourselves, immolthar_hard_mode.cpp; handoff section 3.2 item 10, section 3.5 D9 / D9H, section 3.7). The Uldaman
 * ArchaedasFight.h shape. Written by WP-S0 as a stub, finished by WP-D9 (implemented by boss_immolthar_rework.cpp,
 * which also holds the registry functions); after D9 reports it is the orchestrator's. D9H never edits
 * boss_immolthar_rework.cpp and shares only this file. Pure rules, ids and numbers: ImmoltharLogic.h (the same
 * namespace: Tier, Part, PylonStatus, the spell ids, Tune).
 *
 *   ImmoltharFight     what D9 offers the package, valid from his pull to the encounter's end (passed to every hook;
 *                      Immol'thar's AI implements it). Find it from anywhere with
 *                      DireMaulImmolthar::FindImmoltharFight(map): nullptr between pulls.
 *   ImmoltharHardMode  the package's per-pull object. The package registers a factory once, from its AddSC_:
 *                          DireMaulImmolthar::RegisterImmoltharHardMode(
 *                              [](DireMaulImmolthar::ImmoltharFight& fight) { return std::make_unique<X>(fight); });
 *
 * Arming (section 3.7, RB-24). At his pull D9 reads DireMaulRework::IsHardModePull(instance, SECTION_WEST) (the
 * instance's snapshot of heroic and the West flag at his IN_PROGRESS; the instance has already lit the loot bit and
 * writes slot 16 inside his DONE). True: the pull is Chain Him Yourselves (Tier::HardMode) and D9 asks the registered
 * factory for one object. A pull armed with no object (no package, or the factory returned nullptr) still runs D9's
 * hard mode column (below) and still counts for the loot and the kill slot: D9 logs
 * "dire-maul-build immolthar hardmode-missing" so the playtest sees it.
 *
 * The parts (IM1, ImmoltharLogic.h Part): pylon i holds part i (0 Sight: the Eyes; 1 Maw: Infected Bite; 2 Gate: the
 * Portals; 3 Limbs: Trample; 4 Rage: Frenzy). A part's count (IM8) is what it does: 0 is off; the Eyes, Portals and
 * stomps per cast, the Bite's and Frenzy's per-count growth (ImmoltharLogic.h EyesPerCast, PortalsPerCast,
 * StompsPerTrample, BiteTakenPct, FrenzyDamagePct). Each part keeps its own 20 s clock from the moment it was first
 * freed (the Trample rides 4 s behind the Portal's clock, which runs even while the Gate is off); a part switched off
 * keeps its clock and does nothing at its beat.
 *
 * What D9 runs on every tier, the hard mode included, at the Build spec's N / H / HM values (ImmoltharLogic.h Tune):
 * his health (240,000 / 340,000 / 630,000), the Eye (5,000 / 5,000 / 6,000) and Withering Gaze (4% / 6% / 6% a second,
 * rising as much every 3 s), Infected Bite (30% and 9% / 40% and 12%, +10% and +3% a count past one on H and HM), the
 * Portal (50% / 70% / 80%), the Trample (60% / 80% / 90%, a stomp per count 2 s apart and 3 yd wider), Frenzy (25% and
 * 40% / 30% and 50%, +10% and +10% a count past one on H and HM), Chain Snap (60% / 70% / 70%), the strain (3 s), the
 * hold (a chain on him roots him where he stands), the growth clock (IM8: heroic every 20 s once loose; the hard mode
 * every 17 s from the pull until the package changes it), the Summoners (18 stock 11466, unattackable scenery, never
 * despawned; dead ones stand back up at the encounter's end).
 * Normal and heroic only: the Five Chains at 90/75/60/45/30% (IM1), the Summoners behind a chain dying when it breaks,
 * the no-reach pulse (IM11).
 * The hard mode pull (D9's, package or not): the pylons swapped to Dark, no chain on him, every part at 1 (Frenzy
 * included), the growth every 17 s, the Summoner's yell (group 2: the package never yells it).
 * The package adds IM9 (Forge the Chain: the dwell jobs on the dark pylons, through KT-DM's ObjectJobs with the pylon
 * objects Pylon(i) gives), the supply (two Summoners per snapped chain, KillSummoners), IM10 (No One Left: the pylons
 * Shattered, SetGrowthPeriod(10000), the Summoners' last yell) and the snap emote with the count (BossEmote).
 *
 * Hook order:
 *   the pull          BossAI's engage (slot 8 IN_PROGRESS), the tier, his health, D9's encounter (the pylons in their
 *                     tier's state, the counts, the clocks), the package made, then OnEngage, then the descriptors
 *                     (D9's, then DescribeExtra), then the Summoner's pull yell (group 2 at an armed pull, group 1
 *                     otherwise), then the pull line ("dire-maul-build immolthar pull health=630000 heroic=1
 *                     hardmode=1").
 *   every tick        D9's clocks (the chains' strains and snaps, the growth, the Eyes and their gazes, the Bite, the
 *                     Portals, the Trample's stomps, Frenzy's reassert, the no-reach pulse), then OnUpdate, then the
 *                     health marks (D9's chain marks on N and H, then the package's HealthThresholds, highest first,
 *                     once per pull each).
 *   a growth step     OnGrowth once the loose parts rose (the counts already new).
 *   a chain           OnChain(pylon, true) once a ForgeChain took (the chain beam on, the part off, he is rooted);
 *                     OnChain(pylon, false) once a chain snapped (after the lane's hit landed, the part back at its
 *                     return count, the pylon back to Dark; on N and H, the Summoners behind it dead).
 *   the end           OnEnd(won) first in D9's cleanup (his death: won; a wipe or an evade: not), with the fight still
 *                     usable; then D9 clears its own handles, units, objects, auras and the Summoners. The package
 *                     undoes everything of its own in OnEnd (its ObjectJobs' Clear included).
 *
 * Units the package summons come from Summon (despawned by D9's cleanup) and registry handles go to Track (canceled
 * with the fight). Bot shapes take `.Within(DireMaulImmolthar::ImmoltharFloorBounds())` (rule 14). FightPlayers is his
 * basin (rule 39). The Eyes' gaze aura is SPELL_GAZE (the forge's `who.excludeAuras`).
 *
 * Wings apart (ruling 12): nothing here reads East or North state; the package reads the West flag only through
 * HardMode(). The Arcane Limiter is S0's (the instance spawns it; its use sets the flag).
 */

#ifndef MOD_DUNGEON_BOSSES_DIRE_MAUL_IMMOLTHAR_FIGHT_H
#define MOD_DUNGEON_BOSSES_DIRE_MAUL_IMMOLTHAR_FIGHT_H

#include "BossMechanics.h"
#include "Define.h"
#include "DireMaulKit.h"
#include "DireMaulRework.h"
#include "ImmoltharLogic.h"
#include "ObjectGuid.h"
#include "Position.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

class Creature;
class GameObject;
class InstanceScript;
class Map;
class Player;
class Unit;
class WorldObject;

namespace DireMaulImmolthar
{
    // The bots' hard bounds of his basin (rule 14): the floor polygon with its z band.
    BossMechanics::SpotBounds ImmoltharFloorBounds();

    // D9's encounter, as the hard mode sees it (valid from his pull to the encounter's end).
    class ImmoltharFight
    {
    public:
        virtual ~ImmoltharFight() = default;

        virtual Creature* Boss() = 0;
        virtual InstanceScript* Instance() = 0;
        virtual bool Heroic() const = 0;
        virtual bool HardMode() const = 0;              // IsHardModePull at this pull (package made or not)
        virtual Tier FightTier() const = 0;             // Normal, Heroic or HardMode
        virtual uint64 ClockMs() const = 0;             // since his pull
        // The players of the fight: alive, in the world, not game masters, inside his basin's floor bounds.
        virtual std::vector<Player*> FightPlayers() = 0;

        // ---- The Binding Pylons (index 0 to 4; pylon i holds Part i) ----
        // Each pylon's current object (empty guid: not placed). A state change swaps the object: a new guid.
        virtual std::vector<ObjectGuid> Pylons() const = 0;
        virtual GameObject* Pylon(uint32 index) = 0;
        // Its PylonStatus as a uint32 (Lit 0, Dark 1, Shattered 2, None 3).
        virtual uint32 PylonState(uint32 index) const = 0;
        // Swaps the pylon's object to `state`. Lit is refused (only a chain lights a pylon: ForgeChain). Dark or
        // Shattered under a chain ends that chain first, with no snap and no OnChain. False: a bad index or refused.
        virtual bool SetPylonState(uint32 index, PylonStatus state) = 0;
        // The pylon's floor spot (14 yd from the center, ImmoltharLogic.h PylonSpot).
        virtual Position PylonSpot(uint32 index) const = 0;

        // ---- The chains ----
        // The chains on him now (0 to 5), their anchors, one pylon's.
        virtual uint32 ChainCount() const = 0;
        virtual std::vector<Position> ChainAnchors() const = 0;
        virtual bool ChainOn(uint32 pylon) const = 0;
        // A strain bar runs (a snap is coming; at most one at a time, others queue).
        virtual bool Straining() const = 0;
        // IM9: the chain of `pylon` takes hold of him (the pylon must be Dark with no chain): its part is switched off
        // (count 0), the pylon goes Lit with the chain beam, he is rooted where he stands while any chain is on him.
        // After `holdMs` he strains (3 s, the chain glows, his strain emote) and snaps it (IM2 along its line at the
        // tier's percent); the part returns at `returnCount`, the pylon goes Dark, OnChain(pylon, false) follows.
        // `by` is only logged (may be null). False: refused (bad index, not Dark, a chain on it, not engaged).
        virtual bool ForgeChain(uint32 pylon, Player* by, uint32 holdMs = Tune::kHmChainHoldMs,
            uint32 returnCount = Tune::kHmPartReturnCount) = 0;
        // Holds D9's chain clocks (true) until released (false): no strain starts while held (N and H health marks
        // wait; a forged chain's hold does not run out). D9 releases it at the end.
        virtual void HoldChains(bool hold) = 0;

        // ---- The parts and their counts (IM8) ----
        virtual uint32 PartCount(Part part) const = 0;
        // Sets a part's count now (0 switches it off; held at Tune::kCountCeiling). Frenzy's aura follows at once.
        virtual void SetPartCount(Part part, uint32 count) = 0;
        // The growth clock: every `ms` every loose part rises by 1 (0 stops it). The hard mode pull sets
        // Tune::kHardModeGrowthMs (17,000, R7); heroic sets kHeroicLooseGrowthMs (20,000) at the last chain. A new
        // period starts counting now.
        virtual void SetGrowthPeriod(uint32 ms) = 0;
        virtual uint32 GrowthPeriod() const = 0;

        // ---- The Highborne Summoners (stock 11466, 18 on the ring, unattackable scenery) and the Eyes ----
        // The Summoners alive now.
        virtual std::vector<ObjectGuid> Summoners() const = 0;
        // Kills `n` living Summoners (a death with no killer credit and no loot), those behind `nearPylon` first (its
        // sector), then the nearest to that pylon. Returns how many died. D9 stands them back up at the end.
        virtual uint32 KillSummoners(uint32 n, uint32 nearPylon) = 0;
        // The living Summoner nearest the center says his creature_text `group` (false: none alive).
        virtual bool SummonerSay(uint8 group) = 0;
        // The Eyes alive.
        virtual std::vector<ObjectGuid> Eyes() const = 0;

        // ---- Plumbing ----
        // A unit for the fight (manual despawn unless `despawnMs`), despawned by D9's cleanup; never zoned into
        // combat. nullptr: refused.
        virtual Creature* Summon(uint32 entry, Position const& at, uint32 despawnMs = 0) = 0;
        // A registry handle canceled with the fight.
        virtual void Track(BossMechanics::MechanicHandle handle) = 0;
        // Describe the boss again (DescribeExtra included).
        virtual void RefreshDescriptors() = 0;
        // `pct` of the reference row (the tank row on the tank) with Immol'thar as the owner (rule 2).
        virtual uint32 RefFlatOn(Unit const* target, float pct) = 0;
        // His creature_text group; `target` for $n.
        virtual void Say(uint8 group, WorldObject const* target = nullptr) = 0;
        // A boss emote with text built at run time, "%s" standing for his name ("%s tears the chain free. 12
        // Summoners remain.").
        virtual void BossEmote(std::string const& text) = 0;
        // One INFO line "dire-maul-build immolthar <mechanic> <detail> hp=<pct> t=<s>".
        virtual void Log(char const* mechanic, std::string const& detail = {}) = 0;
    };

    // The package's object for one pull. Every hook has a do-nothing default.
    class ImmoltharHardMode
    {
    public:
        virtual ~ImmoltharHardMode() = default;

        virtual void OnEngage(ImmoltharFight& /*fight*/) { }
        virtual void OnUpdate(ImmoltharFight& /*fight*/, uint32 /*diff*/) { }
        // His health crossed `pct` downward (each threshold named here, once per pull, highest first).
        virtual std::vector<float> HealthThresholds() const { return {}; }
        virtual void OnHealthPct(ImmoltharFight& /*fight*/, float /*pct*/) { }
        // A chain took hold (`forged` true, after a ForgeChain) or snapped (`forged` false); D9's pylon index.
        virtual void OnChain(ImmoltharFight& /*fight*/, uint32 /*pylon*/, bool /*forged*/) { }
        // The loose parts just rose (the growth clock).
        virtual void OnGrowth(ImmoltharFight& /*fight*/) { }
        // The encounter ends: his death (won), a wipe or an evade. Undo everything here.
        virtual void OnEnd(ImmoltharFight& /*fight*/, bool /*won*/) { }
        // Extra entries for the bots' boss data; D9's are already in `d`.
        virtual void DescribeExtra(ImmoltharFight& /*fight*/, BossMechanics::Descriptor& /*d*/) { }
        // One line for `.dbtest diremaul immolthar state`.
        virtual std::string Describe() const { return {}; }
    };

    using ImmoltharHardModeFactory = std::function<std::unique_ptr<ImmoltharHardMode>(ImmoltharFight& fight)>;

    // D9H, from its AddSC_ function (once; a second call replaces the first; any AddSC_ order). Defined by D9.
    void RegisterImmoltharHardMode(ImmoltharHardModeFactory factory);
    // D9, at an armed pull: the registered package's object (nullptr: none registered, or it opted out).
    std::unique_ptr<ImmoltharHardMode> CreateImmoltharHardMode(ImmoltharFight& fight);
    bool ImmoltharHardModeRegistered();
    // The fight on `map` (nullptr between pulls or off map 429).
    ImmoltharFight* FindImmoltharFight(Map* map);
}

#endif
