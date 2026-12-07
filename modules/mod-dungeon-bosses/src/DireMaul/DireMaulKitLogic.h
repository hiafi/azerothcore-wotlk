/*
 * mod-dungeon-bosses, Dire Maul: the KT-DM kit's pure half (handoff section 3.11; F4, F36, F52, F62). No engine
 * headers; host-tested by tests/dire_maul_kit_test.cpp. The engine half is DireMaulKit.h (Yield, TurnedTemplate,
 * ShrugItOff, ForgeJob, go_dm_dwell_object) over the shared kit's DungeonKitTurned.h, DungeonKitControlCount.h and
 * DungeonKitObjectJobs.h. Owned by WP-KT-DM until it reports, then by the orchestrator.
 *
 * Ids: the kit slice (DireMaulRework.h kSpellsKit 217220-217249) and the creature 301621 of the range S0 and KT-DM
 * share (301620-301629; S0 took 301620). DT: apps/dbc-tools/source/npcs/dire_maul/kit.py.
 */

#ifndef MOD_DUNGEON_BOSSES_DIRE_MAUL_KIT_LOGIC_H
#define MOD_DUNGEON_BOSSES_DIRE_MAUL_KIT_LOGIC_H

#include "DungeonKitControlCountLogic.h"
#include <array>
#include <cstdint>

namespace DireMaulRework
{
    // ---- Ids (kit slice 217220-217249; 217221-217224 and 217227-217249 spare) ---------------------------------------
    // Turned (F36, rule 59, AZ14): MOD_CHARM (up to level 100), MOD_DAMAGE_PERCENT_TAKEN -90 (all schools) and the
    // Wildspawn Satyr's look (TRANSFORM to creature 11451, display 11345; hub gap 12, F37). The boss casts it.
    std::uint32_t constexpr SPELL_KIT_TURNED = 217220;
    // Forge the Chain (F52, IM9): the human's 5 s use of a dark pylon (a cast on themselves, not triggered: moving or
    // an interrupt breaks it); its completion triggers the marker below on them.
    std::uint32_t constexpr SPELL_KIT_FORGE = 217225;
    // The hidden 2 s marker the completed Forge leaves on the player (the job's poll reads it).
    std::uint32_t constexpr SPELL_KIT_FORGED = 217226;
    // The invisible anchor of the bots' held Soak on a named object (a kit helper: not selectable, not attackable).
    std::uint32_t constexpr NPC_KIT_DWELL_POINT = 301621;
    // The ScriptName a job object's gameobject_template carries (D9's dark pylons).
    inline constexpr char kDwellObjectScript[] = "go_dm_dwell_object";

    // ---- Turned (F36; rule 59, s7 #29 A) ----------------------------------------------------------------------------
    std::uint8_t constexpr kTurnedReleasePct = 50;      // "until the group beats them down to half health"
    std::uint8_t constexpr kTurnedFillPct = 100;        // topped up at the turn (designer question 2; 0: as is)

    // ---- Forge the Chain (F52; IM9) ---------------------------------------------------------------------------------
    std::uint32_t constexpr kForgeDwellMs = 5000;       // the bots' hold (the human's cast is the spell's own 5 s)
    float constexpr kForgeRadiusYd = 3.f;               // the bots' Soak round the pylon
    float constexpr kForgeUseRangeYd = 8.f;             // a human's completion counts within this of the pylon
    std::uint32_t constexpr kForgeYieldBackMs = 1000;   // the bots' Soak back this long after a human's cast stopped

    // ---- Shrug It Off (F62; N GF3, Fengus; Da Court's Fengus, HM6/HM7) ----------------------------------------------
    // Per chase: a slow, root, stun or knockback works in full (at most 4 s), the second of a kind for half as long,
    // a third not at all; a taunt turns him on the taunter for 3 s, then 1.5 s, then not at all.
    inline DungeonKit::ControlCountRule ShrugItOffRule()
    {
        DungeonKit::ControlCountRule rule;
        for (auto& kind : rule.pct)
            kind = { { 100, 50, 0, 0 } };
        rule.steps = 3;
        rule.capMs = { { 4000, 4000, 4000, 0, 0 } };
        rule.tauntMs = { { 3000, 1500, 0, 0 } };
        return rule;
    }

    // ---- Yield (F4; section 3.2 item 7, rule 58) --------------------------------------------------------------------
    enum class YieldResult : std::uint8_t
    {
        Yielded,        // the instance committed it: favor, slot DONE, credit, buffs, chest; he stands down and walks
        Refused,        // the instance refused (already DONE, his body dead, a GM's earlier yield): nothing changed
        NotHenchman,    // not one of the five henchmen, or the slot is not his: nothing asked
        NotDireMaul     // not in Dire Maul's rework instance: nothing asked
    };
    inline std::array<char const*, 4> constexpr kYieldResultNames{ { "yielded", "refused", "not-a-henchman",
        "not-dire-maul" } };

    inline char const* YieldResultName(YieldResult r)
    {
        return kYieldResultNames[static_cast<std::uint8_t>(r)];
    }

    // The commit's outcome from what the helper saw: the instance found, the slot his (a henchman slot whose favor
    // matches his entry), and his yielded state before and after the commit (yielded before: a GM's or an earlier
    // yield, so this one is refused and the unit part is not run again).
    constexpr YieldResult YieldOutcome(bool instanceFound, bool slotIsHis, bool yieldedBefore, bool yieldedAfter)
    {
        if (!instanceFound)
            return YieldResult::NotDireMaul;
        if (!slotIsHis)
            return YieldResult::NotHenchman;
        return !yieldedBefore && yieldedAfter ? YieldResult::Yielded : YieldResult::Refused;
    }

    // The walk to the throne spot (MovementInform id; a henchman AI that keeps MovementInform ignores it).
    std::uint32_t constexpr kYieldWalkPoint = 0x444D5931;   // "DMY1"
}

#endif
