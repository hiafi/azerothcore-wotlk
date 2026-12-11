/*
 * mod-dungeon-bosses, Razorfen Kraul D8H: Our New Allies (The Plagued Well), the hard mode's pure rules and numbers.
 * WP-S0 wrote the stub (handoff section 3.2 item 7, section 3.7); WP-D8H filled it: the spell ids of
 * kSpellsOurNewAllies (220790-220849; the trigger vial's use spell included), the hard mode's units (301894, 301895,
 * 301897), the trigger vial's item id, the three stages, the registry tags (drill row 11, 850-852; D8's spare
 * 837-839 and 844-849), the bars, the texts, the tuning (namespace Tune, rule 24) and the rules
 * tests/razorfen_kraul_charlga_hard_mode_test.cpp pins: the stage, the taint, the numbers over heroic, the Risen's
 * pool pick and kill ranks, the stage 3 numbers (Festering Ground, Bloat, Rot), the Risen spawn ring and the vial's
 * refusals. Build spec docs/dungeons/razorfen-kraul-rework.md (S:1077-1119, 1149-1171), handoff s3.5 D8H, s3.7, s7 #7
 * A, #13 A, #27 A, #30 A, #33 A. The package runs inside Charlga's AI through CharlgaFight.h. No engine headers.
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_CHARLGA_HARD_MODE_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_CHARLGA_HARD_MODE_LOGIC_H

#include "CharlgaLogic.h"
#include "RazorfenKraulRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace RazorfenKraulAllies
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    // Every spell of this WP sits in this slice (RazorfenKraulRework.h; ids.yaml reservation `razorfen_kraul`).
    inline constexpr RazorfenKraulRework::IdSlice kSpellSlice = RazorfenKraulRework::kSpellsOurNewAllies;
    inline constexpr std::uint32_t kSlot = RazorfenKraulRework::BOSS_OUR_NEW_ALLIES;

    enum AlliesSpells : std::uint32_t
    {
        SPELL_VIAL_USE          = kSpellSlice.first + 0,    // the trigger vial's use on Charlga (spell_rfk_vial_...)
        SPELL_VIAL_DRINK_LOOK   = kSpellSlice.first + 1,    // she drinks it (SV 147)
        SPELL_TAINT_LOOK        = kSpellSlice.first + 2,    // a tainted pool darkens (SV 90601 on the pool)
        SPELL_PLAGUED_BLOOD     = kSpellSlice.first + 3,    // a player's tainted stacks: less healing received
        SPELL_PLAGUE_BOLTS      = kSpellSlice.first + 4,    // on her for 20 s: her Chain Bolts leave patches
        SPELL_PATCH_HIT         = kSpellSlice.first + 5,    // a Plague Bolt patch's tick: resolve copy (Nature)
        SPELL_PATCH_LOOK        = kSpellSlice.first + 6,    // the patch stalker's goo (SV 90343)
        SPELL_PLAGUE_BOLT_DOT   = kSpellSlice.first + 7,    // stage 3: the Disease (script base point)
        SPELL_RISEN_RISE_LOOK   = kSpellSlice.first + 8,    // a Risen (or an Abomination) rising (SV 344)
        SPELL_RISEN_DRINK       = kSpellSlice.first + 9,    // a Risen's 2 s drink at its pool (must land)
        SPELL_RISEN_BURST       = kSpellSlice.first + 10,   // a Risen bursts at a pure pool: resolve copy (Nature)
        SPELL_ABOM_CLEAVE       = kSpellSlice.first + 11,   // the Abomination's 2 s bar (must land)
        SPELL_ABOM_CLEAVE_HIT   = kSpellSlice.first + 12,   // its 8 yd frontal and the tank hit: resolve copy
        SPELL_ABOM_CLOUD_LOOK   = kSpellSlice.first + 13,   // the plague cloud on it (SV 90561)
        SPELL_ABOM_CLOUD_HIT    = kSpellSlice.first + 14,   // the cloud's tick: resolve copy (Nature)
        SPELL_CRONE_RISE_LOOK   = kSpellSlice.first + 15,   // her fall and rise (SV 344)
        SPELL_BLOAT_HIT         = kSpellSlice.first + 16,   // stage 3: Bloat's pulse: resolve copy (Nature)
        SPELL_ROT               = kSpellSlice.first + 17,   // stage 3: everyone's stacks of more damage taken
    };
    inline constexpr std::uint32_t kSpellsUsed = 18;
    static_assert(kSpellSlice.Contains(SPELL_VIAL_USE) && kSpellSlice.Contains(SPELL_ROT),
        "the hard mode's spells sit in the slice");
    static_assert(kSpellsUsed == SPELL_ROT - SPELL_VIAL_USE + 1, "kSpellsUsed counts the enum");

    inline constexpr std::uint32_t NPC_RISEN = RazorfenKraulRework::NPC_RISEN_DEATHS_HEAD;
    inline constexpr std::uint32_t NPC_ABOMINATION = RazorfenKraulRework::NPC_PLAGUED_ABOMINATION;
    inline constexpr std::uint32_t NPC_PATCH = RazorfenKraulRework::NPC_PLAGUE_PATCH_STALKER;
    static_assert(NPC_RISEN == 301894 && NPC_ABOMINATION == 301895 && NPC_PATCH == 301897, "D8H's creature ids");

    // The trigger vial (s7 #13 A; apps/dbc-tools source/items/razorfen_kraul_x_hard_mode_trigger.py TRIGGER_VIAL, key
    // rfkt_vial_of_tainted_blood): a non-equippable item, hand-picked id. The gear stage's hard mode trinket of the
    // same name is a different item (an equippable trinket, 76385-76388): never this one.
    inline constexpr std::uint32_t ITEM_TRIGGER_VIAL = 70920;

    // The risen crone (s7 #27 A): Charlga's own body zombified (the caster zombie quilboar), worn through Rise.
    inline constexpr std::uint32_t DISPLAY_CRONE = 6120;

    // The package's stages on CharlgaFight::Stage (0 is the plain fight, CharlgaLogic.h kStagePlain).
    inline constexpr std::uint32_t kStageFirst = 1;     // The Plagued Well: tainted pools (100 to 50%)
    inline constexpr std::uint32_t kStageAllies = 2;    // New Allies: the Risen (50% to her fall)
    inline constexpr std::uint32_t kStageLast = 3;      // The Crone Risen: the burn
    inline constexpr std::uint32_t kStageCrone = kStageLast;

    // Registry tags. Drill row 11 (G1, BM MechanicDrill.h kRfkTagHm*) takes 850-852; D8 left 837-839 and 844-849
    // spare in its block for D8H. Stage 3's grown stains keep D8's 840 (drill row 10: stains growing 1 yd per 10 s).
    enum AlliesTags : std::uint32_t
    {
        TAG_PLAGUE_PATCH    = 837,  // a Plague Bolt patch, 4 yd, 10% a second (players only, no Weakened)
        TAG_ABOM_CLEAVE     = 839,  // the Abomination's 8 yd frontal (40%, Weakened) and its hit on the tank
        TAG_BLOAT           = 844,  // stage 3: Bloat, everyone
        TAG_HM_ABOM         = 850,  // drill only: the tank on the Abomination (live: its tank target entry)
        TAG_HM_CLOUD        = 851,  // the Abomination's 8 yd cloud, 5% a second
        TAG_HM_WALKER       = 852,  // a Risen at its pool: the 8 yd burst as it drinks a pure one (30%)
        TAG_FESTER          = RazorfenKraulCharlga::TAG_STAIN,     // stage 3: a grown stain's tick (840)
    };

    // The same numbers for the same mechanics as drill row 11 (rule 29). Named apart from RazorfenKraulRework.h's
    // kDrillTagBlock (the IdSlice) so a file using both namespaces never sees a clash.
    inline constexpr std::array<RazorfenKraulCharlga::DrillTag, 3> kAlliesDrillTags{ {
        { TAG_HM_ABOM, "kRfkTagHmAbom", false },
        { TAG_HM_CLOUD, "kRfkTagHmCloud", true },
        { TAG_HM_WALKER, "kRfkTagHmWalker", true },
    } };

    // The bar ids (DungeonKit::BarSpec::tag) of the adds' latches.
    enum AlliesBars : std::uint32_t
    {
        BAR_RISEN_DRINK = 1,
        BAR_ABOM_CLEAVE = 2,
    };

    // creature_text groups (the D8H rev; rule 99: yells type 14, boss emotes type 41). Charlga's groups 0-4 are the
    // stock rows (CharlgaLogic.h CharlgaTexts; group 4, "Our new allies will avenge us!", is the vial's line).
    enum AlliesTexts : std::uint8_t
    {
        TEXT_TAINT_DRINK    = 5,    // Charlga, boss emote: she drank a tainted pool (Plague Bolts)
        TEXT_ALLIES_COME    = 6,    // Charlga, yell: stage 2 (the Risen come)
        TEXT_FALL           = 7,    // Charlga, boss emote: she falls and the taint works in her
        TEXT_RISE           = 8,    // Charlga, boss emote: the risen crone stands
    };
    inline constexpr std::uint8_t TEXT_RISEN_SWELLS = 0;   // a Risen Death's Head, boss emote: a tainted pool drunk

    namespace Tune
    {
        // Numbers over heroic (S:1114-1115): the burn, Chain Bolt and its jumps, Purity, Stir the Blood.
        inline constexpr float kBurnPct = 3.f;
        inline constexpr float kBoltPct = 50.f;
        inline constexpr float kJumpPct = 50.f;
        inline constexpr float kPurityPct = 70.f;
        inline constexpr float kStirPct = 60.f;

        // Stages 1 and 2: the tainted pools.
        inline constexpr std::uint32_t kTaintEvery = 3;         // one pool in three (D8's serial % 3 == 0)
        inline constexpr std::uint32_t kTaintDarkenMs = 2000;   // it darkens 2 s after it starts rising
        inline constexpr float kPlaguedBloodPct = 20.f;         // a player's drink: less healing received a stack
        inline constexpr std::uint32_t kPlagueBoltsMs = 20000;  // her drink: Plague Bolts this long
        inline constexpr float kStage2AtPct = 50.f;

        // Plague Bolt's patch (stages 1 and 2; s7 #33 A: 10% a second, no Weakened).
        inline constexpr float kPatchYd = 4.f;
        inline constexpr std::uint32_t kPatchMs = 20000;
        inline constexpr std::uint32_t kPatchArmMs = 1000;
        inline constexpr std::uint32_t kPatchTickMs = 1000;
        static_assert(kPatchTickMs == RazorfenKraulCharlga::Tune::kStainTickMs, "the patches tick in D8's one field");
        inline constexpr float kPatchPct = 10.f;
        inline constexpr float kFieldZBandYd = 4.f;             // D8's field's band (PuddleSet::kDefaultZBand)

        // Stage 2: the Risen Death's Head (two every 30 s; H3 walkers at the drill's crawl speed).
        inline constexpr std::uint32_t kRisenFirstMs = 20000;   // after stage 2 starts
        inline constexpr std::uint32_t kRisenEveryMs = 30000;
        inline constexpr std::uint32_t kRisenPerWave = 2;
        inline constexpr std::uint32_t kRisenRiseMs = 2000;     // it climbs out of the floor before it walks
        inline constexpr float kRisenSpeed = 2.f;               // yd/s (drill row 11's crawl speed=2)
        inline constexpr float kRisenReachYd = 2.f;
        inline constexpr std::uint32_t kRisenStuckMs = 4000;
        inline constexpr std::uint32_t kRisenRepickMs = 1000;
        inline constexpr std::uint32_t kRisenDrinkMs = 2000;
        static_assert(kRisenDrinkMs >= RazorfenKraulRework::kWarnFloorMs, "the Risen's drink meets the floor");
        inline constexpr float kRisenBurstYd = 8.f;
        inline constexpr float kRisenBurstPct = 30.f;
        inline constexpr float kRisenSpawnMinYd = 14.f;         // from the pool it will drink (the drill's 16 yd)
        inline constexpr float kRisenSpawnMaxYd = 20.f;
        inline constexpr float kRisenSpawnStepYd = 3.f;
        inline constexpr std::uint32_t kRisenSpawnBearings = 16;
        inline constexpr float kRisenBodyYd = 1.f;

        // The Plagued Abomination (s7 #30 A: the one tank holds both; s7 #33 A: the cleave 40% in its 8 yd frontal).
        inline constexpr std::uint32_t kCleaveFirstMs = 5000;
        inline constexpr std::uint32_t kCleaveEveryMs = 8000;
        inline constexpr std::uint32_t kCleaveCastMs = 2000;
        static_assert(kCleaveCastMs >= RazorfenKraulRework::kWarnFloorMs, "the cleave meets the warning floor");
        inline constexpr float kCleaveYd = 8.f;
        inline constexpr float kCleaveDeg = 90.f;
        inline constexpr float kCleavePct = 40.f;
        inline constexpr float kCloudYd = 8.f;
        inline constexpr std::uint32_t kCloudTickMs = 1000;
        inline constexpr std::uint32_t kCloudWarnMs = 1000;
        inline constexpr float kCloudPct = 5.f;

        // Her fall and rise (s7 #7 A): 5 s a corpse, then the crone at Health::kRisenCrone.
        inline constexpr std::uint32_t kFallMs = 5000;
        static_assert(kFallMs < RazorfenKraulCharlga::Tune::kFallSafetyMs, "the package rises her before D8's safety");

        // Stage 3.
        inline constexpr float kBoltDotPct = 5.f;               // Plague Bolt: a Disease, a second
        inline constexpr std::uint32_t kBoltDotMs = 10000;
        inline constexpr std::uint32_t kBoltDotTickMs = 1000;
        inline constexpr std::uint32_t kFesterEveryMs = 10000;  // Festering Ground: every stain grows
        inline constexpr float kFesterGrowYd = 1.f;
        inline constexpr float kFesterCapYd = 8.f;              // RB-60: the spec's 50 s mark (3 yd + 5 steps)
        inline constexpr float kFesterPct = 20.f;               // the stain's tick (heroic's 20%, Numbers().stainPct)
        inline constexpr std::uint32_t kFesterTickMs = 1000;
        static_assert(kFesterTickMs == RazorfenKraulCharlga::Tune::kStainTickMs, "Festering Ground is D8's stain tick");
        inline constexpr std::uint32_t kBloatEveryMs = 3000;
        inline constexpr float kBloatPct = 3.f;                 // a Swollen stack she fell with
        inline constexpr std::uint32_t kRotEveryMs = 5000;
        inline constexpr float kRotPct = 10.f;                  // more damage taken a stack, no cap

        inline constexpr std::uint32_t kRankEveryMs = 1000;     // the kill order is re-read this often
    }

    // Kill order (S "Bots": the Risen nearest a tainted pool first). Priorities of the descriptor's target entries.
    inline constexpr std::int8_t kRankRisenNearestTainted = 4;
    inline constexpr std::int8_t kRankRisenTainted = 3;
    inline constexpr std::int8_t kRankRisenPure = 2;
    inline constexpr std::int8_t kRankAbomination = 1;
    inline constexpr std::int8_t kRankAbominationTank = 3;     // the tank picks it up (s7 #30 A)

    // ---- stages ----------------------------------------------------------------------------------------------------

    // The stage her health and the rise put her in (stage 2 from 50%; stage 3 only after the rise).
    constexpr std::uint32_t StageFor(float healthPct, bool risen)
    {
        if (risen)
            return kStageCrone;
        return healthPct <= Tune::kStage2AtPct ? kStageAllies : kStageFirst;
    }

    // One pool in three is tainted in stages 1 and 2 (D8's serial counts its pools from 1).
    constexpr bool PoolTaintedAt(std::uint32_t stage, std::uint32_t serial)
    {
        return (stage == kStageFirst || stage == kStageAllies) && serial > 0 && serial % Tune::kTaintEvery == 0;
    }

    // Stage 3 has no pools and no walk to one (D8's Pool and Seek casts); every other cast runs in every stage.
    constexpr bool PoolsAt(std::uint32_t stage)
    {
        return stage != kStageCrone;
    }

    // ---- the numbers over heroic ------------------------------------------------------------------------------------

    // D8's heroic numbers raised to the hard mode's (never lowered: a hard mode is at least its heroic).
    constexpr RazorfenKraulCharlga::CharlgaNumbers AlliesNumbers(RazorfenKraulCharlga::CharlgaNumbers n)
    {
        n.burnPct = std::max(n.burnPct, Tune::kBurnPct);
        n.boltPct = std::max(n.boltPct, Tune::kBoltPct);
        n.jumpPct = std::max(n.jumpPct, Tune::kJumpPct);
        n.purityPct = std::max(n.purityPct, Tune::kPurityPct);
        n.stirPct = std::max(n.stirPct, Tune::kStirPct);
        n.stainPct = std::max(n.stainPct, Tune::kFesterPct);    // D8's stain tick, Festering Ground's in stage 3
        n.swollenCap = 0;   // uncapped, as heroic
        return n;
    }

    // Every field of `hard` at least `heroic`'s (a cap of 0 is none, the highest).
    constexpr bool NumbersAtLeast(RazorfenKraulCharlga::CharlgaNumbers const& hard,
        RazorfenKraulCharlga::CharlgaNumbers const& heroic)
    {
        bool const capOk = hard.swollenCap == 0 || (heroic.swollenCap != 0 && hard.swollenCap >= heroic.swollenCap);
        return hard.boltPct >= heroic.boltPct && hard.jumpPct >= heroic.jumpPct && hard.purityPct >= heroic.purityPct
            && hard.purityDrinkerPct >= heroic.purityDrinkerPct && hard.burnPct >= heroic.burnPct
            && hard.renewPct >= heroic.renewPct && hard.stainPct >= heroic.stainPct && hard.stirPct >= heroic.stirPct
            && capOk;
    }

    // ---- the Risen --------------------------------------------------------------------------------------------------

    struct PoolView
    {
        std::uint32_t id = 0;
        Vec2 at;
        bool tainted = false;
        bool claimed = false;   // another Risen is already bound for it
    };

    // A Risen's pool (H3, "tainted ones first"): the nearest unclaimed tainted pool, else the nearest unclaimed pure
    // one, else (every pool claimed) the nearest tainted, else the nearest. 0: no pool.
    inline std::uint32_t PickRisenPool(std::vector<PoolView> const& pools, Vec2 from)
    {
        std::uint32_t best = 0;
        int bestClass = 4;
        float bestDist = 0.f;
        for (PoolView const& p : pools)
        {
            if (!p.id)
                continue;
            int const cls = (p.claimed ? 2 : 0) + (p.tainted ? 0 : 1);
            float const d = std::hypot(p.at.x - from.x, p.at.y - from.y);
            if (cls < bestClass || (cls == bestClass && d < bestDist))
            {
                best = p.id;
                bestClass = cls;
                bestDist = d;
            }
        }
        return best;
    }

    struct RisenView
    {
        std::uint64_t guid = 0;
        bool bound = false;         // it has a pool
        bool tainted = false;       // its pool is tainted
        float distToPool = 0.f;
    };

    // The kill order of the Risen (S "Bots"): the one nearest its tainted pool first, then the rest bound for tainted
    // pools, then the others. One rank per view, in order.
    inline std::vector<std::int8_t> RisenRanks(std::vector<RisenView> const& risen)
    {
        std::vector<std::int8_t> out(risen.size(), kRankRisenPure);
        std::size_t nearest = risen.size();
        for (std::size_t i = 0; i < risen.size(); ++i)
        {
            if (!risen[i].bound || !risen[i].tainted)
                continue;
            out[i] = kRankRisenTainted;
            if (nearest == risen.size() || risen[i].distToPool < risen[nearest].distToPool)
                nearest = i;
        }
        if (nearest < risen.size())
            out[nearest] = kRankRisenNearestTainted;
        return out;
    }

    // The Risen's spawn ring around the pool it will drink: kRisenSpawnMinYd to kRisenSpawnMaxYd every
    // kRisenSpawnStepYd, kRisenSpawnBearings bearings from `startRad` (the floor and the hazards are the engine's
    // filter: PoolFloorOk and the fight's CleanSpot).
    inline std::vector<Vec2> RisenRing(Vec2 center, float startRad)
    {
        std::vector<Vec2> out;
        float constexpr kTwoPi = 6.2831853f;
        for (float r = Tune::kRisenSpawnMinYd; r <= Tune::kRisenSpawnMaxYd + 1e-3f; r += Tune::kRisenSpawnStepYd)
            for (std::uint32_t i = 0; i < Tune::kRisenSpawnBearings; ++i)
            {
                float const a = startRad + kTwoPi * float(i) / float(Tune::kRisenSpawnBearings);
                out.push_back({ center.x + r * std::cos(a), center.y + r * std::sin(a) });
            }
        return out;
    }

    // ---- stage 3 ----------------------------------------------------------------------------------------------------

    // Bloat: a pulse to everyone of 3% for every Swollen stack she fell with (0: no Bloat).
    constexpr float BloatPct(std::uint32_t swollen)
    {
        return Tune::kBloatPct * float(swollen);
    }

    // Rot: the damage taken multiplier at `stacks` (the aura's percent per stack, no cap).
    constexpr float RotTakenMult(std::uint32_t stacks)
    {
        return 1.f + Tune::kRotPct * float(stacks) / 100.f;
    }

    // Festering Ground: a stain of `startYd` after `grows` steps (capped, RB-60; a stain already past the cap keeps
    // its size).
    constexpr float FesterRadius(float startYd, std::uint32_t grows)
    {
        return std::min(startYd + Tune::kFesterGrowYd * float(grows), std::max(startYd, Tune::kFesterCapYd));
    }

    // ---- the trigger vial -------------------------------------------------------------------------------------------

    enum class VialRefusal : std::uint8_t
    {
        None,
        NotCharlga,         // the target is not Charlga Razorflank
        Bot,                // bots never arm it (rule 34)
        NotHeroic,
        Armed,              // the flag is already on
        AlliesDone,         // the hard mode is already killed this lockout
        CharlgaBusy,        // her encounter is in progress or done
        CharlgaDead,
        CharlgaInCombat,
        UserInCombat,
    };

    // The vial's whole check, reason by reason (VialRefusal::None exactly when RazorfenKraulRework::VialArmAllowed
    // holds and the target is Charlga).
    constexpr VialRefusal VialRefusalFor(bool isCharlga, bool heroic, std::uint32_t flag, std::uint32_t charlgaSlot,
        std::uint32_t alliesSlot, bool charlgaAlive, bool charlgaInCombat, bool userIsBot, bool userInCombat)
    {
        if (!isCharlga)
            return VialRefusal::NotCharlga;
        if (userIsBot)
            return VialRefusal::Bot;
        if (!heroic)
            return VialRefusal::NotHeroic;
        if (flag)
            return VialRefusal::Armed;
        if (alliesSlot == DungeonKit::State::Done)
            return VialRefusal::AlliesDone;
        if (charlgaSlot == DungeonKit::State::InProgress || charlgaSlot == DungeonKit::State::Done)
            return VialRefusal::CharlgaBusy;
        if (!charlgaAlive)
            return VialRefusal::CharlgaDead;
        if (charlgaInCombat)
            return VialRefusal::CharlgaInCombat;
        if (userInCombat)
            return VialRefusal::UserInCombat;
        return VialRefusal::None;
    }

    constexpr char const* VialRefusalText(VialRefusal why)
    {
        switch (why)
        {
            case VialRefusal::NotCharlga:
                return "Only Charlga Razorflank will drink the tainted blood.";
            case VialRefusal::Bot:
                return "Only a player may give Charlga the vial.";
            case VialRefusal::NotHeroic:
                return "The tainted blood stirs only in the heroic Kraul.";
            case VialRefusal::Armed:
                return "Charlga has already drunk the tainted blood.";
            case VialRefusal::AlliesDone:
                return "Charlga's new allies are already defeated this lockout.";
            case VialRefusal::CharlgaBusy:
                return "Charlga is past drinking anything now.";
            case VialRefusal::CharlgaDead:
                return "Charlga is dead.";
            case VialRefusal::CharlgaInCombat:
                return "Not while Charlga is fighting.";
            case VialRefusal::UserInCombat:
                return "You cannot do that while in combat.";
            case VialRefusal::None:
            default:
                return "";
        }
    }
}

#endif
