/*
 * mod-dungeon-bosses, T1 world bosses (Azuregos on map 1, Lord Kazzak on map 0): the pure contract of the open-world
 * framework (.agents/plans/world-bosses-t1-build/world-bosses-t1-build.HANDOFF.md sections 3.1 to 3.3, 3.6, 7 and the
 * user's rulings in section 10; build spec docs/dungeons/world-bosses-t1-rework.md, "SPEC", whose later rulings win):
 * entries, maps, script names, the stock spawn rows and patrol paths, the test spots, health per player, respawn,
 * leash and lockout constants, the id slices and the text group starts.
 *
 * Pure: no engine headers, so every <Boss>Logic.h and its host test can include it. The framework's pure rules (the
 * lockout book, the live-fight table, the ground rule, the test knobs) are WorldBossKitLogic.h; the engine glue is
 * WorldBossKit.h; the `.wbtest` command is WorldBossesTestCommand.h.
 *
 * Ownership: this file belongs to WP-WS0 until it reports, then to the orchestrator. A boss WP keeps its spell ids
 * (inside its slice below), its script-local enums and its tuning in its own <Boss>Logic.h, and asks for a change here
 * in its report ("Shared-file request").
 *
 * Frame: +x is north, +y is west (WoW's own); bearing 0 is +x, 90 is +y. DB positions are exact ([DB]); the test
 * spots are [navmesh estimate] (NAVMESH-REPORT section 4).
 */

#ifndef MOD_DUNGEON_BOSSES_WORLD_BOSSES_REWORK_H
#define MOD_DUNGEON_BOSSES_WORLD_BOSSES_REWORK_H

#include <array>
#include <cstdint>
#include <string_view>

namespace WorldBossesRework
{
    // DungeonKit::LogMechanic(kLogDungeon, "<boss key>", "<mechanic>", ...) = "world-bosses <boss> <mechanic> ..."
    // (section 3.2 item 14; SIM-K parses these lines).
    char constexpr kLogDungeon[] = "world-bosses";
    // `.wbtest` (section 3.2 item 12): its own root command, not a `.dbtest` shell (one shell holds one map).
    char constexpr kTestCommand[] = "wbtest";

    std::uint32_t constexpr kMapEasternKingdoms = 0;
    std::uint32_t constexpr kMapKalimdor = 1;

    std::uint32_t constexpr NPC_AZUREGOS = 6109;
    std::uint32_t constexpr NPC_LORD_KAZZAK = 12397;

    // The rework's ScriptNames (section 7 #1 A): bound by the WS0 rev (and by the boss WPs' dbc-tools boss_columns,
    // the same value). The stock boss_azuregos and its two spell scripts stay registered and unused.
    char constexpr kScriptAzuregos[] = "boss_azuregos_rework";
    char constexpr kScriptKazzak[] = "boss_lord_kazzak_rework";

    // ----------------------------------------------------------------------------------------------------------------
    // Shared constants (section 3.2)
    // ----------------------------------------------------------------------------------------------------------------

