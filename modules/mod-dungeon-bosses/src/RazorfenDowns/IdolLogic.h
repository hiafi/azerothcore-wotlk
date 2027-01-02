/*
 * mod-dungeon-bosses, Razorfen Downs D1: The Idol (slot 4: the controller on Belnistrasz 8516, the waves, Plaguemaw the
 * Rotting 7356), pure half (no engine headers; tests/razorfen_downs_the_idol_test.cpp). Build spec
 * docs/dungeons/razorfen-downs-rework.md (The Idol, S:94-300), handoff section 3.5 D1 digest, 3.6, 3.8, 3.9, 3.11 and
 * section 10.
 *
 *   Spells    the WP's ids, inside kSpellsIdol (221600-221699), declared in apps/dbc-tools
 *             source/npcs/razorfen_downs/the_idol.py (lib/test_razorfen_downs_the_idol.py pins both sides)
 *   Tags      the WP's drill and registry tags, inside kDrillTagsIdol (1060-1079; 1070-1079 the heroic half): the same
 *             numbers G1 registers for the same mechanics (G1-TAGS-READY, BM MechanicDrill.h kRfdTagId*)
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesIdol 301970-301975 (Patron, Flamecaller, Captain, Chef, the oven and mouth triggers)
 *
 * The encounter (one slot, one clock from "Begin the ritual"):
 *   ID1  the waves       four packs 20 s apart by the NW and SW exits (Wave, WaveExit), Plaguemaw at 80 s from the
 *                        north-east exit; heroic: three Patrons every 20 s after him that walk to him to be eaten
 *                        (WalkersDueMs)
 *   ID2  Oven Heat       everyone in the room or a doorway: one stack at the start, one per 20 s, one per landed
 *                        Stoke, at most 10 (HeatStacks)
 *   ID3  Flame Spit      2 (heroic 3) 5 yd circles at random players' feet, the fat after (8 s, 2% a second)
 *   ID4  Idol's Breath   a 30 degree, 40 yd cone from the mouth through a marked player, locked at the mark
 *   ID5  the adds        Flame Strike (kick), Battle Command, Meat Hook (first player in a 3 yd line, pulled),
 *                        Cleaver (8 yd frontal); heroic Stoke the Oven and Bloodlust (kicks, purge)
 *   ID6  Plaguemaw       Devour (a wave add within 30 yd every 5 s: 2.5% heal, Glutted, cap 5 normal / none heroic, the
 *                        Chef on heroic only), Putrid Belch (10 yd on him, Putrid Stench a Disease)
 *   ID7  the wipe        no living player in the room or its NW / SW doorways for kWipeGraceMs (IdolWipeArena):
 *                        every unit goes, the slot is NOT_STARTED and the gossip is back (rule 112)
 *
 * Frame as RazorfenDownsRework.h: +x north, +y west; the room is IdolArena() (ArenaFor(kSlot)). For players "the
 * room" is IdolWipeArena() (the room plus its NW and SW doorways) everywhere: the heat, every pick, the wave
 * targeting, the starter and the wipe (R-1-A Q2, RF-1 Q1 B). Creatures (the start's hostile count, Bloodlust's pack)
 * keep the unpadded IdolHostileArena() (IdolArena cut to DC's z band), inside DC's 40 yd clear.
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_IDOL_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_IDOL_LOGIC_H

#include "RazorfenDownsRework.h"
#include <array>
#include <cstdint>

namespace Idol
{
    // Every spell of this WP sits in this slice (RazorfenDownsRework.h; ids.yaml reservation `razorfen_downs`).
    inline constexpr RazorfenDownsRework::IdSlice kSpellSlice = RazorfenDownsRework::kSpellsIdol;
    inline constexpr RazorfenDownsRework::IdSlice kTagBlock = RazorfenDownsRework::kDrillTagsIdol;
    inline constexpr std::uint32_t kSlot = RazorfenDownsRework::SLOT_IDOL;
    inline constexpr std::uint32_t kEntry = RazorfenDownsRework::NPC_BELNISTRASZ;
    inline constexpr char kKey[] = "idol";                  // the log key and `.dbtest rfd idol`
    inline constexpr std::uint32_t kPlaguemawEntry = RazorfenDownsRework::NPC_PLAGUEMAW;
    // The controller's DoAction: Plaguemaw's death (his AI tells the controller; it writes slot 4 DONE).
    inline constexpr std::int32_t kActionPlaguemawDied = 1;
    // A Flamecaller's Stoke the Oven landed (heroic): one more Oven Heat stack for good.
    inline constexpr std::int32_t kActionStokeLanded = 2;

    // ----------------------------------------------------------------------------------------------------------------
    // Creatures (kCreaturesIdol; apps/dbc-tools source/npcs/razorfen_downs/the_idol.py)
    // ----------------------------------------------------------------------------------------------------------------
    // The same entities as RazorfenDownsRework's (using-declarations, so a file using both namespaces is unambiguous).
    using RazorfenDownsRework::NPC_PATRON;                                                     // 301970
    using RazorfenDownsRework::NPC_FLAMECALLER;                                                // 301971
    using RazorfenDownsRework::NPC_CAPTAIN;                                                    // 301972
    using RazorfenDownsRework::NPC_CHEF;                                                       // 301973
    inline constexpr std::uint32_t NPC_OVEN = RazorfenDownsRework::NPC_IDOL_OVEN_TRIGGER;        // 301974
    inline constexpr std::uint32_t NPC_MOUTH = RazorfenDownsRework::NPC_IDOL_MOUTH_TRIGGER;      // 301975
    static_assert(RazorfenDownsRework::kCreaturesIdol.first == NPC_PATRON, "D1's creature block");
    static_assert(RazorfenDownsRework::kCreaturesIdol.last == NPC_MOUTH, "D1's creature block");

    // The ScriptNames (the_idol.py binds the same names; lib/test_razorfen_downs_npcs.py checks registered = bound).
    inline constexpr char kWaveScript[] = "npc_rfd_idol_wave_rework";      // the four wave entries
    inline constexpr char kMouthScript[] = "npc_rfd_idol_mouth_rework";    // the mouth trigger (the registry owner)
    inline constexpr std::uint32_t kChefWeaponItem = 2827;                  // _visuals.py CHEF_WEAPON_ITEM

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (the_idol.py names the same ids at the same offsets)
    // ----------------------------------------------------------------------------------------------------------------
    enum IdolSpells : std::uint32_t
    {
        SPELL_OVEN_HEAT         = kSpellSlice.first + 0,    // ID2 the stacking Fire periodic (0.5% a stack each 2 s)
        SPELL_FLAME_SPIT        = kSpellSlice.first + 1,    // ID3 the 5 yd circle's hit: resolve copy (Fire)
        SPELL_SPIT_FAT          = kSpellSlice.first + 2,    // ID3 the fat's tick: resolve copy (Fire)
        SPELL_FLAME_STRIKE_BAR  = kSpellSlice.first + 3,    // ID5 the Flamecaller's 2 s cast (Fire, kickable)
        SPELL_FLAME_STRIKE      = kSpellSlice.first + 4,    // ID5 its 5 yd circle's hit: resolve copy (Fire)
        SPELL_BREATH            = kSpellSlice.first + 5,    // ID4 the cone's hit: resolve copy (Fire)
        SPELL_BREATH_LOOK       = kSpellSlice.first + 6,    // ID4 the flame from the mouth (look only)
        SPELL_BREATH_MARK       = kSpellSlice.first + 7,    // ID4 the 2 s mark on the marked player
        SPELL_BATTLE_COMMAND    = kSpellSlice.first + 8,    // ID5 the Captain's banner (look; the script pulses)
        SPELL_COMMANDED         = kSpellSlice.first + 9,    // ID5 a Patron within 15 yd: damage done +50% (H 100%)
        SPELL_MEAT_HOOK_BAR     = kSpellSlice.first + 10,   // ID5 the Chef's 1.5 s wind-up (Physical, must land)
        SPELL_MEAT_HOOK         = kSpellSlice.first + 11,   // ID5 the hook's hit on the first player: resolve copy
        SPELL_MEAT_HOOK_LOOK    = kSpellSlice.first + 12,   // ID5 the chain (look only)
        SPELL_CLEAVER_BAR       = kSpellSlice.first + 13,   // ID5 the Chef's 1.5 s wind-up (Physical, must land)
        SPELL_CLEAVER           = kSpellSlice.first + 14,   // ID5 the 8 yd frontal's hit: resolve copy (Physical)
        SPELL_DEVOUR_LOOK       = kSpellSlice.first + 15,   // ID6 Plaguemaw pulls a meal in (look only)
        SPELL_GLUTTED           = kSpellSlice.first + 16,   // ID6 a stack per meal: damage done +10%
        SPELL_BELCH_BAR         = kSpellSlice.first + 17,   // ID6 Putrid Belch, the 2 s cast (Nature, must land)
        SPELL_BELCH             = kSpellSlice.first + 18,   // ID6 the 10 yd circle's hit: resolve copy (Nature)
        SPELL_PUTRID_STENCH     = kSpellSlice.first + 19,   // ID6 the rider: Disease, Strength and Agility down 10 s
        SPELL_BELCH_MARK        = kSpellSlice.first + 20,   // ID6 the 2 s mark on everyone within 10 yd (P8 pre-heal)
        SPELL_STOKE_BAR         = kSpellSlice.first + 21,   // ID5 heroic Stoke the Oven, 2.5 s (Fire, kickable)
        SPELL_BLOODLUST_BAR     = kSpellSlice.first + 22,   // ID5 heroic the Captain's 3 s cast (Nature, kickable)
        SPELL_BLOODLUST         = kSpellSlice.first + 23,   // ID5 heroic the buff: attacks and casts 30% faster
        SPELL_HUNGRY            = kSpellSlice.first + 24,   // ID1 heroic a walking Patron's mark (control target)
        SPELL_OVEN_FLARE        = kSpellSlice.first + 25,   // ID2 the oven flares at each new stack (look only)
        SPELL_SPIT_LOOK         = kSpellSlice.first + 26,   // ID3 the spit from the mouth (look only)
        SPELL_BELCH_BURST       = kSpellSlice.first + 27,   // ID6 the cloud round him at the hit (look only)
    };
    inline constexpr std::uint32_t kSpellsUsed = 28;
    static_assert(SPELL_BELCH_BURST <= kSpellSlice.last, "The Idol's spells overflow their slice");
    static_assert(SPELL_OVEN_HEAT + kSpellsUsed - 1 == SPELL_BELCH_BURST, "kSpellsUsed counts every spell");

    // ----------------------------------------------------------------------------------------------------------------
    // Registry and drill tags: G1's numbers (G1-TAGS-READY, BM MechanicDrill.h kRfdTagId*). `live` says whether a live
    // fight posts the tag (rule 29); the group kinds are the drill's own judges (a live fight logs them: INFO lines).
    // ----------------------------------------------------------------------------------------------------------------
    enum IdolTags : std::uint32_t
    {
        TAG_FLAME_SPIT          = kTagBlock.first + 0,      // 1060 Flame Spit's 5 yd circle (normal)
        TAG_SPIT_FAT            = kTagBlock.first + 1,      // 1061 the spit's fat (normal)
        TAG_FLAME_STRIKE        = kTagBlock.first + 2,      // 1062 Flame Strike's 5 yd circle (both)
        TAG_STRIKE_KICK         = kTagBlock.first + 3,      // 1063 drill only: a Flame Strike nobody kicked
        TAG_WAVE_STANDING       = kTagBlock.first + 4,      // 1064 drill only: a wave body still standing
        TAG_BREATH              = kTagBlock.first + 5,      // 1065 the Idol's Breath (normal)
        TAG_MEAT_HOOK           = kTagBlock.first + 6,      // 1066 Meat Hook's hit on the first player (both)
        TAG_CHEF_BODY           = kTagBlock.first + 7,      // 1067 drill only: the Chef's body (reported)
        TAG_CLEAVER             = kTagBlock.first + 8,      // 1068 Cleaver's 8 yd frontal (both)
        TAG_BELCH               = kTagBlock.first + 9,      // 1069 Putrid Belch, 10 yd on Plaguemaw (both)
        TAG_H_PATRON_FED        = kTagBlock.first + 10,     // 1070 drill only: a heroic Patron reaching Plaguemaw
        TAG_H_BLOODLUST_KICK    = kTagBlock.first + 11,     // 1071 drill only: Bloodlust not kicked
        TAG_H_STOKE_KICK        = kTagBlock.first + 12,     // 1072 drill only: Stoke the Oven not kicked
        TAG_H_CAPTAIN_STANDING  = kTagBlock.first + 13,     // 1073 drill only: the Captain still standing
        TAG_H_FLAME_SPIT        = kTagBlock.first + 14,     // 1074 heroic Flame Spit (three, 50%)
        TAG_H_BREATH            = kTagBlock.first + 15,     // 1075 heroic Breath (60%)
        TAG_H_SPIT_FAT          = kTagBlock.first + 16,     // 1076 heroic fat
        TAG_MEAT_HOOK_LINE      = kTagBlock.first + 17,     // 1077 live only: the hook's 3 yd line (no damage)
    };
    static_assert(TAG_MEAT_HOOK_LINE <= kTagBlock.last, "The Idol's tags overflow their block");

    struct DrillTag
    {
        std::uint32_t tag;
        char const* drillName;      // BM MechanicDrill.h constant
        bool live;                  // a live fight posts it (rule 29)
    };
    inline constexpr std::array<DrillTag, 17> kIdolDrillTags{ {
        { TAG_FLAME_SPIT, "kRfdTagIdSpit", true },
        { TAG_SPIT_FAT, "kRfdTagIdFat", true },
        { TAG_FLAME_STRIKE, "kRfdTagIdStrike", true },
        { TAG_STRIKE_KICK, "kRfdTagIdStrikeKick", false },
        { TAG_WAVE_STANDING, "kRfdTagIdWave", false },
        { TAG_BREATH, "kRfdTagIdBreath", true },
        { TAG_MEAT_HOOK, "kRfdTagIdHook", true },
        { TAG_CHEF_BODY, "kRfdTagIdChef", false },
        { TAG_CLEAVER, "kRfdTagIdCleaver", true },
        { TAG_BELCH, "kRfdTagIdBelch", true },
        { TAG_H_PATRON_FED, "kRfdTagIdPatron", false },
        { TAG_H_BLOODLUST_KICK, "kRfdTagIdBloodlust", false },
        { TAG_H_STOKE_KICK, "kRfdTagIdStoke", false },
        { TAG_H_CAPTAIN_STANDING, "kRfdTagIdCaptain", false },
        { TAG_H_FLAME_SPIT, "kRfdTagIdSpitH", true },
        { TAG_H_BREATH, "kRfdTagIdBreathH", true },
        { TAG_H_SPIT_FAT, "kRfdTagIdFatH", true },
    } };

    // The cast bars of the wave units and Plaguemaw (BarLatch tags, the units' own ids).
    enum IdolBars : std::uint32_t
    {
        BAR_FLAME_STRIKE = 1,
        BAR_STOKE,
        BAR_BLOODLUST,
        BAR_MEAT_HOOK,
        BAR_CLEAVER,
        BAR_BELCH,
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Texts (creature_text, rule 99: no number; the_idol.py TEXTS_*, the D1 rev). Belnistrasz's stock groups 0-7 stay
    // as they are (the stock script's, unbound): the controller's lines start at 10.
    // ----------------------------------------------------------------------------------------------------------------
    enum BelnistraszTexts : std::uint8_t
    {
        SAY_RITUAL_START    = 10,   // yell, the first wave (to the starter)
        SAY_WAVE_FLAMES     = 11,   // yell, the second wave (Flamecallers)
        SAY_WAVE_CAPTAIN    = 12,   // yell, the third wave (the Captain)
        SAY_WAVE_CHEF       = 13,   // yell, the fourth wave (the Chef)
        SAY_PLAGUEMAW       = 14,   // yell, Plaguemaw's entrance
        SAY_RITUAL_DONE     = 15,   // yell, Plaguemaw dead
        SAY_RITUAL_FAILED   = 16,   // say, the wipe end
        SAY_ROOM_NOT_CLEAR  = 17,   // say to the player, the start refused (a hostile in the room)
    };
    enum MouthTexts : std::uint8_t
    {
        EMOTE_BREATH        = 0,    // boss emote at the marked player: "%s's mouth turns toward $N!"
    };
    enum PlaguemawTexts : std::uint8_t
    {
        EMOTE_PLAGUEMAW_ARRIVES = 0,    // boss emote: "%s smells the oven and comes to eat."
    };
    enum ChefTexts : std::uint8_t
    {
        YELL_MEAT_HOOK      = 0,    // yell at the hooked player's mark
    };

    // ----------------------------------------------------------------------------------------------------------------
    // The gossip (handoff section 3.5 D1; Q writes the menu's text, D1 the option)
    // ----------------------------------------------------------------------------------------------------------------
    inline constexpr std::uint32_t kGossipMenu = 5300066;
    inline constexpr std::uint32_t kGossipActionBegin = 1001;      // GOSSIP_ACTION_INFO_DEF + 1 (DC selects by action)
    inline constexpr char kOptionBegin[] = "Begin the ritual.";
    inline constexpr std::uint32_t kQuestIdol = 3525;              // Extinguishing the Idol (rule 123)

    // ----------------------------------------------------------------------------------------------------------------
    // The waves (ID1)
    // ----------------------------------------------------------------------------------------------------------------
    struct WaveMix
    {
        std::uint8_t patrons = 0;
        std::uint8_t flamecallers = 0;
        std::uint8_t captains = 0;
        std::uint8_t chefs = 0;

        constexpr std::uint32_t Total() const { return std::uint32_t(patrons) + flamecallers + captains + chefs; }
    };

    inline constexpr std::uint32_t kWaveCount = 4;

    // The spec's wave table (S:142-148): normal 6 / 4+2 / 1+4+1 / Chef+2, heroic 8 / 5+2 / 1+4+1 / Chef+2.
    constexpr WaveMix Wave(std::uint32_t index, bool heroic)
    {
        switch (index)
        {
            case 0: return WaveMix{ std::uint8_t(heroic ? 8 : 6), 0, 0, 0 };
            case 1: return WaveMix{ std::uint8_t(heroic ? 5 : 4), 2, 0, 0 };
            case 2: return WaveMix{ 4, 1, 1, 0 };
            case 3: return WaveMix{ 2, 0, 0, 1 };
            default: return WaveMix{};
        }
    }

    // The exit a wave enters by (kIdolExits index: 0 NW, 1 SW, 2 NE): the waves alternate NW (the way in) and SW (the
    // user's GM answer (d), HANDOFF section 10; the east exit is dropped, its spot under the ground); Plaguemaw by the
    // NE exit only (the only exit inside IdolArena: his arena guard never sees him off it); heroic walkers alternate
    // from the NW too.
    inline constexpr std::array<std::uint32_t, 2> kWaveExitOrder{ { 0, 1 } };
    inline constexpr std::uint32_t kPlaguemawExit = 2;

    constexpr std::uint32_t WaveExit(std::uint32_t index)
    {
        return kWaveExitOrder[index % kWaveExitOrder.size()];
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Health (handoff section 3.6: the adds at the spec's normal values, heroic per section 7 #7 A)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Health
    {
        inline constexpr RazorfenDownsRework::NH<std::uint32_t> kPatron{ 1500, 4500 };
        inline constexpr RazorfenDownsRework::NH<std::uint32_t> kFlamecaller{ 3000, 7500 };
        inline constexpr RazorfenDownsRework::NH<std::uint32_t> kCaptain{ 5000, 11000 };
        inline constexpr RazorfenDownsRework::NH<std::uint32_t> kChef{ 12000, 30000 };
    }

    constexpr std::uint32_t HealthOf(std::uint32_t entry, bool heroic)
    {
        switch (entry)
        {
            case NPC_PATRON: return Health::kPatron(heroic);
            case NPC_FLAMECALLER: return Health::kFlamecaller(heroic);
            case NPC_CAPTAIN: return Health::kCaptain(heroic);
            case NPC_CHEF: return Health::kChef(heroic);
            default: return 0;
        }
    }

    constexpr std::uint32_t WaveHealth(WaveMix const& mix, bool heroic)
    {
        return mix.patrons * Health::kPatron(heroic) + mix.flamecallers * Health::kFlamecaller(heroic)
            + mix.captains * Health::kCaptain(heroic) + mix.chefs * Health::kChef(heroic);
    }

    // Kill order (Build spec "Boss data"): Captain, Flamecaller, Patron, the Chef, Plaguemaw; all Who::Dps (rule 115:
    // no Who::Tank entry). The walkers are Patrons, so heroic stage 2 already reads Patrons before Plaguemaw.
    inline constexpr std::int8_t kPrioCaptain = 9;
    inline constexpr std::int8_t kPrioFlamecaller = 8;
    inline constexpr std::int8_t kPrioPatron = 7;
    inline constexpr std::int8_t kPrioChef = 6;
    inline constexpr std::int8_t kPrioPlaguemaw = 5;
    // Kicks: Flame Strike (normal 1); heroic Bloodlust 3, Stoke the Oven 2, Flame Strike 1.
    inline constexpr std::uint8_t kKickBloodlust = 3;
    inline constexpr std::uint8_t kKickStoke = 2;
    inline constexpr std::uint8_t kKickFlameStrike = 1;

    // ----------------------------------------------------------------------------------------------------------------
    // Tune (rule 24)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = RazorfenDownsRework::kWarnFloorMs;    // rule 7
        inline constexpr RazorfenDownsRework::NH<std::uint32_t> kHealth = RazorfenDownsRework::Health::kPlaguemaw;

        // ID1 the clock
        inline constexpr std::uint32_t kWaveEveryMs = 20000;
        inline constexpr std::uint32_t kPlaguemawAtMs = 80000;
        inline constexpr std::uint32_t kWalkersFirstMs = 100000;    // heroic: 20 s after Plaguemaw, then every 20 s
        inline constexpr std::uint32_t kWalkersEveryMs = 20000;
        inline constexpr std::uint32_t kWalkerCount = 3;
        inline constexpr float kWalkerReachYd = 4.f;
        inline constexpr std::uint32_t kTickMs = 1000;              // the controller's room poll (wipe, heat, nudge)
        inline constexpr std::uint32_t kWipeGraceMs = 3000;         // ID7: no living player in the room this long
        inline constexpr float kExitJitterYd = 3.f;                 // a wave unit's spot round its exit
        inline constexpr std::uint32_t kAddCorpseMs = 5000;
        inline constexpr std::uint32_t kPlaguemawCorpseMs = 1800000;    // his loot (the gear's Idol list)

        // ID2 Oven Heat
        inline constexpr std::uint32_t kHeatEveryMs = 20000;
        inline constexpr std::uint32_t kHeatTickMs = 2000;
        inline constexpr std::uint32_t kHeatHundredths = 50;        // 0.5% of the reference row a stack a tick
        inline constexpr std::uint32_t kHeatCap = 10;               // the clock's stacks stop here (user #8 B)
        // The aura's own duration (221600): the controller's 1 s tick keeps a room player's refreshed, so it lapses a
        // few seconds after the ritual or the room is left (R-1-A M1; never saved on logout either).
        inline constexpr std::uint32_t kHeatAuraMs = 6000;

        // ID3 Flame Spit and the fat
        inline constexpr std::uint32_t kSpitFirstMs = 5000;
        inline constexpr RazorfenDownsRework::NH<std::uint32_t> kSpitEveryMs{ 10000, 8000 };
        inline constexpr RazorfenDownsRework::NH<std::uint32_t> kSpitCount{ 2, 3 };
        inline constexpr std::uint32_t kSpitWarnMs = 2000;
        inline constexpr float kSpitRadiusYd = 5.f;
        inline constexpr RazorfenDownsRework::NH<float> kSpitPct{ 30.f, 50.f };
        inline constexpr std::uint32_t kFatMs = 8000;
        inline constexpr std::uint32_t kFatTickMs = 1000;
        inline constexpr std::uint32_t kFatWarnMs = 500;            // the fat shows, then burns
        inline constexpr float kFatPct = 2.f;
        inline constexpr float kSpitMissileSpeed = 25.f;            // the_idol.py SPIT_SPEED
        inline constexpr float kSpitBurstUpYd = 1.5f;               // the burst's model reaches as far below its point

        // ID4 The Idol's Breath (section 7 #20 A: 40 yd)
        inline constexpr std::uint32_t kBreathFirstMs = 40000;
        inline constexpr RazorfenDownsRework::NH<std::uint32_t> kBreathEveryMs{ 20000, 15000 };
        inline constexpr std::uint32_t kBreathWarnMs = 2000;
        inline constexpr std::uint32_t kBreathLookLeadMs = 1000;    // the flame flies about 10 yd/s: it starts early
        inline constexpr std::uint32_t kBreathLookMs = 2333;        // the flame model's length (DragonFlameBreath.m2)
        // The cone stays drawn after its one hit until the flame is over.
        inline constexpr std::uint32_t kBreathLingerMs = kBreathLookMs - kBreathLookLeadMs;
        inline constexpr float kBreathAngleDeg = 30.f;
        inline constexpr float kBreathLengthYd = 40.f;
        inline constexpr float kBreathZToleranceYd = 10.f;          // the mouth is 11 yd up; the room's relief 8.5
        inline constexpr RazorfenDownsRework::NH<float> kBreathPct{ 40.f, 60.f };

        // ID5 Flame Strike (Flamecaller)
        inline constexpr std::uint32_t kStrikeFirstMs = 4000;       // after the Flamecaller enters
        inline constexpr std::uint32_t kStrikeEveryMs = 8000;
        inline constexpr std::uint32_t kStrikeCastMs = 2000;
        inline constexpr float kStrikeRadiusYd = 5.f;
        inline constexpr RazorfenDownsRework::NH<float> kStrikePct{ 30.f, 50.f };
        inline constexpr float kCasterRangeYd = 40.f;

        // ID5 Battle Command (Captain)
        inline constexpr float kCommandRangeYd = 15.f;
        inline constexpr std::uint32_t kCommandPulseMs = 1000;
        inline constexpr std::uint32_t kCommandAuraMs = 2500;       // refreshed every pulse; lapses 1.5 s out of range
        inline constexpr RazorfenDownsRework::NH<std::int32_t> kCommandPct{ 50, 100 };

        // ID5 Meat Hook and Cleaver (the Chef)
        inline constexpr std::uint32_t kHookFirstMs = 6000;
        inline constexpr std::uint32_t kHookEveryMs = 12000;
        inline constexpr std::uint32_t kHookWindMs = 1500;
        inline constexpr float kHookWidthYd = 3.f;
        inline constexpr float kHookOverrunYd = 3.f;                // the line runs this far past the mark
        inline constexpr float kHookLandYd = 2.f;                   // the pulled player lands this far in front of him
        inline constexpr float kHookSpeedXY = 25.f;
        inline constexpr float kHookMinSpeedZ = 5.f;
        inline constexpr RazorfenDownsRework::NH<float> kHookPct{ 30.f, 50.f };
        inline constexpr std::uint32_t kCleaverFirstMs = 4000;
        inline constexpr std::uint32_t kCleaverEveryMs = 8000;
        inline constexpr std::uint32_t kCleaverWindMs = 1500;
        inline constexpr float kCleaverAngleDeg = 90.f;
        inline constexpr float kCleaverLengthYd = 8.f;
        inline constexpr RazorfenDownsRework::NH<float> kCleaverPct{ 30.f, 50.f };

        // ID5 heroic Stoke the Oven and Bloodlust
        inline constexpr std::uint32_t kStokeFirstMs = 12000;       // after the Flamecaller enters
        inline constexpr std::uint32_t kStokeEveryMs = 10000;
        inline constexpr std::uint32_t kStokeCastMs = 2500;
        inline constexpr std::uint32_t kLustFirstMs = 2000;         // after the Captain enters
        inline constexpr std::uint32_t kLustRetryMs = 20000;        // kicked: he tries again
        inline constexpr std::uint32_t kLustCastMs = 3000;
        inline constexpr std::int32_t kLustHastePct = 30;
        inline constexpr float kLustRangeYd = 60.f;                 // "every Patron and Flamecaller in the room"

        // ID6 Plaguemaw
        inline constexpr std::uint32_t kDevourEveryMs = 5000;
        inline constexpr float kDevourRangeYd = 30.f;
        inline constexpr float kDevourHealPct = 2.5f;               // user #8 C (was 5%)
        inline constexpr std::int32_t kGluttedPct = 10;
        inline constexpr RazorfenDownsRework::NH<std::uint32_t> kGluttedCap{ 5, 0 };   // 0: no cap
        inline constexpr std::uint32_t kChefMealStacks = 3;         // heroic: the Chef is a big meal (spec "3 stacks")
        inline constexpr std::uint32_t kDevourMealMs = 1000;        // the meal at his feet
        inline constexpr float kDevourReachYd = 3.f;
        inline constexpr std::uint32_t kDevourPullMs = 6000;        // the pull's limit (a stuck meal fails)
        inline constexpr std::uint32_t kBelchFirstMs = 10000;       // after he arrives (his pull)
        inline constexpr std::uint32_t kBelchEveryMs = 15000;
        inline constexpr std::uint32_t kBelchCastMs = 2000;
        inline constexpr float kBelchRadiusYd = 10.f;
        inline constexpr RazorfenDownsRework::NH<float> kBelchPct{ 30.f, 50.f };
        inline constexpr std::uint32_t kStenchMs = 10000;
        inline constexpr std::int32_t kStenchStatPct = 10;
        inline constexpr float kPreHealPct = 95.f;                  // P8: bots top a Belch mark carrier to this
    }

    static_assert(Tune::kSpitWarnMs >= Tune::kWarnFloorMs && Tune::kBreathWarnMs >= Tune::kWarnFloorMs
        && Tune::kHookWindMs >= Tune::kWarnFloorMs && Tune::kCleaverWindMs >= Tune::kWarnFloorMs
        && Tune::kBelchCastMs >= Tune::kWarnFloorMs && Tune::kStrikeCastMs >= Tune::kWarnFloorMs,
        "rule 7: every hit's warning is at least the floor");
    static_assert(Tune::kBreathLookLeadMs <= Tune::kBreathWarnMs, "the flame starts inside the Breath's warning");
    static_assert(Tune::kBreathLookMs > Tune::kBreathLookLeadMs, "the flame outlasts the Breath's hit");

    constexpr std::uint32_t WaveDueMs(std::uint32_t index)
    {
        return index * Tune::kWaveEveryMs;
    }

    // ID2: the stacks the clock asks for (one at the start, one per 20 s) plus the landed Stokes, at most kHeatCap.
    constexpr std::uint32_t HeatStacks(std::uint64_t nowMs, std::uint32_t stokes)
    {
        std::uint64_t const want = 1u + nowMs / Tune::kHeatEveryMs + stokes;
        return want < Tune::kHeatCap ? std::uint32_t(want) : Tune::kHeatCap;
    }

    // ID1 heroic: the walkers' n-th call (0-based) is due at this time on the clock.
    constexpr std::uint64_t WalkersDueMs(std::uint32_t n)
    {
        return std::uint64_t(Tune::kWalkersFirstMs) + std::uint64_t(n) * Tune::kWalkersEveryMs;
    }

    // ID3: when to launch the spit's fireball so it bursts as the warning ends (at once when it cannot).
    constexpr std::uint32_t SpitLaunchDelayMs(float distanceYd)
    {
        float const flightMs = distanceYd / Tune::kSpitMissileSpeed * 1000.f;
        return flightMs < float(Tune::kSpitWarnMs) ? Tune::kSpitWarnMs - std::uint32_t(flightMs) : 0u;
    }

    // ID7: the wipe end (rule 112).
    constexpr bool WipeDue(std::uint32_t livingInRoom, std::uint32_t msWithout)
    {
        return livingInRoom == 0 && msWithout >= Tune::kWipeGraceMs;
    }

    // The start option is shown while the slot is NOT_STARTED (TO_BE_DECIDED reads so) and no ritual runs; the start
    // itself also needs the room clear of hostile stock units (section 7 #21 A) and the starter alive in the room.
    // Bots are offered it too (the DC event "Begin the ritual" selects it by kGossipActionBegin).
    constexpr bool StartOffered(std::uint32_t slotState, bool running, bool controllerAlive)
    {
        return !running && controllerAlive
            && RazorfenDownsRework::SettledSlotState(slotState) == DungeonKit::State::NotStarted;
    }

    enum class StartRefusal : std::uint8_t
    {
        None,
        NotOffered,     // the slot is not NOT_STARTED, a ritual runs, or Belnistrasz is dead
        Hostiles,       // a hostile stock unit lives in the room (section 7 #21 A)
        Starter,        // the starter is dead or out of the room
    };

    constexpr StartRefusal StartCheck(bool offered, std::uint32_t hostilesInRoom, bool starterAliveInRoom)
    {
        if (!offered)
            return StartRefusal::NotOffered;
        if (hostilesInRoom > 0)
            return StartRefusal::Hostiles;
        if (!starterAliveInRoom)
            return StartRefusal::Starter;
        return StartRefusal::None;
    }

    // ID6 Devour: what Plaguemaw may eat (a living wave unit; the Chef on heroic only) and the tie-break rank (lower
    // first: the weakest meal first).
    constexpr bool Edible(std::uint32_t entry, bool heroic)
    {
        switch (entry)
        {
            case NPC_PATRON:
            case NPC_FLAMECALLER:
            case NPC_CAPTAIN:
                return true;
            case NPC_CHEF:
                return heroic;
            default:
                return false;
        }
    }

    constexpr std::uint32_t FoodRank(std::uint32_t entry)
    {
        switch (entry)
        {
            case NPC_PATRON: return 0;
            case NPC_FLAMECALLER: return 1;
            case NPC_CAPTAIN: return 2;
            case NPC_CHEF: return 3;
            default: return 4;
        }
    }

    // The Glutted stacks one meal gives (the Feast adds the first; the script the rest).
    constexpr std::uint32_t MealStacks(std::uint32_t entry)
    {
        return entry == NPC_CHEF ? Tune::kChefMealStacks : 1u;
    }

    // The tags of a difficulty's Spit, fat and Breath.
    constexpr std::uint32_t SpitTag(bool heroic) { return heroic ? TAG_H_FLAME_SPIT : TAG_FLAME_SPIT; }
    constexpr std::uint32_t FatTag(bool heroic) { return heroic ? TAG_H_SPIT_FAT : TAG_SPIT_FAT; }
    constexpr std::uint32_t BreathTag(bool heroic) { return heroic ? TAG_H_BREATH : TAG_BREATH; }
}

#endif
