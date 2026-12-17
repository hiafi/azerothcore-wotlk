"""
Class Advancement UI H4: the enchants of the Mystic tab, with Evoker as the only pilot
(`.agents/plans/classless-ui/h4-census/H4-BUILD-SPEC.md`; rulings 180B-197A, open decisions 198-207 built as option
A). Pure data, the one table every copy comes from:

- `source/world/mystic_enchants.py` declares the spells (the enchant aura, the stacking buffs, the scroll's use);
- `write_mystic_enchants.py` writes the client table `MysticEnchantData.lua` (patch-X) and the pending world SQL
  `rev_classless_ui_h4_enchants.sql`: the world tables `mystic_enchant` / `mystic_enchant_clause` the server loads at
  startup (`MysticEnchants::LoadDefinitions`) and the scroll's hand-written `item_template` row;
- `source/items.csv` holds the scroll's Item.dbc / item_dbc row (checked against SCROLLS by
  `lib/test_mystic_enchants.py`);
- the core names the same ids in `src/server/game/Entities/Player/MysticEnchants.h` (checked by the same test).

A clause needs any rank of any spell its `requires` names (the first rank). The server computes the usable clause mask
from the same rows (190A: each clause works alone when its requirement is owned), the client colors an unusable
clause red (197A).
"""

from __future__ import annotations

from dataclasses import dataclass

# Spells (ids.yaml reservation mystic_enchants, 222220-222239; MysticEnchants.h MysticEnchantSpells).
SPELL_EVOKER_AURA = 222220
SPELL_EVOKER_CRIT = 222221
SPELL_EVOKER_HASTE = 222222
SPELL_MYSTIC_SCROLL = 222223

# Items (the same reservation, 70930-70939).
ITEM_SCROLL_EVOKER = 70930

# Enchant ids (the library, the slots and the CMYS protocol; MysticEnchants.h Enchant).
ENCHANT_EVOKER = 1

# The talents Evoker names (first ranks).
MISSILE_BARRAGE = 44404
BRAIN_FREEZE = 44546

# Evoker's numbers (186A, H4 ruling 198B ruled 15%; 185B, 187A; 191: first pass, tuned later in sims). Round visible numbers.
EVOKER_PROC_BONUS_PCT = 15
EVOKER_STACK_PCT = 2
EVOKER_STACK_DURATION_S = 15
EVOKER_MAX_STACKS = 5

ICON_MISSILE_BARRAGE = 3261     # SpellIcon.dbc Interface\Icons\Ability_Mage_MissileBarrage
ICON_BRAIN_FREEZE = 2938        # Interface\Icons\Ability_Mage_BrainFreeze
TEXTURE_MISSILE_BARRAGE = 'Interface\\Icons\\Ability_Mage_MissileBarrage'


@dataclass(frozen=True)
class Clause:
    text: str
    requires: tuple[int, ...]   # first-rank spells: any rank of any one of them makes the clause usable


@dataclass(frozen=True)
class Enchant:
    id: int
    name: str
    item: int
    aura: int
    icon: str                   # the client's texture path
    clauses: tuple[Clause, ...]


ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_EVOKER, name='Evoker', item=ITEM_SCROLL_EVOKER, aura=SPELL_EVOKER_AURA,
        icon=TEXTURE_MISSILE_BARRAGE,
        clauses=(
            # 184B, 186A (H4 ruling 198B ruled 15%): multiplies like Proc Chance; each half works for the talent owned.
            Clause(f'Increases the chance to trigger Missile Barrage and Brain Freeze by {EVOKER_PROC_BONUS_PCT}%.',
                   (MISSILE_BARRAGE, BRAIN_FREEZE)),
            # H4 ruling 199A (Fireball only), 200A (all crit).
            Clause(f'Fireball cast with Brain Freeze grants {EVOKER_STACK_PCT}% critical strike chance for '
                   f'{EVOKER_STACK_DURATION_S} sec, stacking up to {EVOKER_MAX_STACKS} times.', (BRAIN_FREEZE,)),
            # 188A: all haste.
            Clause(f'Arcane Missiles cast with Missile Barrage grants {EVOKER_STACK_PCT}% haste for '
                   f'{EVOKER_STACK_DURATION_S} sec, stacking up to {EVOKER_MAX_STACKS} times.', (MISSILE_BARRAGE,)),
        ),
    ),
)

# The scrolls (194A, H4 ruling 203A): epic, Bind on Pickup, used up on use, sold to a vendor when the account already
# knows the enchant. The class, subclass, material and display are a stock scroll's (Scroll of Agility IV 10309:
# class 0 / 4, material 7, display 3331); InventoryType 0, so it is used from the bags.
SCROLL_SELL_PRICE = 10000       # 1 gold
SCROLLS: tuple[dict, ...] = tuple(
    {
        'entry': enchant.item,
        'enchant': enchant.id,
        'name': f'Mystic Scroll: {enchant.name}',
        'class': 0,             # Consumable
        'subclass': 4,          # Scroll
        'material': 7,          # the stock scrolls'
        'display': 3331,        # the stock Scroll of Agility IV / Spirit IV look
        'inventory_type': 0,    # INVTYPE_NON_EQUIP
        'sheath': 0,
        'quality': 4,           # Epic
        'bonding': 1,           # Bind on Pickup
        'item_level': 60,
        'spell': SPELL_MYSTIC_SCROLL,
        'sell_price': SCROLL_SELL_PRICE,
        'description': f'Teaches the enchant {enchant.name}.',
    }
    for enchant in ENCHANTS
)
