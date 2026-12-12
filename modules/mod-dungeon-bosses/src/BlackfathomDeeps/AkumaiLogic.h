/*
 * mod-dungeon-bosses, Blackfathom Deeps D8: Aku'mai (4829), pure half (no engine headers;
 * tests/blackfathom_deeps_akumai_test.cpp). Build spec docs/dungeons/blackfathom-deeps-rework.md (Aku'mai's section,
 * S:1206-1425), handoff section 3.5 D8 digest, 3.6, 3.8, 3.9 row 10 and section 10.
 *
 *   Spells    the WP's ids, inside kSpellsAkumai (221420-221479), declared in apps/dbc-tools
 *             source/npcs/blackfathom_deeps/akumai.py (lib/test_blackfathom_deeps_akumai.py pins both sides)
 *   Tags      the WP's drill and registry tags, inside 1030-1039: the numbers G1 registers for row 10 (1030 Blast,
 *             1031 pool, 1032 Spit, 1033 tank park, 1034 dark pool) and two of D8's own (1035 burst, 1036 puddle)
 *   Tune      every percent and cadence (rule 24)
 *   Kit       the stack kinds (Corrosion; the hard mode's Shadow Seep), each kind's rules (StackDef) and what her four
 *             casts apply (KitSpells): D8H swaps both through AkumaiFight (AkumaiFight.h) at 50%
 *
 * Frame as BlackfathomDeepsRework.h: +x north, +y west; the room is ArenaFor(kSlot).
 */

#ifndef MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_AKUMAI_LOGIC_H
#define MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_AKUMAI_LOGIC_H

