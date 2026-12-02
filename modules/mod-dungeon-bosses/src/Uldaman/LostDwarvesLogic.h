/*
 * mod-dungeon-bosses, Uldaman D2: the Lost Dwarves (Baelog 6906, Eric "The Swift" 6907, Olaf 6908), the pure,
 * host-testable part (no engine headers; tests/uldaman_dwarves_test.cpp). The spell ids of kSpellsLostDwarves
 * (214780-214819), the registry tags (the uldaman-shapes drill's Lost Dwarves block 20-39, LESSONS A.3 #4), the text
 * groups, the start gossip, the tuning (`namespace Tune`, handoff section 3.5 rule 24) and the rules a host test pins:
 * the rotation order (Olaf, Baelog, Eric), the heroic play by who stands out back, Eric's lap bearing (section 7
 * #26 (b)), the spot beside the active dwarf for Olaf's Guard, the Over the Top shadow (section 7 #11 A), the
 * distinct picks, the Guard's damage cut and the beat clocks (rule 11).
 *
 * Build spec: docs/dungeons/uldaman-rework.md "## The Lost Dwarves" (LD1-LD8, Build spec 713), rulings 12, 13, 14 and
 * 36 (the heroic unchanged); handoff section 3.5 row D2, rules 1-47 and the kick and dispel table, sections 3.6, 3.8
 * (the dish), 3.9 row 3, section 7 #5 A, #9 A, #10 A, #11 A, #12 A, #24 A, #25 A, #26 (b) A, section 10. Health is
 * UldamanRework.h Health::kLostDwarvesPool: never restated here.
 *
 * No stock code is mirrored: the stock units ran SmartAI 6906-6908 (Shoot 15620, Strike 14516, Rushing Charge 6268,
 * Shield Slam 8242; dropped by rev_skeleton_uldaman.sql). Strike, Rushing Charge and Shield Slam stay the stock spells
 * on normal (cast, never edited: rule 16); everything else is a new row in the slice.
 */

#ifndef MOD_DUNGEON_BOSSES_ULDAMAN_LOSTDWARVES_LOGIC_H
#define MOD_DUNGEON_BOSSES_ULDAMAN_LOSTDWARVES_LOGIC_H

