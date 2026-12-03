/*
 * mod-dungeon-bosses, T1 world bosses W1: Azuregos (6109), the pure, host-testable part (no engine headers;
 * tests/world_bosses_azuregos_test.cpp). The spell ids of kSpellsAzuregos (215220-215289), the storm stalker of
 * kCreaturesAzuregos, the registry tags (the world-bosses-shapes drill's Azuregos block, BM WorldBossesDrillTags.h),
 * the text groups, the tuning (`namespace Tune`, handoff section 3.5 rule 22) and the rules a host test pins: the
 * rotating answer (never the same twice running), the attunement each answer sets, the cycle's clock (the Vacuum, the
 * landing, the answer, the storms, Chill, the Living Bombs, the Arcane Blast window), the Stolen Mana meter and its
 * Backlash threshold per player, Ascendant Magic, Arcane Charge, Brittle, Chill's growing slow, the picks' rules and
 * the beat rule (RB-17).
 *
 * Build spec: docs/dungeons/world-bosses-t1-rework.md "## Azuregos" (AZ1-AZ14, Build spec 289-314, rulings 13-25);
 * handoff section 3.7.1, section 3.5 rules 1-39 and the kick and dispel table, section 3.6, section 7 (all A: #8 the
 * kick lockout, #21 the spec radii, #22 the 0.20 donut, #25 Reflection with no dispel, #26 no Arcane immunity, #27
 * the defaults) and the section 10 rulings. Health per player is WorldBossesRework.h's (335,000): never restated.
 *
 * No stock code is mirrored here (the stock boss_azuregos.cpp stays registered and unused, section 7 #1 A).
 */

#ifndef MOD_DUNGEON_BOSSES_WORLD_BOSSES_AZUREGOS_LOGIC_H
#define MOD_DUNGEON_BOSSES_WORLD_BOSSES_AZUREGOS_LOGIC_H

#include "WorldBossesRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>

namespace WorldBossesAzuregos
{
    // Every spell of this WP sits in this slice (WorldBossesRework.h; ids.yaml reservation `world_bosses_t1`).
    inline constexpr WorldBossesRework::IdSlice kSpellSlice = WorldBossesRework::kSpellsAzuregos;
    inline constexpr WorldBossesRework::IdSlice kCreatureSlice = WorldBossesRework::kCreaturesAzuregos;

