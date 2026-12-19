/*
 * mod-dungeon-bosses, Sunken Temple D4: Jammal'an the Prophet (5710) and Ogom the Wretched (5711), pure half (no
 * engine headers; tests/sunk_jammalan_ogom_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2), filled by D4.
 * Build spec docs/dungeons/sunken-temple-rework.md (Jammal'an and Ogom, S:926-1117, Build spec S:1089), handoff
 * section 3.5 D4 digest, 3.6, 3.8, 3.9, 3.11 and section 10.
 *
 *   Spells    the WP's ids, inside kSpellsJammalan (223860-223959), declared in apps/dbc-tools
 *             source/npcs/sunken_temple/jammalan_ogom.py (the same offsets; lib/test_sunk_jammalan_ogom.py checks both)
 *   Tags      the WP's drill and registry tags, inside kDrillTagsJammalan (1470-1489): the numbers G1-TAGS-READY gives
 *             (BM MechanicDrill.h kSunkTag*), the same number for the same mechanic
 *   Tune      every percent and cadence (rule 24)
 *   Rules     the kits by boss, stage and difficulty; the encounter's lead; the kill pick (Ogom first unless the
 *             humans pick Jammal'an); Devoured's arithmetic; the lair arena cut round the kept packs
 *
 *   Creatures kCreaturesJammalan 302145-302149: none used (both bosses are stock entries; every look is a spell).
 *
 * Frame as SunkenTempleRework.h: +x north, +y west. The lair is the octagon x -519..-418, y -127..-44 (NM 5.5); his
 * arena is LairArenaCut() below, not S0's LairArena box (the kept packs P030, P032 and P038 stand inside the box).
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_JAMMALAN_OGOM_LOGIC_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_JAMMALAN_OGOM_LOGIC_H

#include "SunkenTempleRework.h"
#include <array>
#include <cstdint>

namespace JammalanOgom
{
    using SunkenTempleRework::NH;

    // Every spell of this WP sits in this slice (SunkenTempleRework.h; ids.yaml reservation `sunken_temple`).
    inline constexpr SunkenTempleRework::IdSlice kSpellSlice = SunkenTempleRework::kSpellsJammalan;
    inline constexpr SunkenTempleRework::IdSlice kTagBlock = SunkenTempleRework::kDrillTagsJammalan;
    inline constexpr SunkenTempleRework::IdSlice kCreatureSlice = SunkenTempleRework::kCreaturesJammalan;
    inline constexpr std::uint32_t kSlot = SunkenTempleRework::SLOT_JAMMALAN;     // both; DONE at the second death
    inline constexpr std::uint32_t kEntryJammalan = SunkenTempleRework::NPC_JAMMALAN;
    inline constexpr std::uint32_t kEntryOgom = SunkenTempleRework::NPC_OGOM;
    inline constexpr std::uint32_t kCreditSpell = SunkenTempleRework::SPELL_JAMMALAN_CREDIT;   // the instance casts it
    inline constexpr char kKey[] = "jammalan";              // the log key and `.dbtest sunk jammalan`

    // The two spawns (creature guids; SunkenTempleRework.h kJammalanSpawn / kOgomSpawn): a wipe brings a dead one back.
    inline constexpr std::uint32_t kSpawnJammalan = 39737;
    inline constexpr std::uint32_t kSpawnOgom = 39827;

    // SPELL_<NAME> = kSpellSlice.first + n, each inside kSpellSlice.last.
    enum JammalanOgomSpells : std::uint32_t
    {
        SPELL_SMITE_BAR         = kSpellSlice.first + 0,    // Smite: 2 s kickable bar on the tank (SV 128)
        SPELL_SMITE_HIT         = kSpellSlice.first + 1,    // the landed Smite (resolve copy, Holy)
        SPELL_NOVA_HIT          = kSpellSlice.first + 2,    // Holy Nova's impact, 6 yd (resolve copy, Holy)
        SPELL_NOVA_BURST        = kSpellSlice.first + 3,    // the lasting circle's burst every 2 s (resolve copy)
        SPELL_NOVA_ZONE         = kSpellSlice.first + 4,    // the lasting circle's look (holyzone 90509, 14 s)
        SPELL_HOLY_FIRE         = kSpellSlice.first + 5,    // Holy Fire: 12 s Magic DoT (SV 3400 + gold tint)
        SPELL_BOLT_BAR          = kSpellSlice.first + 6,    // Shadow Bolt: 2 s kickable bar on a random player
        SPELL_BOLT_HIT          = kSpellSlice.first + 7,    // the landed bolt (resolve copy, Shadow)
        SPELL_WEAKNESS          = kSpellSlice.first + 8,    // Agonizing Weakness: 16 s curse, damage done down
        SPELL_DRAINING          = kSpellSlice.first + 9,    // Draining...: Jammal'an's 4 s cast at Ogom (SV 12656)
        SPELL_EATING            = kSpellSlice.first + 10,   // Eating...: Ogom's 4 s cast at the Prophet (SV 5724)
        SPELL_SERMON            = kSpellSlice.first + 11,   // Shadow Sermon: Pain, normal: 16 s Magic DoT (SV 71)
        SPELL_SERMON_H          = kSpellSlice.first + 12,   // heroic: 20 s, 6% a tick
        SPELL_SCREAM_BAR        = kSpellSlice.first + 13,   // Psychic Scream: the 2.5 s bar (not kickable)
        SPELL_SCREAM_FEAR       = kSpellSlice.first + 14,   // the 2 s fear rider on a player still within 15 yd
        SPELL_SCREAM_RING       = kSpellSlice.first + 15,   // the 15 yd ring at the scream (SV 94213)
        SPELL_PENANCE           = kSpellSlice.first + 16,   // Mass Penance: the 3 s channel (SV 10980)
        SPELL_PENANCE_HIT       = kSpellSlice.first + 17,   // a Penance pulse on everyone (resolve copy, Holy)
        SPELL_HOLY_STRIKE       = kSpellSlice.first + 18,   // Holy Strike: weapon damage as Holy, 50% more Holy taken
        SPELL_CONSECRATION_ZONE = kSpellSlice.first + 19,   // Consecration's look under Ogom (SV 5600, 60 s)
        SPELL_CONSECRATION_HIT  = kSpellSlice.first + 20,   // a Consecration tick (resolve copy, Holy)
        SPELL_STORM_BAR         = kSpellSlice.first + 21,   // Divine Storm: the 2 s bar (not kickable)
        SPELL_STORM_LOOK        = kSpellSlice.first + 22,   // the storm on Ogom as everyone lands (SV 12006)
        SPELL_STORM_HIT         = kSpellSlice.first + 23,   // the storm's hit on everyone (resolve copy, Holy)
        SPELL_HAMMER            = kSpellSlice.first + 24,   // Hammers of Justice: 2 s stun, Magic (SV 322)
        SPELL_DEVOURED          = kSpellSlice.first + 25,   // heroic: 20% more damage done a stack, no design cap
        SPELL_SHADOWFORM        = kSpellSlice.first + 26,   // Jammal'an's stage 2 look (SV 3619)
        SPELL_OGOM_LIGHT        = kSpellSlice.first + 27,   // Ogom's stage 2 look (gold tint 90803)
    };
    inline constexpr std::uint32_t kSpellsUsed = 28;
    static_assert(SPELL_OGOM_LIGHT <= kSpellSlice.last, "Jammal'an's spells overflow kSpellsJammalan");
    static_assert(SPELL_OGOM_LIGHT == kSpellSlice.first + kSpellsUsed - 1, "kSpellsUsed counts the enum");

    // TAG_<NAME> = kTagBlock.first + n: G1-TAGS-READY's numbers (one tag per mechanic on both difficulties).
    enum JammalanOgomTags : std::uint32_t
    {
        TAG_HOLY_NOVA       = kTagBlock.first + 0,  // 1470 gated(2): the 6 yd circle and its bursts
        TAG_SMITE           = kTagBlock.first + 1,  // 1471 group: a Smite not kicked (the landed hit)
        TAG_SCREAM          = kTagBlock.first + 2,  // 1472 gated: RunOut 15 yd from Jammal'an, 2.5 s
        TAG_CONSECRATION    = kTagBlock.first + 3,  // 1473 gated(2): 10 yd lasting under Ogom (the drag-out)
        TAG_STORM           = kTagBlock.first + 4,  // 1474 live-only: Divine Storm (grip to Ogom, then the hit)
        TAG_KILL_ORDER      = kTagBlock.first + 5,  // 1475 live-only: the kill pick (host test only)
        TAG_DISPELS         = kTagBlock.first + 6,  // 1476 live-only: Holy Fire, Sermon, Hammers, Weakness (no hit)
        TAG_SCRIPTED        = kTagBlock.first + 7,  // 1477 live-only: Mass Penance, Shadow Bolt (Holy Strike: none)
        TAG_DEVOURED        = kTagBlock.first + 8,  // 1478 live-only: heroic Devoured (log only)
    };
    // 1479-1489 free.
    static_assert(TAG_DEVOURED <= kTagBlock.last, "Jammal'an's tags overflow kDrillTagsJammalan");
    static_assert(TAG_HOLY_NOVA == 1470 && TAG_SMITE == 1471 && TAG_SCREAM == 1472 && TAG_CONSECRATION == 1473 &&
        TAG_STORM == 1474 && TAG_KILL_ORDER == 1475 && TAG_DISPELS == 1476 && TAG_SCRIPTED == 1477 &&
        TAG_DEVOURED == 1478, "G1-TAGS-READY's numbers");

    // ----------------------------------------------------------------------------------------------------------------
    // Look (SpellVisual ids: apps/dbc-tools source/npcs/sunken_temple/_visuals.py JO_*; the DT file sets them on the
    // spells; named here for the test and the log)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Look
    {
        inline constexpr std::uint32_t kSmite = 128;
        inline constexpr std::uint32_t kNovaZone = 90509;           // SHIPPED_HOLY_ZONE
        inline constexpr std::uint32_t kHolyFire = 3400;
        inline constexpr std::uint32_t kGoldTint = 90803;           // SHIPPED_GOLD_TINT (Holy Fire's second, Ogom)
        inline constexpr std::uint32_t kCurse = 824;
        inline constexpr std::uint32_t kDrainSoul = 12656;
        inline constexpr std::uint32_t kCannibalize = 5724;
        inline constexpr std::uint32_t kShadowWordPain = 71;
        inline constexpr std::uint32_t kScreamRing = 94213;         // SV_PSYCHIC_SCREAM
        inline constexpr std::uint32_t kPenance = 10980;
        inline constexpr std::uint32_t kConsecration = 5600;
        inline constexpr std::uint32_t kDivineStorm = 12006;
        inline constexpr std::uint32_t kHammer = 322;
        inline constexpr std::uint32_t kShadowform = 3619;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Tune (Build spec S:1089 unless named; section 3.6 health)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = SunkenTempleRework::kWarnFloorMs;     // rule 7
        inline constexpr NH<std::uint32_t> kEachHealth = SunkenTempleRework::Health::kJammalanOgomEach;
        inline constexpr NH<std::uint32_t> kSurvivorHealth = SunkenTempleRework::Health::kJammalanOgomSurvivor;

        // Stage 1, Jammal'an. First casts (default, Q3): Shadow Bolt 2 s, Nova 4, Smite 6, Holy Fire 8, Weakness 10.
        inline constexpr std::uint32_t kSmiteCastMs = 2000;
        inline constexpr std::uint32_t kSmiteFirstMs = 6000;
        inline constexpr std::uint32_t kSmiteEveryMs = 12000;
        inline constexpr NH<float> kSmitePct{ 25.f, 60.f };         // on the tank (the tank row)

        inline constexpr std::uint32_t kNovaFirstMs = 4000;
        inline constexpr std::uint32_t kNovaEveryMs = 12000;        // stage 1; heroic Ogom's stage 2
        inline constexpr float kNovaRadiusYd = 6.f;
        inline constexpr std::uint32_t kNovaWarnMs = 2000;
        inline constexpr NH<float> kNovaPct{ 40.f, 50.f };          // the impact, Weakened
        inline constexpr std::uint32_t kNovaLingerMs = 12000;
        inline constexpr std::uint32_t kNovaTickMs = 2000;
        inline constexpr float kNovaBurstPct = 10.f;                // each burst, both difficulties
        inline constexpr std::uint32_t kNovaLookMs = kNovaWarnMs + kNovaLingerMs;   // the look spans both halves

        inline constexpr std::uint32_t kHolyFireFirstMs = 8000;
        inline constexpr std::uint32_t kHolyFireEveryMs = 15000;
        inline constexpr std::uint32_t kHolyFireMs = 12000;
        inline constexpr std::uint32_t kHolyFireTickMs = 2000;
        inline constexpr NH<std::uint32_t> kHolyFireHundredths{ 400, 600 };     // 4% / 6% a tick
        inline constexpr std::uint32_t kHolyFireTargets = 2;        // normal; heroic everyone

        // Stage 1, Ogom.
        inline constexpr std::uint32_t kBoltCastMs = 2000;
        inline constexpr std::uint32_t kBoltFirstMs = 2000;
        inline constexpr std::uint32_t kBoltEveryMs = 4000;
        inline constexpr float kBoltPct = 10.f;                     // both difficulties

        inline constexpr std::uint32_t kWeaknessFirstMs = 10000;
        inline constexpr std::uint32_t kWeaknessEveryMs = 15000;
        inline constexpr std::uint32_t kWeaknessMs = 16000;
        inline constexpr std::uint32_t kWeaknessTickMs = 2000;
        inline constexpr std::uint32_t kWeaknessHundredths = 400;   // 4% a tick, both difficulties
        inline constexpr std::int32_t kWeaknessDamageDonePct = -25;

        // The devouring: a 4 s cast at the corpse, then the survivor's larger health, full.
        inline constexpr std::uint32_t kDevourCastMs = 4000;

        // Stage 2, Jammal'an: a 25 s cycle from the devouring's end.
        inline constexpr std::uint32_t kJamCycleMs = 25000;
        inline constexpr std::array<std::uint32_t, 2> kJamNovaAtMs{ { 3000, 15000 } };
        inline constexpr std::uint32_t kSermonAtMs = 6000;
        inline constexpr std::uint32_t kScreamAtMs = 12000;
        inline constexpr std::uint32_t kPenanceAtMs = 20000;

        inline constexpr std::uint32_t kSermonTargets = 3;          // normal, the tank included; heroic everyone
        inline constexpr NH<std::uint32_t> kSermonMs{ 16000, 20000 };
        inline constexpr std::uint32_t kSermonTickMs = 2000;
        inline constexpr NH<std::uint32_t> kSermonHundredths{ 300, 600 };       // 3% / 6% a tick

        inline constexpr std::uint32_t kScreamCastMs = 2500;
        inline constexpr float kScreamRadiusYd = 15.f;
        inline constexpr std::uint32_t kScreamFearMs = 2000;

        inline constexpr std::uint32_t kPenanceMs = 3000;
        inline constexpr std::uint32_t kPenancePulseMs = 1000;
        inline constexpr std::uint32_t kPenancePulses = kPenanceMs / kPenancePulseMs;
        inline constexpr NH<float> kPenancePct{ 10.f, 15.f };       // a pulse, everyone

        // Stage 2, Ogom: a 20 s cycle from the devouring's end.
        inline constexpr std::uint32_t kOgomCycleMs = 20000;
        inline constexpr std::uint32_t kHolyStrikeAtMs = 2000;
        inline constexpr std::uint32_t kConsecrationAtMs = 5000;
        inline constexpr std::uint32_t kStormAtMs = 12000;
        inline constexpr std::uint32_t kHammersAtMs = 13000;

        inline constexpr std::uint32_t kHolyStrikeMs = 30000;       // the tank's debuff
        inline constexpr std::int32_t kHolyStrikeTakenPct = 50;     // more Holy damage taken
        inline constexpr std::int32_t kHolyStrikeWeaponPct = 100;   // weapon damage as Holy

        inline constexpr float kConsecrationRadiusYd = 10.f;
        inline constexpr std::uint32_t kConsecrationWarnMs = kWarnFloorMs;     // the spec's "None": rule 7's floor (Q5)
        inline constexpr std::uint32_t kConsecrationMs = 60000;
        inline constexpr std::uint32_t kConsecrationTickMs = 1000;
        inline constexpr NH<float> kConsecrationPct{ 10.f, 20.f };
        inline constexpr NH<float> kConsecrationTankPct{ 15.f, 30.f };

        inline constexpr std::uint32_t kStormCastMs = 2000;
        inline constexpr NH<float> kStormPct{ 30.f, 40.f };
        inline constexpr float kStormRingYd = 3.f;                  // everyone lands on a ring this far from Ogom
        inline constexpr std::uint32_t kStormFlightMs = 600;
        inline constexpr std::uint32_t kStormHitDelayMs = 700;      // the hit after everyone landed

        inline constexpr std::uint32_t kHammerTargets = 2;          // the tank included
        inline constexpr std::uint32_t kHammerMs = 2000;

        // Heroic Devoured: each player death heals the survivor 10% and adds 20% damage; no design cap (rule 148),
        // a technical ceiling the script holds and logs (RB-121).
        inline constexpr float kDevouredHealPct = 10.f;
        inline constexpr float kDevouredDamagePct = 20.f;
        inline constexpr std::uint32_t kDevouredCeiling = 60;

        // The kill pick (F59; G1 row 4, tag 1475): Ogom first unless the humans pick Jammal'an.
        inline constexpr std::uint32_t kPickWindowMs = 10000;       // the human damage the pick reads (rolling)
        inline constexpr std::uint32_t kPickCheckMs = 1000;
        inline constexpr std::uint32_t kPickSharePct = 60;          // of the humans' damage on the two
        inline constexpr std::uint64_t kPickMinDamage = 3000;       // less in the window: no change

        inline constexpr float kLowYellPct = 10.f;                  // "Hakkar shall live again!"
        inline constexpr std::uint32_t kKillYellCooldownMs = 10000; // "The Soulflayer comes!" at a player's death

        // The bots' numbers.
        inline constexpr std::int8_t kKillFirst = 2;
        inline constexpr std::int8_t kKillSecond = 1;
        inline constexpr std::uint8_t kKickSmite = 2;
        inline constexpr std::uint8_t kKickBolt = 1;                // a reward
        inline constexpr std::uint8_t kDispelHammer = 3;            // urgent (a stun)
        inline constexpr std::uint8_t kDispelSermon = 3;
        inline constexpr std::uint8_t kDispelHolyFire = 2;
        inline constexpr std::uint8_t kDispelWeakness = 1;          // the curse

        static_assert(kSmiteCastMs >= kWarnFloorMs && kBoltCastMs >= kWarnFloorMs && kNovaWarnMs >= kWarnFloorMs &&
            kScreamCastMs >= kWarnFloorMs && kStormCastMs >= kWarnFloorMs && kConsecrationWarnMs >= kWarnFloorMs,
            "rule 7: every warned hit gets at least the floor");
        static_assert(kPenancePulses * kPenancePulseMs == kPenanceMs, "three pulses in the channel");
        static_assert(kNovaLingerMs % kNovaTickMs == 0 && kConsecrationMs % kConsecrationTickMs == 0,
            "whole ticks");
        static_assert(kHolyFireMs % kHolyFireTickMs == 0 && kWeaknessMs % kWeaknessTickMs == 0 &&
            kSermonMs.normal % kSermonTickMs == 0 && kSermonMs.heroic % kSermonTickMs == 0, "whole DoT ticks");
        static_assert(kJamNovaAtMs[1] < kJamCycleMs && kPenanceAtMs + kPenanceMs <= kJamCycleMs,
            "Jammal'an's cycle holds its casts");
        static_assert(kHammersAtMs < kOgomCycleMs, "Ogom's cycle holds its casts");
        static_assert(kSurvivorHealth.normal > kEachHealth.normal && kSurvivorHealth.heroic > kEachHealth.heroic,
            "the survivor grows");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rules
    // ----------------------------------------------------------------------------------------------------------------

    // Which casts a boss runs (S:1089 "First, then every"): stage 1 is his own list; stage 2 (the survivor, after the
    // devouring) is his cycle, and on heroic also both stage 1 lists (Smite stays Jammal'an's; Holy Nova comes to
    // Ogom every 12 s, Jammal'an's Novas are his cycle's).
    struct Kit
    {
        bool smite = false;
        bool nova = false;          // the 12 s Holy Nova (not the cycle's)
        bool holyFire = false;
        bool bolt = false;
        bool weakness = false;
        bool jamCycle = false;      // Nova x2, Sermon, Scream, Penance
        bool ogomCycle = false;     // Holy Strike, Consecration, Divine Storm, Hammers
    };

    constexpr Kit KitFor(bool jammalan, bool stage2, bool heroic)
    {
        Kit k;
        if (!stage2)
        {
            k.smite = jammalan;
            k.nova = jammalan;
            k.holyFire = jammalan;
            k.bolt = !jammalan;
            k.weakness = !jammalan;
            return k;
        }
        k.jamCycle = jammalan;
        k.ogomCycle = !jammalan;
        if (heroic)
        {
            k.smite = jammalan;
            k.nova = !jammalan;
            k.holyFire = true;
            k.bolt = true;
            k.weakness = true;
        }
        return k;
    }

    // The encounter's registry owner ("lead"): Jammal'an while he lives, else Ogom (bots read one described
    // encounter, the nearest; one owner keeps both bosses' bot data in it).
    enum class Lead : std::uint8_t
    {
        Jammalan,
        Ogom,
        None,
    };

    constexpr Lead LeadOf(bool jammalanAlive, bool ogomAlive)
    {
        return jammalanAlive ? Lead::Jammalan : (ogomAlive ? Lead::Ogom : Lead::None);
    }

    // The kill pick (tag 1475): Ogom first; once the humans' damage in the window sits at least kPickSharePct on
    // Jammal'an, the bots follow them; back to Ogom the same way. Bots' own damage never counts. Under
    // kPickMinDamage in the window, the pick holds.
    enum class Pick : std::uint8_t
    {
        Ogom,
        Jammalan,
    };

    constexpr Pick NextPick(Pick current, std::uint64_t humansOnJammalan, std::uint64_t humansOnOgom)
    {
        std::uint64_t const total = humansOnJammalan + humansOnOgom;
        if (total < Tune::kPickMinDamage)
            return current;
        if (current == Pick::Ogom && humansOnJammalan * 100 >= total * Tune::kPickSharePct)
            return Pick::Jammalan;
        if (current == Pick::Jammalan && humansOnOgom * 100 >= total * Tune::kPickSharePct)
            return Pick::Ogom;
        return current;
    }

    constexpr char const* PickName(Pick p)
    {
        return p == Pick::Ogom ? "ogom" : "jammalan";
    }

    // Devoured (heroic, stage 2): a stack per player death, held at the technical ceiling.
    constexpr std::uint32_t DevouredStacksAfter(std::uint32_t stacks)
    {
        return stacks >= Tune::kDevouredCeiling ? Tune::kDevouredCeiling : stacks + 1;
    }

    // A registry percent under `stacks` Devoured stacks (rule 148: the registry's hits ignore caster buffs).
    constexpr float DevouredPct(float pct, std::uint32_t stacks)
    {
        return SunkenTempleRework::BuffedPct(pct, SunkenTempleRework::StackBonusPct(stacks, Tune::kDevouredDamagePct));
    }

    // A DoT tick amount under the stacks (the refflat periodic ignores caster modifiers: AuraEffect::ChangeAmount).
    constexpr std::int32_t DevouredAmount(std::int32_t amount, std::uint32_t stacks)
    {
        float const v = DevouredPct(float(amount), stacks);
        return std::int32_t(v + 0.5f);
    }

    // Divine Storm's landing bearing for player `i` of `n` round Ogom (evenly spread).
    constexpr float StormBearing(std::uint32_t i, std::uint32_t n)
    {
        return n ? float(i) * DungeonKit::kTwoPi / float(n) : 0.f;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The lair arena (NM 5.5; digest "the arena polygon excludes them"): the octagon's box less a pocket round the
    // three kept packs (P030 x -457..-448 y -98..-90, P032 x -450 y -80..-74, P038 x -450..-443 y -56..-52; z -90.8),
    // about 3 yd clear of the nearest. Three boxes: the north strip with both bosses (x -440..-417), the east corridor
    // past the pocket (y -128..-102) and the south part (x -520..-462). The leash (S0's LeashOptions, no grips) holds
    // him at its edge, so the tank cannot drag him into a pack.
    // ----------------------------------------------------------------------------------------------------------------
    inline constexpr float kPocketX0 = -462.f;
    inline constexpr float kPocketX1 = -440.f;
    inline constexpr float kPocketY0 = -102.f;      // the pocket runs from here to the lair's west edge (y -43)
    inline constexpr float kArenaZMin = -94.f;
    inline constexpr float kArenaZMax = -83.f;

    inline SunkenTempleRework::Arena LairArenaCut()
    {
        using SunkenTempleRework::Box;
        SunkenTempleRework::Arena arena(Box(kPocketX1, -417.f, -128.f, -43.f, kArenaZMin, kArenaZMax));    // north
        arena.Add(Box(kPocketX0, kPocketX1, -128.f, kPocketY0, kArenaZMin, kArenaZMax));                   // east
        arena.Add(Box(-520.f, kPocketX0, -128.f, -43.f, kArenaZMin, kArenaZMax));                          // south
        return arena;
    }

    // The kept packs' spawns (navmesh creatures.tsv; the test checks none is in the arena).
    inline constexpr std::array<SunkenTempleRework::Vec2, 9> kKeptPacks{ {
        { -448.423f, -91.5326f }, { -448.944f, -93.9112f }, { -457.172f, -90.0466f }, { -457.244f, -97.7436f },
        { -450.099f, -74.562f }, { -449.994f, -79.4681f },
        { -442.985f, -53.7109f }, { -449.691f, -55.0559f }, { -447.073f, -52.2468f },
    } };
    inline constexpr float kPackZ = -90.83f;
}

#endif
