/*
 * mod-dungeon-bosses, Molten Core: the list item effects of the Molten Core gear stage (FX, HANDOFF section 16). The
 * ids mirror apps/dbc-tools/source/items/molten_core_effects.py (the `molten_core_items` reservation, list effect slice
 * 224600-224679). The scripts are list_items.cpp; the engine glue MoltenCoreItemsEngine.h and the rules shared with the
 * hard mode items MoltenCoreItemsCommon.h. The raid build adds its own files to this folder: every name here carries
 * the item, never a boss mechanic's, and the namespace is MoltenCoreListItems.
 *
 * Pure: no engine headers, so the host test (tests/molten_core_list_items_test.cpp) includes it.
 *
 * Every number a tooltip shows lives in the spell data, not here: chances, internal cooldowns, charges, durations, the
 * radius and target caps (Earthshaker's MaxTargets, Chain Lightning's chain targets), potencies, ratings, stats. Only
 * the heal rule, the once-per-cast charge, the dispel pick and the area pick (Common) are script rules.
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_LIST_ITEMS_LOGIC_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_LIST_ITEMS_LOGIC_H

#include "ItemSpellCopies.h"
#include "MoltenCoreItemsCommon.h"
#include <cstddef>
#include <cstdint>

namespace MoltenCoreListItems
{
    using namespace MoltenCoreItemsCommon;

    // The spells the list effects file declares (224636-224679 spare).
    IdSlice constexpr kSpellsListDeclared{ 224600, 224635 };

    enum MoltenCoreListItemSpells : std::uint32_t
    {
        // Lucifron
        SPELL_LUCIFRONS_LIFTED_DOOM         = 224600,   // Use: 3 charges (spell_mc_item_lifted_doom)
        SPELL_LIFTED_DOOM_HEAL              = 224601,   // the extra heal (pure data)
        // Magmadar
        SPELL_FRENZIED_HOUNDS_FANG          = 224602,   // Equip (pure data)
        SPELL_FRENZY                        = 224603,   // the Crit buff (pure data)
        SPELL_EARTHSHAKER                   = 224604,   // Equip (pure data)
        SPELL_EARTHSHAKER_STUN              = 224605,   // the stun around the enemy hit (spell_mc_item_earthshaker)
        SPELL_ESKHANDARS_RIGHT_CLAW         = 224606,   // Equip (pure data)
        SPELL_ESKHANDARS_RAGE               = 224607,   // the Haste buff (pure data)
        // Gehennas
        SPELL_RING_OF_SPELL_POWER           = 224608,   // Equip (pure data)
        SPELL_MOLTEN_INSIGHT                = 224609,   // the Intellect buff (pure data)
        // Garr
        SPELL_GUTGORE_RIPPER                = 224610,   // Equip (pure data)
        SPELL_GUTGORE_SHADOW_BOLT           = 224611,   // the bolt (pure data)
        SPELL_DRILLBORER_DISK               = 224612,   // Equip, struck (pure data)
        SPELL_DRILLBORER_THORNS             = 224613,   // the thorns (pure data)
        // Shazzrah
        SPELL_SHAZZRAHS_GATE_SHARD          = 224614,   // Equip (pure data)
        SPELL_ARCANE_BURST                  = 224615,   // the burst (pure data)
        // Baron Geddon
        SPELL_SHARD_OF_THE_FLAME            = 224616,   // Equip, struck or healed (pure data)
        SPELL_FLAME_RESOLVE                 = 224617,   // the Versatility buff (pure data)
        SPELL_EPHEMERAL_POWER               = 224618,   // Talisman of Ephemeral Power, Use (pure data)
        // Sulfuron Harbinger
        SPELL_SHADOWSTRIKE                  = 224619,   // Equip (pure data)
        SPELL_SHADOWSTRIKE_DRAIN_LIFE       = 224620,   // the drain (pure data)
        SPELL_SUMMON_THUNDERSTRIKE          = 224621,   // Use: the transform (pure data)
        SPELL_THUNDERSTRIKE                 = 224622,   // Equip (pure data)
        SPELL_THUNDERSTRIKE_CHAIN_LIGHTNING = 224623,   // the lightning (spell_mc_item_thunderstrike)
        SPELL_SUMMON_SHADOWSTRIKE           = 224624,   // Use: the transform (pure data)
        // Golemagg the Incinerator
        SPELL_BURNING_CHAIN                 = 224625,   // Link of the Burning Chain, Use (pure data)
        // Majordomo Executus
        SPELL_CAUTERIZING_BAND              = 224626,   // Equip (pure data)
        SPELL_CAUTERIZE                     = 224627,   // the heal over time (pure data)
        // Ragnaros
        SPELL_ESSENCE_OF_THE_PURE_FLAME     = 224628,   // Equip, struck (pure data)
        SPELL_FIERY_AURA                    = 224629,   // the fire (pure data)
        SPELL_PERDITIONS_BLADE              = 224630,   // Equip (pure data)
        SPELL_PERDITIONS_FIREBOLT           = 224631,   // the Firebolt (pure data)
        SPELL_SPINAL_REAPER                 = 224632,   // Equip, a killing blow (pure data)
        SPELL_SPINAL_REAPER_RESTORE         = 224633,   // the restore (pure data)
        SPELL_BONEREAVERS_EDGE              = 224634,   // Equip (pure data)
        SPELL_BONEREAVERS_EDGE_BUFF         = 224635,   // the armor penetration stack (pure data)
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

    // Every list effect spell, a base id or one of its tier copies. No list payout is a direct physical hit
    // (Earthshaker deals nothing; every damage payout is a magic school), so INT needs no Haunting Mark skip for these;
    // the helper is here for a later one.
    constexpr bool IsItemSpell(std::uint32_t spellId)
    {
        return BaseOf(spellId) != 0;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Lucifron's Lifted Doom (Q15 A). The Use's aura holds 3 charges; the proc row keeps landed positive spells that
    // heal (a heal over time's application heals nothing at the hit, its ticks are periodic: neither reaches the
    // check). The rule: the wearer's own heal (never an item's), not a self-only spell, on a living friendly unit
    // (HelpfulCast); then one charge per cast (a Chain Heal spends one, on its first unit that passes): the filters
    // first, then the cast's one charge. The engine checks the charges before DoCheckProc and spends one after a proc.
    constexpr bool HealSpendsCharge(CastStamp& rolled, CastStamp const& now, HelpfulCast const& heal)
    {
        if (!IsHelpfulCast(heal))
            return false;

        return TakeRoll(rolled, now);
    }

    // After the extra heal, one harmful effect leaves the healed unit: a curse first, else a magic effect, the first
    // found of that kind (the order Unit::GetDispellableAuraList lists them in); none if it carries neither. The
    // engine's list already keeps only auras a friendly dispel may remove (harmful magic, any curse, no passive aura,
    // no Banish).
    enum class DispelKind : std::uint8_t
    {
        Other,
        Magic,
        Curse,
    };

    // The index of the aura to remove, else `count`.
    constexpr std::size_t PickDispel(DispelKind const* kinds, std::size_t count)
    {
        std::size_t magic = count;
        for (std::size_t i = 0; i < count; ++i)
        {
            if (kinds[i] == DispelKind::Curse)
                return i;

            if (kinds[i] == DispelKind::Magic && magic == count)
                magic = i;
        }
        return magic;
    }
}

#endif
