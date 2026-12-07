/*
 * mod-dungeon-bosses, Stormwind Stockade: the item effects of the Stockade gear stage (the five list effects and the
 * three Bazil Thredd hard mode items). The ids mirror apps/dbc-tools/source/items/stormwind_stockade_effects.py,
 * stormwind_stockade_hard_mode_effects.py and source/npcs/stormwind_stockade/hard_mode_items.py (the
 * `stormwind_stockade_items` reservation: spells 216500-216539, creatures 301350-301354). The engine glue is
 * stockade_items.cpp. The dungeon build adds its own files to this folder later: every name here carries the item
 * (REPRIEVE, THANDOL, SMOKE_BOMB, PRISON_SHANK, LANTERN, WHISTLE, BLADE), never a boss mechanic's name, and the
 * namespace is StockadeItems.
 *
 * Pure: no engine headers (the generated ItemSpellCopies.h is pure too), so the host test
 * (tests/stockade_items_test.cpp) includes it.
 *
 * Every number a tooltip shows lives in the spell data, not here: chances, internal cooldowns, durations, radii,
 * potencies, ratings, the heal threshold, the guard count and the guards' health percent. Only the guards' pick, hold
 * and blow cadence, the Lantern's Night Blind gate, the one-fuse and one-mark rules, the heal threshold test and the
 * area filters are script rules.
 */

#ifndef MOD_DUNGEON_BOSSES_STOCKADE_ITEMS_LOGIC_H
#define MOD_DUNGEON_BOSSES_STOCKADE_ITEMS_LOGIC_H

#include "ItemSpellCopies.h"
#include <cstddef>
#include <cstdint>
#include <vector>

namespace StockadeItems
{
    struct IdSlice
    {
        std::uint32_t first;
        std::uint32_t last;

        constexpr bool Contains(std::uint32_t id) const { return id >= first && id <= last; }
    };

    // ids.yaml reservation `stormwind_stockade_items` (the Stockade gear stage); the copies of the scaled effects mint
    // from the `item_spell_copy` block, never from here. The build's `stormwind_stockade` reservation starts at 216540.
    IdSlice constexpr kSpellsStockadeItems{ 216500, 216539 };
    IdSlice constexpr kSpellsListEffects{ 216500, 216519 };
    IdSlice constexpr kSpellsHardModeEffects{ 216520, 216539 };
    IdSlice constexpr kSpellsListDeclared{ 216500, 216509 };
    IdSlice constexpr kSpellsHardModeDeclared{ 216520, 216529 };
    IdSlice constexpr kCreaturesStockadeItems{ 301350, 301354 };

    enum StockadeItemSpells : std::uint32_t
    {
        // List effects (stormwind_stockade_effects.py; every one scaled per tier)
        SPELL_REPRIEVE_TOKEN            = 216500,   // Token of the Reprieve, Equip: the heal proc aura
                                                    // (spell_stockade_item_token_of_the_reprieve)
        SPELL_REPRIEVE                  = 216501,   // Reprieve, the Crit rating buff
        SPELL_MORBENTS_DRAUGHT          = 216502,   // Morbent's Last Draught, Use: Intellect (pure data)
        SPELL_THANDOL_CHARGE            = 216503,   // Thandol Span Charge, Equip: the proc aura
                                                    // (spell_stockade_item_thandol_span_charge)
        SPELL_THANDOL_FUSE              = 216504,   // the fuse debuff (spell_stockade_item_thandol_fuse)
        SPELL_THANDOL_BLAST             = 216505,   // the blast (spell_stockade_item_thandol_blast)
        SPELL_SMOKE_BOMB                = 216506,   // Thredd's Last Smoke Bomb, Use (spell_stockade_item_smoke_bomb)
        SPELL_SMOKE_BOMB_ZONE           = 216507,   // the smoke (spell_stockade_item_smoke_bomb_zone)
        SPELL_PRISON_SHANK              = 216508,   // Prison Shank, Equip: PROC_TRIGGER_SPELL
                                                    // (spell_stockade_item_prison_shank)
        SPELL_PRISON_SHANK_BLEED        = 216509,   // the bleed (pure data)
        // 216510-216519 spare (list effects)

