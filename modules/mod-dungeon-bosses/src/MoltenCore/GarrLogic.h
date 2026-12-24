/*
 * mod-dungeon-bosses, Molten Core: Garr's pure rules and numbers (D4; docs/dungeons/molten-core-garr-rework.md;
 * HANDOFF 3.7, 3.12, section 10 #23 A, #25 A, #28 A). No engine header: tests/mcore_garr_test.cpp includes it as it
 * is, and apps/dbc-tools/lib/test_mcore_garr.py reads the ids and the numbers out of it.
 *
 *   CallClock      one called Firesworn: it marches, channels (at the touch, or so that it bursts 30 s after the call),
 *                  or kneels because the raid put it down.
 *   KillForecast   the seconds left to its kill, read from how fast its health falls.
 *   KiteWalks      when his tank walks him ahead of it (kite plan A).
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_GARR_LOGIC_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_GARR_LOGIC_H

#include "MoltenCoreRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace McGarr
{
    using namespace MoltenCoreRework;

    constexpr std::uint32_t kSlot = SLOT_GARR;
    inline constexpr char kFireswornScript[] = "npc_garr_firesworn_rework";

    enum GarrSpell : std::uint32_t
    {
        // Kept as stock: on him, every second a Firesworn farther than 40 yd from him casts 23492 on itself (+300%
        // damage done; the spell script is the stock one).
        SPELL_SEPARATION_ANXIETY        = 23487,

        SPELL_CALLED                    = 225160,   // it swells, and no banish holds it
        SPELL_QUICKENING                = 225161,   // heroic: the look of a march quickened by Frenzy
        SPELL_FRENZY                    = 225162,   // +10% melee haste a stack, 10 at most
        SPELL_CRACKED                   = 225163,   // normal: +50% damage taken for 15 s
        SPELL_CRACKED_HEROIC            = 225164,   // heroic: +20% a stack, until a Massive Eruption
        SPELL_SHACKLES                  = 225165,   // 60% slower for 15 s, Magic
        SPELL_SHACKLES_URGENT           = 225166,   // the same, on his tank or beside the called one: cured first
        SPELL_ERUPTION_HIT              = 225167,   // 40% Fire within 15 yd (resolve copy)
        SPELL_ERUPTION_LOOK             = 225168,   // the blast, on the Firesworn
        SPELL_MASSIVE_HIT               = 225169,   // 60% Fire within 45 yd (resolve copy)
        SPELL_PULSE_HIT                 = 225170,   // 15% Arcane on everyone (resolve copy)
        SPELL_PULSE_LOOK                = 225171,
    };

    // 1672 and 1673 are the kite drill's own numbers for the same two mechanics (BM MoltenCoreDrill.h); 1674 to 1679
    // are the drill's verdicts, which a fight never posts.
    enum GarrTag : std::uint32_t
    {
        TAG_ERUPTION_TANK               = 1665,
        TAG_MASSIVE                     = 1666,
        TAG_PULSE                       = 1667,
        TAG_PACK_HOLD                   = 1668,
        TAG_BOSS_HOLD                   = 1669,
        TAG_KITE                        = 1672,
        TAG_ERUPTION                    = 1673,
    };

    // creature_text groups
    enum GarrText : std::uint8_t
    {
        EMOTE_CALL                      = 0,        // the stock row
        EMOTE_REFORGE                   = 1,
        EMOTE_SEALED                    = 2,
    };

    // The stock Firesworn spawns (12099). Flat eight at every raid size: they are one tank's pack and eight calls, and
    // the raid's size is in their health.
    inline constexpr std::array<std::uint32_t, 8> kFireswornSpawns{ { 16399, 56610, 56616, 56619, 56620, 56622, 56626,
        56628 } };

    struct Tune
    {
        // N1
        static constexpr std::uint32_t kCallFirstMs = 10000;
        static constexpr std::uint32_t kCallEveryMs = 45000;
        static constexpr std::uint32_t kFireswornHealth = 15000;            // per player, all eight
        static constexpr std::uint32_t kFireswornHealthHeroic = 17000;
        static constexpr float kMarchYdS = 2.5f;
        static constexpr float kTouchYd = 5.f;
        // N2
        static constexpr std::uint32_t kChannelMs = 5000;
        static constexpr std::uint32_t kFuseMs = 30000;                     // it has burst by then
        // N3
        static constexpr float kMassivePct = 60.f;
        static constexpr float kMassiveYd = 45.f;
        // N4
        static constexpr std::uint32_t kKneelMs = 3000;
        static constexpr std::uint32_t kKneelSlackMs = 1000;                // the circle never resolved: it bursts
        static constexpr float kEruptionPct = 40.f;
        static constexpr float kEruptionYd = 15.f;
        static constexpr float kKnockYd = 10.f;                             // (default) stock: about 41 yd
        static constexpr float kKnockSpeedZ = 9.f;
        // N5, H1
        static constexpr std::int32_t kCrackedTakenPct = 50;
        static constexpr std::uint32_t kCrackedMs = 15000;
        static constexpr std::int32_t kCrackedHeroicTakenPct = 20;
        // A ceiling for the aura, not a rule of the fight: 20 calls are 14 min 25 s.
        static constexpr std::uint32_t kCrackedCeiling = 20;
        // N6
        static constexpr std::uint32_t kShacklesEveryMs = 15000;
        static constexpr std::uint32_t kShacklesPer = 5;
        static constexpr std::uint32_t kShacklesMs = 15000;
        static constexpr std::int32_t kShacklesSlowPct = 60;
        static constexpr float kShacklesNearYd = 15.f;
        // N7
        static constexpr std::uint32_t kPulseEveryMs = 10000;
        static constexpr float kPulsePct = 15.f;
        // N8
        static constexpr std::int32_t kFrenzyHastePct = 10;
        static constexpr std::uint32_t kFrenzyMax = 10;                     // both modes (#23 A)
        // N9
        static constexpr float kFenceYd = 40.f;
        // H3
        static constexpr float kQuickenPct = 10.f;
        // The brand of Koro's Inspire (brands.py INSPIRE_DAMAGE_PCT)
        static constexpr float kInspiredPct = 25.f;

        // ---- the bots ----
        // 12 yd east of his spawn: the kite's floor reaches 29 yd from here on every side. From HANDOFF 3.7's spot,
        // 10 yd nearer the east wall, it was 20, and a kite cut through the ring (orchestrator's ruling, 2026-12-23).
        static constexpr float kPackX = 703.f;
        static constexpr float kPackY = -498.f;
        static constexpr float kPackHoldYd = 4.f;
        static constexpr float kReforgeRingYd = 3.f;
        static constexpr float kPackMovedYd = 5.f;                          // the marker follows the real pack
        // Between two calls his tank brings him back to this far from the pack: a called one has a way to go.
        static constexpr float kBossRestYd = 25.f;
        static constexpr float kBossRestNearYd = 20.f;
        static constexpr float kBossRestFarYd = 33.f;
        static constexpr float kBossHoldYd = 4.f;
        static constexpr std::uint32_t kHoldMs = 20000;
        static constexpr std::uint32_t kHoldRenewMs = 15000;

        // Kite plan A, the drill's row 2 (BM MoltenCoreDrill.h) but for the lead.
        static constexpr std::uint32_t kKiteTickMs = 250;
        // How long before the touch he starts to walk. The drill's 3.5 s was too early: in its third run (2026-12-23)
        // nothing was touched in 18 calls, but 6 of the 18 kills came with the marcher 16.4 to 16.5 yd from him, past
        // the 15 yd an Eruption reaches. 1.5 s, the first run's, was too late (12 of 18 touched). 2.5 s should end
        // about 14 yd away and never nearer than about 8.5 yd: arithmetic on the third run's trace, not a run. The
        // user's ruling (2026-12-23): build with it, check it on the real Garr after the deploy.
        static constexpr float kWalkLeadS = 2.5f;
        static constexpr float kKiteSpareYd = 1.f;
        static constexpr float kKiteRestYd = 2.5f;                          // walking, he stops this much farther out
        static constexpr float kKiteFleeNearYd = 20.f;
        static constexpr float kKiteFleeFarYd = 28.f;
        // His tank's spots: this far from the pack at most (he trails a few yards) and in the room (KiteFloor).
        static constexpr float kKiteBoundYd = 33.f;
        static constexpr float kKiteEdgeYd = 2.5f;                         // a bot ends a leg up to 2 yd beside it
        static constexpr float kKiteStubYd = 2.f;                          // walls shorter than this are not set in
        static constexpr float kKiteLegYd = 8.f;
        // The forecast of the kill: the raid's design pace until it has shown its own, and stretched, since a guess
        // too short lets the marcher touch him and one too long only walks him a little farther.
        static constexpr float kDesignKillS = 20.f;
        static constexpr float kForecastPriorS = 5.f;
        static constexpr float kForecastFactor = 1.2f;
    };

    constexpr std::uint32_t FireswornHealth(bool heroic, std::uint32_t players)
    {
        return (heroic ? Tune::kFireswornHealthHeroic : Tune::kFireswornHealth) * players;
    }

    // H3: each Frenzy stack makes the called one 10% faster (heroic).
    constexpr float MarchSpeed(bool heroic, std::uint32_t frenzy)
    {
        return Tune::kMarchYdS * (heroic ? 1.f + Tune::kQuickenPct * static_cast<float>(frenzy) / 100.f : 1.f);
    }

    // The calls that have come due by `ms` into the fight.
    constexpr std::uint32_t CallsBy(std::uint32_t ms)
    {
        return ms < Tune::kCallFirstMs ? 0 : 1 + (ms - Tune::kCallFirstMs) / Tune::kCallEveryMs;
    }

    // A beat every `every` ms (the first at `every`) fell in (before, now].
    constexpr bool Beat(std::uint32_t before, std::uint32_t now, std::uint32_t every)
    {
        return now / every != before / every;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The called Firesworn
    // ----------------------------------------------------------------------------------------------------------------

    enum class CallStep : std::uint8_t
    {
        None,           // no Firesworn is called
        March,
        Channel,        // Self Destruct: rooted, and still killable
        Kneel,          // put down by the raid: its Eruption is on the way
    };

    class CallClock
    {
    public:
        enum class Event : std::uint8_t
        {
            None,
            Fuse,       // it never reached him: it channels where it stands
            Massive,    // the channel ran out
        };

        void Start()
        {
            *this = CallClock();
            _step = CallStep::March;
        }

        void Stop() { _step = CallStep::None; }

        // It reached him.
        bool Touch()
        {
            if (_step != CallStep::March)
                return false;
            _step = CallStep::Channel;
            _ms = 0;
            return true;
        }

        // Its health is gone, on the way or in the channel.
        bool Kill()
        {
            if (_step != CallStep::March && _step != CallStep::Channel)
                return false;
            _step = CallStep::Kneel;
            return true;
        }

        Event Update(std::uint32_t diffMs)
        {
            _ageMs += diffMs;
            if (_step == CallStep::March && _ageMs >= Tune::kFuseMs - Tune::kChannelMs)
            {
                _step = CallStep::Channel;
                _ms = 0;
                return Event::Fuse;
            }
            if (_step != CallStep::Channel)
                return Event::None;
            _ms += diffMs;
            if (_ms < Tune::kChannelMs)
                return Event::None;
            _step = CallStep::None;
            return Event::Massive;
        }

        CallStep Step() const { return _step; }
        bool Active() const { return _step != CallStep::None; }
        std::uint32_t AgeMs() const { return _ageMs; }

    private:
        CallStep _step = CallStep::None;
        std::uint32_t _ageMs = 0;       // since the call
        std::uint32_t _ms = 0;          // into the channel
    };

    // HANDOFF 3.12: from the called one at 5 yd to its burst (`gapYd`: from him to it). At most the 5 s channel and the
    // 3 s kneel of one killed at its very end; the brands wait 5 s of it and then come anyway.
    constexpr bool BusyWithCall(CallStep step, float gapYd)
    {
        return step == CallStep::Channel || step == CallStep::Kneel
            || (step == CallStep::March && gapYd <= Tune::kTouchYd);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The kite (bots)
    // ----------------------------------------------------------------------------------------------------------------

    // Seconds until the raid has it down, `ageS` after the call with `healthFrac` of its health left. Never past its
    // fuse, where the march ends anyway.
    inline float KillForecast(float ageS, float healthFrac)
    {
        float const left = std::clamp(healthFrac, 0.f, 1.f);
        float const pace = (1.f - left + Tune::kForecastPriorS / Tune::kDesignKillS)
            / (std::max(0.f, ageS) + Tune::kForecastPriorS);
        float const fuse = static_cast<float>(Tune::kFuseMs - Tune::kChannelMs) / 1000.f - ageS;
        return std::max(0.f, std::min(left / pace * Tune::kForecastFactor, fuse));
    }

    // The marcher is within its touch, a yard, and the way it makes in the lead (or in the time it has left); walking,
    // he goes on until it is kKiteRestYd farther out. Between the two he stands, the raid hits him and it closes in.
    constexpr bool KiteWalks(bool walking, float gapYd, float speed, float leftS)
    {
        return gapYd < Tune::kTouchYd + Tune::kKiteSpareYd + speed * std::min(Tune::kWalkLeadS, leftS)
            + (walking ? Tune::kKiteRestYd : 0.f);
    }

    // `floor` cut down to the left side of the line from `a` to `b` (Sutherland-Hodgman).
    inline std::vector<Vec2> CutLeft(std::vector<Vec2> const& floor, Vec2 a, Vec2 b)
    {
        auto const side = [&a, &b](Vec2 p) { return (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x); };
        std::vector<Vec2> kept;
        for (std::size_t i = 0; i < floor.size(); ++i)
        {
            Vec2 const from = floor[i];
            Vec2 const to = floor[(i + 1) % floor.size()];
            float const s = side(from);
            float const e = side(to);
            if (s >= 0.f)
                kept.push_back(from);
            if ((s >= 0.f) != (e >= 0.f))
            {
                float const t = s / (s - e);
                kept.push_back({ from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t });
            }
        }
        return kept;
    }

    // The kite's floor, as ONE polygon: his room, kKiteEdgeYd in from its edge, cut down to the circle of kKiteBoundYd
    // round the pack. Two bounds cannot say that (the registry reads two areas as "either" and a second Within replaces
    // the first), and the circle alone reaches 10 yd past the room's east edge: his tank would leave the room and he
    // after him. A pack so far off that nothing is left gives the whole room.
    inline std::vector<Vec2> KiteFloor(Arena const& room, Vec2 pack, float edgeYd = Tune::kKiteEdgeYd)
    {
        constexpr int kSides = 48;
        if (room.regions.empty())
            return {};

        std::vector<Vec2> const& walls = room.regions.front().polygon;
        std::vector<Vec2> floor = walls;
        for (std::size_t i = 0; i < walls.size(); ++i)
        {
            // The polygons run counterclockwise: the room is on each wall's left. A stub's line would cut the room.
            Vec2 const a = walls[i];
            Vec2 const b = walls[(i + 1) % walls.size()];
            if (Distance(a, b) < Tune::kKiteStubYd)
                continue;

            float const in = BearingTo(a, b) + 3.14159265f / 2.f;
            floor = CutLeft(floor, Advance(a, in, edgeYd), Advance(b, in, edgeYd));
        }
        for (int i = 0; i < kSides; ++i)
        {
            float const turn = 2.f * 3.14159265f / float(kSides);
            floor = CutLeft(floor, Advance(pack, turn * float(i), Tune::kKiteBoundYd),
                Advance(pack, turn * float(i + 1), Tune::kKiteBoundYd));
        }
        return floor.size() >= 3 ? floor : walls;
    }

    // Where his tank holds him between two calls: kBossRestYd from the pack, on the side he is on, turned to the
    // nearest side whose spot `ok` takes. nullopt: he stands well already, or no side does.
    template <typename Ok>
    std::optional<Vec2> BossRest(Vec2 pack, Vec2 boss, Vec2 home, Ok const& ok)
    {
        float const yd = Distance(pack, boss);
        if (yd >= Tune::kBossRestNearYd && yd <= Tune::kBossRestFarYd)
            return std::nullopt;
        // In the pack's middle he has no side: the one his spawn is on.
        float const side = yd < Tune::kPackHoldYd ? BearingTo(pack, home) : BearingTo(pack, boss);
        for (int step = 0; step <= 12; ++step)
        {
            float const turn = static_cast<float>((step + 1) / 2 * (step % 2 ? 1 : -1)) * 3.14159265f / 6.f;
            Vec2 const at = Advance(pack, side + turn, Tune::kBossRestYd);
            if (ok(at))
                return at;
        }
        return std::nullopt;
    }

    // Where a player at `from` lands who is thrown away from an Eruption at `blast`.
    inline Vec2 KnockLanding(Vec2 blast, Vec2 from)
    {
        return Advance(from, BearingTo(blast, from), Tune::kKnockYd);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The registry's budget
    // ----------------------------------------------------------------------------------------------------------------

    // His own mechanics at once, at worst: `kneeling` Firesworn's circles, one tank hit each, a Massive Eruption and a
    // Pulse in one tick, the kite's circle, the two holds.
    constexpr std::uint32_t PeakMechanics(std::uint32_t kneeling)
    {
        return kneeling * 2 + 2 + 1 + 2;
    }
}

#endif