    // Declared in apps/dbc-tools source/npcs/world_bosses_t1/azuregos.py (same ids;
    // lib/test_world_bosses_t1_azuregos.py pins each name to its offset).
    enum AzuregosSpells : std::uint32_t
    {
        SPELL_VACUUM_BAR            = kSpellSlice.first + 0,    // AZ1: the 2 s bar (SV 965)
        SPELL_VACUUM_LANDING        = kSpellSlice.first + 1,    // AZ1: the landing flash a moved player casts (SV 9343)
        SPELL_FROST_BREATH_BAR      = kSpellSlice.first + 2,    // AZ2: the 3 s bar (SV 5940)
        SPELL_FROST_BREATH_SLOW     = kSpellSlice.first + 3,    // AZ2: -40% speed 6 s, the cone's rider and the tank's
        SPELL_BRITTLE               = kSpellSlice.first + 4,    // AZ12: 90 s, Frost Breath x2 (cap 75%) on the bearer
        SPELL_FLAME_NOVA_BAR        = kSpellSlice.first + 5,    // AZ3: the 3 s bar (SV 14908)
        SPELL_IMPLOSION_BAR         = kSpellSlice.first + 6,    // AZ4: the 3 s bar (SV 90853, the violet nova)
        SPELL_GLOW_FROST            = kSpellSlice.first + 7,    // the Frost attunement on him (SV 6589)
        SPELL_GLOW_FIRE             = kSpellSlice.first + 8,    // the Fire attunement (SV 90851)
        SPELL_GLOW_ARCANE           = kSpellSlice.first + 9,    // the Arcane attunement (SV 90852)
        SPELL_MANASTORM_LOOK        = kSpellSlice.first + 10,   // AZ5: the storm's ground (effect 27, SV 10386)
        SPELL_MANASTORM_TICK        = kSpellSlice.first + 11,   // AZ5: 10% a second, resolve copy (Frost)
        SPELL_STOLEN_MANA           = kSpellSlice.first + 12,   // AZ6: the meter's stacks on him
        SPELL_BACKLASH_BAR          = kSpellSlice.first + 13,   // AZ7: the 3 s bar (SV 8808)
        SPELL_BACKLASH_HIT          = kSpellSlice.first + 14,   // AZ7: 30% to everyone fighting him (Arcane)
        SPELL_REFLECTION            = kSpellSlice.first + 15,   // AZ7: a copy of 22067, 10 s, no dispel type (#25 A)
        SPELL_CHILL                 = kSpellSlice.first + 16,   // AZ8: Magic, a growing slow, 10 s
        SPELL_CHILL_FREEZE          = kSpellSlice.first + 17,   // AZ8: undispelled at 10 s: 2 s frozen and 25%
        SPELL_BOMB_FUSE             = kSpellSlice.first + 18,   // AZ9: the 6 s fuse on the carrier (SV 11840)
        SPELL_BOMB_BURST            = kSpellSlice.first + 19,   // AZ9: the bystanders' 40%, resolve copy (Fire)
        SPELL_ARCANE_BLAST          = kSpellSlice.first + 20,   // AZ10: 2 s, kickable, on the tank (Arcane)
        SPELL_ARCANE_CHARGE         = kSpellSlice.first + 21,   // AZ10: +25% to the next Blast a stack, 60 s
        SPELL_ASCENDANT_MAGIC       = kSpellSlice.first + 22,   // AZ11: +5% damage done a stack (one per Vacuum)
        SPELL_FROST_BREATH_HIT      = kSpellSlice.first + 23,   // AZ2: the raid's cone hit, resolve copy (Frost)
        SPELL_MARK_OF_FROST         = kSpellSlice.first + 24,   // AZ13: the lockout mark (15 min, lockout_mark)
        SPELL_AURA_OF_FROST         = kSpellSlice.first + 25,   // AZ13: the lockout effect, frozen 30 s
        SPELL_FLAME_NOVA_HIT        = kSpellSlice.first + 26,   // AZ3: resolve copy (Fire)
        SPELL_IMPLOSION_HIT         = kSpellSlice.first + 27,   // AZ4: resolve copy (Arcane)
        SPELL_FROST_BREATH_TANK     = kSpellSlice.first + 28,   // AZ2/AZ12: the tank's hit and Brittle's double
        SPELL_BOMB_CARRIER          = kSpellSlice.first + 29,   // AZ9: the carrier's own 25% (Fire)
        // kSpellSlice.first + 30 .. kSpellSlice.last (215250-215289): spare
    };
    std::uint32_t constexpr kSpellCount = 30;
    static_assert(kSpellSlice.Contains(SPELL_VACUUM_BAR) && kSpellSlice.Contains(SPELL_BOMB_CARRIER),
        "Azuregos's spells sit in the slice");
    static_assert(SPELL_MARK_OF_FROST == WorldBossesRework::kSuggestedMarkOfFrost
        && SPELL_AURA_OF_FROST == WorldBossesRework::kSuggestedAuraOfFrost, "the handoff's lockout pair (section 3.3)");

    // Stock spells used unchanged (AZ14; section 3.5 rule 15: never edited).
    std::uint32_t constexpr SPELL_CLEAVE = 19983;

    // The storm stalker (rule 28: the storms' registry owner and the effect-27 ground's caster), azuregos.py.
    std::uint32_t constexpr NPC_MANASTORM = kCreatureSlice.first + 0;   // 301305
    static_assert(kCreatureSlice.Contains(NPC_MANASTORM), "the stalker sits in the creature slice");

    // Registry tags: the world-bosses-shapes drill's Azuregos block (BM src/WorldBossesDrillTags.h, WP-G1); the boss
    // file static_asserts each against BossMechanics::Drill. Only the tags this file registers live (AZ1 Vacuum and
    // AZ10 Blast post nothing: no registry shape; their log lines carry SIM-K).
    enum AzuregosTags : std::uint32_t
    {
        TAG_FROST_BREATH = 11,      // AZ2 Cone(me, 120, 30), tank exempt
        TAG_FLAME_NOVA = 12,        // AZ3 Circle(me, 15)
        TAG_IMPLOSION = 13,         // AZ4 Donut(me, 10, 50)
        TAG_MANASTORM = 14,         // AZ5 8 yd lasting storms
        TAG_LIVING_BOMB = 15,       // AZ9 RunOut(10), never the current tank
    };

