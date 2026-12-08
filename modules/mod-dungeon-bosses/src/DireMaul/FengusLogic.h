/*
 * mod-dungeon-bosses, Dire Maul D12: Guard Fengus (14321), pure half (no engine headers;
 * tests/dire_maul_fengus_test.cpp). Build spec docs/dungeons/dire-maul-3-north.md "Guard Fengus" (GF1-GF8, Build spec
 * 643-688), the favor frame (north doc 45-84), Da Court HM6/HM7 (north doc 1426-1570, 1682-1683); hub rulings 75-79,
 * 102, 112, 121, 124, 130; handoff section 3.5 D12 digest, 3.6, 3.8 (his courtyard, NAVMESH North 3), section 7 #25 A
 * (his patrol trimmed to the courtyard) and section 10.
 *
 * What lives here: his spell ids (inside DireMaulRework::kSpellsFengus; apps/dbc-tools source/npcs/dire_maul/
 * guard_fengus.py declares the same ids), his text groups, the drill tags G1-N's row 12 and Da Court's row 16 read,
 * every percent and timer (`namespace Tune`, rule 24), the courtyard (the leash polygon, the nine pillars and the block
 * as circles: the flee blockers and the Charge lane's clip), the Ferocity count (GF2, normal and heroic), Winded and
 * the yield rule (GF5, GF7), the Shield Charge rule and lane clip (GF4), the mark pick (GF1, RB-70), and Da Court's
 * chase timeline (HM6, HM7: the move D15H runs through HenchmanMoves.h).
 *
 * Frame: WoW's map axes (+x north, +y west); NAVMESH North 3 ("north_fengus.out", 2026-12-05).
 */

#ifndef MOD_DUNGEON_BOSSES_DIRE_MAUL_FENGUS_LOGIC_H
#define MOD_DUNGEON_BOSSES_DIRE_MAUL_FENGUS_LOGIC_H

