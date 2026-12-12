/*
 * mod-dungeon-bosses, Blackfathom Deeps D8H: the hard mode The Void (Aku'mai, heroic only, human only) and the Twilight
 * Reliquary 301580, pure half (no engine headers; tests/blackfathom_deeps_the_void_test.cpp). Build spec
 * docs/dungeons/blackfathom-deeps-rework.md (The Void, S:1276-1308, 1370-1374, 1376-1425), handoff section 3.5 D8H
 * digest, 3.6 (600,000), 3.7, 3.9 row 11 and section 10. Engine half: akumai_hard_mode.cpp (the package, the Void
 * Globule and the Voidspawn) and go_twilight_reliquary.cpp (the Reliquary and the wreath).
 *
 *   Spells    the WP's ids, inside kSpellsVoid (221480-221539), declared in apps/dbc-tools
 *             source/npcs/blackfathom_deeps/akumai_hard_mode.py (lib/test_blackfathom_deeps_the_void.py pins both)
 *   Tags      inside 1040-1049 (the hard mode's half of Aku'mai's block 1030-1049; D8 keeps 1030-1039): G1's row 11
 *             tags 1040-1043 and two log tags of D8H's own (1044, 1045)
 *   Tune      every percent and cadence (rule 24); the hard mode at least heroic on every value (memory rule)
 *   Kit       the Shadow Seep stack (SeepDef) and the Void kit (VoidKit) D8's fight applies through AkumaiFight
 *
 * The arming rules (ReliquaryOpen, VoidArmAllowed, VoidPull, VoidLootLit) are the instance's, in
 * BlackfathomDeepsRework.h; this header consumes them. Engine hooks: AkumaiFight.h.
 */

#ifndef MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_THE_VOID_LOGIC_H
#define MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_THE_VOID_LOGIC_H

#include "AkumaiLogic.h"
#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsSharedLogic.h"
#include <array>
#include <cstddef>
#include <cstdint>

class Creature;

namespace TheVoid
{
    // Every spell of this WP sits in this slice (BlackfathomDeepsRework.h; ids.yaml reservation `blackfathom_deeps`).
    inline constexpr BlackfathomDeepsRework::IdSlice kSpellSlice = BlackfathomDeepsRework::kSpellsVoid;
    inline constexpr BlackfathomDeepsRework::IdSlice kTagBlock{ 1040, 1049 };
    inline constexpr std::uint32_t kSlot = BlackfathomDeepsRework::SLOT_AKUMAI;
    inline constexpr std::uint32_t kEntry = BlackfathomDeepsRework::NPC_AKUMAI;
    inline constexpr std::uint32_t kReliquaryEntry = BlackfathomDeepsRework::GO_TWILIGHT_RELIQUARY;
    inline constexpr char kKey[] = "void";                  // the log key and `.dbtest bfd void`
    inline constexpr char kReliquaryKey[] = "reliquary";    // `.dbtest bfd reliquary`

