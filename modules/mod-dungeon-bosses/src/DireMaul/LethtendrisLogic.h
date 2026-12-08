/*
 * mod-dungeon-bosses, Dire Maul D3: Lethtendris (14327) with Pimgib (14349), pure half (no engine headers;
 * tests/dire_maul_lethtendris_test.cpp). Build spec docs/dungeons/dire-maul-1-east.md "Lethtendris with Pimgib"
 * (LT1-LT11, Build spec 620-679); handoff section 3.5 D3 digest, 3.6 (numbers), 3.8 (NAVMESH east_leth), 3.9 row 3
 * (G1-E's tags), section 10 (every section 7 recommendation taken).
 *
 * What lives here: her spell ids (inside DireMaulRework::kSpellsLethtendris; apps/dbc-tools
 * source/npcs/dire_maul/lethtendris.py declares the same ids), her creature (the Web's Flow stalker), her text groups,
 * the drill tags she registers with, every percent and timer (`namespace Tune`, rule 24), the Web's spots, her floor
 * and the bots' bounds, the cast loop (Void Bolt, Void Arc, Shadow Bolt Volley), the Flow's cycle (fed, Withdrawal,
 * the summon), Gorged's damage and size factors, Void Arc's jumps, and the spec's cycle-rate sums (rule 18).
 */

#ifndef MOD_DUNGEON_BOSSES_DIRE_MAUL_LETHTENDRIS_LOGIC_H
#define MOD_DUNGEON_BOSSES_DIRE_MAUL_LETHTENDRIS_LOGIC_H

#include "DireMaulRework.h"
#include "DungeonKitLogic.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

namespace DireMaulLethtendris
{
    using DireMaulRework::kSpellsLethtendris;
    using DireMaulRework::Point3;
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (217370-217390; lethtendris.py). 217391-217429 spare.
    // ----------------------------------------------------------------------------------------------------------------
    enum LethtendrisSpells : std::uint32_t
    {
        SPELL_VOID_BOLT         = kSpellsLethtendris.first + 0,     // LT2 the 3 s bar on the tank (kickable, Shadow)
        SPELL_VOID_BOLT_HIT     = kSpellsLethtendris.first + 1,     // LT2 the hit (resolve copy, Shadow)
        SPELL_VOID_ARC          = kSpellsLethtendris.first + 2,     // LT3 the 2.5 s bar on a random player (kickable)
        SPELL_VOID_ARC_HIT      = kSpellsLethtendris.first + 3,     // LT3 the first hit (resolve copy, SV 8990)
        SPELL_VOID_ARC_JUMP_HIT = kSpellsLethtendris.first + 4,     // LT3 a jump's hit (resolve copy, no look)
        SPELL_VOID_ARC_LOOK     = kSpellsLethtendris.first + 5,     // LT3 the jump's arc, player to player (SV 8990)
        SPELL_VOLLEY            = kSpellsLethtendris.first + 6,     // LT4 the 3 s bar (kickable, Shadow)
        SPELL_VOLLEY_HIT        = kSpellsLethtendris.first + 7,     // LT4 the hit on everyone (resolve copy, SV 2318)
        SPELL_GORGED            = kSpellsLethtendris.first + 8,     // LT1 +15% damage done a stack (SV 4056)
        SPELL_FLOW              = kSpellsLethtendris.first + 9,     // LT1 Pimgib's channel on her (SV 12657)
        SPELL_FLOW_WEB          = kSpellsLethtendris.first + 10,    // LT1 the Web stalker's channel on Pimgib
        SPELL_WITHDRAWAL        = kSpellsLethtendris.first + 11,    // LT7 +50% damage taken a stack spent (script)
        SPELL_MISSILES_HIT      = kSpellsLethtendris.first + 12,    // LT8 one leak (resolve copy, Arcane, SV 271)
        SPELL_COME_BACK         = kSpellsLethtendris.first + 13,    // LT9 the 3 s summon bar (InterruptFlags 0)
        SPELL_BLAST_WAVE        = kSpellsLethtendris.first + 14,    // LT6 Pimgib's 2 s bar (Fire, InterruptFlags 0)
        SPELL_BLAST_WAVE_HIT    = kSpellsLethtendris.first + 15,    // LT6 the circle's hit (resolve copy, Fire)
        SPELL_BLAST_WAVE_SLOW   = kSpellsLethtendris.first + 16,    // LT6 the rider: -50% speed for 6 s
        SPELL_BLAST_WAVE_LOOK   = kSpellsLethtendris.first + 17,    // LT6 the burst on Pimgib (SV 11220)
        SPELL_STARVED           = kSpellsLethtendris.first + 18,    // LT10 heroic: the enrage's look on her (SV 870)
        SPELL_STARVED_HIT       = kSpellsLethtendris.first + 19,    // LT10 heroic: the drain on everyone (resolve copy)
        SPELL_WEB_FLOOR         = kSpellsLethtendris.first + 20,    // the Web's floor patch on the stalker (a State)
    };
    std::uint32_t constexpr kSpellsUsed = 21;

