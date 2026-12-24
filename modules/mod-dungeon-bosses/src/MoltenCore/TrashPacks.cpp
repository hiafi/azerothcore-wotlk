/*
 * mod-dungeon-bosses, Molten Core: the pack table of the scripted trash (WP T0; HANDOFF 3.13, rulings #7 and #8).
 * One row per spawn that stays: the pull it fights in (1 to 33) and its creature.guid. The cut itself is
 * data/sql/updates/pending_db_world/rev_trash_molten_core.sql, and lib/test_mcore_trash_packs.py pins this table to it
 * (kinds per pull, 102 guids, none twice). The frame (Trash.h, WP KT-MC) reads the table at load; a mob with no row is
 * a pack of its own, a row whose spawn is gone finds nobody. Mirrored stock code (AGENTS.md credit rule): none.
 */

#include "Trash.h"
#include <vector>

void AddSC_mcore_trash_packs()
{
    // Pulls 1 to 8 are Lucifron's road, 9 to 12 Magmadar's, 13 to 16 Gehennas's, 17 to 19 Garr's, 20 to 23 Shazzrah's,
    // 24 to 26 Geddon's, 27 to 29 Sulfuron's, 30 to 32 Golemagg's and 33 is the Surger on Ragnaros's ring.
    static std::vector<MoltenCoreKit::TrashRow> const rows =
    {
        // 1, Lucifron: 2 Molten Giants
        { 1, 56704 }, { 1, 56705 },
        // 2, Lucifron: a Firelord
        { 2, 56777 },
        // 3, Lucifron: a Lava Annihilator
        { 3, 56733 },
        // 4, Lucifron: a Firelord, a Lava Annihilator
        { 4, 91274 }, { 4, 56796 },
        // 5, Lucifron: 2 Firelords
        { 5, 56720 }, { 5, 56728 },
        // 6, Lucifron: 2 Molten Giants, a Lava Annihilator
        { 6, 56716 }, { 6, 56717 }, { 6, 56736 },
        // 7, Lucifron: 10 Flame Imps
        { 7, 56584 }, { 7, 56585 }, { 7, 56586 }, { 7, 56587 }, { 7, 56588 }, { 7, 56589 },
        { 7, 56590 }, { 7, 56591 }, { 7, 56592 }, { 7, 56593 },
        // 8, Lucifron: 10 Flame Imps, a Firelord
        { 8, 56594 }, { 8, 56595 }, { 8, 56596 }, { 8, 56597 }, { 8, 56598 }, { 8, 56599 },
        { 8, 56601 }, { 8, 56602 }, { 8, 56603 }, { 8, 56604 }, { 8, 91256 },
        // 9, Magmadar: a Lava Surger
        { 9, 56656 },
        // 10, Magmadar: an Ancient Core Hound
        { 10, 56743 },
        // 11, Magmadar: 5 Core Hounds
        { 11, 56650 }, { 11, 56651 }, { 11, 56652 }, { 11, 56653 }, { 11, 56654 },
        // 12, Magmadar: 5 Core Hounds, an Ancient Core Hound
        { 12, 56644 }, { 12, 56646 }, { 12, 56647 }, { 12, 56648 }, { 12, 56649 }, { 12, 56675 },
        // 13, Gehennas: a Molten Giant, a Molten Destroyer
        { 13, 56702 }, { 13, 56703 },
        // 14, Gehennas: 2 Ancient Core Hounds
        { 14, 56669 }, { 14, 56674 },
        // 15, Gehennas: a Firelord, a Lava Surger
        { 15, 56779 }, { 15, 56662 },
        // 16, Gehennas: a Firelord, a Molten Destroyer
        { 16, 91285 }, { 16, 56748 },
        // 17, Garr: a Molten Giant, a Molten Destroyer, a Lava Annihilator
        { 17, 56708 }, { 17, 56709 }, { 17, 91282 },
        // 18, Garr: 2 Molten Destroyers
        { 18, 56712 }, { 18, 56713 },
        // 19, Garr: an Ancient Core Hound, a Lava Annihilator
        { 19, 56672 }, { 19, 56778 },
        // 20, Shazzrah: 2 Lava Surgers
        { 20, 56657 }, { 20, 56664 },
        // 21, Shazzrah: a Firewalker, a Flameguard
        { 21, 91277 }, { 21, 91263 },
        // 22, Shazzrah: a Firewalker, 2 Lava Elementals, a Flameguard
        { 22, 91286 }, { 22, 91287 }, { 22, 91289 }, { 22, 91288 },
        // 23, Shazzrah: a Firewalker, a Lava Reaver, a Flameguard
        { 23, 91290 }, { 23, 91291 }, { 23, 91292 },
        // 24, Geddon: a Flameguard, a Firewalker, a Lava Reaver, an Ancient Core Hound
        { 24, 56724 }, { 24, 56722 }, { 24, 56723 }, { 24, 56670 },
        // 25, Geddon: a Lava Surger, 2 Lava Annihilators
        { 25, 56666 }, { 25, 56735 }, { 25, 56789 },
        // 26, Geddon: a Firelord, a Firewalker, a Lava Reaver, a Flameguard
        { 26, 56787 }, { 26, 91265 }, { 26, 91266 }, { 26, 91267 },
        // 27, Sulfuron: a Firewalker, 2 Lava Elementals, a Flameguard
        { 27, 56792 }, { 27, 56793 }, { 27, 56795 }, { 27, 56794 },
        // 28, Sulfuron: a Firelord, an Ancient Core Hound
        { 28, 91272 }, { 28, 56742 },
        // 29, Sulfuron: a Firewalker, 2 Lava Elementals, a Flameguard
        { 29, 91257 }, { 29, 91258 }, { 29, 91260 }, { 29, 91259 },
        // 30, Golemagg: 2 Ancient Core Hounds
        { 30, 56676 }, { 30, 56744 },
        // 31, Golemagg: a Firelord, a Lava Annihilator
        { 31, 56784 }, { 31, 56790 },
        // 32, Golemagg: 2 Firewalkers, a Lava Reaver, a Flameguard, a Lava Elemental
        { 32, 56750 }, { 32, 56797 }, { 32, 56798 }, { 32, 56799 }, { 32, 56751 },
        // 33, Ragnaros: a Lava Surger
        { 33, 56660 },
    };
    MoltenCoreKit::SetTrashPacks(rows);
}