#include "DireMaulRework.h"
#include "DungeonKitArena.h"
#include "DungeonKitLogic.h"
#include "DungeonKitMath.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace DireMaulFengus
{
    using DireMaulRework::kSpellsFengus;
    using DungeonKit::Arena;
    using DungeonKit::ArenaRegion;
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (218080-218091; guard_fengus.py). 218092-218139 spare.
    // ----------------------------------------------------------------------------------------------------------------
    enum FengusSpells : std::uint32_t
    {
        SPELL_MARK              = kSpellsFengus.first + 0,      // GF1 / HM6 the chase mark on the chased player
        SPELL_FEROCITY          = kSpellsFengus.first + 1,      // GF2 the stack count on him (script-set)
        SPELL_STRIKE            = kSpellsFengus.first + 2,      // GF2 / HM6 a blow on the chased player (melee class)
        SPELL_CHARGE_CAST       = kSpellsFengus.first + 3,      // GF4 the 2 s mark's bar (must land)
        SPELL_CHARGE_HIT        = kSpellsFengus.first + 4,      // GF4 the 4 yd lane's hit (resolve copy, Physical)
        SPELL_CHARGE_LOOK       = kSpellsFengus.first + 5,      // GF4 the charge's look on him (SV 4259)
        SPELL_WINDED            = kSpellsFengus.first + 6,      // GF5 stunned 5 s, 50% more damage taken
        SPELL_SHRUG_LOOK        = kSpellsFengus.first + 7,      // GF3 a control shrugged off (SV 4343)
        SPELL_BLOOD_HEAL        = kSpellsFengus.first + 8,      // GF6 heroic: 1% of his health per blow
        SPELL_COURT_WHIRL_CAST  = kSpellsFengus.first + 9,      // HM7 the 1 s Whirlwind bar
        SPELL_COURT_WHIRL_HIT   = kSpellsFengus.first + 10,     // HM7 the 8 yd circle's hit (resolve copy, Physical)
        SPELL_COURT_WHIRL_LOOK  = kSpellsFengus.first + 11,     // HM7 the spin as it lands (SV 8377)
    };
    std::uint32_t constexpr kSpellsUsed = 12;

    // Stock ids the fight keeps (rule 16: read, never edited).
    std::uint32_t constexpr SPELL_STOCK_FEROCITY_BUFF = 22817;  // Fengus' Ferocity, his gossip buff before the throne
    std::uint32_t constexpr kGossipMenu = 5734;                 // stock menu; option 0 gives 22817 (SmartAI row 7)
    std::uint32_t constexpr kGossipOptionBuff = 0;

    // ----------------------------------------------------------------------------------------------------------------
    // Texts (rule 33: 0-based as the spec prints them; group 0 is his stock frenzy emote, kept and unused)
    // ----------------------------------------------------------------------------------------------------------------
    enum FengusTexts : std::uint8_t
    {
        EMOTE_STOCK_FRENZY  = 0,    // stock "%s goes into a frenzy!" (unused after the rework)
        YELL_AGGRO          = 1,    // "Fengus smell you. Fengus ALWAYS smell you."
        YELL_CHASE          = 2,    // "You! Fengus chase YOU now!" (GF1)
        YELL_SHRUG          = 3,    // "Dat not work twice!" (GF3)
        EMOTE_WINDED        = 4,    // "%s doubles over, out of breath." (GF5, type 41)
        YELL_BLOOD          = 5,    // "More! MORE!" (GF6 heroic)
        YELL_YIELD          = 6,    // "Stop... stop. You too fast for Fengus. Take da key." (GF7)
        YELL_DEATH          = 7,    // "Fengus... tired..."
    };

    // The drill tags (STAGE-G1-N-REPORT.md, program dire-maul-north-shapes, BM src/MechanicDrill.h kDmnTag*): row 12's
    // block 568-575 (570-575 free, live only) and row 16's Fengus pair.
    std::uint32_t constexpr kTagChase = 568;            // GF1 the chaser's catch circle on him (the flee rule)
    std::uint32_t constexpr kTagShieldCharge = 569;     // GF4 the 4 yd lane to the mark's spot
    std::uint32_t constexpr kTagCourtChase = 620;       // HM6 Da Court: the chaser's catch circle (flee)
    std::uint32_t constexpr kTagCourtWhirl = 621;       // HM7 Da Court: his 8 yd Whirlwind

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (rule 24: every percent a constexpr, every timer named, warnings checked against the 1.5 s floor)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // Section 3.6 (hub ruling 79): the normal body is this WP's template; the heroic one is WP-H's.
        inline constexpr NH<std::uint32_t> kBossHealth{ 180000, 290000 };

        // GF1 The Chase
        std::uint32_t constexpr kMarkWaitMs = 2000;             // the mark, then the chase
        std::uint32_t constexpr kChaseMs = 30000;
        std::uint32_t constexpr kNoMarkRetryMs = 1000;          // nobody to mark (a pet pull, all off his floor)

        // GF2 Ferocity
        std::uint32_t constexpr kStackEveryMs = 3000;
        std::uint32_t constexpr kNormalStackCap = 10;           // "ten stacks by the end", all dropped at each mark
        std::uint32_t constexpr kStackCeiling = 100;            // rule 48: heroic has no cap; the technical ceiling
        float constexpr kBaseRunPct = 70.f;                     // of a player's run speed (7 yd/s)
        float constexpr kRunPctPerStack = 10.f;                 // added, not multiplied (heroic: 120% at 5, 150% at 8)
        float constexpr kAttackSpeedPerStack = 0.1f;
        std::uint32_t constexpr kBaseSwingMs = 2000;            // one blow every 2 s at 0 stacks, 1 s at ten
        inline constexpr NH<float> kBlowPct{ 30.f, 40.f };      // a tank takes it on armor (Physical, melee class)

        // GF3 Shrug It Off: the counts and times are KT-DM's ShrugItOffRule (DireMaulKitLogic.h); the yell's throttle.
        std::uint32_t constexpr kShrugYellGapMs = 6000;
        // The taunt turns the chase on the taunter (the counter's 3 s, then 1.5 s): the chase's target meanwhile.
        float constexpr kControlProtectYd = 8.f;                // bots spend controls within 8 yd of the mark

        // GF4 Shield Charge
        float constexpr kChargeMinYd = 20.f;                    // the chased player is farther than this
        std::uint32_t constexpr kChargeEveryMs = 10000;         // at most once per 10 s
        std::uint32_t constexpr kChargeWarnMs = 2000;           // the bar and the lane (hub Open rulings 8: was 1.5)
        float constexpr kChargeWidthYd = 4.f;
        inline constexpr NH<float> kChargePct{ 50.f, 70.f };
        float constexpr kChargeMinLengthYd = 8.f;               // a lane clipped shorter than this: no Charge (retry)
        float constexpr kChargeSpeed = 30.f;                    // yd/s along the lane after the bar
        float constexpr kObstaclePadYd = 1.5f;                  // the lane stops this short of a pillar or the block

        // GF5 Winded
        std::uint32_t constexpr kWindedMs = 5000;
        std::uint32_t constexpr kWindedDamageTakenPct = 50;

        // GF6 Blood in the Air (heroic)
        std::uint32_t constexpr kBloodStacksPerBlow = 2;
        float constexpr kBloodHealPct = 1.f;
        std::uint32_t constexpr kBloodYellGapMs = 8000;

        // GF7 The yield (Run Him Ragged, hub ruling 77)
        std::uint32_t constexpr kYieldWinded = 2;
        float constexpr kYieldPct = 10.f;

        std::uint32_t constexpr kRetryMs = 1000;                // rule 15: a refused bar tries again in 1 s

        // ---- Da Court (HM6, HM7; hub ruling 102; the move D15H runs, HenchmanMoves.h MOVE_FENGUS_*) ----------------
        // A cycle is 5 s: he chases the marked player, then (except after the last) stops for a 1 s Whirlwind; the
        // next mark is at the cycle's end. Four cycles are the round's 8 beats of 2.5 s (designer question 1).
        std::uint32_t constexpr kCourtChases = 4;
        std::uint32_t constexpr kCourtCycleMs = 5000;
        std::uint32_t constexpr kCourtWhirlWarnMs = 1000;       // ruling 102: "a 1 sec telegraph" (hard mode)
        float constexpr kCourtWhirlRadiusYd = 8.f;
        float constexpr kCourtBaseRunPct = 90.f;                // "starts at 90% of a player's speed"
        float constexpr kCourtRunPctPerSecond = 10.f;           // "and gains 10% a second"
        float constexpr kCourtBlowPct = 90.f;                   // "a beat that hits is 90%"
        float constexpr kCourtWhirlPct = 90.f;
        float constexpr kCourtPickRangeYd = 60.f;               // a picked chase target is within this of the anchor
        std::uint32_t constexpr kCourtTickMs = 100;             // the move's own clock on the owner's event processor

        static_assert(kMarkWaitMs >= DireMaulRework::kWarningFloorMs, "GF1 warning under the 1.5 s floor");
        static_assert(kChargeWarnMs >= DireMaulRework::kWarningFloorMs, "GF4 warning under the 1.5 s floor");
        static_assert(kChaseMs / kStackEveryMs == kNormalStackCap, "GF2: ten stacks by the end of a normal chase");
        static_assert(kCourtWhirlWarnMs < kCourtCycleMs, "HM7: the Whirlwind fits inside a cycle");
        static_assert(kCourtChases * kCourtCycleMs == 20000, "HM6: four chases are the round's 8 beats of 2.5 s");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The courtyard (NAVMESH North 3; handoff section 3.8)
    // ----------------------------------------------------------------------------------------------------------------

    struct Spot
    {
        float x;
        float y;
        float z;
    };

    Spot constexpr kSpawn{ 356.8f, 258.3f, 11.65f };            // creature 248079
    float constexpr kFloorZ = 11.65f;                           // the DB / vmap floor at his spawn (rule 51)
    // Rule 64: the courtyard floor z 9..14 (patrol nodes 11.2 to 12.2); the lower floor of his stock patrol legs reads
    // 2.8 to 2.9 and is outside the band.
    float constexpr kRoomZMin = 9.f;
    float constexpr kRoomZMax = 14.f;

    // The courtyard's mesh bounding box (17,070 sq yd, walls on 165 of 185 samples, 20 doorways).
    inline std::array<Vec2, 4> constexpr kRoom{ {
        { 313.8f, 192.2f }, { 458.2f, 192.2f }, { 458.2f, 319.8f }, { 313.8f, 319.8f },
    } };

    // A pillar or a piece of the block: a circle on the floor.
    struct Obstacle
    {
        float x;
        float y;
        float r;
    };

    // The nine pillars (holes of 4.5 to 6.5 yd: radius half the larger side) and the 14 by 11.5 block at (427.0, 275.1)
    // as three overlapping circles (x 416.7..437.3, y 269.1..281.1: the block x 420.2..434.2, y 269.2..280.8 inside).
    inline std::array<Obstacle, 12> constexpr kObstacles{ {
        { 365.4f, 267.1f, 3.3f }, { 370.2f, 239.1f, 3.3f }, { 403.8f, 267.0f, 3.3f }, { 392.3f, 276.7f, 3.0f },
        { 398.8f, 238.9f, 3.3f }, { 377.1f, 276.9f, 3.0f }, { 406.4f, 251.9f, 2.8f }, { 362.6f, 252.2f, 2.8f },
        { 384.5f, 233.8f, 2.5f }, { 422.7f, 275.1f, 6.0f }, { 427.0f, 275.1f, 6.0f }, { 431.3f, 275.1f, 6.0f },
    } };
    std::size_t constexpr kPillarCount = 9;

    inline Arena CourtyardArena()
    {
        return Arena(ArenaRegion::Polygon(std::vector<Vec2>(kRoom.begin(), kRoom.end()), kRoomZMin, kRoomZMax));
    }

    inline Vec2 PlaneOf(Spot s)
    {
        return { s.x, s.y };
    }

    inline bool InRoom(Vec2 p)
    {
        return DungeonKit::PointInPolygon(kRoom, p);
    }

    inline bool InRoomBand(Vec2 p, float z)
    {
        return z >= kRoomZMin && z <= kRoomZMax && InRoom(p);
    }

    // Inside a pillar or the block, `pad` yd wider.
    inline bool InObstacle(Vec2 p, float pad = 0.f)
    {
        for (Obstacle const& o : kObstacles)
            if (DungeonKit::Distance({ o.x, o.y }, p) < o.r + pad)
                return true;
        return false;
    }

    // On the courtyard floor, off every pillar and the block.
    inline bool OnFloor(Vec2 p, float pad = 0.f)
    {
        return InRoom(p) && !InObstacle(p, pad);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // GF2 Ferocity: speed and swing by stacks
    // ----------------------------------------------------------------------------------------------------------------

    // His run speed as a percent of a player's: 70% plus 10% per stack.
    constexpr float RunPct(std::uint32_t stacks)
    {
        return Tune::kBaseRunPct + Tune::kRunPctPerStack * float(stacks);
    }

    // The time between blows: 2 s at 0 stacks, 10% more attack speed per stack (1 s at ten, 0.8 s at fifteen).
    constexpr std::uint32_t SwingMs(std::uint32_t stacks)
    {
        return std::uint32_t(float(Tune::kBaseSwingMs) / (1.f + Tune::kAttackSpeedPerStack * float(stacks)) + 0.5f);
    }

    // The stacks a slowed chaser keeps of his speed: a slow aura's modifier (negative percent) applied on top.
    constexpr float SlowedRate(float runPct, int slowPct)
    {
        float const factor = std::max(0.f, 100.f + float(std::min(0, slowPct))) / 100.f;
        return runPct / 100.f * factor;
    }

    // One pull's Ferocity count (GF2, GF6): normal ten stacks a chase, all dropped at each mark; heroic no cap (the
    // technical ceiling, rule 48), half kept rounded up at each mark (No Rest), two more per blow (Blood in the Air).
    class FerocityCount
    {
    public:
        explicit FerocityCount(bool heroic = false) : _heroic(heroic) { }

        // A new mark: normal drops every stack; heroic keeps half of the current count, rounded up.
        void NewChase()
        {
            std::uint32_t const now = Stacks();
            _kept = _heroic ? (now + 1) / 2 : 0;
            _fromTime = 0;
            _fromBlows = 0;
        }

        // The chase has run `elapsedMs` (time stacks: one every 3 s).
        void SetElapsed(std::uint32_t elapsedMs) { _fromTime = elapsedMs / Tune::kStackEveryMs; }

        // A blow landed on a player (heroic: two more stacks).
        void OnBlow()
        {
            if (_heroic)
                _fromBlows += Tune::kBloodStacksPerBlow;
        }

        std::uint32_t Raw() const { return _kept + _fromTime + _fromBlows; }

        std::uint32_t Stacks() const
        {
            std::uint32_t const raw = Raw();
            if (!_heroic)
                return std::min(raw, Tune::kNormalStackCap);
            return std::min(raw, Tune::kStackCeiling);
        }

        bool CeilingHit() const { return _heroic && Raw() >= Tune::kStackCeiling; }
        void Reset() { _kept = _fromTime = _fromBlows = 0; }
        bool Heroic() const { return _heroic; }

    private:
        bool _heroic = false;
        std::uint32_t _kept = 0;
        std::uint32_t _fromTime = 0;
        std::uint32_t _fromBlows = 0;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // GF5 / GF7 / GF8: how a chase ends, Winded and the yield
    // ----------------------------------------------------------------------------------------------------------------

    enum class ChaseEnd : std::uint8_t
    {
        TimedOut,       // the 30 s ran out
        TargetDied,     // the chased player died (ruling 130: as if timed out, never Winded)
        TargetLost,     // the chased player left (the map, the courtyard band): a new mark, never Winded
    };

    // A chase that ran its time with no blow landed on a player leaves him Winded.
    constexpr bool WindedAfter(ChaseEnd end, std::uint32_t blowsLanded)
    {
        return end == ChaseEnd::TimedOut && blowsLanded == 0;
    }

    enum class YieldCall : std::uint8_t
    {
        None,       // above the line, or the favor already lost
        Yield,      // two Winded before 10%: he yields at 10% (the damage that crosses it is clamped)
        Lose,       // he crossed 10% with fewer than two Winded: he fights to his death (favor lost for the pull)
    };

    // A hit takes him from `beforePct` to `afterPct` of his health.
    constexpr YieldCall YieldOnHit(float beforePct, float afterPct, std::uint32_t winded, bool favorLost)
    {
        if (favorLost || beforePct <= Tune::kYieldPct || afterPct > Tune::kYieldPct)
            return YieldCall::None;
        return winded >= Tune::kYieldWinded ? YieldCall::Yield : YieldCall::Lose;
    }

    // The damage a yielding hit may still deal: down to the 10% line, never below it (at least 0).
    inline std::uint32_t ClampToYieldLine(std::uint32_t health, std::uint32_t maxHealth, std::uint32_t damage)
    {
        std::uint32_t const line = std::uint32_t(std::ceil(double(maxHealth) * Tune::kYieldPct / 100.0));
        if (health <= line)
            return 0;
        return std::min(damage, health - line);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // GF4 Shield Charge
    // ----------------------------------------------------------------------------------------------------------------

    // The Charge is due: the chased player is over 20 yd away and 10 s have passed since the last bar (or none yet).
    constexpr bool ChargeDue(float distYd, std::uint64_t nowMs, std::optional<std::uint64_t> lastMs)
    {
        if (distYd <= Tune::kChargeMinYd)
            return false;
        return !lastMs || nowMs >= *lastMs + Tune::kChargeEveryMs;
    }

    // Where a lane from `from` to `to` (the mark's spot) ends (rule 44): at `to` when the 4 yd lane is clear, else
    // kObstaclePadYd short of the first pillar or block it meets, or of the courtyard's edge. nullopt when what is left
    // is shorter than kChargeMinLengthYd (no Charge this time; the script retries).
    inline std::optional<Vec2> ChargeEnd(Vec2 from, Vec2 to)
    {
        float const length = DungeonKit::Distance(from, to);
        if (length < 0.5f)
            return std::nullopt;
        float const bearing = DungeonKit::BearingTo(from, to);
        float const half = Tune::kChargeWidthYd * 0.5f;
        float reach = length;
        float constexpr step = 0.5f;
        for (float d = step; d <= length + 0.001f; d += step)
        {
            Vec2 const p = DungeonKit::Advance(from, bearing, d);
            if (!InRoom(p) || InObstacle(p, half))
            {
                reach = std::max(0.f, d - Tune::kObstaclePadYd);
                break;
            }
        }
        if (reach < Tune::kChargeMinLengthYd)
            return std::nullopt;
        return reach >= length ? to : DungeonKit::Advance(from, bearing, reach);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // GF1: the mark (a random living player on his floor, the tank included; not the player just chased while another
    // qualifies; RB-70: a player with no live mark first)
    // ----------------------------------------------------------------------------------------------------------------

    struct MarkCandidate
    {
        std::uint64_t id = 0;
        bool onFloor = true;        // rule 5: inside the courtyard band
        bool marked = false;        // already carries a live mark (a Da Court mark from another owner)
    };

    // The index of the pick, nullopt when nobody qualifies. `rand(n)` returns [0, n).
    template <class Rand>
    std::optional<std::size_t> PickMark(std::vector<MarkCandidate> const& candidates, std::uint64_t last, Rand&& rand)
    {
        for (int pass = 0; pass < 3; ++pass)
        {
            std::vector<std::size_t> pool;
            for (std::size_t i = 0; i < candidates.size(); ++i)
            {
                MarkCandidate const& c = candidates[i];
                if (!c.onFloor)
                    continue;
                if (pass < 2 && last && c.id == last)
                    continue;
                if (pass < 1 && c.marked)
                    continue;
                pool.push_back(i);
            }
            if (!pool.empty())
                return pool[rand(pool.size())];
        }
        return std::nullopt;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Da Court (HM6, HM7): the chase move's timeline
    // ----------------------------------------------------------------------------------------------------------------

    enum class CourtPhase : std::uint8_t
    {
        Chase,      // chasing cycle `index`'s player
        Whirl,      // stopped: the 1 s Whirlwind warning (not after the last chase)
        Done,
    };

    struct CourtStep
    {
        CourtPhase phase = CourtPhase::Done;
        std::uint32_t index = 0;            // the cycle (0-based)
        std::uint32_t inCycleMs = 0;        // ms since the cycle began
    };

    // The move's total running time for `chases` chases (what RunHenchmanMove returns).
    constexpr std::uint32_t CourtTotalMs(std::uint32_t chases)
    {
        return chases * Tune::kCourtCycleMs;
    }

    // Where the move stands `elapsedMs` after it started, for `chases` chases.
    constexpr CourtStep CourtStepAt(std::uint32_t elapsedMs, std::uint32_t chases)
    {
        CourtStep s;
        if (!chases || elapsedMs >= CourtTotalMs(chases))
            return s;
        s.index = elapsedMs / Tune::kCourtCycleMs;
        s.inCycleMs = elapsedMs % Tune::kCourtCycleMs;
        bool const last = s.index + 1 == chases;
        s.phase = !last && s.inCycleMs >= Tune::kCourtCycleMs - Tune::kCourtWhirlWarnMs ? CourtPhase::Whirl
            : CourtPhase::Chase;
        return s;
    }

    // His speed `inCycleMs` into a chase: 90% of a player's, 10% more each whole second.
    constexpr float CourtRunPct(std::uint32_t inCycleMs)
    {
        return Tune::kCourtBaseRunPct + Tune::kCourtRunPctPerSecond * float(inCycleMs / 1000);
    }

    // His swing in a chase: the Ferocity swing with one stack per whole second (designer question 2).
    constexpr std::uint32_t CourtSwingMs(std::uint32_t inCycleMs)
    {
        return SwingMs(inCycleMs / 1000);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rule 18 numbers
    // ----------------------------------------------------------------------------------------------------------------

    // Damage a group deals by `seconds` with `windows` Winded windows (5 s at +50%), at `dps` effective per second.
    constexpr float DamageBy(float seconds, std::uint32_t windows, float dps)
    {
        float const windowExtra = float(windows) * float(Tune::kWindedMs) / 1000.f * dps
            * float(Tune::kWindedDamageTakenPct) / 100.f;
        return seconds * dps + windowExtra;
    }

    // The second clean chase ends (and his second Winded starts) this long after the pull: two cycles of mark, chase
    // and Winded, less the last Winded.
    constexpr float SecondWindedAtS()
    {
        return 2.f * float(Tune::kMarkWaitMs + Tune::kChaseMs) / 1000.f + float(Tune::kWindedMs) / 1000.f;
    }
}

#endif
