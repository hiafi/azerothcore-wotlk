/*
 * mod-dungeon-bosses, Molten Core: linked portals (HANDOFF 3.11 "Portal pair", built by D5 for Shazzrah and exported).
 * A player who clicks one end comes out of its partner, at once or after a hold in transit.
 *
 * The body is a creature of the caller's slice: faction 35 and selectable, ScriptName kPortalScript, and one
 * npc_spellclick_spells row (cast_flags 1, user_type 0; the spell is an instant with no effect: the client shows no
 * click cursor without a row). This file sets the spellclick flag while the end has a partner. Bots never click: the
 * script sends them in with Enter().
 *
 *     PortalSpec spec;
 *     spec.entry = NPC_MY_GATE;
 *     _portals.Configure(spec);                                   // at the pull
 *     uint32 const a = _portals.Open(me, spotA);
 *     uint32 const b = _portals.Open(me, spotB);
 *     _portals.Link(me, a, b, kDisplayPortalBlue);                // or OpenPair(me, spotA, spotB, display)
 *     _portals.Update(me, diff);                                  // every UpdateFight
 *     _portals.ClosePair(me, a);                                  // one pair
 *     _portals.Clear(me);                                         // OnFightEnd: everything
 *
 * Clicks wait in the portal's own AI and are read by Update, so every callback runs inside the owner's update, never
 * inside a packet or the registry's. A held traveler stands at the end they went into, rooted, unseen and (parkSpell,
 * shelterSpell) unable to act or be hurt: no invisibility, no immunity, so their threat stays. Every way out of the
 * hold strips both auras; the auras' own durations are the last net. Callbacks capture guids or the owning AI only.
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_PORTAL_PAIRS_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_PORTAL_PAIRS_H

#include "Define.h"
#include "ObjectGuid.h"
#include "PortalPairsLogic.h"
#include "Position.h"
#include <functional>
#include <utility>
#include <vector>

class Creature;
class Player;

namespace MoltenCoreKit
{
    inline constexpr char kPortalScript[] = "npc_mcore_portal";
    // A verdict's hold: until Release().
    constexpr uint32 kHeldInTransit = 0xFFFFFFFF;

    // What going in means now.
    struct PortalVerdict
    {
        uint32 holdMs = 0;                      // 0: out of the partner at once
        bool exposed = false;                   // a hit is on its way: the shelter waits kExposedMs for it
    };

    struct PortalSpec
    {
        uint32 entry = 0;
        float scale = 0.35f;
        float useYd = 8.f;                      // a click counts this near (2D)
        uint32 againMs = 1000;                  // the same player, after coming out
        float exitYd = 3.f;                     // they stand this far round the partner
        uint32 parkSpell = 0;                   // on a held traveler; 0: nobody is ever held
        uint32 shelterSpell = 0;                // on a held traveler with no hit on its way; 0: none
        uint32 gateLook = 0;                    // cast by a traveler on themself, in and out; 0: none
        // Before the travel. Unset: straight through.
        std::function<PortalVerdict(Player* player, uint32 from, uint32 to)> onEnter;
        // They came out of `to` together (a wave of one outside a hold). Their position is the server's to send: a
        // real client confirms it a moment later, so aim at the portal, not at the players.
        std::function<void(std::vector<ObjectGuid> const& players, uint32 to)> onExit;
    };

    class PortalPairs
    {
    public:
        static constexpr uint32 kExposedMs = 600;

        PortalPairs() = default;
        PortalPairs(PortalPairs const&) = delete;
        PortalPairs& operator=(PortalPairs const&) = delete;

        void Configure(PortalSpec spec) { _spec = std::move(spec); }

        // A portal at `at`, linked to nothing and not clickable yet. Its number, or kNoPortal.
        uint32 Open(Creature* owner, Position const& at);
        // One pair in one color; an end's old pair is unlinked (that partner stays, dark to clicks).
        bool Link(Creature* owner, uint32 a, uint32 b, uint32 displayId);
        // Open twice and Link. Its first end, or kNoPortal (nothing left behind).
        uint32 OpenPair(Creature* owner, Position const& a, Position const& b, uint32 displayId);
        // Both ends go. Whoever is held between them steps out where they went in.
        void ClosePair(Creature* owner, uint32 end);

        // Sends a player in, as their click would. False: not linked, held already, or not a living player here.
        bool Enter(Creature* owner, Player* player, uint32 end);
        // Everyone held until now comes out, a wave for each end.
        void Release(Creature* owner);
        // Takes the shelter off these for kExposedMs, so a hit registered now reaches them.
        void Expose(Creature* owner, GuidSet const& players);

        void Update(Creature* owner, uint32 diff);
        // Every end path: the held are freed where they stand and every portal goes. No callback.
        void Clear(Creature* owner);

        bool Inside(ObjectGuid player) const;
        GuidSet Held() const;
        GuidSet HeldIn(uint32 end) const;                   // in the pair of `end`, whichever end they took
        std::size_t Count() const { return _ends.size(); }  // ends opened, closed ones included
        uint32 Partner(uint32 end) const { return _links.Partner(end); }
        Position At(uint32 end) const;
        Creature* Body(Creature const* owner, uint32 end) const;

    private:
        struct End
        {
            ObjectGuid body;
            Position at;
        };

        struct Traveler
        {
            ObjectGuid guid;
            uint32 from = kNoPortal;
            uint32 to = kNoPortal;
            uint32 leftMs = 0;                  // kHeldInTransit: until Release
            uint32 exposedMs = 0;
        };

        void SetClickable(Creature const* owner, uint32 end, bool on) const;
        void Free(Creature const* owner, ObjectGuid guid) const;
        void ComeOut(Creature* owner, std::vector<ObjectGuid> const& players, uint32 to);
        void Leave(Creature* owner, std::vector<Traveler> const& out);

        PortalSpec _spec;
        PortalLinks _links;
        std::vector<End> _ends;
        std::vector<Traveler> _held;
        std::vector<std::pair<ObjectGuid, uint32>> _justOut;
    };
}

// The portals' AI. Called from AddSC_boss_shazzrah_rework; any boss of the folder may use the script.
void AddSC_mcore_portal_pairs();

#endif
