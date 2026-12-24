"""
Classless enchants P1, Harbinger of Pestilence: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.PILOT-MAPPING.md`). The spells are
`source/world/mystic_enchants_harbinger.py`, the server side `src/server/game/Entities/Player/EnchantHarbinger.h` and
`src/server/scripts/Custom/custom_enchant_harbinger.cpp`.

Spells 226340-226359 (`reservations.mystic_enchants_2`; 226200-226219 are shared pieces).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, helper_spell, taught_spell

ENCHANT_HARBINGER = 8
SPELL_HARBINGER_AURA = 226340
SPELL_PLAGUE = 226341               # taught: Insect Swarm as Shadow and Nature damage
SPELL_PLAGUE_COPY = 226342          # Swarming Rot's spread copy of Plague
SPELL_HARBINGER_STACK = 226343      # the visible buff
SPELL_BILE_BURST = 226344
SPELL_BILE_SWARM = 226345           # the damage over time effect the burst leaves on Haunt's target
# Never cast: single-school twins the core reads damage modifiers through (EnchantHarbinger.cpp). The Nature twin of
# Plague is Insect Swarm itself.
SPELL_PLAGUE_SHADOW_PROBE = 226346
SPELL_BILE_SHADOW_PROBE = 226347
SPELL_BILE_NATURE_PROBE = 226348

ITEM_SCROLL_HARBINGER = 79206
GROUP_SWARM = 1320                  # spell_group: Insect Swarm, Plague and their copies share one place per caster

INSECT_SWARM = 5570
INSECT_SWARM_COPY = 200352
WRATH = 5176
HAUNT = 48181
DRUID = 11

# Insect Swarm's damage per tick: test_mystic_enchants_harbinger.py fails when Insect Swarm is retuned alone.
PLAGUE_TICK_POTENCY = 5.53371
MAX_STACKS = 5                      # [start]
STACK_DURATION_S = 15
BURST_POTENCY_PER_STACK = 20.0      # [start]
BURST_RADIUS = 8.0
BURST_NEARBY = 5
SWARM_POTENCY = 60.0                # [start] in total
SWARM_DURATION_S = 6
SWARM_TICK_S = 2

TEXTURE = 'Interface\\Icons\\Spell_Shadow_PlagueCloud'

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_HARBINGER, name='Harbinger of Pestilence', item=ITEM_SCROLL_HARBINGER,
        aura=SPELL_HARBINGER_AURA, icon=TEXTURE,
        clauses=(
            Clause('Teaches you Plague: Insect Swarm as Shadow and Nature damage, with the better of your Shadow and '
                   'Nature damage bonuses. Counts as Insect Swarm, and an enemy holds only one of the two from you. '
                   "Haunt's damage bonus applies to it."),
            Clause(f'Haunt grants Harbinger of Pestilence for {STACK_DURATION_S} sec, stacking up to {MAX_STACKS} '
                   'times. Haunt cast while you hold any stack sets off a burst of bile that hits the target and up '
                   f'to {BURST_NEARBY} enemies near it, harder with every stack, and leaves a swarm on the target for '
                   f'{SWARM_DURATION_S} sec. The stacks are not spent.', all_of(HAUNT)),
            Clause('Wrath also grants Harbinger of Pestilence.', all_of(HAUNT, WRATH)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_HARBINGER, SPELL_PLAGUE, DRUID, original=INSECT_SWARM),
    helper_spell(ENCHANT_HARBINGER, SPELL_PLAGUE_COPY, INSECT_SWARM_COPY),
)
