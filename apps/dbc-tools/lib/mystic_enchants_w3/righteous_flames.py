"""
Classless enchants W3, Righteous Flames: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Righteous Flames). The spells are
`source/world/mystic_enchants_righteous_flames.py`, the server side
`src/server/game/Entities/Player/EnchantRighteousFlames.h` and
`src/server/scripts/Custom/custom_enchant_righteous_flames.cpp`.

Spells 226800-226819 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_RIGHTEOUS_FLAMES = 42
SPELL_RIGHTEOUS_FLAMES_AURA = 226800    # the slotted enchant; its proc row is every finished spell cast
SPELL_RIGHTEOUS_FLAMES_BUFF = 226801    # the visible stacks
SPELL_RIGHTEOUS_BLAZE = 226802          # the spend: Fire + Holy damage to the target and enemies near it
ITEM_SCROLL_RIGHTEOUS_FLAMES = 79229

# The player spells the enchant names (first ranks).
HOLY_FIRE = 14914               # Holy Fire
FIREBALL = 133                  # Fireball (Mage)
PYROBLAST = 11366               # Pyroblast (Mage)
FLAMESTRIKE = 2120              # Flamestrike (Mage)
SCORCH = 2948                   # Scorch (Mage)
IMMOLATE = 348                  # Immolate (Warlock)
INCINERATE = 29722              # Incinerate (Warlock)
SOUL_FIRE = 6353                # Soul Fire (Warlock)
SEARING_PAIN = 5676             # Searing Pain (Warlock)
CHAOS_BOLT = 50796              # Chaos Bolt (Warlock, Fire + Shadow)
HAND_OF_GULDAN = 200820         # Hand of Gul'dan (Warlock, Shadow + Fire)
RAIN_OF_FIRE = 5740             # Rain of Fire (Warlock): a 2 sec cast in this fork, not a channel
FUEGO = 226442                  # Fuego (Warden of Demonreach's taught Fire bolt; family 0, a 2 sec cast)

# The requirement's OR group: the mage and warlock Fire spells with a cast time. The server's rule is
# EnchantRighteousFlames.h IsFireBuilder (Fire school, a base cast time, not a channel, a mage or warlock spell or
# Fuego); this list only decides when the clause is usable.
FIRE_SPELLS = (FIREBALL, PYROBLAST, FLAMESTRIKE, SCORCH, IMMOLATE, INCINERATE, SOUL_FIRE, SEARING_PAIN, CHAOS_BOLT,
               HAND_OF_GULDAN, RAIN_OF_FIRE, FUEGO)

# The numbers (CASTER-MAPPING section 4; [start] where marked).
EXTEND_S = 1                    # added to the caster's Holy Fire on the target, per Fire cast; no cap (STAGE-W3)
MAX_STACKS = 5
STACK_DURATION_S = 15
BLAZE_POTENCY = 80              # [start] percent of spell power, Fire + Holy
BLAZE_RADIUS = 8                # default: the spec names no radius
BLAZE_EXTRA_TARGETS = 5         # besides the target

SPELL_LEVEL_HOLY_FIRE = 20      # Holy Fire 14914's; the potency curve starts there

# SpellIcon.dbc ids and texture paths (stock icons).
ICON, TEXTURE = 205, 'Interface\\Icons\\Spell_Holy_RighteousFury'
ICON_HOLY_FIRE = 156            # Spell_Holy_SearingLight, Holy Fire's own

RIGHTEOUS_FLAMES_TEXT = (
    f'Your mage and warlock Fire spells with a cast time add {EXTEND_S} sec to your Holy Fire on their target and '
    f'grant Righteous Flames, stacking up to {MAX_STACKS} times for {STACK_DURATION_S} sec, also when a proc made '
    f'them instant. Holy Fire cast at {MAX_STACKS} stacks spends them to deal Fire and Holy damage to its target and '
    f'up to {BLAZE_EXTRA_TARGETS} enemies within {BLAZE_RADIUS} yards of it. Holy Fire cannot be cast in Shadowform.'
)

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_RIGHTEOUS_FLAMES, name='Righteous Flames', item=ITEM_SCROLL_RIGHTEOUS_FLAMES,
        aura=SPELL_RIGHTEOUS_FLAMES_AURA, icon=TEXTURE,
        clauses=(
            Clause(RIGHTEOUS_FLAMES_TEXT, all_of(HOLY_FIRE, any_of(*FIRE_SPELLS))),
        ),
    ),
)

# The enchant adds no spell the player learns, and none that counts as another.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
