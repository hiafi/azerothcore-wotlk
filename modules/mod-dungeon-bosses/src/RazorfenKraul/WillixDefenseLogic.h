/*
 * mod-dungeon-bosses, Razorfen Kraul Q: the dungeon quests' pure rules and numbers (Willix's defense, the quest
 * goblins' kit). Build spec docs/dungeons/razorfen-kraul-rework.md "Dungeon quests" (S:1324-1431, rulings 37 to 40,
 * gap 13); handoff section 4.Q and section 7 #37, #38 (A). Tested by tests/razorfen_kraul_willix_test.cpp; the DT
 * test (apps/dbc-tools lib/test_razorfen_kraul_dungeon_quests.py) pins the ids, the texts and the numbers the data
 * repeats.
 * No engine headers.
 *
 *   Willix's defense (quest 1144 Willix the Importer, rebuilt from the stock escort): accepting the quest (or the start
 *   option of his gossip, for a holder of the quest whose earlier defense was cut short) starts it. Willix turns
 *   friendly to players and hostile to monsters (faction 113, the stock escort's) and stands his ground; three waves of
 *   Raging Agam'ar (4514), 3, 4 and 5 strong, 20 s apart, come in through the cave's one mouth ((2178, 1826) to (2190,
 *   1800)) and attack him. When every wave is spawned and dead, every player within 40 yd holding the quest gets the
 *   credit and hands in to Willix on the spot. If Willix dies, the quest fails for every holder in the instance, the
 *   waves despawn and he respawns in 30 s. Bots never start it (rule 34; handoff section 3.12).
 *
 *   The quest goblins (301875 at the entrance, 301876 at the end): the entrance goblin hands out the Blueleaf Tubers
 *   kit (Crate with Holes 5880, Snufflenose Owner's Manual 5897, Snufflenose Command Stick 6684) to a holder of quest
 *   1221 who lacks a piece of it (walkthrough check 3: the kit is in Ratchet, outside the portal).
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_WILLIX_DEFENSE_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_WILLIX_DEFENSE_LOGIC_H

#include "RazorfenKraulRework.h"
#include <array>
#include <cmath>
#include <cstdint>

namespace RazorfenKraulWillix
{
    using DungeonKit::Vec2;
    using RazorfenKraulRework::Point3;

    // ----------------------------------------------------------------------------------------------------------------
    // Ids (the hand SQL rev rev_dungeon_quests_razorfen_kraul.sql and apps/dbc-tools source/npcs/razorfen_kraul/
    // dungeon_quests.py use the same; the DT test diffs them)
    // ----------------------------------------------------------------------------------------------------------------
    inline constexpr std::uint32_t kQuestWillix = 1144;         // Willix the Importer
    inline constexpr std::uint32_t kQuestTubers = 1221;         // Blueleaf Tubers
    inline constexpr std::uint32_t kNpcAgamar = 4514;           // Raging Agam'ar, the stock ambush creature (level 25)

    // Willix's factions: his template's (Ratchet, neutral to everyone) and the stock escort's (friendly to players,
    // hostile to monsters) while the defense runs.
    inline constexpr std::uint32_t kFactionStock = 69;
    inline constexpr std::uint32_t kFactionDefense = 113;

    // Gossip: the entrance goblin's template menu and greeting, Willix's start menu and its text (the option texts are
    // below).
    inline constexpr std::uint32_t kGossipMenuGoblin = 5300064;
    inline constexpr std::uint32_t kGossipMenuWillix = 5300065;
    inline constexpr std::uint32_t kNpcTextGoblin = 900123;
    inline constexpr std::uint32_t kNpcTextWillixReady = 900124;
    inline constexpr std::uint32_t kGossipActionStart = 1;
    inline constexpr std::uint32_t kGossipActionKit = 2;

    // Willix's stock creature_text groups the defense reuses (BroadcastTextId 1482, 1547, 1493; the escort's other
    // lines stay unused).
    enum WillixTexts : std::uint8_t
    {
        SAY_START   = 0,    // "Woo hoo! Finally getting out of here. It's going to be rough though. Keep your eyes ..."
        SAY_AGGRO   = 2,    // "Help! Get this $n off of me!" (a Raging Agam'ar engages him)
        SAY_WIN     = 9,    // "I think I'll rest a moment and catch my breath before heading back to Ratchet. ..."
    };

    // The Blueleaf Tubers kit, one of each (quest 1221's required items 2 to 4).
    inline constexpr std::array<std::uint32_t, 3> kTuberKit{ { 5880, 5897, 6684 } };

    // Gossip texts (copied old and new into the Q report for the designer's approval).
    inline constexpr char kStartOptionText[] = "I'm ready. Let them come.";
    inline constexpr char kStartBoxText[] =
        "Three waves of Raging Agam'ar will come through the cave mouth for Willix. Keep him alive until the last "
        "one falls.";
    inline constexpr char kKitOptionText[] = "I need a gopher kit for the Blueleaf Tubers.";

    // ----------------------------------------------------------------------------------------------------------------
    // Numbers (section 7 #37 A; gap 13)
    // ----------------------------------------------------------------------------------------------------------------
    inline constexpr std::uint32_t kWaveCount = 3;
    inline constexpr std::array<std::uint32_t, kWaveCount> kWaveSizes{ { 3, 4, 5 } };
    inline constexpr std::uint32_t kFirstWaveMs = 5000;         // a beat after his start line
    inline constexpr std::uint32_t kWaveIntervalMs = 20000;     // the spec's 20 s apart
    inline constexpr float kCreditRangeYd = 40.f;
    inline constexpr std::uint32_t kRespawnSec = 30;            // after a failed defense
    inline constexpr std::uint32_t kCorpseMs = 5000;            // his body stays this long before the 30 s respawn
    inline constexpr std::uint32_t kWaveCorpseMs = 30000;       // a wave unit's body (looted, then gone)
    inline constexpr std::uint32_t kNudgeMs = 2000;             // an idle wave unit is sent at Willix again
    inline constexpr std::uint32_t kStatePollMs = 1000;         // the instance state (a GM reset stops the run)
    inline constexpr std::uint32_t kAggroSayCooldownMs = 15000;

    // The cave's one mouth (NAVMESH section 9 item 9, handoff 3.8): the waves form at the outer point and come in
    // through the inner one.
    inline constexpr Point3 kMouthOuter{ 2178.f, 1826.f, 61.f, 0.f };
    inline constexpr Point3 kMouthInner{ 2190.f, 1800.f, 65.f, 0.f };
    inline constexpr float kWaveSpacingYd = 1.5f;               // across the mouth, rows of three
    inline constexpr float kWaveRowYd = 2.f;                    // each further row stands this far back
    inline constexpr std::uint32_t kWaveRowWidth = 3;

    constexpr std::uint32_t WaveSize(std::uint32_t wave) { return wave < kWaveCount ? kWaveSizes[wave] : 0; }

    constexpr std::uint32_t TotalWaveUnits()
    {
        std::uint32_t n = 0;
        for (std::uint32_t s : kWaveSizes)
            n += s;
        return n;
    }

    // When wave `wave` is due, counted from the start (0-based waves).
    constexpr std::uint32_t WaveDueMs(std::uint32_t wave) { return kFirstWaveMs + wave * kWaveIntervalMs; }

    // How many waves are due `elapsedMs` after the start.
    constexpr std::uint32_t WavesDue(std::uint32_t elapsedMs)
    {
        std::uint32_t n = 0;
        while (n < kWaveCount && elapsedMs >= WaveDueMs(n))
            ++n;
        return n;
    }

    // The way in: a unit vector from the outer mouth point toward the inner one, and its facing (radians).
    inline Vec2 InwardDir()
    {
        float const dx = kMouthInner.x - kMouthOuter.x;
        float const dy = kMouthInner.y - kMouthOuter.y;
        float const len = std::sqrt(dx * dx + dy * dy);
        return Vec2{ dx / len, dy / len };
    }

    inline float InwardFacing()
    {
        Vec2 const d = InwardDir();
        float o = std::atan2(d.y, d.x);
        return o < 0.f ? o + 2.f * 3.14159265f : o;
    }

    // Where member `index` of a wave forms (2D): rows of three across the mouth at the outer point, each further row
    // kWaveRowYd back (away from Willix). The script probes the floor for z.
    inline Vec2 WaveSlot(std::uint32_t index)
    {
        Vec2 const in = InwardDir();
        Vec2 const across{ -in.y, in.x };
        std::uint32_t const row = index / kWaveRowWidth;
        std::uint32_t const col = index % kWaveRowWidth;
        float const offset = (float(col) - float(kWaveRowWidth - 1) / 2.f) * kWaveSpacingYd;
        float const back = float(row) * kWaveRowYd;
        return Vec2{ kMouthOuter.x + across.x * offset - in.x * back, kMouthOuter.y + across.y * offset - in.y * back };
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rules
    // ----------------------------------------------------------------------------------------------------------------

    // A start is allowed from Idle or Failed (WillixDefenseAdvance's own rule; Done stays, a Running one is running).
    constexpr bool StartAllowed(std::uint32_t state)
    {
        return state == RazorfenKraulRework::WILLIX_IDLE || state == RazorfenKraulRework::WILLIX_FAILED;
    }

    // Accepting the quest starts the defense: never for a bot (rule 34), only when a start is allowed.
    constexpr bool AcceptStarts(std::uint32_t state, bool bot) { return !bot && StartAllowed(state); }

    // The start option of his gossip: a human holding the quest unfinished, while a start is allowed and he is alive
    // and out of combat (a holder whose earlier defense was cut by a GM reset or a reload; a failed defense fails the
    // quest, which is abandoned and taken again, and that accept starts it).
    constexpr bool StartOffered(std::uint32_t state, bool holdsQuestUnfinished, bool willixAlive, bool willixInCombat,
        bool bot)
    {
        return !bot && holdsQuestUnfinished && willixAlive && !willixInCombat && StartAllowed(state);
    }

    // Won: every wave is out and none of them is alive.
    constexpr bool DefenseWon(std::uint32_t wavesSpawned, std::uint32_t aliveWaveUnits)
    {
        return wavesSpawned >= kWaveCount && aliveWaveUnits == 0;
    }

    // The state a won defense saves: Done when someone took the credit, else Idle (nobody in range held the quest:
    // the defense can be run again in this lockout).
    constexpr std::uint32_t StateAfterWin(std::uint32_t credited)
    {
        return credited > 0 ? RazorfenKraulRework::WILLIX_DONE : RazorfenKraulRework::WILLIX_IDLE;
    }

    // A fresh Willix (spawn, respawn, reload) finds a Running or Failed state from a run nobody tracks now: it goes
    // back to Idle (Done stays).
    constexpr bool ResetStateOnCreate(std::uint32_t state)
    {
        return state == RazorfenKraulRework::WILLIX_RUNNING || state == RazorfenKraulRework::WILLIX_FAILED;
    }

    // The entrance goblin's kit option: a human holding quest 1221 unfinished who lacks a piece of the kit.
    constexpr bool KitOffered(bool holdsTubersUnfinished, bool missingAnyKitItem, bool bot)
    {
        return !bot && holdsTubersUnfinished && missingAnyKitItem;
    }
}

#endif
