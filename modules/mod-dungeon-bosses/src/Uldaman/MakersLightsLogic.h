/*
 * mod-dungeon-bosses, Uldaman: the Makers' Lights, pure half (handoff section 3.2 item 7, s7 #8 A, #26 (f) A, #27 A,
 * FACTS-FRAMEWORK F17, F18, F59; SP IR1, IR2, HM1, HM3; rules 2, 17, 22, 25, 27, 43; RB-36): the two colors, their
 * aura ids, the 2 / 3 split with the tank and the healer apart, a late joiner's color, the hammer's spells and looks,
 * its outcome (the split, or the unsoaked group hit), the marker colors (one constant swaps Holy to white) and the
 * registry tags per owner. WP-S0 wrote the contract; WP-D3 implemented it and owns this file, MakersLights.cpp and
 * tests/uldaman_makers_lights_test.cpp; D9H calls it with Archaedas as the owner. The engine half is MakersLights.h.
 *
 * One rule for every color read (rule 43, RB-36): a player's color is the Infusion aura they carry. The registry's
 * eligibility (Eligibility{AuraOf(c), minStacks 1} for a hammer's soak, {AuraOf(c), maxStacks 0} for the other color's
 * zone), the script's split and a late joiner's pick all read that aura (InfusionFrame::ColorOf, MakersLights.cpp).
 *
 * No stock code is mirrored (a new mechanic of the spec).
 */

#ifndef MOD_DUNGEON_BOSSES_ULDAMAN_MAKERS_LIGHTS_LOGIC_H
#define MOD_DUNGEON_BOSSES_ULDAMAN_MAKERS_LIGHTS_LOGIC_H

