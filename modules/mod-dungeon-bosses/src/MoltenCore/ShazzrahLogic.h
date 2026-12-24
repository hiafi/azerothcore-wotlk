/*
 * mod-dungeon-bosses, Molten Core: Shazzrah's pure rules and numbers (D5;
 * docs/dungeons/molten-core-shazzrah-rework.md; HANDOFF 3.7, 3.9, 3.12, section 7 #20 A, #21 A and row k). No engine
 * header: tests/mcore_shazzrah_test.cpp includes it as it is. The data twin is apps/dbc-tools
 * source/npcs/molten_core/shazzrah.py (lib/test_mcore_shazzrah.py pins every shared number).
 *
 *   Tune          every number of the fight. "(default)" marks a value the boss file leaves unset (D5's report lists
 *                 them as designer questions).
 *   GateLoop      the 30 s loop, the pulse and the ward, each on its own clock
 *   Gates         the four corners in two pairs, and the deals
 *   HeatClock     which ends a spell of his is in
 *   AssignEnds    which end of the way out each bot takes
 *   PickNearest   whom he fixes on where he lands
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_SHAZZRAH_LOGIC_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_SHAZZRAH_LOGIC_H

#include "MoltenCoreRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace McShazzrah
{
    using namespace MoltenCoreRework;

    constexpr std::uint32_t kSlot = SLOT_SHAZZRAH;

    // ---- ids --------------------------------------------------------------------------------------------------------

    enum Spells : std::uint32_t
    {
        SPELL_EXPLOSION_CAST        = 225240,   // the 8 s bar
        SPELL_EXPLOSION_HIT         = 225241,   // 90%, heroic 100% (resolve copy, Arcane)
        SPELL_TORRENT_HIT           = 225242,   // the same, in transit through the hot pair (resolve copy, Arcane)
        SPELL_NOVA_LOOK             = 225243,   // the pulse and his landing, on him
        SPELL_PULSE_HIT             = 225244,   // 10% (resolve copy, Arcane)
        SPELL_BEAM                  = 225245,   // the stream: a stalker's channel at a portal (look)
        SPELL_ORB_FLIGHT            = 225246,   // the orb on its way in (look)
        SPELL_ORB_HIT               = 225247,   // 40% within 10 yd of the way out (resolve copy, Arcane)
        SPELL_ORB_MET               = 225248,   // met the orb in transit: its burst spares them
        SPELL_GATE_LOOK             = 225249,   // whoever steps in or out
        SPELL_LAND_HIT              = 225250,   // 20% within 10 yd of him (resolve copy, Arcane)
        SPELL_COUNTER_CAST          = 225251,   // the 2 s bar
        SPELL_COUNTER_LOCK          = 225252,   // the interrupt and its 6 s
        SPELL_CURSE                 = 225253,   // double Arcane taken, 30 s, Curse
        SPELL_CURSE_BURST           = 225254,   // heroic: 40% within 10 yd (resolve copy, Arcane)
        SPELL_GROUNDING             = 225255,   // on him: 25% less magic damage taken, 10 s, Magic
        SPELL_ENTER                 = 225256,   // the click on a portal
        SPELL_TRANSIT               = 225257,   // held in transit: rooted, silent, unseen
        SPELL_SHELTER               = 225258,   // held in transit: nothing in the room reaches them
    };
    constexpr std::uint32_t kSpellFirst = 225240;
    constexpr std::uint32_t kSpellLast = 225258;

    enum Creatures : std::uint32_t
    {
        NPC_GATE                    = 302295,   // a portal (kPortalScript)
        NPC_UNSEEN                  = 302296,   // never spawned: the model a held traveler wears
    };

    // creature_text groups of 12264 (rev_shazzrah_molten_core.sql).
    enum Texts : std::uint8_t
    {
        EMOTE_EXPLOSION             = 0,
        EMOTE_TORRENT               = 1,
        EMOTE_ORB                   = 2,
        EMOTE_GATE                  = 3,
        EMOTE_COUNTER               = 4,
        EMOTE_SWING                 = 5,
    };

    enum Tags : std::uint32_t
    {
        TAG_WAY_OUT                 = 1680,     // bots: an end of the pair that is cold in the end
        TAG_ORB                     = 1681,
        TAG_LANDING                 = 1682,
        TAG_CURSE_BURST             = 1683,
        TAG_COUNTER                 = 1684,
        TAG_EXPLOSION               = 1685,
        TAG_TORRENT                 = 1686,
        TAG_PULSE                   = 1687,
        TAG_ORB_MET                 = 1688,
        TAG_LANDING_TANK            = 1689,
    };

    // ---- numbers ----------------------------------------------------------------------------------------------------

    struct Tune
    {
        static constexpr std::uint32_t kLoopMs = 30000;
        // (default) The loop starts here at the pull, so the first long cast comes at 0:20, not on the pull itself.
        static constexpr std::uint32_t kOpenAtMs = 10000;

        // N2 the long cast, N3 the stream, H1 the swing
        static constexpr std::uint32_t kCastMs = 8000;
        static constexpr std::uint32_t kSwingAtMs = 4000;
        static constexpr float kExplosionPct = 90.f;
        static constexpr float kExplosionPctHeroic = 100.f;

        // N5 the step and the landing
        static constexpr std::uint32_t kLandAtMs = 9000;
        static constexpr std::uint32_t kLandWarnMs = 2000;          // (default)
        static constexpr float kLandRadius = 10.f;
        static constexpr float kLandPct = 20.f;
        static constexpr std::uint32_t kFixateMs = 5000;
        static constexpr float kTankTieYd = 8.f;                    // (default) a tank this near him goes first

        // N8 the curse
        static constexpr std::uint32_t kCurseAtMs = 12000;
        static constexpr std::uint32_t kCursePer = 5;
        static constexpr std::uint32_t kCurseMs = 30000;
        static constexpr std::int32_t kCurseTakenPct = 100;

        // N4 the orb
        static constexpr std::uint32_t kOrbAtMs = 14000;
        static constexpr std::uint32_t kOrbAgainMs = 23000;
        static constexpr std::uint32_t kOrbMs = 3000;
        static constexpr float kOrbRadius = 10.f;
        static constexpr float kOrbPct = 40.f;
        static constexpr float kOrbSpeed = 24.f;
        static constexpr std::uint32_t kMeetMs = 600;               // in transit with it: the hit, then out

        // H3
        static constexpr std::uint32_t kDealAgainMs = 15000;

        // N7
        static constexpr std::uint32_t kCounterAtMs = 18000;
        static constexpr std::uint32_t kCounterCastMs = 2000;
        static constexpr std::uint32_t kCounterLockMs = 6000;

        // N6, on the fight's clock
        static constexpr std::uint32_t kPulseEveryMs = 5000;
        static constexpr float kPulsePct = 10.f;

        // N9, on its own clock (section 7 row k)
        static constexpr std::uint32_t kWardFirstMs = 5000;         // (default)
        static constexpr std::uint32_t kWardEveryMs = 20000;
        static constexpr std::uint32_t kWardMs = 10000;
        static constexpr std::int32_t kWardTakenPct = -25;

        // H2
        static constexpr float kCurseBurstPct = 40.f;
        static constexpr float kCurseBurstRadius = 10.f;
        static constexpr std::uint32_t kCurseBurstWarnMs = 2000;    // (default)

        // The portals
        static constexpr float kGateScale = 0.35f;
        static constexpr float kUseYd = 8.f;
        static constexpr float kExitYd = 3.f;
        static constexpr std::uint32_t kTransitMs = 12000;          // the auras' own end, past any hold

        // Bots: the Soak on an end, how near they go in from, and their delay after the swing.
        static constexpr float kBotEnterYd = 4.f;
        static constexpr std::uint32_t kBotAfterSwingMs = 500;
        static constexpr float kRunYdPerSec = 7.f;

        // The brand of Koro's Inspire (brands.py INSPIRE_DAMAGE_PCT)
        static constexpr float kInspiredPct = 25.f;
    };

    constexpr float ExplosionPct(bool heroic)
    {
        return heroic ? Tune::kExplosionPctHeroic : Tune::kExplosionPct;
    }

    // ---- the portals ------------------------------------------------------------------------------------------------

    constexpr std::size_t kGates = 4;

    // HANDOFF 3.7: the square turned 70 degrees and moved 7 yd, 12 yd clear of the lava. Neighbors in this order are
    // 35 yd apart, the ones across 50.
    inline constexpr Vec2 kSquareCenter{ 590.5f, -809.5f };
    inline constexpr std::array<Vec2, kGates> kCorners{ {
        { 599.f, -786.f }, { 567.f, -801.f }, { 582.f, -833.f }, { 614.f, -818.f } } };
    inline constexpr float kFloorZ = -205.2f;       // near it: the script reads the floor

    // Two pairs of ends. Pair 0 burns blue, pair 1 gold.
    using Pairs = std::array<std::array<std::uint32_t, 2>, 2>;
    inline constexpr std::array<Pairs, 3> kDeals{ {
        { { { 0, 1 }, { 2, 3 } } }, { { { 1, 2 }, { 3, 0 } } }, { { { 0, 2 }, { 1, 3 } } } } };

    // The next deal: never the one that stands, so the colors always move. `roll`: 0 or 1.
    constexpr std::uint32_t NextDeal(std::uint32_t now, std::uint32_t roll)
    {
        return (now + 1 + roll % 2) % static_cast<std::uint32_t>(kDeals.size());
    }

    constexpr std::uint32_t PairOf(Pairs const& pairs, std::uint32_t end)
    {
        return pairs[0][0] == end || pairs[0][1] == end ? 0 : 1;
    }

    constexpr std::uint32_t PartnerOf(Pairs const& pairs, std::uint32_t end)
    {
        std::array<std::uint32_t, 2> const& pair = pairs[PairOf(pairs, end)];
        return pair[0] == end ? pair[1] : pair[0];
    }

    // The ends a spell of his is in. The orb keeps the two ends it was thrown through, whatever is dealt meanwhile.
    class HeatClock
    {
    public:
        void Reset() { *this = HeatClock(); }

        void Orb(std::uint32_t in, std::uint32_t out)
        {
            _in = in;
            _out = out;
            _leftMs = Tune::kOrbMs;
        }

        void Update(std::uint32_t diffMs) { _leftMs -= std::min(_leftMs, diffMs); }

        bool OrbInside() const { return _leftMs > 0; }
        // A pair with a hot end is hot at both.
        bool Hot(std::uint32_t from, std::uint32_t to) const
        {
            return OrbInside() && (from == _in || from == _out || to == _in || to == _out);
        }

    private:
        std::uint32_t _in = 0;
        std::uint32_t _out = 0;
        std::uint32_t _leftMs = 0;
    };

    // ---- the clock --------------------------------------------------------------------------------------------------

    // What one step of the clock brings, in the order the script runs it.
    struct LoopStep
    {
        bool fill = false;          // the long cast ends
        bool land = false;          // he comes out, and the pairs are dealt again
        bool curse = false;
        bool orb = false;
        bool deal = false;          // heroic
        bool counter = false;       // the windup
        bool lock = false;          // its end
        bool cast = false;          // the long cast and the stream begin
        bool swing = false;         // heroic
        bool pulse = false;
        bool ward = false;
    };

    class GateLoop
    {
    public:
        void Start(bool heroic)
        {
            *this = GateLoop();
            _heroic = heroic;
        }

        LoopStep Update(std::uint32_t diffMs)
        {
            LoopStep step;
            _fightMs += diffMs;
            if (_fightMs / Tune::kPulseEveryMs != (_fightMs - diffMs) / Tune::kPulseEveryMs)
                step.pulse = true;

            if (Wards(_fightMs) != Wards(_fightMs - diffMs))
                step.ward = true;

            std::uint32_t const before = _ms;
            _ms += diffMs;
            auto const at = [before, this](std::uint32_t when)
            {
                return (before < when && _ms >= when) || _ms >= when + Tune::kLoopMs;
            };
            step.swing = _heroic && at(Tune::kSwingAtMs);
            step.fill = at(Tune::kCastMs);
            step.land = at(Tune::kLandAtMs);
            step.curse = at(Tune::kCurseAtMs);
            step.orb = at(Tune::kOrbAtMs) || at(Tune::kOrbAgainMs);
            step.deal = _heroic && at(Tune::kDealAgainMs);
            step.counter = at(Tune::kCounterAtMs);
            step.lock = at(Tune::kCounterAtMs + Tune::kCounterCastMs);
            if (_ms >= Tune::kLoopMs)
            {
                _ms %= Tune::kLoopMs;
                step.cast = true;
            }
            return step;
        }

        // `.dbtest`: from here on.
        void Jump(std::uint32_t ms) { _ms = ms % Tune::kLoopMs; }

        std::uint32_t Ms() const { return _ms; }
        bool Heroic() const { return _heroic; }

    private:
        static constexpr std::uint32_t Wards(std::uint32_t ms)
        {
            return ms < Tune::kWardFirstMs ? 0 : 1 + (ms - Tune::kWardFirstMs) / Tune::kWardEveryMs;
        }

        std::uint32_t _ms = Tune::kOpenAtMs;
        std::uint32_t _fightMs = 0;
        bool _heroic = false;
    };

    // ---- the bots' ends ---------------------------------------------------------------------------------------------

    enum class Duty : std::uint8_t
    {
        Tank,
        Healer,
        Damage
    };

    struct Runner
    {
        Duty duty = Duty::Damage;
        bool cursed = false;
        std::array<float, 2> yd{};      // to each end of the way out
    };

    // The end (0 or 1) each bot takes: the first two tanks one each, whichever way asks for the shorter longest run;
    // healers in two halves; the rest to the nearer end. `splitCursed` (heroic): the cursed take one end and everyone
    // else the other, whichever way is shorter in all; a cursed tank goes with the cursed when the other tank is clean.
    inline std::vector<std::uint8_t> AssignEnds(std::vector<Runner> const& runners, bool splitCursed)
    {
        std::vector<std::uint8_t> ends(runners.size(), 0);
        auto const nearer = [](Runner const& r) { return static_cast<std::uint8_t>(r.yd[1] < r.yd[0] ? 1 : 0); };
        std::vector<std::size_t> tanks;
        std::vector<std::size_t> healers;
        bool anyCursed = false;
        for (std::size_t i = 0; i < runners.size(); ++i)
        {
            ends[i] = nearer(runners[i]);
            if (runners[i].duty == Duty::Tank)
                tanks.push_back(i);
            else if (runners[i].duty == Duty::Healer)
                healers.push_back(i);

            anyCursed = anyCursed || runners[i].cursed;
        }

        bool const split = splitCursed && anyCursed;
        std::uint8_t cursedEnd = 0;
        if (split)
        {
            std::array<float, 2> yards{};       // walked in all, by the cursed's end
            for (Runner const& r : runners)
                if (r.duty != Duty::Tank)
                    for (std::uint8_t end = 0; end < 2; ++end)
                        yards[end] += r.yd[r.cursed ? end : 1 - end];

            cursedEnd = yards[1] < yards[0] ? 1 : 0;
            for (std::size_t i = 0; i < runners.size(); ++i)
                ends[i] = runners[i].cursed ? cursedEnd : 1 - cursedEnd;
        }
        else
        {
            std::stable_sort(healers.begin(), healers.end(), [&runners](std::size_t a, std::size_t b)
                { return runners[a].yd[0] - runners[a].yd[1] < runners[b].yd[0] - runners[b].yd[1]; });
            std::size_t half = healers.size() / 2;
            if (healers.size() % 2 && !nearer(runners[healers[half]]))
                ++half;

            for (std::size_t i = 0; i < healers.size(); ++i)
                ends[healers[i]] = i < half ? 0 : 1;
        }

        if (tanks.size() >= 2)
        {
            Runner const& a = runners[tanks[0]];
            Runner const& b = runners[tanks[1]];
            bool swap = std::max(a.yd[1], b.yd[0]) < std::max(a.yd[0], b.yd[1]);
            if (split && a.cursed != b.cursed)
                swap = (a.cursed ? cursedEnd : 1 - cursedEnd) == 1;

            ends[tanks[0]] = swap ? 1 : 0;
            ends[tanks[1]] = swap ? 0 : 1;
        }
        return ends;
    }

    // ---- the landing ------------------------------------------------------------------------------------------------

    struct Near
    {
        float yd = 0.f;
        bool tank = false;
    };

    // Whom he fixes on: the nearest. They all come out on one spot, so a tank within kTankTieYd of him goes first. The
    // index, or the size of the list for nobody.
    inline std::size_t PickNearest(std::vector<Near> const& players)
    {
        std::size_t best = players.size();
        auto const early = [](Near const& n) { return n.tank && n.yd <= Tune::kTankTieYd; };
        for (std::size_t i = 0; i < players.size(); ++i)
            if (best == players.size() || (early(players[i]) && !early(players[best]))
                || (early(players[i]) == early(players[best]) && players[i].yd < players[best].yd))
                best = i;

        return best;
    }

    // ---- the registry's budget --------------------------------------------------------------------------------------

    // Registry mechanics of his own at once, at worst: the bots' two ends, an orb, the ring at his landing and its
    // tank's share, a curse burst at both ends, the Counterspell's window, and one hit each of the long cast, the
    // stream, the pulse and an orb met in transit.
    constexpr std::uint32_t PeakMechanics()
    {
        return 2 + 1 + 2 + 2 + 1 + 4;
    }
}

#endif