    // Her three casts, in the loop's order (LT2-LT4).
    inline std::uint32_t constexpr kLoopSpells[] = { SPELL_VOID_BOLT, SPELL_VOID_ARC, SPELL_VOLLEY };

    // ----------------------------------------------------------------------------------------------------------------
    // Creatures (handoff section 3.3: 301640-301644 are D3's). 301641-301644 spare. The Web is S0's GO_THE_WEB 301499.
    // ----------------------------------------------------------------------------------------------------------------
    enum LethtendrisCreatures : std::uint32_t
    {
        NPC_WEB_FLOW            = 301640,   // LT1 the Flow's source at the Web (a kit helper; its DB spawn 3016400)
    };

    // The DB guids of the D3 rev (data/sql/updates/pending_db_world/rev_lethtendris_dire_maul.sql) and the stock ones.
    std::uint32_t constexpr kSpawnLethtendris = 248299;
    std::uint32_t constexpr kSpawnPimgib = 248300;
    std::uint32_t constexpr kSpawnWebFlow = 3016400;
    std::uint32_t constexpr kSpawnWeb = 3014990;

    // ----------------------------------------------------------------------------------------------------------------
    // Texts (creature_text 14327, all new; the spec's lines 0-5)
    // ----------------------------------------------------------------------------------------------------------------
    enum LethtendrisTexts : std::uint8_t
    {
        YELL_AGGRO          = 0,    // "Mine. It is all mine. Pimgib, more!"
        EMOTE_GORGED        = 1,    // "%s swells with stolen magic." (each Gorged stack)
        YELL_WITHDRAWAL     = 2,    // "No! No, no, I need it!" (Pimgib dies, LT7)
        YELL_COME_BACK      = 3,    // "Come back, Pimgib. Feed me." (LT9)
        YELL_STARVED        = 4,    // "Empty... then I will drink you instead." (LT10, heroic)
        YELL_DEATH          = 5,    // "So... hungry..."
    };
    std::uint8_t constexpr kTextGroups = 6;

    // The drill tags of G1-E's `dire-maul-east-shapes` row 3 (mod-boss-mechanics src/MechanicDrill.h kDmeTag*, G1-E's
    // numbers): the live shapes carry them so a sweep reads her shapes as the drill's.
    std::uint32_t constexpr kTagVoidArc = 493;      // kDmeTagVoidArc: the 10 yd ranged Spread while she is fed
    std::uint32_t constexpr kTagBlastWave = 494;    // kDmeTagBlastWave: Blast Wave, 10 yd on Pimgib at the Web
    std::uint32_t constexpr kTagNearWeb = 495;      // kDmeTagNearWeb: she stands within 15 yd of the Web (a log here)
    std::uint32_t constexpr kTagWebPark = 496;      // kDmeTagWebPark: the Park donut round the Web (15-50 yd live)
    std::uint32_t constexpr kTagHit = 497;          // free for D3 (live only): her script-picked hits (registry hits)

