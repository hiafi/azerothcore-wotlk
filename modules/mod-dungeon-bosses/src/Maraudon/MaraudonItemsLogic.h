/*
 * mod-dungeon-bosses, Maraudon: the list item effects of the Maraudon gear stage (MARG-FX, HANDOFF section 4.1):
 * Satyr's Lash (Lord Vyletongue), Claw of Celebras and Keeper's Lucid Charm (Celebras the Cursed), Gatorbite Axe
 * (Rotgrip), Fist of Stone and Shardling Core (Landslide), Dud Detonator (Tinkerer Gizlock) and Princess Theradras'
 * Scepter (Princess Theradras). The ids mirror apps/dbc-tools/source/items/maraudon_effects.py (the `maraudon_items`
 * reservation, list effect slice 218940-218969) and source/npcs/maraudon/items.py (the mine, 301380). The engine glue
 * is maraudon_items.cpp with MaraudonItemsEngine.h; the rules shared with the hard mode items are
 * MaraudonItemsCommon.h.
 * The dungeon build adds its own files to this folder: every name here carries the item, never a boss mechanic's name
 * (the build's Hypertech Mines are another thing), and the namespace is MaraudonItems.
 *
 * Pure: no engine headers, so the host test (tests/maraudon_items_test.cpp) includes it.
 *
 * Every number a tooltip shows lives in the spell data, not here: chances, internal cooldowns, durations (the mine's
 * fuse is the drop's duration), radii, the target cap, potencies, the mana, the armor cut. Only the hit rule, the
 * once-per-cast roll, the payout and ally filters, the dodge-or-parry check and the deferred blast's place check are
 * script rules.
 */

#ifndef MOD_DUNGEON_BOSSES_MARAUDON_ITEMS_LOGIC_H
#define MOD_DUNGEON_BOSSES_MARAUDON_ITEMS_LOGIC_H

#include "ItemSpellCopies.h"
#include "MaraudonItemsCommon.h"
#include <cstdint>

namespace MaraudonItems
{
    using namespace MaraudonItemsCommon;

    // The spells the list effects file declares (218957-218969 spare).
    IdSlice constexpr kSpellsListDeclared{ 218940, 218956 };

    enum MaraudonItemSpells : std::uint32_t
    {
        // Tinkerer Gizlock
        SPELL_DUD_DETONATOR                 = 218940,   // Dud Detonator, Equip: PROC_TRIGGER_SPELL
                                                        // (spell_mara_item_dud_detonator, the hit proc)
        SPELL_DUD_DETONATOR_DROP            = 218941,   // the drop: DUMMY on the enemy, its duration the fuse
                                                        // (spell_mara_item_dud_detonator_drop)
        SPELL_DUD_BLAST                     = 218942,   // the blast at the mine's spot
                                                        // (spell_mara_item_dud_detonator_blast)
        SPELL_DUD_BLAST_LOOK                = 218943,   // the explosion's look, cast by the mine (pure data)
        // Celebras the Cursed
        SPELL_KEEPERS_LUCID_CHARM           = 218944,   // Keeper's Lucid Charm, Use: a party heal over time
                                                        // (spell_mara_item_keepers_lucid_charm)
        // Landslide
        SPELL_SHARDLING_CORE                = 218945,   // Shardling Core, Equip: a TAKEN proc on a dodge or parry
                                                        // (spell_mara_item_shardling_core)
        SPELL_SHARDLING_FLUNG_SHARD         = 218946,   // the shard (pure data)
        // Lord Vyletongue
        SPELL_SATYRS_LASH                   = 218947,   // Satyr's Lash, Equip: PROC_TRIGGER_SPELL
                                                        // (spell_mara_item_satyrs_lash, the hit proc)
        SPELL_SATYRS_LASH_SHADOW_BOLT       = 218948,   // the bolt (pure data)
        // Celebras the Cursed
        SPELL_CLAW_OF_CELEBRAS              = 218949,   // Claw of Celebras, Equip: PROC_TRIGGER_SPELL
                                                        // (spell_mara_item_claw_of_celebras, the hit proc)
        SPELL_CLAW_POISON                   = 218950,   // the poison (pure data)
        // Rotgrip
        SPELL_GATORBITE_AXE                 = 218951,   // Gatorbite Axe, Equip: PROC_TRIGGER_SPELL
                                                        // (spell_mara_item_gatorbite_axe, the hit proc)
        SPELL_GATORBITE_REND                = 218952,   // the bleed (pure data)
        // Landslide
        SPELL_FIST_OF_STONE                 = 218953,   // Fist of Stone, Equip: PROC_TRIGGER_SPELL_WITH_VALUE
                                                        // (spell_mara_item_fist_of_stone, the helpful proc)
        SPELL_FIST_OF_STONE_ENERGIZE        = 218954,   // the mana on the wearer (pure data)
        // Princess Theradras
        SPELL_PRINCESS_THERADRAS_SCEPTER    = 218955,   // Princess Theradras' Scepter, Equip: PROC_TRIGGER_SPELL
                                                        // (spell_mara_item_princess_theradras_scepter, the hit proc)
        SPELL_SCEPTER_WOUND                 = 218956,   // the Wound and its armor cut (pure data)
    };

