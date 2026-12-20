/*
 * mod-dungeon-bosses, Sunken Temple D8: the six statue Defenders (5712-5717), pure half (no engine headers;
 * tests/sunk_defenders_test.cpp). Build spec docs/dungeons/sunken-temple-rework.md S:1719-1743 (the Build spec table
 * S:1790-1813), handoff section 3.5 D8 digest, 3.6, 3.8, 3.9 (G1's D8 block), 3.11 P10 and section 10 (#22-#26).
 * The engine half is defenders_sunken_temple.cpp; the six signatures are KT-ST's DefenderPowers
 * (SunkenTempleKit.h): this header fills the kit's values with this WP's ids (KitFor) and adds each Defender's kept
 * stock kit.
 *
 *   Spells    the WP's ids, inside kSpellsDefenders (224310-224369), declared in apps/dbc-tools
 *             source/npcs/sunken_temple/defenders.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsDefenders (1570-1589): G1-TAGS-READY's numbers
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesDefenders 302210-302219 (Hukku's three Guardians, Mijan's Healing Ward, Zolo's Skeleton Totem
 *             and its skeletons)
 *
 * The Defenders (statue n's Defender is chain Defender n, S0 Q7; normal / heroic; the signature first):
 *   Gasher   Rending Strikes: a Strike on the tank every 6 s leaves a bleed stack (0.5% every 2 s a stack, 5 at most /
 *            1%, no cap) that stays until he dies
 *   Zul'Lor  Frailty: a 2 s bar every 12 s, then 15% / 25% more damage taken for 15 s on everyone within 30 yd
 *            (Magic: the dispel); Cleave: a cone on his tank every 10 s
 *   Zolo     Forked Lightning: every 10 s on a random player, forking to everyone within 8 yd of anyone hit (20% /
 *            30% each; a Spread); Skeleton Totem: a totem (5,000) that raises a skeleton every 5 s for 60 s
 *   Loro     Shield Wall: 75% less damage from his front half (fight him from behind); Shield Slam on a casting tank
 *   Hukku    Shadow Bolt Volley: a kickable 3 s bar every 12 s, then 20% / 40% on everyone; his three Guardians at
 *            3 s; Shadow Bolt on the tank (a kickable bar, a reward)
 *   Mijan    Healing Ward: a ward every 15 s healing him 3% every 2 s (2,000, gone at 30 s / 5,000 until killed);
 *            Healing Wave below half health (a kickable bar, a reward); Renew on a hurt ally
 *   Removed: Shield Spike, Thorns Aura, Curse of Blood (S:1735).
 *
 * Each Defender's guard pull (NM 5.9; the trash keep list's kept guids) is linked both ways by spawn id: a pulled
 * Defender pulls his guards, a pulled guard pulls him (the RFK Ramtusk LinkPull shape, rule 18).
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_DEFENDERS_LOGIC_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_DEFENDERS_LOGIC_H

#include "SunkenTempleKitLogic.h"
#include "SunkenTempleRework.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace Defenders
{
    // Every spell of this WP sits in this slice (SunkenTempleRework.h; ids.yaml reservation `sunken_temple`).
    inline constexpr SunkenTempleRework::IdSlice kSpellSlice = SunkenTempleRework::kSpellsDefenders;
    inline constexpr SunkenTempleRework::IdSlice kTagBlock = SunkenTempleRework::kDrillTagsDefenders;
    inline constexpr SunkenTempleRework::IdSlice kCreatureSlice = SunkenTempleRework::kCreaturesDefenders;
    inline constexpr std::uint32_t kFirstSlot = SunkenTempleRework::SLOT_DEFENDER_FIRST;
    inline constexpr std::uint32_t kLastSlot = SunkenTempleRework::SLOT_DEFENDER_LAST;
    inline constexpr char kKey[] = "defenders";             // the log key and `.dbtest sunk defenders`

    using SunkenTempleKit::DefenderPower;

    // D8: SPELL_<NAME> = kSpellSlice.first + n (source/npcs/sunken_temple/defenders.py declares the same ids).
    enum DefendersSpells : std::uint32_t
    {
        SPELL_STRIKE            = kSpellSlice.first + 0,    // Gasher's Strike on the tank (refflat, Physical)
        SPELL_REND              = kSpellSlice.first + 1,    // Rending Strikes: the stacking bleed (refflat periodic)
        SPELL_FRAILTY_BAR       = kSpellSlice.first + 2,    // Zul'Lor's 2 s Frailty bar (self, not kickable)
        SPELL_FRAILTY           = kSpellSlice.first + 3,    // Frailty normal: 15% more damage taken, Magic
        SPELL_FRAILTY_H         = kSpellSlice.first + 4,    // Frailty heroic: 25% more damage taken, Magic
        SPELL_CLEAVE            = kSpellSlice.first + 5,    // Zul'Lor's Cleave cone's hit (resolve copy, Physical)
        SPELL_FORK_LOOK         = kSpellSlice.first + 6,    // Forked Lightning's bolt at the first target (a look)
        SPELL_FORK              = kSpellSlice.first + 7,    // Forked Lightning's hit (resolve copy, Nature)
        SPELL_SHIELD_WALL       = kSpellSlice.first + 8,    // Loro's Shield Wall buff (the label; the kit's 75%)
        SPELL_SHIELD_SLAM       = kSpellSlice.first + 9,    // Loro's Shield Slam: refflat hit + 2 s stun
        SPELL_VOLLEY_BAR        = kSpellSlice.first + 10,   // Hukku's 3 s Volley bar (self, kickable)
        SPELL_VOLLEY            = kSpellSlice.first + 11,   // the Volley's hit (resolve copy, Shadow)
        SPELL_BOLT_BAR          = kSpellSlice.first + 12,   // Hukku's 3 s Shadow Bolt bar at the tank (kickable)
        SPELL_BOLT              = kSpellSlice.first + 13,   // the landed Shadow Bolt (refflat, Shadow)
        SPELL_WAVE_BAR          = kSpellSlice.first + 14,   // Mijan's 3 s Healing Wave bar (self, kickable)
        SPELL_WAVE              = kSpellSlice.first + 15,   // the landed Healing Wave (script amount)
        SPELL_RENEW             = kSpellSlice.first + 16,   // Mijan's Renew (a HoT, script amount, Magic)
        SPELL_WARD_HEAL         = kSpellSlice.first + 17,   // a Healing Ward's tick on Mijan (script amount)
        SPELL_LASH              = kSpellSlice.first + 18,   // the Succubus's Lash of Pain (refflat, Shadow)
        SPELL_SEDUCTION         = kSpellSlice.first + 19,   // the Succubus's Seduction (1.5 s cast, 8 s, breaks on hit)
        SPELL_FIREBOLT          = kSpellSlice.first + 20,   // the Imp's Firebolt (2 s cast, refflat, Fire)
    };
    inline constexpr std::uint32_t kSpellsUsed = 21;
    static_assert(SPELL_FIREBOLT <= kSpellSlice.last);
    static_assert(SPELL_STRIKE + kSpellsUsed - 1 == SPELL_FIREBOLT);

    enum DefendersCreatures : std::uint32_t
    {
        NPC_VOIDWALKER          = kCreatureSlice.first + 0, // Hukku's Voidwalker (CDI 1132; melee)
        NPC_SUCCUBUS            = kCreatureSlice.first + 1, // Hukku's Succubus (CDI 4162; Lash of Pain, Seduction)
        NPC_IMP                 = kCreatureSlice.first + 2, // Hukku's Imp (CDI 4449; Firebolt)
        NPC_HEALING_WARD        = kCreatureSlice.first + 3, // Mijan's Healing Ward (CDI 2030; the kit's ward)
        NPC_SKELETON_TOTEM      = kCreatureSlice.first + 4, // Zolo's Atal'ai Skeleton Totem (CDI 2420)
        NPC_SKELETON            = kCreatureSlice.first + 5, // a raised Atal'ai Skeleton (CDI 7555; melee)
    };
    inline constexpr std::uint32_t kCreaturesUsed = 6;
    static_assert(NPC_SKELETON <= kCreatureSlice.last);
    inline constexpr std::array<std::uint32_t, 3> kGuardianEntries{ { NPC_VOIDWALKER, NPC_SUCCUBUS, NPC_IMP } };

    // The script name of the Guardians' and skeletons' AI (defenders.py binds it on the four entries).
    inline constexpr char kAddScriptName[] = "npc_sunk_defender_add_rework";

    // D8: TAG_<NAME> = kTagBlock.first + n. 1570-1579 are G1-TAGS-READY's numbers for the same mechanics (the kit's
    // values carry 1573, 1575 and 1576); 1580-1581 are this WP's live-only bar ids (BarSpec::tag, no registry
    // mechanic); 1582-1589 stay free.
    enum DefendersTags : std::uint32_t
    {
        TAG_REND                = kTagBlock.first + 0,      // 1570 Gasher's Rending Strikes bleed            live-only
        TAG_FRAILTY             = kTagBlock.first + 1,      // 1571 Zul'Lor's Frailty not dispelled           live-only
        TAG_CLEAVE              = kTagBlock.first + 2,      // 1572 Zul'Lor's Cleave (frontal on his tank)    gated
        TAG_FORK                = kTagBlock.first + 3,      // 1573 Zolo's Forked Lightning (8 yd Spread)     gated
        TAG_TOTEM               = kTagBlock.first + 4,      // 1574 Zolo's Skeleton Totem still standing      group
        TAG_SHIELD_WALL         = kTagBlock.first + 5,      // 1575 Loro's Shield Wall: a non-tank in front   gated
        TAG_VOLLEY              = kTagBlock.first + 6,      // 1576 Hukku's Volley not kicked                 group
        TAG_GUARDIANS           = kTagBlock.first + 7,      // 1577 Hukku's Guardians still standing          group
        TAG_WARD                = kTagBlock.first + 8,      // 1578 Mijan's Healing Ward still standing       group
        TAG_LIVE                = kTagBlock.first + 9,      // 1579 Healing Wave, Shield Slam, Renew, Cleave  live-only
        TAG_BAR_BOLT            = kTagBlock.first + 10,     // 1580 Hukku's Shadow Bolt bar (BarLatch id)     live-only
        TAG_BAR_WAVE            = kTagBlock.first + 11,     // 1581 Mijan's Healing Wave bar (BarLatch id)    live-only
    };
    static_assert(TAG_BAR_WAVE <= kTagBlock.last);

    // Visuals (V's _visuals.py AT_*; the DT file wires them, the header keeps them for the tests).
    inline constexpr std::uint32_t AT_REND_FLESH = 110;         // the Strike's impact (Rend Flesh 3147's)
    inline constexpr std::uint32_t AT_REND_MARK = 90554;        // the bleed's lasting red State (SHIPPED_RED_STATE)
    inline constexpr std::uint32_t AT_FRAILTY = 183;            // Frailty 12530's
    inline constexpr std::uint32_t AT_CHAIN_LIGHTNING = 36;     // Chain Lightning 12058's
    inline constexpr std::uint32_t AT_SHADOW_BOLT_VOLLEY = 2318;    // Shadow Bolt Volley 14887's
    inline constexpr std::uint32_t AT_HEALING_WARD = 135;       // Healing Ward 11899's
    inline constexpr std::uint32_t AT_WARD_CDI = 2030;
    inline constexpr std::uint32_t AT_SKELETON_TOTEM_CDI = 2420;
    inline constexpr std::uint32_t AT_SKELETON_CDI = 7555;
    inline constexpr std::array<std::uint32_t, 3> AT_GUARDIAN_CDI{ { 1132, 4162, 4449 } };

    // ----------------------------------------------------------------------------------------------------------------
    // The guards (NM 5.9; docs/dungeons/tools/sunken-temple-trash-keep.md, the kept guids of each statue's pull)
    // ----------------------------------------------------------------------------------------------------------------
    inline constexpr std::size_t kMaxGuards = 3;
    using GuardList = std::array<std::uint32_t, kMaxGuards>;   // spawn ids; 0: none
    // Statue 1 to 6: P089, P088, P094, P085, P095, P086.
    inline constexpr std::array<GuardList, SunkenTempleRework::kStatueCount> kGuardSpawns{ {
        { { 33607, 33608, 33609 } },    // statue 1, Gasher: P089 (2 Slime Maggots, Deep Lurker)
        { { 34473, 34474, 34476 } },    // statue 2, Zul'Lor: P088 (2 Slime Maggots, Murk Worm)
        { { 33598, 33602, 34172 } },    // statue 3, Zolo: P094 (Murk Worm, 2 Slime Maggots)
        { { 33617, 33618, 33620 } },    // statue 4, Loro: P085 (2 Slime Maggots, Murk Worm)
        { { 34469, 34470, 34471 } },    // statue 5, Hukku: P095 (Deep Lurker, 2 Slime Maggots)
        { { 33628, 0, 0 } },            // statue 6, Mijan: P086 (a lone Saturated Ooze)
    } };

    // The statue (1 to 6) of a Defender entry; 0 for any other entry.
    constexpr std::uint32_t StatueOf(std::uint32_t entry)
    {
        std::uint32_t const slot = SunkenTempleRework::DefenderSlot(entry);
        return SunkenTempleRework::IsDefenderSlot(slot) ? slot - kFirstSlot + 1 : 0;
    }

    // The guard spawn ids of a statue (1 to 6); all 0 for anything else.
    constexpr GuardList GuardsOf(std::uint32_t statue)
    {
        return statue >= 1 && statue <= SunkenTempleRework::kStatueCount ? kGuardSpawns[statue - 1] : GuardList{};
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        using SunkenTempleRework::NH;

        inline constexpr std::uint32_t kWarnFloorMs = SunkenTempleRework::kWarnFloorMs;     // rule 7
        inline constexpr NH<std::uint32_t> kHealth = SunkenTempleRework::Health::kStatueDefender;
        inline constexpr std::uint32_t kRetryMs = 500;              // a due cast that could not start
        inline constexpr std::uint32_t kGuardPollMs = 500;          // out of combat: a pulled guard pulls him
        inline constexpr float kFightRangeYd = 40.f;                // the ledge and its approach (26 x 19 yd)

        // Gasher (S:1728): the Strike's own hit on the tank (the bleed is the kit's preset: 0.5% / 1% a stack).
        inline constexpr NH<float> kStrikePct{ 10.f, 15.f };                // % of the tank row

        // Zul'Lor's Cleave (S:1729 Keep; section 7 #22: his stock kit at the shared level table).
        inline constexpr std::uint32_t kCleaveFirstMs = 4000;
        inline constexpr std::uint32_t kCleaveEveryMs = 10000;
        inline constexpr std::uint32_t kCleaveWarnMs = kWarnFloorMs;
        inline constexpr float kCleaveArcDeg = 120.f;
        inline constexpr float kCleaveLengthYd = 8.f;
        inline constexpr NH<float> kCleavePct{ 25.f, 35.f };                // a non-tank in front, Weakened
        inline constexpr NH<float> kCleaveTankPct{ 10.f, 15.f };            // the tank row

        // Zolo's Skeleton Totem (stock 12506 / 12507: a 60 s totem raising a skeleton every 5 s; first 10-12 s,
        // then 25-35 s).
        inline constexpr std::uint32_t kTotemFirstMs = 11000;
        inline constexpr std::uint32_t kTotemEveryMs = 30000;
        inline constexpr std::uint32_t kTotemLifeMs = 60000;
        inline constexpr std::uint32_t kRaiseEveryMs = 5000;
        inline constexpr std::uint32_t kSkeletonLifeMs = 30000;
        inline constexpr std::uint32_t kSkeletonCeiling = 4;                // live skeletons at most (RB-121)
        inline constexpr float kTotemSpawnYd = 4.f;
        inline constexpr NH<std::uint32_t> kTotemHealth{ 5000, 5000 };
        inline constexpr NH<std::uint32_t> kSkeletonHealth{ 2000, 5000 };

        // Loro's Shield Slam (stock: on a casting victim, every 8 s; 2 s stun).
        inline constexpr std::uint32_t kSlamEveryMs = 8000;
        inline constexpr NH<float> kSlamPct{ 10.f, 15.f };                  // % of the tank row
        inline constexpr std::uint32_t kSlamStunMs = 2000;

        // Hukku: the Guardians at 3 s, once; Shadow Bolt on his tank.
        inline constexpr std::uint32_t kGuardiansAtMs = 3000;
        inline constexpr float kGuardianSpawnYd = 3.f;
        inline constexpr NH<std::uint32_t> kGuardianHealth{ 2000, 5000 };
        inline constexpr std::uint32_t kBoltFirstMs = 2000;
        inline constexpr std::uint32_t kBoltEveryMs = 6000;
        inline constexpr std::uint32_t kBoltCastMs = 3000;
        inline constexpr NH<float> kBoltPct{ 8.f, 12.f };                   // the tank row on the tank
        inline constexpr std::uint8_t kKickBolt = 1;                        // below the Volley (3)

        // The Guardians' stock kits (8657 Lash of Pain, Seduction; 8658 Firebolt).
        inline constexpr std::uint32_t kLashFirstMs = 4000;
        inline constexpr std::uint32_t kLashEveryMs = 10000;
        inline constexpr NH<float> kLashPct{ 5.f, 8.f };
        inline constexpr std::uint32_t kSeductionFirstMs = 8000;
        inline constexpr std::uint32_t kSeductionEveryMs = 25000;
        inline constexpr std::uint32_t kSeductionCastMs = 1500;
        inline constexpr std::uint32_t kSeductionMs = 8000;
        inline constexpr std::uint32_t kFireboltEveryMs = 3000;
        inline constexpr std::uint32_t kFireboltCastMs = 2000;
        inline constexpr NH<float> kFireboltPct{ 4.f, 6.f };

        // Mijan: Healing Wave below half health (a kick reward), Renew on the most hurt ally.
        inline constexpr float kWaveBelowPct = 50.f;
        inline constexpr std::uint32_t kWaveEveryMs = 10000;
        inline constexpr std::uint32_t kWaveCastMs = 3000;
        inline constexpr NH<float> kWaveHealPct{ 5.f, 5.f };                // % of his maximum
        inline constexpr std::uint8_t kKickWave = 2;
        inline constexpr std::uint32_t kRenewFirstMs = 5000;
        inline constexpr std::uint32_t kRenewEveryMs = 20000;
        inline constexpr float kRenewBelowPct = 90.f;
        inline constexpr std::uint32_t kRenewTickMs = 3000;
        inline constexpr std::uint32_t kRenewMs = 15000;
        inline constexpr NH<float> kRenewTickPct{ 1.f, 1.f };               // % of the target's maximum a tick
        inline constexpr float kRenewRangeYd = 40.f;

        // The bots' kill targets (TargetEntry priority, higher first; the ward is the kit's 3).
        inline constexpr std::int8_t kTargetTotem = 2;
        inline constexpr std::int8_t kTargetGuardian = 1;
        inline constexpr std::int8_t kTargetSkeleton = 1;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The kit's values with this WP's ids (KT-ST's preset; heroic = the spec's "Heroic and the pit" column)
    // ----------------------------------------------------------------------------------------------------------------
    inline SunkenTempleKit::DefenderKit KitFor(bool heroic)
    {
        SunkenTempleKit::DefenderKit k = SunkenTempleKit::StatueDefenderKit(heroic);
        k.rending.strikeSpell = SPELL_STRIKE;
        k.rending.bleedSpell = SPELL_REND;
        k.frailty.castSpell = SPELL_FRAILTY_BAR;
        k.frailty.debuffSpell = heroic ? SPELL_FRAILTY_H : SPELL_FRAILTY;
        k.fork.spell = SPELL_FORK_LOOK;
        k.fork.resolveSpell = SPELL_FORK;
        k.fork.tag = TAG_FORK;
        k.wall.lookAura = SPELL_SHIELD_WALL;
        k.wall.tag = TAG_SHIELD_WALL;
        k.volley.castSpell = SPELL_VOLLEY_BAR;
        k.volley.resolveSpell = SPELL_VOLLEY;
        k.volley.tag = TAG_VOLLEY;
        k.ward.wardEntry = NPC_HEALING_WARD;
        k.ward.healSpell = SPELL_WARD_HEAL;
        return k;
    }

    // The power mask a Defender arms at the pull (one signature each); 0 for any other entry.
    constexpr std::uint8_t PowersOf(std::uint32_t entry)
    {
        std::optional<DefenderPower> const p = SunkenTempleKit::PowerOfEntry(entry);
        return p ? SunkenTempleKit::PowerBit(*p) : 0;
    }

    // The kept stock kit around each signature (S:1726-1735 "Rest of his stock kit").
    enum Extra : std::uint8_t
    {
        EXTRA_NONE      = 0x00,
        EXTRA_CLEAVE    = 0x01,     // Zul'Lor
        EXTRA_TOTEM     = 0x02,     // Zolo
        EXTRA_SLAM      = 0x04,     // Loro
        EXTRA_GUARDIANS = 0x08,     // Hukku
        EXTRA_BOLT      = 0x10,     // Hukku
        EXTRA_WAVE      = 0x20,     // Mijan
        EXTRA_RENEW     = 0x40,     // Mijan
    };

    constexpr std::uint8_t ExtrasOf(std::uint32_t entry)
    {
        std::optional<DefenderPower> const p = SunkenTempleKit::PowerOfEntry(entry);
        if (!p)
            return EXTRA_NONE;
        switch (*p)
        {
            case DefenderPower::Frailty:
                return EXTRA_CLEAVE;
            case DefenderPower::ForkedLightning:
                return EXTRA_TOTEM;
            case DefenderPower::ShieldWall:
                return EXTRA_SLAM;
            case DefenderPower::Volley:
                return EXTRA_GUARDIANS | EXTRA_BOLT;
            case DefenderPower::HealingWard:
                return EXTRA_WAVE | EXTRA_RENEW;
            default:
                return EXTRA_NONE;          // Gasher: the Strike is the signature
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rules
    // ----------------------------------------------------------------------------------------------------------------

    // Healing Wave is due: below the threshold and the clock run out.
    constexpr bool WaveDue(float healthPct, std::uint64_t now, std::uint64_t dueAt)
    {
        return healthPct < Tune::kWaveBelowPct && now >= dueAt;
    }

    // Renew's target: the index of the lowest health percent below the threshold (ties: the first); nullopt: none.
    inline std::optional<std::size_t> RenewPick(std::vector<float> const& healthPcts, float belowPct)
    {
        std::optional<std::size_t> best;
        for (std::size_t i = 0; i < healthPcts.size(); ++i)
            if (healthPcts[i] < belowPct && (!best || healthPcts[i] < healthPcts[*best]))
                best = i;
        return best;
    }

    // A totem may raise one more skeleton: its clock ran out and the live skeletons are under the ceiling.
    constexpr bool MayRaise(std::uint32_t sinceRaiseMs, std::uint32_t liveSkeletons)
    {
        return sinceRaiseMs >= Tune::kRaiseEveryMs && liveSkeletons < Tune::kSkeletonCeiling;
    }

    // A percent-of-maximum heal, rounded, at least 1 with a positive percent.
    constexpr std::uint32_t PctOf(std::uint32_t maxHealth, float pct)
    {
        return SunkenTempleKit::WardHealAmount(maxHealth, pct);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The fight's counters and its one-line summary (rule 156; the kit's powers-summary line is logged beside it)
    // ----------------------------------------------------------------------------------------------------------------
    struct Counters
    {
        std::uint32_t guardsLinked = 0;     // guards pulled with him
        std::uint32_t cleaves = 0;
        std::uint32_t totems = 0;
        std::uint32_t skeletons = 0;
        std::uint32_t skeletonCeiling = 0;  // raises skipped at the ceiling
        std::uint32_t slams = 0;
        std::uint32_t guardians = 0;
        std::uint32_t bolts = 0;
        std::uint32_t boltKicks = 0;
        std::uint32_t waves = 0;
        std::uint32_t waveKicks = 0;
        std::uint32_t renews = 0;
        std::uint32_t addsKilled = 0;
    };

    inline std::string SummaryLine(Counters const& c)
    {
        return "guards=" + std::to_string(c.guardsLinked) + " cleaves=" + std::to_string(c.cleaves)
            + " totems=" + std::to_string(c.totems) + " skeletons=" + std::to_string(c.skeletons)
            + " skeleton_ceiling=" + std::to_string(c.skeletonCeiling) + " slams=" + std::to_string(c.slams)
            + " guardians=" + std::to_string(c.guardians) + " bolts=" + std::to_string(c.bolts)
            + " bolt_kicks=" + std::to_string(c.boltKicks) + " waves=" + std::to_string(c.waves)
            + " wave_kicks=" + std::to_string(c.waveKicks) + " renews=" + std::to_string(c.renews)
            + " adds_killed=" + std::to_string(c.addsKilled);
    }
}

#endif
