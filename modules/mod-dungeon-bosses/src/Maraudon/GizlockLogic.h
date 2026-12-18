/*
 * mod-dungeon-bosses, Maraudon D8: Tinkerer Gizlock (13601), pure half (no engine headers;
 * tests/mara_gizlock_test.cpp). Build spec docs/dungeons/maraudon-rework.md "Tinkerer Gizlock" (S:1423-1599, Build
 * spec 1565-1599), handoff section 3.5 D8 digest, 3.6, 3.8, 3.9, 3.11 (P1 BarLatch, P2 floor filter, P5 the heroic
 * ZoneSet field, P6 the moving mine) and section 10 (#8 A: the heroic field is ONE kit MineField; #18 A: his ruled
 * point). Engine half: boss_tinkerer_gizlock_rework.cpp.
 *
 *   Spells    the WP's ids, inside kSpellsGizlock (222760-222829), declared in apps/dbc-tools
 *             source/npcs/maraudon/tinkerer_gizlock.py at the same offsets (lib/test_mara_gizlock.py pins both sides)
 *   Tags      G1-TAGS-READY.txt's numbers for the same mechanics (1340-1346); 1347-1359 free
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesGizlock 302084-302091: 302084 the Hypertech Mine (the look of a mine: Goblin Land Mine 7527's
 *             model while it arms, then a mound on normal and nothing on heroic), 302085 the Bomb's blast stalker
 *
 * Frame as MaraudonRework.h: +x north, +y west; the room is ArenaFor(kSlot); every random pick goes through the floor
 * filter (MaraudonShared.h, rule 133).
 *
 * The rules this header owns (each host-tested):
 *   Beats            Bomb (6 s, then 12 s), Flash Bomb (10 s, then 20 s), Goblin Dragon Gun (18 s, then 25 s) and the
 *                    heroic beacon (8 s before each gun wind-up). The gun goes first; Bomb, then Flash Bomb, wait for
 *                    a running bar and for the whole gun (wind-up and channel); a late beat keeps its grid, at
 *                    least half a period on (NextDue)
 *   Mines a Bomb     normal 2 each up to the cap of 16 (at the cap a Bomb scatters none); heroic 3 each, no cap (a
 *                    ceiling of kMineCeiling live mines for the server: the oldest fizzles, logged; RB-121)
 *   Scatter          within 8 yd of the landing, never within 4 yd of a player, on the floor (rule 133)
 *   The flame        a 20 yd, 30 degree cone on his facing; during the channel he turns after his target at most 30
 *                    degrees a second; every mine inside it goes off
 *   Mine near him    a blast within 5 yd of him takes 1% of his maximum health (never the killing blow)
 */

#ifndef MOD_DUNGEON_BOSSES_MARAUDON_GIZLOCK_LOGIC_H
#define MOD_DUNGEON_BOSSES_MARAUDON_GIZLOCK_LOGIC_H

#include "MaraudonRework.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

namespace Gizlock
{
    // Every spell of this WP sits in this slice (MaraudonRework.h; ids.yaml reservation `maraudon`).
    inline constexpr MaraudonRework::IdSlice kSpellSlice = MaraudonRework::kSpellsGizlock;
    inline constexpr MaraudonRework::IdSlice kTagBlock = MaraudonRework::kDrillTagsGizlock;
    inline constexpr MaraudonRework::IdSlice kCreatureSlice = MaraudonRework::kCreaturesGizlock;
    inline constexpr std::uint32_t kSlot = MaraudonRework::SLOT_GIZLOCK;
    inline constexpr std::uint32_t kEntry = MaraudonRework::NPC_GIZLOCK;
    inline constexpr char kKey[] = "gizlock";               // the log key and `.dbtest mara gizlock`