    // Ruling 51, section 7 #28 A: both bosses respawn exactly 3 days after a kill (the spawn rows by the WS0 rev, the
    // rework's JustDied by WorldBossKit::SaveRespawn). A summon saves nothing.
    std::uint32_t constexpr kRespawnSeconds = 3 * 24 * 60 * 60;
    static_assert(kRespawnSeconds == 259200, "section 3.2 item 8: spawntimesecs 259,200");
    // `.wbtest spawn` and SIM-K summons: TEMPSUMMON_CORPSE_TIMED_DESPAWN, the corpse lootable for 600 s (section 7
    // #13 A; the open-world rank 3 corpse delay is 600 s too).
    std::uint32_t constexpr kTestCorpseMs = 600000;
    // A `.wbtest spawn` summon despawns after 15 min alive and idle (out of combat, not evading), so a forgotten one is
    // never a second lootable boss for long (review R-1 m3). SIM-K's summons never expire this way.
    std::uint32_t constexpr kTestIdleDespawnMs = 15 * 60 * 1000;
    // `.wbtest force`: the window in which pull, count, health, clock and mech may act on a real spawn row (review R-1
    // M1); knobs armed on an idle spawn row lapse when it ends.
    std::uint32_t constexpr kTestForceMs = 10 * 60 * 1000;
    // Ruling 4, user rulings 2026-12-02 (section 10) and 2026-12-03 (150 yd): the leash is 150 yd from the pull point
    // (LeashMechanics, CORE-L).
    float constexpr kLeashRadius = 150.f;
    // The evade's wipe test: a seen player still counts as at the fight when alive within this of the pull point (or
    // on the threat list); the leash plus a ranged player's reach behind the boss (review R-1 m5).
    float constexpr kWipePresenceYd = kLeashRadius + 50.f;
    // Rulings 21 and 28: a marked player who comes within 50 yd of the boss while he fights gets the lockout effect.
    float constexpr kLockoutRadius = 50.f;
    // The lockout mark's duration (data: dbc-tools `lockout_mark`, 15 min, death persistent).
    std::uint32_t constexpr kLockoutMarkMs = 15 * 60 * 1000;
    // The framework's 1 s beat in combat: the raid count's poll, the scope feed, the seen set and the lockout scan.
    std::uint32_t constexpr kPollMs = 1000;
    // ACTION_PULL with no target: the nearest living, attackable, non-GM player within this range.
    float constexpr kPullSearchYd = 100.f;
    // `.wbtest` finds the boss it acts on within this range of the GM (or the selected creature).
    float constexpr kTestFindYd = 200.f;

    // CreatureAI::DoAction ids every world boss answers (WorldBossKit::OpenWorldBossAI). Far above a boss file's own
    // action ids so they never collide.
    enum WorldBossActions : std::int32_t
    {
        // The pull without a gossip (Azuregos's gossip path, a plain attack for Kazzak): `.wbtest pull`, SIM-K.
        ACTION_PULL = 900001,
    };

    // ----------------------------------------------------------------------------------------------------------------
    // The two bosses
    // ----------------------------------------------------------------------------------------------------------------

    struct Point3
    {
        float x = 0.f;
        float y = 0.f;
        float z = 0.f;
        float o = 0.f;
    };

    struct WorldBossInfo
    {
        char const* key;                    // "azuregos" / "kazzak": the log name and the `.wbtest` argument
        char const* name;
        std::uint32_t entry;
        std::uint32_t map;
        char const* scriptName;
        std::uint32_t spawnGuid;            // the stock spawn row (game event 202, bundle zul_gurub: closed)
        Point3 spawn;                       // [DB] creature row
        std::uint32_t pathId;               // [DB] creature_addon.path_id (waypoint_data, MovementType 2)
        Point3 pathStart;                   // [DB] waypoint_data point 1 (a summon's patrol starts there)
        char const* testSpotName;           // NAVMESH section 4: the best open test spot (SIM-K's anchor)
        Point3 testSpot;                    // [navmesh estimate]
        std::uint32_t healthPerPlayer;      // section 3.6, ruling 44: max health = this x the clamped held count
        std::uint32_t firstNewTextGroup;    // stock groups stay untouched; new lines start here (section 3.3)
    };

    // Values read 2026-12-02 (SELECT creature, creature_addon, waypoint_data; HANDOFF section 3.8).
    inline constexpr std::array<WorldBossInfo, 2> kBosses{ {
        { "azuregos", "Azuregos", NPC_AZUREGOS, kMapKalimdor, kScriptAzuregos, 52349,
            { 2622.22f, -5977.93f, 100.76f, 4.21209f }, 523490, { 2623.38f, -5977.86f, 100.642f, 3.86238f },
            "A2", { 2472.f, -6108.f, 102.f, 0.f }, 335000, 3 },
        { "kazzak", "Lord Kazzak", NPC_LORD_KAZZAK, kMapEasternKingdoms, kScriptKazzak, 5300002,
            { -12275.6f, -2524.26f, 3.79202f, 1.69492f }, 53000020, { -12241.3f, -2432.1f, 2.93936f, 0.f },
            "K2", { -12246.f, -2522.f, 2.f, 0.f }, 198000, 8 },
    } };