    // ----------------------------------------------------------------------------------------------------------------
    // Spots (NAVMESH east_leth; section 3.8). The room: the top floor, x -63.8 to 18.2, y -472.8 to -427.2, z 16.4 to
    // 18.2; the long west side (y -427.2) is an open 22 yd ledge, the east side (y -472.8) a wall; the south end
    // (x -54) drops to the stair down at (-75, -451), where the group comes up.
    // ----------------------------------------------------------------------------------------------------------------
    inline Point3 constexpr kSpawn{ -5.45062f, -441.126f, 16.4179f, 0.531164f };     // [DB] 248299
    inline Point3 constexpr kWebSpot{ -50.0f, -450.0f, 16.41f, 1.5708f };           // the GO 3014990 (faces north)
    // Pimgib at the Web (NAVMESH: clearance 8.9, 312 of 314 sq yd of the 10 yd circle on floor), facing her spawn.
    inline Point3 constexpr kPimgibSpot{ -47.0f, -450.0f, 16.41f, 0.211f };
    float constexpr kFloorZ = 16.41f;

    // Her floor (the leash): the room's width profile with its two end strips, z 12 to 22.
    inline DungeonKit::Arena LethtendrisArena()
    {
        return DungeonKit::Arena(DungeonKit::ArenaRegion::Polygon({
            { -64.f, -454.2f }, { -55.f, -454.2f }, { -55.f, -466.2f }, { -50.f, -466.2f }, { -50.f, -472.8f },
            { 15.f, -472.8f }, { 15.f, -466.2f }, { 18.2f, -466.2f }, { 18.2f, -434.8f }, { 15.f, -434.8f },
            { 15.f, -427.2f }, { -50.f, -427.2f }, { -50.f, -434.8f }, { -55.f, -434.8f }, { -55.f, -446.2f },
            { -64.f, -446.2f } }, 12.f, 22.f));
    }

    // The bots' bounds: the full-width floor kept 3 yd off the open west ledge (y -427.5) and off the east strip
    // (x > 14); the south strip is left out (its drop).
    float constexpr kBotMinX = -51.f;
    float constexpr kBotMaxX = 14.f;
    float constexpr kBotMinY = -471.f;
    float constexpr kBotMaxY = -430.5f;

