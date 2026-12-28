"""
Classless enchants W6, Spell Shredder: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 6, Spell Shredder). The spells are
`source/world/mystic_enchants_spell_shredder.py`, the server side
`src/server/game/Entities/Player/EnchantSpellShredder.h` and
`src/server/scripts/Custom/custom_enchant_spell_shredder.cpp`.

Spells 227430-227449 (`reservations.mystic_enchants_2`).

A Fireball, Frostbolt or Lightning Bolt cast (or one of a spell that counts as it, `MysticEnchants::OriginalOf`: Water
Bolt, Energy Bolt) gives the Shredder of its element for 20 sec; all three can be up. Mortal Strike then also deals a
30% attack power hit (plus a quarter of that on spell power, decision 2) of each active element: the shared magic hit
off a melee strike (`mystic_enchants_kit.strike_hit`: family 0, no Mortal Strike or Rend bit, no bleed mechanic).
Triggered casts (Lightning Overload's copies 202591-202593) give none; Mirror Image's copies are the images' casts.
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_SPELL_SHREDDER = 69
SPELL_SPELL_SHREDDER_AURA = 227430  # the enchant; its CAST-phase spell_proc row grants the Shredders
SPELL_FIRE_SHREDDER = 227431        # the buff Fireball gives
SPELL_FROST_SHREDDER = 227432       # the buff Frostbolt gives
SPELL_NATURE_SHREDDER = 227433      # the buff Lightning Bolt gives
SPELL_FIRE_SHRED = 227434           # Mortal Strike's Fire hit (a strike_hit helper)
SPELL_FROST_SHRED = 227435          # Mortal Strike's Frost hit
SPELL_NATURE_SHRED = 227436         # Mortal Strike's Nature hit
ITEM_SCROLL_SPELL_SHREDDER = 79267

# The player spells the enchant names (first ranks).
MORTAL_STRIKE = 12294  # Mortal Strike (Arms row 2)
FIREBALL = 133         # Fireball
FROSTBOLT = 116        # Frostbolt
LIGHTNING_BOLT = 403   # Lightning Bolt

# The spec's numbers ([start] where marked).
SHREDDER_DURATION_S = 20        # [start]
SHRED_AP_POTENCY = 30.0         # [start] attack power; the kit adds a quarter of it (7.5) on spell power
SPELL_LEVEL = 20                # Mortal Strike's level (the potency anchor)

# SpellIcon.dbc ids and texture paths (stock icons).
ICON_ENCHANT, TEXTURE = 564, 'Interface\\Icons\\Ability_Warrior_SavageBlow'    # Mortal Strike's
ICON_FIRE = 185                 # Spell_Fire_FlameBolt (Fireball's)
ICON_FROST = 188                # Spell_Frost_FrostBolt02 (Frostbolt's)
ICON_NATURE = 62                # Spell_Nature_Lightning (Lightning Bolt's)

# SpellVisual ids of stock instant spells (no missile), for the three hits.
VISUAL_FIRE = 143               # Fire Blast 2136's
VISUAL_FROST = 144              # Frost Shock 8056's
VISUAL_NATURE = 3444            # Earth Shock 8042's

# Each element: (the bolt, its buff, its hit, the element, the buff icon, the hit visual).
ELEMENTS = (
    (FIREBALL, SPELL_FIRE_SHREDDER, SPELL_FIRE_SHRED, 'Fire', ICON_FIRE, VISUAL_FIRE),
    (FROSTBOLT, SPELL_FROST_SHREDDER, SPELL_FROST_SHRED, 'Frost', ICON_FROST, VISUAL_FROST),
    (LIGHTNING_BOLT, SPELL_NATURE_SHREDDER, SPELL_NATURE_SHRED, 'Nature', ICON_NATURE, VISUAL_NATURE),
)

CLAUSE_TEXT = (
    f'Your Fireball, Frostbolt and Lightning Bolt casts each grant a Spell Shredder of their element for '
    f'{SHREDDER_DURATION_S} sec: Fire, Frost or Nature. All three can be up at once. Your Mortal Strike also deals '
    f'damage of each active element, based on your attack power and spell power, a critical strike when Mortal Strike '
    f'was one. Spells that count as a bolt grant its Shredder too; triggered copies, such as Lightning Overload, do '
    f'not.'
)

# The key ability goes first in `all_of`. One clause: the Shredders do nothing without Mortal Strike, and each bolt
# gives only its own element, so one bolt is enough.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_SPELL_SHREDDER, name='Spell Shredder', item=ITEM_SCROLL_SPELL_SHREDDER,
        aura=SPELL_SPELL_SHREDDER_AURA, icon=TEXTURE,
        clauses=(
            Clause(CLAUSE_TEXT, all_of(MORTAL_STRIKE, any_of(FIREBALL, FROSTBOLT, LIGHTNING_BOLT))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
# Nothing is taught, and the hits count as nothing.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