    inline constexpr WorldBossInfo const& kAzuregos = kBosses[0];
    inline constexpr WorldBossInfo const& kKazzak = kBosses[1];

    constexpr WorldBossInfo const* BossByEntry(std::uint32_t entry)
    {
        for (WorldBossInfo const& boss : kBosses)
            if (boss.entry == entry)
                return &boss;
        return nullptr;
    }

    // By key ("azuregos", "kazzak") or test spot name ("A2", "K2"), ASCII case-insensitive.
    constexpr WorldBossInfo const* BossByKey(std::string_view key)
    {
        auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c; };
        auto same = [&lower](std::string_view a, std::string_view b)
        {
            if (a.size() != b.size())
                return false;
            for (std::size_t i = 0; i < a.size(); ++i)
                if (lower(a[i]) != lower(b[i]))
                    return false;
            return true;
        };
        for (WorldBossInfo const& boss : kBosses)
            if (same(key, boss.key) || same(key, boss.testSpotName))
                return &boss;
        return nullptr;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Id slices (section 3.3; ids.yaml reservation `world_bosses_t1`). Each WP declares its ids inside its own slice.
    // ----------------------------------------------------------------------------------------------------------------
    struct IdSlice
    {
        std::uint32_t first;
        std::uint32_t last;

        constexpr bool Contains(std::uint32_t id) const { return id >= first && id <= last; }
        constexpr std::uint32_t Size() const { return last - first + 1; }
    };

    IdSlice constexpr kSpellsReservation{ 215200, 215399 };
    IdSlice constexpr kSpellsShared{ 215200, 215219 };          // WS0 / KT-W: none used (spare; ask the orchestrator)
    IdSlice constexpr kSpellsAzuregos{ 215220, 215289 };        // W1
    IdSlice constexpr kSpellsKazzak{ 215290, 215369 };          // W2
    IdSlice constexpr kSpellsFixParts{ 215370, 215399 };        // F-n parts

    inline constexpr std::array<IdSlice, 4> kSpellSlices{ {
        kSpellsShared, kSpellsAzuregos, kSpellsKazzak, kSpellsFixParts,
    } };

    IdSlice constexpr kCreaturesReservation{ 301300, 301339 };
    IdSlice constexpr kCreaturesShared{ 301300, 301304 };       // a passive zone-owner stalker if a WP needs one
    IdSlice constexpr kCreaturesAzuregos{ 301305, 301314 };     // W1
    IdSlice constexpr kCreaturesKazzak{ 301315, 301334 };       // W2 (301315-301318 suggested by section 3.3)
    IdSlice constexpr kCreaturesSpare{ 301335, 301339 };

    inline constexpr std::array<IdSlice, 4> kCreatureSlices{ {
        kCreaturesShared, kCreaturesAzuregos, kCreaturesKazzak, kCreaturesSpare,
    } };

    IdSlice constexpr kSpellVisuals{ 90850, 90899 };            // V (SpellVisual, Kit and EffectName numbers)
    IdSlice constexpr kDisplays{ 90900, 90919 };                // creaturedisplayinfo / creaturemodeldata (none used)

    // The handoff's suggested lockout pairs (section 3.3): the boss WP owns them and passes its final ids in its
    // WorldBossKit::BossSpec (OpenWorldBossAI). Mark: dbc-tools `lockout_mark` (15 min, death persistent, can land on a
    // ghost, NO_IMMUNITIES, not dispellable). Effect: the boss's own design (a 30 s freeze; -50% damage done 30 s).
    std::uint32_t constexpr kSuggestedMarkOfFrost = 215244;
    std::uint32_t constexpr kSuggestedAuraOfFrost = 215245;
    std::uint32_t constexpr kSuggestedSiphonedSoulMark = 215313;
    std::uint32_t constexpr kSuggestedSiphonedSoul = 215314;
}

#endif