        // Hard mode effects (stormwind_stockade_hard_mode_effects.py)
        SPELL_LANTERN                   = 216520,   // Stockade Guard's Lantern, Use
                                                    // (spell_stockade_item_guards_lantern; one spell for every tier)
        SPELL_LANTERN_LIGHT             = 216521,   // the light (-10% damage taken)
        SPELL_LANTERN_NIGHT_BLIND       = 216522,   // the 3 min lockout (one spell for every tier)
        SPELL_LANTERN_LOOK              = 216523,   // the hanging lantern's look
        SPELL_WHISTLE                   = 216524,   // Riot Leader's Whistle, Use (scaled per tier;
                                                    // spell_stockade_item_riot_leaders_whistle)
        SPELL_WHISTLE_RIOT_TAUNT        = 216525,   // a guard's hold
        SPELL_BLADE                     = 216526,   // Blade Left in the Dark, Equip: the proc aura (scaled per tier;
                                                    // spell_stockade_item_blade_left_in_the_dark)
        SPELL_BLADE_MARK                = 216527,   // Left in the Dark (spell_stockade_item_left_in_the_dark)
        SPELL_BLADE_STRIKE              = 216528,   // Strike from the Shadows
        SPELL_WHISTLE_RIOT_STRIKE       = 216529,   // a guard's blow (G3 B; the wearer casts it, scaled per tier)
        // 216530-216539 spare
    };

    enum StockadeItemCreatures : std::uint32_t
    {
        NPC_WHISTLE_RIOT_GUARD          = 301350,   // Stockade Guard, the Whistle's guard
                                                    // (npc_stockade_item_riot_guard); 301351-301354 spare
    };

    // The declared spell `spellId` copies (itself when declared here), else 0. The copies come from the generated
    // table (lib/item_spell_copies.py).
    constexpr std::uint32_t BaseOf(std::uint32_t spellId)
    {
        if (kSpellsListDeclared.Contains(spellId) || kSpellsHardModeDeclared.Contains(spellId))
            return spellId;
        for (ItemSpellCopies::Copy const& copy : ItemSpellCopies::kCopies)
            if (copy.copy == spellId)
                return (kSpellsListDeclared.Contains(copy.base) || kSpellsHardModeDeclared.Contains(copy.base))
                    ? copy.base : 0;
        return 0;
    }

    // Every spell this stage declares, a base id or one of its tier copies (the Haunting Mark skip asks it).
    constexpr bool IsItemSpell(std::uint32_t spellId)
    {
        return BaseOf(spellId) != 0;
    }

