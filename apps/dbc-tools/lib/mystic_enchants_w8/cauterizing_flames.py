"""
Classless enchants W8, Cauterizing Flames: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Cauterizing Flames (Holy Priest
x Fire Mage)). The spells are `source/world/mystic_enchants_cauterizing_flames.py`, the server side
`src/server/game/Entities/Player/EnchantCauterizingFlames.h` and
`src/server/scripts/Custom/custom_enchant_cauterizing_flames.cpp`.

Spells 227780-227799 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, taught_spell

ENCHANT_CAUTERIZING_FLAMES = 79
SPELL_CAUTERIZING_FLAMES_AURA = 227780
SPELL_CAUTERIZING_FIRE = 227781         # taught: the button, split by target
SPELL_CAUTERIZING_FIRE_DAMAGE = 227782  # what it casts on an enemy
SPELL_CAUTERIZING_FIRE_HEAL = 227783    # what it casts on an ally
SPELL_CAUTERIZING_FLAMES_HEAL = 227784  # names the heals from damage in the combat log, never cast
ITEM_SCROLL_CAUTERIZING_FLAMES = 79292

# The player spells the enchant names (first ranks).
HOLY_FIRE = 14914  # Holy Fire
FIREBALL = 133  # Fireball

PRIEST = 5

# [start] numbers of the mapping.
CAST_MS = 2000
COOLDOWN_MS = 8000
MANA_PCT = 11                   # Holy Fire's and Fireball's
SPELL_LEVEL = 20                # Holy Fire's: the potency scales from there
DAMAGE_POTENCY = 60.0
HEAL_POTENCY = 70.0
OVER_TIME_POTENCY = 30.0        # in total, for the damage and for the heal, at the time basis of the 2 sec cast
OVER_TIME_S = 6
OVER_TIME_TICK_S = 2
HOLY_FIRE_HEAL_PCT = 25         # of the damage, to each ally near you
CAUTERIZING_FIRE_HEAL_PCT = 30  # of the damage, to each ally near the enemy
HEAL_ALLIES = 3
RANGE_NEAR_CASTER, RANGE_NEAR_TARGET = 30, 15   # EnchantAllyHeal.h

ICON, TEXTURE = 937, 'Interface\\Icons\\Spell_Fire_Incinerate'
ICON_CAUTERIZING_FIRE = 183     # Spell_Fire_FireBolt02

# The first clause's heal needs only Holy Fire, the taught spell only Fireball: each works without the other. The order
# is EnchantCauterizingFlames.h's Clauses.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_CAUTERIZING_FLAMES, name='Cauterizing Flames', item=ITEM_SCROLL_CAUTERIZING_FLAMES,
        aura=SPELL_CAUTERIZING_FLAMES_AURA, icon=TEXTURE,
        clauses=(
            Clause(f'Holy Fire damage, at once and over time, heals up to {HEAL_ALLIES} injured allies within '
                   f'{RANGE_NEAR_CASTER} yards of you for {HOLY_FIRE_HEAL_PCT}% of the damage each. You count as one.',
                   all_of(HOLY_FIRE)),
            Clause('Teaches you Cauterizing Fire. On an enemy it deals Holy and Fire damage at once and over '
                   f'{OVER_TIME_S} sec, and that damage heals up to {HEAL_ALLIES} injured allies within '
                   f'{RANGE_NEAR_TARGET} yards of the enemy for {CAUTERIZING_FIRE_HEAL_PCT}% of it each. On an ally or '
                   f'yourself it heals at once and over {OVER_TIME_S} sec instead.',
                   all_of(FIREBALL)),
        ),
    ),
)

# Cauterizing Fire counts as no other spell: no Holy Fire or Fireball rule reaches it.
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_CAUTERIZING_FLAMES, SPELL_CAUTERIZING_FIRE, PRIEST),
)
