"""
Classless enchants W2, Splintering Ice (the Ice Lance amplifier; working name): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3b (Ice Lance)). The spells are
`source/world/mystic_enchants_amp_ice_lance.py`, the server side `src/server/game/Entities/Player/EnchantAmpIceLance.h`
and `src/server/scripts/Custom/custom_enchant_amp_ice_lance.cpp`.

Spells 226980-226989 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_AMP_ICE_LANCE = 36
SPELL_AMP_ICE_LANCE_AURA = 226980
SPELL_SPLINTER = 226981             # the copy: Frost, family 0, never icon 186, suppresses the caster's procs
ITEM_SCROLL_AMP_ICE_LANCE = 79242

# The player spells the enchant names (first ranks).
ICE_LANCE = 30455               # Ice Lance

# Ice Lance 30455's EFFECT_0 sp_potency (source/classes/mage/mage_spells.py); a test keeps the two equal, so a retune of
# Ice Lance shows up here.
ICE_LANCE_SP_POTENCY = 39.3128
COPY_PCT = 50                   # [start]
SPLINTER_POTENCY = round(ICE_LANCE_SP_POTENCY * COPY_PCT / 100, 4)
SPLINTER_RADIUS = 8             # yards around Ice Lance's target

ICON, TEXTURE = 1236, 'Interface\\Icons\\Spell_Frost_IceShard'     # Ice Shards' icon (never 186: triple damage)

SPLINTERING_ICE_TEXT = (
    f'Your Ice Lance also launches a splinter at the nearest other enemy within {SPLINTER_RADIUS} yards of its target, '
    f'dealing {COPY_PCT}% of an Ice Lance as Frost damage, tripled if that enemy is Frozen. The splinter does not use '
    'Fingers of Frost.')

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_AMP_ICE_LANCE, name='Splintering Ice', item=ITEM_SCROLL_AMP_ICE_LANCE,
        aura=SPELL_AMP_ICE_LANCE_AURA, icon=TEXTURE,
        clauses=(
            Clause(SPLINTERING_ICE_TEXT, all_of(ICE_LANCE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
# The splinter is deliberately not a helper of Ice Lance: OriginalOf(226981) must never be 30455, or every enchant keyed
# on Ice Lance (Winter Solstice, Fingers of Death, this one) would count the copy.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
