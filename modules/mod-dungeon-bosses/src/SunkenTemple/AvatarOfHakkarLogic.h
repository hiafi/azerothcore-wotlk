/*
 * mod-dungeon-bosses, Sunken Temple D5: the Avatar of Hakkar (8443), pure half (no engine headers;
 * tests/sunk_avatar_test.cpp). Build spec docs/dungeons/sunken-temple-rework.md (Avatar of Hakkar, S:1118-1303),
 * handoff section 3.5 D5 digest, 3.6, 3.8, 3.9, 3.11 and section 10. The engine half is
 * boss_avatar_of_hakkar_rework.cpp.
 *
 *   Spells    the WP's ids, inside kSpellsAvatar (223960-224059), declared in apps/dbc-tools
 *             source/npcs/sunken_temple/avatar_of_hakkar.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsAvatar (1490-1509): 1490-1496 the numbers G1
 *             registers for the same mechanics (G1-TAGS-READY, D5 block), 1497-1500 this WP's own live-only tags
 *   Tune      every percent and cadence (rule 24)
 *   Rules     the pure rules the host test pins: the 20 s cycle's beats, the heroic unlocks, the drink, the fed bonus
 *             and its ceiling, the plague's jumps, the Bloodkeepers' doors, spawns and flames, the pool look's scale,
 *             the rule 20 budget
 *
 *   Creatures kCreaturesAvatar 302150-302159: 302150 Hakkari Bloodkeeper, 302151 the spat pool's look carrier;
 *             302152-302159 spare
 *   Objects   kGameObjectsAvatar 301620-301622: 301620 the start object at the focus (go_sunk_avatar_focus); 301621
 *             and 301622 spare
 *
 * Frame as SunkenTempleRework.h: +x north, +y west; the room is AvatarArena (ArenaFor(kSlot)).
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_AVATAR_OF_HAKKAR_LOGIC_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_AVATAR_OF_HAKKAR_LOGIC_H

#include "SunkenTempleRework.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace AvatarOfHakkar
{
    // Every spell of this WP sits in this slice (SunkenTempleRework.h; ids.yaml reservation `sunken_temple`).
    inline constexpr SunkenTempleRework::IdSlice kSpellSlice = SunkenTempleRework::kSpellsAvatar;
    inline constexpr SunkenTempleRework::IdSlice kTagBlock = SunkenTempleRework::kDrillTagsAvatar;
    inline constexpr SunkenTempleRework::IdSlice kCreatureSlice = SunkenTempleRework::kCreaturesAvatar;
    inline constexpr SunkenTempleRework::IdSlice kGameObjectSlice = SunkenTempleRework::kGameObjectsAvatar;
    inline constexpr std::uint32_t kSlot = SunkenTempleRework::SLOT_AVATAR;
    inline constexpr std::uint32_t kEntry = SunkenTempleRework::NPC_AVATAR_OF_HAKKAR;
    inline constexpr char kKey[] = "avatar";                // the log key and `.dbtest sunk avatar`

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (avatar_of_hakkar.py declares the same ids; lib/test_sunk_avatar_of_hakkar.py pins them)
    // ----------------------------------------------------------------------------------------------------------------
    enum AvatarOfHakkarSpells : std::uint32_t
    {
        SPELL_AV_DRAIN_BAR          = kSpellSlice.first + 0,    // the 3 s Drain Blood bar (must land: not kickable)
        SPELL_AV_DRAIN_BLOOD        = kSpellSlice.first + 1,    // the drink's hit (resolve copy, Shadow, SV 7269)
        SPELL_AV_DRAINED            = kSpellSlice.first + 2,    // 5 s, cannot be healed (the drink's rider)
        SPELL_AV_CLEAN_BLOOD        = kSpellSlice.first + 3,    // his heal for each clean player drunk (script amount)
        SPELL_AV_TAINTED_BLOOD      = kSpellSlice.first + 4,    // a drunk carrier's hit on him (script amount)
        SPELL_AV_CORRUPTED_BLOOD    = kSpellSlice.first + 5,    // the carrier aura (lasts until he drinks it)
        SPELL_AV_CORRUPTED_TICK     = kSpellSlice.first + 6,    // the plague's hit every 2 s (script amount)
        SPELL_AV_BLOOD_NOVA         = kSpellSlice.first + 7,    // the hit on everyone (resolve copy, Shadow)
        SPELL_AV_BLOOD_NOVA_LOOK    = kSpellSlice.first + 8,    // the nova on him (SV 15283)
        SPELL_AV_FED_FLAME          = kSpellSlice.first + 9,    // his buff, a stack per feeding: +10% melee damage
        SPELL_AV_FEED_HEAL          = kSpellSlice.first + 10,   // his heal for a feeding (script amount)
        SPELL_AV_TONGUES            = kSpellSlice.first + 11,   // heroic, first flame: casting 50% slower (Curse)
        SPELL_AV_LASH_STUN          = kSpellSlice.first + 12,   // heroic, second flame: 1 s stun on the tank
        SPELL_AV_LASH_DISARM        = kSpellSlice.first + 13,   // heroic, second flame: 5 s disarm on the tank
        SPELL_AV_CAUSE_INSANITY     = kSpellSlice.first + 14,   // heroic, third flame: hostile to friends (Magic)
        SPELL_AV_SPAT_POOL          = kSpellSlice.first + 15,   // heroic, the pools' hit (resolve copy, Shadow)
        SPELL_AV_FEED_LOOK          = kSpellSlice.first + 16,   // a Bloodkeeper pours its blood at a flame (SV 7270)
        SPELL_AV_DRAIN_LINE         = kSpellSlice.first + 17,   // a stalker's 2 s line to a player drunk (SV 12655)
    };
    inline constexpr std::uint32_t kSpellsUsed = 18;
    static_assert(SPELL_AV_DRAIN_LINE == kSpellSlice.first + kSpellsUsed - 1, "kSpellsUsed counts every spell");
    static_assert(SPELL_AV_DRAIN_LINE <= kSpellSlice.last, "the spells stay inside the slice");

    // ----------------------------------------------------------------------------------------------------------------
    // Creatures and the start object
    // ----------------------------------------------------------------------------------------------------------------
    enum AvatarOfHakkarCreatures : std::uint32_t
    {
        NPC_AV_BLOODKEEPER  = kCreatureSlice.first + 0,     // 302150 npc_hakkari_bloodkeeper_rework (walks to a flame)
        NPC_AV_POOL         = kCreatureSlice.first + 1,     // 302151 the spat pool's look carrier (a kit helper)
        NPC_AV_DRAIN_LINE   = kCreatureSlice.first + 2,     // 302152 the stalker at his jaws, one a player drunk
    };
    static_assert(NPC_AV_DRAIN_LINE <= kCreatureSlice.last, "the creatures stay inside the slice");

    inline constexpr std::uint32_t GO_AV_FOCUS = kGameObjectSlice.first;     // 301620 go_sunk_avatar_focus
    static_assert(GO_AV_FOCUS == SunkenTempleRework::GO_AVATAR_FOCUS, "the header's start object");

    // The event's stock doors (their SmartAI and conditions go in the rev; S0 Q11), found by entry (rule 18). The live
    // spawns (SELECT 2026-12-19) put 149432 at the SOUTH end and 149433 at the NORTH end (the handoff digest and the
    // header's comment have them the other way round: a section 8 correction).
    inline constexpr std::uint32_t GO_DOOR_SOUTH = 149432;          // spawn 268933 at (-518.23, 276.04)
    inline constexpr std::uint32_t GO_DOOR_NORTH = 149433;          // spawn 268934 at (-416.01, 275.86)
    inline constexpr std::array<std::uint32_t, 2> kDoors{ { GO_DOOR_SOUTH, GO_DOOR_NORTH } };

    // Only the Bloodkeepers join his fight (BossAI::JustSummoned zones a summon in): the pool looks never do.
    constexpr bool JoinsHisFight(std::uint32_t entry)
    {
        return entry == NPC_AV_BLOODKEEPER;
    }

    // The looks (VISUALS-REPORT picks, the handoff D5 digest) as V's _visuals.py names them; the DT file wears them
    // (lib/test_sunk_avatar_of_hakkar.py pins the two lists equal). The engine half casts the spells, never these.
    namespace Visuals
    {
        inline constexpr std::uint32_t AV_CARRIER = 90554;          // SHIPPED_RED_STATE on a carrier
        inline constexpr std::uint32_t AV_DRAIN_BREATH = 94231;     // SV_DRAIN_BLOOD (the bar's drip, his breath)
        inline constexpr std::uint32_t AV_DRAIN_LINE = 12655;       // Drain Life's beam
        inline constexpr std::uint32_t AV_SIPHON = 7269;            // the drink's beam
        inline constexpr std::uint32_t AV_SIPHON_ALT = 7270;        // a Bloodkeeper's pour at its flame
        inline constexpr std::uint32_t AV_BLOOD_NOVA = 15283;
        inline constexpr std::uint32_t AV_CURSE_OF_TONGUES = 339;
        inline constexpr std::uint32_t AV_CAUSE_INSANITY = 137;
        inline constexpr std::uint32_t AV_LASH = 808;
        inline constexpr std::uint32_t AV_POOL_CDI = 90980;
        inline constexpr std::uint32_t AV_BLOODKEEPER_CDI = 7829;
        inline constexpr std::uint32_t AV_START_OBJECT_GODI = 1327;
    }

    // creature_text groups (the SQL rev rev_avatar_of_hakkar_sunken_temple.sql). His group 0 is stock ("DIE MORTALS!").
    enum AvatarOfHakkarTexts : std::uint8_t
    {
        YELL_AV_AGGRO           = 0,    // stock 8443 group 0, sound 5871
        YELL_AV_FED_FIRST       = 1,    // groups 1-4: the Shade of Hakkar's four yells (8440 groups 0-3), feedings 1-4
        EMOTE_AV_DRAIN          = 5,
        EMOTE_AV_KEEPER         = 0,    // the Bloodkeeper's own group 0 (302150)
    };
    inline constexpr std::uint32_t kFedYells = 4;

    // The carriers' emote names players, so it is built in code (creature_text cannot name two players): the spec's
    // "%s and %s carry Corrupted Blood. Keep away from them!" with the names ("<a>, <b> and <c> carry ..." on heroic).
    inline std::string CarrierEmote(std::vector<std::string> const& names)
    {
        if (names.empty())
            return {};
        std::string list = names.front();
        for (std::size_t i = 1; i < names.size(); ++i)
            list += (i + 1 == names.size() ? " and " : ", ") + names[i];
        return list + (names.size() == 1 ? " carries" : " carry") + " Corrupted Blood. Keep away from them!";
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Tags (drill row 5; G1-TAGS-READY: 1490-1496 G1's numbers, 1497-1509 the WP's own)
    // ----------------------------------------------------------------------------------------------------------------
    enum AvatarOfHakkarTags : std::uint32_t
    {
        TAG_AV_PLAGUE           = kTagBlock.first + 0,  // 1490 Corrupted Blood's lasting Spread, gated(2)
        TAG_AV_DRAIN            = kTagBlock.first + 1,  // 1491 Drain Blood's Frontal (the clean out), gated
        TAG_AV_DRAIN_SOAK       = kTagBlock.first + 2,  // 1492 the carriers' cone Soak (ClaimWindow), group
        TAG_AV_KEEPER_FED       = kTagBlock.first + 3,  // 1493 a Bloodkeeper reaching a flame (drill; live: a log line)
        TAG_AV_POOL             = kTagBlock.first + 4,  // 1494 heroic spat pools (ONE ZoneSet), gated(2)
        TAG_AV_AIM              = kTagBlock.first + 5,  // 1495 heroic quarter turn (frontalAims / frontalProtects; log)
        TAG_AV_NOVA             = kTagBlock.first + 6,  // 1496 Blood Nova (RegistryHit) and the flames' spells, live
        TAG_AV_DRINK            = kTagBlock.first + 7,  // 1497 the drink on the tank and the carriers (RegistryHit)
        TAG_AV_DRAIN_BAR        = kTagBlock.first + 8,  // 1498 the Drain Blood bar's BarLatch id
        TAG_AV_PLAGUE_TICK      = kTagBlock.first + 9,  // 1499 the plague's 2 s hit and its jumps (log tag)
        TAG_AV_TANK_HOLD        = kTagBlock.first + 10, // 1500 the tank's Spot on its own feet while the bar runs
    };
    static_assert(TAG_AV_TANK_HOLD <= kTagBlock.last, "the tags stay inside the block");

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        using SunkenTempleRework::NH;

        inline constexpr std::uint32_t kWarnFloorMs = SunkenTempleRework::kWarnFloorMs;     // rule 7
        inline constexpr NH<std::uint32_t> kHealth = SunkenTempleRework::Health::kAvatar;

        // The start: the Shade of Hakkar stands at the focus, the doors close, the Avatar 5 s later.
        inline constexpr std::uint32_t kAvatarDelayMs = 5000;
        inline constexpr float kFightRadiusYd = 60.f;   // "in the fight": within this of the focus (the door alcoves)
        inline constexpr float kFightZBandYd = 8.f;

        // The 20 s cycle (from the pull). Heroic beats fire only once their flame is fed.
        inline constexpr std::uint32_t kCycleMs = 20000;
        inline constexpr std::uint32_t kTonguesAtMs = 1000;     // heroic, 1 flame fed (designer question)
        inline constexpr std::uint32_t kCorruptAtMs = 3000;
        inline constexpr std::uint32_t kInsanityAtMs = 5000;    // heroic, 3 flames fed (ends before the drink's cast)
        inline constexpr std::uint32_t kNovaFirstAtMs = 8000;
        inline constexpr std::uint32_t kLashAtMs = 11000;       // heroic, 2 flames fed
        inline constexpr std::uint32_t kNovaSecondAtMs = 16000;
        inline constexpr std::uint32_t kDrainAtMs = 17000;      // the bar starts; it lands at 20 s
        inline constexpr std::uint32_t kDrainCastMs = 3000;

        // Corrupted Blood
        inline constexpr NH<std::uint32_t> kCarriers{ 2, 3 };
        inline constexpr NH<float> kJumpYd{ 5.f, 8.f };
        inline constexpr float kJumpZYd = 6.f;
        inline constexpr NH<float> kPlaguePct{ 4.f, 5.f };
        inline constexpr std::uint32_t kPlagueEveryMs = 2000;
        inline constexpr std::uint32_t kSpreadWarnMs = 2000;    // the bots' Spread, re-registered every plague tick

        // Drain Blood: a 90 degree cone (the spec's 314 sq yd at 20 yd) on his facing (the tank)
        inline constexpr float kConeDeg = 90.f;
        inline constexpr float kConeLengthYd = 20.f;
        inline constexpr NH<float> kDrinkPct{ 20.f, 30.f };         // the tank and every carrier drunk
        inline constexpr NH<float> kCleanDrinkPct{ 40.f, 50.f };    // a clean player who is not the tank (Weakened)
        inline constexpr NH<float> kCleanHealsPct{ 1.f, 3.f };      // his heal per clean player drunk
        inline constexpr NH<float> kCarrierHurtsPct{ 1.f, 1.f };    // his loss per carrier drunk
        inline constexpr std::uint32_t kHealBlockMs = 5000;         // SPELL_AV_DRAINED's duration (DT)
        inline constexpr std::uint32_t kSoakLeadMs = 1000;          // the carriers' claim window (BM-MA1)
        inline constexpr std::uint32_t kSoakStayMs = 500;
        inline constexpr float kTankHoldYd = 2.f;                   // the tank's Spot: where it stood at the bar
        inline constexpr std::uint32_t kDrainLineMs = 2000;         // the lines to the players drunk (a look)
        inline constexpr float kDrainLineUpYd = 5.f;                // their stalkers: at his jaws, about 6 yd up
        inline constexpr std::uint32_t kCureDelayMs = 1000;         // after the bar: the Frontal has resolved

        // Blood Nova
        inline constexpr NH<float> kNovaPct{ 15.f, 20.f };

        // Hakkari Bloodkeepers
        inline constexpr std::uint32_t kKeeperFirstMs = 10000;
        inline constexpr std::uint32_t kKeeperEveryMs = 30000;
        inline constexpr NH<std::uint32_t> kKeepersPerWave{ 1, 2 };
        inline constexpr NH<std::uint32_t> kKeeperHealth = SunkenTempleRework::Health::kBloodkeeper;
        // User 2026-12-30: a Bloodkeeper rises in the middle and walks out to a flame, so the group reaches it without
        // crossing the room (from the alcoves, R-1 #7 A, 0 of 8 died in the playtest). It rises this far from the focus
        // toward its door, so the heroic pair does not stand in one spot, and still takes that door's flame. The speed
        // keeps the spec's 15 s walk (KeeperWalkMs pins it).
        inline constexpr float kKeeperSpawnYd = 3.f;
        inline constexpr float kKeeperSpeed = 2.7f;             // yd/s: the spawn to its door's flame in about 15 s
        inline constexpr float kKeeperReachYd = 2.f;
        inline constexpr std::uint32_t kKeeperWindowMs = 15000;
        inline constexpr std::uint32_t kKeeperCorpseMs = 1500;

        // The fed flames
        inline constexpr float kFeedHealPct = 5.f;              // of his maximum health
        inline constexpr float kFeedBonusPct = 10.f;            // per feeding: melee, and the avoidable hits (rule 148)
        inline constexpr std::uint32_t kFlames = 4;
        inline constexpr std::uint32_t kFeedCapNormal = 4;      // four flames, four feedings
        inline constexpr std::uint32_t kFeedCeilingHeroic = 20; // heroic has no cap: RB-121's ceiling (logged)

        // Heroic flame spells (DT durations)
        inline constexpr float kTonguesYd = 20.f;
        inline constexpr std::uint32_t kTonguesMs = 15000;
        inline constexpr std::uint32_t kLashStunMs = 1000;
        inline constexpr std::uint32_t kLashDisarmMs = 5000;
        inline constexpr std::uint32_t kInsanityMs = 8000;      // section 7 #1 A (the spec's 10 s)
        inline constexpr std::uint32_t kInsanityFaction = 16;   // 8443's own faction (SELECT 2026-12-19)

        // Heroic spat pools (one ZoneSet, rule 154)
        inline constexpr float kSpatPoolYd = 4.f;
        inline constexpr float kKeeperPoolYd = 5.f;
        inline constexpr float kPoolPct = 20.f;                 // a second
        inline constexpr std::uint32_t kPoolTickMs = 1000;
        inline constexpr float kPoolQuadHalfYd = 5.04f;         // _visuals.py AV_POOL_QUAD_HALF_YARDS

        // Rule 20 (handoff section 3.6): normal 600 per DPS, heroic 1,250; bots deliver about half.
        inline constexpr float kDpsPerDpsNormal = 600.f;
        inline constexpr float kDpsPerDpsHeroic = 1250.f;
        inline constexpr std::uint32_t kGroupDps = 3;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rules
    // ----------------------------------------------------------------------------------------------------------------
    enum class Beat : std::uint8_t
    {
        Tongues,
        Corrupt,
        Insanity,
        Nova,
        Lash,
        Drain,
    };

    struct BeatAt
    {
        std::uint32_t atMs;
        Beat beat;
    };

    inline constexpr std::array<BeatAt, 7> kBeats{ {
        { Tune::kTonguesAtMs, Beat::Tongues },
        { Tune::kCorruptAtMs, Beat::Corrupt },
        { Tune::kInsanityAtMs, Beat::Insanity },
        { Tune::kNovaFirstAtMs, Beat::Nova },
        { Tune::kLashAtMs, Beat::Lash },
        { Tune::kNovaSecondAtMs, Beat::Nova },
        { Tune::kDrainAtMs, Beat::Drain },
    } };

    // The beats whose time (cycle k x 20 s + its offset) lies in (prevMs, nowMs], in order. A tick longer than a cycle
    // still fires each beat once per cycle it crossed.
    inline std::vector<Beat> BeatsDue(std::uint64_t prevMs, std::uint64_t nowMs)
    {
        std::vector<Beat> out;
        if (nowMs <= prevMs)
            return out;
        std::uint64_t const firstCycle = prevMs / Tune::kCycleMs;
        std::uint64_t const lastCycle = nowMs / Tune::kCycleMs;
        for (std::uint64_t c = firstCycle; c <= lastCycle; ++c)
            for (BeatAt const& b : kBeats)
            {
                std::uint64_t const t = c * Tune::kCycleMs + b.atMs;
                if (t > prevMs && t <= nowMs)
                    out.push_back(b.beat);
            }
        return out;
    }

    // The heroic flames' unlocks: the first feeding returns Curse of Tongues, the second Lash, the third Cause
    // Insanity; at the fourth Drain Blood cures nobody. Normal never unlocks any.
    inline bool BeatUnlocked(Beat beat, std::uint32_t feeds, bool heroic)
    {
        switch (beat)
        {
            case Beat::Tongues:
                return heroic && feeds >= 1;
            case Beat::Lash:
                return heroic && feeds >= 2;
            case Beat::Insanity:
                return heroic && feeds >= 3;
            default:
                return true;
        }
    }

    inline bool DrinkCures(std::uint32_t feeds, bool heroic)
    {
        return !(heroic && feeds >= 4);
    }

    // The feedings that count: normal four at most (four flames), heroic up to the RB-121 ceiling.
    inline std::uint32_t CountedFeeds(std::uint32_t feeds, bool heroic)
    {
        std::uint32_t const cap = heroic ? Tune::kFeedCeilingHeroic : Tune::kFeedCapNormal;
        return feeds > cap ? cap : feeds;
    }

    inline bool CeilingBinds(std::uint32_t feeds, bool heroic)
    {
        return heroic && feeds > Tune::kFeedCeilingHeroic;
    }

    // +10% a feeding (rule 148: every grown avoidable hit goes through BuffedPct).
    inline float FedBonusPct(std::uint32_t feeds, bool heroic)
    {
        return SunkenTempleRework::StackBonusPct(CountedFeeds(feeds, heroic), Tune::kFeedBonusPct);
    }

    // Decision 59: on normal the fed flames raise his melee, the plague and Blood Nova only, never Drain Blood. Heroic
    // grows every avoidable hit (the drink and the pools too; a designer question).
    enum class Hit : std::uint8_t
    {
        Plague,
        Nova,
        Drink,
        CleanDrink,
        Pool,
    };

    inline bool FedGrows(Hit hit, bool heroic)
    {
        if (heroic)
            return true;
        return hit == Hit::Plague || hit == Hit::Nova;
    }

    inline float BasePct(Hit hit, bool heroic)
    {
        switch (hit)
        {
            case Hit::Plague:
                return Tune::kPlaguePct(heroic);
            case Hit::Nova:
                return Tune::kNovaPct(heroic);
            case Hit::Drink:
                return Tune::kDrinkPct(heroic);
            case Hit::CleanDrink:
                return Tune::kCleanDrinkPct(heroic);
            case Hit::Pool:
                return Tune::kPoolPct;
        }
        return 0.f;
    }

    inline float HitPct(Hit hit, std::uint32_t feeds, bool heroic)
    {
        float const base = BasePct(hit, heroic);
        return FedGrows(hit, heroic) ? SunkenTempleRework::BuffedPct(base, FedBonusPct(feeds, heroic)) : base;
    }

    // What a drink does to one player in the cone (the clean non-tank's 40% / 50% and Weakened are the Frontal's).
    struct Drink
    {
        float pct = 0.f;            // of the reference row (the tank row on the tank)
        bool weakened = false;
        float healsHimPct = 0.f;    // of his maximum health
        float hurtsHimPct = 0.f;
        bool cures = false;
    };

    inline Drink DrinkFor(bool isTank, bool isCarrier, std::uint32_t feeds, bool heroic)
    {
        Drink d;
        if (isCarrier)
        {
            d.pct = HitPct(Hit::Drink, feeds, heroic);
            d.hurtsHimPct = Tune::kCarrierHurtsPct(heroic);
            d.cures = DrinkCures(feeds, heroic);
            return d;
        }
        d.pct = HitPct(isTank ? Hit::Drink : Hit::CleanDrink, feeds, heroic);
        d.weakened = !isTank;
        d.healsHimPct = Tune::kCleanHealsPct(heroic);
        return d;
    }

    // The carriers a Corrupted Blood beat picks: the count, never more than the clean players there are.
    inline std::uint32_t CarriersToPick(std::uint32_t clean, bool heroic)
    {
        std::uint32_t const want = Tune::kCarriers(heroic);
        return clean < want ? clean : want;
    }

    // The jump: a clean player within the jump distance (2D) and the z band of a carrier at a plague tick.
    inline bool JumpReaches(float dist2d, float dz, bool heroic)
    {
        return dist2d <= Tune::kJumpYd(heroic) && (dz < 0.f ? -dz : dz) <= Tune::kJumpZYd;
    }

    // One player at a plague tick: where, and whether a carrier the drink already took (R-1 GB m1: a drunk carrier
    // waits 1 s for its cure and must not pass the plague on meanwhile; "it lasts until he drinks it").
    struct PlagueBody
    {
        SunkenTempleRework::Vec2 at;
        float z = 0.f;
        bool carrier = false;
        bool drunk = false;     // in the cure list (_toCure): no longer a jump source
    };

    // The indices of the clean players a plague tick infects: every clean body within the jump of a carrier that is
    // not waiting for its cure.
    inline std::vector<std::size_t> PlagueJumps(std::vector<PlagueBody> const& bodies, bool heroic)
    {
        std::vector<std::size_t> caught;
        for (std::size_t q = 0; q < bodies.size(); ++q)
        {
            if (bodies[q].carrier)
                continue;
            for (PlagueBody const& c : bodies)
                if (c.carrier && !c.drunk && JumpReaches(DungeonKit::Distance(c.at, bodies[q].at), c.z - bodies[q].z,
                    heroic))
                {
                    caught.push_back(q);
                    break;
                }
        }
        return caught;
    }

    // ---- The Bloodkeepers ----
    enum class Door : std::uint8_t
    {
        North,
        South,
    };

    inline SunkenTempleRework::Point3 DoorPoint(Door door)
    {
        return door == Door::North ? SunkenTempleRework::kAvatarDoorNorth : SunkenTempleRework::kAvatarDoorSouth;
    }

    // Where a Bloodkeeper of `door` rises: kKeeperSpawnYd from the focus toward that door.
    inline SunkenTempleRework::Point3 KeeperSpawn(Door door)
    {
        SunkenTempleRework::Point3 const& focus = SunkenTempleRework::kAvatarFocus;
        SunkenTempleRework::Point3 const to = DoorPoint(door);
        float const d = DungeonKit::Distance(focus.XY(), to.XY());
        float const f = d > 0.f ? Tune::kKeeperSpawnYd / d : 0.f;
        return { focus.x + (to.x - focus.x) * f, focus.y + (to.y - focus.y) * f, focus.z, 0.f };
    }

    // The walk's length in ms at the Bloodkeeper's speed (rule 20's 15 s window from the spawn to a flame).
    inline std::uint32_t KeeperWalkMs(SunkenTempleRework::Vec2 from, std::uint32_t flame)
    {
        if (flame >= Tune::kFlames)
            return 0;
        float const yd = DungeonKit::Distance(from, SunkenTempleRework::kAvatarFlames[flame].XY());
        return std::uint32_t(yd / Tune::kKeeperSpeed * 1000.f);
    }

    // A wave's sides, named by the doors (they pick the flames): normal one, alternating north then south from the
    // first wave; heroic one from each door.
    inline std::vector<Door> WaveDoors(std::uint32_t wave, bool heroic)
    {
        if (heroic)
            return { Door::North, Door::South };
        return { wave % 2 == 0 ? Door::North : Door::South };
    }

    struct FlameState
    {
        std::uint32_t feeds = 0;
        bool reserved = false;      // a living Bloodkeeper walks to it
    };

    // The flame a Bloodkeeper walks to, measured from `from` (its door): the nearest unfed one nobody walks to; heroic
    // (no cap) with every flame fed or taken, the least-fed one nobody walks to (nearest among equals). None: normal
    // with every flame fed or taken (the wave sends nobody), or every flame taken.
    inline std::optional<std::uint32_t> PickFlame(SunkenTempleRework::Vec2 from,
        std::array<FlameState, Tune::kFlames> const& flames, bool heroic)
    {
        std::optional<std::uint32_t> best;
        float bestYd = 0.f;
        for (std::uint32_t i = 0; i < Tune::kFlames; ++i)
        {
            if (flames[i].reserved || flames[i].feeds > 0)
                continue;
            float const d = DungeonKit::Distance(from, SunkenTempleRework::kAvatarFlames[i].XY());
            if (!best || d < bestYd)
            {
                best = i;
                bestYd = d;
            }
        }
        if (best || !heroic)
            return best;
        for (std::uint32_t i = 0; i < Tune::kFlames; ++i)
        {
            if (flames[i].reserved)
                continue;
            float const d = DungeonKit::Distance(from, SunkenTempleRework::kAvatarFlames[i].XY());
            if (!best || flames[i].feeds < flames[*best].feeds || (flames[i].feeds == flames[*best].feeds
                && d < bestYd))
            {
                best = i;
                bestYd = d;
            }
        }
        return best;
    }

    // The spat pool's look: the blood quad CDI 90980 is 10.08 yd across at scale 1 (VR flag 13, unverified).
    inline float PoolScale(float radiusYd)
    {
        return radiusYd / Tune::kPoolQuadHalfYd;
    }

    // ---- Rule 20 ----
    // The DPS a window of `windowMs` needs to kill `health` (per second).
    inline float WindowDps(std::uint32_t health, std::uint32_t windowMs)
    {
        return windowMs ? float(health) * 1000.f / float(windowMs) : 0.f;
    }

    // A wave's Bloodkeepers in their 15 s walk: normal one at 12,000 (800 per s), heroic two at 20,000 (2,667 per s).
    inline float KeeperWaveDps(bool heroic)
    {
        return WindowDps(Tune::kKeeperHealth(heroic) * Tune::kKeepersPerWave(heroic), Tune::kKeeperWindowMs);
    }

    // The share of the group's three DPS (600 / 1,250 each) the wave needs: normal 44%, heroic 71%.
    inline float KeeperWaveShare(bool heroic)
    {
        float const group = float(Tune::kGroupDps) * (heroic ? Tune::kDpsPerDpsHeroic : Tune::kDpsPerDpsNormal);
        return group > 0.f ? KeeperWaveDps(heroic) / group : 0.f;
    }

    // ---- The Egg of Hakkar (WP Q; the spec's Dungeon quests walkthrough, decision 66 A) ----
    // The God Hakkar (3528, the open-world capstone) asks for the Filled Egg of Hakkar. Stock filled it with the
    // Essence of Hakkar his corpse dropped, after the egg itself had started the event; D5's start object replaced
    // that start, so his death fills it: on either difficulty, every player on the map with 3528 in the log, not yet
    // complete, who carries the empty egg in the bags (never the bank) gets the filled egg in its place. The Essence
    // of Hakkar no longer drops (the quest SQL rev drops its loot row: it would be a second, useless copy). The engine
    // half of one player's fill is SunkenTempleShared FillEgg (the death and the catch-up below share it).
    namespace Egg
    {
        inline constexpr std::uint32_t QUEST_GOD_HAKKAR = 3528;
        inline constexpr std::uint32_t ITEM_EGG = 10465;            // Egg of Hakkar (3528's StartItem)
        inline constexpr std::uint32_t ITEM_FILLED_EGG = 10662;     // Filled Egg of Hakkar (3528's objective)

        // One player at his death: the quest incomplete (QUEST_STATUS_INCOMPLETE), the empty egg in the bags and no
        // filled egg yet (a filled egg completes the quest, so a second one is never wanted).
        constexpr bool FillsEgg(bool questIncomplete, bool carriesEgg, bool carriesFilledEgg)
        {
            return questIncomplete && carriesEgg && !carriesFilledEgg;
        }

        // The catch-up (F-Q, Q-BATCH #4 A): a holder who was not on the map at his death (released to the graveyard,
        // logged out, or the quest taken later) is filled as he enters map 109 once the Avatar's slot is DONE (the
        // instance's OnPlayerEnter; the slot stays DONE through a restart). Never a player off this map: his
        // inventory belongs to another map's thread. FillsEgg still decides per player.
        constexpr bool CatchUpFill(bool avatarDone, bool onThisMap)
        {
            return avatarDone && onThisMap;
        }
    }
}

#endif
