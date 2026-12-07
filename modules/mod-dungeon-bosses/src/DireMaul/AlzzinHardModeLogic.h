/*
 * mod-dungeon-bosses, Dire Maul D4H: The Nightmare Grove, Alzzin the Wildshaper's heroic hard mode (AZ11 to AZ19), the
 * pure, host-testable part (no engine headers; tests/dire_maul_alzzin_hard_mode_test.cpp). The engine half is
 * alzzin_hard_mode.cpp, the package D4 asks for at an armed pull through AlzzinFight.h (never boss_alzzin_rework.cpp).
 *
 * Spec: docs/dungeons/dire-maul-1-east.md "Hard mode" (E 806-889) and the Build spec's HM column (AZ3, AZ11-AZ19, E
 * 944-1031); hub rulings 26, 29-34; handoff section 3.5 D4H digest and rules 1-75, 3.7, 3.9 row 4 (G1-E tags 500-505,
 * 508 here), 3.10 (VR AZ), section 7 #15 A (heroic only, human armed), #29 A (Turned for everyone, the tank included).
 *
 *   The meter (AZ11)   Meters: a personal Corruption 0 to 100 per player, the truth behind the stacking aura 217500.
 *                      Gains are refused while Turned or inside Ironbark's ward. Crossing 33 schedules Fel Seep (a
 *                      patch every 5 s, the first 5 s after the crossing); crossing 66 starts the Satyr's Gift (20 s);
 *                      100 turns the player (the caller casts the kit's Turned). The Gift's end jumps the meter to 100
 *                      unless a Dream seat cleansed it since it began (designer question 1: the buff is kept, only the
 *                      jump is lifted). A release puts the player back at 50; a Dream seat sets 0 and wards 10 s.
 *   Thorn Blades       BladeLine: the segment through the two marked players, kBladesPastYd past each.
 *   Fel Meteor         MeteorSplit: 200% and 45 Corruption shared by the bodies inside; nobody: 100% to everyone.
 *   Lash               NearestIndex: the player nearest a tendril's tip.
 */

#ifndef MOD_DUNGEON_BOSSES_DIRE_MAUL_ALZZIN_HARD_MODE_LOGIC_H
#define MOD_DUNGEON_BOSSES_DIRE_MAUL_ALZZIN_HARD_MODE_LOGIC_H

#include "AlzzinLogic.h"
#include "DireMaulRework.h"
#include "DungeonKitMath.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <unordered_map>
#include <vector>

namespace DireMaulGrove
{
    using DireMaulAlzzin::kPhaseBreach;
    using DireMaulAlzzin::kPhaseHeir;
    using DireMaulAlzzin::kPhaseVine;
    using DireMaulRework::IdSlice;
    using DireMaulRework::kWarningFloorMs;
    using DungeonKit::Vec2;

    // ----------------------------------------------------------------------------------------------------------------
    // Ids (DireMaulRework.h kSpellsNightmareGrove 217500-217599; AlzzinLogic.h kCreaturesNightmareGrove 301650-301654;
    // apps/dbc-tools source/npcs/dire_maul/alzzin_hard_mode.py, pinned by lib/test_dire_maul_alzzin_hard_mode.py)
    // ----------------------------------------------------------------------------------------------------------------
    enum GroveSpells : std::uint32_t
    {
        SPELL_CORRUPTION            = 217500,   // AZ11 the meter: a DUMMY debuff stacking to 100 (SV 94007)
        SPELL_FEL_SEEP              = 217501,   // AZ12 a patch's tick: resolve copy, Fire (the ZoneSet's spell)
        SPELL_FEL_SEEP_LOOK         = 217502,   // AZ12 the patch's look on its stalker (SV 90855)
        SPELL_SATYRS_GIFT           = 217503,   // AZ13 +50% damage and healing for 20 s (SV 7481)
        SPELL_IRONBARKS_DREAM       = 217504,   // AZ15 a seat's ward: no Corruption for 10 s (the bots' exclusion)
        SPELL_THORN_BLADES          = 217505,   // AZ16 the blades: resolve copy, Physical
        SPELL_THORN_MARK            = 217506,   // AZ16 the 3 s mark on the pair (the red cat mark 90903)
        SPELL_BONDS                 = 217507,   // AZ17 the tether's look and icon on both (SV 94005)
        SPELL_BONDS_DAMAGE          = 217508,   // AZ17 10% Nature a second apart (the script's value)
        SPELL_FEL_METEOR            = 217509,   // AZ18 the share (the script's value), Fire
        SPELL_METEOR_LOOK           = 217510,   // AZ18 the impact on its stalker (SV 7479)
        SPELL_LASH                  = 217511,   // AZ19 a tendril's lash (the script's value), Nature
    };