    inline DungeonKit::Arena LethtendrisBotArena()
    {
        return DungeonKit::Arena(DungeonKit::ArenaRegion::Polygon({ { kBotMinX, kBotMinY }, { kBotMaxX, kBotMinY },
            { kBotMaxX, kBotMaxY }, { kBotMinX, kBotMaxY } }, 12.f, 22.f));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (rule 24: every percent a constexpr, every timer named, warnings checked against the 1.5 s floor)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // Health (section 3.6, ruling 27; HealthModifier in lethtendris.py, heroic WP-H's)
        inline constexpr NH<std::uint32_t> kHealth{ 415000, 700000 };
        // Pimgib: R1 B (was 20,000 / 40,000): bots (half the spec's DPS on him, 1,305 / 2,080) kill him in about
        // 3.8 s, inside the 5 s to her next Gorged stack, so they cut at the hold's 4 stacks as the spec does.
        inline constexpr NH<std::uint32_t> kPimgibHealth{ 5000, 8000 };

        // LT1 The Flow and Gorged
        std::uint32_t constexpr kGorgedFirstMs = 5000;         // after the pull or the summon
        std::uint32_t constexpr kGorgedEveryMs = 5000;
        float constexpr kGorgedPctPerStack = 15.f;             // LT2-LT4 (and her melee through the aura)
        float constexpr kGorgedScalePerStack = 0.04f;          // "and she grows"
        std::uint32_t constexpr kGorgedScaleCapStacks = 15;    // the size stops at +60% (technical: the room)
        std::uint32_t constexpr kGorgedTechnicalCeiling = 255; // rule 48: the client's counter (no design cap)

        // LT2-LT4 the loop (no pause; a kick starts the next cast at once)
        std::uint32_t constexpr kVoidBoltCastMs = 3000;
        std::uint32_t constexpr kVoidArcCastMs = 2500;
        std::uint32_t constexpr kVolleyCastMs = 3000;
        std::uint32_t constexpr kLoopMs = kVoidBoltCastMs + kVoidArcCastMs + kVolleyCastMs;
        inline constexpr NH<float> kVoidBoltPct{ 40.f, 50.f };
        inline constexpr NH<float> kVoidArcPct{ 25.f, 30.f };
        inline constexpr NH<float> kVolleyPct{ 15.f, 20.f };
        std::uint32_t constexpr kArcJumps = 2;
        float constexpr kArcJumpYd = 10.f;
        float constexpr kArcJumpZYd = 5.f;
        std::uint32_t constexpr kBarLostSlackMs = 500;         // rule 15: a bar gone with no callback

        // LT5 the kill-order hold (boss data): Pimgib only once she has this many Gorged
        std::uint32_t constexpr kHoldStacks = 4;

        // LT6 Blast Wave (Pimgib)
        std::uint32_t constexpr kBlastWaveCastMs = 2000;
        float constexpr kBlastWaveTriggerYd = 8.f;
        float constexpr kBlastWaveRadiusYd = 10.f;
        std::uint32_t constexpr kBlastWaveCooldownMs = 10000;
        inline constexpr NH<float> kBlastWavePct{ 50.f, 70.f };
        std::uint32_t constexpr kBlastWaveSlowPct = 50;
        std::uint32_t constexpr kBlastWaveSlowMs = 6000;

        // LT7-LT8 Withdrawal and the leak
        std::uint32_t constexpr kWithdrawalMs = 20000;
        float constexpr kWithdrawalPctPerStack = 50.f;
        std::uint32_t constexpr kMissileEveryMs = 1000;
        inline constexpr NH<float> kMissilePct{ 8.f, 12.f };

        // LT9 Come Back, Pimgib
        std::uint32_t constexpr kComeBackCastMs = 3000;

        // LT10 Starved (heroic): the hard enrage (ruling 22). R1 B (was 120 s): bots cutting at 4 stacks kill her in
        // about 183 s, so the enrage falls at 210 s (about 15% to spare); the spec's group needs about 98 s.
        std::uint32_t constexpr kEnrageMs = 210000;
        float constexpr kStarvedPct = 50.f;                    // every fight player, every second: the group dies
        std::uint32_t constexpr kStarvedEveryMs = 1000;

        // The bots' tank spot and the ranged Spread (boss data)
        float constexpr kParkInnerYd = 15.f;
        float constexpr kParkOuterYd = 50.f;               // her spawn is 45.4 yd off the Web (G1-E drew 40)
        std::uint32_t constexpr kParkMs = 120000;
        std::uint32_t constexpr kParkRenewMs = 60000;
        float constexpr kNearWebYd = 15.f;
        float constexpr kSpreadYd = 10.f;
        std::uint32_t constexpr kSpreadWarnMs = 2000;
        std::uint32_t constexpr kSpreadTickMs = 1000;
        std::uint32_t constexpr kSpreadMs = 600000;            // re-registered every fed phase, cancelled at the cut

        // Pimgib holds the Web
        float constexpr kPimgibLeashYd = 3.f;

        std::uint32_t constexpr kRetryMs = 1000;               // a refused bar tries again (rule 15)
        std::uint32_t constexpr kReassertMs = 1000;            // rule 25: Gorged's stacks, the beams, every second

        static_assert(kVoidBoltCastMs >= DireMaulRework::kWarningFloorMs, "LT2 warning under the 1.5 s floor");
        static_assert(kVoidArcCastMs >= DireMaulRework::kWarningFloorMs, "LT3 warning under the 1.5 s floor");
        static_assert(kVolleyCastMs >= DireMaulRework::kWarningFloorMs, "LT4 warning under the 1.5 s floor");
        static_assert(kBlastWaveCastMs >= DireMaulRework::kWarningFloorMs, "LT6 warning under the 1.5 s floor");
        static_assert(kComeBackCastMs >= DireMaulRework::kWarningFloorMs, "LT9 warning under the 1.5 s floor");
        static_assert(kLoopMs == 8500, "SP LT2-LT4: one loop is 8.5 s");
        static_assert(kParkInnerYd >= kNearWebYd, "the Park keeps her out of the near-Web circle");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Gorged (LT1): the damage factor of her three casts and her size
    // ----------------------------------------------------------------------------------------------------------------
    constexpr float GorgedFactor(std::uint32_t stacks)
    {
        return 1.f + Tune::kGorgedPctPerStack / 100.f * float(stacks);
    }

    constexpr float ScaledPct(float basePct, std::uint32_t stacks)
    {
        return basePct * GorgedFactor(stacks);
    }

    constexpr float SizeFactor(std::uint32_t stacks)
    {
        return 1.f + Tune::kGorgedScalePerStack * float(std::min(stacks, Tune::kGorgedScaleCapStacks));
    }

    // R13 A: a Pimgib death keeps its loot only when she is not fighting (dead, or never engaged); a death inside her
    // fight is emptied, and her death fills the corpse that stands then (one Collar roll per fight).
    constexpr bool PimgibDeathKeepsLoot(bool herAlive, bool herEngaged)
    {
        return !(herAlive && herEngaged);
    }

    // Withdrawal's damage taken bonus (LT7): 50% a stack spent.
    constexpr std::int32_t WithdrawalPct(std::uint32_t spent)
    {
        return std::int32_t(Tune::kWithdrawalPctPerStack * float(spent));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The loop (LT2-LT4): Void Bolt, Void Arc, Shadow Bolt Volley, again; restarts at Void Bolt after each summon
    // ----------------------------------------------------------------------------------------------------------------
    enum class LoopCast : std::uint8_t
    {
        VoidBolt,
        VoidArc,
        Volley,
    };
    std::uint8_t constexpr kLoopCasts = 3;

    constexpr LoopCast NextCast(LoopCast c)
    {
        return LoopCast((std::uint8_t(c) + 1) % kLoopCasts);
    }

    constexpr std::uint32_t SpellOf(LoopCast c)
    {
        return kLoopSpells[std::uint8_t(c)];
    }

    constexpr std::uint32_t CastMsOf(LoopCast c)
    {
        switch (c)
        {
            case LoopCast::VoidBolt:
                return Tune::kVoidBoltCastMs;
            case LoopCast::VoidArc:
                return Tune::kVoidArcCastMs;
            default:
                return Tune::kVolleyCastMs;
        }
    }

    constexpr float BasePctOf(LoopCast c, bool heroic)
    {
        switch (c)
        {
            case LoopCast::VoidBolt:
                return Tune::kVoidBoltPct(heroic);
            case LoopCast::VoidArc:
                return Tune::kVoidArcPct(heroic);
            default:
                return Tune::kVolleyPct(heroic);
        }
    }

    constexpr std::optional<LoopCast> LoopCastOf(std::uint32_t spellId)
    {
        for (std::uint8_t i = 0; i < kLoopCasts; ++i)
            if (kLoopSpells[i] == spellId)
                return LoopCast(i);
        return std::nullopt;
    }

    inline char const* LoopCastName(LoopCast c)
    {
        switch (c)
        {
            case LoopCast::VoidBolt:
                return "void-bolt";
            case LoopCast::VoidArc:
                return "void-arc";
            default:
                return "volley";
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Void Arc's jumps (LT3): from the first struck player, up to two more, each the nearest player not yet struck
    // within 10 yd of the last one struck (and within 5 yd of height). `points` holds every fight player; `first` is
    // the bar's target. Returns the struck indexes in order (the first included).
    // ----------------------------------------------------------------------------------------------------------------
    struct ArcPoint
    {
        Vec2 p;
        float z = 0.f;
    };

    inline std::vector<std::size_t> ArcChain(std::vector<ArcPoint> const& points, std::size_t first,
        std::uint32_t jumps = Tune::kArcJumps, float yd = Tune::kArcJumpYd, float zYd = Tune::kArcJumpZYd)
    {
        std::vector<std::size_t> order;
        if (first >= points.size())
            return order;
        std::vector<bool> struck(points.size(), false);
        order.push_back(first);
        struck[first] = true;
        std::size_t last = first;
        for (std::uint32_t j = 0; j < jumps; ++j)
        {
            std::optional<std::size_t> best;
            float bestDist = std::numeric_limits<float>::max();
            for (std::size_t i = 0; i < points.size(); ++i)
            {
                if (struck[i] || std::fabs(points[i].z - points[last].z) > zYd)
                    continue;
                float const d = DungeonKit::Distance(points[i].p, points[last].p);
                if (d <= yd && d < bestDist)
                {
                    bestDist = d;
                    best = i;
                }
            }
            if (!best)
                break;
            struck[*best] = true;
            order.push_back(*best);
            last = *best;
        }
        return order;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The Flow's cycle (LT1, LT7, LT9)
    //
    //   Idle -> Fed (Pimgib alive at the pull: a stack every 5 s from 5 s on) -> Withdrawal (his death: the stacks are
    //   spent, 20 s) -> Summon (the 3 s Come Back bar; a refused bar retries) -> Fed (stacks from zero) ... A pull with
    //   Pimgib missing or dead goes straight to Summon. Stop from any phase -> Idle.
    // ----------------------------------------------------------------------------------------------------------------
    enum class FlowPhase : std::uint8_t
    {
        Idle,
        Fed,
        Withdrawal,
        Summon,
    };

    inline char const* FlowPhaseName(FlowPhase p)
    {
        switch (p)
        {
            case FlowPhase::Idle:
                return "idle";
            case FlowPhase::Fed:
                return "fed";
            case FlowPhase::Withdrawal:
                return "withdrawal";
            case FlowPhase::Summon:
                return "summon";
            default:
                return "?";
        }
    }

    struct FlowTick
    {
        std::uint32_t stacksAdded = 0;
        bool ceilingHit = false;        // rule 48: the technical ceiling (log it)
        bool withdrawalOver = false;    // Withdrawal -> Summon: start the Come Back bar
    };

    class FlowCycle
    {
    public:
        FlowPhase Phase() const { return _phase; }
        bool Fed() const { return _phase == FlowPhase::Fed; }
        std::uint32_t Stacks() const { return _stacks; }
        std::uint32_t Spent() const { return _spent; }
        std::uint32_t Cuts() const { return _cuts; }
        std::uint32_t Summons() const { return _summons; }
        std::uint64_t PhaseStartMs() const { return _phaseStartMs; }
        std::uint64_t NextStackMs() const { return _nextStackMs; }
        std::uint64_t WithdrawalEndMs() const { return _phaseStartMs + Tune::kWithdrawalMs; }

        void Start(std::uint64_t now, bool pimgibAlive)
        {
            *this = FlowCycle();
            if (pimgibAlive)
                EnterFed(now);
            else
                Enter(FlowPhase::Summon, now);
        }

        FlowTick Update(std::uint64_t now)
        {
            FlowTick tick;
            if (_phase == FlowPhase::Fed)
            {
                while (now >= _nextStackMs)
                {
                    _nextStackMs += Tune::kGorgedEveryMs;
                    if (_stacks >= Tune::kGorgedTechnicalCeiling)
                    {
                        tick.ceilingHit = true;
                        continue;
                    }
                    ++_stacks;
                    ++tick.stacksAdded;
                    if (_stacks >= Tune::kGorgedTechnicalCeiling)
                        tick.ceilingHit = true;
                }
            }
            else if (_phase == FlowPhase::Withdrawal && now >= WithdrawalEndMs())
            {
                Enter(FlowPhase::Summon, now);
                tick.withdrawalOver = true;
            }
            return tick;
        }

        // Pimgib died while he fed her: the stacks are spent (returned) and Withdrawal starts. Any other phase: 0, no
        // change (nullopt).
        std::optional<std::uint32_t> PimgibDied(std::uint64_t now)
        {
            if (_phase != FlowPhase::Fed)
                return std::nullopt;
            _spent = _stacks;
            _stacks = 0;
            ++_cuts;
            Enter(FlowPhase::Withdrawal, now);
            return _spent;
        }

        // The Come Back bar finished and Pimgib stands again: fed from zero.
        bool SummonDone(std::uint64_t now)
        {
            if (_phase != FlowPhase::Summon)
                return false;
            ++_summons;
            EnterFed(now);
            return true;
        }

        void Stop(std::uint64_t now) { Enter(FlowPhase::Idle, now); }

    private:
        void Enter(FlowPhase p, std::uint64_t now)
        {
            _phase = p;
            _phaseStartMs = now;
        }

        void EnterFed(std::uint64_t now)
        {
            Enter(FlowPhase::Fed, now);
            _stacks = 0;
            _nextStackMs = now + Tune::kGorgedFirstMs;
        }

        FlowPhase _phase = FlowPhase::Idle;
        std::uint64_t _phaseStartMs = 0;
        std::uint64_t _nextStackMs = 0;
        std::uint32_t _stacks = 0;
        std::uint32_t _spent = 0;
        std::uint32_t _cuts = 0;
        std::uint32_t _summons = 0;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Blast Wave (LT6): does Pimgib answer now
    // ----------------------------------------------------------------------------------------------------------------
    constexpr bool BlastWaveDue(bool pimgibAlive, bool casting, std::uint64_t now, std::uint64_t readyAt,
        float nearestYd)
    {
        return pimgibAlive && !casting && now >= readyAt && nearestYd <= Tune::kBlastWaveTriggerYd;
    }

    // LT10: the heroic enrage's clock.
    constexpr bool StarvedDue(bool heroic, bool starved, std::uint64_t clockMs)
    {
        return heroic && !starved && clockMs >= Tune::kEnrageMs;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The spec's sums (rule 18; SP "What a stack buys"): her damage taken over a cycle against a bare fight, cutting
    // at `stacks` with Pimgib's kill taking `killS` seconds of the feed (7 s normal, 9 s heroic), 20 s of Withdrawal at
    // 1 + 0.5 a stack, the 3 s summon. The cycle is 5 x stacks + 23 s.
    // ----------------------------------------------------------------------------------------------------------------
    constexpr float CycleSeconds(std::uint32_t stacks)
    {
        return float(Tune::kGorgedEveryMs) / 1000.f * float(stacks) + float(Tune::kWithdrawalMs) / 1000.f
            + float(Tune::kComeBackCastMs) / 1000.f;
    }

    constexpr float CycleRate(std::uint32_t stacks, float killS)
    {
        float const feed = float(Tune::kGorgedEveryMs) / 1000.f * float(stacks) - killS;
        float const withdrawal = float(Tune::kWithdrawalMs) / 1000.f
            * (1.f + Tune::kWithdrawalPctPerStack / 100.f * float(stacks));
        float const summon = float(Tune::kComeBackCastMs) / 1000.f;
        return (feed + withdrawal + summon) / CycleSeconds(stacks);
    }

    // Her damage while fed against her bare loop (the spec's "+30%" column).
    constexpr float FedDamagePct(std::uint32_t stacks)
    {
        return Tune::kGorgedPctPerStack * float(stacks);
    }

    // The stacks she holds when the group's (or the bots') kill of Pimgib, started at `holdStacks`, takes `killS`.
    constexpr std::uint32_t StacksAtCut(std::uint32_t holdStacks, float killS)
    {
        return holdStacks + std::uint32_t(killS * 1000.f) / Tune::kGorgedEveryMs;
    }
}

#endif
