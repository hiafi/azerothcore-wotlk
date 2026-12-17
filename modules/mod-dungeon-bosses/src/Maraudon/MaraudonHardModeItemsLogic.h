/*
 * mod-dungeon-bosses, Maraudon: the hard mode item effects of the Maraudon gear stage (MARG-HM, HANDOFF section 4.3):
 * Princess Theradras, Mother of the Centaur's Blade of Eternal Darkness, Chain of the First Khans, Bond of Stone,
 * Zaetar's Last Breath and Mother's Grief. The ids mirror apps/dbc-tools/source/items/maraudon_hard_mode_effects.py
 * (the `maraudon_items` reservation, hard mode slice 218970-218989) and source/npcs/maraudon/hard_mode_items.py
 * (creatures 301381-301382). The engine glue is maraudon_hard_mode_items.cpp with MARG-FX's MaraudonItemsEngine.h; the
 * rules shared with the list effects (the once-per-cast stamp, the item-cast check, the payout, area and ally filters,
 * "your helpful spells", the deferred payout's place) are MaraudonItemsCommon.h. The dungeon build adds its own files
 * to this folder: every name here carries the item, never a boss mechanic's name (Theradras's bond, her Grief stacks
 * and the build's Khans are other things), and the namespace is MaraudonHardModeItems.
 *
 * Pure but for the generated copy table (ItemSpellCopies.h, itself pure): no engine headers, so the host test
 * (tests/maraudon_hard_mode_items_test.cpp) includes it.
 *
 * Every number a tooltip shows lives in the spell data, not here: the chances and internal cooldowns, the damage,
 * mana and heal potencies, Bond of Stone's 20% and its hit cap (its Use's effect 2 amount), the radii and target caps,
 * Grief's rating and stacks. Only the Khan's travel, the hit counter, the bloom's spot and the filters are script
 * rules.
 */

#ifndef MOD_DUNGEON_BOSSES_MARAUDON_HARD_MODE_ITEMS_LOGIC_H
#define MOD_DUNGEON_BOSSES_MARAUDON_HARD_MODE_ITEMS_LOGIC_H

#include "ItemSpellCopies.h"
#include "MaraudonItemsCommon.h"
#include <cstdint>

namespace MaraudonHardModeItems
{
    using namespace MaraudonItemsCommon;

    // The spells the hard mode effects file declares (218983-218989 spare).
    IdSlice constexpr kSpellsHardModeDeclared{ 218970, 218982 };

    enum MaraudonHardModeItemSpells : std::uint32_t
    {
        // Princess Theradras, Mother of the Centaur (hard mode)
        SPELL_BLADE_OF_ETERNAL_DARKNESS = 218970,   // Blade, Equip: the strike and the mana (one proc)
                                                    // (spell_mara_item_blade_of_eternal_darkness)
        SPELL_ENGULFING_SHADOWS         = 218971,   // the Blade's Shadow strike
        SPELL_ENGULFING_SHADOWS_MANA    = 218972,   // the Blade's mana on the wearer
        SPELL_CHAIN_OF_THE_FIRST_KHANS  = 218973,   // Chain, Equip: PROC_TRIGGER_SPELL -> the call
                                                    // (spell_mara_item_chain_of_the_first_khans)
        SPELL_CALL_OF_THE_FIRST_KHANS   = 218974,   // the call: the Khan appears and charges
                                                    // (spell_mara_item_call_of_the_first_khans)
        SPELL_CHARGE_OF_THE_FIRST_KHAN  = 218975,   // the charge's Physical hit, on arrival
        SPELL_BOND_OF_STONE             = 218976,   // Bond of Stone, Use: -20% damage taken, the hit counter
                                                    // (spell_mara_item_bond_of_stone)
        SPELL_SHATTERED_BOND            = 218977,   // the burst: a hit's damage times the count
                                                    // (spell_mara_item_shattered_bond)
        SPELL_ZAETARS_LAST_BREATH       = 218978,   // Zaetar's Last Breath, Equip: plants the bloom
                                                    // (spell_mara_item_zaetars_last_breath)
        SPELL_ZAETARS_BLOOM             = 218979,   // the bloom's keeper on the wearer (spell_mara_item_zaetars_bloom)
        SPELL_ZAETARS_BLOOM_HEAL        = 218980,   // a tick's heal at the spot (spell_mara_item_zaetars_bloom_heal)
        SPELL_MOTHERS_GRIEF             = 218981,   // Mother's Grief, Equip: a stack per cast
                                                    // (spell_mara_item_mothers_grief)
        SPELL_GRIEF                     = 218982,   // the stacks: haste rating, 5 at most
    };