    // creature_text 6109: groups 0-2 stock (untouched), 3-6 new raid emotes (type 41, TextRange 2: section 7 #27 A).
    enum AzuregosTexts : std::uint8_t
    {
        SAY_VACUUM          = 0,    // "Come, little ones. Face me!" (stock, broadcast 9071)
        SAY_AGGRO           = 1,    // stock, broadcast 9072
        SAY_KILL            = 2,    // "Such is the price of curiosity." (stock, broadcast 9073)
        EMOTE_FROST_BREATH  = 3,    // "%s draws a breath of frost!"
        EMOTE_FLAME_NOVA    = 4,    // "%s burns with gathering flame!"
        EMOTE_IMPLOSION     = 5,    // "%s pulls the arcane inward!"
        EMOTE_BACKLASH      = 6,    // "%s unleashes the mana he has stolen!"
    };
    static_assert(EMOTE_FROST_BREATH == WorldBossesRework::kAzuregos.firstNewTextGroup, "new lines start at group 3");

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (SPEC Build spec AZ1-AZ14; rule 22: every percent a constant, every unruled number a named switch)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // AZ1 Arcane Vacuum: every 30 s, the first 30 s after the pull (ruling 23: nine Vacuums in a 4.5 min kill). A
        // 2 s bar, then every fighting player within 50 yd lands 3 to 8 yd from him (no threat change, ruling 14).
        std::uint32_t constexpr kFirstVacuumMs = 30000;
        std::uint32_t constexpr kVacuumEveryMs = 30000;
        std::uint32_t constexpr kVacuumBarMs = 2000;
        float constexpr kVacuumRadiusYd = 50.f;
        float constexpr kRingMinYd = 3.f;
        float constexpr kRingMaxYd = 8.f;
        std::uint32_t constexpr kRingTries = 12;            // ground-rule tries per player (no path check: cheap)
        // R-1 AZ N1: "within 50 yd" is measured from his center, as the registry shapes are (the grid search and
        // AnyPlayerInObjectRangeCheck add both combat reaches: his is 17, so they reach about 68 yd). RF-1 n6: on the
        // plane with a height band, as the shapes measure (BM Geo::Shape's default zTolerance, 6 yd).
        float constexpr kVacuumZBandYd = 6.f;

        // AZ2-AZ4 the answer: a 3 s bar 0.5 s after the landing; 50% (Ascendant Magic raises it).
        std::uint32_t constexpr kAnswerDelayMs = 500;
        std::uint32_t constexpr kAnswerBarMs = 3000;
        float constexpr kAnswerPct = 50.f;
        float constexpr kBreathAngleDeg = 120.f;
        float constexpr kBreathLengthYd = 30.f;
        float constexpr kNovaRadiusYd = 15.f;               // section 7 #21 A: the spec radii stand
        float constexpr kImplosionInnerYd = 10.f;           // section 7 #22 A: the 0.20 donut step draws its hole
        float constexpr kImplosionOuterYd = 50.f;
        std::uint32_t constexpr kBreathSlowPct = 40;
        std::uint32_t constexpr kBreathSlowMs = 6000;

        // AZ12 Brittle: on the tank Frost Breath hits; Frost Breath deals double to a bearer. User 13 B (re-rules
        // design batch 2): the design's 90 s, so a Frost answer 60 s after the last one (Frost lands at most every
        // other cycle) meets a Brittle tank that did not swap. Design batch 4 A: the doubled hit tops out at 75% of
        // the target's maximum health (ruling 5).
        std::uint32_t constexpr kBrittleMs = 90000;
        float constexpr kBrittleFactor = 2.f;
        float constexpr kBrittleCapPct = 75.f;