    // SPELL_<NAME> = kSpellSlice.first + n (akumai_hard_mode.py names the same ids at the same offsets).
    enum TheVoidSpells : std::uint32_t
    {
        SPELL_DARK_PROTECTION   = kSpellSlice.first + 0,    // on her at 50%: 99% less damage taken (SV 90956)
        SPELL_SHADOW_SEEP       = kSpellSlice.first + 1,    // the stack: less maximum health, more Shadow taken
        SPELL_VOID_BLAST        = kSpellSlice.first + 2,    // the 3 s mark bar (Shadow, must land)
        SPELL_VOID_BLAST_HIT    = kSpellSlice.first + 3,    // a pass of the cone: resolve copy (Shadow)
        SPELL_VOID_BLAST_LOOK   = kSpellSlice.first + 4,    // the breath on her (Void Blast 27812's SV 7547)
        SPELL_VOID_FANG         = kSpellSlice.first + 5,    // the bite's look on her victim (the stack is D8's)
        SPELL_VOID_CLOUD        = kSpellSlice.first + 6,    // the 1 s bar (Shadow, must land)
        SPELL_VOID_CLOUD_LOOK   = kSpellSlice.first + 7,    // the cloud on her as it lands (SV 94120)
        SPELL_VOID_SPIT_LOB     = kSpellSlice.first + 8,    // the glob in flight (the Shadow Bolt missile, SV 64)
        SPELL_VOID_SPIT_HIT     = kSpellSlice.first + 9,    // the 4 yd circle: resolve copy (Shadow)
        SPELL_VOID_PUDDLE_HIT   = kSpellSlice.first + 10,   // a lasting puddle's tick: resolve copy (Shadow)
        SPELL_VOID_PUDDLE_LOOK  = kSpellSlice.first + 11,   // the puddle on its stalker (SV 90605)
        SPELL_VOID_BURST_HIT    = kSpellSlice.first + 12,   // a Void Globule's burst: resolve copy (Shadow)
        SPELL_SHADOW_BOLT       = kSpellSlice.first + 13,   // the Void Globule's kickable 2 s bolt (P1)
        SPELL_WREATHED          = kSpellSlice.first + 14,   // the armed look on her (SV 90902; stays after combat)
        SPELL_RELIQUARY_POUR    = kSpellSlice.first + 15,   // the shadow pouring through the portal (SV 94120)
        SPELL_VOIDSPAWN_RISE    = kSpellSlice.first + 16,   // a Voidspawn rising from its pool (SV 7547)
        SPELL_VOIDSPAWN_SINK    = kSpellSlice.first + 17,   // a fallen Voidspawn sinking, its pool filling (SV 7547)
        SPELL_SEEP_DEATH        = kSpellSlice.first + 18,   // the tenth Shadow Seep: death (INSTAKILL)
    };
    inline constexpr std::uint32_t kSpellsUsed = 19;
    static_assert(SPELL_SEEP_DEATH <= kSpellSlice.last, "The Void's spells overflow their slice");
    static_assert(SPELL_DARK_PROTECTION + kSpellsUsed - 1 == SPELL_SEEP_DEATH, "kSpellsUsed counts every spell");

    // TAG_<NAME> = kTagBlock.first + n. 1040-1043 are G1's row 11; 1044 and 1045 are log tags of the live fight.
    enum TheVoidTags : std::uint32_t
    {
        TAG_VOIDSPAWN_WALK      = kTagBlock.first + 0,  // G1 row 11: a Voidspawn walks from its pool (reported)
        TAG_VOIDSPAWN_STANDING  = kTagBlock.first + 1,  // G1 row 11: a Voidspawn left standing (group)
        TAG_SHADOW_BOLT         = kTagBlock.first + 2,  // G1 row 11: a Shadow Bolt not kicked (group)
        TAG_VOID_PUDDLE         = kTagBlock.first + 3,  // G1 row 11: a Void Spit puddle (gated; D8's puddleTag)
        TAG_DARK_PROTECTION     = kTagBlock.first + 4,  // the shield's rise and fall (reported, the log line)
        TAG_SEEP_DEATH          = kTagBlock.first + 5,  // a tenth Shadow Seep (reported, the log line)
    };
    static_assert(TAG_SEEP_DEATH <= kTagBlock.last, "The Void's tags overflow their block");

    // The WP's creatures (kCreaturesAkumai 301950-301956: 301952, 301953 and 301955 are D8H's; 301956 stays spare).
    enum TheVoidCreatures : std::uint32_t
    {
        NPC_VOID_GLOBULE    = Akumai::NPC_VOID_GLOBULE,                                 // 301952
        NPC_VOIDSPAWN       = Akumai::NPC_VOIDSPAWN,                                    // 301953
        NPC_VOID_STALKER    = BlackfathomDeepsRework::kCreaturesAkumai.first + 5,      // 301955 the pour's stalker
    };
    static_assert(NPC_VOID_GLOBULE == 301952 && NPC_VOIDSPAWN == 301953, "D8's ids for D8H's adds");
    static_assert(NPC_VOID_STALKER <= BlackfathomDeepsRework::kCreaturesAkumai.last, "Aku'mai's creature block");

