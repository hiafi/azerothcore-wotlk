/*
 * mod-dungeon-bosses, Sunken Temple: the list item effects of the Sunken Temple gear stage (STG-FX, HANDOFF section
 * 4.1): Smoldering Claw and Firebreather (Dreamscythe), Drakefang Butcher (Morphaz and Hazzas), Blade of the Wretched
 * and Fist of the Damned (Jammal'an and Ogom), Vial of Corrupted Blood (the Avatar of Hakkar), Dragon's Call and Shed
 * Scale of the Dreamer (the Shade of Eranikus). The ids mirror apps/dbc-tools/source/items/sunken_temple_effects.py
 * (the `sunken_temple_items` reservation, list effect slice 223100-223139) and source/npcs/sunken_temple/items.py (the
 * whelp, 301385). The engine glue is sunken_temple_items.cpp with SunkenTempleItemsEngine.h; the rules shared with
 * the hard mode items are SunkenTempleItemsCommon.h.
 * The dungeon build adds its own files to this folder: every name here carries the item, never a boss mechanic's name
 * (the Avatar's own Corrupted Blood is the build's), and the namespace is SunkenTempleItems.
 *
 * Pure: no engine headers, so the host test (tests/sunken_temple_items_test.cpp) includes it.
 *
 * Every number a tooltip shows lives in the spell data, not here: chances, internal cooldowns, durations, the tick
 * intervals, the jump's radius (the Vial's effect 2), potencies, the absorb. Only the hit rule, the once-per-cast
 * roll, the payout filter, the jump's pick and the helper's clock (Common) are script rules.
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_ITEMS_LOGIC_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_ITEMS_LOGIC_H

#include "ItemSpellCopies.h"
#include "SunkenTempleItemsCommon.h"
#include <cstdint>

namespace SunkenTempleItems
{
    using namespace SunkenTempleItemsCommon;

    // The spells the list effects file declares (223117-223139 spare).
    IdSlice constexpr kSpellsListDeclared{ 223100, 223116 };

    enum SunkenTempleItemSpells : std::uint32_t
    {
        // Dreamscythe
        SPELL_SMOLDERING_CLAW               = 223100,   // Smoldering Claw, Equip: PROC_TRIGGER_SPELL
                                                        // (spell_sunk_item_smoldering_claw, the hit proc)
        SPELL_SMOLDERING_CLAW_FIREBALL      = 223101,   // its Fireball and burn (pure data)
        SPELL_FIREBREATHER                  = 223102,   // Firebreather, Equip: PROC_TRIGGER_SPELL
                                                        // (spell_sunk_item_firebreather, the hit proc)
        SPELL_FIREBREATHER_FIREBALL         = 223103,   // its Fireball and burn (pure data)
        // Morphaz and Hazzas
        SPELL_DRAKEFANG_BUTCHER             = 223104,   // Drakefang Butcher, Equip: PROC_TRIGGER_SPELL
                                                        // (spell_sunk_item_drakefang_butcher, the hit proc)
        SPELL_DRAKEFANG_REND                = 223105,   // the bleed (pure data)
        // Jammal'an and Ogom
        SPELL_BLADE_OF_THE_WRETCHED         = 223106,   // Blade of the Wretched, Equip: PROC_TRIGGER_SPELL
                                                        // (spell_sunk_item_blade_of_the_wretched, the hit proc)
        SPELL_BLADE_CORRUPTION              = 223107,   // the Corruption (pure data)
        SPELL_FIST_OF_THE_DAMNED            = 223108,   // Fist of the Damned, Equip: PROC_TRIGGER_SPELL
                                                        // (spell_sunk_item_fist_of_the_damned, the hit proc)
        SPELL_FIST_DRAIN_LIFE               = 223109,   // the drain (pure data)
        // Avatar of Hakkar
        SPELL_VIAL_OF_CORRUPTED_BLOOD       = 223110,   // Vial of Corrupted Blood, Equip: PROC_TRIGGER_SPELL and the
                                                        // jump's radius (spell_sunk_item_vial_of_corrupted_blood)
        SPELL_VIAL_CORRUPTED_BLOOD          = 223111,   // the infection (pure data; the Equip's script jumps it)
        // Shade of Eranikus
        SPELL_DRAGONS_CALL                  = 223112,   // Dragon's Call, Equip: PROC_TRIGGER_SPELL naming the clock
                                                        // (spell_sunk_item_dragons_call)
        SPELL_DRAGONS_CALL_WHELP            = 223113,   // the whelp's clock on the wearer, a PERIODIC_DUMMY
                                                        // (spell_sunk_item_dragons_call_whelp)
        SPELL_EMERALD_BREATH                = 223114,   // a breath, the wearer's (pure data)
        SPELL_EMERALD_BREATH_LOOK           = 223115,   // the breath's look, cast by the whelp (pure data, one spell)
        SPELL_SHED_SCALE_OF_THE_DREAMER     = 223116,   // Shed Scale of the Dreamer, Use: the absorb (pure data)
    };

    enum SunkenTempleItemCreatures : std::uint32_t
    {
        NPC_EMERALD_DRAGON_WHELP            = 301385,   // Dragon's Call's whelp, look only (no script of its own)
    };

    // The Vial's jump radius is its effect 2's (a DUMMY that carries only the radius).
    std::uint8_t constexpr kVialJumpRadiusEffect = 1;   // EFFECT_1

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

    // Every list effect spell, a base id or one of its tier copies. No list payout is a direct physical hit (the Rend's
    // ticks are periodic and never pass the Haunted set's Haunting Mark hook), so INT needs no skip for these today;
    // the helper is here for a later one.
    constexpr bool IsItemSpell(std::uint32_t spellId)
    {
        return BaseOf(spellId) != 0;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The hit procs: Smoldering Claw, Firebreather, Drakefang Butcher, Blade of the Wretched and Fist of the Damned
    // (one script class, registered under five names) and Dragon's Call ("your melee hits": the proc rows keep melee
    // only), and the Vial of Corrupted Blood ("your attacks and damaging spells", G9 A). The proc row already keeps
    // landed hits that deal damage (an auto attack has no spell, so it is never an item's; a damage over time's
    // application with no hit never reaches the check: U12 A). The rule: the wearer's own hit (never an item's spell),
    // on an enemy a payout may reach; the filters first, then the cast's one roll (a cleave, a Multi-Shot or an Arcane
    // Explosion rolls for its first enemy that passes; each auto attack is its own attempt). A channeled area spell
    // whose ticks are triggered casts (Blizzard's 42208) never reaches the check: triggered hits do not proc.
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
}

#endif