        // AZ5 Manastorm: 10 and 22 s after each Vacuum, 1 per 10 players on random fighting players' spots (any
        // player, section 7 #27 A), a 2 s marker, then 20 s at 8 yd: 10% a second and 4% of maximum mana a second.
        inline constexpr std::array<std::uint32_t, 2> kStormAfterVacuumMs{ { 10000, 22000 } };
        std::uint32_t constexpr kStormPerK = 10;
        std::uint32_t constexpr kStormMarkerMs = 2000;
        std::uint32_t constexpr kStormLifeMs = 20000;
        std::uint32_t constexpr kStormTickMs = 1000;
        float constexpr kStormRadiusYd = 8.f;
        float constexpr kStormZBandYd = 6.f;                // a player this far above or below the storm is not in it
        float constexpr kStormTickPct = 10.f;
        std::uint32_t constexpr kStormManaPct = 4;
        // The stalker outlives its zone by this much (the dynamic object's fade).
        std::uint32_t constexpr kStormStalkerSlackMs = 1000;
        // Design batch 6 A (R-1 AZ m3): a storm still live after the next landing is placed at least this far from his
        // center, so it covers neither the 3-8 yd landing ring nor the Implosion's 10 yd safe center (the +22 s wave;
        // the +10 s wave ends as the next landing happens). A Vacuum lands nobody within kStormRadiusYd plus the margin
        // of a live storm's center (he may have moved since the storm was placed).
        float constexpr kStormLandingMarginYd = 1.f;
        float constexpr kStormKeepOutYd = kImplosionInnerYd + kStormRadiusYd;
        std::uint32_t constexpr kStormLandingSlackMs = 500;     // a storm gone this soon after a landing is ignored
        static_assert(kStormKeepOutYd >= kRingMaxYd + kStormRadiusYd + kStormLandingMarginYd,
            "a kept-out storm clears the landing ring");

        // AZ6 Stolen Mana, counted in parts (a third of one, so 1 per 3 s is a whole number). Design batch 3 B: each
        // live storm feeds 1 Stolen Mana every 3 s (1 part a second; the spec's 1 per 4 s gave one Backlash a clean
        // kill), each fighting player inside a storm 1 Stolen Mana (3 parts) a second.
        std::uint32_t constexpr kPartsPerMana = 3;
        std::uint32_t constexpr kStormFeedPartsPerSec = 1;
        std::uint32_t constexpr kInsideFeedPartsPerSec = 3;
        // User 12 B: 4 per player (80 at 20; section 3.6 had 5), so a clean 270 s kill sees two Backlashes.
        std::uint32_t constexpr kStolenManaPerPlayer = 4;
        std::uint32_t constexpr kMaxShownStacks = 255;      // rule 23: the client counter caps at 255

        // AZ7 Backlash, then Reflection: a 3 s bar, 30% to everyone fighting him, then Reflection 10 s; the meter
        // empties at the hit. Design batch 5 A (R-1 AZ m2): never inside an Arcane Blast window, and never so late that
        // Reflection would still be up when the next window could open (BacklashFits).
        std::uint32_t constexpr kBacklashBarMs = 3000;
        float constexpr kBacklashPct = 30.f;
        std::uint32_t constexpr kReflectionMs = 10000;

        // AZ8 Chill (Frost): 8 s after the answer lands, 1 per 5 players (the tanks too, ruling 25); Magic; a slow that
        // grows each second (unruled: 10% growing 3% a second to 40% at 10 s, a named switch); not dispelled in 10 s:
        // frozen 2 s and 25%.
        std::uint32_t constexpr kChillAfterAnswerMs = 8000;
        std::uint32_t constexpr kChillPerK = 5;
        std::uint32_t constexpr kChillMs = 10000;
        std::uint32_t constexpr kChillSlowStartPct = 10;
        std::uint32_t constexpr kChillSlowPerSecPct = 3;
        std::uint32_t constexpr kChillSlowMaxPct = 40;
        std::uint32_t constexpr kChillFreezeMs = 2000;
        float constexpr kChillFreezePct = 25.f;

        // AZ9 Living Bomb (Fire): 8 and 18 s after the answer lands, 1 per 10 players, never the current tank (ruling
        // 25): a 6 s fuse, then a 10 yd burst: bystanders 40% and Weakened, the carrier 25%.
        inline constexpr std::array<std::uint32_t, 2> kBombAfterAnswerMs{ { 8000, 18000 } };
        std::uint32_t constexpr kBombPerK = 10;
        std::uint32_t constexpr kBombFuseMs = 6000;
        float constexpr kBombRadiusYd = 10.f;
        float constexpr kBombBystanderPct = 40.f;
        float constexpr kBombCarrierPct = 25.f;

        // AZ10 Arcane Blast (Arcane): from the answer's landing to the next Vacuum, 2 s casts on the current tank, 40%
        // of tank health. Kicked: the next starts 1 s later (cast with a trigger flag, so the school lockout never
        // holds him, section 7 #8 A). Landed: the next starts 1 s later too (about 8 casts a window, the spec's count;
        // a named switch). A Blast that would end after the Vacuum is not started.
        std::uint32_t constexpr kBlastCastMs = 2000;
        std::uint32_t constexpr kBlastRestartMs = 1000;
        std::uint32_t constexpr kBlastGapAfterLandMs = 1000;
        float constexpr kBlastTankPct = 40.f;
        float constexpr kChargeBonusPct = 25.f;             // a stack, additive (section 7 #27 A)
        std::uint32_t constexpr kChargeMs = 60000;          // refreshed by each landed Blast; all fall off after it
        std::uint32_t constexpr kBlastKickPriority = 3;