    // SPELL_<NAME> = kSpellSlice.first + n (tinkerer_gizlock.py names the same ids).
    enum GizlockSpells : std::uint32_t
    {
        SPELL_BOMB_BAR          = kSpellSlice.first + 0,    // the 2 s bar (the registry's circles own the hit)
        SPELL_BOMB_HIT          = kSpellSlice.first + 1,    // the Bomb circle: resolve copy (Fire), tag 1340
        SPELL_BOMB_LOOK         = kSpellSlice.first + 2,    // the blast on the landing's stalker (SV 94180)
        SPELL_MINE_HIT          = kSpellSlice.first + 3,    // a mine's blast: resolve copy (Fire), tags 1341 / 1342
        SPELL_MINE_BLAST_LOOK   = kSpellSlice.first + 4,    // the blast on the mine as it goes (SV 889)
        SPELL_MINE_GLOW         = kSpellSlice.first + 5,    // the arming blink and the glow under a flash (SV 94183)
        SPELL_MINE_SELF_HIT     = kSpellSlice.first + 6,    // a blast within 5 yd of him: 1% of his health (tag 1346)
        SPELL_FLASH_BAR         = kSpellSlice.first + 7,    // the 1.5 s bar
        SPELL_FLASH_HIT         = kSpellSlice.first + 8,    // the flash on every fight player (script hit, SV 94181)
        SPELL_FLASH_SIGHT       = kSpellSlice.first + 9,    // 6 s: the mines' markers show (invisibility detection)
        SPELL_GUN_WINDUP        = kSpellSlice.first + 10,   // the 2 s wind-up bar
        SPELL_GUN_CHANNEL       = kSpellSlice.first + 11,   // the flame's channel look (channel fields, SV 94182)
        SPELL_GUN_FLAME         = kSpellSlice.first + 12,   // the cone's tick: resolve copy (Fire), tag 1343
        SPELL_BEACON            = kSpellSlice.first + 13,   // heroic: the 8 s mark over the pointed-at player
        SPELL_FURROW            = kSpellSlice.first + 14,   // heroic: the furrow on a digging mine (SV 94184)
        SPELL_SHOOT_LOOK        = kSpellSlice.first + 15,   // the bullet on his Shoot (SV 567; 16100 has none)
    };
    inline constexpr std::uint32_t kSpellsUsed = 16;
    static_assert(SPELL_SHOOT_LOOK <= kSpellSlice.last, "Gizlock's spells leave his slice");
    static_assert(SPELL_SHOOT_LOOK - kSpellSlice.first + 1 == kSpellsUsed, "kSpellsUsed");

    // The stock Shoot (kept, spec "Every 2 sec on his target").
    inline constexpr std::uint32_t kSpellShoot = 16100;

    // NPC_<NAME> = kCreatureSlice.first + n.
    enum GizlockCreatures : std::uint32_t
    {
        NPC_HYPERTECH_MINE      = kCreatureSlice.first + 0,     // 302084: a mine's look (no script, no target)
        NPC_BOMB_BLAST          = kCreatureSlice.first + 1,     // 302085: the Bomb's blast on its landing, invisible
    };
    static_assert(NPC_BOMB_BLAST <= kCreatureSlice.last, "Gizlock's creatures leave his slice");

    // TAG_<NAME> = kTagBlock.first + n: G1-TAGS-READY.txt's numbers (drill row 8, cycle 7).
    enum GizlockTags : std::uint32_t
    {
        TAG_BOMB                = kTagBlock.first + 0,  // 1340 Bomb (5 yd at a member; live: the registry circle)
        TAG_MINE                = kTagBlock.first + 1,  // 1341 normal Hypertech Mine (TwoRingMines, a mound shows)
        TAG_FIELD               = kTagBlock.first + 2,  // 1342 H the mine field (ONE ZoneSet, unseen)
        TAG_GUN                 = kTagBlock.first + 3,  // 1343 Goblin Dragon Gun (20 yd 30 degree cone, turning)
        TAG_SWEPT               = kTagBlock.first + 4,  // 1344 a mine the flame set off (live: logs; drill reported)
        TAG_DIG                 = kTagBlock.first + 5,  // 1345 H Mine, Not Yours: the mines digging at the beacon
        TAG_NEAR_HIM            = kTagBlock.first + 6,  // 1346 a mine near him / the Flash Bomb pulse (live-only)
    };
    static_assert(TAG_NEAR_HIM <= kTagBlock.last, "Gizlock's tags leave his block");

