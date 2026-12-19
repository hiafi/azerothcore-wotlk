/*
 * mod-dungeon-bosses, Maraudon D1: Noxxion (13282), pure half (no engine headers; tests/mara_noxxion_test.cpp). Build
 * spec docs/dungeons/maraudon-rework.md "Noxxion" (S:232-404, Build spec 368-403), handoff section 3.5 D1 digest,
 * 3.6, 3.8, 3.9, 3.11 (P2, P3, P4, P5, P7) and section 10 (#20 A: off-floor Rupture and Shed points slide inward,
 * always five). Engine half: boss_noxxion_rework.cpp.
 *
 *   Spells    the WP's ids, inside kSpellsNoxxion (222300-222369), declared in apps/dbc-tools
 *             source/npcs/maraudon/noxxion.py at the same offsets (lib/test_mara_noxxion.py pins both sides)
 *   Tags      G1-TAGS-READY.txt's numbers for the same mechanics (1200-1205); 1206 the tank park (CLEAR2);
 *             1207-1219 free
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesNoxxion 302030-302037: 302030 the Slime Puddle's stalker; Noxxion's Spawn is the stock 13456
 *             (summon only, a new script: npc_noxxion_spawn)
 *
 * Frame as MaraudonRework.h: +x north, +y west; the room is ArenaFor(kSlot); every random pick goes through the floor
 * filter (MaraudonShared.h, rule 133).
 *
 * The rules this header owns (each host-tested):
 *   ShedMeter        one Shed per 5% of his maximum health TAKEN as damage (not a health line): healed health is shed
 *                    again; a burst owes several at once (they leave kShedGapMs apart)
 *   ShedDistance     the landing on the line to a player beyond 15 yd, clamped to 18-22 yd from him (a player farther
 *                    out still sees it fall between them); nobody beyond 15 yd: a random point 18-22 yd out
 *   RuptureBearings  five evenly spaced bearings at a random rotation, 20 yd out (each slid inward to floor)
 *   Rupture credit   the 50% Rupture is "its fifth is the 50% Shed" (spec counts): the next owed Shed is absorbed into
 *                    it, so a clean normal fight meets 18 Sheds + 5 Rupture Spawns = 23
 *   Engorged         +10% damage dealt a stack (the aura for his melee and Uppercut, the script for the Volley); cap 5
 *                    on normal, none on heroic (the spell's 255 is the ceiling, logged); the size grows 5% a stack to a
 *                    visual cap of x1.25 (RB-121)
 *   Tank park        CLEAR2: the bot tank's Park circle (Tune::kTankPark), clear of the Corruption Spewer's box
 *   Puddles          4 yd where a Spawn dies, 20 s (heroic 30 s, then it re-forms into a Spawn at full health where it
 *                    lay); a ceiling of kPuddleCeiling live puddles: the oldest one ends early (heroic: re-forms) and
 *                    a log line says so (RB-121)
 */

#ifndef MOD_DUNGEON_BOSSES_MARAUDON_NOXXION_LOGIC_H
#define MOD_DUNGEON_BOSSES_MARAUDON_NOXXION_LOGIC_H

