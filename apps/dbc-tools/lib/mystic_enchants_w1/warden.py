"""
Classless enchants W1, Warden of Demonreach: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Warden of Demonreach). The spells are
`source/world/mystic_enchants_warden.py`, the server side `src/server/game/Entities/Player/EnchantWarden.h` and
`src/server/scripts/Custom/custom_enchant_warden.cpp`.

Spells 226440-226459 (`reservations.mystic_enchants_2`).

Arctis and Fuego are new spells and count as no other spell (no `original`). They have spell family 0, so no mage
family row reaches them (Ignite, Master of Elements, Blazing Speed, Hot Streak's -44445; census-w1 CENSUS-W1-A
section 6). The two empower buffs carry spell modifiers on a free mage class bit (SpellClassMask_3 0x40000000, which no
stock or live spell holds), and `custom_enchant_warden.cpp` points each at its own spell only.
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, taught_spell

ENCHANT_WARDEN = 13
SPELL_WARDEN_AURA = 226440
SPELL_ARCTIS = 226441               # taught: the Frost bolt
SPELL_FUEGO = 226442                # taught: the Fire bolt
SPELL_EMPOWERED_ARCTIS = 226443     # the buff Fuego grants: raises the next Arctis
SPELL_EMPOWERED_FUEGO = 226444      # the buff Arctis grants: raises the next Fuego
ITEM_SCROLL_WARDEN = 79211

MAGE = 8

# The two bolts [start]: 2 sec cast, 10 sec own cooldown, 100 potency at once and 50 over 6 sec (3 ticks).
CAST_MS = 2000
COOLDOWN_MS = 10000
DIRECT_POTENCY = 100.0
DOT_POTENCY = 50.0                  # in total, over the DoT
DOT_DURATION_S = 6
DOT_TICK_S = 2
MANA_COST_PCT = 10                  # of base mana; a default (the spec names none)
RANGE_YARDS = 35.0
SPELL_LEVEL = 1                     # usable, and scaled, from level 1: the enchant needs nothing

# The empower [start]: 15 sec, 25% more damage, 10% more critical strike chance, half the mana.
EMPOWER_DURATION_S = 15
EMPOWER_DAMAGE_PCT = 25
EMPOWER_CRIT_PCT = 10
EMPOWER_COST_PCT = 50

# The free mage class bit the empower modifiers sit on (SpellClassMask_3): no stock or live spell of family 3 holds it.
FAMILY_MAGE = 3
EMPOWER_MASK_3 = 0x40000000

TEXTURE = 'Interface\\Icons\\Ability_Mage_FrostFireBolt'

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_WARDEN, name='Warden of Demonreach', item=ITEM_SCROLL_WARDEN,
        aura=SPELL_WARDEN_AURA, icon=TEXTURE,
        clauses=(
            Clause('Teaches you Arctis, a Frost bolt, and Fuego, a Fire bolt. Casting either one empowers the other '
                   f'for {EMPOWER_DURATION_S} sec: {EMPOWER_DAMAGE_PCT}% more damage, {EMPOWER_CRIT_PCT}% more '
                   'critical strike chance and half the mana cost. They count as no other spell.'),
            Clause('You cannot gain Heating Up or Hot Streak, from any source. Any you hold when this enchant comes '
                   'on are removed.'),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_WARDEN, SPELL_ARCTIS, MAGE),
    taught_spell(ENCHANT_WARDEN, SPELL_FUEGO, MAGE),
)