    // creature_text groups (tinkerer_gizlock.py TEXTS; the rev renders 1-3, group 0 is his stock yell).
    enum GizlockTexts : std::uint8_t
    {
        TEXT_AGGRO              = 0,    // stock yell: "Mine! Mine! Mine! Gizlock is the ruler of this domain! ..."
        TEXT_MINE_TRIPPED       = 1,    // yell: "Hey! That one was MINE!"
        TEXT_GUN                = 2,    // boss emote: "%s fires up the Goblin Dragon Gun!"
        TEXT_BEACON             = 3,    // heroic boss emote: "%s points at $n. "Mine!""
    };

    // `.dbtest mara gizlock <subcommand>` (DoAction / GetData on the boss AI).
    enum GizlockTestActions : std::int32_t
    {
        ACTION_TEST_BOMB        = 1,
        ACTION_TEST_FLASH       = 2,
        ACTION_TEST_GUN         = 3,
        ACTION_TEST_BEACON      = 4,    // heroic only (the field digs)
    };
    enum GizlockTestData : std::uint32_t
    {
        DATA_TEST_ENGAGED       = 1,
        DATA_TEST_MINES         = 2,    // live mines
        DATA_TEST_ARMED         = 3,
        DATA_TEST_GUN           = 4,    // GunPhase
    };

    // The visual picks (VISUALS-REPORT "Per-boss id constants" GIZLOCK; handoff section 3.10, VR flags 9 and 10).
    // WP-V's _visuals.py owns the ids (a Shared-file request in the D8 report); tinkerer_gizlock.py names the same.
    namespace Visual
    {
        inline constexpr std::uint32_t kBodyDisplay = 7125;     // stock GoblinMale
        inline constexpr std::uint32_t kMineDisplay = 6271;     // LandMine01 (Goblin Land Mine 7527), while it arms
        inline constexpr std::uint32_t kMoundDisplay = 90422;   // V's new CDI: DirtMound01 ~x0.5 (normal, buried)
        inline constexpr std::uint32_t kInvisibleDisplay = 11686;   // heroic, buried: nothing shows (ruling 8)
        inline constexpr std::uint32_t kBomb = 94180;           // V's new SV: SV 889's blast (SV 148 is WRONG)
        inline constexpr std::uint32_t kFlash = 94181;          // V's new SV: the flash, no Fear State (12861 WRONG)
        inline constexpr std::uint32_t kGun = 94182;            // V's new SV: SV 2857 x1.6, about 20 yd (2857 WRONG)
        inline constexpr std::uint32_t kGlow = 94183;           // V's new SV: flare_state_base ~x0.3
        inline constexpr std::uint32_t kFurrow = 94184;         // V's new SV: BurrowEarth_Brown ~x0.35
        inline constexpr std::uint32_t kMineBlast = 889;        // stock (VR: 10865 RISKY, 10873 WRONG)
        inline constexpr std::uint32_t kBeaconFirst = 94014;    // shipped DM Raid_UI_FX columns 94014-94021
        inline constexpr std::uint32_t kBeaconLast = 94021;
        inline constexpr std::uint32_t kBeacon = kBeaconFirst;
        inline constexpr std::uint32_t kShootMissile = 567;     // Multi-Shot 21390's missile (16100 has none: WRONG)
        inline constexpr std::uint32_t kWrongBomb = 148;        // StunSwirl: never wired
        inline constexpr std::uint32_t kWrongFlash = 12861;     // Fear State: never wired
        inline constexpr std::uint32_t kWrongGun = 2857;        // 12.5 yd: never wired
        inline constexpr std::uint32_t kWrongBlast = 10873;     // never wired
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        using MaraudonRework::NH;

        inline constexpr std::uint32_t kWarnFloorMs = MaraudonRework::kWarnFloorMs;     // rule 7
        inline constexpr NH<std::uint32_t> kHealth = MaraudonRework::Health::kGizlock;

        // Shoot (the stock 16100) on his target every 2 s, out of melee range, outside the gun.
        inline constexpr std::uint32_t kShootEveryMs = 2000;

        // Bomb: a 2 s bar at two random players, the tank included; a 5 yd circle under each.
        inline constexpr std::uint32_t kBombFirstMs = 6000;
        inline constexpr std::uint32_t kBombEveryMs = 12000;
        inline constexpr std::uint32_t kBombCastMs = 2000;
        inline constexpr std::uint32_t kBombTargets = 2;
        inline constexpr float kBombRadiusYd = 5.f;
        inline constexpr NH<float> kBombPct{ 30.f, 60.f };          // Weakened on both
        inline constexpr std::uint32_t kBlastStalkerMs = 3000;      // the landing's look lives this long

