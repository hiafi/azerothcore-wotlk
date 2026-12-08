/*
 * mod-dungeon-bosses, Dire Maul D14: Captain Kromcrush (14325), "The Captain", pure half (no engine headers;
 * tests/dire_maul_kromcrush_test.cpp). Build spec docs/dungeons/dire-maul-3-north.md "Captain Kromcrush" (CK1-CK9,
 * Build spec 1173-1233), the favor frame (north doc 45-84), Da Court's round 3 and final round (HM14, HM15, north doc
 * 1426-1570), hub rulings 85-91, 102-104, 108, 121, 130; handoff
 * .agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md section 3.5 D14 digest, 3.6, 3.8, 3.9 row 14 (G1-N's
 * tags), section 7 #27 A (squad copies), #28 A (DPS hold him at 12%), #30 A, #31 A (b) and (g), section 10.
 *
 * What lives here: his spell ids (inside DireMaulRework::kSpellsKromcrush; apps/dbc-tools source/npcs/dire_maul/
 * captain_kromcrush.py declares the same ids), the squad copies and helpers (301710-301715), his text groups, G1-N's
 * drill tags, every percent and timer (`namespace Tune`, rule 24), the squad's four ranks and groups, the order cycle,
 * the Temper, the favor's rule (CK8), the heroic standing orders, and Da Court's round 3 (`namespace Court`:
 * HenchmanMoves.h MOVE_KROMCRUSH_ORDERS, the Reavers' spots, orders, shapes and clock).
 *
 * Frame: +x north, +y west (WoW's own). He stands in the corridor at (627.6, 481.7, 29.46) facing west (3.14); the
 * hall opens behind him toward +x; the ranks stand 30, 40, 50 and 60 yd behind him at y 481.7, members 3 yd apart
 * (NAVMESH North 5: all on floor at z 29.6, rank 4 29.3, 19 to 27 yd of clearance).
 */

#ifndef MOD_DUNGEON_BOSSES_DIRE_MAUL_KROMCRUSH_LOGIC_H
#define MOD_DUNGEON_BOSSES_DIRE_MAUL_KROMCRUSH_LOGIC_H

#include "DireMaulRework.h"
#include "DungeonKitComboLogic.h"
#include "DungeonKitMath.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

namespace DireMaulKromcrush
{
    using DireMaulRework::IdSlice;
    using DungeonKit::Vec2;

    // A random index in [0, n) (the engine's urand in the script, a fixed walk in the host test).
    using RandomIndexFn = std::function<std::size_t(std::size_t)>;

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (218200-218251; captain_kromcrush.py). 218252-218269 spare.
    // ----------------------------------------------------------------------------------------------------------------
    IdSlice constexpr kSpellSlice = DireMaulRework::kSpellsKromcrush;

    enum KromcrushSpells : std::uint32_t
    {
        // His own
        SPELL_ORDER_SHIELDS         = 218200,   // CK3 "Shields up!" bar, 2.5 s (Nature, kickable)
        SPELL_ORDER_SHIELDS_H       = 218201,   // CK3 heroic, 2 s
        SPELL_ORDER_CHASE           = 218202,   // CK4 "Get da little one!" bar, 2.5 s (Nature, kickable)
        SPELL_ORDER_CHASE_H         = 218203,   // CK4 heroic, 2 s
        SPELL_ORDER_SMASH           = 218204,   // CK5 "Smash 'em!" bar, 2.5 s (Nature, kickable)
        SPELL_ORDER_SMASH_H         = 218205,   // CK5 heroic, 2 s
        SPELL_MORTAL_CLEAVE         = 218206,   // CK6 the 2 s bar (Physical, must land; SV 39)
        SPELL_MORTAL_CLEAVE_HIT     = 218207,   // CK6 the 8 yd cone's hit (resolve copy, Physical)
        SPELL_MORTAL_WOUND          = 218208,   // CK6 / CK9 H: 50% less healing taken, 5 s (the Cleave's rider, the
                                                // Reaver's heroic Mortal Strike)
        SPELL_TEMPER                = 218209,   // CK7 a stack per squad ogre dead: +5% damage, +5% attack speed
        SPELL_SHIELDS               = 218210,   // CK3 on a squad member: damage taken -50% (heroic: set by script)
        SPELL_CHASE                 = 218211,   // CK4 on a squad member: +50% run speed (heroic: set by script)
        SPELL_MARK                  = 218212,   // CK4 on the marked player (SV 3239; not dispellable)
        SPELL_SMASH_BAR             = 218213,   // CK5 a squad member's 2 s wind-up (Physical, must land)
        SPELL_SMASH_HIT             = 218214,   // CK5 the 8 yd circle's hit (script hit, once a player a Smash)
        SPELL_ORDER_STOPPED         = 218215,   // an order kicked: the dispel ring on him (SV 4343)
        SPELL_SIGN_SHIELDS          = 218216,   // CK3 the order's sign over a hearer during the bar
        SPELL_SIGN_CHASE            = 218217,   // CK4
        SPELL_SIGN_SMASH            = 218218,   // CK5 (heroic: kept on a member that stands under Smash 'Em)
        SPELL_SMASH_LOOK            = 218219,   // CK5 the stomp on a smashing member (SV 8083)
        // The squad's moves (CK9)
        SPELL_DARK_STRIKE           = 218220,   // Captain: 25% / 35% on its target (script hit, Shadow)
        SPELL_SUNDER_ARMOR          = 218221,   // Reaver: stock Sunder Armor's values, stacking on its target
        SPELL_REND                  = 218222,   // Mastiff: 3% / 4% a second for 10 s (Physical bleed; H stacking)
        SPELL_FROSTBOLT             = 218223,   // Mage-Lord: 2.5 s cast at a random player, 30% (Frost, kickable)
        SPELL_FROSTBOLT_H           = 218224,   // heroic: 50% and a 4 s slow
        SPELL_FLAMESTRIKE_HIT       = 218225,   // Mage-Lord: 6 yd circle under a random player (resolve copy, Fire)
        SPELL_CHASE_BLOW            = 218226,   // CK4 a chaser's blow on the mark, 30% / 40% (melee class)
        SPELL_SHADOW_SHOCK          = 218227,   // Captain H: 2 s cast at a random player, 60% (Shadow, kickable)
        SPELL_SHOUT_BAR             = 218228,   // Captain H: Demoralizing Shout's 2 s bar (Physical, must land)
        SPELL_DEMORALIZED           = 218229,   // Captain H: 25% less damage done, 10 s
        SPELL_FLAMESTRIKE_PATCH     = 218230,   // Mage-Lord H: the patch's tick, 20% a second (resolve copy, Fire)
        SPELL_REAVER_CLEAVE_BAR     = 218231,   // Reaver H: the 2 s bar (Physical, must land)
        SPELL_REAVER_CLEAVE_HIT     = 218232,   // Reaver H: the 8 yd cone's hit (resolve copy, Physical)
        SPELL_TENDON_RIP            = 218233,   // Mastiff H: the bitten player slowed 50%, 6 s
        SPELL_PACK                  = 218234,   // Mastiff H: +10% damage a living Mastiff within 10 yd (by script)
        SPELL_FIRE_BLAST            = 218235,   // Mage-Lord H: 30% on a random player (script hit, Fire)
        SPELL_PATCH_LOOK            = 218236,   // Mage-Lord H: the burning patch on its stalker (SV 90900), 15 s
        SPELL_SMASH_SIGN_STANDING   = 218237,   // CK5 heroic: Smash 'Em standing on a member (the red sign, kept)
        // Da Court (HM14, HM15)
        SPELL_COURT_STOMP_HIT       = 218240,   // "Stomp!" 10 yd round a Reaver (resolve copy, Physical)
        SPELL_COURT_CLOSE_IN_HIT    = 218241,   // "Close in!" the donut beyond 8 yd (resolve copy, Physical)
        SPELL_COURT_SPLIT_HIT       = 218242,   // "Split!" 15 yd cones front and back (resolve copy, Physical)
        SPELL_COURT_CHARGE_HIT      = 218243,   // "Charge!" the 8 yd lane through the middle (resolve copy)
        SPELL_COURT_SIGN_STOMP      = 218244,   // the order's sign over its Reaver as it is shouted (red)
        SPELL_COURT_SIGN_CLOSE_IN   = 218245,   // blue
        SPELL_COURT_SIGN_SPLIT      = 218246,   // green
        SPELL_COURT_SIGN_CHARGE     = 218247,   // white
        SPELL_COURT_JUMP_IN         = 218248,   // a Reaver's leap in (SV 12500)
        SPELL_COURT_JUMP_OUT        = 218249,   // a Reaver's leap out (SV 867)
        SPELL_COURT_STOMP_LOOK      = 218250,   // a Reaver's Stomp at its strike (SV 8083)
        SPELL_COURT_SPLIT_LOOK      = 218251,   // a Reaver's Split at its strike (SV 39)
    };
    std::uint32_t constexpr kSpellCount = 50;