    // `baseId` and every tier copy of it, as `visit(id)` (the "any tier" checks: one fuse, one mark per target).
    template <typename Visit>
    constexpr void ForEachTierOf(std::uint32_t baseId, Visit&& visit)
    {
        visit(baseId);
        for (ItemSpellCopies::Copy const& copy : ItemSpellCopies::kCopies)
            if (copy.base == baseId)
                visit(copy.copy);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // One roll per cast (Systems.md section 5, "A cast rolls once"; the Zul'Gurub items' CastStamp, copied). An area
    // spell reaches a proc check once per target it hits, all with the same Spell object; the object's address, id
    // and cast count group the hits, and `moment` (a delayed spell's launch moment, else the game time of the update
    // the spell hits in) pins the cast in time against address reuse. An event without a spell (an auto attack, a
    // periodic tick) has a null `spell`: every one is its own attempt. The scripts record the stamp in DoCheckProc,
    // before the engine's chance roll and the internal cooldown's start.
    struct CastStamp
    {
        void const* spell = nullptr;
        std::uint32_t spellId = 0;
        std::uint8_t castCount = 0;
        std::uint64_t moment = 0;
    };

    constexpr std::uint64_t CastMoment(std::uint64_t delayStart, std::uint64_t nowMs)
    {
        return delayStart != 0 ? delayStart : nowMs;
    }

    constexpr bool SameCast(CastStamp const& last, CastStamp const& now)
    {
        return now.spell != nullptr && last.spell == now.spell && last.spellId == now.spellId
            && last.castCount == now.castCount && last.moment == now.moment;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The enemy a payout lands on, or an area holds (the fuse, the blast, the smoke, the bleed, the mark, the guards'
    // hold): alive, attackable by the wearer, already in combat (a bonus never pulls) and not under a crowd control
    // that damage breaks (a payout that ticks or lands later never breaks a sheep or a Gouge).
    struct PayoutTarget
    {
        bool alive = false;
        bool attackable = false;
        bool inCombat = false;
        bool breakableCrowdControl = false;
    };

    constexpr bool PayoutReaches(PayoutTarget const& victim)
    {
        return victim.alive && victim.attackable && victim.inCombat && !victim.breakableCrowdControl;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Token of the Reprieve

    // The healed unit's health before the heal (now minus the health the heal restored) was below `thresholdPct` of
    // its maximum; a heal that restored nothing (a full overheal) never counts.
    constexpr bool WasBelowThreshold(std::uint32_t healthNow, std::uint32_t effectiveHeal, std::uint32_t maxHealth,
        std::int32_t thresholdPct)
    {
        if (effectiveHeal == 0 || maxHealth == 0 || thresholdPct <= 0)
            return false;
        std::uint64_t const before = healthNow > effectiveHeal ? healthNow - effectiveHeal : 0;
        return before * 100u < std::uint64_t(maxHealth) * std::uint64_t(thresholdPct);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Thandol Span Charge, Blade Left in the Dark

    // How a fuse or a mark ended (the aura's remove mode, sorted).
    enum class MarkEnd : std::uint8_t
    {
        Expired,    // AURA_REMOVE_BY_EXPIRE: the duration ran out
        Died,       // AURA_REMOVE_BY_DEATH: the target died with it
        Other,      // a dispel, an evade, a cancel, the target leaving the map
    };

    // The fuse goes off when it burns down or its target dies with it (at the target's spot; the wearer may be dead).
    constexpr bool FuseBlasts(MarkEnd end)
    {
        return end == MarkEnd::Expired || end == MarkEnd::Died;
    }

    // The mark strikes only when it runs out on a living target, from a living wearer on the same map.
    constexpr bool MarkStrikes(MarkEnd end, bool wearerAlive, bool sameMap)
    {
        return end == MarkEnd::Expired && wearerAlive && sameMap;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Riot Leader's Whistle

    // "A boss" (the Uldaman rule, HANDOFF section 3.2): a creature the engine calls a world or dungeon boss, one whose
    // template binds the instance, or one running a BossAI script. A player is never one (and never held).
    struct BossSigns
    {
        bool creature = false;
        bool worldBoss = false;
        bool dungeonBoss = false;
        bool bindsInstance = false;
        bool bossScript = false;
    };

    constexpr bool IsBoss(BossSigns const& signs)
    {
        return signs.creature && (signs.worldBoss || signs.dungeonBoss || signs.bindsInstance || signs.bossScript);
    }

    // What the guards' picker reads of one unit around the wearer (the script fills it; IsHoldable decides). The guard
    // is a plain NPC, so NPC-versus-NPC rules decide whether its taunt can hold: an enemy immune to NPCs never fights
    // it, and one without a threat list or immune to taunt ignores the taunt. A unit a player controls (a pet, a
    // charmed creature) is never held, so the Whistle does nothing in a duel or a battleground; an enemy another
    // wearer's guard already holds is left to that guard (two Whistles never fight over one enemy).
    struct HoldSigns
    {
        bool creature = false;
        bool alive = false;
        bool inCombatWithWearer = false;
        bool attackable = false;
        bool boss = false;
        bool breakableCrowdControl = false;
        bool playerControlled = false;
        bool immuneToNpc = false;
        bool threatList = false;
        bool tauntImmune = false;
        bool heldByAnotherWhistle = false;
    };

    constexpr bool IsHoldable(HoldSigns const& signs)
    {
        return signs.creature && signs.alive && signs.inCombatWithWearer && signs.attackable && !signs.boss
            && !signs.breakableCrowdControl && !signs.playerControlled && !signs.immuneToNpc && signs.threatList
            && !signs.tauntImmune && !signs.heldByAnotherWhistle;
    }

    // One enemy around the wearer as the guards' picker sees it. `holdable`: IsHoldable of its HoldSigns.
    struct GuardCandidate
    {
        std::uint64_t id = 0;
        float distance = 0.0f;  // to the wearer
        bool holdable = false;
    };

    constexpr bool StillHoldable(std::vector<GuardCandidate> const& candidates, std::uint64_t id)
    {
        if (id == 0)
            return false;
        for (GuardCandidate const& candidate : candidates)
            if (candidate.id == id)
                return candidate.holdable;
        return false;
    }

    constexpr bool AnyHoldable(std::vector<GuardCandidate> const& candidates)
    {
        for (GuardCandidate const& candidate : candidates)
            if (candidate.holdable)
                return true;
        return false;
    }

    // The nearest holdable enemy to the wearer that is not `taken` (the other guard's), else 0.
    constexpr std::uint64_t PickHold(std::vector<GuardCandidate> const& candidates, std::uint64_t taken)
    {
        std::uint64_t best = 0;
        float bestDistance = 0.0f;
        for (GuardCandidate const& candidate : candidates)
        {
            if (!candidate.holdable || candidate.id == 0 || candidate.id == taken)
                continue;
            if (best == 0 || candidate.distance < bestDistance)
            {
                best = candidate.id;
                bestDistance = candidate.distance;
            }
        }
        return best;
    }

    std::size_t constexpr kMaxGuards = 2;

    // Each guard's held enemy (0: none). Every tick a guard keeps its enemy while that enemy stays holdable, else
    // takes the nearest holdable one the other guard does not hold (G3 A: different enemies; with one, the second
    // guard waits). `active[i]`: guard i is summoned and alive. An inactive guard (dead, never summoned, beyond the
    // effect's guard count) holds nothing and never reserves an enemy, so the living guard can take any of them.
    struct GuardHolds
    {
        std::uint64_t hold[kMaxGuards] = { 0, 0 };
    };

    constexpr void AssignHolds(GuardHolds& holds, std::vector<GuardCandidate> const& candidates,
        bool const (&active)[kMaxGuards])
    {
        for (std::size_t i = 0; i < kMaxGuards; ++i)
            if (!active[i])
                holds.hold[i] = 0;
        for (std::size_t i = 0; i < kMaxGuards; ++i)
        {
            if (!active[i])
                continue;
            std::uint64_t const other = holds.hold[1 - i];
            if (StillHoldable(candidates, holds.hold[i]) && holds.hold[i] != other)
                continue;
            holds.hold[i] = PickHold(candidates, StillHoldable(candidates, other) ? other : 0);
        }
    }

    // Both guards summoned and alive.
    constexpr void AssignHolds(GuardHolds& holds, std::vector<GuardCandidate> const& candidates)
    {
        bool const both[kMaxGuards] = { true, true };
        AssignHolds(holds, candidates, both);
    }

    // Where a guard appears: beside the wearer, one on each side (radians from the wearer's facing), this far out.
    float constexpr kGuardSideAngle = 1.5707964f;
    float constexpr kGuardSpawnDistance = 2.0f;
    // How far around the wearer the guards look for enemies, and the CheckCast search: a tank's pull.
    float constexpr kWhistleSearchRadius = 40.0f;
    // The guards outlive the 15 sec aura by this much at most; the aura's end sends them away first.
    std::uint32_t constexpr kGuardTailMs = 1000;
    // G3 B: a living guard in melee reach of its enemy has the wearer strike it every this many pulses (1 sec each).
    std::uint32_t constexpr kRiotStrikeEveryTicks = 2;

    constexpr bool RiotStrikeThisTick(std::uint32_t tickNumber)
    {
        return tickNumber != 0 && tickNumber % kRiotStrikeEveryTicks == 0;
    }

    // G3 C: a guard's health, `pct` percent of the wearer's maximum (at least 1).
    constexpr std::uint32_t GuardHealth(std::uint32_t wearerMaxHealth, std::int32_t pct)
    {
        if (pct <= 0)
            return 1;
        std::uint64_t const health = std::uint64_t(wearerMaxHealth) * std::uint64_t(pct) / 100u;
        return health == 0 ? 1 : health > 0xFFFFFFFFu ? 0xFFFFFFFFu : std::uint32_t(health);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Stockade Guard's Lantern

    // The units one lantern lit (raw guids), kept for its 10 sec.
    struct LanternMemory
    {
        std::vector<std::uint64_t> lit;

        bool Lit(std::uint64_t id) const
        {
            for (std::uint64_t one : lit)
                if (one == id)
                    return true;
            return false;
        }

        void Remember(std::uint64_t id)
        {
            if (!Lit(id))
                lit.push_back(id);
        }
    };

    // A unit with Night Blind is lit only by the lantern that gave it (an ally lit by one lantern cannot be lit by
    // another for 3 min); one without it can always be lit (and gets it).
    constexpr bool CanLight(bool hasNightBlind, bool litByThisLantern)
    {
        return !hasNightBlind || litByThisLantern;
    }
}

#endif