    // The Reliquary's gossip: code options with a confirm box over an npc_text page (D8H's rev
    // rev_the_void_blackfathom_deeps.sql; the next free after Razorfen Kraul, WP-0's 900125+).
    inline constexpr std::uint32_t kReliquaryTextOpen = 900125;     // the rite unfinished: "Finish the rite."
    inline constexpr std::uint32_t kReliquaryTextArmed = 900126;    // the rite finished: "Undo the rite."
    inline constexpr std::uint32_t kReliquaryActionArm = 1;
    inline constexpr std::uint32_t kReliquaryActionUndo = 2;
    inline constexpr char kOptionArm[] = "Finish the rite.";
    inline constexpr char kOptionUndo[] = "Undo the rite.";
    inline constexpr char kConfirmArm[] = "Finish Kelris's rite? Shadow will wreathe Aku'mai and she fights from the "
        "Void: the hard mode, harder and with better loot. Use the Reliquary again before her pull to undo it.";
    inline constexpr char kConfirmUndo[] = "Undo the rite? Aku'mai is fought as her plain heroic.";
    inline constexpr char kArmedLine[] = "Shadow pours through the Portal of Aku'Mai. Aku'mai waits wreathed in "
        "shadow: The Void (hard mode).";
    inline constexpr char kUndoneLine[] = "The shadow drains from the Portal of Aku'Mai. Aku'mai is herself again.";

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = BlackfathomDeepsRework::kWarnFloorMs;    // rule 7
        inline constexpr std::uint32_t kHealth = BlackfathomDeepsRework::Health::kTheVoid;     // section 3.6

        // Dark Protection (rulings 48, 54): at 50% health, 99% less damage taken until all four Voidspawn die. Not an
        // immunity (one-off exception, ruling 57): every effect still lands and she keeps her whole kit.
        inline constexpr float kShieldAtPct = 50.f;
        inline constexpr std::int32_t kDarkProtectionPct = -99;
        inline constexpr std::uint32_t kVoidspawnCount = 4;         // one per pool
        inline constexpr std::uint32_t kVoidspawnHealth = 25000;    // the spec's "about 25,000" each
        inline constexpr std::uint32_t kVoidspawnRiseMs = 2000;     // stands in its pool, rising, then walks
        inline constexpr std::uint32_t kVoidspawnRefill = Akumai::Tune::kPoolWashes;   // its pool back to 8
        // The bots' kill order (D8's ask): above the Void Globules' ladder (10..6) and the Corrosive one (5..1).
        inline constexpr std::int8_t kVoidspawnPriority = 12;
        inline constexpr std::uint32_t kVoidspawnSweepMs = 250;     // the ledger's poll (deaths, a vanished body)

        // Void Globules (raised by D8's wash, one a Seep stack, at the rim, on its washer): tougher, a kickable bolt.
        inline constexpr std::uint32_t kVoidGlobuleHealth = 5000;
        inline constexpr std::uint32_t kBoltFirstMs = 2000;
        inline constexpr std::uint32_t kBoltEveryMs = 6000;
        inline constexpr std::uint32_t kBoltCastMs = 2000;          // the kick window (P1)
        inline constexpr float kBoltPct = 10.f;                     // of the reference row (the tank row on the tank)
        inline constexpr float kBoltRangeYd = 40.f;
        inline constexpr std::uint8_t kBoltKickPriority = 2;

        // Shadow Seep (the Season of Discovery values): a stack is 10% less maximum health and 25% more Shadow taken.
        // The aura stops at 9 (a tenth would read no health at all); the tenth stack is death (the spec's "ten Shadow
        // Seep is death"), by the script.
        inline constexpr std::int32_t kSeepHealthCutPct = 10;
        inline constexpr std::int32_t kSeepShadowTakenPct = 25;
        inline constexpr std::uint32_t kSeepAuraCap = 9;
        inline constexpr std::uint32_t kSeepDeathStacks = 10;
        inline constexpr std::uint32_t kSeepWashAt = 3;             // the bots' rule (every role, the spec)
        inline constexpr std::uint32_t kSeepTankWashAt = 3;
        inline constexpr std::uint32_t kSeepPollMs = 250;