        // AZ11 Ascendant Magic: +5% damage per Vacuum for the rest of the fight, no cap (ruling 23).
        float constexpr kAscendantPctPerVacuum = 5.f;
        // Section 7 #27 A: Arcane Charge and Ascendant Magic add up on a Blast (1 + 0.25 c + 0.05 v), not multiply.
        bool constexpr kBlastBonusesAdd = true;

        // AZ14 Cleave (stock 19983): every 7 s on his victim, retried 1 s later while a bar or a Blast is up.
        std::uint32_t constexpr kCleaveEveryMs = 7000;

        // Rule 14: a refused bar or cast retries 1 s later.
        std::uint32_t constexpr kRetryMs = 1000;
        // AZ13: the lockout effect (Aura of Frost copy) lasts 30 s (ruling 21); the frame scans and swaps it.
        std::uint32_t constexpr kAuraOfFrostMs = 30000;
        // A fight's player auras are stripped within this of the pull point at its end (section 3.7.1 notes).
        float constexpr kStripRadiusYd = 100.f;
        // The stock kill yell at most once in this long (a wipe of 40 is one line, not 40).
        std::uint32_t constexpr kKillYellCooldownMs = 10000;

        // R-1 AZ m4, HANDOFF section 3.10: the shipped ground discs, creature displays a passive stalker (301305) wears
        // at scale radius / 4.8 yd (_visuals.py AZ_DISC_FIRE, AZ_DISC_ARCANE, AZ_STORM_DISC; the DT test pins them).
        std::uint32_t constexpr kDiscFireDisplay = 90874;       // under the Flame Nova for its 3 s bar (15 yd)
        std::uint32_t constexpr kDiscArcaneDisplay = 90871;     // the Implosion's safe center for its 3 s bar (10 yd)
        std::uint32_t constexpr kDiscFrostDisplay = 90831;      // under each storm, its marker and life (8 yd)
        float constexpr kDiscYdPerScale = 4.8f;

        // The descriptor (SPEC "Bots").
        std::uint8_t constexpr kChillDispelPriority = 2;
        std::uint32_t constexpr kChillDispelDeadlineMs = 4000;  // urgent with 4 s left
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The rotating answer and its attunement (AZ1-AZ4, ruling 18, library L64)
    // ----------------------------------------------------------------------------------------------------------------
    enum class Answer : std::uint8_t
    {
        Frost,      // Frost Breath, then the Frost attunement (Chill)
        Fire,       // Flame Nova, then the Fire attunement (Living Bomb)
        Arcane,     // Arcane Implosion, then the Arcane attunement (Arcane Blast)
    };
    std::uint32_t constexpr kAnswerCount = 3;

    inline char const* AnswerName(Answer a)
    {
        switch (a)
        {
            case Answer::Frost: return "frost";
            case Answer::Fire: return "fire";
            case Answer::Arcane: return "arcane";
        }
        return "?";
    }

    inline std::optional<Answer> AnswerByName(char const* name)
    {
        for (std::uint32_t i = 0; i < kAnswerCount; ++i)
        {
            Answer const a = static_cast<Answer>(i);
            char const* n = AnswerName(a);
            std::uint32_t k = 0;
            while (n[k] && name[k] && n[k] == name[k])
                ++k;
            if (!n[k] && !name[k])
                return a;
        }
        return std::nullopt;
    }

    struct AnswerLook
    {
        std::uint32_t bar;
        std::uint32_t hit;
        std::uint32_t glow;
        std::uint8_t emote;
        std::uint32_t tag;
    };

    constexpr AnswerLook LookOf(Answer a)
    {
        switch (a)
        {
            case Answer::Frost:
                return { SPELL_FROST_BREATH_BAR, SPELL_FROST_BREATH_HIT, SPELL_GLOW_FROST, EMOTE_FROST_BREATH,
                    TAG_FROST_BREATH };
            case Answer::Fire:
                return { SPELL_FLAME_NOVA_BAR, SPELL_FLAME_NOVA_HIT, SPELL_GLOW_FIRE, EMOTE_FLAME_NOVA,
                    TAG_FLAME_NOVA };
            case Answer::Arcane:
                return { SPELL_IMPLOSION_BAR, SPELL_IMPLOSION_HIT, SPELL_GLOW_ARCANE, EMOTE_IMPLOSION, TAG_IMPLOSION };
        }
        return { 0, 0, 0, 0, 0 };
    }