#include "UldamanRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace UldamanDwarves
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;
    using UldamanRework::kSpellsLostDwarves;
    using UldamanRework::kWarningFloorMs;

    // Every spell of this WP sits in this slice (UldamanRework.h; ids.yaml reservation `uldaman`).
    inline constexpr UldamanRework::IdSlice kSpellSlice = kSpellsLostDwarves;

    // Declared in apps/dbc-tools source/npcs/uldaman/lost_dwarves.py (same ids; lib/test_uldaman_dwarves.py pins each
    // name to its offset).
    enum LostDwarvesSpells : std::uint32_t
    {
        SPELL_SWITCH_VIKING         = kSpellSlice.first + 0,    // LD1: the active dwarf's marker (DUMMY, shown)
        SPELL_STRIKE_HEROIC         = kSpellSlice.first + 1,    // LD1a heroic: Baelog's Strike, the script's number
        SPELL_SHIELD_SLAM_HEROIC    = kSpellSlice.first + 2,    // LD1a heroic: Olaf's Shield Slam, + a 2 s stun
        SPELL_ARROW_VOLLEY_HIT      = kSpellSlice.first + 3,    // LD2: resolve copy (Physical)
        SPELL_ARROW_VOLLEY_LOOK     = kSpellSlice.first + 4,    // LD2: the arrows on a circle's spot (dest, look)
        SPELL_HEADBUTT_LAPS_HIT     = kSpellSlice.first + 5,    // LD3: resolve copy (Physical)
        SPELL_HEADBUTT_CHARGE_LOOK  = kSpellSlice.first + 6,    // LD3 / LD6 / LD8: Eric's run (self, look)
        SPELL_HEADBUTT_IMPACT_LOOK  = kSpellSlice.first + 7,    // LD3 / LD8: the impact on a player (rider, look)
        SPELL_OLAFS_GUARD           = kSpellSlice.first + 8,    // LD4: his raised shield while out back (DUMMY)
        SPELL_GUARD_RAISE_LOOK      = kSpellSlice.first + 9,    // LD4: the shield at each turn (self, look)
        SPELL_SHIELD_BASH           = kSpellSlice.first + 10,   // LD4: the pulse on a player inside (script hit)
        SPELL_SHIELDED_OFF          = kSpellSlice.first + 11,   // LD4: the player's debuff while inside (DUMMY)
        SPELL_CALL_SHIELD_BOUNCE    = kSpellSlice.first + 12,   // LD5 heroic: Olaf's call, 2 s Arcane, kickable
        SPELL_CALL_OVER_THE_TOP     = kSpellSlice.first + 13,   // LD5 heroic: Baelog's call
        SPELL_CALL_PIN_AND_CHARGE   = kSpellSlice.first + 14,   // LD5 heroic: Eric's call
        SPELL_DAZED                 = kSpellSlice.first + 15,   // LD5 kicked: the caller, 4 s, +25% damage taken
        SPELL_SHIELD_BOUNCE_HIT     = kSpellSlice.first + 16,   // LD6: resolve copy (Physical)
        SPELL_SHIELD_BOUNCE_LOOK    = kSpellSlice.first + 17,   // LD6: the burst on Olaf (self, look)
        SPELL_OVER_THE_TOP_HIT      = kSpellSlice.first + 18,   // LD7: resolve copy (Physical), outside the shadow
        SPELL_OVER_THE_TOP_LOOK     = kSpellSlice.first + 19,   // LD7: the arrows on a player hit (rider, look)
        SPELL_PIN                   = kSpellSlice.first + 20,   // LD8: the 1.5 s root (not dispellable)
        SPELL_PIN_HIT               = kSpellSlice.first + 21,   // LD8: the pinned player's 30% (script hit)
        SPELL_CHARGE_HIT            = kSpellSlice.first + 22,   // LD8: resolve copy (Physical), the line
        // kSpellSlice.first + 23 .. kSpellSlice.last (214803-214819): spare
    };
    std::uint32_t constexpr kSpellCount = 23;
    static_assert(kSpellSlice.Contains(SPELL_SWITCH_VIKING) && kSpellSlice.Contains(SPELL_CHARGE_HIT),
        "the Lost Dwarves' spells sit in the slice");

    // The stock spells kept as they are (rule 16: cast, never edited). Normal only for Strike and Shield Slam (heroic
    // casts the copies above); Rushing Charge on both.
    std::uint32_t constexpr SPELL_STOCK_STRIKE = 14516;
    std::uint32_t constexpr SPELL_STOCK_SHIELD_SLAM = 8242;
    std::uint32_t constexpr SPELL_STOCK_RUSHING_CHARGE = 6268;

    // Registry tags: the uldaman-shapes drill's Lost Dwarves block (BM MechanicDrill.h kUlTag* 20-29, WP-G1; change
    // both together, LESSONS A.3 #4). 20 (the tank on the outgoing dwarf) and 26 (a play call nobody kicked) are the
    // drill's own judges: the live fight registers nothing under them. 30 (Pin and Charge's line) is live only (G1 row
    // 3 does not drill it). 21, 31-39: spare.
    enum LostDwarvesTags : std::uint32_t
    {
        TAG_ACTIVE              = 20,   // drill only
        TAG_GUARD               = 22,   // LD4: Olaf's Guard cone
        TAG_GUARD_FLOOR         = 23,   // LD4: the cone's look ahead over a turn
        TAG_VOLLEY              = 24,   // LD2: a 5 yd Arrow Volley circle
        TAG_LAPS                = 25,   // LD3: a 3 yd lap line
        TAG_PLAY                = 26,   // drill only
        TAG_BOUNCE              = 27,   // LD6: an 8 yd burst round Olaf
        TAG_OVER_THE_TOP        = 28,   // LD7: the 6 yd shadow behind Olaf (Stack)
        TAG_OVER_THE_TOP_HIT    = 29,   // LD7: the 60% outside the shadow (Donut)
        TAG_PIN_CHARGE          = 30,   // LD8: Eric's charge line (live only)
    };

    // The tag table the drill shares (lib/test_uldaman_dwarves.py diffs it against MechanicDrill.h when BM_SRC is
    // set).
    struct DrillTag
    {
        std::uint32_t tag;
        char const* drillName;
    };
    inline constexpr std::array<DrillTag, 9> kDrillTags{ {
        { TAG_ACTIVE, "kUlTagActive" },
        { TAG_GUARD, "kUlTagGuard" },
        { TAG_GUARD_FLOOR, "kUlTagGuardFloor" },
        { TAG_VOLLEY, "kUlTagVolley" },
        { TAG_LAPS, "kUlTagLaps" },
        { TAG_PLAY, "kUlTagPlay" },
        { TAG_BOUNCE, "kUlTagBounce" },
        { TAG_OVER_THE_TOP, "kUlTagOverTop" },
        { TAG_OVER_THE_TOP_HIT, "kUlTagOverTopHit" },
    } };

    // Texts (creature_text, SP's lines as they are: none of the three has stock rows; rev_lost_dwarves_uldaman.sql).
    // Each dwarf's own groups.
    enum OlafTexts : std::uint8_t
    {
        SAY_OLAF_AGGRO          = 0,    // yell "We found it first! Get your own!"
        SAY_OLAF_SWAP           = 1,    // yell "Your turn, Baelog!"
        SAY_OLAF_CALL           = 2,    // yell "Olaf, shield! Eric, go!" (Shield Bounce)
        EMOTE_OLAF_DAZED        = 3,    // 41
    };
    enum BaelogTexts : std::uint8_t
    {
        SAY_BAELOG_SWAP         = 0,    // yell "Your turn, Eric!"
        SAY_BAELOG_CALL         = 1,    // yell "Shield up, Olaf! Over the top!"
        EMOTE_BAELOG_DAZED      = 2,    // 41
        SAY_BAELOG_DEATH        = 3,    // yell "Lost... again..."
    };
    enum EricTexts : std::uint8_t
    {
        SAY_ERIC_SWAP           = 0,    // yell "Your turn, Olaf!"
        SAY_ERIC_CALL           = 1,    // yell "Pin 'im, Baelog! I'm going in!"
        EMOTE_ERIC_DAZED        = 2,    // 41
    };

    // The start (section 7 #12 A): Baelog's gossip "We came for that Medallion." (rev_lost_dwarves_uldaman.sql).
    std::uint32_t constexpr kGossipMenuStart = 5300023;
    std::uint32_t constexpr kNpcTextStart = 900030;
    std::uint32_t constexpr kGossipOptionStart = 0;
    // Friendly to both factions until the start; hostile to both in the fight (s7 #12 A). 35 is the template faction
    // (lost_dwarves.py), 14 the kit's hostile faction (hostile to players only).
    std::uint32_t constexpr kFactionIdle = 35;
    std::uint32_t constexpr kFactionFight = 14;

    // `.dbtest uldaman dwarves <mechanic>` (DoAction on Baelog) and the test reads (GetData).
    enum DwarvesActions : std::int32_t
    {
        ACTION_TEST_SWAP            = 1,    // the next swap now
        ACTION_TEST_VOLLEY          = 2,    // Arrow Volley now (from Baelog, wherever he stands)
        ACTION_TEST_LAPS            = 3,    // a lap now (Eric out back)
        ACTION_TEST_TURN            = 4,    // Olaf's Guard turns now (Olaf out back)
        ACTION_TEST_PLAY            = 5,    // the play of the dwarves out back now (any difficulty)
    };

    enum DwarvesData : std::uint32_t
    {
        DATA_TEST_FIGHTING      = 1,
        DATA_TEST_SWAPS         = 2,
        DATA_TEST_PLAYS         = 3,
        DATA_TEST_KICKED        = 4,
    };

    std::uint32_t constexpr kPointRun = 1;      // MoveCharge id of Eric's laps, bounces and charge

    // ----------------------------------------------------------------------------------------------------------------
    // The three dwarves (LD1: the rotation order Olaf, Baelog, Eric)
    // ----------------------------------------------------------------------------------------------------------------
    enum class Dwarf : std::uint8_t
    {
        Olaf = 0,
        Baelog = 1,
        Eric = 2,
    };
    std::size_t constexpr kDwarfCount = 3;
    inline constexpr std::array<Dwarf, kDwarfCount> kRotation{ { Dwarf::Olaf, Dwarf::Baelog, Dwarf::Eric } };

    constexpr std::uint32_t EntryOf(Dwarf d)
    {
        switch (d)
        {
            case Dwarf::Olaf:
                return UldamanRework::NPC_OLAF;
            case Dwarf::Baelog:
                return UldamanRework::NPC_BAELOG;
            default:
                return UldamanRework::NPC_ERIC;
        }
    }

    constexpr std::optional<Dwarf> DwarfOf(std::uint32_t entry)
    {
        switch (entry)
        {
            case UldamanRework::NPC_OLAF:
                return Dwarf::Olaf;
            case UldamanRework::NPC_BAELOG:
                return Dwarf::Baelog;
            case UldamanRework::NPC_ERIC:
                return Dwarf::Eric;
            default:
                return std::nullopt;
        }
    }

    constexpr char const* NameOf(Dwarf d)
    {
        switch (d)
        {
            case Dwarf::Olaf:
                return "olaf";
            case Dwarf::Baelog:
                return "baelog";
            default:
                return "eric";
        }
    }

    // The next dwarf in the order (who the active one calls in).
    constexpr Dwarf NextOf(Dwarf d)
    {
        return kRotation[(static_cast<std::size_t>(d) + 1) % kDwarfCount];
    }

    // The swap yell of the outgoing dwarf ("Your turn, <next>!").
    constexpr std::uint8_t SwapTextOf(Dwarf outgoing)
    {
        switch (outgoing)
        {
            case Dwarf::Olaf:
                return SAY_OLAF_SWAP;
            case Dwarf::Baelog:
                return SAY_BAELOG_SWAP;
            default:
                return SAY_ERIC_SWAP;
        }
    }

    constexpr std::uint8_t DazedTextOf(Dwarf caller)
    {
        switch (caller)
        {
            case Dwarf::Olaf:
                return EMOTE_OLAF_DAZED;
            case Dwarf::Baelog:
                return EMOTE_BAELOG_DAZED;
            default:
                return EMOTE_ERIC_DAZED;
        }
    }

    // What a dwarf does out back (LD2-LD4).
    enum class Specialty : std::uint8_t
    {
        Guard = 0,      // Olaf: LD4
        Volley = 1,     // Baelog: LD2
        Laps = 2,       // Eric: LD3
    };

    constexpr Specialty SpecialtyOf(Dwarf d)
    {
        return static_cast<Specialty>(static_cast<std::uint8_t>(d));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // LD5 heroic: the plays, by who stands out back (the two who are not active)
    // ----------------------------------------------------------------------------------------------------------------
    enum class Play : std::uint8_t
    {
        None = 0,
        ShieldBounce = 1,   // LD6: Olaf and Eric out back, Olaf calls
        OverTheTop = 2,     // LD7: Olaf and Baelog out back, Baelog calls
        PinAndCharge = 3,   // LD8: Baelog and Eric out back, Eric calls
    };

    struct PlayPick
    {
        Play play = Play::None;
        Dwarf caller = Dwarf::Olaf;
    };

    // SP Heroic: the active dwarf decides the pair out back, the pair decides the play and its caller.
    constexpr PlayPick PlayFor(Dwarf active)
    {
        switch (active)
        {
            case Dwarf::Baelog:
                return { Play::ShieldBounce, Dwarf::Olaf };
            case Dwarf::Eric:
                return { Play::OverTheTop, Dwarf::Baelog };
            default:
                return { Play::PinAndCharge, Dwarf::Eric };
        }
    }

    constexpr std::uint32_t CallSpellOf(Play play)
    {
        switch (play)
        {
            case Play::ShieldBounce:
                return SPELL_CALL_SHIELD_BOUNCE;
            case Play::OverTheTop:
                return SPELL_CALL_OVER_THE_TOP;
            case Play::PinAndCharge:
                return SPELL_CALL_PIN_AND_CHARGE;
            default:
                return 0;
        }
    }

    constexpr std::uint8_t CallTextOf(Play play)
    {
        switch (play)
        {
            case Play::ShieldBounce:
                return SAY_OLAF_CALL;
            case Play::OverTheTop:
                return SAY_BAELOG_CALL;
            default:
                return SAY_ERIC_CALL;
        }
    }

    constexpr char const* NameOf(Play play)
    {
        switch (play)
        {
            case Play::ShieldBounce:
                return "shield-bounce";
            case Play::OverTheTop:
                return "over-the-top";
            case Play::PinAndCharge:
                return "pin-and-charge";
            default:
                return "none";
        }
    }

    // Does the play use this dwarf (the caller and its partner)? Eric's laps and Olaf's re-placement wait for it.
    constexpr bool PlayUses(Play play, Dwarf d)
    {
        switch (play)
        {
            case Play::ShieldBounce:
                return d == Dwarf::Olaf || d == Dwarf::Eric;
            case Play::OverTheTop:
                return d == Dwarf::Olaf || d == Dwarf::Baelog;
            case Play::PinAndCharge:
                return d == Dwarf::Baelog || d == Dwarf::Eric;
            default:
                return false;
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The dish (handoff section 3.8, appendix D2; NAVMESH dwarves.out, [navmesh estimate])
    // ----------------------------------------------------------------------------------------------------------------
    inline constexpr Vec2 kRoomCentroid{ -355.1f, 126.3f };
    // The long axis runs along +y (bearing 83 degrees, toward the west end at y 146; 263 toward the east end at y 105):
    // the only bearings with 25+ yd of floor (section 7 #26 (b): a lap is aimed along the room when a wall is nearer).
    float constexpr kLongAxisDeg = 83.f;
    // The two room ends Baelog shoots from (s3.8: east 14-16 yd wide, west 18). The east spot keeps 3.8 yd from the
    // east tip's open drops at (-351, 109) and (-349, 111) and 3.5 yd from Baelog's Chest (rule 47); the west one 3.6
    // yd from the Mithril Deposit. Floor z is read in the engine.
    inline constexpr std::array<Vec2, 2> kOutBackEnds{ { { -352.5f, 112.5f }, { -357.0f, 142.0f } } };

    constexpr float DegToRad(float deg)
    {
        return deg * DungeonKit::kPi / 180.f;
    }

    constexpr char const* EndName(std::uint8_t end)
    {
        return end == 0 ? "east" : "west";
    }

    // The end farther from the active dwarf (Baelog's spot out back): 0 east, 1 west.
    inline std::uint8_t FartherEnd(Vec2 active)
    {
        return DungeonKit::Distance(active, kOutBackEnds[0]) >= DungeonKit::Distance(active, kOutBackEnds[1]) ? 0 : 1;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (rule 24: every percent a static constexpr, timers named, the 1.5 s floor asserted; section 7 #25 A: the
    // spec's placeholders as written)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // LD1 Switch Viking: the swap, the yell 2 s ahead (the tank's warning), held up to 8 s by a play in progress
        // (the longest play, Shield Bounce, runs 2 s of call and about 6 s of bursts).
        NH<std::uint32_t> constexpr kSwapEveryMs{ 20000, 15000 };
        std::uint32_t constexpr kSwapCallAheadMs = 2000;
        std::uint32_t constexpr kSwapMaxHoldMs = 8000;
        float constexpr kEngageYd = 60.f;               // the start: every player this close is engaged

        // LD1a the tank kits (the stock timers, the active turn only; heroic 10% of the tank row per Strike or Shield
        // Slam, the script's base point).
        std::uint32_t constexpr kStrikeFirstMinMs = 4000;
        std::uint32_t constexpr kStrikeFirstMaxMs = 7000;
        std::uint32_t constexpr kStrikeEveryMinMs = 9000;
        std::uint32_t constexpr kStrikeEveryMaxMs = 13000;
        std::uint32_t constexpr kShieldSlamFirstMinMs = 3000;
        std::uint32_t constexpr kShieldSlamFirstMaxMs = 5000;
        std::uint32_t constexpr kShieldSlamEveryMinMs = 8000;
        std::uint32_t constexpr kShieldSlamEveryMaxMs = 11000;
        std::uint32_t constexpr kShieldSlamStunMs = 2000;
        std::uint32_t constexpr kRushingChargeFirstMinMs = 1000;
        std::uint32_t constexpr kRushingChargeFirstMaxMs = 3000;
        std::uint32_t constexpr kRushingChargeEveryMinMs = 7000;
        std::uint32_t constexpr kRushingChargeEveryMaxMs = 9000;
        float constexpr kHeroicTankHitPct = 10.f;
        std::uint32_t constexpr kKitRetryMs = 1000;

        // LD2 Arrow Volley (Baelog out back): two 5 yd circles under two players, tank included, 2 s, 35% / 45%,
        // Weakened; 3 s into his turn at the side, then every 6 s.
        std::uint32_t constexpr kVolleyFirstMs = 3000;
        std::uint32_t constexpr kVolleyEveryMs = 6000;
        std::uint32_t constexpr kVolleyWarnMs = 2000;
        std::uint32_t constexpr kVolleyTargets = 2;
        float constexpr kVolleyYd = 5.f;
        NH<float> constexpr kVolleyPct{ 35.f, 45.f };

        // LD3 Headbutt Laps (Eric out back): a 3 yd line from Eric through a player (tank included) to the wall, 1.5 s,
        // 30% / 45%, Weakened; 2 s into his turn at the side, then every 5 s. He runs it at 20 yd/s and the hit rides
        // his body (Projectile + ProjectileUnit). At least 10 yd, else aimed along the room (s7 #26 (b)); the end 2 yd
        // short of a wall or a drop (rule 47).
        std::uint32_t constexpr kLapsFirstMs = 2000;
        std::uint32_t constexpr kLapsEveryMs = 5000;
        std::uint32_t constexpr kLapsWarnMs = 1500;
        float constexpr kLapsWidthYd = 3.f;
        float constexpr kLapsMinYd = 10.f;
        float constexpr kLapsMaxYd = 40.f;
        float constexpr kLapsShortestYd = 4.f;          // a lap shorter than this is skipped (Eric is cornered)
        float constexpr kLapsWallMarginYd = 2.f;
        float constexpr kLapsProbeStepYd = 2.5f;        // the floor probe steps back this far past a drop
        float constexpr kLapsSpeed = 20.f;
        std::uint32_t constexpr kLapsRetryMs = 1000;
        NH<float> constexpr kLapsPct{ 30.f, 45.f };

        // LD4 Olaf's Guard (Olaf out back): a 120 degree, 10 yd cone beside the active dwarf, turned every 8 s toward
        // the most players in a 2 s step; a Shield Bash every 2 s inside (15% / 25%, no Weakened); players inside deal
        // 75% less damage to the three. Olaf keeps 5 yd from the active dwarf, re-placed once he is 4 yd off his spot.
        float constexpr kGuardDeg = 120.f;
        float constexpr kGuardYd = 10.f;
        std::uint32_t constexpr kGuardTurnEveryMs = 8000;
        std::uint32_t constexpr kGuardTurnMs = 2000;
        std::uint32_t constexpr kGuardPulseMs = 2000;
        std::uint32_t constexpr kGuardLookAheadMs = 2000;
        NH<float> constexpr kGuardBashPct{ 15.f, 25.f };
        std::uint32_t constexpr kGuardCutPct = 75;
        std::uint32_t constexpr kShieldedOffMs = 2500;
        float constexpr kGuardSideYd = 5.f;
        float constexpr kGuardReplaceYd = 4.f;
        std::uint32_t constexpr kGuardCheckMs = 1000;
        float constexpr kGuardZBandYd = 6.f;

        // LD5 the heroic plays: every 25 s from 12 s, a 2 s Arcane call (the interrupt list, priority 2); kicked: the
        // caller Dazed 4 s (+25% damage taken).
        std::uint32_t constexpr kPlayFirstMs = 12000;
        std::uint32_t constexpr kPlayEveryMs = 25000;
        std::uint32_t constexpr kCallCastMs = 2000;
        std::uint32_t constexpr kCallLostMs = 1000;     // a call with no callback this long after its bar: lost
        std::uint32_t constexpr kPlayRetryMs = 1000;
        std::uint8_t constexpr kCallKickPriority = 2;
        std::uint32_t constexpr kDazedMs = 4000;
        std::uint32_t constexpr kDazedTakenPct = 25;

        // LD6 Shield Bounce: three 8 yd bursts round Olaf, each shown 1.5 s before it, 2 s apart, 45%, Weakened. Eric
        // runs back to the wall (up to 10 yd from Olaf) in 0.45 s after each.
        std::uint32_t constexpr kBounceCount = 3;
        std::uint32_t constexpr kBounceEveryMs = 2000;
        std::uint32_t constexpr kBounceWarnMs = 1500;
        float constexpr kBounceYd = 8.f;
        float constexpr kBouncePct = 45.f;
        float constexpr kBounceWallYd = 10.f;
        std::uint32_t constexpr kBounceBackMs = 450;

        // LD7 Over the Top (s7 #11 A): a Stack on a 6 yd disc 5 yd behind Olaf (away from Baelog) and a 60% hit
        // outside it (no Weakened: over 50%), 3 s.
        std::uint32_t constexpr kOverTopWarnMs = 3000;
        float constexpr kShadowYd = 6.f;
        float constexpr kShadowBehindYd = 5.f;
        float constexpr kOverTopOuterYd = 60.f;
        float constexpr kOverTopPct = 60.f;
        std::uint32_t constexpr kShieldTurnMs = 1000;   // the Guard turns to face Baelog as the shield is planted

        // LD8 Pin and Charge: Baelog roots a player (tank included) 1.5 s; Eric charges the 3 yd line to him; the
        // pinned player takes 30%, anyone else in the line 45% and Weakened.
        std::uint32_t constexpr kPinMs = 1500;
        std::uint32_t constexpr kChargeWarnMs = 1500;
        float constexpr kChargeWidthYd = 3.f;
        float constexpr kChargeSpeed = 20.f;
        float constexpr kPinHitPct = 30.f;
        float constexpr kChargePct = 45.f;

        static_assert(kVolleyWarnMs >= kWarningFloorMs && kLapsWarnMs >= kWarningFloorMs
            && kBounceWarnMs >= kWarningFloorMs && kOverTopWarnMs >= kWarningFloorMs
            && kChargeWarnMs >= kWarningFloorMs && kCallCastMs >= kWarningFloorMs,
            "SYS 4: no hit under a 1.5 s warning");
        // RB-29: a repeat's cadence is at least its warning + 0.5 s.
        static_assert(kVolleyEveryMs >= kVolleyWarnMs + 500 && kLapsEveryMs >= kLapsWarnMs + 500
            && kBounceEveryMs >= kBounceWarnMs + 500, "cadence >= warning + 0.5 s");
        static_assert(kGuardTurnEveryMs >= kGuardTurnMs + 500, "a Guard turn ends before the next");
        static_assert(kPinMs >= kChargeWarnMs, "the pinned player is held until the line's warning ends");
        static_assert(kCallCastMs + (kBounceCount - 1) * kBounceEveryMs + kBounceWarnMs + kBounceBackMs
            <= kSwapMaxHoldMs, "the longest play fits inside the swap's hold");
        static_assert(kVolleyPct.heroic < 50.f && kLapsPct.heroic < 50.f && kBouncePct < 50.f && kChargePct < 50.f
            && kOverTopPct >= 50.f, "Weakened only on the hits under 50% (SYS)");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Pure rules
    // ----------------------------------------------------------------------------------------------------------------

    // Rule 11 (RB-17): the next due time of a beat: one period after the last due, never sooner than half a period
    // from now (a late beat does not fire twice in a row and never starves the others).
    constexpr std::uint32_t NextDue(std::uint32_t due, std::uint32_t period, std::uint32_t now)
    {
        return std::max(due + period, now + period / 2);
    }

    // LD4: what a hit on any of the three is worth from a player inside Olaf's Guard (75% less).
    constexpr std::uint32_t GuardCut(std::uint32_t damage)
    {
        return static_cast<std::uint32_t>(static_cast<std::uint64_t>(damage) * (100 - Tune::kGuardCutPct) / 100);
    }

    // `count` distinct indices out of `n` (fewer when n is smaller), deterministic in `roll` (the engine's urand):
    // the volley's two players, tank included.
    inline std::vector<std::size_t> PickDistinct(std::size_t n, std::size_t count, std::uint32_t roll)
    {
        std::vector<std::size_t> pool(n);
        for (std::size_t i = 0; i < n; ++i)
            pool[i] = i;
        std::vector<std::size_t> out;
        std::uint32_t r = roll;
        while (out.size() < count && !pool.empty())
        {
            std::size_t const k = r % pool.size();
            out.push_back(pool[k]);
            pool.erase(pool.begin() + static_cast<std::ptrdiff_t>(k));
            r = r * 1103515245u + 12345u;
        }
        return out;
    }

    // The smallest angle between two bearings (radians, [0, pi]).
    inline float AngleBetween(float a, float b)
    {
        float d = std::fmod(std::fabs(a - b), DungeonKit::kTwoPi);
        return d > DungeonKit::kPi ? DungeonKit::kTwoPi - d : d;
    }

    // LD3, section 7 #26 (b): where a lap runs. `playerBearing` is from Eric to the picked player and `playerRun` the
    // floor from Eric to the wall that way; `alongRun` / `backRun` the floor along the room's long axis (83 / 263
    // degrees). The player's line when it runs at least `minYd`; else the long-axis way with the longer run (at least
    // `minYd`), ties to the one nearer the player's bearing; with neither, the longest of the three.
    struct LapPick
    {
        float bearing = 0.f;
        float run = 0.f;
        bool aimed = false;     // aimed along the room, not through the player
    };

    inline LapPick PickLapBearing(float playerBearing, float playerRun, float alongRun, float backRun,
        float minYd = Tune::kLapsMinYd)
    {
        if (playerRun >= minYd)
            return { playerBearing, playerRun, false };
        std::array<std::pair<float, float>, 2> const axis{ {
            { DegToRad(kLongAxisDeg), alongRun }, { DegToRad(kLongAxisDeg + 180.f), backRun } } };
        std::optional<LapPick> best;
        for (auto const& [bearing, run] : axis)
        {
            if (run < minYd)
                continue;
            bool const longer = best && run > best->run + 0.01f;
            bool const tieNearer = best && std::fabs(run - best->run) <= 0.01f
                && AngleBetween(bearing, playerBearing) < AngleBetween(best->bearing, playerBearing);
            if (!best || longer || tieNearer)
                best = LapPick{ bearing, run, true };
        }
        if (best)
            return *best;
        LapPick longest{ playerBearing, playerRun, false };
        for (auto const& [bearing, run] : axis)
            if (run > longest.run)
                longest = { bearing, run, true };
        return longest;
    }

    // LD4: Olaf's spot beside the active dwarf: `side` yd from it, square to the line from it to its tank, on the side
    // nearer the room's middle (so the cone covers the floor, not the wall). No tank (or the tank on top of it): the
    // point `side` yd from it toward the middle.
    inline Vec2 GuardSpot(Vec2 active, std::optional<Vec2> tank, Vec2 centroid = kRoomCentroid,
        float side = Tune::kGuardSideYd)
    {
        float tx = 0.f;
        float ty = 0.f;
        if (tank)
        {
            tx = tank->x - active.x;
            ty = tank->y - active.y;
        }
        float const tl = std::hypot(tx, ty);
        float const cx = centroid.x - active.x;
        float const cy = centroid.y - active.y;
        float const cl = std::hypot(cx, cy);
        if (tl < 0.5f)
        {
            if (cl < 0.5f)
                return { active.x + side, active.y };
            return { active.x + cx / cl * side, active.y + cy / cl * side };
        }
        // the two perpendiculars to the tank line; the one pointing more toward the middle
        float px = -ty / tl;
        float py = tx / tl;
        if (px * cx + py * cy < 0.f)
        {
            px = -px;
            py = -py;
        }
        return { active.x + px * side, active.y + py * side };
    }

    // LD7, section 7 #11 A: the shadow's middle, `behind` yd from Olaf on the far side from Baelog (the shield faces
    // the archer). Baelog on top of Olaf: toward the room's middle (or +x when Olaf stands on it).
    inline Vec2 ShadowCenter(Vec2 olaf, Vec2 baelog, Vec2 centroid = kRoomCentroid,
        float behind = Tune::kShadowBehindYd)
    {
        float dx = olaf.x - baelog.x;
        float dy = olaf.y - baelog.y;
        float l = std::hypot(dx, dy);
        if (l < 0.5f)
        {
            dx = centroid.x - olaf.x;
            dy = centroid.y - olaf.y;
            l = std::hypot(dx, dy);
            if (l < 0.5f)
                return { olaf.x + behind, olaf.y };
        }
        return { olaf.x + dx / l * behind, olaf.y + dy / l * behind };
    }

    // LD6: when burst k (0-based) of Shield Bounce is shown and when it lands, from the call's end.
    constexpr std::uint32_t BounceShownAt(std::uint32_t k)
    {
        return k * Tune::kBounceEveryMs;
    }

    constexpr std::uint32_t BounceLandsAt(std::uint32_t k)
    {
        return BounceShownAt(k) + Tune::kBounceWarnMs;
    }

    // How long a play runs from its call's end (Pin and Charge: plus Eric's run, which the script adds).
    constexpr std::uint32_t PlayLengthMs(Play play)
    {
        switch (play)
        {
            case Play::ShieldBounce:
                return BounceLandsAt(Tune::kBounceCount - 1) + Tune::kBounceBackMs;
            case Play::OverTheTop:
                return Tune::kOverTopWarnMs;
            case Play::PinAndCharge:
                return Tune::kChargeWarnMs;
            default:
                return 0;
        }
    }

    // A run's time in ms at `speed` yd/s (MoveCharge), at least one world tick.
    inline std::uint32_t RunMs(float yd, float speed)
    {
        if (speed <= 0.f)
            return 0;
        long const ms = std::lround(std::max(0.f, yd) / speed * 1000.f);
        return std::max<std::uint32_t>(50, static_cast<std::uint32_t>(ms));
    }

    // A run's speed (yd/s) so that `yd` takes `ms`, clamped to what a charge looks like.
    inline float SpeedFor(float yd, std::uint32_t ms, float minSpeed = 8.f, float maxSpeed = 50.f)
    {
        if (ms == 0)
            return maxSpeed;
        return std::clamp(yd * 1000.f / static_cast<float>(ms), minSpeed, maxSpeed);
    }
}

#endif
