"""
Classless enchants W8, Cryotherapist: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Cryotherapist (Frost Mage x
Holy Priest)). The spells are `source/world/mystic_enchants_cryotherapist.py`, the server side
`src/server/game/Entities/Player/EnchantCryotherapist.h` and
`src/server/scripts/Custom/custom_enchant_cryotherapist.cpp`.

Spells 227800-227819 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of, taught_spell

ENCHANT_CRYOTHERAPIST = 80
SPELL_CRYOTHERAPIST_AURA = 227800   # EFFECT_0 = heal percent, EFFECT_1 = allies, EFFECT_2 = cap percent
SPELL_ICY_PENANCE = 227801          # taught: the channel
SPELL_ICY_PENANCE_BOLT = 227802     # one bolt of it
SPELL_CRYOTHERAPY = 227803          # the heal over time on an ally
ITEM_SCROLL_CRYOTHERAPIST = 79293

# The player spells the enchant names (first ranks).
FROSTBOLT = 116  # Frostbolt
ICE_LANCE = 30455  # Ice Lance
FLASH_HEAL = 2061  # Flash Heal
GREATER_HEAL = 2060  # Greater Heal

PRIEST = 5

# The numbers ([start]: TANK-HEALER-MAPPING section 4).
HEAL_PCT = 20                       # [start] of the damage, to each ally
HEAL_ALLIES = 5
HEAL_CAP_PCT = 45                   # of the ally's maximum health, per heal
HEAL_RADIUS_YARDS = 15              # [start] around the enemy (EnchantAllyHeal.h RANGE_NEAR_TARGET)
HEAL_DURATION_S = 2
PENANCE_CHANNEL_S = 3
PENANCE_TICK_S = 1
PENANCE_COOLDOWN_S = 12             # [start]
PENANCE_POTENCY = 40.0              # [start] per bolt, spell power
PENANCE_MANA_PCT = 24               # Penance's; the mapping names no cost
PENANCE_RANGE_YARDS = 30.0
SPELL_LEVEL_FLASH_HEAL = 20         # the potency anchor

ICON, TEXTURE = 2133, 'Interface\\Icons\\Spell_Frost_IceFloes'
ICON_PENANCE = 2162                 # Spell_Frost_ColdHearted. Never 186: that is Ice Lance's triple damage

HEAL_TEXT = (
    f'Cryotherapy: Frostbolt and Ice Lance damage heals up to {HEAL_ALLIES} injured allies within {HEAL_RADIUS_YARDS} '
    f'yards of the enemy, you included and lowest health first, for {HEAL_PCT}% of the damage each over '
    f'{HEAL_DURATION_S} sec. One heal never exceeds {HEAL_CAP_PCT}% of an ally\'s maximum health.'
)
PENANCE_TEXT = (
    f'Teaches you Icy Penance: channel a volley of frozen light for {PENANCE_CHANNEL_S} sec, dealing Holy and Frost '
    f'damage to an enemy every {PENANCE_TICK_S} sec. Its damage heals allies as Cryotherapy.'
)

# Each clause works alone: Icy Penance's bolts heal under clause 2, whether or not clause 1 is usable.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_CRYOTHERAPIST, name='Cryotherapist', item=ITEM_SCROLL_CRYOTHERAPIST,
        aura=SPELL_CRYOTHERAPIST_AURA, icon=TEXTURE,
        clauses=(
            Clause(HEAL_TEXT, all_of(any_of(FROSTBOLT, ICE_LANCE))),
            Clause(PENANCE_TEXT, all_of(any_of(FLASH_HEAL, GREATER_HEAL))),
        ),
    ),
)

# The spells the enchant adds. Icy Penance is its own spell: it counts as nothing, so no Penance, Atonement or Grace
# hook sees it.
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_CRYOTHERAPIST, SPELL_ICY_PENANCE, PRIEST),
)