    inline constexpr std::array<std::uint32_t, 3> kGlows{ { SPELL_GLOW_FROST, SPELL_GLOW_FIRE, SPELL_GLOW_ARCANE } };

    // Never the same answer twice running: the first is any of three; after that one of the other two with equal
    // chance. `rng(n)` returns [0, n).
    class AnswerPicker
    {
    public:
        template <class Rng>
        Answer Next(Rng&& rng)
        {
            Answer pick;
            if (!_last)
                pick = static_cast<Answer>(Clamp(rng(kAnswerCount), kAnswerCount));
            else
            {
                std::uint32_t const skip = static_cast<std::uint32_t>(*_last);
                std::uint32_t const k = Clamp(rng(kAnswerCount - 1), kAnswerCount - 1);
                pick = static_cast<Answer>(k >= skip ? k + 1 : k);
            }
            _last = pick;
            return pick;
        }

        // `.wbtest mech azuregos <answer>`: forces the next one. Refused (false) when it repeats the last.
        bool Force(Answer a)
        {
            if (_last && *_last == a)
                return false;
            _last = a;
            return true;
        }

        std::optional<Answer> Last() const { return _last; }
        void Reset() { _last.reset(); }

    private:
        static std::uint32_t Clamp(std::uint32_t v, std::uint32_t n) { return v < n ? v : n - 1; }

        std::optional<Answer> _last;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // The cycle's clock: absolute fight times from a Vacuum's start
    // ----------------------------------------------------------------------------------------------------------------
    struct Cycle
    {
        std::uint32_t vacuumAt = 0;     // the bar starts
        std::uint32_t landingAt = 0;    // the teleport
        std::uint32_t answerAt = 0;     // the answer's bar starts (glow, emote, the registry shape)
        std::uint32_t resolveAt = 0;    // the answer lands
        std::array<std::uint32_t, 2> stormAt{};
        std::uint32_t chillAt = 0;      // Frost only
        std::array<std::uint32_t, 2> bombAt{};  // Fire only
        std::uint32_t nextVacuumAt = 0;
    };

    constexpr Cycle CycleFrom(std::uint32_t vacuumAt)
    {
        Cycle c;
        c.vacuumAt = vacuumAt;
        c.landingAt = vacuumAt + Tune::kVacuumBarMs;
        c.answerAt = c.landingAt + Tune::kAnswerDelayMs;
        c.resolveAt = c.answerAt + Tune::kAnswerBarMs;
        for (std::size_t i = 0; i < c.stormAt.size(); ++i)
            c.stormAt[i] = vacuumAt + Tune::kStormAfterVacuumMs[i];
        c.chillAt = c.resolveAt + Tune::kChillAfterAnswerMs;
        for (std::size_t i = 0; i < c.bombAt.size(); ++i)
            c.bombAt[i] = c.resolveAt + Tune::kBombAfterAnswerMs[i];
        c.nextVacuumAt = vacuumAt + Tune::kVacuumEveryMs;
        return c;
    }

    // RB-17: a beat that fired late (a bar in the way) never starves the next: the next is due + period, but at least
    // half a period from now.
    constexpr std::uint32_t NextBeat(std::uint32_t due, std::uint32_t now, std::uint32_t period)
    {
        return std::max(due + period, now + period / 2);
    }

    // AZ10: a Blast may start at `now` only when it ends before the next Vacuum's bar.
    constexpr bool BlastFits(std::uint32_t now, std::uint32_t nextVacuumAt)
    {
        return now + Tune::kBlastCastMs <= nextVacuumAt;
    }

    // When the next answer's Arcane Blast window would open (the next answer lands), from the next Vacuum's start.
    constexpr std::uint32_t NextWindowOpensAt(std::uint32_t nextVacuumAt)
    {
        return nextVacuumAt + Tune::kVacuumBarMs + Tune::kAnswerDelayMs + Tune::kAnswerBarMs;
    }