    enum MaraudonItemCreatures : std::uint32_t
    {
        NPC_DUD_MINE                        = 301380,   // the Dud Detonator's mine, look only (no script of its own)
    };

    // The declared spell `spellId` copies (itself when declared here), else 0. The copies come from the generated
    // table (lib/item_spell_copies.py).
    constexpr std::uint32_t BaseOf(std::uint32_t spellId)
    {
        if (kSpellsListDeclared.Contains(spellId))
            return spellId;

        for (ItemSpellCopies::Copy const& copy : ItemSpellCopies::kCopies)
            if (copy.copy == spellId)
                return kSpellsListDeclared.Contains(copy.base) ? copy.base : 0;

        return 0;
    }

    // Every list effect spell, a base id or one of its tier copies: the Haunted set's Haunting Mark skip asks it (the
    // Scepter's Wound is a direct melee class hit; the Rend's ticks never pass the hook).
    constexpr bool IsItemSpell(std::uint32_t spellId)
    {
        return BaseOf(spellId) != 0;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The hit procs (one script class, registered under five names): Satyr's Lash, Claw of Celebras (either hand,
    // G11 A), Gatorbite Axe and Princess Theradras' Scepter ("your melee hits": the proc row keeps melee only), and the
    // Dud Detonator ("your attacks and damaging spells", G9 A). The proc row already keeps landed hits that deal damage
    // (an auto attack has no spell, so it is never an item's; a damage over time's application with no hit never
    // reaches the check: U12 A). The rule: the wearer's own hit (never an item's spell), on an enemy a payout may
    // reach; the filters first, then the cast's one roll (a cleave, a Multi-Shot or an Arcane Explosion rolls for its
    // first enemy that passes; each auto attack is its own attempt). A channeled area spell whose ticks are triggered
    // casts (Blizzard's 42208) never reaches the check: triggered hits do not proc.
    constexpr bool HitCounts(ProcCast const& cast, PayoutTarget const& victim)
    {
        return WearersOwnCast(cast) && PayoutReaches(victim);
    }

    constexpr bool HitProcRolls(CastStamp& rolled, CastStamp const& now, ProcCast const& cast,
                                PayoutTarget const& victim)
    {
        if (!HitCounts(cast, victim))
            return false;

        return TakeRoll(rolled, now);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Fist of Stone (G10 A, "your helpful spells"): a landed helpful spell of the wearer's own (never an item's, never
    // a self-only spell) on an ally a helpful payout may reach; the filters first, then the cast's one roll (a Chain
    // Heal or a Prayer of Healing rolls for its first such ally).
    constexpr bool HelpfulProcRolls(CastStamp& rolled, CastStamp const& now, HelpfulCast const& helpful,
                                    AllyTarget const& ally)
    {
        if (!IsHelpfulCast(helpful) || !AllyReaches(ally))
            return false;

        return TakeRoll(rolled, now);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Shardling Core (tank): a melee hit taken that the wearer dodged or parried, the wearer alive, from an attacker a
    // payout may reach (never a player or a unit a player controls). No roll of the cast: each swing taken is its own
    // attempt; the proc row's 3 sec internal cooldown is the throttle.
    constexpr bool ShardFlies(bool wearerAlive, std::uint32_t hitMask, PayoutTarget const& attacker)
    {
        return wearerAlive && DodgedOrParried(hitMask) && PayoutReaches(attacker);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Dud Detonator: the mine. The drop sets it at the struck enemy's feet; the fuse (the drop's duration) later, the
    // wearer's event queue sets off the blast at that spot, if the wearer is still in world on the map and instance it
    // was set in (StillOn). A missing or zero duration still waits one update (never a blast inside the drop's own
    // hit). The blast keeps enemies a payout may reach that the spot can see (AreaEnemyHolds), then the nearest the
    // blast row's MaxTargets allows (5, the AoE rule's cap: CappedCount).
    std::uint32_t constexpr kMinFuseMs = 1;

    constexpr std::uint32_t FuseMs(std::int32_t dropDurationMs)
    {
        return dropDurationMs > 0 ? static_cast<std::uint32_t>(dropDurationMs) : kMinFuseMs;
    }

    // The mine stays a little past the fuse so its explosion look plays before it despawns.
    std::uint32_t constexpr kMineLingerMs = 1000;

    constexpr std::uint32_t MineLifeMs(std::uint32_t fuseMs)
    {
        return fuseMs + kMineLingerMs;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Keeper's Lucid Charm: the party heal over time reaches the wearer and players of its group or raid, alive,
    // never hostile to the wearer, never charmed (AllyReaches); the engine's party area already keeps the wearer's
    // party within the radius, so pets and guardians are what this drops, and a mind-controlled member.
    constexpr bool CharmReaches(AllyTarget const& ally)
    {
        return AllyReaches(ally);
    }
}

#endif