    enum MaraudonHardModeItemCreatures : std::uint32_t
    {
        NPC_SPECTRAL_KHAN               = 301381,   // the Chain's Khan (a look)
        NPC_ZAETARS_BLOOM               = 301382,   // the bloom's flower (a look)
    };

    // Every spell the hard mode effects file declares.
    constexpr bool IsDeclared(std::uint32_t spellId)
    {
        return kSpellsHardModeDeclared.Contains(spellId);
    }

    // A declared spell or one of its tier copies (the generated table). The Khan's charge is a direct melee class hit:
    // haunted_set_bonuses.cpp skips it with this check so it never consumes the Haunting Mark (INT's line).
    constexpr bool IsItemSpell(std::uint32_t spellId)
    {
        if (IsDeclared(spellId))
            return true;

        for (ItemSpellCopies::Copy const& copy : ItemSpellCopies::kCopies)
            if (copy.copy == spellId)
                return IsDeclared(copy.base);

        return false;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Blade of Eternal Darkness and Chain of the First Khans: the proc check (DoCheckProc; the data's flags keep landed
    // damaging spells, and for the Chain landed swings and abilities too; the engine checks the internal cooldown
    // before it and rolls the chance after it). The wearer's own cast (never an item's), on an enemy a payout may
    // reach; the filters first, then the cast's one roll (RKG-R m2): an area spell or a cleave rolls for its first
    // enemy that passes.
    constexpr bool EnemyHitRolls(CastStamp& rolled, CastStamp const& now, ProcCast const& cast,
        PayoutTarget const& victim)
    {
        if (!WearersOwnCast(cast) || !PayoutReaches(victim))
            return false;

        return TakeRoll(rolled, now);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Chain of the First Khans (G6 A): the Khan runs a path to the enemy and the hit lands on arrival. A path the
    // navigation mesh cannot finish (PathGenerator: no path, or only a partial one) lands the hit at once. The travel
    // is the path's length over the Khan's speed, at most `capMs` (a far enemy is not hit seconds later).
    std::uint32_t constexpr kPathIncomplete = 0x04;     // PATHFIND_INCOMPLETE
    std::uint32_t constexpr kPathNoPath = 0x08;         // PATHFIND_NOPATH

    constexpr bool KhanHasPath(bool built, std::uint32_t pathType)
    {
        return built && (pathType & (kPathIncomplete | kPathNoPath)) == 0;
    }

    constexpr std::uint32_t KhanArrivalMs(float length, float speed, bool hasPath, std::uint32_t capMs)
    {
        if (!hasPath || length <= 0.0f || speed <= 0.0f)
            return 0;

        float const ms = length / speed * 1000.0f;
        return ms >= static_cast<float>(capMs) ? capMs : static_cast<std::uint32_t>(ms);
    }

    // On arrival: the wearer still where it called the Khan (in world, the same map and instance) and the enemy still
    // one a payout may reach (alive, attackable, in combat, no breakable crowd control, never player side).
    constexpr bool KhanLands(bool wearerThere, PayoutTarget const& enemy)
    {
        return wearerThere && PayoutReaches(enemy);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Bond of Stone (G24 A): each landed hit the wearer takes while the bond holds adds one to the count, at most `cap`
    // (the Use's effect 2 amount, 10). The data's TAKEN flags and hit mask keep landed swings, abilities and harmful
    // spells (no periodic tick, no dodge, parry or miss); the script counts while the wearer lives.
    constexpr bool BondCountsHit(bool wearerAlive, std::uint32_t hitMask)
    {
        std::uint32_t constexpr kProcHitNormal = 0x01;      // PROC_HIT_NORMAL
        std::uint32_t constexpr kProcHitCritical = 0x02;    // PROC_HIT_CRITICAL
        return wearerAlive && (hitMask & (kProcHitNormal | kProcHitCritical)) != 0;
    }

    constexpr std::int32_t NextBondCount(std::int32_t counted, std::int32_t cap)
    {
        if (cap <= 0)
            return 0;

        return counted >= cap ? cap : (counted < 0 ? 1 : counted + 1);
    }

    // When the bond ends the burst goes off (from the wearer's event queue) if it took a hit and the wearer is still
    // where it was (in world, the same map and instance); it may be dead (a bond broken by death still shatters).
    constexpr bool BurstFires(std::int32_t counted, bool wearerThere)
    {
        return counted > 0 && wearerThere;
    }

    // The burst's hit: one hit's damage times the count (at least 1: a burst never multiplies by 0 or less).
    constexpr std::int32_t BurstDamage(std::int32_t hitDamage, std::int32_t counted)
    {
        return counted > 1 ? hitDamage * counted : hitDamage;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Zaetar's Last Breath (G5 A): the proc check (DoCheckProc, after the data's internal cooldown, before its
    // chance). A helpful spell of the wearer's own (never an item's, never a self-only spell) on a living friendly
    // unit, and that unit an ally the bloom may reach; the filters first, then the cast's one roll (a Chain Heal rolls
    // for its first such ally).
    constexpr bool BloomRolls(CastStamp& rolled, CastStamp const& now, HelpfulCast const& helpful,
        AllyTarget const& ally)
    {
        if (!IsHelpfulCast(helpful) || !AllyReaches(ally))
            return false;

        return TakeRoll(rolled, now);
    }

    // One bloom per wearer: the keeper aura on the wearer holds one spot. A new proc plants the bloom anew (the old
    // flower fades); PlantBloom says whether it replaced a bloom. A tick heals at the spot only while the wearer is in
    // world on the map and instance the spot was planted on.
    struct BloomPlot
    {
        bool planted = false;
        Place place;
        std::uint32_t plants = 0;       // how many blooms this keeper planted (a new one moves the spot)
    };

    constexpr bool PlantBloom(BloomPlot& plot, Place const& place)
    {
        bool const replaced = plot.planted;
        plot.planted = true;
        plot.place = place;
        ++plot.plants;
        return replaced;
    }

    constexpr bool BloomTicks(BloomPlot const& plot, bool wearerInWorld, Place const& now)
    {
        return plot.planted && StillOn(wearerInWorld, plot.place, now);
    }

    // A tick's ally: the ally rule (the wearer or a player of its group or raid, alive, never hostile or charmed) and
    // in sight of the spot (the heal ignores line of sight, so the engine's own check from the wearer is skipped).
    constexpr bool BloomHealHolds(AllyTarget const& ally, bool inSightOfSpot)
    {
        return AllyReaches(ally) && inSightOfSpot;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Mother's Grief (G17 A): the proc check (DoCheckProc; the data's flags keep landed melee swings and abilities,
    // 100%, no cooldown). The wearer's own hit (never an item's spell); one stack per cast: a cleave or a Whirlwind
    // adds one, an auto attack is its own. The stacks, their cap and the 4 sec refresh are the data's (CumulativeAura).
    constexpr bool GriefRolls(CastStamp& rolled, CastStamp const& now, ProcCast const& cast)
    {
        if (!WearersOwnCast(cast))
            return false;

        return TakeRoll(rolled, now);
    }
}

#endif
