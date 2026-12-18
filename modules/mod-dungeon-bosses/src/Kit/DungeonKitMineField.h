/*
 * mod-dungeon-bosses, the shared dungeon kit: a mine field with no cap (Maraudon KT-MAR, F80 and HANDOFF section 7
 * #8 A: Gizlock heroic's Chain Reaction and Mine, Not Yours, about 60 mines by 2 minutes). TwoRingMines costs two
 * registry mechanics a mine against BossMechanics.MaxActivePerMap 256; this field is ONE registry ZoneSet however many
 * mines it holds (MechanicZoneSet.h: bots see the nearest Bots.ZoneSetMaxCircles circles, 24). The pure rules are
 * DungeonKitMineLogic.h (MineBook, MineDwell, ChainTargets, DiggersWithin, DigStep, MineDig, InBlast).
 *
 *   MineField  per mine: a circle of the field's ZoneSet (radius hazardYd, the blast's by default; no damage: a bot
 *              hazard only; no ring unless spec.rings: nothing shows, the WP's own look does), live once armed (the
 *              bots see it coming over the arming, ZoneSets HotWindows). The field polls every pollMs: a living
 *              player (no GM) within triggerYd and zBand of an armed mine for `grace` sets it off. A blast hits every
 *              player inside blastYd (RegistryHit: damage, Weakened, rider, ledger) and, with chainYd, queues every
 *              mine within chainYd for the NEXT Update (Chain Reaction: one ring of the chain per update, never
 *              inside a registry callback). Detonate / DetonateWhere (the Dragon Gun's sweep) blow mines up now.
 *              Dig: the MineDigSpec dig (the same as TwoRingMines::Dig); a digging mine's position moves every Update
 *              (its trigger polls there) and its bots' circle follows every dig step (ZoneSetRemove + ZoneSetAdd).
 *
 * Owned by one AI: Configure at the pull, Update from UpdateAI, Clear from Reset, JustDied and EnterEvadeMode (Clear
 * cancels the ZoneSet). Lambdas capture guids only.
 *
 *     DungeonKit::MineField _field;                       // heroic only (normal keeps TwoRingMines, cap 16)
 *     _field.Configure({ .triggerYd = 3.f, .blastYd = 5.f, .arm = 3000ms, .chainYd = 8.f, .pct = 70.f,
 *         .tag = TAG_MINE, .dungeon = MaraudonRework::kLogDungeon, .boss = "gizlock", .name = "mine" });
 *     _field.Add(me, landing);                            // each mine a Bomb scatters
 *     _field.Dig(me, marked, { .withinYd = 20.f, .speed = 3.5f, .duration = 8000ms });   // Mine, Not Yours
 *     _field.DetonateWhere(me, [&](uint32, Position const& at) { return InCone(at); });  // the gun's sweep
 *
 * Engine order each Update (M16): the clock; the queued chain blasts (the last update's ring); the expired lives; the
 * trigger poll (every pollMs) and its blasts; the dig's step (positions, then the bots' circles every step).
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_MINE_FIELD_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_MINE_FIELD_H

#include "BossMechanics.h"
#include "DungeonKitMineLogic.h"
#include "DungeonKitMines.h"
#include "Duration.h"
#include "ObjectGuid.h"
#include "Position.h"
#include <functional>
#include <optional>
#include <vector>

class Creature;
class Unit;

namespace DungeonKit
{
    struct MineFieldSpec
    {
        float triggerYd = 3.f;
        float blastYd = 5.f;
        float zBand = 6.f;                      // the trigger's, the blast's and the chain's height band
        Milliseconds arm{ 3000 };
        Milliseconds grace{ 0 };                // inside the armed trigger ring this long sets it off (0: at once)
        Milliseconds life{ 0 };                 // then it goes without a blast (0: until set off, Remove or Clear)
        float hazardYd = 0.f;                   // the bots' circle (0: blastYd)
        float chainYd = 0.f;                    // Chain Reaction: a blast sets off the mines this close (0: none)
        bool chainArmedOnly = false;            // the chain takes arming mines too (false) or armed ones only
        // The blast (RegistryHit on the players inside blastYd).
        float pct = 35.f;                       // % of the reference non-tank row
        float tankPct = -1.f;                   // >= 0: the tank takes this % of tank health instead
        uint8 school = 0;
        uint32 spellId = 0;                     // a dungeon copy of the resolve spell (0: by school)
        bool weakened = true;
        uint32 rider = 0;
        uint32 tag = 0;                         // the ZoneSet's tag and the blast's
        bool rings = false;                     // ZoneSet rings (one per mine, within the map's budget)
        std::optional<BossMechanics::Color> color;
        Milliseconds poll{ 250 };               // the trigger poll
        // Extra options on the ZoneSet at its registration (Crossable, Eligible ...). Capture guids only.
        std::function<void(BossMechanics::MechanicRef&)> configureSet;
        std::function<void(Unit* hit)> onHit;   // a registry callback per player hit. Capture guids only.
        // After each blast, from Update / Detonate (not a registry callback): who was inside, and why it blew
        // (tripped: a player; else a chain or a Detonate). Capture guids only.
        std::function<void(Creature* owner, uint32 id, Position const& at, GuidSet const& hit, bool tripped)> onBlast;
        char const* dungeon = "kit";            // LogMechanic: "<dungeon> <boss> <name>-add|-blast|-fizzle|-dig"
        char const* boss = "field";
        char const* name = "mine";
    };

    class MineField
    {
    public:
        void Configure(MineFieldSpec spec);
        MineFieldSpec const& Spec() const { return _spec; }

        // Lays a mine at `at` (its z is the floor). Returns its id (0: refused: no owner, bad rings, no ZoneSet).
        uint32 Add(Creature* owner, Position const& at);
        void Update(Creature* owner, uint32 diff);
        // Blows mine `id` up now, armed or not (its chain waits for the next Update). False: no such mine.
        bool Detonate(Creature* owner, uint32 id);
        // Blows up every mine `pred` holds for now (armed ones only with armedOnly). Returns how many.
        uint32 DetonateWhere(Creature* owner, std::function<bool(uint32 id, Position const& at)> const& pred,
            bool armedOnly = false);
        // Moves mine `id` to `to` now (its arming kept; its bots' circle moves at once). False: no such mine.
        bool Move(Creature* owner, uint32 id, Position const& to);
        // A dig toward `goal` (MineDigSpec; a running dig is replaced). Returns how many mines dig.
        uint32 Dig(Creature* owner, Unit* goal, MineDigSpec spec);
        void StopDig(Creature* owner);
        bool Digging(uint32 id) const { return _dig.Digging(id); }
        bool DigActive() const { return static_cast<bool>(_digGoal); }
        // Mine `id` goes without a blast.
        void Remove(Creature* owner, uint32 id);
        // Every mine goes, the ZoneSet is canceled, the dig ends.
        void Clear(Creature* owner);

        std::size_t Count() const { return _mines.size(); }
        std::size_t ArmedCount() const { return _book.ArmedCount(_nowMs); }
        bool Armed(uint32 id) const { return _book.Armed(id, _nowMs); }
        std::vector<uint32> Ids() const { return _book.Ids(); }
        std::optional<Position> PositionOf(uint32 id) const;
        std::vector<MineSpot> Spots() const;
        std::size_t QueuedChain() const { return _chain.size(); }
        BossMechanics::MechanicHandle Set() const { return _set; }

    private:
        struct Entry
        {
            uint32 id = 0;
            Position at;
            uint32 circle = 0;      // its ZoneSet circle (0: none now)
        };

        bool EnsureSet(Creature* owner);
        void PlaceCircle(Creature* owner, Entry& e);
        void Blast(Creature* owner, uint32 id, bool tripped);
        void Drop(Creature* owner, uint32 id);
        void Poll(Creature* owner);
        void StepDig(Creature* owner, uint32 diff);
        void EndDig(Creature* owner, char const* why);
        void FinishDig(Creature* owner, char const* why, std::vector<uint32> const& diggers);
        Entry* Find(uint32 id);

        MineFieldSpec _spec;
        MineBook _book;
        MineDwell _dwell;
        std::vector<Entry> _mines;
        std::vector<uint32> _chain;             // set off by the last update's blasts
        BossMechanics::MechanicHandle _set;
        uint32 _nextId = 1;
        uint32 _nowMs = 0;
        uint32 _pollMs = 0;
        MineDig _dig;
        MineDigSpec _digSpec;
        ObjectGuid _digGoal;
        uint32 _digStepMs = 0;
    };
}

#endif
