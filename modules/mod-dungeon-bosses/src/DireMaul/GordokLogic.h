/*
 * mod-dungeon-bosses, Dire Maul D15: King Gordok (11501) with Cho'Rush the Observer (14324), "The Tag Team", pure half
 * (no engine headers; tests/dire_maul_gordok_test.cpp). Build spec docs/dungeons/dire-maul-3-north.md "King Gordok"
 * (KG1-KG13 and the hard mode rows HM1-HM16, Build spec 1640-1710), the favor frame (north doc 45-84), hub rulings
 * 92-111 and 116; handoff .agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md section 3.5 D15 / D15H digests,
 * 3.6, 3.7, 3.8, 3.9 row 15 (G1-N's tags), section 7 #8, #17, #26 and section 10. The hard mode package's contract is
 * GordokFight.h (it includes this file: the King's move ids, the text groups and the circle are shared with D15H).
 *
 * What lives here: the spell ids (inside DireMaulRework::kSpellsGordok; apps/dbc-tools source/npcs/dire_maul/
 * king_gordok.py declares the same ids), the creatures (D15's 301730-301734 of the shared 301730-301749; D15H takes
 * 301735 and up), the text groups of 11501 and 14324, G1-N's drill tags, every percent and timer (`namespace Tune`,
 * rule 24), Cho'Rush's forms and the heroic pairs, the tag team's beats, the King's move rotation, the Royal Whirl's
 * facings, the King's damage multiplier and the challenge circle.
 *
 * Frame: +x north, +y west (WoW's own). The King's hall is the ring with the columns, about 56 yd round (824, 484); the
 * hard mode's challenge circle is 35 yd round (832.5, 483.0) (section 7 #26 A: shifted 3.5 yd west of the spec's
 * (836, 483) so the trough at (872.8, 490.0) stays outside it).
 */

#ifndef MOD_DUNGEON_BOSSES_DIRE_MAUL_GORDOK_LOGIC_H
#define MOD_DUNGEON_BOSSES_DIRE_MAUL_GORDOK_LOGIC_H

