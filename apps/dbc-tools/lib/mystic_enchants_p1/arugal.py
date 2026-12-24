"""
Classless enchants P1, Disciple of Arugal: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.PILOT-MAPPING.md`). The spells are
`source/world/mystic_enchants_arugal.py`, the server side `src/server/game/Entities/Player/EnchantArugal.h` and
`src/server/scripts/Custom/custom_enchant_arugal.cpp`.

Spells 226320-226339 (`reservations.mystic_enchants_2`; 226200-226219 are shared pieces).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of, helper_spell, taught_spell

ENCHANT_ARUGAL = 7
SPELL_ARUGAL_AURA = 226320          # EFFECT_0: the percent more damage of a tick that spends a Taint
SPELL_SHADOW_MISSILES = 226321      # the channel
SPELL_SHADOW_MISSILE = 226322       # the damage of one missile
SPELL_ARUGAL_BARRAGE_AURA = 226323  # clause 2's own aura: Shadow Bolt rolls Missile Barrage
SPELL_TAINT = 226324
ITEM_SCROLL_ARUGAL = 79205

ARCANE_MISSILES = 5143
ARCANE_MISSILE = 7268
MISSILE_BARRAGE_TALENT = 44404
SHADOW_BOLT = 686
UNSTABLE_AFFLICTION = 30108
BANE_OF_AGONY = 980
BANE_OF_DOOM = 200825
TAINT_SPENDERS = (UNSTABLE_AFFLICTION, BANE_OF_AGONY, BANE_OF_DOOM)
MAGE = 8

MISSILE_POTENCY = 37.0              # [start]
TAINT_MAX_STACKS = 10
TAINT_TICK_PCT = 20                 # [start]
TAINT_DURATION_S = 20

ICON, TEXTURE = 1978, 'Interface\\Icons\\Spell_Shadow_PainfulAfflictions'

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_ARUGAL, name='Disciple of Arugal', item=ITEM_SCROLL_ARUGAL,
        aura=SPELL_ARUGAL_AURA, icon=TEXTURE,
        clauses=(
            Clause('Teaches you Shadow Missiles: Arcane Missiles that deal Shadow damage. Counts as Arcane Missiles, '
                   'so Missile Barrage and Clearcasting empower it.'),
            Clause('Shadow Bolt can trigger Missile Barrage, at the full chance your talent gives Arcane Blast.',
                   all_of(SHADOW_BOLT, MISSILE_BARRAGE_TALENT), aura=SPELL_ARUGAL_BARRAGE_AURA),
            Clause('Each Shadow Bolt and Shadow Missile hit adds a Taint to the target, stacking up to '
                   f'{TAINT_MAX_STACKS} times. Each tick of your Unstable Affliction, Bane of Agony or Bane of Doom '
                   f'spends a Taint and deals {TAINT_TICK_PCT}% more damage.', all_of(any_of(*TAINT_SPENDERS))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_ARUGAL, SPELL_SHADOW_MISSILES, MAGE, original=ARCANE_MISSILES),
    helper_spell(ENCHANT_ARUGAL, SPELL_SHADOW_MISSILE, ARCANE_MISSILE),
)
