/*
 * mod-dungeon-bosses, Molten Core (map 409): the ids of the shared kit and the seven brands (WP KT-MC): spells and
 * creatures of the shared slice (kSpellsShared, kCreaturesShared of MoltenCoreRework.h; 224800-224819 and
 * 302250-302253 are left free) and the drill tags 1600 to 1619. Pure. The data twin is the DT file
 * apps/dbc-tools/source/npcs/molten_core/brands.py (lib/test_mcore_brands.py pins every number to this file).
 *
 * A boss file never casts a brand's spell: its own bomb, curse, spear or chain is a spell of its own slice, handed to
 * the shared helper of MoltenCoreKit.h in the spec. Only the looks marked "shared" are for anyone.
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_KIT_IDS_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_KIT_IDS_H

#include <cstdint>

namespace MoltenCoreKit
{
    enum KitSpell : std::uint32_t
    {
        SPELL_BRAND_KINDLING_MARK       = 224820,   // Kress: the 4 s mark on a player
        SPELL_BRAND_KINDLING_BURN       = 224821,   // Kress: the pool, 25% a second (resolve copy, Fire)
        SPELL_POOL_LOOK                 = 224822,   // shared: a burning pool on a stalker (Flame Zone 6 yd)
        SPELL_BRAND_CURSE               = 224823,   // Mohn: Gehennas' Curse, carried (-10% healing a stack, curse)
        SPELL_FIRESWORN_RISE            = 224824,   // shared: a Firesworn rises
        SPELL_FIRESWORN_CHANNEL         = 224825,   // shared: it touched its goal, the look of the channel
        SPELL_FIRESWORN_KNEEL           = 224826,   // shared: killed first, it kneels
        SPELL_BRAND_FIRESWORN_BURST     = 224827,   // Blaz: 60% or 40% within 15 yd (resolve copy, Fire)
        SPELL_BRAND_FIRESWORN_MARK      = 224828,   // Blaz: the ring under the player it marches on
        SPELL_BRAND_BOMB                = 224829,   // Zeth: the Living Bomb aura (its own id, rule 12)
        SPELL_BRAND_BOMB_BLAST          = 224830,   // Zeth: 60% within 15 yd (resolve copy, Fire)
        SPELL_BRAND_BOMB_SELF           = 224831,   // Zeth: 30% to the carrier (resolve copy, Fire)
        SPELL_BRAND_GATE_MARK           = 224832,   // Mazj: marked 4 s ahead (hard mode phase only)
        SPELL_BRAND_GATE_BURST          = 224833,   // Mazj: 40% within 10 yd of a portal (resolve copy, Arcane)
        SPELL_BRAND_SPEAR_HIT           = 224834,   // Koro: 40% within 8 yd (resolve copy, Fire)
        SPELL_BRAND_STANDARD_BURN       = 224835,   // Koro: 10% every 2 s within 10 yd (resolve copy, Fire)
        SPELL_BRAND_INSPIRE             = 224836,   // Koro: an enemy near a standard
        SPELL_BRAND_SPEAR_PULL          = 224837,   // Koro: a player's 2 s cast at the standard (spell click)
        SPELL_BRAND_SPEAR_PULL_HIT      = 224838,   // Koro: 30% to the puller (resolve copy, Fire)
        SPELL_SPEAR_FLIGHT              = 224839,   // shared: the spear's flight (missile look)
        SPELL_BRAND_PIERCED             = 224840,   // Koro: +10% damage taken for 10 s
        SPELL_BRAND_CHAIN_BOND          = 224841,   // Theri: on both ends, 10 s
        SPELL_BRAND_CHAIN_HIT           = 224842,   // Theri: 40% to whoever crosses it (resolve copy, Fire)
        SPELL_CHAIN_LOOK                = 224843,   // shared: the burning chain, a channel from unit to unit
        SPELL_CHAIN_LOOK_COLD           = 224844,   // shared: the same chain while it burns nobody: slack, or warning
    };
    constexpr std::uint32_t kKitSpellFirst = 224820;
    constexpr std::uint32_t kKitSpellLast = 224844;

    enum KitNpc : std::uint32_t
    {
        NPC_KIT_STALKER                 = 302254,   // shared: invisible, not selectable (pool looks, chain ends)
        NPC_BRAND_FIRESWORN             = 302255,   // Blaz: the marching Firesworn
        NPC_BRAND_STANDARD              = 302256,   // Koro: the standing spear
        NPC_PACK_OWNER                  = 302257,   // the trash pack's invisible owner (Trash.h)
        NPC_BRAND_PORTAL                = 302258,   // Mazj: one portal of the pair
    };
    constexpr std::uint32_t kKitNpcFirst = 302254;
    constexpr std::uint32_t kKitNpcLast = 302258;

    // The minted portal displays (V: _visuals.py BRAND_CDI_MAZJ_PORTAL_BLUE / _GOLD). Never 3591-3595: those are
    // effect ids, and as creature displays they are humans and dwarves.
    constexpr std::uint32_t kDisplayPortalBlue = 90501;
    constexpr std::uint32_t kDisplayPortalGold = 90502;
    constexpr float kBrandPortalScale = 0.3f;

    enum KitTag : std::uint32_t
    {
        TAG_BRAND_KRESS_MARK            = 1600,
        TAG_BRAND_KRESS_POOL            = 1601,
        TAG_BRAND_BLAZ_FLEE             = 1602,
        TAG_BRAND_BLAZ_BURST            = 1603,
        TAG_BRAND_ZETH                  = 1604,
        TAG_BRAND_MAZJ                  = 1605,
        TAG_BRAND_KORO_SPEAR            = 1606,
        TAG_BRAND_KORO_BURN             = 1607,
        TAG_BRAND_KORO_PULL             = 1608,
        TAG_BRAND_THERI_CHAIN           = 1609,
        TAG_BRAND_THERI_PAIR            = 1610,
    };
    constexpr std::uint32_t kKitTagFirst = 1600;
    constexpr std::uint32_t kKitTagLast = 1610;

    // Script names (the DT rows bind them; Brands.cpp, MoltenCoreKit.cpp and Trash.cpp register them).
    inline constexpr char kFireswornScript[] = "npc_mcore_brand_firesworn";
    inline constexpr char kPackOwnerScript[] = "npc_mcore_pack_owner";
    inline constexpr char kBurnableCurseScript[] = "spell_mcore_burnable_curse";
}

#endif