    // ----------------------------------------------------------------------------------------------------------------
    // Creatures (D14's 301710-301729; captain_kromcrush.py). 301716-301729 spare.
    // ----------------------------------------------------------------------------------------------------------------
    enum KromcrushCreatures : std::uint32_t
    {
        NPC_KROMCRUSH           = DireMaulRework::NPC_KROMCRUSH,    // 14325
        NPC_SQUAD_CAPTAIN       = 301710,   // the squad's Gordok Captain (stock 11445's look; §7 #27 A copy)
        NPC_SQUAD_REAVER        = 301711,   // the squad's Gordok Reaver (stock 11450's look)
        NPC_SQUAD_MASTIFF       = 301712,   // the squad's Gordok Mastiff (stock 13036's look)
        NPC_SQUAD_MAGE_LORD     = 301713,   // the squad's Gordok Mage-Lord (stock 11444's look)
        NPC_COURT_REAVER        = 301714,   // Da Court's round 3 Reaver (not attackable; stock 11450's look)
        NPC_BURNING_PATCH       = 301715,   // the Mage-Lord's heroic patch look (passive helper)
    };

    // The stock entries the copies stand for (their stock spawns elsewhere in the wing are untouched).
    std::uint32_t constexpr NPC_STOCK_CAPTAIN = 11445;
    std::uint32_t constexpr NPC_STOCK_REAVER = 11450;
    std::uint32_t constexpr NPC_STOCK_MASTIFF = 13036;
    std::uint32_t constexpr NPC_STOCK_MAGE_LORD = 11444;
    std::uint32_t constexpr SPELL_OGRE_SUIT = 22736;    // the Gordok Ogre Suit's disguise (stock; he sees through it)
    std::uint32_t constexpr kSuitGossipMenu = 5738;     // stock: "Er... that's how I found them ..." (option 0)
    std::uint32_t constexpr kSuitGossipOption = 0;

    enum class Kind : std::uint8_t
    {
        Captain,
        Reaver,
        Mastiff,
        MageLord,
    };
    std::size_t constexpr kKindCount = 4;

    constexpr std::uint32_t EntryOf(Kind k)
    {
        switch (k)
        {
            case Kind::Captain:     return NPC_SQUAD_CAPTAIN;
            case Kind::Reaver:      return NPC_SQUAD_REAVER;
            case Kind::Mastiff:     return NPC_SQUAD_MASTIFF;
            case Kind::MageLord:    return NPC_SQUAD_MAGE_LORD;
        }
        return 0;
    }

    inline char const* KindName(Kind k)
    {
        switch (k)
        {
            case Kind::Captain:     return "captain";
            case Kind::Reaver:      return "reaver";
            case Kind::Mastiff:     return "mastiff";
            case Kind::MageLord:    return "mage-lord";
        }
        return "?";
    }

    // The kind of a squad copy's entry (false: not a squad copy).
    constexpr bool KindOfEntry(std::uint32_t entry, Kind& out)
    {
        for (std::size_t i = 0; i < kKindCount; ++i)
            if (EntryOf(Kind(i)) == entry)
            {
                out = Kind(i);
                return true;
            }
        return false;
    }

    constexpr bool IsSquadEntry(std::uint32_t entry)
    {
        Kind k = Kind::Captain;
        return KindOfEntry(entry, k);
    }