        // Hypertech Mine (the library's Landmine L5): scattered by each Bomb.
        inline constexpr NH<std::uint32_t> kMinesPerBomb{ 2, 3 };
        inline constexpr float kScatterYd = 8.f;                    // within 8 yd of the landing
        inline constexpr float kScatterClearYd = 4.f;               // never within 4 yd of a player
        inline constexpr std::uint32_t kScatterTries = 12;          // random picks that fail: re-roll
        inline constexpr float kMineTriggerYd = 3.f;
        inline constexpr float kMineBlastYd = 5.f;
        inline constexpr float kMineZBandYd = 6.f;
        inline constexpr std::uint32_t kMineArmMs = 3000;           // it blinks, then buries itself
        inline constexpr NH<std::uint32_t> kMineGraceMs{ 500, 0 };  // normal: the kit's default (KT Q5); heroic at once
        inline constexpr NH<float> kMinePct{ 35.f, 70.f };          // Weakened on both
        inline constexpr std::uint32_t kMineCapNormal = 16;         // at the cap a Bomb scatters none
        inline constexpr NH<float> kChainYd{ 0.f, 8.f };            // heroic Chain Reaction (normal: none)
        inline constexpr std::uint32_t kMineCeiling = 150;          // heroic live mines (RB-121; 60 at the kill)
        inline constexpr std::uint32_t kMineLogEvery = 10;          // a "mines-live" line every 10 laid
        inline constexpr float kMineArmScale = 2.5f;                // the 0.88 yd mine at x2.5 (VR "x2-3")

        // A blast within 5 yd of him: 1% of his maximum health (spec: 2% approved, halved).
        inline constexpr float kNearHimYd = 5.f;
        inline constexpr float kNearHimPct = 1.f;

        // Flash Bomb: a 1.5 s bar, then 8% (heroic 15%) Fire to every fight player; the mines glow 6 s.
        inline constexpr std::uint32_t kFlashFirstMs = 10000;
        inline constexpr std::uint32_t kFlashEveryMs = 20000;
        inline constexpr std::uint32_t kFlashCastMs = 1500;
        inline constexpr NH<float> kFlashPct{ 8.f, 15.f };
        inline constexpr std::uint32_t kFlashGlowMs = 6000;
        inline constexpr std::uint8_t kSightType = 11;              // InvisibilityType of the mines' markers (ZF F11)
        inline constexpr std::int32_t kSightDetect = 10;            // the flash's detection (the markers carry 1)

        // Goblin Dragon Gun: an emote and a 2 s wind-up at his target, then an 8 s channel.
        inline constexpr std::uint32_t kGunFirstMs = 18000;
        inline constexpr std::uint32_t kGunEveryMs = 25000;
        inline constexpr std::uint32_t kGunWindupMs = 2000;
        inline constexpr std::uint32_t kGunChannelMs = 8000;
        inline constexpr float kGunAngleDeg = 30.f;
        inline constexpr float kGunLengthYd = 20.f;
        inline constexpr float kGunTurnDegPerSec = 30.f;
        inline constexpr std::uint32_t kGunTickMs = 1000;
        inline constexpr NH<float> kGunPct{ 8.f, 15.f };            // a second; no Weakened (lingering)

        // Mine, Not Yours (heroic): 8 s before each wind-up; armed mines within 20 yd dig at 3.5 yd/s for 8 s.
        inline constexpr std::uint32_t kBeaconLeadMs = 8000;
        inline constexpr std::uint32_t kBeaconMs = 8000;
        inline constexpr float kDigWithinYd = 20.f;
        inline constexpr float kDigSpeed = 3.5f;                    // yd/s, half a player's run
        inline constexpr std::uint32_t kDigStepMs = 500;

        // "Hey! That one was MINE!" at most this often.
        inline constexpr std::uint32_t kYellGapMs = 10000;

        // Rule 108's switch: the mines' markers drawn (seen under a flash) or telegraph-only (section 7 #32 A, the GM
        // water check passed on the other water spots; his point is a 0.83 yd wade).
        inline constexpr bool kDrawFloorMarkers = true;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rules
    // ----------------------------------------------------------------------------------------------------------------

