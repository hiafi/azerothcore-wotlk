/*
 * mod-dungeon-bosses, Zul'Gurub D10: Hakkar's hard mode hooks (engine side). WP-D10 owns this file (the Scarlet
 * Monastery ThalnosFight.h pattern, HANDOFF section 3.5 rule 32; the Zul'Gurub VenoxisFight.h shape).
 *
 * The hard mode, Aspects (WP-D10H, heroic only; SPEC "Hard mode", HK9-HK18, rulings 139-143; HANDOFF section 3.7.10)
 * fights on D10's AI, boss_hakkar_rework, without editing it. Two interfaces:
 *
 *   HakkarHardMode    D10H's per-pull object. D10H registers a factory once, from AddSC_zg_hakkar_hard_mode:
 *                         ZgHakkar::RegisterHakkarHardMode([](Creature*) { return std::make_unique<X>(); },
 *                             ZgHakkarHardMode::kHealthPerPlayer);
 *                     The health per player is read by the raid frame before the pull's object exists, so it is
 *                     registered beside the factory (the spec: the heroic's 1,055,000 at every aspect count). On every
 *                     hard mode pull (heroic and at least one aspect latched: RaidBossAI::HardMode()) D10 asks the
 *                     factory for one and calls its hooks; on any other pull none is made (a latched pull with no
 *                     factory runs the plain heroic and logs a warning).
 *   HakkarFight       what D10's AI offers the hard mode during the pull (passed to every hook).
 *
 * What D10 does on a hard mode pull: the frame's pull line (hardmode=1 aspects=n), the kill slot (the instance; no
 * loot bit: section 7 #7 A puts the hard mode items in the ladder chest), the whole heroic (three Sons a cycle,
 * ruling 140; Dread; the clean feast; the spoiling plague). What D10 leaves to D10H: the aspects' marks and courses,
 * the loa drunk at each drink, the ladder chest (KT-R LootChest from OnKill), DATA_HAKKAR_LADDER and the Godslayer
 * title at a five-aspect kill (ZulGurubKit::GrantGodslayer, Df-21; DT-T's CharTitles 178).
 *
 * Hook order: OnEngage after D10's own pull (the ledger, the descriptor, the first drink registered). ConfigurePools
 * once, before the ledger registers (D10H's HolderAura for the Marks of Bethekk). ConfigureDrink before each drink's
 * soak window is registered (drink n's at drink n - 1's start; the first at the pull): D10H's Lead (Venom), OutBy and
 * Grow (the Serpent's Blood), HoldersStay. OnDrinkStart / OnDrinkEnd around each drink (after D10's own start: the
 * shares are taken, the favored paid, heroic Sons drunk dry; OnDrinkEnd after the taunt swap; the tenth drink never
 * ends). OnSonsSummoned once a wave, after the kill spots (the brood, the Oath). OnSonDamageTaken from a Son's
 * DamageTaken (the Oath clamps a lethal hit there); OnSonDied after D10 has laid its pool. OnUpdate every AI tick in
 * combat after D10's beats; OnBeat on the frame's 1 s beat after D10's (the pools, the jumps, Soul Flay).
 * OnMeleeHit from his DamageDealt on a melee swing (Lacerate). ConfigureDescriptor before D10's descriptor is set at
 * the pull and on every RefreshDescriptor. OnSummoned for every unit he summons. OnKill from D10's OnKill (loot adds
 * are allowed there: rule 1), before the frame's kill line. OnEnd from D10's OnFightEnd (death, evade, reset; `died`
 * on the kill), before D10 cancels its handles and the frame despawns the summons: undo every change made to him here.
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_HAKKAR_FIGHT_H
#define MOD_DUNGEON_BOSSES_ZG_HAKKAR_FIGHT_H

#include "BossMechanics.h"
#include "Define.h"
#include "HakkarLogic.h"
#include "ObjectGuid.h"
#include "Position.h"
#include "SharedDefines.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

class Creature;
class Player;
class Unit;
class WorldObject;

namespace DungeonKit
{
    class RaidBossAI;
}

namespace ZgHakkar
{
    class HakkarHardMode;

    // D10's AI, as the hard mode sees it during one pull.
    class HakkarFight
    {
    public:
        virtual ~HakkarFight() = default;

        virtual Creature* Hakkar() = 0;
        // The raid frame (LootChest, LootCount, AddLoot from OnKill; HardMode; Clamped).
        virtual DungeonKit::RaidBossAI& Frame() = 0;
        virtual bool Heroic() const = 0;
        // The pull's hard mode object (nullptr on a pull without it, or out of combat): D10H's `.dbtest zg hakkarhm`
        // reaches it through his AI (dynamic_cast<ZgHakkar::HakkarFight*>(boss->AI())).
        virtual HakkarHardMode* ActiveHardMode() = 0;
        // ms since the pull (the frame's clock); the cycle is CycleOf / OffsetIn of it (HakkarLogic.h).
        virtual uint32 FightMs() const = 0;
        // The frame's held count (unclamped) and 1 per k of it, clamped 10-40 (rule 11).
        virtual uint32 Held() const = 0;
        virtual uint32 Targets(uint32 perK) const = 0;
        // Drinks started so far (0 before the first at 60 s; the tenth never ends).
        virtual uint32 DrinksStarted() const = 0;
        virtual bool Drinking() const = 0;
        // Rule 14: alive, not game masters, on the deck (the outline with its z band): the picks' pool.
        virtual std::vector<Player*> DeckPlayers() = 0;

        // ---- the pools (the BM-Z3 ledger, its markers and D10's disc looks) ----
        virtual BossMechanics::MechanicHandle PoolLedger() const = 0;
        // A pool of `radius` at `at` (the floor's z found by D10), live now, with its disc. Its ledger id (0:
        // refused). D10H's spider pools are 4 yd (ruling 143).
        virtual uint32 AddPool(Position const& at, float radius, Unit const* source, char const* why) = 0;
        // Boiled away (HK10's Burning Wake): the ledger forgets it, its disc goes.
        virtual bool RemovePool(uint32 pool, char const* why) = 0;
        virtual bool SpoilPool(uint32 pool, Unit const* by, char const* why) = 0;
        // HK12: the new radius (0: no such pool); the disc follows. The ledger caps it (its MaxRadius, 16 yd).
        virtual float GrowPool(uint32 pool, float yd, char const* why) = 0;
        // The live pool holding `at` (a spoiled one first; nullptr: none). Valid until the next registry tick.
        virtual BossMechanics::Pools::Pool const* PoolAt(Position const& at) = 0;
        virtual BossMechanics::Pools::State const* Pools() = 0;

        // ---- the Sons ----
        // The live Sons of the fight (the scripted ones), oldest wave first.
        virtual std::vector<Creature*> Sons() = 0;
        // The guids of wave `wave`'s Sons (0-based; empty once gone).
        virtual std::vector<ObjectGuid> WaveSons(uint32 wave) const = 0;

        // ---- the kit ----
        // No melee from him until FightMs() >= `untilMs` (HK10: he leaves his tank to dive); he keeps his target.
        virtual void HoldMelee(uint32 untilMs) = 0;
        // A registry handle cancelled with the attempt.
        virtual void Track(BossMechanics::MechanicHandle handle) = 0;
        // A unit of the attempt not summoned by him: despawned with the attempt.
        virtual void TrackSummon(Creature* summon) = 0;
        // The deck's bot bounds (the outline polygon with its z band).
        virtual BossMechanics::SpotBounds const& DeckBounds() const = 0;
        // A point on the deck's floor near (x, y): the map's height there, else `fallback`.
        virtual Position OnDeckFloor(float x, float y, Position const& fallback) const = 0;
        // Re-sets his descriptor now (ConfigureDescriptor runs again).
        virtual void RefreshDescriptor() = 0;
        // His creature_text line `group` (Texts; D10H's own groups after kLastText), aimed at `target` when given.
        virtual void Say(uint8 group, WorldObject const* target = nullptr) = 0;
        // One INFO line "zg hakkar <mechanic> <detail>" in module.dungeonbosses (the cycle form adds his health).
        virtual void Log(char const* mechanic, std::string const& detail = {}) = 0;
        virtual void LogCycle(char const* mechanic, std::string const& detail = {}) = 0;
    };

    // D10H's hard mode for one pull. Every hook has a do-nothing default.
    class HakkarHardMode
    {
    public:
        virtual ~HakkarHardMode() = default;

        virtual void OnEngage(HakkarFight& /*fight*/) { }
        virtual void OnUpdate(HakkarFight& /*fight*/, uint32 /*diff*/) { }
        virtual void OnBeat(HakkarFight& /*fight*/) { }
        // Once at the pull, before the ledger registers (HK18: the Marks hold a pool, HolderAura).
        virtual void ConfigurePools(HakkarFight& /*fight*/, BossMechanics::Pools::Spec& /*spec*/) { }
        // Before drink n's soak window registers (n >= 1): HK11 Lead, HK12 OutBy and Grow, HK18 HoldersStay.
        virtual void ConfigureDrink(HakkarFight& /*fight*/, uint32 /*n*/, BossMechanics::Pools::DrinkSpec& /*s*/) { }
        // Drink n starts (after D10's start) and ends (after the taunt swap; never for the tenth).
        virtual void OnDrinkStart(HakkarFight& /*fight*/, uint32 /*n*/) { }
        virtual void OnDrinkEnd(HakkarFight& /*fight*/, uint32 /*n*/) { }
        // A Son's health per player (the spec's hard mode: 5,500; 0 keeps D10's heroic 5,000).
        virtual uint32 SonHealthPerPlayer(HakkarFight const& /*fight*/) const { return 0; }
        // A wave of Sons is up (0-based wave), their kill spots set: HK13 the brood, HK16 the Oath.
        virtual void OnSonsSummoned(HakkarFight& /*fight*/, std::vector<Creature*> const& /*sons*/,
            uint32 /*wave*/) { }
        // From a Son's DamageTaken: HK16 clamps a lethal hit here (an Oath not yet kept).
        virtual void OnSonDamageTaken(HakkarFight& /*fight*/, Creature* /*son*/, Unit* /*attacker*/,
            uint32& /*damage*/) { }
        // A Son died (`pool`: the pool D10 laid, 0 when none: a drunk-dry Son, a pool refused).
        virtual void OnSonDied(HakkarFight& /*fight*/, Creature* /*son*/, uint32 /*pool*/) { }
        // His melee swing landed on `victim` (HK15 Lacerate).
        virtual void OnMeleeHit(HakkarFight& /*fight*/, Unit* /*victim*/, uint32 /*damage*/) { }
        virtual void OnSummoned(HakkarFight& /*fight*/, Creature* /*summon*/) { }
        // A unit he summons for the hard mode joins the fight (DoZoneInCombat: the brood, the prowlers); stalkers,
        // cocoons and markers say no (the default). D10's own Sons always join, its pool discs never.
        virtual bool JoinsFight(Creature const* /*summon*/) const { return false; }
        virtual void ConfigureDescriptor(HakkarFight& /*fight*/, BossMechanics::Descriptor& /*d*/) { }
        // His death: the ladder chest (KT-R LootChest), DATA_HAKKAR_LADDER, Godslayer at five aspects (Df-21).
        virtual void OnKill(HakkarFight& /*fight*/) { }
        // Death (`died`), evade or reset. Undo every change made to him here.
        virtual void OnEnd(HakkarFight& /*fight*/, bool /*died*/) { }
        // One line for `.dbtest zg hakkar state`.
        virtual std::string StateLine() const { return {}; }
    };

    using HakkarHardModeFactory = std::function<std::unique_ptr<HakkarHardMode>(Creature* boss)>;

    // D10H, once from its AddSC (a second call replaces the first). `healthPerPlayer` 0 keeps the heroic's.
    void RegisterHakkarHardMode(HakkarHardModeFactory factory, uint32 healthPerPlayer);
    bool HasHakkarHardMode();
    uint32 HakkarHardModeHealthPerPlayer();
    std::unique_ptr<HakkarHardMode> CreateHakkarHardMode(Creature* boss);
}

#endif
