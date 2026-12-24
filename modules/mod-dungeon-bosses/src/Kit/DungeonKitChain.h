/*
 * mod-dungeon-bosses, the shared dungeon kit (Molten Core WP KT-MC, F28): a burning chain between two moving units.
 * Anyone but its ends who crosses it is hit once per crossing (the rules: DungeonKitCrossingLogic.h). Golemagg's
 * chains from each Core Rager to him, the brand of Theri between two players.
 *
 *   judge   every 100 ms while lit, over the living players on the owner's map; the hit is a RegistryHit (the tank
 *           row, Weakened, the ledger and the failure feed as any mechanic). Never through the registry zone itself: a
 *           persistent zone would tick on whoever stands in it.
 *   bots    one registry Line between the two units (LiveLength, no damage of its own, NoCross), kept only while the
 *           chain is lit. An end that is a player is kept out of its own chain's avoidance by `excludeAuras` (an aura
 *           both ends carry).
 *   lit     SetLit(false) leaves the chain cold: no hit, no bot zone (Golemagg's slack chain). Its look is the
 *           script's.
 *   warn    with spec.warn (from Start) or SetLit's `warn` (from a relight) the chain stays cold for that long: no hit,
 *           while the bots already see its line and step out. Then it is lit; whoever still stands in it is hit. Part
 *           of its life. SetLit(true) while it warns changes nothing, SetLit(false) calls the warning off.
 *   ends    a chain whose end dies or leaves the map is over (onEnd), as is one past its life.
 *
 *     DungeonKit::LiveChain _chain;
 *     _chain.Start(me, dog, me, { .width = 2.f, .pct = 40.f, .spellId = SPELL_CHAIN_HIT, .tag = GL4 });
 *     _chain.SetLit(me, dog->GetExactDist2d(me) > 30.f, 2s);    // every tick; only a change counts
 *     _chain.Update(me, diff);
 *     _chain.Stop(me);                                                     // OnFightEnd
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_CHAIN_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_CHAIN_H

#include "BossMechanics.h"
#include "Define.h"
#include "DungeonKitCrossingLogic.h"
#include "Duration.h"
#include "ObjectGuid.h"
#include <functional>
#include <vector>

class Creature;
class Unit;

namespace DungeonKit
{
    struct ChainSpec
    {
        float width = 2.f;                  // yd, the whole line
        float zBand = 6.f;                  // yd above or below the line's height that still cross it
        Milliseconds life{ 0 };             // 0: until Stop or an end is gone
        Milliseconds warn{ 0 };             // from Start to the first judged poll; 0: lit at once
        bool cold = false;                  // Start leaves it cold (`warn` unused) until the first SetLit(true)
        float pct = 40.f;                   // % of the reference non-tank row
        float tankPct = -1.f;               // >= 0: the tank takes this % of tank health instead
        uint8 school = 2;                   // SPELL_SCHOOL_FIRE
        uint32 spellId = 0;                 // a dungeon copy of the resolve spell
        bool weakened = true;
        uint32 tag = 0;
        std::vector<uint32> excludeAuras;   // carriers are never judged and never avoid it (both ends' own aura)
        // Capture guids or the owning AI only.
        std::function<void(Unit* hit)> onCross;
        std::function<void(ObjectGuid a, ObjectGuid b, bool gone)> onEnd;   // `gone`: an end died or left
    };

    class LiveChain
    {
    public:
        static constexpr uint32 kPollMs = 100;
        static constexpr Milliseconds kWholeFight{ 4 * 3600 * 1000 };

        // Between `a` and `b` (either may be a player or a creature), lit at once, after spec.warn, or cold. False:
        // a side is missing.
        bool Start(Creature* owner, Unit* a, Unit* b, ChainSpec spec);
        // `warn`: how long the relit chain stays harmless while the bots already see it. Only a change counts: call it
        // every tick if you like.
        void SetLit(Creature* owner, bool lit, Milliseconds warn = Milliseconds(0));
        void Update(Creature* owner, uint32 diff);
        void Stop(Creature* owner);         // no onEnd

        bool Active() const { return _active; }
        bool Lit() const { return _active && _light.Lit(); }            // it burns: whoever crosses it is hit
        bool Warning() const { return _active && _light.Warning(); }    // it is about to
        ObjectGuid A() const { return _a; }
        ObjectGuid B() const { return _b; }
        uint32 AgeMs() const { return _ageMs; }
        // How long it has lain within `radius` of `center` without a break; counted at each poll. Reset by a miss.
        uint32 AcrossMs(Creature* owner, Position const& center, float radius);

    private:
        void Light(Creature* owner, Unit* a, Unit* b, Milliseconds warn);
        void Unlight(Creature* owner);
        void Finish(Creature* owner, bool gone);

        ChainSpec _spec;
        ObjectGuid _a;
        ObjectGuid _b;
        CrossingJudge _judge;
        ChainLight _light;
        LiesAcross _across;
        BossMechanics::MechanicHandle _zone;
        uint32 _pollMs = 0;
        uint32 _ageMs = 0;
        uint32 _acrossAtMs = 0;
        bool _active = false;
    };
}

#endif