        // The Reliquary: its GO poll (the wreath on her, its own lit state) and the pour's look at the portal.
        inline constexpr std::uint32_t kReliquaryPollMs = 2000;
        inline constexpr std::uint32_t kPourLookMs = 15000;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The stack and the kit (AkumaiFight::SetStackDef at the pull, SetKit at 50%)
    // ----------------------------------------------------------------------------------------------------------------
    constexpr Akumai::StackDef SeepDef()
    {
        Akumai::StackDef d;
        d.auraSpell = SPELL_SHADOW_SEEP;
        d.tickSpell = 0;                // no tick: the aura itself cuts health and raises Shadow taken
        d.tickPct = 0.f;
        d.globuleEntry = NPC_VOID_GLOBULE;
        d.burstSpell = SPELL_VOID_BURST_HIT;
        d.burstSchool = 5;              // SPELL_SCHOOL_SHADOW
        d.washAt = Tune::kSeepWashAt;
        d.tankWashAt = Tune::kSeepTankWashAt;
        return d;
    }

    constexpr Akumai::KitSpells VoidKit()
    {
        Akumai::KitSpells k;
        k.stack = Akumai::StackKind::Seep;
        k.school = 5;                   // SPELL_SCHOOL_SHADOW
        k.blastBar = SPELL_VOID_BLAST;
        k.blastHit = SPELL_VOID_BLAST_HIT;
        k.blastLook = SPELL_VOID_BLAST_LOOK;
        k.biteLook = SPELL_VOID_FANG;
        k.cloudBar = SPELL_VOID_CLOUD;
        k.cloudLook = SPELL_VOID_CLOUD_LOOK;
        k.spitLob = SPELL_VOID_SPIT_LOB;
        k.spitHit = SPELL_VOID_SPIT_HIT;
        k.puddleHit = SPELL_VOID_PUDDLE_HIT;
        k.puddleLook = SPELL_VOID_PUDDLE_LOOK;
        k.puddleTag = TAG_VOID_PUDDLE;
        k.puddlesStay = true;           // the Void Spit's puddles never fade
        k.name = "void";
        return k;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The hard mode at least heroic on every value (memory rule): each value of a pull's numbers against heroic's,
    // read in its harder direction (a shorter cadence, more marks, more damage are harder; the pools' water is the
    // spec's "equal": never more, never less).
    // ----------------------------------------------------------------------------------------------------------------
    template <typename T>
    constexpr T Smaller(T a, T b)
    {
        return a < b ? a : b;
    }

    template <typename T>
    constexpr T Larger(T a, T b)
    {
        return a > b ? a : b;
    }

    constexpr Akumai::AkumaiNumbers RaiseToHeroic(Akumai::AkumaiNumbers n)
    {
        Akumai::AkumaiNumbers const h = Akumai::NumbersFor(true);
        n.blastEveryMs = Smaller(n.blastEveryMs, h.blastEveryMs);
        n.blastMarks = Larger(n.blastMarks, h.blastMarks);
        n.blastPct = Larger(n.blastPct, h.blastPct);
        n.blastWeakened = n.blastWeakened || h.blastWeakened;
        n.spitEveryMs = Smaller(n.spitEveryMs, h.spitEveryMs);
        n.spitPct = Larger(n.spitPct, h.spitPct);
        n.spitWeakened = n.spitWeakened || h.spitWeakened;
        n.puddles = n.puddles || h.puddles;
        n.puddleLifeMs = Larger(n.puddleLifeMs, h.puddleLifeMs);
        n.puddlePct = Larger(n.puddlePct, h.puddlePct);
        n.biteEveryMs = Smaller(n.biteEveryMs, h.biteEveryMs);
        n.cloudEveryMs = Smaller(n.cloudEveryMs, h.cloudEveryMs);
        n.poolWashes = h.poolWashes;
        n.globulesBurst = n.globulesBurst || h.globulesBurst;
        n.globuleHealth = Larger(n.globuleHealth, h.globuleHealth);
        n.globuleBurstMs = Smaller(n.globuleBurstMs, h.globuleBurstMs);
        n.burstPct = Larger(n.burstPct, h.burstPct);
        return n;
    }

    constexpr bool AtLeastHeroic(Akumai::AkumaiNumbers const& n)
    {
        Akumai::AkumaiNumbers const h = Akumai::NumbersFor(true);
        return n.blastEveryMs <= h.blastEveryMs && n.blastMarks >= h.blastMarks && n.blastPct >= h.blastPct
            && (n.blastWeakened || !h.blastWeakened) && n.spitEveryMs <= h.spitEveryMs && n.spitPct >= h.spitPct
            && (n.spitWeakened || !h.spitWeakened) && (n.puddles || !h.puddles) && n.puddleLifeMs >= h.puddleLifeMs
            && n.puddlePct >= h.puddlePct && n.biteEveryMs <= h.biteEveryMs && n.cloudEveryMs <= h.cloudEveryMs
            && n.poolWashes == h.poolWashes && (n.globulesBurst || !h.globulesBurst)
            && n.globuleHealth >= h.globuleHealth && n.globuleBurstMs <= h.globuleBurstMs && n.burstPct >= h.burstPct;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Pure rules
    // ----------------------------------------------------------------------------------------------------------------

    // Dark Protection rises once, at or below 50% health.
    constexpr bool ShieldDue(float healthPct, bool risen)
    {
        return !risen && healthPct <= Tune::kShieldAtPct;
    }

    // Shadow Seep on a player: the aura's stacks (capped at 9), its maximum health cut and Shadow taken (percent),
    // and the tenth stack's death.
    constexpr std::uint32_t SeepAuraStacks(std::uint32_t stacks)
    {
        return stacks < Tune::kSeepAuraCap ? stacks : Tune::kSeepAuraCap;
    }

    constexpr std::int32_t SeepHealthPct(std::uint32_t stacks)
    {
        return -Tune::kSeepHealthCutPct * std::int32_t(SeepAuraStacks(stacks));
    }

    constexpr std::int32_t SeepShadowTakenPct(std::uint32_t stacks)
    {
        return Tune::kSeepShadowTakenPct * std::int32_t(SeepAuraStacks(stacks));
    }

    constexpr bool SeepKills(std::uint32_t stacks)
    {
        return stacks >= Tune::kSeepDeathStacks;
    }

    // The four Voidspawn, one a pool (index = pool index): risen, standing, fallen. A body that vanishes without
    // dying (a despawn, an evade gone wrong) counts as fallen, so the shield can never stay up for good (RB-48).
    enum class SpawnState : std::uint8_t
    {
        None = 0,       // not risen (before 50%)
        Standing,
        Fallen,
    };

    struct VoidspawnLedger
    {
        std::array<SpawnState, Tune::kVoidspawnCount> states{};
        bool risen = false;             // the shield rose (once a pull)
        bool fallen = false;            // the shield fell (once a pull)

        void Rise()
        {
            risen = true;
            states.fill(SpawnState::Standing);
        }

        // True when `index` falls now (the first time): its pool refills.
        bool Fall(std::size_t index)
        {
            if (index >= states.size() || states[index] != SpawnState::Standing)
                return false;
            states[index] = SpawnState::Fallen;
            return true;
        }

        std::uint32_t Standing() const
        {
            std::uint32_t n = 0;
            for (SpawnState s : states)
                n += s == SpawnState::Standing ? 1u : 0u;
            return n;
        }

        // True once, when the last one falls: the shield goes.
        bool ShieldFalls()
        {
            if (!risen || fallen || Standing() != 0)
                return false;
            fallen = true;
            return true;
        }

        bool ShieldUp() const { return risen && !fallen; }
    };

    // ----------------------------------------------------------------------------------------------------------------
    // The Twilight Reliquary (rulings 51, 53): heroic only, after Kelris, before Aku'mai's pull; the instance's
    // ReliquaryOpen and VoidArmAllowed decide the write, the GO script refuses first.
    // ----------------------------------------------------------------------------------------------------------------
    enum class Refusal : std::uint8_t
    {
        None = 0,
        Bot,        // rule 34 as substituted: bots never use the Reliquary (no menu, no line)
        Dead,
        InCombat,
        Closed,     // not heroic, Kelris alive, or Aku'mai fighting or dead
    };

    constexpr Refusal RefusalFor(bool bot, bool alive, bool inCombat, bool open)
    {
        if (bot)
            return Refusal::Bot;
        if (!alive)
            return Refusal::Dead;
        if (inCombat)
            return Refusal::InCombat;
        if (!open)
            return Refusal::Closed;
        return Refusal::None;
    }

    constexpr char const* RefusalNotice(Refusal r)
    {
        switch (r)
        {
            case Refusal::Dead:
                return "The Reliquary does not answer the dead.";
            case Refusal::InCombat:
                return "The Reliquary will not answer while you fight.";
            case Refusal::Closed:
                return "The Reliquary lies dormant. It wakes on heroic once Kelris falls, until Aku'mai is fought.";
            default:
                return "";
        }
    }

    // The option the menu offers: finish the rite (unarmed) or undo it (armed); the write is the flag's flip.
    constexpr std::uint32_t ActionFor(bool armed)
    {
        return armed ? kReliquaryActionUndo : kReliquaryActionArm;
    }

    constexpr std::uint32_t WantedFor(std::uint32_t action)
    {
        return action == kReliquaryActionArm ? 1u : 0u;
    }

    // The wreath on her body: the hard mode will be pulled (heroic with the flag) and she is not DONE.
    constexpr bool WreathWanted(bool heroic, std::uint32_t flag, std::uint32_t akumaiSlot)
    {
        return BlackfathomDeepsRework::VoidPull(heroic, flag) && akumaiSlot != DungeonKit::State::Done;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rule 20 (section 3.6 table, rule 111): the hard mode is human only (bots never arm it, rule 34). The spec's human
    // basis, 5,550 group DPS at 0.80 uptime, and the pinned bot basis (600 a DPS bot: 2,220, 1,776 effective) side by
    // side.
    // ----------------------------------------------------------------------------------------------------------------
    namespace Rule20
    {
        inline constexpr std::uint32_t kHumanGroupDps = 5550;
        inline constexpr std::uint32_t kHumanEffectiveDps = kHumanGroupDps * 8 / 10;                     // 4,440
        inline constexpr std::uint32_t kBotGroupDps = BlackfathomDeepsRework::kBotDpsBasis * 37 / 10;    // 2,220
        inline constexpr std::uint32_t kBotEffectiveDps = Akumai::Tune::kEffectiveGroupDps;               // 1,776
        inline constexpr std::uint32_t kVoidspawnTotal = Tune::kVoidspawnHealth * Tune::kVoidspawnCount;
        // Aku'mai alone (uptime 0.80) and the Voidspawn (the only target: full uptime), in seconds.
        inline constexpr std::uint32_t kHumanBossS = Tune::kHealth / kHumanEffectiveDps;          // 135
        inline constexpr std::uint32_t kHumanVoidspawnS = kVoidspawnTotal / kHumanGroupDps;       // 18
        inline constexpr std::uint32_t kBotBossS = Tune::kHealth / kBotEffectiveDps;              // 337
        inline constexpr std::uint32_t kBotVoidspawnS = kVoidspawnTotal / kBotGroupDps;           // 45
        // The unavoidable stacks over the human fight (the Cloud from 25 s every 30 s on 5 players; the Bite every
        // 8 s) against the water: 4 pools x 8, twice (each Voidspawn refills its pool once) = 64.
        inline constexpr std::uint32_t kHumanFightS = kHumanBossS + kHumanVoidspawnS;
        inline constexpr std::uint32_t kCloudCasts = (kHumanFightS - Akumai::Tune::kCloudFirstMs / 1000)
            / (Akumai::Tune::kCloudEveryMs / 1000) + 1;
        inline constexpr std::uint32_t kUnavoidableStacks = kCloudCasts * 5
            + kHumanFightS / (Akumai::Tune::kBiteEveryMs.heroic / 1000);
        inline constexpr std::uint32_t kWater = Akumai::Tune::kPoolWashes * 4 * 2;
    }
}

// The wreath on Aku'mai's body (go_twilight_reliquary.cpp): on when WreathWanted, off otherwise. The Reliquary calls it
// on a use and on its poll, the package at the pull; the instance may call it from OnCreatureCreate (D8H's shared-file
// request). Engine side only (the host tests never call it).
namespace TheVoidRework
{
    void SyncWreath(Creature* akumai, bool wanted, char const* why);
}

#endif
