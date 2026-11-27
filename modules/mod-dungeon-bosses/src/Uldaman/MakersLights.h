/*
 * mod-dungeon-bosses, Uldaman: the Makers' Lights contract (handoff section 3.2 item 7, s7 #8 A, FACTS-FRAMEWORK F59):
 * Ironaya's Infusion of the Makers (IR1) and Hammer of the Makers (IR2) as a helper any boss AI can call, so the hard
 * mode (D9H, The Makers' Lights: HM1 Infusion returns, HM3 Hammers of the Makers) reuses them with Archaedas as the
 * owner instead of a second copy. The pure half is MakersLightsLogic.h.
 *
 * Ownership: WP-S0 wrote these declarations and inert stubs (MakersLights.cpp) so every file links before D3 reports;
 * WP-D3 implements them first, before the rest of Ironaya's fight (handoff 4.1 "Order"), and owns MakersLights.cpp,
 * MakersLightsLogic.h and their test; the declarations here stay shared (a change is a "Shared-file request": D9H
 * builds against them).
 *
 * Rules for both pieces:
 * - owner: the boss whose hits, auras and registry shapes they are (stored as a guid); every percent goes through
 *   RefFlatOn with the owner (rule 2); numbers only through the spec structs (the hard mode passes its own);
 * - Update(diff) from the owner's tick; Clear() undoes everything (auras, registry handles, markers, latches), safe
 *   twice and with the owner gone; the owner calls it from its reset, evade and death (RB-1);
 * - one log line per firing ("uldaman-build <bossKey> <mechanic> ..."); aura amounts reasserted each second (rule 25);
 * - the colors are read from the Infusion auras (Eligibility{auraSpell, minStacks 1} / {auraSpell, maxStacks 0},
 *   rule 43): one function gives the pick set, the hit set and the avoid set (RB-36);
 * - section 3 is two floors: Archaedas's hammers keep to his floor (rule 39, UldamanRework::SameFloor).
 *
 *   InfusionFrame   IR1 / HM1. Assign at the pull, Reshuffle after each Judgment (Ironaya) or every 40 s (the hard
 *                   mode), Flip a player whose Makers' Brand expired (until the next reshuffle), ColorOf / PlayersOf.
 *   MakersHammer    IR2 / HM3. Cast(color, target): the bar, the colored circle at the target's spot, the registry Soak
 *                   for its color and Zone for the other color at the bar's start, resolved at its end: its color
 *                   inside splits soakPct, the other color inside takes otherColorPct plus Weakened, nobody of its
 *                   color inside: unsoakedPct to every player.
 */

#ifndef MOD_DUNGEON_BOSSES_ULDAMAN_MAKERS_LIGHTS_H
#define MOD_DUNGEON_BOSSES_ULDAMAN_MAKERS_LIGHTS_H

#include "Define.h"
#include "MakersLightsLogic.h"
#include "MechanicRegistry.h"
#include <memory>
#include <optional>
#include <string>
#include <vector>

class Creature;
class Player;
class Unit;

namespace MakersLights
{
    // The Infusion auras are fixed (SPELL_INFUSION_HOLY / SPELL_INFUSION_ARCANE, MakersLightsLogic.h AuraOf): one pair
    // for every owner, so the frame, the hammer's registry eligibility and any AuraOf() a caller reads agree (rule 43).
    struct InfusionSpec
    {
        std::optional<uint8> reshuffleText;     // the owner's creature_text group (Ironaya 4, Archaedas 7)
        char const* bossKey = "ironaya";        // the log key
    };

    class InfusionFrame
    {
    public:
        virtual ~InfusionFrame() = default;

        // The pull: every player of `players` is Holy or Arcane (AssignColors: 2 / 3, the tank and the healer apart).
        virtual void Assign(std::vector<Player*> const& players) = 0;
        // A new split with the reshuffle emote (a Brand's flip ends here).
        virtual void Reshuffle(std::vector<Player*> const& players) = 0;
        // A Makers' Brand expired on `player`: their color flips until the next reshuffle.
        virtual void Flip(Player* player) = 0;
        virtual Color ColorOf(Unit const* unit) const = 0;
        // The assigned players wearing `color` who are alive, in combat with the owner and on its floor (rule 39).
        virtual std::vector<Player*> PlayersOf(Color color) = 0;
        virtual void Update(uint32 diff) = 0;
        virtual void Clear() = 0;
        virtual std::string Describe() const = 0;
    };

    // Never nullptr.
    std::unique_ptr<InfusionFrame> MakeInfusionFrame(Creature* owner, InfusionSpec const& spec);

    struct HammerSpec
    {
        uint32 castSpell = 0;               // the owner's bar spell (InterruptFlags 0: the kick table); 0: no bar
        // The owner casting something else when a hammer comes due: false refuses the hammer (Ironaya retries on
        // her next tick), true lets it fall with no bar of its own (ruling 33: Archaedas's hammers on top of Tremor).
        // With castSpell 0 a hammer is never refused for the owner's cast.
        bool fallOverOwnerCast = false;
        uint32 castMs = 3000;
        float radius = 8.f;
        float soakPct = 75.f;               // its color's total, split evenly (IR2 N 75 / H 100; HM3 100)
        float otherColorPct = 40.f;         // the other color inside (IR2 N 40 / H 45; HM3 45), plus Weakened
        float unsoakedPct = 25.f;           // nobody of its color inside: to every player (IR2 N 25 / H 40; HM3 40)
        bool weakenOtherColor = true;
        std::optional<uint8> holyText;      // the owner's emote naming the color (Ironaya 1 / 2, Archaedas 8 / 9)
        std::optional<uint8> arcaneText;
        char const* bossKey = "ironaya";
        std::optional<BossMechanics::SpotBounds> within;   // the bots' bounds (rule 14)
        // The drill's registry tags (LESSONS A.3 #4): the Soak of its color and the other color's Zone. Unset: the
        // owner's default (TagsFor: Ironaya 40 / 41, anyone else 0). D9H sets its pair from G1's 120-139 block.
        std::optional<uint32> soakTag;
        std::optional<uint32> zoneTag;
    };

    class MakersHammer
    {
    public:
        virtual ~MakersHammer() = default;

        // One hammer of `color` at `target`'s spot (tank included). False: refused (a hammer of that color in flight,
        // no target, the owner casting something else unless fallOverOwnerCast or castSpell 0, a bar refused).
        virtual bool Cast(Color color, Unit* target) = 0;
        virtual bool Casting() const = 0;
        virtual void Update(uint32 diff) = 0;
        virtual void Clear() = 0;
        virtual std::string Describe() const = 0;
    };

    // Never nullptr. `colors` must outlive the hammer.
    std::unique_ptr<MakersHammer> MakeMakersHammer(Creature* owner, InfusionFrame& colors, HammerSpec const& spec);
}

#endif