#include "UldamanRework.h"
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace MakersLights
{
    enum class Color : std::uint8_t
    {
        None    = 0,
        Holy    = 1,    // gold (BM yellow; one constant swaps it to white, s7 #27 A)
        Arcane  = 2,    // violet (BM purple)
    };

    constexpr Color Other(Color c)
    {
        return c == Color::Holy ? Color::Arcane : c == Color::Arcane ? Color::Holy : Color::None;
    }

    constexpr char const* ColorName(Color c)
    {
        return c == Color::Holy ? "holy" : c == Color::Arcane ? "arcane" : "none";
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (inside D3's slice, UldamanRework.h kSpellsIronaya; declared in apps/dbc-tools source/npcs/uldaman/
    // ironaya.py, whose test pins each id). Ironaya's own spells are IronayaLogic.h's.
    // ----------------------------------------------------------------------------------------------------------------

    // The Infusion auras (DUMMY, not dispellable, NO_IMMUNITIES, cannot be canceled: rule 27, 43): D3 declares their
    // rows. Bots read them through Eligibility{auraSpell} (rule 43); D9H reuses them as they are.
    std::uint32_t constexpr SPELL_INFUSION_HOLY = 214820;
    std::uint32_t constexpr SPELL_INFUSION_ARCANE = 214821;
    static_assert(UldamanRework::kSpellsIronaya.Contains(SPELL_INFUSION_HOLY)
        && UldamanRework::kSpellsIronaya.Contains(SPELL_INFUSION_ARCANE), "D3's slice");

    // The hammer's hits, the same for every owner (the hard mode's hammers are "Hammer of the Makers" too): the split
    // share and the unsoaked group hit are script hits (the amount a percent of the owner's reference row, the tank row
    // on the tank: RefFlatOn, rules 2 and 17); the other color's hit is the registry's resolve copy, with Weakened.
    std::uint32_t constexpr SPELL_HAMMER_SHARE_HOLY = 214830;       // script hit, Holy
    std::uint32_t constexpr SPELL_HAMMER_SHARE_ARCANE = 214831;     // script hit, Arcane
    std::uint32_t constexpr SPELL_HAMMER_OTHER_HOLY = 214832;       // resolve copy, Holy (a Holy hammer's other color)
    std::uint32_t constexpr SPELL_HAMMER_OTHER_ARCANE = 214833;     // resolve copy, Arcane
    std::uint32_t constexpr SPELL_HAMMER_FALL_LOOK = 214834;        // the falling gold hammer (SV 90044), on the disc
    std::uint32_t constexpr SPELL_HAMMER_BURST_LOOK = 214835;       // its burst (SV 90045) at the resolve
    static_assert(UldamanRework::kSpellsIronaya.Contains(SPELL_HAMMER_SHARE_HOLY)
        && UldamanRework::kSpellsIronaya.Contains(SPELL_HAMMER_BURST_LOOK), "D3's slice");

    constexpr std::uint32_t AuraOf(Color c)
    {
        return c == Color::Holy ? SPELL_INFUSION_HOLY : c == Color::Arcane ? SPELL_INFUSION_ARCANE : 0;
    }

    constexpr std::uint32_t ShareSpellOf(Color c)
    {
        return c == Color::Arcane ? SPELL_HAMMER_SHARE_ARCANE : SPELL_HAMMER_SHARE_HOLY;
    }

    constexpr std::uint32_t OtherColorSpellOf(Color c)
    {
        return c == Color::Arcane ? SPELL_HAMMER_OTHER_ARCANE : SPELL_HAMMER_OTHER_HOLY;
    }

    // The Infusion frame's beat (rule 25): a missing aura on an assigned living player is put back (a battle rez), a
    // late joiner gets a color, and every aura's life is refreshed. The aura lasts kInfusionAuraMs, so an Infusion
    // whose owner went without a Clear (a GM delete) fades in two minutes instead of lasting forever (RB-1).
    std::uint32_t constexpr kInfusionReassertMs = 1000;
    std::uint32_t constexpr kInfusionAuraMs = 120000;
    static_assert(kInfusionAuraMs > 10 * kInfusionReassertMs, "the beat refreshes it long before it fades");

    // ----------------------------------------------------------------------------------------------------------------
    // Looks: the colored ground discs (VISUALS C1, V's _visuals.py DISPLAY_HOLY_DISC / DISPLAY_ARCANE_DISC: 9.6 yd
    // quads at scale 1, creature scale = radius / 4.8), worn by the rune stalker 301221 under each hammer and each of
    // Ironaya's runes. The BM marker colors (s7 #27 A): Holy yellow, one constant to white if yellow is lost on the
    // sand floor (V's HOLY_MARKER_COLOR mirrored here: the one C++ switch); Arcane purple.
    // ----------------------------------------------------------------------------------------------------------------
    std::uint32_t constexpr DISPLAY_HOLY_DISC = 90870;
    std::uint32_t constexpr DISPLAY_ARCANE_DISC = 90871;
    float constexpr kDiscYdPerScale = 4.8f;

    constexpr float DiscScale(float radiusYd)
    {
        return radiusYd / kDiscYdPerScale;
    }

    constexpr std::uint32_t DiscDisplayOf(Color c)
    {
        return c == Color::Arcane ? DISPLAY_ARCANE_DISC : DISPLAY_HOLY_DISC;
    }

    enum class Marker : std::uint8_t
    {
        Yellow,
        White,
        Purple,
    };
    Marker constexpr kHolyMarker = Marker::Yellow;      // V: HOLY_MARKER_COLOR = "yellow" (the switch: Marker::White)
    Marker constexpr kArcaneMarker = Marker::Purple;    // V: ARCANE_MARKER_COLOR = "purple"

    constexpr Marker MarkerOf(Color c)
    {
        return c == Color::Arcane ? kArcaneMarker : kHolyMarker;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The registry tags of a hammer by its owner's entry (the drill's tag blocks, LESSONS A.3 #4; G1: Ironaya 40-59,
    // the Makers' Lights 120-139). Ironaya: Soak/40 a hammer its color did not fill, Zone/41 the other color inside.
    // The hard mode's pair is D9H's to name: it sets HammerSpec::soakTag / zoneTag, which win over this lookup
    // (HammerTagsOf); an owner with neither posts 0 (untagged).
    // ----------------------------------------------------------------------------------------------------------------
    struct HammerTags
    {
        std::uint32_t soak = 0;
        std::uint32_t zone = 0;
    };

    std::uint32_t constexpr kTagIronayaHammerSoak = 40;
    std::uint32_t constexpr kTagIronayaHammerZone = 41;

    constexpr HammerTags TagsFor(std::uint32_t ownerEntry)
    {
        if (ownerEntry == UldamanRework::NPC_IRONAYA)
            return { kTagIronayaHammerSoak, kTagIronayaHammerZone };
        return {};
    }

    // A spec's own tags win over the owner's default, each on its own.
    constexpr HammerTags HammerTagsOf(std::uint32_t ownerEntry, std::optional<std::uint32_t> soakTag,
        std::optional<std::uint32_t> zoneTag)
    {
        HammerTags out = TagsFor(ownerEntry);
        if (soakTag)
            out.soak = *soakTag;
        if (zoneTag)
            out.zone = *zoneTag;
        return out;
    }

    // The hammer's bar when Cast is called (ruling 33: the hard mode's hammers fall on top of Archaedas's Tremor).
    // A second hammer of the same beat rides the first's bar; with no bar spell, or while the owner casts something
    // else and the spec lets the hammer fall over it, the hammer has no bar of its own (the registry shapes and the
    // helper's clock resolve it either way); otherwise a busy owner refuses it (Ironaya: her tick retries).
    enum class HammerBar : std::uint8_t
    {
        Own,        // cast the bar spell
        None,       // no bar: the hammer falls on its clock
        Refuse,     // the owner is casting and the spec does not fall over it
    };

    constexpr HammerBar HammerBarFor(bool hasBarSpell, bool ridesBar, bool ownerCasting, bool fallOverOwnerCast)
    {
        if (ridesBar || !hasBarSpell)
            return HammerBar::None;
        if (!ownerCasting)
            return HammerBar::Own;
        return fallOverOwnerCast ? HammerBar::None : HammerBar::Refuse;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // IR1 / HM1: the split
    // ----------------------------------------------------------------------------------------------------------------

    // One fight player as the split sees them.
    struct Member
    {
        std::uint64_t id = 0;   // the player's guid (raw)
        bool tank = false;
        bool healer = false;
    };

    // A small reproducible generator (xorshift32) for the split's coins and shuffle; seed 0 is moved off zero.
    struct SplitRng
    {
        std::uint32_t state;

        explicit constexpr SplitRng(std::uint32_t seed) : state(seed ? seed : 0x9E3779B9u) { }

        constexpr std::uint32_t Next()
        {
            std::uint32_t x = state;
            x ^= x << 13;
            x ^= x >> 17;
            x ^= x << 5;
            state = x;
            return x;
        }

        constexpr bool Coin() { return ((Next() >> 7) & 1u) != 0; }

        // [0, n)
        constexpr std::uint32_t Below(std::uint32_t n) { return n ? Next() % n : 0; }
    };

    // The colors of `members` by index (IR1, HM1): 2 of one and 3 of the other in a group of five (which color gets
    // three is a coin), the tank and the healer on different colors (the first member flagged each; one flagged both
    // counts as the tank); nobody chooses. Fewer or more players: as even as it goes (the larger side by a coin), the
    // tank and the healer still apart while both sides have room. `seed` makes the pick reproducible in tests.
    inline std::vector<Color> AssignColors(std::vector<Member> const& members, std::uint32_t seed)
    {
        std::size_t const n = members.size();
        std::vector<Color> out(n, Color::None);
        if (!n)
            return out;
        SplitRng rng(seed);
        Color const big = rng.Coin() ? Color::Holy : Color::Arcane;
        std::size_t room[3] = { 0, 0, 0 };
        room[std::size_t(big)] = (n + 1) / 2;
        room[std::size_t(Other(big))] = n / 2;
        auto place = [&](std::size_t i, Color wanted)
        {
            Color const c = room[std::size_t(wanted)] ? wanted : Other(wanted);
            out[i] = c;
            --room[std::size_t(c)];
            return c;
        };

        std::size_t tank = n;
        std::size_t healer = n;
        for (std::size_t i = 0; i < n; ++i)
        {
            if (members[i].tank && tank == n)
                tank = i;
            else if (members[i].healer && !members[i].tank && healer == n)
                healer = i;
        }
        if (tank < n)
        {
            Color const tankColor = place(tank, rng.Coin() ? Color::Holy : Color::Arcane);
            if (healer < n)
                place(healer, Other(tankColor));
        }
        else if (healer < n)
            place(healer, rng.Coin() ? Color::Holy : Color::Arcane);

        std::vector<std::size_t> rest;
        for (std::size_t i = 0; i < n; ++i)
            if (out[i] == Color::None)
                rest.push_back(i);
        for (std::size_t i = rest.size(); i > 1; --i)      // Fisher-Yates
            std::swap(rest[i - 1], rest[rng.Below(std::uint32_t(i))]);
        for (std::size_t const i : rest)
            place(i, room[std::size_t(Color::Holy)] ? Color::Holy : Color::Arcane);
        return out;
    }

    // A fight player the split never saw (joined after the pull, or missed by the first assign): the color with fewer
    // players now, a coin on a tie (`coin` true: Holy).
    constexpr Color ColorForJoiner(std::uint32_t holy, std::uint32_t arcane, bool coin)
    {
        if (holy != arcane)
            return holy < arcane ? Color::Holy : Color::Arcane;
        return coin ? Color::Holy : Color::Arcane;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // IR2 / HM3: the hammer
    // ----------------------------------------------------------------------------------------------------------------

    // The hammer's split (IR2): `totalPct` shared evenly by `soakers` of its color; 0 with nobody.
    constexpr float SoakSharePct(float totalPct, std::uint32_t soakers)
    {
        return soakers ? totalPct / float(soakers) : 0.f;
    }

    // The hammer's outcome at its resolve: its color inside (`soakers`) split `soakPct`; nobody of its color inside:
    // `unsoakedPct` to every player of the fight (a group failure, once per hammer). The other color's hit inside is
    // the registry zone's, apart from this.
    struct HammerOutcome
    {
        bool unsoaked = false;
        float pctEach = 0.f;        // the split share, or the unsoaked hit
    };

    constexpr HammerOutcome HammerOutcomeFor(std::uint32_t soakers, float soakPct, float unsoakedPct)
    {
        if (!soakers)
            return { true, unsoakedPct };
        return { false, SoakSharePct(soakPct, soakers) };
    }

    // The soak's count (bots claim exactly the count: BM README "Soak needs at least count bodies"): every living
    // player of its color, so they all come in and the split stays small; 1 when nobody of the color lives (the soak
    // still shows and posts its MissedSoak).
    constexpr std::uint8_t SoakCountFor(std::size_t playersOfColor)
    {
        return std::uint8_t(playersOfColor ? (playersOfColor > 40 ? 40 : playersOfColor) : 1);
    }

    // A hammer the registry refused or never answered is resolved by the script's own geometry this long after its bar
    // should have ended (rule 15: no hammer is left hanging).
    std::uint32_t constexpr kHammerResolveGraceMs = 1000;
    // Two hammers in one beat (heroic): a second Cast within this long of the first's bar rides on that bar.
    std::uint32_t constexpr kHammerSharedBarMs = 250;
    // The falling hammer's look starts this long before the resolve (its burst plays at the resolve).
    std::uint32_t constexpr kHammerFallLeadMs = 1500;
}

#endif