#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsSharedLogic.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace Akumai
{
    // Every spell of this WP sits in this slice (BlackfathomDeepsRework.h; ids.yaml reservation `blackfathom_deeps`).
    inline constexpr BlackfathomDeepsRework::IdSlice kSpellSlice = BlackfathomDeepsRework::kSpellsAkumai;
    inline constexpr BlackfathomDeepsRework::IdSlice kTagBlock{ 1030, 1039 };
    inline constexpr std::uint32_t kSlot = BlackfathomDeepsRework::SLOT_AKUMAI;
    inline constexpr std::uint32_t kEntry = BlackfathomDeepsRework::NPC_AKUMAI;
    inline constexpr char kKey[] = "akumai";     // the log key and `.dbtest bfd akumai`

    // SPELL_<NAME> = kSpellSlice.first + n (akumai.py names the same ids at the same offsets).
    enum AkumaiSpells : std::uint32_t
    {
        SPELL_BLAST             = kSpellSlice.first + 0,    // Corrosive Blast: the 3 s mark bar (must land)
        SPELL_BLAST_HIT         = kSpellSlice.first + 1,    // a pass of the cone: resolve copy (Nature)
        SPELL_BLAST_LOOK        = kSpellSlice.first + 2,    // the breath on her (SV 94052)
        SPELL_CORROSION         = kSpellSlice.first + 3,    // the stack aura (SV 835; the bots' ClaimAt reads it)
        SPELL_CORROSION_TICK    = kSpellSlice.first + 4,    // the tick a stack (script hit, Nature)
        SPELL_BITE              = kSpellSlice.first + 5,    // Corrosive Bite: the look on her victim (SV 835)
        SPELL_CLOUD             = kSpellSlice.first + 6,    // Corrosive Cloud: the 1 s bar (the stock 3815's copy)
        SPELL_CLOUD_LOOK        = kSpellSlice.first + 7,    // the cloud on her (SV 90561)
        SPELL_SPIT_LOB          = kSpellSlice.first + 8,    // Corrosive Spit: the glob in flight (SV 90750)
        SPELL_SPIT_HIT          = kSpellSlice.first + 9,    // the 4 yd circle: resolve copy (Nature)
        SPELL_PUDDLE_HIT        = kSpellSlice.first + 10,   // heroic: a puddle's tick: resolve copy (Nature)
        SPELL_PUDDLE_LOOK       = kSpellSlice.first + 11,   // heroic: the puddle on its stalker (SV 90343)
        SPELL_BURST_HIT         = kSpellSlice.first + 12,   // heroic: a globule's burst: resolve copy (Nature)
        SPELL_BLAST_MARK        = kSpellSlice.first + 13,   // the mark on a Blast target (a 3 s clock)
        SPELL_BURST_LOOK        = kSpellSlice.first + 14,   // heroic: the burst on the globule (SV 90561)
    };
    inline constexpr std::uint32_t kSpellsUsed = 15;
    static_assert(SPELL_BURST_LOOK <= kSpellSlice.last, "Aku'mai's spells overflow their slice");
    static_assert(SPELL_BLAST + kSpellsUsed - 1 == SPELL_BURST_LOOK, "kSpellsUsed counts every spell");

    // TAG_<NAME> = kTagBlock.first + n.
    enum AkumaiTags : std::uint32_t
    {
        TAG_BLAST       = kTagBlock.first + 0,  // G1 row 10: the cone (gated)
        TAG_POOL        = kTagBlock.first + 1,  // G1 row 10: a pool's Soak (group: not washed)
        TAG_SPIT        = kTagBlock.first + 2,  // G1 row 10: the Spit circles (gated)
        TAG_PARK        = kTagBlock.first + 3,  // G1 row 10: the tank park (reported)
        TAG_DARK_POOL   = kTagBlock.first + 4,  // G1 row 10: a pool goes dark (reported; the log line)
        TAG_BURST       = kTagBlock.first + 5,  // heroic: a globule's burst
        TAG_PUDDLE      = kTagBlock.first + 6,  // heroic: a Spit puddle
    };
    static_assert(TAG_PUDDLE <= kTagBlock.last, "Aku'mai's tags overflow their block");

    // Her cast bars (DungeonKit::BarSpec::tag).
    enum AkumaiBars : std::uint32_t
    {
        BAR_BLAST = 1,
        BAR_CLOUD = 2,
    };

    // creature_text 4829 (the D8 rev; boss emotes, type 41, rule 99).
    enum AkumaiTexts : std::uint8_t
    {
        TEXT_BLAST_MARK         = 0,    // each mark: "%s rears back and takes aim at $n!"
        TEXT_POOL_DARK          = 1,    // heroic: a pool is spent
        TEXT_VOID_PULL          = 2,    // D8H: the hard mode pull
        TEXT_DARK_PROTECTION    = 3,    // D8H: Dark Protection at 50%
    };

    // The WP's creatures (kCreaturesAkumai 301950-301956; 301952, 301953, 301955 and 301956 are D8H's).
    enum AkumaiCreatures : std::uint32_t
    {
        NPC_CLEANSING_POOL      = BlackfathomDeepsRework::kCreaturesAkumai.first + 0,  // 301950 the pool (helper)
        NPC_CORROSIVE_GLOBULE   = BlackfathomDeepsRework::kCreaturesAkumai.first + 1,  // 301951 an add a stack
        NPC_VOID_GLOBULE        = BlackfathomDeepsRework::kCreaturesAkumai.first + 2,  // 301952 D8H's
        NPC_VOIDSPAWN           = BlackfathomDeepsRework::kCreaturesAkumai.first + 3,  // 301953 D8H's
        NPC_SPIT_PUDDLE         = BlackfathomDeepsRework::kCreaturesAkumai.first + 4,  // 301954 the puddle (helper)
    };
    static_assert(NPC_SPIT_PUDDLE <= BlackfathomDeepsRework::kCreaturesAkumai.last, "Aku'mai's creature block");

    // `.dbtest bfd akumai` actions and reads (DoAction / GetData).
    enum AkumaiTestIds : std::uint32_t
    {
        ACTION_TEST_BLAST = 1,
        ACTION_TEST_SPIT,
        ACTION_TEST_CLOUD,
        ACTION_TEST_BITE,

        DATA_TEST_ENGAGED = 1,
        DATA_TEST_BLASTS,
        DATA_TEST_SPITS,
        DATA_TEST_CLOUDS,
        DATA_TEST_BITES,
        DATA_TEST_WASHES,
        DATA_TEST_GLOBULES_RAISED,
        DATA_TEST_GLOBULES_LIVE,
        DATA_TEST_BURSTS,
        DATA_TEST_DARK_POOLS,
        DATA_TEST_PUDDLES,
    };

    // ----------------------------------------------------------------------------------------------------------------
    // The stacks: kinds, their rules, and what her casts apply
    // ----------------------------------------------------------------------------------------------------------------
    enum class StackKind : std::uint8_t
    {
        Corrosion = 0,  // D8: the Blast, the Bite, the Cloud, the Spit, the bursts
        Seep = 1,       // D8H: the Void kit's Shadow Seep (its aura and globule; unset until D8H sets it)
    };
    inline constexpr std::size_t kStackKinds = 2;

    constexpr std::size_t KindIndex(StackKind kind)
    {
        return static_cast<std::size_t>(kind);
    }

    // One stack kind's rules. A def with auraSpell 0 is unset: nothing adds that kind and a wash ignores it.
    struct StackDef
    {
        std::uint32_t auraSpell = 0;        // the visible stack meter (CumulativeAura 255; D8's ledger is the truth)
        std::uint32_t tickSpell = 0;        // the script hit a tick (0: no tick, the aura does its own work: Seep)
        float tickPct = 0.f;                // % of the reference row a stack a tick (the tank row on the tank)
        std::uint32_t globuleEntry = 0;     // raised a stack washed (0: none)
        std::uint32_t burstSpell = 0;       // heroic: the globule's burst hit (a resolve copy)
        std::uint8_t burstSchool = 3;       // SPELL_SCHOOL_NATURE
        // The bots' wash rule (BossMechanics::BotCondition terms; 0: never for that role).
        std::uint32_t washAt = 0;
        std::uint32_t tankWashAt = 0;

        constexpr bool Set() const { return auraSpell != 0; }
    };

    // What her four casts apply; the hard mode's Void kit replaces it at 50% (AkumaiFight::SetKit).
    struct KitSpells
    {
        StackKind stack = StackKind::Corrosion;     // the stack the Blast, the Bite, the Cloud and the Spit add
        std::uint8_t school = 3;                    // their damage school (SPELL_SCHOOL_NATURE; the Void: 5 Shadow)
        std::uint32_t blastBar = SPELL_BLAST;
        std::uint32_t blastHit = SPELL_BLAST_HIT;
        std::uint32_t blastLook = SPELL_BLAST_LOOK;
        std::uint32_t biteLook = SPELL_BITE;
        std::uint32_t cloudBar = SPELL_CLOUD;
        std::uint32_t cloudLook = SPELL_CLOUD_LOOK;
        std::uint32_t spitLob = SPELL_SPIT_LOB;
        std::uint32_t spitHit = SPELL_SPIT_HIT;
        std::uint32_t puddleHit = SPELL_PUDDLE_HIT;
        std::uint32_t puddleLook = SPELL_PUDDLE_LOOK;
        std::uint32_t puddleTag = TAG_PUDDLE;
        bool puddlesStay = false;                   // heroic puddles: false fades them after Numbers().puddleLifeMs
        char const* name = "corrosive";             // the log's kit=<name>
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        template <typename T>
        using NH = DungeonKit::NH<T>;

        inline constexpr std::uint32_t kWarnFloorMs = BlackfathomDeepsRework::kWarnFloorMs;    // rule 7

        // Rule 108: no marker on the wading floor or a pool before V's smoke answer (GPS-TASKS (c)). Every floor
        // shape here (the cone, the Spit circles, the puddles, the pools' Soaks, the parks) is NoTelegraph while this
        // is false; the pools show by their disc stalker, the puddles by theirs, the cone by her breath and the mark.
        // The orchestrator flips it once the smoke says a registry decal shows on this water.
        inline constexpr bool kDrawFloorMarkers = false;

        // Corrosive Blast (Build spec): a mark, then a cone where the target stood.
        inline constexpr std::uint32_t kBlastFirstMs = 8000;
        inline constexpr std::uint32_t kBlastEveryMs = 20000;
        inline constexpr std::uint32_t kBlastMarkMs = 3000;         // the bar and the mark: the warning
        inline constexpr std::uint32_t kBlastBreathMs = 3000;       // the cone stays (three passes, one a second)
        inline constexpr std::uint32_t kBlastTickMs = 1000;
        inline constexpr std::uint32_t kBlastPasses = kBlastBreathMs / kBlastTickMs;
        inline constexpr float kBlastConeDeg = 60.f;
        inline constexpr float kBlastConeYd = 30.f;
        inline constexpr NH<std::uint32_t> kBlastMarks{ 1, 2 };
        inline constexpr NH<float> kBlastPct{ 30.f, 60.f };         // the whole breath; a pass is a third
        inline constexpr NH<bool> kBlastWeakened{ true, false };    // Weakened on normal only (Build spec)

        // Corrosive Spit (ruling 55): halfway between Blasts, a glob at every player's feet, the tank included.
        inline constexpr std::uint32_t kSpitFirstMs = 18000;
        inline constexpr std::uint32_t kSpitEveryMs = 20000;
        inline constexpr std::uint32_t kSpitWarnMs = 2000;
        inline constexpr float kSpitRadiusYd = 4.f;
        inline constexpr NH<float> kSpitPct{ 20.f, 40.f };
        inline constexpr NH<bool> kSpitWeakened{ true, false };
        inline constexpr float kGlobSpeed = 20.f;                   // akumai.py's lob Speed (yd/s)

        // Heroic puddles: 20 s at 2% a second, no stack, never on a pool (F67).
        inline constexpr std::uint32_t kPuddleLifeMs = 20000;
        inline constexpr std::uint32_t kPuddleArmMs = 500;
        inline constexpr std::uint32_t kPuddleTickMs = 1000;
        inline constexpr float kPuddleRadiusYd = 4.f;
        inline constexpr float kPuddlePct = 2.f;
        inline constexpr std::uint32_t kMaxPuddles = 30;            // rule 48 technical ceiling (a log line)
        inline constexpr float kPuddlePoolMarginYd = 1.f;           // kept this far off a pool's rim

        // Corrosive Bite: her victim in melee, a stack and the look (no damage of its own).
        inline constexpr NH<std::uint32_t> kBiteEveryMs{ 10000, 8000 };
        inline constexpr std::uint32_t kBiteRetryMs = 1000;         // no victim in reach: try again

        // Corrosive Cloud (the stock 3815, changed): a 1 s bar, a stack on everyone.
        inline constexpr std::uint32_t kCloudFirstMs = 25000;
        inline constexpr std::uint32_t kCloudEveryMs = 30000;
        inline constexpr std::uint32_t kCloudCastMs = 1000;
        inline constexpr std::uint32_t kBarRetryMs = 1000;

        // Corrosion: 1% (heroic 1.5%) of the reference row a second a stack, until washed.
        inline constexpr std::uint32_t kStackTickMs = 1000;
        inline constexpr NH<float> kCorrosionPct{ 1.f, 1.5f };
        inline constexpr std::uint32_t kStackCeiling = 99;          // rule 48 technical ceiling (the spec: no cap)

        // Cleansing Pools (the user's GPS spots; section 3.8 superseded).
        inline constexpr float kPoolRadiusYd = 3.f;                 // spec 5 overlaps: pools 1 and 2 are 6.5 yd apart
        inline constexpr float kPoolZBandYd = 4.f;
        inline constexpr std::uint32_t kPoolDwellMs = 2000;
        inline constexpr std::uint32_t kPoolGraceMs = 250;          // a step out longer than this restarts the wash
        inline constexpr std::uint32_t kPoolPollMs = 250;
        inline constexpr std::uint32_t kPoolWashes = 8;             // heroic: a pool is spent after 8 stacks
        inline constexpr std::uint8_t kPoolSoakCount = 5;           // BM-B1: several washers at once
        inline constexpr float kPoolGlowFloor = 0.25f;              // the glow at 1 wash left (of the full disc)

        // The bots' wash rule (F70): normal 3, heroic 4, the tank 5 (normal: the tank with the group).
        inline constexpr NH<std::uint32_t> kWashAt{ 3, 4 };
        inline constexpr NH<std::uint32_t> kTankWashAt{ 3, 5 };

        // Corrosive Globules: one a stack washed, at the pool's rim, going for the washer.
        inline constexpr NH<std::uint32_t> kGlobuleHealth{ 300, 1500 };
        inline constexpr std::uint32_t kGlobuleSwellMs = 7000;      // heroic: it swells from here
        inline constexpr std::uint32_t kGlobuleBurstMs = 10000;     // heroic: alive this long, it bursts
        inline constexpr float kBurstPct = 20.f;
        inline constexpr std::uint32_t kMaxGlobules = 40;           // rule 48 technical ceiling (a log line)
        inline constexpr float kGlobuleThreat = 100000.f;           // the washer's threat on its globule
        inline constexpr float kGlobuleRimYd = 1.5f;                // risen this far beyond the pool's rim
        inline constexpr float kGlobuleSwellStep = 0.25f;           // + this much size a swell step

        // The tank park (F71): home at the tank spot; at the tank's wash rule, the best pool.
        inline constexpr float kHomeParkYd = 6.f;
        inline constexpr std::uint32_t kParkCheckMs = 500;

        // The bots' kill order (P5): the oldest globule first, above her (0).
        inline constexpr std::int8_t kLadderTop = 5;
        inline constexpr std::int8_t kLadderFloor = 1;
        inline constexpr std::int8_t kVoidLadderTop = 10;           // the Void Globules over the Corrosive ones
        inline constexpr std::int8_t kVoidLadderFloor = 6;

        // Rule 20 (section 3.6, LS N31): heroic at the pinned basis, about 1,776 effective a group.
        inline constexpr std::uint32_t kEffectiveGroupDps = 1776;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Numbers: one pull's values (D8H may raise any; the hard mode stays at least heroic on every value)
    // ----------------------------------------------------------------------------------------------------------------
    struct AkumaiNumbers
    {
        std::uint32_t blastEveryMs = Tune::kBlastEveryMs;
        std::uint32_t blastMarks = 1;
        float blastPct = 30.f;              // the whole breath (a pass: BlastPassPct)
        bool blastWeakened = true;
        std::uint32_t spitEveryMs = Tune::kSpitEveryMs;
        float spitPct = 20.f;
        bool spitWeakened = true;
        bool puddles = false;
        std::uint32_t puddleLifeMs = Tune::kPuddleLifeMs;
        float puddlePct = Tune::kPuddlePct;
        std::uint32_t biteEveryMs = 10000;
        std::uint32_t cloudEveryMs = Tune::kCloudEveryMs;
        std::uint32_t poolWashes = 0;       // 0: the pools never run dry (normal)
        bool globulesBurst = false;
        std::uint32_t globuleHealth = 300;
        std::uint32_t globuleBurstMs = Tune::kGlobuleBurstMs;
        float burstPct = Tune::kBurstPct;
    };

    constexpr AkumaiNumbers NumbersFor(bool heroic)
    {
        AkumaiNumbers n;
        n.blastMarks = Tune::kBlastMarks(heroic);
        n.blastPct = Tune::kBlastPct(heroic);
        n.blastWeakened = Tune::kBlastWeakened(heroic);
        n.spitPct = Tune::kSpitPct(heroic);
        n.spitWeakened = Tune::kSpitWeakened(heroic);
        n.puddles = heroic;
        n.biteEveryMs = Tune::kBiteEveryMs(heroic);
        n.poolWashes = heroic ? Tune::kPoolWashes : 0;
        n.globulesBurst = heroic;
        n.globuleHealth = Tune::kGlobuleHealth(heroic);
        return n;
    }

    // D8's Corrosion (the spells above). Seep's def is D8H's (AkumaiFight::SetStackDef).
    constexpr StackDef CorrosionDef(bool heroic)
    {
        StackDef d;
        d.auraSpell = SPELL_CORROSION;
        d.tickSpell = SPELL_CORROSION_TICK;
        d.tickPct = Tune::kCorrosionPct(heroic);
        d.globuleEntry = NPC_CORROSIVE_GLOBULE;
        d.burstSpell = SPELL_BURST_HIT;
        d.burstSchool = 3;
        d.washAt = Tune::kWashAt(heroic);
        d.tankWashAt = Tune::kTankWashAt(heroic);
        return d;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Pure rules
    // ----------------------------------------------------------------------------------------------------------------

    // Rule 11 (RB-17): a beat that fires late never starves the next: max(due + period, now + period / 2).
    constexpr std::uint32_t NextDue(std::uint32_t due, std::uint32_t period, std::uint32_t now)
    {
        std::uint32_t const next = due + period;
        std::uint32_t const floor = now + period / 2;
        return next > floor ? next : floor;
    }

    // One pass of the cone: the breath's percent split over its passes.
    constexpr float BlastPassPct(float blastPct)
    {
        return blastPct / float(Tune::kBlastPasses);
    }

    // A tick's percent for `stacks` stacks.
    constexpr float TickPct(float pctPerStack, std::uint32_t stacks)
    {
        return pctPerStack * float(stacks);
    }

    // The stack count after `delta` (never below 0, never above the technical ceiling); `capped`: the ceiling cut it.
    struct StackChange
    {
        std::uint32_t stacks = 0;
        bool capped = false;
    };

    constexpr StackChange StacksAfter(std::uint32_t current, std::int32_t delta,
        std::uint32_t ceiling = Tune::kStackCeiling)
    {
        std::int64_t const want = std::int64_t(current) + delta;
        if (want <= 0)
            return { 0, false };
        if (want > std::int64_t(ceiling))
            return { ceiling, true };
        return { std::uint32_t(want), false };
    }

    // R-1-C n2: the count a kind's aura shows for a ledger of `stacks`: held at the aura's own cap (its StackAmount; 0:
    // none). The ledger may pass it (Seep's death value 10 over its aura's 9): the shown aura is then synced once,
    // not again every tick.
    constexpr std::uint32_t ShownStacks(std::uint32_t stacks, std::uint32_t auraCap)
    {
        return auraCap && stacks > auraCap ? auraCap : stacks;
    }

    // R-1 Q7 A (R-1-C m2): a Spit's puddle takes the kit its glob was thrown with, not the kit when it lands, so a hard
    // mode lob thrown before 50% lands as the fading Nature puddle its cast showed (never a whole-fight Void one).
    struct PuddleSpec
    {
        std::uint8_t school = 3;
        std::uint32_t hit = 0;
        std::uint32_t look = 0;
        std::uint32_t tag = 0;
        bool stays = false;
        std::uint32_t lifeMs = 0;       // 0 with `stays`: the whole fight
    };

    constexpr PuddleSpec PuddleFor(KitSpells const& thrownWith, std::uint32_t puddleLifeMs)
    {
        PuddleSpec p;
        p.school = thrownWith.school;
        p.hit = thrownWith.puddleHit;
        p.look = thrownWith.puddleLook;
        p.tag = thrownWith.puddleTag;
        p.stays = thrownWith.puddlesStay;
        p.lifeMs = thrownWith.puddlesStay ? 0 : puddleLifeMs;
        return p;
    }

    // R-1-C m3: drops every handle `live(handle)` calls gone (resolved, expired or canceled); returns how many.
    template <typename Handle, typename Live>
    std::size_t PruneHandles(std::vector<Handle>& handles, Live live)
    {
        std::size_t const before = handles.size();
        handles.erase(std::remove_if(handles.begin(), handles.end(), [&live](Handle const& h) { return !live(h); }),
            handles.end());
        return before - handles.size();
    }

    // A wash: which stacks the pool takes. `left` is the pool's water (no limit when `limited` is false). Seep goes
    // first (the deadlier), then Corrosion; what the pool cannot take stays on the player.
    struct WashTake
    {
        std::uint32_t seep = 0;
        std::uint32_t corrosion = 0;

        constexpr std::uint32_t Total() const { return seep + corrosion; }
    };

    constexpr WashTake TakeWash(std::uint32_t corrosion, std::uint32_t seep, std::uint32_t left, bool limited)
    {
        WashTake t;
        std::uint32_t room = limited ? left : corrosion + seep;
        t.seep = seep < room ? seep : room;
        room -= t.seep;
        t.corrosion = corrosion < room ? corrosion : room;
        return t;
    }

    // The washes a pool has left after a wash of `taken` (0: spent).
    constexpr std::uint32_t WashesAfter(std::uint32_t left, std::uint32_t taken)
    {
        return taken >= left ? 0 : left - taken;
    }

    // The bots' claim rank of a pool (BM-B1 ClaimRank): heroic, its washes left (0 closes a dark pool); normal 1.
    constexpr std::int32_t PoolClaimRank(bool limited, std::uint32_t left)
    {
        return limited ? std::int32_t(left) : 1;
    }

    // The glow's size: full at `max` left, kPoolGlowFloor at 1 and 0, in `max` steps (8 on heroic).
    constexpr float PoolGlowFraction(std::uint32_t left, std::uint32_t max)
    {
        if (max <= 1 || left >= max)
            return 1.f;
        if (left == 0)
            return Tune::kPoolGlowFloor;
        return Tune::kPoolGlowFloor + (1.f - Tune::kPoolGlowFloor) * float(left - 1) / float(max - 1);
    }

    // The pool a body stands in: the nearest center within the radius (2D) and the z band. std::nullopt: none.
    inline std::optional<std::size_t> PoolAt(float x, float y, float z,
        std::array<BlackfathomDeepsRework::Point3, 4> const& pools, float radius = Tune::kPoolRadiusYd,
        float zBand = Tune::kPoolZBandYd)
    {
        std::optional<std::size_t> best;
        float bestD = 0.f;
        for (std::size_t i = 0; i < pools.size(); ++i)
        {
            float const dx = x - pools[i].x;
            float const dy = y - pools[i].y;
            float const d = std::sqrt(dx * dx + dy * dy);
            if (d > radius || std::fabs(z - pools[i].z) > zBand)
                continue;
            if (!best || d < bestD)
            {
                best = i;
                bestD = d;
            }
        }
        return best;
    }

    // F67: a heroic puddle at (x, y) lies clear of every pool (its rim plus the margin).
    inline bool PuddleClearOfPools(float x, float y, std::array<BlackfathomDeepsRework::Point3, 4> const& pools,
        float puddleR = Tune::kPuddleRadiusYd, float poolR = Tune::kPoolRadiusYd,
        float margin = Tune::kPuddlePoolMarginYd)
    {
        for (BlackfathomDeepsRework::Point3 const& p : pools)
        {
            float const dx = x - p.x;
            float const dy = y - p.y;
            if (std::sqrt(dx * dx + dy * dy) < puddleR + poolR + margin)
                return false;
        }
        return true;
    }

    // The tank park's pool (F71): never dark, the most washes left (heroic), then the nearest. std::nullopt: every
    // pool is dark.
    struct PoolChoice
    {
        std::uint32_t left = 0;
        bool dark = false;
        float distYd = 0.f;
    };

    inline std::optional<std::size_t> BestPool(std::array<PoolChoice, 4> const& pools, bool limited)
    {
        std::optional<std::size_t> best;
        for (std::size_t i = 0; i < pools.size(); ++i)
        {
            PoolChoice const& p = pools[i];
            if (p.dark)
                continue;
            if (!best)
            {
                best = i;
                continue;
            }
            PoolChoice const& b = pools[*best];
            if (limited && p.left != b.left)
            {
                if (p.left > b.left)
                    best = i;
                continue;
            }
            if (p.distYd < b.distYd)
                best = i;
        }
        return best;
    }

    // The glob's launch delay so it lands as the warning ends (Gnomeregan VF6 precedent; at once when it cannot).
    inline std::uint32_t LobLaunchDelayMs(float distanceYd, float speed = Tune::kGlobSpeed,
        std::uint32_t warnMs = Tune::kSpitWarnMs)
    {
        if (speed <= 0.f)
            return 0;
        double const flightMs = double(std::max(0.f, distanceYd)) / double(speed) * 1000.0;
        return flightMs >= double(warnMs) ? 0u : static_cast<std::uint32_t>(double(warnMs) - flightMs);
    }

    // A globule's heroic clock: 0 nothing yet, 1 and 2 the swell steps (from kGlobuleSwellMs), 3 the burst.
    constexpr std::uint32_t GlobuleStage(std::uint32_t ageMs, std::uint32_t burstMs = Tune::kGlobuleBurstMs,
        std::uint32_t swellMs = Tune::kGlobuleSwellMs)
    {
        if (ageMs >= burstMs)
            return 3;
        if (ageMs < swellMs)
            return 0;
        return ageMs - swellMs < (burstMs - swellMs) / 2 ? 1 : 2;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rule 20 (section 3.6 table, rule 111): the heroic timeline at the pinned basis
    // ----------------------------------------------------------------------------------------------------------------
    namespace Rule20
    {
        inline constexpr std::uint32_t kHeroicHealth = BlackfathomDeepsRework::Health::kAkumai.heroic;
        // Her kill alone: 180,000 / 1,776 = 101 s.
        inline constexpr std::uint32_t kBossKillS = kHeroicHealth / Tune::kEffectiveGroupDps;
        // The unavoidable stacks in that time on 5 players: the Cloud (25, 55, 85 s) and the Bite (every 8 s).
        inline constexpr std::uint32_t kCloudCasts = (kBossKillS - Tune::kCloudFirstMs / 1000)
            / (Tune::kCloudEveryMs / 1000) + 1;
        inline constexpr std::uint32_t kCloudStacks = kCloudCasts * 5;
        inline constexpr std::uint32_t kBiteStacks = kBossKillS / (Tune::kBiteEveryMs.heroic / 1000);
        inline constexpr std::uint32_t kUnavoidableStacks = kCloudStacks + kBiteStacks;
        inline constexpr std::uint32_t kWater = Tune::kPoolWashes * 4;
        // Every washed stack is a 1,500 globule: the group's extra seconds when all of them are washed.
        inline constexpr std::uint32_t kGlobuleSeconds = kUnavoidableStacks * Tune::kGlobuleHealth.heroic
            / Tune::kEffectiveGroupDps;
        inline constexpr std::uint32_t kKillWithGlobulesS = kBossKillS + kGlobuleSeconds;
    }
}

#endif