#include "MaraudonRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace Noxxion
{
    // Every spell of this WP sits in this slice (MaraudonRework.h; ids.yaml reservation `maraudon`).
    inline constexpr MaraudonRework::IdSlice kSpellSlice = MaraudonRework::kSpellsNoxxion;
    inline constexpr MaraudonRework::IdSlice kTagBlock = MaraudonRework::kDrillTagsNoxxion;
    inline constexpr MaraudonRework::IdSlice kCreatureSlice = MaraudonRework::kCreaturesNoxxion;
    inline constexpr std::uint32_t kSlot = MaraudonRework::SLOT_NOXXION;
    inline constexpr std::uint32_t kEntry = MaraudonRework::NPC_NOXXION;
    inline constexpr std::uint32_t kSpawnEntry = MaraudonRework::NPC_NOXXIONS_SPAWN;     // 13456 (stock, summon only)
    inline constexpr char kKey[] = "noxxion";               // the log key and `.dbtest mara noxxion`
    inline constexpr char kSpawnScriptName[] = "npc_noxxion_spawn";

    // SPELL_<NAME> = kSpellSlice.first + n (noxxion.py names the same ids).
    enum NoxxionSpells : std::uint32_t
    {
        SPELL_SHED_LOB          = kSpellSlice.first + 0,    // the glob in flight to a landing (SV 14765, DEST)
        SPELL_SHED_LAND_LOOK    = kSpellSlice.first + 1,    // the burst on a Spawn as it lands (and as it is absorbed)
        SPELL_SHED_HIT          = kSpellSlice.first + 2,    // the Shed landing: resolve copy (Nature), tag 1200
        SPELL_RUPTURE_HIT       = kSpellSlice.first + 3,    // the Rupture landings: resolve copy (Nature), tag 1201
        SPELL_ENGORGED          = kSpellSlice.first + 4,    // the stack Reabsorb gives him (Feast's stackSpell)
        SPELL_PUDDLE_HIT        = kSpellSlice.first + 5,    // the Slime Puddle's tick: a script hit (Nature)
        SPELL_PUDDLE_LOOK       = kSpellSlice.first + 6,    // the goo on a puddle's stalker (SV 90343)
        SPELL_TOXIC_VOLLEY      = kSpellSlice.first + 7,    // the hit and its Poison (dispel reward), SV 4202
    };
    inline constexpr std::uint32_t kSpellsUsed = 8;
    static_assert(SPELL_TOXIC_VOLLEY <= kSpellSlice.last, "Noxxion's spells leave his slice");
    static_assert(SPELL_TOXIC_VOLLEY - kSpellSlice.first + 1 == kSpellsUsed, "kSpellsUsed");

    // The stock Uppercut (kept, section 3.5 Build spec "stock, scaled": Engorged's damage done raises it).
    inline constexpr std::uint32_t kSpellUppercut = 10966;

    // NPC_<NAME> = kCreatureSlice.first + n.
    enum NoxxionCreatures : std::uint32_t
    {
        NPC_SLIME_PUDDLE        = kCreatureSlice.first + 0,     // 302030: a puddle's stalker (the goo), invisible
    };
    static_assert(NPC_SLIME_PUDDLE <= kCreatureSlice.last, "Noxxion's creatures leave his slice");

    // TAG_<NAME> = kTagBlock.first + n: G1-TAGS-READY.txt's numbers (drill row 1, cycle 0).
    enum NoxxionTags : std::uint32_t
    {
        TAG_SHED                = kTagBlock.first + 0,  // 1200 Shed landing (gated; live: the registry circle)
        TAG_RUPTURE             = kTagBlock.first + 1,  // 1201 Rupture's five circles (gated; live)
        TAG_PUDDLE              = kTagBlock.first + 2,  // 1202 Slime Puddle (gated(2); live: PuddleField's zone)
        TAG_REABSORB            = kTagBlock.first + 3,  // 1203 a Spawn reaching him (group; drill only, live logs)
        TAG_REFORM_REABSORB     = kTagBlock.first + 4,  // 1204 H a re-formed Spawn reaching him (group; drill only)
        TAG_VOLLEY              = kTagBlock.first + 5,  // 1205 Toxic Volley (live-only: logs; a script hit)
        TAG_TANK_PARK           = kTagBlock.first + 6,  // 1206 the bot tank's Park circle off the Spewer (CLEAR2)
    };
    static_assert(TAG_TANK_PARK <= kTagBlock.last, "Noxxion's tags leave his block");

    // creature_text groups (noxxion.py TEXTS; the rev renders them). Boss emotes (type 41).
    enum NoxxionTexts : std::uint8_t
    {
        TEXT_RUPTURE            = 0,    // "%s swells and begins to come apart!"
        TEXT_FIRST_REABSORB     = 1,    // "%s draws a piece of himself back in."
        TEXT_REFORM             = 2,    // heroic, the first puddle re-forming: "%s's spilled slime begins to stir."
    };

    // `.dbtest mara noxxion <subcommand>` (DoAction / GetData on the boss AI).
    enum NoxxionTestActions : std::int32_t
    {
        ACTION_TEST_SHED        = 1,
        ACTION_TEST_RUPTURE     = 2,
        ACTION_TEST_VOLLEY      = 3,
        ACTION_TEST_UPPERCUT    = 4,
        ACTION_TEST_REFORM      = 5,    // the oldest puddle ends now (heroic: it re-forms)
    };
    enum NoxxionTestData : std::uint32_t
    {
        DATA_TEST_ENGAGED       = 1,
        DATA_TEST_SPAWNS        = 2,    // living Spawns
        DATA_TEST_PUDDLES       = 3,
        DATA_TEST_SHEDS         = 4,
        DATA_TEST_ABSORBED      = 5,
    };

    // The visual picks (VISUALS-REPORT "Per-boss id constants" NOXXION; handoff section 3.10). WP-V's _visuals.py owns
    // the ids (a Shared-file request in the D1 report); noxxion.py names the same numbers.
    namespace Visual
    {
        inline constexpr std::uint32_t kShed = 14765;           // SlimeLesserExplode lob (SpellMissileMotion 40)
        inline constexpr std::uint32_t kShedLand = 94171;       // V's new row: BloodyExplosionGreen x2
        inline constexpr std::uint32_t kPuddleArea = 90342;     // shipped Deadmines goo, PersistentArea (x0.167)
        inline constexpr std::uint32_t kPuddle = 90343;         // ... its State twin (on the stalker)
        inline constexpr std::uint32_t kVolley = 4202;          // Toxic Volley 21687's own
        inline constexpr std::uint32_t kBodyDisplay = 11172;    // stock
        inline constexpr std::uint32_t kSpawnDisplay = 5492;    // stock
        inline constexpr std::uint32_t kWrongPuddle = 14860;    // Goo_Flow_State, a 47.8 yd mesh: never wired (VR)
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        using MaraudonRework::NH;

        inline constexpr std::uint32_t kWarnFloorMs = MaraudonRework::kWarnFloorMs;     // rule 7
        inline constexpr NH<std::uint32_t> kHealth = MaraudonRework::Health::kNoxxion;
        inline constexpr NH<std::uint32_t> kSpawnHealth{ 1800, 4500 };     // section 3.6 (adds at the spec's values)

        // Shed: one per 5% of his maximum health taken; the landing.
        inline constexpr float kShedPct = 5.f;
        inline constexpr std::uint32_t kShedGapMs = 250;            // owed Sheds leave this far apart
        inline constexpr float kShedAimBeyondYd = 15.f;             // the tank rule: never at a player within 15 yd
        inline constexpr float kShedMinYd = 18.f;
        inline constexpr float kShedMaxYd = 22.f;
        inline constexpr float kLandRadiusYd = 5.f;
        inline constexpr std::uint32_t kLandWarnMs = 2000;
        inline constexpr NH<float> kLandPct{ 35.f, 60.f };          // Weakened on both
        inline constexpr std::uint32_t kShedRetries = 6;            // random picks that fail the floor: re-roll

        // Rupture: once, the first time at or below 50%.
        inline constexpr float kRuptureHealthPct = 50.f;
        inline constexpr std::uint32_t kRuptureCount = 5;
        inline constexpr float kRuptureYd = 20.f;
        inline constexpr std::uint32_t kRuptureWarnMs = 3000;       // the emote and the five circles
        inline constexpr std::uint32_t kRuptureCredit = 1;          // the 50% Shed is its fifth (spec counts)
        inline constexpr float kRuptureRetryStepDeg = 12.f;         // a point with no floor even at 10 yd: turn

        // The glob's flight (a lob from him; it lands as the warning ends).
        inline constexpr float kLobSpeed = 10.f;                    // yd/s (noxxion.py Speed)

        // The crawl (KT-MAR's Chaser ramp): 2.5 yd/s, 15% faster a second alive, compound, no design cap.
        // R-C1 A (user 2026-12-19, CLEAR1): no ramp on normal (a flat 2.5 yd/s); heroic keeps the 15% ramp. Bots took
        // 862 s on normal with ~43% of Spawns absorbed against early crawls of 2.3-4.3 s.
        inline constexpr float kCrawlSpeed = 2.5f;
        // R-C4 B (user 2026-12-19, CLEAR3): heroic ramp 15% -> 2% (a 20 yd crawl ~3.1 s -> ~6.2 s). CLEAR3 heroic had
        // him at 48% at 75 s, then 39 reabsorbs healed him to full and 39 Engorged stacks one-shot the party.
        inline constexpr NH<float> kCrawlRampPct{ 0.f, 2.f };
        inline constexpr std::uint32_t kCrawlRampStepMs = 250;
        inline constexpr float kReachYd = 3.f;                      // Reabsorb within 3 yd
        inline constexpr std::uint32_t kCrawlControlMs = 1000;      // a stun or a knockback holds it this long

        // Reabsorb (the kit's Feast, FoodPulled) and Engorged.
        // R-C6 A (user 2026-12-19, CLEAR4): heroic 5% -> 2.5%, under normal's 4% on purpose: heroic re-forms its
        // puddles into Spawns and has no Engorged cap, so it reabsorbs far more (CLEAR4: 33, 9 in 10 s took him
        // 50% -> 87%). Heroic still heals more in total.
        inline constexpr NH<float> kReabsorbHealPct{ 4.f, 2.5f };
        inline constexpr std::uint32_t kReabsorbMs = 500;           // the Spawn sinks in (still killable)
        inline constexpr std::uint32_t kReabsorbApproachMs = 4000;  // pulled in after a drag: past this, it fails
        inline constexpr NH<std::uint32_t> kEngorgedCap{ 5, 0 };    // 0: none (heroic)
        inline constexpr std::uint32_t kEngorgedCeiling = 255;      // the spell's CumulativeAura (RB-121)
        inline constexpr float kEngorgedPct = 10.f;                 // damage dealt a stack
        inline constexpr float kEngorgedScalePerStack = 0.05f;
        inline constexpr float kEngorgedScaleCap = 1.25f;           // the visual cap (RB-121)

        // Slime Puddle.
        inline constexpr float kPuddleRadiusYd = 4.f;
        inline constexpr std::uint32_t kPuddleArmMs = 500;          // it forms; no warning (spec)
        inline constexpr NH<std::uint32_t> kPuddleLifeMs{ 20000, 30000 };   // heroic: then a Spawn re-forms
        inline constexpr NH<float> kPuddlePct{ 5.f, 20.f };         // a second, no Weakened
        inline constexpr std::uint32_t kPuddleTickMs = 1000;
        inline constexpr std::uint32_t kPuddleCeiling = 60;         // live puddles (RB-121; spec: about 25 late)

        // Toxic Volley: instant, everyone in the fight within 45 yd, tank included.
        inline constexpr std::uint32_t kVolleyFirstMinMs = 4000;
        inline constexpr std::uint32_t kVolleyFirstMaxMs = 8000;
        inline constexpr std::uint32_t kVolleyEveryMs = 13000;
        inline constexpr float kVolleyYd = 45.f;
        inline constexpr NH<float> kVolleyPct{ 12.f, 20.f };
        inline constexpr NH<float> kVolleyPoisonPct{ 10.f, 20.f };  // over the Poison's life
        inline constexpr std::uint32_t kVolleyPoisonMs = 10000;
        inline constexpr std::uint32_t kVolleyPoisonTickMs = 2000;  // noxxion.py amplitude
        inline constexpr std::uint8_t kVolleyDispelPriority = 1;    // a reward

        // Uppercut (stock 10966) on his target (stock SmartAI row 1's timers: 9-14 s, then 13 s).
        inline constexpr std::uint32_t kUppercutFirstMinMs = 9000;
        inline constexpr std::uint32_t kUppercutFirstMaxMs = 14000;
        inline constexpr std::uint32_t kUppercutEveryMs = 13000;

        // The kill order (KT-MAR's KillOrderBook): Spawns above him, the nearest him first.
        inline constexpr std::uint8_t kOrderTop = 5;
        inline constexpr std::uint8_t kOrderFloor = 1;
        inline constexpr std::uint32_t kOrderPeriodMs = 1000;

        // Live Spawns logged every this many (heroic has no cap: the re-forms are the enrage).
        inline constexpr std::uint32_t kSpawnLogEvery = 10;

        // Rule 108's switch: draw the floor circles (section 7 #32 A, the GM water check). Off: telegraph-only.
        inline constexpr bool kDrawFloorMarkers = true;

        // Maraudon CLEAR2 (fix 4, user 2026-12-19): the bot tank's spot. With none, BM escapes walked the tank, and
        // the boss with him, into the hollow Corruption Spewer, and the healer and ranged lost sight of both for most
        // of the fight. The DIAG's (1122, -207) is on the pond's edge (a water poly, half its 5 yd circle in the
        // pond); this is the nearest point 7.6 yd south-east whose whole 5 yd circle is dry navmesh floor, 17 yd off
        // the shell, 25 yd from his spawn. Of the floor 10-30 yd round it, 2% is out of sight (room and Spewer; the
        // DIAG's point 9%, the tank inside the shell 94%). Bots only (tank eligible), no telegraph.
        inline constexpr DungeonKit::Vec2 kTankPark{ 1119.f, -214.f };
        inline constexpr float kTankParkRadiusYd = 5.f;
        inline constexpr std::uint32_t kTankParkMs = 120000;
        inline constexpr std::uint32_t kTankParkRenewMs = 60000;
        inline constexpr float kTankParkSpewerClearYd = 6.f;        // the circle's edge at least this far off the shell
    }

    // The Corruption Spewer's eye-height box (GO 178570, guid 32906; its .vmo placed as GameObjectModel does, CLEAR2
    // DIAG): +x north, +y west. Spell line of sight counts the shell; the navmesh does not.
    inline constexpr float kSpewerMinX = 1129.4f;
    inline constexpr float kSpewerMaxX = 1152.6f;
    inline constexpr float kSpewerMinY = -200.6f;
    inline constexpr float kSpewerMaxY = -179.3f;

    // The 2D distance from `p` to the Spewer's box (0 inside it).
    inline float SpewerBoxDistance(DungeonKit::Vec2 p)
    {
        float const dx = std::max({ kSpewerMinX - p.x, 0.f, p.x - kSpewerMaxX });
        float const dy = std::max({ kSpewerMinY - p.y, 0.f, p.y - kSpewerMaxY });
        return std::hypot(dx, dy);
    }

    // The tank Park circle keeps the boss's whole circle clear of the shell by kTankParkSpewerClearYd.
    inline bool TankParkClearOfSpewer(DungeonKit::Vec2 center = Tune::kTankPark, float radius = Tune::kTankParkRadiusYd)
    {
        return SpewerBoxDistance(center) - radius >= Tune::kTankParkSpewerClearYd;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rules
    // ----------------------------------------------------------------------------------------------------------------

    // The next time a beat is due after `due` fired at `now` (never in the past; RFD and Gnomeregan's argument order).
    constexpr std::uint64_t NextDue(std::uint64_t due, std::uint32_t period, std::uint64_t now)
    {
        std::uint64_t next = due + period;
        if (next <= now)
            next = now + period;
        return next;
    }

    // One Shed per `pct` percent of the maximum health taken as damage (counted, not a health line). Add returns how
    // many Sheds this hit owes (a burst can owe several); the rest carries to the next hit.
    class ShedMeter
    {
    public:
        std::uint32_t Add(std::uint64_t damage, std::uint32_t maxHealth, float pct = Tune::kShedPct)
        {
            std::uint64_t const step = Step(maxHealth, pct);
            if (!step)
                return 0;
            _taken += damage;
            std::uint32_t owed = 0;
            while (_taken >= step)
            {
                _taken -= step;
                ++owed;
            }
            _total += owed;
            return owed;
        }

        static std::uint64_t Step(std::uint32_t maxHealth, float pct = Tune::kShedPct)
        {
            if (!maxHealth || pct <= 0.f)
                return 0;
            return std::max<std::uint64_t>(1, static_cast<std::uint64_t>(std::llround(double(maxHealth)
                * double(pct) / 100.0)));
        }

        std::uint64_t Carried() const { return _taken; }
        std::uint32_t Total() const { return _total; }
        void Reset() { _taken = 0; _total = 0; }

    private:
        std::uint64_t _taken = 0;
        std::uint32_t _total = 0;
    };

    // The landing's distance from him on the line to its player: the player's own distance, clamped to 18-22 yd.
    constexpr float ShedDistance(float playerYd)
    {
        return std::clamp(playerYd, Tune::kShedMinYd, Tune::kShedMaxYd);
    }

    // A random landing's distance from a roll in [0, 1).
    constexpr float RandomShedDistance(float roll)
    {
        return Tune::kShedMinYd + std::clamp(roll, 0.f, 1.f) * (Tune::kShedMaxYd - Tune::kShedMinYd);
    }

    // Who a Shed may be aimed at: a player more than 15 yd from him (the tank rule).
    constexpr bool ShedAimable(float playerYd)
    {
        return playerYd > Tune::kShedAimBeyondYd;
    }

    // Rupture's five bearings: evenly spaced from `rotation` (radians), each in [0, 2 pi).
    inline std::array<float, Tune::kRuptureCount> RuptureBearings(float rotation)
    {
        std::array<float, Tune::kRuptureCount> out{};
        float const step = DungeonKit::kTwoPi / float(Tune::kRuptureCount);
        for (std::uint32_t i = 0; i < Tune::kRuptureCount; ++i)
        {
            float o = std::fmod(rotation + float(i) * step, DungeonKit::kTwoPi);
            if (o < 0.f)
                o += DungeonKit::kTwoPi;
            out[i] = o;
        }
        return out;
    }

    // Rupture fires once, the first time his health is at or below 50%.
    constexpr bool RuptureDue(float healthPct, bool fired)
    {
        return !fired && healthPct <= Tune::kRuptureHealthPct;
    }

    // The glob's launch delay so it lands as the warning ends (Gnomeregan VF6 and BFD Aku'mai precedent; at once
    // when the flight is longer than the warning).
    inline std::uint32_t LobLaunchDelayMs(float distanceYd, std::uint32_t warnMs, float speed = Tune::kLobSpeed)
    {
        if (speed <= 0.f)
            return 0;
        double const flightMs = double(std::max(0.f, distanceYd)) / double(speed) * 1000.0;
        return flightMs >= double(warnMs) ? 0u : static_cast<std::uint32_t>(double(warnMs) - flightMs);
    }

    // Engorged: the Volley's factor (the aura covers his melee and Uppercut; the script hits ignore caster modifiers,
    // so the script adds it) and his size.
    constexpr float EngorgedFactor(std::uint32_t stacks)
    {
        return 1.f + Tune::kEngorgedPct * float(stacks) / 100.f;
    }

    constexpr float EngorgedScale(std::uint32_t stacks)
    {
        return std::min(Tune::kEngorgedScaleCap, 1.f + Tune::kEngorgedScalePerStack * float(stacks));
    }

    // The Volley's percents with the stacks: the hit, and one Poison tick (the Poison's share spread over its ticks).
    constexpr float VolleyPct(bool heroic, std::uint32_t stacks)
    {
        return Tune::kVolleyPct(heroic) * EngorgedFactor(stacks);
    }

    constexpr std::uint32_t VolleyPoisonTicks()
    {
        return Tune::kVolleyPoisonMs / Tune::kVolleyPoisonTickMs;
    }

    constexpr float VolleyPoisonTickPct(bool heroic, std::uint32_t stacks)
    {
        return Tune::kVolleyPoisonPct(heroic) * EngorgedFactor(stacks) / float(VolleyPoisonTicks());
    }

    // A puddle's end: normal it dries up; heroic it gathers into a Spawn where it lay.
    enum class PuddleEnd : std::uint8_t
    {
        Stays,
        Dries,
        Reforms,
    };

    constexpr PuddleEnd PuddleStep(std::uint32_t ageMs, bool heroic)
    {
        if (ageMs < Tune::kPuddleLifeMs(heroic))
            return PuddleEnd::Stays;
        return heroic ? PuddleEnd::Reforms : PuddleEnd::Dries;
    }

    // A meal that ended without eating (Feast onFail: pulled past kReabsorbApproachMs after a drag, or the food never
    // began): a living Spawn the fight still tracks crawls at him again and re-queues on arrival (R-1-A m1: the crawl
    // ended on its first arrival, so it stood where it was for the rest of the fight). A dead Spawn already left its
    // puddle; a forgotten one is gone.
    enum class MissedMeal : std::uint8_t
    {
        Recrawl,
        Drop,
    };

    constexpr MissedMeal AfterMissedMeal(bool engaged, bool spawnAlive, bool tracked)
    {
        return engaged && spawnAlive && tracked ? MissedMeal::Recrawl : MissedMeal::Drop;
    }

    // Past the ceiling the oldest puddle ends early (heroic: it re-forms), so slime is never destroyed.
    constexpr bool PuddleOverCeiling(std::uint32_t live)
    {
        return live >= Tune::kPuddleCeiling;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Counts and the rule 20 row (section 3.6: the pinned heroic basis 3,930 effective)
    // ----------------------------------------------------------------------------------------------------------------

    // Sheds while he lives in a fight without heals: one per 5% but the one at 100% (he is dead).
    constexpr std::uint32_t CleanSheds()
    {
        return static_cast<std::uint32_t>(100.f / Tune::kShedPct) - 1;
    }

    // The Spawns of a clean fight: the Sheds less the Rupture's credit, plus Rupture's five (spec: 23).
    constexpr std::uint32_t CleanSpawns()
    {
        return CleanSheds() - Tune::kRuptureCredit + Tune::kRuptureCount;
    }

    // Seconds to kill him and his first-generation Spawns at `groupDps` (no re-forms, no Reabsorb).
    constexpr float CleanKillSec(bool heroic, float groupDps)
    {
        return (float(Tune::kHealth(heroic)) + float(CleanSpawns()) * float(Tune::kSpawnHealth(heroic))) / groupDps;
    }
}

#endif
