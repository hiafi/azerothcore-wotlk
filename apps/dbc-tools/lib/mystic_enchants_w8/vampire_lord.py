"""
Classless enchants W8, Vampire Lord: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Vampire Lord (Shadow casters x
Holy Paladin)). The spells are `source/world/mystic_enchants_vampire_lord.py`, the server side
`src/server/game/Entities/Player/EnchantVampireLord.h` and
`src/server/scripts/Custom/custom_enchant_vampire_lord.cpp`.

Spells 227820-227839 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of, taught_spell

ENCHANT_VAMPIRE_LORD = 81
SPELL_VAMPIRE_LORD_AURA = 227820
SPELL_VAMPIRE_LORD_HEAL = 227821    # names the leech in the combat log, never cast
SPELL_BEACON_OF_SHADOW = 227822     # taught: the buff on one ally
SPELL_BEACON_OF_SHADOW_HEAL = 227823    # names the Beacon's heal in the combat log, never cast
ITEM_SCROLL_VAMPIRE_LORD = 79294

WARLOCK = 9                         # the class tab of Beacon of Shadow: Shadow Bolt's

# The player spells the enchant names (first ranks). The buttons, not the helpers that deal the damage (58381, 47632).
SHADOW_BOLT = 686
MIND_BLAST = 8092
SHADOW_WORD_PAIN = 589
MIND_FLAY = 15407
CORRUPTION = 172
DRAIN_LIFE = 689
HAUNT = 48181
SHADOWBURN = 17877
CHAOS_BOLT = 50796
DEATH_COIL = 47541                  # the death knight's
# What the leech asks for. Any single-target Shadow spell heals; these are the ones a Shadow build starts from, short
# enough for the "Requires:" line of the Mystic tab.
SHADOW_SPELLS = (SHADOW_BOLT, MIND_BLAST, SHADOW_WORD_PAIN, MIND_FLAY, CORRUPTION, DRAIN_LIFE, HAUNT, SHADOWBURN,
                 CHAOS_BOLT, DEATH_COIL)

# The numbers ([start]: TANK-HEALER-MAPPING section 4). The percents are the enchant aura's EFFECT_0 to EFFECT_2; the
# ally count and the ranges are EnchantVampireLord.h's.
LEECH_PCT = 25                      # percent of a direct hit each ally is healed for
LEECH_PERIODIC_PCT = 5              # the same for damage over time and channels
BEACON_PCT = 60                     # percent of Shadow Bolt's damage the Beacon is healed for
LEECH_ALLIES = 4                    # besides the player
LEECH_RANGE_YARDS = 30
BEACON_RANGE_YARDS = 40
BEACON_HEAL_RANGE_YARDS = 60        # Beacon of Light's
BEACON_DURATION_MS = 60000
BEACON_MANA_PCT = 35                # Beacon of Light's

ICON, TEXTURE = 147, 'Interface\\Icons\\Spell_Shadow_VampiricAura'
ICON_BEACON = 3222                  # Spell_Shadow_FelMending
VISUAL_BEACON = 7380                # Shadow Mend 33246's: a shadow cast and its impact on the ally


def leech_text(percent: str, periodic: str) -> str:
    return (f'Your single-target Shadow spell damage heals you and up to {LEECH_ALLIES} injured allies within '
            f'{LEECH_RANGE_YARDS} yards of you, lowest health first, for {percent}% of the damage each. Damage over '
            f'time and channeled spells heal for {periodic}% instead.')


def beacon_text(percent: str) -> str:
    return (f'your Shadow Bolt damage also heals the Beacon for {percent}% of the damage while it is within '
            f'{BEACON_HEAL_RANGE_YARDS} yards of you.')


# The key ability goes first. Each clause works alone.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_VAMPIRE_LORD, name='Vampire Lord', item=ITEM_SCROLL_VAMPIRE_LORD,
        aura=SPELL_VAMPIRE_LORD_AURA, icon=TEXTURE,
        clauses=(
            Clause(leech_text(str(LEECH_PCT), str(LEECH_PERIODIC_PCT)), all_of(any_of(*SHADOW_SPELLS))),
            Clause(f'Teaches you Beacon of Shadow: marks one ally, not yourself, for {BEACON_DURATION_MS // 1000} sec; '
                   f'{beacon_text(str(BEACON_PCT))}', all_of(SHADOW_BOLT)),
        ),
    ),
)

# The Beacon is its own spell, not a Beacon of Light.
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_VAMPIRE_LORD, SPELL_BEACON_OF_SHADOW, WARLOCK),
)