    // "All twelve ogres": a Mastiff is "just a dog" (CK7).
    constexpr bool IsOgre(Kind k)
    {
        return k != Kind::Mastiff;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Texts (creature_text 14325; rule 33: 0-based; groups 0-4 are stock)
    // ----------------------------------------------------------------------------------------------------------------
    enum KromcrushTexts : std::uint8_t
    {
        SAY_AGGRO               = 0,    // stock say "No one get past me and threaten da king! Ungh, take it!!"
        SAY_CALL                = 1,    // stock yell "Help me crush these punys!" (CK1)
        EMOTE_RETALIATE_STOCK   = 2,    // stock, unused (Retaliation is removed)
        SAY_SUIT_STOCK          = 3,    // stock, unused (the suit no longer sends him away)
        SAY_WP69_STOCK          = 4,    // stock, unused
        SAY_SHIELDS             = 5,    // CK3 "Shields up, you lumps!"
        SAY_CHASE               = 6,    // CK4 "Get da little one!"
        SAY_SMASH               = 7,    // CK5 "Smash 'em! Smash 'em all!"
        SAY_STOPPED             = 8,    // "Hey! Kromcrush was talkin'!"
        SAY_GOOD_ONE            = 9,    // CK7 "Dat was a good one!"
        SAY_JUST_A_DOG          = 10,   // "Dat just a dog."
        SAY_NOT_CALLED          = 11,   // CK2 "Hey! Kromcrush not call you yet!"
        SAY_NOBODY              = 12,   // "...Where everybody go?"
        SAY_YIELD               = 13,   // CK8
        SAY_DEATH               = 14,   // "Tell da king... Kromcrush tried."
        SAY_SUIT_JOKE           = 15,   // the Ogre Suit's talk (walkthrough): a joke line, then he attacks
        SAY_COURT_AGAIN         = 16,   // HM15 "Again!"
        SAY_COURT_BACKWARDS     = 17,   // HM15 "Backwards!"
        SAY_COURT_STOMP         = 18,   // HM14 "Stomp!"
        SAY_COURT_CLOSE_IN      = 19,   // "Close in!"
        SAY_COURT_SPLIT         = 20,   // "Split!"
        SAY_COURT_CHARGE        = 21,   // "Charge!"
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Drill tags (G1-N, STAGE-G1-N-REPORT.md; BM src/MechanicDrill.h kDmnTag*): rule 37 names the owner
    // ----------------------------------------------------------------------------------------------------------------
    std::uint32_t constexpr kTagSmash = 588;            // CK5 Smash 'Em, 8 yd on each Captain and Reaver
    std::uint32_t constexpr kTagFlamestrike = 589;      // CK5 the Mage-Lord's Flamestrike, 6 yd under a random player
    std::uint32_t constexpr kTagMortalCleave = 590;     // CK6 Mortal Cleave, 8 yd cone in front of him
    std::uint32_t constexpr kTagLittleOne = 591;        // CK4 a squad chaser's catch circle on the mark (the flee)
    std::uint32_t constexpr kTagSquadCleave = 592;      // CK9 heroic a Reaver's 8 yd Cleave cone
    std::uint32_t constexpr kTagShout = 593;            // CK9 heroic a Captain's Demoralizing Shout, 10 yd
    std::uint32_t constexpr kTagFlamePatch = 594;       // CK9 heroic the Mage-Lord's lasting patch, 15 s
    std::uint32_t constexpr kTagOrder = 595;            // CK3-CK5 an order nobody kicked (drill only: no live shape)
    std::uint32_t constexpr kTagCourtStomp = 633;       // HM14 "Stomp!" 10 yd round a Reaver
    std::uint32_t constexpr kTagCourtCloseIn = 634;     // HM14 "Close in!" the donut beyond 8 yd of a Reaver
    std::uint32_t constexpr kTagCourtSplit = 635;       // HM14 "Split!" 15 yd cones front and back
    std::uint32_t constexpr kTagCourtCharge = 636;      // HM14 "Charge!" the 8 yd lane from the edge through the middle

    // The descriptor's phases (Mechanic::SetPhase): the 12% hold reads them (§7 #28 A).
    std::uint32_t constexpr kPhaseSquadAlive = 1;
    std::uint32_t constexpr kPhaseSquadDown = 2;

    // ----------------------------------------------------------------------------------------------------------------
    // Numbers (rule 24: every percent and timer named here; the spec's unless marked "unruled")
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // Health (s3.6). His own body is the template's (normal; heroic is WP-H's row); the squad's is set by script
        // (the copies are never in the heroic templates).
        std::uint32_t constexpr kBossHealthNormal = 140000;
        std::uint32_t constexpr kBossHealthHeroic = 225000;
        // R1 B (was 12,000 / 12,000 / 4,000 / 10,000, heroic 19,000 / 19,000 / 6,500 / 16,000): the biggest group
        // (32,000 / 48,000) falls to bots (half the spec's DPS on him: about 1,230 / 1,965) inside the 30 s to the next
        // call with 15% / 23% to spare, so the groups no longer stack up.
        inline std::array<std::uint32_t, kKindCount> constexpr kSquadHealthNormal{ { 8000, 8000, 2500, 6000 } };
        inline std::array<std::uint32_t, kKindCount> constexpr kSquadHealthHeroic{ { 12000, 12000, 4000, 10000 } };

        // CK1 the call: 10 s, then every 30 s, the next group not yet in the fight.
        std::uint32_t constexpr kCallFirstMs = 10000;
        std::uint32_t constexpr kCallEveryMs = 30000;
        // CK2 "run into": a player this close to a waiting member pulls its group (unruled; below the stock aggro
        // radius so the tank spot at the hall's mouth does not pull rank 1, 17 to 30 yd away).
        float constexpr kRunIntoYd = 8.f;
        float constexpr kRankPullStandYd = 5.f;         // F-1e (R16): RankPullSpot's offset in front of a rank
        std::uint32_t constexpr kRunIntoPollMs = 250;

        // CK3-CK5 orders: first at 14 s, then every 15 s (heroic 10 s), in turn; the bar 2.5 s (heroic 2 s).
        std::uint32_t constexpr kOrderFirstMs = 14000;
        std::uint32_t constexpr kOrderEveryNormalMs = 15000;
        std::uint32_t constexpr kOrderEveryHeroicMs = 10000;
        std::uint32_t constexpr kOrderCastNormalMs = 2500;
        std::uint32_t constexpr kOrderCastHeroicMs = 2000;
        static_assert(kOrderCastHeroicMs >= DireMaulRework::kWarningFloorMs, "an order is its own warning");
        // CK3 Shields Up: 50% less damage taken for 8 s; heroic standing, 10 points more a further landing.
        std::uint32_t constexpr kShieldsMs = 8000;
        float constexpr kShieldsPct = 50.f;
        float constexpr kShieldsStepPct = 10.f;
        float constexpr kShieldsHeroicCapPct = 70.f;    // the spec's "60%, then 70%" (designer question: no cap)
        // CK4 Get Da Little One: chase 8 s, 50% faster; heroic standing, 25% more a further landing.
        std::uint32_t constexpr kChaseMs = 8000;
        float constexpr kChaseSpeedPct = 50.f;
        float constexpr kChaseStepPct = 25.f;
        float constexpr kChaseSpeedCeilingPct = 300.f;  // rule 48: a technical ceiling (logged), not a design cap
        float constexpr kChaseBlowNormalPct = 30.f;     // §7 #31 A (b)
        float constexpr kChaseBlowHeroicPct = 40.f;
        float constexpr kChaseCatchYd = 4.f;            // the flee circle on each chaser (BM-D2's example)
        float constexpr kControlProtectYd = 10.f;       // controls are due within this of the mark
        // CK5 Smash 'Em: a 2 s wind-up, 8 yd round each Captain and Reaver, 50% / 70%, one hit a player; the
        // Mage-Lord's Flamestrike 6 yd under a random player, 2 s; heroic again every 12 s, 3 s sooner a landing.
        std::uint32_t constexpr kSmashWindUpMs = 2000;
        static_assert(kSmashWindUpMs >= DireMaulRework::kWarningFloorMs, "rule 24");
        float constexpr kSmashYd = 8.f;
        float constexpr kSmashNormalPct = 50.f;
        float constexpr kSmashHeroicPct = 70.f;
        float constexpr kFlamestrikeYd = 6.f;
        std::uint32_t constexpr kFlamestrikeWarnMs = 2000;
        std::uint32_t constexpr kSmashStandingMs = 12000;
        std::uint32_t constexpr kSmashStandingStepMs = 3000;
        std::uint32_t constexpr kSmashStandingFloorMs = 3000;  // rule 48: a technical floor (logged)
        static_assert(kSmashStandingFloorMs >= kSmashWindUpMs, "a standing Smash never overlaps its own wind-up");

        // CK6 Mortal Cleave: 8 s, then every 12 s; a 2 s bar; 8 yd, 90 degrees (§7 #31 A (g)); 50% / 70%.
        std::uint32_t constexpr kCleaveFirstMs = 8000;
        std::uint32_t constexpr kCleaveEveryMs = 12000;
        std::uint32_t constexpr kCleaveCastMs = 2000;
        static_assert(kCleaveCastMs >= DireMaulRework::kWarningFloorMs, "rule 24");
        float constexpr kCleaveYd = 8.f;
        float constexpr kCleaveAngleDeg = 90.f;
        float constexpr kCleaveNormalPct = 50.f;
        float constexpr kCleaveHeroicPct = 70.f;
        std::uint32_t constexpr kWoundMs = 5000;

        // CK7 the Temper: 5% damage and 5% attack speed a squad ogre dead (twelve at most).
        float constexpr kTemperPct = 5.f;
        std::uint32_t constexpr kTemperMaxStacks = 12;

        // CK8 the yield at 10%; the bots hold him at 12% while the squad lives (§7 #28 A).
        float constexpr kYieldPct = 10.f;
        float constexpr kHoldPct = 12.f;

        // CK9 the squad's moves (the cadences are unruled; the percents §7 #31 A (b) and the heroic table).
        float constexpr kDarkStrikeNormalPct = 25.f;
        float constexpr kDarkStrikeHeroicPct = 35.f;
        std::uint32_t constexpr kDarkStrikeFirstMs = 3000;
        std::uint32_t constexpr kDarkStrikeEveryMs = 8000;
        std::uint32_t constexpr kSunderFirstMs = 2000;
        std::uint32_t constexpr kSunderEveryMs = 6000;
        float constexpr kRendNormalPct = 3.f;           // a second, 10 s
        float constexpr kRendHeroicPct = 4.f;
        std::uint32_t constexpr kRendMs = 10000;
        std::uint32_t constexpr kRendStackCeiling = 20;   // rule 48: heroic stacking has no design cap
        std::uint32_t constexpr kBiteFirstMs = 2000;
        std::uint32_t constexpr kBiteEveryMs = 8000;
        float constexpr kFrostboltNormalPct = 30.f;
        float constexpr kFrostboltHeroicPct = 50.f;
        std::uint32_t constexpr kFrostboltFirstMs = 3000;
        std::uint32_t constexpr kFrostboltEveryMs = 8000;
        // Heroic
        float constexpr kShadowShockPct = 60.f;
        std::uint32_t constexpr kShadowShockFirstMs = 6000;
        std::uint32_t constexpr kShadowShockEveryMs = 12000;
        float constexpr kShoutYd = 10.f;
        std::uint32_t constexpr kShoutCastMs = 2000;
        std::uint32_t constexpr kShoutFirstMs = 8000;
        std::uint32_t constexpr kShoutEveryMs = 15000;
        std::uint32_t constexpr kWoundFirstMs = 5000;   // the Reaver's Mortal Strike (the wound alone)
        std::uint32_t constexpr kWoundEveryMs = 10000;
        float constexpr kReaverCleavePct = 60.f;
        float constexpr kReaverCleaveYd = 8.f;
        float constexpr kReaverCleaveAngleDeg = 90.f;   // unruled (as Mortal Cleave; §7 #31 (g) names no angle)
        std::uint32_t constexpr kReaverCleaveCastMs = 2000;
        std::uint32_t constexpr kReaverCleaveFirstMs = 7000;
        std::uint32_t constexpr kReaverCleaveEveryMs = 12000;
        float constexpr kPackPct = 10.f;                // a living Mastiff within 10 yd
        float constexpr kPackYd = 10.f;
        float constexpr kFireBlastPct = 30.f;
        std::uint32_t constexpr kFireBlastFirstMs = 5000;
        std::uint32_t constexpr kFireBlastEveryMs = 10000;
        std::uint32_t constexpr kFlamestrikeFirstMs = 6000;   // the Mage-Lord's own heroic Flamestrike
        std::uint32_t constexpr kFlamestrikeEveryMs = 12000;
        float constexpr kPatchPct = 20.f;               // a second
        std::uint32_t constexpr kPatchMs = 15000;
        std::uint32_t constexpr kPatchTickMs = 1000;

        // Bookkeeping
        std::uint32_t constexpr kAuraSyncMs = 1000;     // rule 25: script-set amounts reasserted every 1 s
        std::uint32_t constexpr kIdleTickMs = 1000;
        std::uint32_t constexpr kRetryMs = 1000;        // rule 15: a refused bar retries in 1 s
        // Heroic standing orders last "until they die": their auras and the chase's flee circles are given this long
        // (rule 48: a technical length, renewed by each landing; the member's death or the wipe ends them first).
        std::uint32_t constexpr kStandingMs = 600000;
        float constexpr kSmashZBandYd = 5.f;            // a Smash, the Shout: the player within this height of it
        float constexpr kRandomPlayerYd = 60.f;         // "a random player": alive, within this of the caster

        inline std::uint32_t OrderEveryMs(bool heroic)
        {
            return heroic ? kOrderEveryHeroicMs : kOrderEveryNormalMs;
        }

        inline std::uint32_t OrderCastMs(bool heroic)
        {
            return heroic ? kOrderCastHeroicMs : kOrderCastNormalMs;
        }
    }

    // RB-17: a beat that slipped never starves the next one.
    constexpr std::uint64_t NextDue(std::uint64_t due, std::uint64_t period, std::uint64_t now)
    {
        return std::max(due + period, now + period / 2);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // CK1 / CK2 the squad: four groups in four ranks
    // ----------------------------------------------------------------------------------------------------------------
    std::size_t constexpr kGroupCount = 4;
    std::size_t constexpr kSquadSize = 19;

    // Group g's members, rank order (spec CK1 table; hub ruling 88).
    inline std::array<std::vector<Kind>, kGroupCount> const& GroupKinds()
    {
        static std::array<std::vector<Kind>, kGroupCount> const groups{ {
            { Kind::Mastiff, Kind::Mastiff, Kind::Captain, Kind::Captain, Kind::Mastiff, Kind::Mastiff },
            { Kind::Mastiff, Kind::Captain, Kind::Reaver, Kind::Mastiff, Kind::Mastiff },
            { Kind::Captain, Kind::Reaver, Kind::Reaver, Kind::Captain },
            { Kind::Reaver, Kind::Captain, Kind::MageLord, Kind::Reaver },
        } };
        return groups;
    }

    // His spot and the ranks (NAVMESH North 5).
    Vec2 constexpr kHome{ 627.59f, 481.72f };
    float constexpr kHomeZ = 29.46f;
    float constexpr kHomeFacing = 3.14159f;
    inline std::array<float, kGroupCount> constexpr kRankBehindYd{ { 30.f, 40.f, 50.f, 60.f } };
    inline std::array<float, kGroupCount> constexpr kRankZ{ { 29.6f, 29.6f, 29.6f, 29.3f } };
    float constexpr kMemberSpacingYd = 3.f;

    struct SquadSlot
    {
        std::uint8_t group = 0;
        std::uint8_t index = 0;     // inside its group
        Kind kind = Kind::Captain;
        Vec2 at;
        float z = 0.f;
        float facing = kHomeFacing; // facing him (west)
    };

    // The nineteen spots: rank g at x = home + 30 + 10 g, members 3 yd apart centered on y 481.7.
    inline std::vector<SquadSlot> SquadLayout()
    {
        std::vector<SquadSlot> out;
        for (std::size_t g = 0; g < kGroupCount; ++g)
        {
            std::vector<Kind> const& kinds = GroupKinds()[g];
            float const first = -kMemberSpacingYd * float(kinds.size() - 1) * 0.5f;
            for (std::size_t i = 0; i < kinds.size(); ++i)
            {
                SquadSlot s;
                s.group = std::uint8_t(g);
                s.index = std::uint8_t(i);
                s.kind = kinds[i];
                s.at = { kHome.x + kRankBehindYd[g], kHome.y + first + kMemberSpacingYd * float(i) };
                s.z = kRankZ[g];
                out.push_back(s);
            }
        }
        return out;
    }

    // CK2 early pull (F-1e, R16: bot-heavy groups bring the ranks in early so the squad dies before he reaches 12%):
    // the spot on the hall's center line kRankPullStandYd short of rank `g` (toward him). Standing there is within
    // kRunIntoYd of the rank's middle members, so the run-into poll pulls that group, and more than kRunIntoYd from
    // every rank behind it (ranks are 10 yd apart). Rank g - 1 is only 5 yd away, which is harmless: pulls go in rank
    // order, so it is already called and the run-into skips called members; the spot pulls exactly one group.
    // mod-dungeon-clear (F-1b) mirrors kRunIntoYd 8 and kRankPullStandYd 5: change them together.
    inline Vec2 RankPullSpot(std::size_t g)
    {
        return { kHome.x + kRankBehindYd[std::min(g, kGroupCount - 1)] - Tune::kRankPullStandYd, kHome.y };
    }

    // CK1: the group the call at `index` (0-based) would bring: the first group not in the fight yet, or -1.
    inline int NextGroupToCall(std::array<bool, kGroupCount> const& inFight)
    {
        for (std::size_t g = 0; g < kGroupCount; ++g)
            if (!inFight[g])
                return int(g);
        return -1;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // CK3-CK5 the orders
    // ----------------------------------------------------------------------------------------------------------------
    enum class Order : std::uint8_t
    {
        Shields,
        Chase,
        Smash,
    };
    std::size_t constexpr kOrderCount = 3;

    // In turn: Shields Up, Get Da Little One, Smash 'Em, again.
    constexpr Order OrderAt(std::uint32_t index)
    {
        return Order(index % kOrderCount);
    }

    inline char const* OrderName(Order o)
    {
        switch (o)
        {
            case Order::Shields:    return "shields";
            case Order::Chase:      return "chase";
            case Order::Smash:      return "smash";
        }
        return "?";
    }

    // Who hears which order (CK3-CK5): Captains and Reavers all three, Mastiffs only the chase, the Mage-Lord the
    // shield and the chase (and casts Flamestrike for Smash 'Em).
    constexpr bool Hears(Kind k, Order o)
    {
        switch (o)
        {
            case Order::Shields:    return k != Kind::Mastiff;
            case Order::Chase:      return true;
            case Order::Smash:      return k != Kind::Mastiff;
        }
        return false;
    }

    inline std::uint32_t OrderSpell(Order o, bool heroic)
    {
        switch (o)
        {
            case Order::Shields:    return heroic ? SPELL_ORDER_SHIELDS_H : SPELL_ORDER_SHIELDS;
            case Order::Chase:      return heroic ? SPELL_ORDER_CHASE_H : SPELL_ORDER_CHASE;
            case Order::Smash:      return heroic ? SPELL_ORDER_SMASH_H : SPELL_ORDER_SMASH;
        }
        return 0;
    }

    inline std::uint32_t OrderSign(Order o)
    {
        switch (o)
        {
            case Order::Shields:    return SPELL_SIGN_SHIELDS;
            case Order::Chase:      return SPELL_SIGN_CHASE;
            case Order::Smash:      return SPELL_SIGN_SMASH;
        }
        return 0;
    }

    inline std::uint8_t OrderText(Order o)
    {
        switch (o)
        {
            case Order::Shields:    return SAY_SHIELDS;
            case Order::Chase:      return SAY_CHASE;
            case Order::Smash:      return SAY_SMASH;
        }
        return SAY_SHIELDS;
    }

    // The order a bar spell stands for (false: not an order).
    inline bool OrderOfSpell(std::uint32_t spell, Order& out)
    {
        for (std::size_t i = 0; i < kOrderCount; ++i)
            if (spell == OrderSpell(Order(i), false) || spell == OrderSpell(Order(i), true))
            {
                out = Order(i);
                return true;
            }
        return false;
    }

    // Heroic standing orders on one member (H-C): what landed on it and how often.
    struct Standing
    {
        std::uint8_t shields = 0;   // landings of Shields Up
        std::uint8_t chase = 0;     // landings of Get Da Little One
        std::uint8_t smash = 0;     // landings of Smash 'Em
    };

    // CK3: the damage cut after `landings` (normal: 50 for 8 s; heroic 50, 60, 70 standing).
    inline float ShieldsPct(bool heroic, std::uint32_t landings)
    {
        if (!landings)
            return 0.f;
        if (!heroic)
            return Tune::kShieldsPct;
        return std::min(Tune::kShieldsHeroicCapPct, Tune::kShieldsPct + Tune::kShieldsStepPct * float(landings - 1));
    }

    // CK4: the speed bonus after `landings` (normal 50; heroic 50, 75, 100 ... to the technical ceiling).
    inline float ChaseSpeedPct(bool heroic, std::uint32_t landings)
    {
        if (!landings)
            return 0.f;
        if (!heroic)
            return Tune::kChaseSpeedPct;
        return std::min(Tune::kChaseSpeedCeilingPct, Tune::kChaseSpeedPct + Tune::kChaseStepPct * float(landings - 1));
    }

    inline bool ChaseSpeedCeilingReached(std::uint32_t landings)
    {
        return landings
            && Tune::kChaseSpeedPct + Tune::kChaseStepPct * float(landings - 1) > Tune::kChaseSpeedCeilingPct;
    }

    // CK5 heroic: a standing Smash every 12 s, 3 s sooner a further landing (technical floor 3 s).
    inline std::uint32_t SmashStandingMs(std::uint32_t landings)
    {
        if (!landings)
            return 0;
        std::uint32_t const cut = Tune::kSmashStandingStepMs * (landings - 1);
        return cut + Tune::kSmashStandingFloorMs >= Tune::kSmashStandingMs ? Tune::kSmashStandingFloorMs
            : Tune::kSmashStandingMs - cut;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // CK7 the Temper, CK8 the favor
    // ----------------------------------------------------------------------------------------------------------------
    inline std::uint32_t TemperStacks(std::uint32_t ogresDead)
    {
        return std::min(ogresDead, Tune::kTemperMaxStacks);
    }

    // His scripted hits (the registry's resolve copies ignore his modifiers, rule 2) carry the Temper by hand.
    inline float TemperMult(std::uint32_t stacks)
    {
        return 1.f + Tune::kTemperPct * float(std::min(stacks, Tune::kTemperMaxStacks)) / 100.f;
    }

    enum class FavorVerdict : std::uint8_t
    {
        Fight,      // the squad still stands, or he is above 10%
        Yield,      // all nineteen dead and he is at or under 10%: he yields
    };

    // CK8: "with all 19 dead he yields at 10%; if the last one dies while he is already under 10%, he yields then".
    constexpr FavorVerdict DecideFavor(std::uint32_t squadAlive, float healthPct)
    {
        return squadAlive == 0 && healthPct <= Tune::kYieldPct ? FavorVerdict::Yield : FavorVerdict::Fight;
    }

    // DamageTaken's clamp: with the squad down a hit never takes him below 1 (the yield is decided on the next tick,
    // never inside the damage hook: KT-DM's contract); with the squad standing he can die (no favor). No health floor
    // while the squad stands (R16: the favor is earned by pulling the ranks early or slowing the damage).
    constexpr std::uint32_t ClampedDamage(std::uint32_t damage, std::uint32_t health, std::uint32_t squadAlive)
    {
        if (squadAlive || damage < health)
            return damage;
        return health > 1 ? health - 1 : 0;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rule 18 numbers (the report quotes them)
    // ----------------------------------------------------------------------------------------------------------------
    // The squad's total by group and difficulty.
    inline std::uint32_t GroupHealth(std::size_t g, bool heroic)
    {
        std::uint32_t total = 0;
        if (g >= kGroupCount)
            return 0;
        for (Kind k : GroupKinds()[g])
            total += (heroic ? Tune::kSquadHealthHeroic : Tune::kSquadHealthNormal)[std::size_t(k)];
        return total;
    }

    inline std::uint32_t SquadHealth(bool heroic)
    {
        std::uint32_t total = 0;
        for (std::size_t g = 0; g < kGroupCount; ++g)
            total += GroupHealth(g, heroic);
        return total;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Da Court, round 3 and the final round (HenchmanMoves.h MOVE_KROMCRUSH_ORDERS; HM14, HM15; hub rulings 102, 103)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Court
    {
        enum class Order : std::uint8_t
        {
            Stomp,      // 10 yd round the Reaver
            CloseIn,    // everything in the circle more than 8 yd from the Reaver
            Split,      // 15 yd cones in front and behind
            Charge,     // from the edge, an 8 yd lane through the middle to the far side
        };
        std::size_t constexpr kOrderCount = 4;

        inline char const* OrderName(Order o)
        {
            switch (o)
            {
                case Order::Stomp:      return "stomp";
                case Order::CloseIn:    return "close-in";
                case Order::Split:      return "split";
                case Order::Charge:     return "charge";
            }
            return "?";
        }

        inline std::uint32_t OrderTag(Order o)
        {
            switch (o)
            {
                case Order::Stomp:      return kTagCourtStomp;
                case Order::CloseIn:    return kTagCourtCloseIn;
                case Order::Split:      return kTagCourtSplit;
                case Order::Charge:     return kTagCourtCharge;
            }
            return 0;
        }

        inline std::uint32_t OrderHitSpell(Order o)
        {
            switch (o)
            {
                case Order::Stomp:      return SPELL_COURT_STOMP_HIT;
                case Order::CloseIn:    return SPELL_COURT_CLOSE_IN_HIT;
                case Order::Split:      return SPELL_COURT_SPLIT_HIT;
                case Order::Charge:     return SPELL_COURT_CHARGE_HIT;
            }
            return 0;
        }

        inline std::uint32_t OrderSignSpell(Order o)
        {
            switch (o)
            {
                case Order::Stomp:      return SPELL_COURT_SIGN_STOMP;
                case Order::CloseIn:    return SPELL_COURT_SIGN_CLOSE_IN;
                case Order::Split:      return SPELL_COURT_SIGN_SPLIT;
                case Order::Charge:     return SPELL_COURT_SIGN_CHARGE;
            }
            return 0;
        }

        inline std::uint8_t OrderText(Order o)
        {
            switch (o)
            {
                case Order::Stomp:      return SAY_COURT_STOMP;
                case Order::CloseIn:    return SAY_COURT_CLOSE_IN;
                case Order::Split:      return SAY_COURT_SPLIT;
                case Order::Charge:     return SAY_COURT_CHARGE;
            }
            return SAY_COURT_STOMP;
        }

        inline char const* OrderYell(Order o)
        {
            switch (o)
            {
                case Order::Stomp:      return "Stomp!";
                case Order::CloseIn:    return "Close in!";
                case Order::Split:      return "Split!";
                case Order::Charge:     return "Charge!";
            }
            return "Stomp!";
        }

        // The geometry (HM14; s7 #26 A: the circle's 35 yd; the bots' bound 34 yd as Kreeg's and Mol'dar's).
        float constexpr kCircleYd = 35.f;
        float constexpr kBoundYd = 34.f;
        float constexpr kLandWithinYd = 12.f;       // "the Reavers land within 12 yd of the middle"
        float constexpr kLandApartYd = 10.f;        // "... and at least 10 yd apart"
        float constexpr kEdgeInsetYd = 1.f;         // a Charge Reaver stands 1 yd inside the edge (on the floor)
        float constexpr kStompYd = 10.f;
        float constexpr kCloseInInnerYd = 8.f;
        float constexpr kSplitYd = 15.f;
        float constexpr kSplitAngleDeg = 60.f;      // s7 #31 A (g)
        float constexpr kChargeWidthYd = 8.f;
        float constexpr kZBandYd = 10.f;            // the circle's floor spread is 3.9 yd (NAVMESH)
        std::uint32_t constexpr kPlaceTries = 64;

        // The clock (beats 2 s apart; the orders shouted 1 s apart, each sign over its Reaver for that second; a
        // 1.5 s wind-up drawn before each strike; "Again!" / "Backwards!" 1 s after the last strike, then 1 s to the
        // replay's first wind-up).
        std::uint32_t constexpr kJumpMs = 1500;
        std::uint32_t constexpr kCallMs = 1000;
        std::uint32_t constexpr kLiveMs = 1500;
        std::uint32_t constexpr kSpacingMs = 2000;
        std::uint32_t constexpr kReplayGapMs = 1000;
        std::uint32_t constexpr kReplayCallMs = 1000;
        std::uint32_t constexpr kJumpOutMs = 1000;
        std::uint32_t constexpr kEndSlackMs = 1000;     // DungeonKit::CalledCombination::kEndSlackMs
        std::uint32_t constexpr kTickMs = 100;
        static_assert(kLiveMs >= DireMaulRework::kWarningFloorMs, "rule 24: the wind-up is the replay's warning");
        static_assert(kSpacingMs >= kLiveMs, "a wind-up never starts before the previous strike");

        float constexpr kHitPctHardMode = 90.f;     // "A beat that hits is 90%"
        float constexpr kHitPctOther = 70.f;        // hardMode false (no fight uses it; heroic Smash's value)

        // The wave a call runs (args.beat): round 3's first wave (3 Reavers, a replay), its second (5, a replay),
        // the final round's beat 5 (3, no replay: beats 6 to 8 carry it out). Any other beat: the first wave's form.
        std::uint32_t constexpr kBeatWaveOne = 1;
        std::uint32_t constexpr kBeatWaveTwo = 2;
        std::uint32_t constexpr kBeatFinalRound = 5;

        struct Wave
        {
            std::uint32_t reavers = 3;
            bool replay = true;
        };

        constexpr Wave WaveOf(std::uint32_t beat)
        {
            if (beat == kBeatWaveTwo)
                return { 5, true };
            if (beat == kBeatFinalRound)
                return { 3, false };
            return { 3, true };
        }

        // The wave's orders, one a Reaver: three different ones on a wave of three; on a wave of five all four
        // and one repeated (hub ruling 102 "orders repeat"). Never more than two Charges.
        inline std::vector<Order> PickOrders(std::uint32_t count, RandomIndexFn const& rnd)
        {
            std::vector<Order> pool{ Order::Stomp, Order::CloseIn, Order::Split, Order::Charge };
            std::vector<Order> out;
            while (out.size() < count && !pool.empty())
            {
                std::size_t const i = rnd(pool.size());
                out.push_back(pool[i]);
                pool.erase(pool.begin() + std::ptrdiff_t(i));
            }
            while (out.size() < count)
                out.push_back(Order(rnd(kOrderCount - 1)));     // a repeat: Stomp, Close in or Split (no 2nd Charge
                                                                // lane of a wave crossing the first at random)
            // Shuffle the call order (Fisher-Yates on the same source).
            for (std::size_t i = out.size(); i > 1; --i)
                std::swap(out[i - 1], out[rnd(i)]);
            return out;
        }

        struct ReaverSpot
        {
            Order order = Order::Stomp;
            Vec2 at;
            float facing = 0.f;     // radians; a Charge Reaver faces the middle
        };

        // Where each Reaver lands (rule 44: inside the circle; rule 45: every beat leaves a safe point).
        //   - a Charge Reaver: on the edge (kCircleYd - kEdgeInsetYd), at a random bearing at least kLandApartYd from
        //     the other Charge Reavers, facing the middle;
        //   - every other: within kLandWithinYd of the middle and at least kLandApartYd from the others that land
        //     inside (random tries; then a ring of radius 9 yd at a random turn, which spaces five 10.6 yd apart).
        // `onFloor` vetoes a spot (the engine's floor check; empty: every spot is floor).
        inline std::vector<ReaverSpot> PlaceReavers(Vec2 center, std::vector<Order> const& orders,
            RandomIndexFn const& rnd, std::function<bool(Vec2)> const& onFloor = {})
        {
            auto frac = [&rnd](std::size_t steps) { return float(rnd(steps)) / float(steps); };
            auto floorOk = [&onFloor](Vec2 p) { return !onFloor || onFloor(p); };
            std::vector<ReaverSpot> out(orders.size());
            std::vector<std::size_t> inner;
            for (std::size_t i = 0; i < orders.size(); ++i)
            {
                out[i].order = orders[i];
                if (orders[i] != Order::Charge)
                {
                    inner.push_back(i);
                    continue;
                }
                float const r = kCircleYd - kEdgeInsetYd;
                Vec2 best = DungeonKit::Advance(center, 0.f, r);
                for (std::uint32_t t = 0; t < kPlaceTries; ++t)
                {
                    Vec2 const p = DungeonKit::Advance(center, frac(360) * DungeonKit::kTwoPi, r);
                    bool clear = floorOk(p);
                    for (std::size_t j = 0; j < i && clear; ++j)
                        if (out[j].order == Order::Charge && DungeonKit::Distance(out[j].at, p) < kLandApartYd)
                            clear = false;
                    best = p;
                    if (clear)
                        break;
                }
                out[i].at = best;
                out[i].facing = DungeonKit::BearingTo(best, center);
            }
            bool placed = false;
            for (std::uint32_t t = 0; t < kPlaceTries && !placed; ++t)
            {
                placed = true;
                for (std::size_t n = 0; n < inner.size() && placed; ++n)
                {
                    bool ok = false;
                    for (std::uint32_t k = 0; k < kPlaceTries && !ok; ++k)
                    {
                        float const r = kLandWithinYd * std::sqrt(frac(1000));
                        Vec2 const p = DungeonKit::Advance(center, frac(360) * DungeonKit::kTwoPi, r);
                        ok = floorOk(p);
                        for (std::size_t m = 0; m < n && ok; ++m)
                            if (DungeonKit::Distance(out[inner[m]].at, p) < kLandApartYd)
                                ok = false;
                        if (ok)
                            out[inner[n]].at = p;
                    }
                    placed = ok;
                }
            }
            if (!placed)
            {
                float const turn = frac(360) * DungeonKit::kTwoPi;
                for (std::size_t n = 0; n < inner.size(); ++n)
                    out[inner[n]].at = DungeonKit::Advance(center, turn + DungeonKit::kTwoPi * float(n)
                        / float(std::max<std::size_t>(1, inner.size())), 9.f);
            }
            for (std::size_t i : inner)
                out[i].facing = frac(360) * DungeonKit::kTwoPi;
            return out;
        }

        // The combination's frame: origin the circle's middle, facing 0 (so forward = +x, left = +y: a map point
        // p sits at forward p.x - center.x, left p.y - center.y).
        inline DungeonKit::ComboFrame Frame(Vec2 center, float z)
        {
            DungeonKit::ComboFrame f;
            f.origin = center;
            f.z = z;
            f.facing = 0.f;
            return f;
        }

        // A Reaver's shapes on that frame (one, two for Split).
        inline std::vector<DungeonKit::ComboShapeDef> ShapesOf(ReaverSpot const& s, Vec2 center)
        {
            using DungeonKit::ComboShapeDef;
            float const fwd = s.at.x - center.x;
            float const left = s.at.y - center.y;
            float const deg = s.facing * 180.f / DungeonKit::kPi;
            switch (s.order)
            {
                case Order::Stomp:
                    return { ComboShapeDef::Circle(fwd, left, kStompYd) };
                case Order::CloseIn:
                    return { ComboShapeDef::Donut(fwd, left, kCloseInInnerYd,
                        kCircleYd + DungeonKit::Distance(s.at, center) + 1.f) };
                case Order::Split:
                    return { ComboShapeDef::Cone(fwd, left, deg, kSplitAngleDeg, kSplitYd),
                        ComboShapeDef::Cone(fwd, left, deg + 180.f, kSplitAngleDeg, kSplitYd) };
                case Order::Charge:
                    return { ComboShapeDef::Rect(fwd, left, deg, 2.f * (kCircleYd - kEdgeInsetYd), kChargeWidthYd) };
            }
            return {};
        }

        // The far side of a Charge Reaver's lane (where it ends its charge).
        inline Vec2 ChargeEnd(ReaverSpot const& s, Vec2 center)
        {
            return DungeonKit::Advance(center, DungeonKit::BearingTo(s.at, center), kCircleYd - kEdgeInsetYd);
        }

        inline DungeonKit::ComboTiming FirstChainTiming()
        {
            DungeonKit::ComboTiming t;
            t.mode = DungeonKit::ComboCallMode::Sequential;
            t.callMs = kCallMs;
            t.liveMs = kLiveMs;
            t.spacingMs = kSpacingMs;
            return t;
        }

        inline DungeonKit::ComboTiming ReplayTiming()
        {
            DungeonKit::ComboTiming t;
            t.mode = DungeonKit::ComboCallMode::AllAtOnce;
            t.callMs = kReplayCallMs;
            t.liveMs = kLiveMs;
            t.spacingMs = kSpacingMs;
            return t;
        }

        // The replay's punch order: "Again!" the same, "Backwards!" reversed.
        inline std::vector<std::size_t> ReplayOrder(std::size_t punches, bool backwards)
        {
            std::vector<std::size_t> out(punches);
            for (std::size_t i = 0; i < punches; ++i)
                out[i] = backwards ? punches - 1 - i : i;
            return out;
        }

        // When each phase starts, in ms from the move's call, and how long the whole move runs.
        struct Clock
        {
            std::uint32_t firstStart = 0;       // the Reavers have landed: the first chain's calls begin
            std::uint32_t firstLast = 0;        // its last strike
            std::uint32_t replayYell = 0;       // "Again!" / "Backwards!" (0: no replay)
            std::uint32_t replayStart = 0;
            std::uint32_t replayLast = 0;
            std::uint32_t jumpOut = 0;          // the Reavers leap out
            std::uint32_t total = 0;            // the return value
        };

        inline Clock ClockOf(std::uint32_t reavers, bool replay)
        {
            Clock c;
            c.firstStart = kJumpMs;
            c.firstLast = c.firstStart + DungeonKit::ComboLength(FirstChainTiming(), reavers);
            std::uint32_t last = c.firstLast;
            if (replay)
            {
                c.replayYell = c.firstLast + kReplayGapMs;
                c.replayStart = c.replayYell;
                c.replayLast = c.replayStart + DungeonKit::ComboLength(ReplayTiming(), reavers);
                last = c.replayLast;
            }
            c.jumpOut = last + kJumpOutMs;
            c.total = c.jumpOut + kJumpOutMs;
            return c;
        }
    }
}

#endif