    inline constexpr std::uint64_t kNever = std::numeric_limits<std::uint64_t>::max();

    // The next time a beat is due after `due` fired at `now`: on its grid, but never sooner than half a period after
    // it fired (a Bomb the gun held back must not land 2 s before the next one; RFD and Gnomeregan's argument order).
    constexpr std::uint64_t NextDue(std::uint64_t due, std::uint32_t period, std::uint64_t now)
    {
        return std::max<std::uint64_t>(due + period, now + period / 2);
    }

    enum class Beat : std::uint8_t
    {
        None,
        Beacon,
        Gun,
        Bomb,
        Flash,
    };

    enum class GunPhase : std::uint8_t
    {
        Idle,
        Windup,
        Channel,
    };

    // The fight's beats on the AI's clock. The beacon (heroic) is a mark with no bar: it never waits. The gun goes
    // before Bomb and Flash Bomb; they wait for a running bar and for the whole gun (spec "Bomb and Flash Bomb wait
    // while he channels the Dragon Gun"). A beat that fired late keeps its grid, never closer than half a period to
    // the one before (NextDue).
    class Beats
    {
    public:
        void Start(bool heroic)
        {
            _heroic = heroic;
            _bombAt = Tune::kBombFirstMs;
            _flashAt = Tune::kFlashFirstMs;
            _gunAt = Tune::kGunFirstMs;
            _beaconAt = heroic ? _gunAt - Tune::kBeaconLeadMs : kNever;
        }

        Beat Due(std::uint64_t now, bool barBusy, bool gunBusy) const
        {
            if (now >= _beaconAt)
                return Beat::Beacon;
            if (barBusy || gunBusy)
                return Beat::None;
            if (now >= _gunAt)
                return Beat::Gun;
            if (now >= _bombAt)
                return Beat::Bomb;
            if (now >= _flashAt)
                return Beat::Flash;
            return Beat::None;
        }

        void Fired(Beat beat, std::uint64_t now)
        {
            switch (beat)
            {
                case Beat::Beacon:
                    _beaconAt = kNever;         // the next one is set when this gun fires
                    break;
                case Beat::Gun:
                    _gunAt = NextDue(_gunAt, Tune::kGunEveryMs, now);
                    _beaconAt = _heroic ? _gunAt - Tune::kBeaconLeadMs : kNever;
                    break;
                case Beat::Bomb:
                    _bombAt = NextDue(_bombAt, Tune::kBombEveryMs, now);
                    break;
                case Beat::Flash:
                    _flashAt = NextDue(_flashAt, Tune::kFlashEveryMs, now);
                    break;
                default:
                    break;
            }
        }

        // A beat that could not start (the bar refused it): again at `at`, the grid unchanged.
        void Retry(Beat beat, std::uint64_t at)
        {
            switch (beat)
            {
                case Beat::Gun:
                    _gunAt = at;
                    break;
                case Beat::Bomb:
                    _bombAt = at;
                    break;
                case Beat::Flash:
                    _flashAt = at;
                    break;
                default:
                    break;
            }
        }

        std::uint64_t BombAt() const { return _bombAt; }
        std::uint64_t FlashAt() const { return _flashAt; }
        std::uint64_t GunAt() const { return _gunAt; }
        std::uint64_t BeaconAt() const { return _beaconAt; }

    private:
        bool _heroic = false;
        std::uint64_t _bombAt = kNever;
        std::uint64_t _flashAt = kNever;
        std::uint64_t _gunAt = kNever;
        std::uint64_t _beaconAt = kNever;
    };

    // How many mines a Bomb scatters: normal 2 up to the cap of 16 (at the cap none), heroic 3 with no cap.
    constexpr std::uint32_t MinesToLay(bool heroic, std::uint32_t live)
    {
        if (heroic)
            return Tune::kMinesPerBomb.heroic;
        if (live >= Tune::kMineCapNormal)
            return 0;
        return std::min(Tune::kMinesPerBomb.normal, Tune::kMineCapNormal - live);
    }

    // Past the server's ceiling (heroic) the oldest mine fizzles.
    constexpr bool OverCeiling(std::uint32_t live)
    {
        return live > Tune::kMineCeiling;
    }