    // AZ7: a Backlash bar may start at `now` only when it ends before the next Vacuum's bar (else it waits for the
    // window after the next answer). Design batch 5 A: never inside an Arcane Blast window (`blastWindow`), and when
    // the next answer may be Arcane (`arcaneNext`: this cycle's answer was not), Reflection must be gone when that
    // window opens, so Reflection never bounces a kick of a Blast.
    constexpr bool BacklashFits(std::uint32_t now, std::uint32_t nextVacuumAt, bool blastWindow, bool arcaneNext)
    {
        if (blastWindow || now + Tune::kBacklashBarMs > nextVacuumAt)
            return false;
        return !arcaneNext || now + Tune::kBacklashBarMs + Tune::kReflectionMs <= NextWindowOpensAt(nextVacuumAt);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Damage (percent of the reference row; section 3.6)
    // ----------------------------------------------------------------------------------------------------------------

    // AZ11: his damage factor after `vacuums` Vacuums (+5% each, no cap, additive).
    constexpr float AscendantFactor(std::uint32_t vacuums)
    {
        return 1.f + Tune::kAscendantPctPerVacuum * float(vacuums) / 100.f;
    }

    constexpr float Scaled(float pct, std::uint32_t vacuums)
    {
        return pct * AscendantFactor(vacuums);
    }

    // AZ10: a Blast's percent of tank health with `charges` Arcane Charges after `vacuums` Vacuums.
    constexpr float BlastPct(std::uint32_t charges, std::uint32_t vacuums)
    {
        float const charge = Tune::kChargeBonusPct * float(charges) / 100.f;
        float const ascend = Tune::kAscendantPctPerVacuum * float(vacuums) / 100.f;
        if (Tune::kBlastBonusesAdd)
            return Tune::kBlastTankPct * (1.f + charge + ascend);
        return Tune::kBlastTankPct * (1.f + charge) * (1.f + ascend);
    }

    // AZ12 + design batch 4 A: Frost Breath doubled on a Brittle bearer, capped at 75% (the whole doubled hit).
    constexpr float BrittleDoubledPct(std::uint32_t vacuums)
    {
        return std::min(Scaled(Tune::kAnswerPct, vacuums) * Tune::kBrittleFactor, Tune::kBrittleCapPct);
    }

    // AZ2 + AZ12: the tank's Frost Breath (tank row), doubled on a Brittle bearer up to the cap.
    constexpr float FrostBreathTankPct(bool brittle, std::uint32_t vacuums)
    {
        return brittle ? BrittleDoubledPct(vacuums) : Scaled(Tune::kAnswerPct, vacuums);
    }

    // AZ12 on the raid: a Brittle player the cone hit takes the rest of the doubled hit on top of the cone's own (0
    // once Ascendant Magic lifts the cone itself to the cap).
    constexpr float BrittleExtraPct(std::uint32_t vacuums)
    {
        return std::max(0.f, BrittleDoubledPct(vacuums) - Scaled(Tune::kAnswerPct, vacuums));
    }

    // The damage cap of a Brittle double on a target with `maxHealth`, given `alreadyDealt` of the same breath (the
    // cone's own hit on a raid player; 0 for the tank's single hit): 75% of maximum health in all (design batch 4 A).
    constexpr float BrittleCapDamage(float maxHealth, float alreadyDealt)
    {
        return std::max(0.f, maxHealth * Tune::kBrittleCapPct / 100.f - alreadyDealt);
    }

    // AZ8: Chill's slow (percent) after `elapsedMs` on the target.
    constexpr std::uint32_t ChillSlowPct(std::uint32_t elapsedMs)
    {
        std::uint32_t const grown = Tune::kChillSlowStartPct + Tune::kChillSlowPerSecPct * (elapsedMs / 1000);
        return std::min(grown, Tune::kChillSlowMaxPct);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // AZ6 Stolen Mana and AZ7's threshold
    // ----------------------------------------------------------------------------------------------------------------

    // 4 Stolen Mana per player of the clamped held count (80 at 20; user 12 B).
    constexpr std::uint32_t BacklashThreshold(std::uint32_t clampedCount)
    {
        return Tune::kStolenManaPerPlayer * clampedCount;
    }

    class StolenMana
    {
    public:
        // One second of feed: `liveStorms` storms past their marker, `inside` fighting players inside one (a player
        // in two storms counts twice: each storm feeds on its own).
        void Feed(std::uint32_t liveStorms, std::uint32_t inside)
        {
            _parts += liveStorms * Tune::kStormFeedPartsPerSec + inside * Tune::kInsideFeedPartsPerSec;
        }

        std::uint32_t Mana() const { return _parts / Tune::kPartsPerMana; }
        std::uint32_t Parts() const { return _parts; }
        // The stacks shown on him (rule 23).
        std::uint32_t Shown() const { return std::min(Mana(), Tune::kMaxShownStacks); }
        bool Full(std::uint32_t clampedCount) const { return Mana() >= BacklashThreshold(clampedCount); }
        void Empty() { _parts = 0; }
        // `.wbtest mech azuregos backlash`: fill to the threshold now.
        void Fill(std::uint32_t clampedCount) { _parts = BacklashThreshold(clampedCount) * Tune::kPartsPerMana; }

    private:
        std::uint32_t _parts = 0;
    };

    // Seconds of clean play to a full meter at `clampedCount` with `liveStorms` storms up on average and nobody inside
    // (the Backlash itself may wait for a Vacuum or an Arcane window: BacklashFits).
    constexpr float CleanSecondsToBacklash(std::uint32_t clampedCount, float liveStorms)
    {
        return float(BacklashThreshold(clampedCount) * Tune::kPartsPerMana)
            / (liveStorms * float(Tune::kStormFeedPartsPerSec));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Storms against the landing ring and the Implosion's safe center (design batch 6 A)
    // ----------------------------------------------------------------------------------------------------------------
    struct Point2
    {
        float x = 0.f;
        float y = 0.f;
    };

    // A storm summoned at `now` is still live after the next landing (plus the slack): it must be kept out.
    constexpr bool StormOutlivesLanding(std::uint32_t now, std::uint32_t nextVacuumAt)
    {
        return now + Tune::kStormMarkerMs + Tune::kStormLifeMs
            > nextVacuumAt + Tune::kVacuumBarMs + Tune::kStormLandingSlackMs;
    }

    // `spot` pushed out along his bearing to it to at least `minYd` from his center (c); `bearing` (radians) when the
    // spot is on his center. A spot already that far is returned as it is.
    inline Point2 KeepOut(Point2 c, Point2 spot, float minYd, float bearing)
    {
        float const dx = spot.x - c.x;
        float const dy = spot.y - c.y;
        float const d = std::sqrt(dx * dx + dy * dy);
        if (d >= minYd)
            return spot;
        if (d < 0.01f)
            return { c.x + minYd * std::cos(bearing), c.y + minYd * std::sin(bearing) };
        return { c.x + dx * minYd / d, c.y + dy * minYd / d };
    }

    // A landing cell is clear of every live storm (2D: its radius plus the margin).
    template <class Storms>
    bool ClearOfStorms(float x, float y, Storms const& storms)
    {
        float const r = Tune::kStormRadiusYd + Tune::kStormLandingMarginYd;
        for (Point2 const& s : storms)
            if ((x - s.x) * (x - s.x) + (y - s.y) * (y - s.y) <= r * r)
                return false;
        return true;
    }

    // R-1 AZ N1: the Vacuum's reach is his center's distance, never the edge-to-edge one. RF-1 n6: on the plane
    // (`centerDist2dYd`), within the height band (`dz`, the player's z minus his), as the registry shapes draw it.
    constexpr bool InVacuumReach(float centerDist2dYd, float dz)
    {
        return centerDist2dYd <= Tune::kVacuumRadiusYd && dz <= Tune::kVacuumZBandYd && dz >= -Tune::kVacuumZBandYd;
    }

    // HANDOFF section 3.10: a disc's creature scale for a radius.
    constexpr float DiscScale(float radiusYd)
    {
        return radiusYd / Tune::kDiscYdPerScale;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Picks (the engine feeds the threat list; section 3.5 rules 12, 16)
    // ----------------------------------------------------------------------------------------------------------------
    struct PickInfo
    {
        bool currentTank = false;   // his victim now
        bool carrying = false;      // already carries this mechanic's aura (a fuse, Chill)
    };

    // AZ9: never the current tank (ruling 25), never a player already carrying a fuse. Walks its carrier up to 10 yd
    // (RB-22): the tank is excluded so the melee are never pushed off him.
    constexpr bool BombEligible(PickInfo const& p)
    {
        return !p.currentTank && !p.carrying;
    }

    // AZ8: any fighting player, the tanks included (ruling 25), not one already chilled.
    constexpr bool ChillEligible(PickInfo const& p)
    {
        return !p.carrying;
    }
}

#endif