    // The slice's spells in use (217500 to 217511); the DT test pins the count. 217512-217599 spare.
    std::uint32_t constexpr kSpellsUsed = 12;

    enum GroveCreatures : std::uint32_t
    {
        NPC_DREAM_BLOOM             = 301650,   // AZ15 the 6 yd bloom (the nature disc CDI 90850 at disc_scale(6))
        NPC_IRONBARK_VOICE          = 301651,   // AZ15 "Ironbark the Redeemed": heard, not seen (creature_text 0)
        NPC_FEL_SEEP                = 301652,   // AZ12 a patch's look carrier (the ZoneSet circle is the hit)
        NPC_FEL_METEOR              = 301653,   // AZ18 the landing's look carrier
    };
    // 301654 spare.

    std::uint8_t constexpr kSayIronbarkDream = 0;   // creature_text 301651 group 0 (the rev)

    // Registry tags (G1-E: 500-505 drill row 4, 508-509 free for D4H; D4 holds 498, 499, 506, 507).
    enum GroveTags : std::uint32_t
    {
        TAG_DREAM                   = 500,  // Soak/500 kDmeTagDream: Ironbark's Dream, 3 seats by most Corruption
        TAG_METEOR                  = 501,  // Soak/501 kDmeTagMeteor: Fel Meteor, 3 bodies by least Corruption
        TAG_BLADES_HOLD             = 502,  // HoldStill/502 kDmeTagBladesHold: the marked pair holds still
        TAG_BLADES                  = 503,  // Zone/503 kDmeTagBlades: the locked Thorn Blades line
        TAG_BONDS                   = 504,  // Stack/504 kDmeTagBonds: Bonds of the Vine
        TAG_TURNED                  = 505,  // kDmeTagTurned: live only, no registry shape (the descriptor's target)
        TAG_FEL_SEEP                = 508,  // Zone/508 (ZoneSet, live only): Fel Seep patches
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (rule 24; the Build spec's HM column; unruled numbers are named switches, listed in the report)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // AZ11 the meter
        std::uint32_t constexpr kCorruptionMax = 100;
        std::uint32_t constexpr kSeepAt = 33;
        std::uint32_t constexpr kGiftAt = 66;
        std::uint32_t constexpr kTurnAt = 100;
        std::uint32_t constexpr kReleaseTo = 50;            // "They come back at 50 Corruption"
        // Gains
        std::uint32_t constexpr kPulsePerTendril = 2;       // each Felvine Pulse (every 5 s), per living tendril
        std::uint32_t constexpr kStandPerSec = 5;           // a tendril (D4's 1 s tick) or a Fel Seep patch
        std::uint32_t constexpr kAvoidableHit = 25;         // the Wither pulse, the wolf's run, Thorn Blades
        std::uint32_t constexpr kShardGain = 15;
        std::uint32_t constexpr kMeteorCorruption = 45;     // split among its soakers
        std::uint32_t constexpr kBondsPerSec = 3;
        std::uint32_t constexpr kLashGain = 5;
        std::uint32_t constexpr kHeirDrainPerSec = 1;       // AZ19: everyone, on top of the Pulses
        std::uint32_t constexpr kMeterPollMs = 250;         // the Gift's end, Fel Seep drops
        std::uint32_t constexpr kReassertMs = 1000;         // rule 25: the aura count, and a refused turn retried

        // AZ3 on the hard mode: bots leave a Shard over 50 (Order capStacks 51); humans may take one at any count
        // (designer question 2: "a Shard is the lever to cross 66 on purpose").
        std::uint32_t constexpr kShardBotCap = 50;

        // AZ12 Fel Seep
        std::uint32_t constexpr kSeepEveryMs = 5000;
        float constexpr kSeepRadiusYd = 3.f;
        std::uint32_t constexpr kSeepLifeMs = 20000;
        std::uint32_t constexpr kSeepWarnMs = 1500;         // the spec's 1 s, raised to the warning floor (rule 53)
        std::uint32_t constexpr kSeepTickMs = 1000;
        float constexpr kSeepPct = 30.f;
        std::uint32_t constexpr kSeepLookCeiling = 24;      // rule 48: live look stalkers (the circles never stop)

        // AZ13 the Satyr's Gift
        std::uint32_t constexpr kGiftMs = 20000;
        float constexpr kGiftPct = 50.f;

        // AZ14 Turned (KT-DM's TurnedTemplate: 217220, released at 50% health, topped up at the turn)
        std::int8_t constexpr kTurnedKillPriority = 6;      // above D4's planting imp (5): "Top of the kill order"

        // AZ15 Ironbark's Dream
        std::uint32_t constexpr kDreamFirstMs = 30000;
        std::uint32_t constexpr kDreamEveryMs = 30000;
        std::uint32_t constexpr kDreamLifeMs = 10000;
        std::uint32_t constexpr kDreamWardMs = 10000;
        float constexpr kDreamRadiusYd = 6.f;               // the Build spec's "6 yd bloom" (the record; E 851 says
                                                            // "6 yd across": designer question 3)
        std::uint32_t constexpr kDreamSeats = 3;
        float constexpr kDreamMinFromBossYd = 6.f;          // unruled: not under his feet
        float constexpr kDreamMaxFromBossYd = 30.f;
        float constexpr kDreamTendrilPadYd = 0.5f;          // unruled: the disc clear of every tendril by this
        float constexpr kDreamZBandYd = 6.f;
        std::uint32_t constexpr kDreamPollMs = 250;
        std::uint32_t constexpr kDreamRetryMs = 2000;       // no clear spot: try again
        std::uint32_t constexpr kVoiceLifeMs = 6000;

        // AZ16 Thorn Blades
        std::uint32_t constexpr kBladesFirstMs = 15000;
        std::uint32_t constexpr kBladesEveryMs = 25000;
        std::uint32_t constexpr kBladesMarkMs = 3000;       // marked, then the line locks where they stand
        std::uint32_t constexpr kBladesLockMs = 1500;       // locked, then the blades erupt
        float constexpr kBladesPastYd = 10.f;
        float constexpr kBladesWidthYd = 3.f;
        float constexpr kBladesPct = 90.f;
        float constexpr kBladesMinPairYd = 1.f;             // closer than this: the line runs on a random bearing

        // AZ17 Bonds of the Vine (phase 2 on)
        std::uint32_t constexpr kBondsFirstMs = 10000;      // unruled: into phase 2
        std::uint32_t constexpr kBondsEveryMs = 30000;
        float constexpr kBondsRangeYd = 5.f;
        float constexpr kBondsPct = 10.f;
        std::uint32_t constexpr kBondsTickMs = 1000;
        std::uint32_t constexpr kBondsGraceMs = 2000;       // the tether's warning before its first tick (rule 53)
        std::uint32_t constexpr kBondsMaxMs = kBondsEveryMs;    // rule 48: the next Bonds replaces an unmet one

        // AZ18 Fel Meteor (phase 2 on)
        std::uint32_t constexpr kMeteorFirstMs = 20000;     // unruled: into phase 2 (Bonds at 10 s, so they part)
        std::uint32_t constexpr kMeteorEveryMs = 40000;
        std::uint32_t constexpr kMeteorWarnMs = 4000;
        float constexpr kMeteorRadiusYd = 8.f;
        float constexpr kMeteorPct = 200.f;
        float constexpr kMeteorUnsoakedPct = 100.f;
        std::uint8_t constexpr kMeteorBotSoakers = 3;       // "Soak, lowest Corruption first, 3 or more"
        float constexpr kMeteorZBandYd = 6.f;

        // AZ19 The First Satyr's Heir (phase 3)
        float constexpr kHeirPct = 30.f;
        std::uint32_t constexpr kLashEveryMs = 3000;
        float constexpr kLashPct = 30.f;
        std::uint32_t constexpr kHeirDrainEveryMs = 1000;

        static_assert(kSeepWarnMs >= kWarningFloorMs, "rule 24: Fel Seep's warning");
        static_assert(kBladesMarkMs >= kWarningFloorMs, "rule 24: Thorn Blades' marks");
        static_assert(kBladesLockMs >= kWarningFloorMs, "rule 24: Thorn Blades' locked line");
        static_assert(kBondsGraceMs >= kWarningFloorMs, "rule 24: the tether");
        static_assert(kMeteorWarnMs >= kWarningFloorMs, "rule 24: Fel Meteor");
        static_assert(kSeepAt < kGiftAt && kGiftAt < kTurnAt && kTurnAt == kCorruptionMax, "the thresholds in order");
        static_assert(kReleaseTo > kSeepAt && kReleaseTo < kGiftAt, "a release lands between Fel Seep and the Gift");
        static_assert(kBladesMarkMs + kBladesLockMs < kBladesEveryMs, "one Thorn Blades at a time");
        static_assert(kMeteorWarnMs < kMeteorEveryMs, "one Fel Meteor at a time");
        static_assert(kDreamLifeMs < kDreamEveryMs, "one bloom at a time");
        static_assert(kBondsFirstMs != kMeteorFirstMs, "Bonds and the first Meteor part in phase 2");
        static_assert(kShardBotCap < kGiftAt, "a bot never takes a Shard to cross the Gift");
        static_assert(kTurnedKillPriority > 5, "Turned above D4's planting imp (priority 5)");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // AZ11 the meter
    // ----------------------------------------------------------------------------------------------------------------
    struct Meter
    {
        std::uint32_t value = 0;
        std::uint64_t wardUntilMs = 0;      // Ironbark's Dream: no gains before this
        std::uint64_t giftUntilMs = 0;      // the Satyr's Gift runs to this (0: none)
        bool giftCleansed = false;          // a Dream seat since the Gift began: its end costs nothing
        bool turned = false;
        std::uint64_t seepDueMs = 0;        // the next Fel Seep patch (0: under 33)
    };

    struct GainResult
    {
        std::uint32_t before = 0;
        std::uint32_t after = 0;
        bool refused = false;               // Turned or warded: nothing changed
        bool warded = false;
        bool seep = false;                  // crossed 33 upward (Fel Seep starts in 5 s)
        bool gift = false;                  // the Gift began: cast it
        bool turn = false;                  // at 100 and not Turned: turn the player
    };

    enum class GiftEnd : std::uint8_t
    {
        None,
        Cleansed,                           // ran out after a Dream seat: no cost
        Jump,                               // ran out uncleansed: the meter is 100 now (turn the player)
    };

    // Every player's meter for one pull, keyed by the player's raw guid (the package lives one pull: no static table).
    class Meters
    {
    public:
        Meter const* Find(std::uint64_t who) const
        {
            auto it = _m.find(who);
            return it == _m.end() ? nullptr : &it->second;
        }

        std::uint32_t Value(std::uint64_t who) const
        {
            Meter const* m = Find(who);
            return m ? m->value : 0;
        }

        bool Turned(std::uint64_t who) const
        {
            Meter const* m = Find(who);
            return m && m->turned;
        }

        bool Warded(std::uint64_t who, std::uint64_t now) const
        {
            Meter const* m = Find(who);
            return m && now < m->wardUntilMs;
        }

        bool GiftActive(std::uint64_t who) const
        {
            Meter const* m = Find(who);
            return m && m->giftUntilMs != 0;
        }

        // A gain (never a loss: only the Dream lowers the meter). Refused while Turned or warded.
        GainResult Gain(std::uint64_t who, std::uint32_t amount, std::uint64_t now)
        {
            Meter& m = _m[who];
            GainResult r;
            r.before = r.after = m.value;
            if (m.turned || now < m.wardUntilMs)
            {
                r.refused = true;
                r.warded = !m.turned;
                return r;
            }
            m.value = std::min(Tune::kCorruptionMax, m.value + amount);
            Settle(m, r.before, now, r);
            return r;
        }

        // `.dbtest`: the meter set to `value` (up or down), with the crossings it makes.
        GainResult Set(std::uint64_t who, std::uint32_t value, std::uint64_t now)
        {
            Meter& m = _m[who];
            GainResult r;
            r.before = m.value;
            m.value = std::min(Tune::kCorruptionMax, value);
            Settle(m, r.before, now, r);
            return r;
        }

        // The Gift's clock (every poll).
        GiftEnd TickGift(std::uint64_t who, std::uint64_t now)
        {
            auto it = _m.find(who);
            if (it == _m.end() || !it->second.giftUntilMs || now < it->second.giftUntilMs || it->second.turned)
                return GiftEnd::None;
            Meter& m = it->second;
            m.giftUntilMs = 0;
            if (m.giftCleansed)
            {
                m.giftCleansed = false;
                GainResult r;
                Settle(m, m.value, now, r);     // still at 66 or more: a new Gift
                return GiftEnd::Cleansed;
            }
            m.value = Tune::kCorruptionMax;
            return GiftEnd::Jump;
        }

        // A Dream seat: 0, warded kDreamWardMs, a running Gift's cost lifted (its buff stays).
        void Cleanse(std::uint64_t who, std::uint64_t now)
        {
            Meter& m = _m[who];
            m.value = 0;
            m.wardUntilMs = now + Tune::kDreamWardMs;
            if (m.giftUntilMs)
                m.giftCleansed = true;
            m.seepDueMs = 0;
        }

        // The charm landed: frozen at 100 until the release; the Gift is over.
        void SetTurned(std::uint64_t who)
        {
            Meter& m = _m[who];
            m.turned = true;
            m.value = Tune::kCorruptionMax;
            m.giftUntilMs = 0;
            m.giftCleansed = false;
            m.seepDueMs = 0;
        }

        // Beaten to half health (or died Turned): back at 50.
        void Release(std::uint64_t who, std::uint64_t now)
        {
            Meter& m = _m[who];
            m.turned = false;
            m.value = Tune::kReleaseTo;
            m.giftUntilMs = 0;
            m.giftCleansed = false;
            m.seepDueMs = 0;
            GainResult r;
            Settle(m, 0, now, r);
        }

        // A Fel Seep patch is due now (and the next one is scheduled).
        bool SeepDue(std::uint64_t who, std::uint64_t now)
        {
            auto it = _m.find(who);
            if (it == _m.end())
                return false;
            Meter& m = it->second;
            if (m.turned || m.value < Tune::kSeepAt || !m.seepDueMs || now < m.seepDueMs)
                return false;
            m.seepDueMs = DireMaulAlzzin::NextDue(m.seepDueMs, Tune::kSeepEveryMs, now);
            return true;
        }

        std::vector<std::uint64_t> Players() const
        {
            std::vector<std::uint64_t> out;
            out.reserve(_m.size());
            for (auto const& [who, m] : _m)
                out.push_back(who);
            return out;
        }

        std::size_t Size() const { return _m.size(); }
        void Clear() { _m.clear(); }

    private:
        // After a change: Fel Seep's schedule, the Gift's start, the turn.
        static void Settle(Meter& m, std::uint32_t before, std::uint64_t now, GainResult& r)
        {
            r.after = m.value;
            if (m.value < Tune::kSeepAt)
                m.seepDueMs = 0;
            else if (!m.seepDueMs && !m.turned)
            {
                m.seepDueMs = now + Tune::kSeepEveryMs;
                r.seep = before < Tune::kSeepAt;
            }
            if (!m.turned && m.value >= Tune::kGiftAt && !m.giftUntilMs && m.value < Tune::kTurnAt)
            {
                m.giftUntilMs = now + Tune::kGiftMs;
                m.giftCleansed = false;
                r.gift = true;
            }
            if (!m.turned && m.value >= Tune::kTurnAt)
                r.turn = true;
        }

        std::unordered_map<std::uint64_t, Meter> _m;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // AZ3, AZ15-AZ19 rules
    // ----------------------------------------------------------------------------------------------------------------

    // AZ3: a player may take a Shard (bots leave it over 50).
    constexpr bool ShardAllowed(bool bot, std::uint32_t corruption)
    {
        return !bot || corruption <= Tune::kShardBotCap;
    }

    // AZ15 none in phase 3; AZ17, AZ18 from phase 2 on.
    constexpr bool DreamsRun(std::uint32_t phase)
    {
        return phase != kPhaseHeir;
    }

    constexpr bool PhaseTwoOn(std::uint32_t phase)
    {
        return phase == kPhaseBreach || phase == kPhaseHeir;
    }

    // AZ16: the locked line through `a` and `b`, `past` yd beyond each; closer than kBladesMinPairYd (or one player),
    // it runs through `a` on `fallbackBearing` (radians).
    struct Segment
    {
        Vec2 from;
        Vec2 to;
    };

    inline Segment BladeLine(Vec2 a, Vec2 b, float past, float fallbackBearing)
    {
        float const d = DungeonKit::Distance(a, b);
        bool const pair = d >= Tune::kBladesMinPairYd;
        float const bearing = pair ? DungeonKit::BearingTo(a, b) : fallbackBearing;
        Vec2 const end = pair ? b : a;
        return { DungeonKit::Advance(a, bearing, -past), DungeonKit::Advance(end, bearing, past) };
    }

    // AZ18: one soaker's share of the Meteor (n bodies inside); nobody: kMeteorUnsoakedPct to everyone, no Corruption.
    struct MeteorShare
    {
        float pct = 0.f;
        std::uint32_t corruption = 0;
        bool unsoaked = false;
    };

    constexpr MeteorShare MeteorSplit(std::uint32_t soakers)
    {
        if (!soakers)
            return { Tune::kMeteorUnsoakedPct, 0, true };
        return { Tune::kMeteorPct / float(soakers), (Tune::kMeteorCorruption + soakers / 2) / soakers, false };
    }

    // AZ19 Lash: the index of the point nearest `tip` (nullopt: none).
    inline std::optional<std::size_t> NearestIndex(Vec2 tip, std::vector<Vec2> const& points)
    {
        std::optional<std::size_t> best;
        float bestD = 0.f;
        for (std::size_t i = 0; i < points.size(); ++i)
        {
            float const d = DungeonKit::Distance(tip, points[i]);
            if (!best || d < bestD)
            {
                best = i;
                bestD = d;
            }
        }
        return best;
    }

    // AZ17: the pair's anchor (the tank when one of them is; "the other comes to him"), as 0 (a) or 1 (b).
    constexpr std::size_t BondsAnchor(bool aIsTank, bool bIsTank)
    {
        return (!aIsTank && bIsTank) ? 1 : 0;
    }
}

#endif
