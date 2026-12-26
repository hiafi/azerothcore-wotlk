"""
Classless enchants W3, Forked Bolt (the Lightning Bolt amplifier; working name): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3c (Lightning Bolt)). The spells are
`source/world/mystic_enchants_amp_lightning_bolt.py`, the server side
`src/server/game/Entities/Player/EnchantAmpLightningBolt.h` and
`src/server/scripts/Custom/custom_enchant_amp_lightning_bolt.cpp`.

Spells 227010-227019 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of, enchant_on

ENCHANT_AMP_LIGHTNING_BOLT = 47
SPELL_AMP_LIGHTNING_BOLT_AURA = 227010
SPELL_FORK = 227011                 # the copy: Nature, family 0, suppresses the caster's procs, not a helper of 403
ITEM_SCROLL_AMP_LIGHTNING_BOLT = 79245

# The player spells the enchant names (first ranks).
LIGHTNING_BOLT = 403            # Lightning Bolt
# Elemental Destruction (W3 WP4) teaches Energy Bolt, a twin of Lightning Bolt, while it is on: a player who has it
# but not Lightning Bolt can use the clause too (Prophet of Wrath's `enchant_on(ENCHANT_ARUGAL)` precedent).
ENCHANT_ELEMENTAL_DESTRUCTION = 41

# Lightning Bolt 403's EFFECT_0 sp_potency (source/classes/shaman/shaman_spells.py); a test keeps the two equal.
LIGHTNING_BOLT_SP_POTENCY = 69.678
COPY_PCT = 30                   # [start]
FORK_POTENCY = round(LIGHTNING_BOLT_SP_POTENCY * COPY_PCT / 100, 4)    # fallback and tooltip only
FORK_RADIUS = 8                 # yards around Lightning Bolt's target

ICON, TEXTURE = 165, 'Interface\\Icons\\Spell_Nature_ChainLightning'  # Chain Lightning's icon

FORKED_BOLT_TEXT = (
    f'Your Lightning Bolt also forks to the nearest other enemy within {FORK_RADIUS} yards of its target, dealing '
    f'{COPY_PCT}% of the bolt\'s damage as Nature damage. The fork does not overload and does not count as a '
    'Lightning Bolt. Counts for Energy Bolt.')

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_AMP_LIGHTNING_BOLT, name='Forked Bolt', item=ITEM_SCROLL_AMP_LIGHTNING_BOLT,
        aura=SPELL_AMP_LIGHTNING_BOLT_AURA, icon=TEXTURE,
        clauses=(
            Clause(FORKED_BOLT_TEXT, all_of(any_of(LIGHTNING_BOLT, enchant_on(ENCHANT_ELEMENTAL_DESTRUCTION)))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
# The fork is deliberately not a helper of Lightning Bolt: OriginalOf(227011) must never be 403, or every site keyed on
# Lightning Bolt (Lightning Overload, Arcane Thunder, Douse, Energy Bolt's combo point, this enchant) would count it.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
