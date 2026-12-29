"""
Classless enchants W9, Seed of Life: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Seed of Life (Restoration Druid);
the binding version is WP5 of the W9 handoff, `classless-fusions.STAGE-W9-HANDOFF.md`). The spells are
`source/world/mystic_enchants_seed_of_life.py`, the server side `src/server/game/Entities/Player/EnchantSeedOfLife.h`
and `src/server/scripts/Custom/custom_enchant_seed_of_life.cpp`.

Spells 227960-227979 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_SEED_OF_LIFE = 88
SPELL_SEED_OF_LIFE_AURA = 227960    # EFFECT_0 Bloom's percent per seed, EFFECT_1 the seconds a seed takes off Bloom
SPELL_SEED_OF_LIFE_HOT = 227961     # the seed on an ally, put there by scripts (MysticEnchants::NatureHeal::ApplyHot)
ITEM_SCROLL_SEED_OF_LIFE = 79301

# The player spells the enchant names (first ranks).
REJUVENATION = 774  # Rejuvenation
REGROWTH = 8936  # Regrowth
BLOOM = 200560  # Bloom, a talent
BLOOM_JUMP = 200561  # Bloom's jumps, never known

# The numbers (WP5 of the handoff; [start] where marked).
SEED_POTENCY = 1.5              # [start] percent of spell power per tick and stack
SEED_TICK_S = 3                 # [start]
SEED_DURATION_S = 12
SEED_STACKS = 8
SEED_SPELL_LEVEL = 4            # Rejuvenation's: the potency scales from there
BLOOM_PCT_PER_SEED = 10         # [start]
BLOOM_CUT_S_PER_SEED = 1        # user ruling 2026-12-29, no cap

ICON, TEXTURE = 2860, 'Interface\\Icons\\Ability_Druid_GiftoftheEarthmother'


def plant_text(heal: str) -> str:
    return (f'Each time your Rejuvenation or Regrowth heals over time, it plants a Seed of Life on that ally. The seed '
            f'heals {heal}every {SEED_TICK_S} sec for {SEED_DURATION_S} sec and stacks up to {SEED_STACKS} times.')


def bloom_text(pct: object, seconds: object) -> str:
    return (f'Bloom can also be cast on, and jump to, allies with your Seed of Life. It heals each target for {pct}% '
            f'more per seed and consumes the seeds. Each seed consumed takes {seconds} sec off Bloom\'s cooldown.')


# EnchantSeedOfLife.h counts on the order of the clauses. Germination is Proliferation's second Rejuvenation.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_SEED_OF_LIFE, name='Seed of Life', item=ITEM_SCROLL_SEED_OF_LIFE,
        aura=SPELL_SEED_OF_LIFE_AURA, icon=TEXTURE,
        clauses=(
            Clause(plant_text(''), all_of(any_of(REJUVENATION, REGROWTH))),
            Clause(bloom_text(BLOOM_PCT_PER_SEED, BLOOM_CUT_S_PER_SEED), all_of(BLOOM)),
        ),
    ),
)

# The spells the enchant adds: none is taught, and the seed counts as no other spell.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