    // A scatter spot: within 8 yd of the landing and never within 4 yd of a player.
    inline bool ScatterOk(DungeonKit::Vec2 spot, DungeonKit::Vec2 landing, std::vector<DungeonKit::Vec2> const& players)
    {
        if (DungeonKit::Distance(spot, landing) > Tune::kScatterYd + 1e-3f)
            return false;
        for (DungeonKit::Vec2 const& p : players)
            if (DungeonKit::Distance(spot, p) < Tune::kScatterClearYd)
                return false;
        return true;
    }

    // A random point of the scatter disc from two rolls in [0, 1) (uniform over the area).
    inline DungeonKit::Vec2 ScatterPoint(DungeonKit::Vec2 landing, float rollBearing, float rollRadius)
    {
        float const bearing = std::clamp(rollBearing, 0.f, 1.f) * DungeonKit::kTwoPi;
        float const radius = Tune::kScatterYd * std::sqrt(std::clamp(rollRadius, 0.f, 1.f));
        return DungeonKit::Advance(landing, bearing, radius);
    }

    // The flame: a point inside the 20 yd, 30 degree cone on his facing (2D; the mine's height band is the caller's).
    inline bool InFlame(DungeonKit::Vec2 origin, float facing, DungeonKit::Vec2 p)
    {
        return DungeonKit::InFrontalCone(origin, facing, p, Tune::kGunAngleDeg, Tune::kGunLengthYd);
    }

    // The angle in (-pi, pi] from `from` to `to`.
    inline float AngleDelta(float from, float to)
    {
        float d = std::fmod(to - from, DungeonKit::kTwoPi);
        if (d > DungeonKit::kPi)
            d -= DungeonKit::kTwoPi;
        else if (d <= -DungeonKit::kPi)
            d += DungeonKit::kTwoPi;
        return d;
    }

    // His facing after `diffMs` of turning after his target: at most kGunTurnDegPerSec, the short way, in [0, 2 pi).
    inline float TurnToward(float facing, float desired, std::uint32_t diffMs)
    {
        float const maxStep = Tune::kGunTurnDegPerSec * DungeonKit::kPi / 180.f * float(diffMs) / 1000.f;
        float const d = AngleDelta(facing, desired);
        float out = facing + std::clamp(d, -maxStep, maxStep);
        out = std::fmod(out, DungeonKit::kTwoPi);
        if (out < 0.f)
            out += DungeonKit::kTwoPi;
        return out;
    }

    // A blast within 5 yd of him (2D).
    inline bool NearHim(DungeonKit::Vec2 blast, DungeonKit::Vec2 boss)
    {
        return DungeonKit::Distance(blast, boss) <= Tune::kNearHimYd + 1e-3f;
    }

    // The 1% a blast near him takes, and whether it may land (never the killing blow: the kill stays the group's).
    constexpr std::uint32_t NearHimAmount(std::uint32_t maxHealth)
    {
        return std::max<std::uint32_t>(1, static_cast<std::uint32_t>(double(maxHealth) * Tune::kNearHimPct / 100.0));
    }

    constexpr bool NearHimAllowed(std::uint32_t health, std::uint32_t amount)
    {
        return health > amount;
    }

    // "Hey! That one was MINE!" at most every kYellGapMs.
    constexpr bool YellDue(std::uint64_t now, std::uint64_t lastYell, bool yelled)
    {
        return !yelled || now >= lastYell + Tune::kYellGapMs;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The rule 20 row (section 3.6: the pinned heroic basis 3,930 effective; the spec's 15% for movement)
    // ----------------------------------------------------------------------------------------------------------------

    inline constexpr float kHeroicBasisDps = 3930.f;
    inline constexpr float kMovementShare = 0.15f;             // the spec: "less about 15% for movement"

    // Seconds to kill him at `groupDps`, the mines near him taking `nearHimBlasts` percents of his health.
    constexpr float KillSec(bool heroic, float groupDps, std::uint32_t nearHimBlasts = 0)
    {
        float const health = float(Tune::kHealth(heroic)) * (1.f - Tune::kNearHimPct * float(nearHimBlasts) / 100.f);
        return health / groupDps;
    }
}

#endif