#include "DireMaulRework.h"
#include "DungeonKitMath.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace DireMaulGordok
{
    using DireMaulRework::IdSlice;
    using DungeonKit::Vec2;

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (218270-218304; king_gordok.py). 218305-218339 spare. D15H's slice is 218340-218459.
    // ----------------------------------------------------------------------------------------------------------------
    IdSlice constexpr kSpellSlice = DireMaulRework::kSpellsGordok;

    enum GordokSpells : std::uint32_t
    {
        SPELL_TEAMWORK          = 218270,   // KG1 the bar's mirror on him (a stack a point; the Energy bar shows it)
        SPELL_CHARGE_MARK       = 218271,   // KG2 / HM3 the 2 s mark on the charged player (SV 90903)
        SPELL_CHARGE_HIT        = 218272,   // KG2 / HM2 / HM3 / KG9 / KG10 a charge lane's hit (resolve copy, Physical)
        SPELL_CHARGE_LOOK       = 218273,   // the charge on him (SV 4259)
        SPELL_STOMP_BAR         = 218274,   // KG3 / HM2 the 3 s War Stomp bar (not kickable)
        SPELL_STOMP_HIT         = 218275,   // KG3 / KG8 / HM2 / HM9 a stomp's hit (resolve copy, Physical)
        SPELL_STOMP_LOOK        = 218276,   // the stomp on him (SV 8083; never 4304 / 2355)
        SPELL_LEAP_LOOK         = 218277,   // KG8 / HM9 the leap on him (SV 12500)
        SPELL_SETUP_TOTEM       = 218278,   // KG5 Cho'Rush's 2 s Lightning Totem cast (kickable, Nature)
        SPELL_SETUP_FLAMESTRIKE = 218279,   // KG6 Cho'Rush's 2 s Flamestrike cast (kickable, Fire)
        SPELL_SETUP_PAIN        = 218280,   // KG7 Cho'Rush's 2 s Shadow Word: Pain cast (kickable, Shadow)
        SPELL_FLAMESTRIKE_HIT   = 218281,   // KG6 / KG9 a 6 yd Flamestrike's hit (resolve copy, Fire)
        SPELL_PATCH_BURN        = 218282,   // KG6 the burning patch's tick (resolve copy, Fire)
        SPELL_PATCH_LOOK        = 218283,   // KG6 the patch's fire on its stalker (SV 90900)
        SPELL_PAIN              = 218284,   // KG7 Shadow Word: Pain (Magic; refflat periodic, 15% / 20% every 3 s)
        SPELL_TOTEM_ZAP         = 218285,   // KG5 the totem's zap on the nearest player (script hit, Nature; SV 36)
        SPELL_TOTEM_LAND_LOOK   = 218286,   // KG8 the totem's landing (SV 12200)
        SPELL_TOTEM_HIT         = 218287,   // KG8 a totem's 8 yd circle (resolve copy, Nature)
        SPELL_EXPLOSION_HIT     = 218288,   // KG9 a patch's 10 yd Arcane Explosion (resolve copy, Arcane)
        SPELL_EXPLOSION_LOOK    = 218289,   // KG9 the explosion on the patch's stalker (SV 965)
        SPELL_CLEAVE_HIT        = 218290,   // KG10 the Cleave cone behind the charged player (resolve copy, Physical)
        SPELL_REND              = 218291,   // KG10 Rend (bleed; refflat periodic 4% / 6% a second, 10 s; 2 stacks)
        SPELL_PAIN_BURST_HIT    = 218292,   // KG10 a Pained player's 8 yd burst (resolve copy, Shadow)
        SPELL_SPARE_MARK        = 218293,   // KG10 the beat's charged player (the beat's shapes spare them)
        SPELL_BLOODLUST         = 218294,   // KG12 on the King: attack speed (the script's value), 15 s, Magic
        SPELL_KNOCKOUT          = 218295,   // KG13 Cho'Rush knocked out 15 s (stunned, SV 149)
        SPELL_ANGER             = 218296,   // KG13 / HM16 the King's damage done (the script's value; SV 90554)
        SPELL_BEAT_STRUCK       = 218297,   // KG8-KG11 a hidden 0.5 s marker: one hit a player a beat
        SPELL_TAG_THUNDER       = 218298,   // KG8 the 4 s tag team bar (Thunder Stomp)
        SPELL_TAG_PATH          = 218299,   // KG9 the 4 s tag team bar (Burning Path)
        SPELL_TAG_SPARED        = 218300,   // KG10 the 4 s tag team bar (No One Spared)
        SPELL_AFTERSHOCK_HIT    = 218301,   // HM4 the 10-35 yd donut's hit (resolve copy, Physical)
        SPELL_WHIRL_BAR         = 218302,   // HM5 the 2 s Royal Whirl bar (not kickable; SV 8377)
        SPELL_WHIRL_HIT         = 218303,   // HM5 a Royal Whirl cone's hit (resolve copy, Physical)
        SPELL_FLAMESTRIKE_LOOK  = 218304,   // KG6 / KG9 a Flamestrike landing on its look stalker (SV 10383)
    };
    std::uint32_t constexpr kSpellCount = 35;
    std::uint32_t constexpr kSpellLast = SPELL_FLAMESTRIKE_LOOK;

    // Stock spells cast as they are (never edited): Mortal Strike (KG4, on the tank).
    std::uint32_t constexpr SPELL_MORTAL_STRIKE_STOCK = 15708;

    // ----------------------------------------------------------------------------------------------------------------
    // Creatures (D15's 301730-301734; king_gordok.py). 301735-301749 are D15H's (the round 3 Reaver copy, the circle).
    // ----------------------------------------------------------------------------------------------------------------
    enum GordokCreatures : std::uint32_t
    {
        NPC_LIGHTNING_TOTEM     = 301730,   // KG5 the totem (3,000 / 5,000; kill order 2)
        NPC_FLAME_PATCH         = 301731,   // KG6 the patch's stalker (wears SPELL_PATCH_LOOK; the zone is the King's)
        NPC_LOOK_STALKER        = 301732,   // a spot look (the tag team's Flamestrikes)
    };
    std::uint32_t constexpr kCreatureFirst = 301730;
    std::uint32_t constexpr kCreatureLast = 301734;     // D15's end of the shared block
    std::uint32_t constexpr kCreatureHardModeFirst = 301735;

    // ----------------------------------------------------------------------------------------------------------------
    // Forms (KG5-KG7, KG11)
    // ----------------------------------------------------------------------------------------------------------------
    enum class Form : std::uint8_t
    {
        Shaman = 0,     // Lightning Totem; Thunder Stomp
        Mage = 1,       // Flamestrike; Burning Path
        Priest = 2,     // Shadow Word: Pain; No One Spared
    };
    std::uint32_t constexpr kFormCount = 3;

    inline std::array<char const*, kFormCount> constexpr kFormNames{ { "shaman", "mage", "priest" } };
    inline std::array<char const*, kFormCount> constexpr kTagTeamNames{ { "thunder-stomp", "burning-path",
        "no-one-spared" } };
    // _visuals.py DISPLAY_CHORUSH_SHAMAN / _MAGE / _PRIEST.
    inline std::array<std::uint32_t, kFormCount> constexpr kFormDisplays{ { 11562, 11537, 11532 } };
    // Cho'Rush's stock creature_equip_template 14324 rows (1 mage, 2 priest, 3 shaman: the stock phases 1, 2, 3).
    inline std::array<std::uint8_t, kFormCount> constexpr kFormEquipment{ { 3, 1, 2 } };
    inline std::array<std::uint32_t, kFormCount> constexpr kFormSetUps{ { SPELL_SETUP_TOTEM, SPELL_SETUP_FLAMESTRIKE,
        SPELL_SETUP_PAIN } };
    inline std::array<std::uint32_t, kFormCount> constexpr kFormTagBars{ { SPELL_TAG_THUNDER, SPELL_TAG_PATH,
        SPELL_TAG_SPARED } };

    constexpr std::size_t Index(Form f)
    {
        return std::size_t(f);
    }

    constexpr Form FormAt(std::uint32_t i)
    {
        return Form(i % kFormCount);
    }

    // Normal: the forms turn Shaman, Mage, Priest, from a random start (the stock random form).
    constexpr Form NextForm(Form f)
    {
        return FormAt(std::uint32_t(f) + 1);
    }

    // Heroic (KG11, hub ruling 98): the pairs Shaman and Mage, Mage and Priest, Priest and Shaman, from a random start;
    // pair p is (FormAt(p), FormAt(p + 1)). Set-up casts alternate between the two (the first form first).
    struct FormPair
    {
        Form first;
        Form second;
    };

    constexpr FormPair PairAt(std::uint32_t p)
    {
        return { FormAt(p), FormAt(p + 1) };
    }

    // The set-up cast's form: normal the form; heroic the pair's forms in turn (n counts the casts of this pair).
    constexpr Form SetUpForm(bool heroic, Form form, std::uint32_t pairIndex, std::uint32_t n)
    {
        if (!heroic)
            return form;
        FormPair const pair = PairAt(pairIndex);
        return n % 2 ? pair.second : pair.first;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Texts (creature_text; rule 33: 0-based; group 0 of each is stock)
    // ----------------------------------------------------------------------------------------------------------------
    enum KingTexts : std::uint8_t
    {
        SAY_KING_AGGRO          = 0,    // stock: "You no challenge me, scrubs! ..."
        YELL_KING_THUNDER       = 1,    // "Cho'Rush! Da thunder!"
        YELL_KING_PATH          = 2,    // "Light da way!"
        YELL_KING_SPARED        = 3,    // "I pick ALL of dem!"
        YELL_KING_GET_UP        = 4,    // KG13 "Get up! Kings not fight alone!"
        YELL_KING_LEARN         = 5,    // HM "I learn dat one from you!" (GainMove)
        EMOTE_KING_TAG_TEAM     = 6,    // the tag team's boss emote
        YELL_KING_SUDDEN        = 7,    // HM16 the sudden death yell (unruled line; D15H's to say)
    };

    enum ChoRushTexts : std::uint8_t
    {
        SAY_CHORUSH_KING_DEAD   = 0,    // stock: "The king is dead - OH NOES! Summon Mizzle da Crafty! ..."
        YELL_CHORUSH_THUNDER    = 1,    // "Yes, my king!"
        YELL_CHORUSH_PATH       = 2,    // "Fire! Fire everywhere, my king!"
        YELL_CHORUSH_SPARED     = 3,    // "Dat one, my king! And dat one!"
        YELL_CHORUSH_LONG_LIVE  = 4,    // KG12 "Long live da king!"
        YELL_CHORUSH_COURT      = 5,    // HM pull "Da court is watching! No help from Cho'Rush. Fight fair, my king!"
        YELL_CHORUSH_ROUND_1    = 6,    // "Round one! Da Door and da Chase!"
        YELL_CHORUSH_ROUND_2    = 7,    // "Round two! Da Traps and da Drinks!"
        YELL_CHORUSH_ROUND_3    = 8,    // "Round three! Da Orders!"
        YELL_CHORUSH_ROUND_LAST = 9,    // "Last round! Da Whole Court!"
        YELL_CHORUSH_CHEATING   = 10,   // HM1 "Out of da circle! Dat is cheating!"
    };

    // The tag team's two yells by form: who speaks first (KG8-KG10 Lines). No One Spared: Cho'Rush first.
    constexpr bool ChoRushYellsFirst(Form f)
    {
        return f == Form::Priest;
    }

    inline std::array<std::uint8_t, kFormCount> constexpr kKingTagYells{ { YELL_KING_THUNDER, YELL_KING_PATH,
        YELL_KING_SPARED } };
    inline std::array<std::uint8_t, kFormCount> constexpr kChoRushTagYells{ { YELL_CHORUSH_THUNDER, YELL_CHORUSH_PATH,
        YELL_CHORUSH_SPARED } };

    // ----------------------------------------------------------------------------------------------------------------
    // Drill tags: G1-N's `dire-maul-north-shapes` row 15 and the Da Court block (BM src/MechanicDrill.h kDmnTag*,
    // STAGE-G1-N-REPORT.md). D15's live-only 614 and 615 are unused (free); 637-639 are D15H's.
    // ----------------------------------------------------------------------------------------------------------------
    std::uint32_t constexpr TAG_CHARGE = 600;           // kDmnTagCharge: KG2 the 6 yd lane to a marked player
    std::uint32_t constexpr TAG_WAR_STOMP = 601;        // kDmnTagWarStomp: KG3 10 yd on him
    std::uint32_t constexpr TAG_FLAMESTRIKE = 602;      // kDmnTagFlamestrike: KG6 6 yd under a random player
    std::uint32_t constexpr TAG_FLAME_PATCH = 603;      // kDmnTagFlamePatch: KG6 the lasting patch
    std::uint32_t constexpr TAG_TOTEM = 604;            // kDmnTagTotem: KG8 8 yd round each totem on a stomp beat
    std::uint32_t constexpr TAG_THUNDER_STOMP = 605;    // kDmnTagThunderStomp: KG8 10 yd where the beat's player stood
    std::uint32_t constexpr TAG_BURNING_PATH = 606;     // kDmnTagBurningPath: KG9 the 6 yd lane at the beat's player
    std::uint32_t constexpr TAG_PATH_FLAME = 607;       // kDmnTagPathFlame: KG9 6 yd under every player each beat
    std::uint32_t constexpr TAG_PATCH_BURST = 608;      // kDmnTagPatchBurst: KG9 10 yd round a patch, alternate beats
    std::uint32_t constexpr TAG_SPARE_CHARGE = 609;     // kDmnTagSpareCharge: KG10 the lane to the beat's player
    std::uint32_t constexpr TAG_SPARE_CLEAVE = 610;     // kDmnTagSpareCleave: KG10 the Cleave cone (live only)
    std::uint32_t constexpr TAG_PAIN_BURST = 611;       // kDmnTagPainBurst: KG10 a Pained player's 8 yd RunOut
    std::uint32_t constexpr TAG_TAG_SPREAD = 612;       // kDmnTagTagSpread: F73 the tag team's Spread (pct 0)
    std::uint32_t constexpr TAG_SET_UP = 613;           // kDmnTagSetUp: KG5-KG7 a set-up cast nobody kicked
    std::uint32_t constexpr TAG_TRIPLE_CHARGE = 617;    // kDmnTagTripleCharge: HM3 Triple Charge lanes
    std::uint32_t constexpr TAG_AFTERSHOCK = 618;       // kDmnTagAftershock: HM4 the donut
    std::uint32_t constexpr TAG_ROYAL_WHIRL = 619;      // kDmnTagRoyalWhirl: HM5 the four cones
    std::uint32_t constexpr TAG_KING_LEAP = 623;        // kDmnTagKingLeap: HM9 the leap Stomp and his own HM Stomp

    // ----------------------------------------------------------------------------------------------------------------
    // The King's moves (GordokFight::KingMove ids; D15's rotation uses the same)
    // ----------------------------------------------------------------------------------------------------------------
    enum KingMoveId : std::uint32_t
    {
        KING_MOVE_CHARGE        = 0,    // KG2 / HM2: a 2 s mark, then the 6 yd lane (targets[0], else a random player)
        KING_MOVE_STOMP         = 1,    // KG3 / HM2: the 3 s bar, 10 yd on him (+ Aftershock once gained)
        KING_MOVE_TRIPLE_CHARGE = 2,    // HM3: three lanes at three players (targets, else random), 1 s apart
        KING_MOVE_AFTERSHOCK    = 3,    // HM4: the 10-35 yd donut on him alone, 2 s
        KING_MOVE_ROYAL_WHIRL   = 4,    // HM5: the 2 s bar, then four cones turning, 1.5 s a step
        KING_MOVE_LEAP_STOMP    = 5,    // HM9: a leap to targets[0] (else a random player), 10 yd where they stood, 2 s
        KING_MOVE_STOMP_LOOK    = 6,    // his stomp pose and dust only, no shape (the Door's full Stomp is Mol'dar's)
        KING_MOVE_COUNT         = 7,
    };

    inline std::array<char const*, KING_MOVE_COUNT> constexpr kKingMoveNames{ { "charge", "stomp", "triple-charge",
        "aftershock", "royal-whirl", "leap-stomp", "stomp-look" } };

    // A gained move (HM3-HM5) changes the rotation: Triple Charge replaces the Charge, Aftershock follows each Stomp,
    // Royal Whirl joins the turn. Bits by KingMoveId.
    constexpr std::uint32_t MoveBit(KingMoveId m)
    {
        return 1u << std::uint32_t(m);
    }

    constexpr bool Gainable(std::uint32_t move)
    {
        return move == KING_MOVE_TRIPLE_CHARGE || move == KING_MOVE_AFTERSHOCK || move == KING_MOVE_ROYAL_WHIRL;
    }

    // The rotation (KG2 / KG3, HM2 with the gained moves): a move every kKingMoveGapMs, in turn: Charge (or Triple
    // Charge), Stomp, then Royal Whirl once gained. `step` counts the rotation's moves since the pull.
    constexpr KingMoveId RotationMove(std::uint32_t step, std::uint32_t gained)
    {
        bool const whirl = gained & MoveBit(KING_MOVE_ROYAL_WHIRL);
        std::uint32_t const slot = step % (whirl ? 3u : 2u);
        if (slot == 0)
            return gained & MoveBit(KING_MOVE_TRIPLE_CHARGE) ? KING_MOVE_TRIPLE_CHARGE : KING_MOVE_CHARGE;
        if (slot == 1)
            return KING_MOVE_STOMP;
        return KING_MOVE_ROYAL_WHIRL;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Tiers and numbers (Build spec 1640-1710, hub rulings 96, 100, 108, 111)
    // ----------------------------------------------------------------------------------------------------------------
    enum class Tier : std::uint8_t
    {
        Normal,
        Heroic,
        HardMode,
    };

    constexpr Tier TierFor(bool heroic, bool hardMode)
    {
        return hardMode ? Tier::HardMode : heroic ? Tier::Heroic : Tier::Normal;
    }

    constexpr char const* TierName(Tier t)
    {
        return t == Tier::HardMode ? "hardmode" : t == Tier::Heroic ? "heroic" : "normal";
    }

    namespace Tune
    {
        // Health
        constexpr std::uint32_t kKingHealth(Tier t)
        {
            return t == Tier::HardMode ? 460000 : t == Tier::Heroic ? 350000 : 220000;
        }
        constexpr std::uint32_t kChoRushHealth(bool heroic) { return heroic ? 65000 : 40000; }
        constexpr std::uint32_t kTotemHealth(bool heroic) { return heroic ? 5000 : 3000; }

        // KG1 Teamwork
        std::uint32_t constexpr kTeamworkMax = 100;
        std::uint32_t constexpr kTeamworkPerMove = 20;

        // KG2 / KG3 the King's rotation: the Charge at 6 s, the Stomp at 16 s, a move every 10 s in turn.
        std::uint32_t constexpr kFirstMoveMs = 6000;
        std::uint32_t constexpr kKingMoveGapMs = 10000;
        std::uint32_t constexpr kMoveRetryMs = 1000;            // a move refused (casting, nobody to mark): retry
        std::uint32_t constexpr kResumeAfterHoldMs = 2000;      // a move overdue at a release waits this long
        std::uint32_t constexpr kChargeMarkMs = 2000;
        float constexpr kChargeWidthYd = 6.f;
        float constexpr kChargeMinYd = 4.f;                     // a lane shorter than this is drawn this long
        std::uint32_t constexpr kStompCastMs = 3000;
        float constexpr kStompRadiusYd = 10.f;
        constexpr float kChargePct(Tier t) { return t == Tier::HardMode ? 80.f : t == Tier::Heroic ? 70.f : 50.f; }
        constexpr float kStompPct(Tier t) { return t == Tier::HardMode ? 90.f : t == Tier::Heroic ? 80.f : 60.f; }

        // KG4 Mortal Strike (stock 15708) on the tank: first 5-7 s, then every 9-14 s.
        std::uint32_t constexpr kStrikeFirstMinMs = 5000;
        std::uint32_t constexpr kStrikeFirstMaxMs = 7000;
        std::uint32_t constexpr kStrikeMinMs = 9000;
        std::uint32_t constexpr kStrikeMaxMs = 14000;

        // KG5-KG7 Cho'Rush's set-up casts: one every 7 s (the first 7 s after the pull), a 2 s kickable cast.
        std::uint32_t constexpr kSetUpFirstMs = 7000;
        std::uint32_t constexpr kSetUpGapMs = 7000;
        std::uint32_t constexpr kSetUpCastMs = 2000;
        std::uint32_t constexpr kSetUpRetryMs = 1000;
        // KG5 the totem: zaps the nearest player every 3 s (10% / 15%).
        std::uint32_t constexpr kTotemZapMs = 3000;
        constexpr float kTotemZapPct(bool heroic) { return heroic ? 15.f : 10.f; }
        float constexpr kTotemZapRangeYd = 40.f;
        std::uint32_t constexpr kTotemCeiling = 12;             // technical ceiling: older totems go first
        // KG6 Flamestrike 6 yd (50% / 70%), the patch 6 yd, 20% / 30% a second until used.
        float constexpr kFlamestrikeRadiusYd = 6.f;
        constexpr float kFlamestrikePct(bool heroic) { return heroic ? 70.f : 50.f; }
        constexpr float kPatchPct(bool heroic) { return heroic ? 30.f : 20.f; }
        std::uint32_t constexpr kPatchTickMs = 1000;
        std::uint32_t constexpr kPatchLifeMs = 600000;          // "until used": bounded by the fight (cleanup ends it)
        std::uint32_t constexpr kPatchCeiling = 12;
        // KG7 Shadow Word: Pain 15% / 20% every 3 s (king_gordok.py: base point 1500, EffectMiscValueB 2000).
        std::uint32_t constexpr kPainHundredths = 1500;
        std::uint32_t constexpr kPainHeroicHundredths = 2000;

        // KG8-KG11 the tag team
        std::uint32_t constexpr kTagWarnMs = 4000;              // yells, emote, the bar
        constexpr std::uint32_t kBeatIntervalMs(bool heroic) { return heroic ? 2000 : 2500; }
        std::uint32_t constexpr kBeatsNormal = 5;
        std::uint32_t constexpr kBeatsHeroicFirst = 6;          // then one more each time, no cap (KG11)
        std::uint32_t constexpr kBeatCeiling = 40;              // technical ceiling (logged), about 16 tag teams in
        constexpr float kBeatPct(bool heroic) { return heroic ? 80.f : 60.f; }
        std::uint32_t constexpr kStruckMs = 500;                // SPELL_BEAT_STRUCK: shorter than any beat gap
        float constexpr kThunderRadiusYd = 10.f;                // KG8 where the beat's player stood
        float constexpr kTotemRadiusYd = 8.f;                   // KG8 round each totem
        float constexpr kTotemJumpMinYd = 3.f;                  // KG8 beside a random player
        float constexpr kTotemJumpMaxYd = 5.f;
        float constexpr kPathWidthYd = 6.f;                     // KG9 the lane
        float constexpr kPathPastYd = 20.f;                     // KG9 the lane runs this far past the player (drill)
        float constexpr kPathFlameRadiusYd = 6.f;               // KG9 under every player
        std::uint32_t constexpr kPathFlameWarnMs = 1500;        // KG9 (spec: 1.5 s)
        float constexpr kExplosionRadiusYd = 10.f;              // KG9 round each patch
        float constexpr kSpareWidthYd = 6.f;                    // KG10 the charge lane
        float constexpr kCleaveLengthYd = 10.f;                 // KG10 the cone behind the charged player
        float constexpr kCleaveAngleDeg = 60.f;                 // KG10 (unruled, VR flag 21: designer question)
        float constexpr kPainBurstRadiusYd = 8.f;               // KG10
        constexpr float kPainBurstPct(bool heroic) { return heroic ? 50.f : 30.f; }
        std::uint32_t constexpr kRendMs = 10000;                // KG10 4% / 6% a second (king_gordok.py 400 / 600)
        std::uint32_t constexpr kRendHundredths = 400;
        std::uint32_t constexpr kRendHeroicHundredths = 600;
        float constexpr kTagSpreadYd = 6.f;                     // F73 the Spread judge (pct 0)
        // KG12 Bloodlust 30% / 50% attack speed, 15 s
        constexpr std::int32_t kBloodlustPct(bool heroic) { return heroic ? 50 : 30; }
        std::uint32_t constexpr kBloodlustMs = 15000;
        // KG13 the knock-out: 15 s, then full health; the King +20% / +25% damage each, the fight long
        std::uint32_t constexpr kKnockoutMs = 15000;
        constexpr float kAngerPerKnockoutPct(bool heroic) { return heroic ? 25.f : 20.f; }
        std::uint32_t constexpr kAngerCeilingPct = 1000;        // technical ceiling of the anger aura's value

        // HM2-HM5, HM9 (every beat 90%)
        float constexpr kHardModeBeatPct = 90.f;
        std::uint32_t constexpr kTripleGapMs = 1000;            // HM3
        std::uint32_t constexpr kTripleLanes = 3;
        std::uint32_t constexpr kAftershockDelayMs = 2000;      // HM4 after each Stomp
        float constexpr kAftershockInnerYd = 10.f;
        float constexpr kAftershockOuterYd = 35.f;
        std::uint32_t constexpr kWhirlCastMs = 2000;            // HM5
        std::uint32_t constexpr kWhirlStepMs = 1500;
        std::uint32_t constexpr kWhirlSteps = 4;                // the first cones and three turns (designer question)
        std::uint32_t constexpr kWhirlCones = 4;
        float constexpr kWhirlConeDeg = 45.f;                   // the drill's width (V's 90 would leave no gap)
        float constexpr kWhirlTurnDeg = 45.f;                   // each step turns this far, one way
        float constexpr kWhirlLengthYd = 35.f;                  // the circle's radius: out of reach is out of bounds
        std::uint32_t constexpr kLeapWarnMs = 2000;             // HM9
        float constexpr kLeapRadiusYd = 10.f;
        std::uint32_t constexpr kLookMs = 500;                  // KING_MOVE_STOMP_LOOK's running time

        static_assert(kChargeMarkMs >= DireMaulRework::kWarningFloorMs, "rule 24: the 1.5 s warning floor");
        static_assert(kPathFlameWarnMs >= DireMaulRework::kWarningFloorMs, "rule 24");
        static_assert(kBeatIntervalMs(true) >= DireMaulRework::kWarningFloorMs, "rule 24");
        static_assert(kWhirlStepMs >= DireMaulRework::kWarningFloorMs, "rule 24");
        static_assert(kAftershockDelayMs + kStompCastMs >= DireMaulRework::kWarningFloorMs, "rule 24");
        static_assert(kStruckMs < kBeatIntervalMs(true), "a beat's marker must be gone before the next beat");
        static_assert(kTeamworkMax % kTeamworkPerMove == 0, "five finished moves fill the bar");
        static_assert(kSetUpCastMs < kSetUpGapMs, "a set-up cast ends before the next is due");
        static_assert(kWhirlCones * kWhirlConeDeg < 360.f, "Royal Whirl leaves gaps to stand in");
    }

    // KG11: the tag team's beats. Normal 5; heroic 6, then one more each time (`index` 0-based), held at the ceiling.
    constexpr std::uint32_t BeatCount(bool heroic, std::uint32_t index)
    {
        if (!heroic)
            return Tune::kBeatsNormal;
        return std::min<std::uint32_t>(Tune::kBeatsHeroicFirst + index, Tune::kBeatCeiling);
    }

    // The form of beat `beat` (0-based): normal one form; heroic the pair's forms beat by beat (interwoven).
    constexpr Form BeatForm(bool heroic, Form form, std::uint32_t pairIndex, std::uint32_t beat)
    {
        return SetUpForm(heroic, form, pairIndex, beat);
    }

    // KG9: the patches go off on alternate Burning Path beats (`pathBeat` counts the path beats, 0-based: the first,
    // third, fifth go off).
    constexpr bool PatchesBurst(std::uint32_t pathBeat)
    {
        return pathBeat % 2 == 0;
    }

    // The whole tag team from its yells to its last beat's resolve.
    constexpr std::uint32_t TagTeamMs(bool heroic, std::uint32_t beats)
    {
        return Tune::kTagWarnMs + beats * Tune::kBeatIntervalMs(heroic);
    }

    // HM5: the facing (radians) of cone `cone` at step `step`, from the King's facing `base`, turning one way.
    inline float WhirlFacing(float base, std::uint32_t step, std::uint32_t cone)
    {
        float constexpr kDeg = 3.14159265358979f / 180.f;
        float const f = base + (float(cone) * 90.f + float(step) * Tune::kWhirlTurnDeg) * kDeg;
        float constexpr kTwoPi = 6.28318530717959f;
        return f - kTwoPi * std::floor(f / kTwoPi);
    }

    // The whole Royal Whirl: the bar, then the steps.
    constexpr std::uint32_t RoyalWhirlMs()
    {
        return Tune::kWhirlCastMs + (Tune::kWhirlSteps - 1) * Tune::kWhirlStepMs;
    }

    // The King's damage multiplier for his scripted and registry hits (rule 2: the resolve copies ignore his
    // modifiers): the anger (KG13 knock-outs, HM16 sudden death: `angerPct` in all) times Kreeg's Sloshed stacks
    // (D11: DireMaulKreeg::DamageMult, 1 + 15% a stack, computed here the same way to keep this header pure).
    constexpr float KingDamageMult(float angerPct, std::uint32_t sloshed)
    {
        return (1.f + std::max(angerPct, 0.f) / 100.f) * (1.f + 0.15f * float(sloshed));
    }

    // The anger's percent: knock-outs times the per knock-out percent plus the package's extra, at the ceiling.
    constexpr float AngerPct(std::uint32_t knockouts, bool heroic, float extraPct)
    {
        return std::min(float(knockouts) * Tune::kAngerPerKnockoutPct(heroic) + std::max(extraPct, 0.f),
            float(Tune::kAngerCeilingPct));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Spots (DireMaulRework.h kBossSpawnPoints / kChoRushSpawn; NM North 6; hub rulings 106, 107; section 7 #26 A)
    // ----------------------------------------------------------------------------------------------------------------
    Vec2 constexpr kHallCenter{ 824.f, 484.f };                 // the ring with the columns, about 56 yd round
    float constexpr kHallRadiusYd = 56.f;
    float constexpr kHallZMin = 30.f;
    float constexpr kHallZMax = 43.f;
    float constexpr kHallFloorZ = 37.3f;
    Vec2 constexpr kCircleCenter{ 832.5f, 483.f };              // HM1 the challenge circle (section 7 #26 A)
    float constexpr kCircleZ = 37.3f;
    float constexpr kCircleRadiusYd = 35.f;
    float constexpr kCircleBotBoundYd = 34.f;                   // the bots' `.Within` (the henchmen's moves use 34)
    // HM: Cho'Rush steps back to judge, 38 yd from the circle's middle between two knight posts (designer question).
    Vec2 constexpr kJudgeSpot{ 839.1f, 520.4f };
    // Mizzle the Crafty (stock: summoned at the King's death, SmartAI 11501 row 7).
    float constexpr kMizzleX = 711.5f;
    float constexpr kMizzleY = 479.4f;
    float constexpr kMizzleZ = 28.2f;
    float constexpr kMizzleO = 0.f;

    inline bool InHall(Vec2 p, float z)
    {
        return DungeonKit::Distance(p, kHallCenter) <= kHallRadiusYd && z >= kHallZMin && z <= kHallZMax;
    }

    // A point `past` yd beyond `to` on the ray from `from`, pulled back inside the hall's ring (1 yd inside).
    inline Vec2 LaneEnd(Vec2 from, Vec2 to, float past)
    {
        float const d = DungeonKit::Distance(from, to);
        Vec2 end = to;
        if (d > 0.01f)
            end = Vec2{ to.x + (to.x - from.x) / d * past, to.y + (to.y - from.y) / d * past };
        float const r = DungeonKit::Distance(end, kHallCenter);
        float const limit = kHallRadiusYd - 1.f;
        if (r > limit && r > 0.01f)
            end = Vec2{ kHallCenter.x + (end.x - kHallCenter.x) / r * limit,
                kHallCenter.y + (end.y - kHallCenter.y) / r * limit };
        return end;
    }

    // His health marks for the package (HealthThresholds: highest first, once each).
    class ThresholdLatch
    {
    public:
        void Arm(std::vector<float> thresholds)
        {
            _left = std::move(thresholds);
            std::sort(_left.begin(), _left.end(), [](float a, float b) { return a > b; });
        }

        std::vector<float> Crossed(float healthPct)
        {
            std::vector<float> out;
            while (!_left.empty() && healthPct <= _left.front())
            {
                out.push_back(_left.front());
                _left.erase(_left.begin());
            }
            return out;
        }

        std::size_t Left() const { return _left.size(); }
        void Clear() { _left.clear(); }

    private:
        std::vector<float> _left;
    };

    // The player order of a tag team (`n` players, `rotate` a random start): beat b is order[b % n].
    inline std::vector<std::size_t> BeatOrder(std::size_t n, std::size_t rotate)
    {
        std::vector<std::size_t> out(n);
        for (std::size_t i = 0; i < n; ++i)
            out[i] = (i + rotate) % n;
        return out;
    }
}

#endif
