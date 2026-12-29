"""
Classless enchants W9, Tidecaller: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 5, Tidecaller (shaman and druid
epic)). The spells are `source/world/mystic_enchants_tidecaller.py`, the server side
`src/server/game/Entities/Player/EnchantTidecaller.h` and `src/server/scripts/Custom/custom_enchant_tidecaller.cpp`.

Spells 228060-228079 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_TIDECALLER = 93
SPELL_TIDECALLER_AURA = 228060      # clause 1: Healing Rain's pulses
SPELL_TIDECALLER_TICKS = 228061     # clause 2's own aura: the ticks that extend the rain
SPELL_TIDECALLER_WAVE = 228062      # clause 3's own aura: Healing Wave's critical strikes
SPELL_TIDECALLER_REJUVENATION = 228063  # clause 4's own aura: Rejuvenation casts
SPELL_TIDECALLERS_BOON = 228064     # on an ally: more healing taken from the player's Nature heals over time
SPELL_TIDECALLERS_GIFT = 228065     # on the player: more healing done by them
ITEM_SCROLL_TIDECALLER = 79306

# The player spells the enchant names (first ranks).
HEALING_RAIN = 202283  # Healing Rain
HEALING_WAVE = 331  # Healing Wave
LESSER_HEALING_WAVE = 8004  # Lesser Healing Wave
REJUVENATION = 774  # Rejuvenation

# The numbers (TANK-HEALER-MAPPING section 5; [start] where marked).
BOON_PCT, BOON_STACKS, BOON_DURATION_S = 5, 4, 10       # [start]
GIFT_PCT, GIFT_STACKS, GIFT_DURATION_S = 4, 5, 15       # [start]
EXTEND_CHANCE_PCT, EXTEND_S, EXTEND_LIMIT_S = 5, 1, 6   # [start]
TIDAL_WAVES_CHARGES = 1

ICON, TEXTURE = 338, 'Interface\\Icons\\Spell_Nature_ManaRegenTotem'
ICON_BOON = 2011                    # Healing Rain's icon
ICON_GIFT = 13                      # Healing Wave's icon

BOON_TEXT = (f"Healing Rain grants Tidecaller's Boon to each ally it heals: your Nature heals over time heal them for "
             f'{BOON_PCT}% more for {BOON_DURATION_S} sec, stacking up to {BOON_STACKS} times.')
EXTEND_TEXT = (f'Your Nature heals over time have a {EXTEND_CHANCE_PCT}% chance each time they heal to extend your '
               f'active Healing Rain by {EXTEND_S} sec, up to {EXTEND_LIMIT_S} sec per cast.')
GIFT_TEXT = (f"Healing Wave critical strikes grant you Tidecaller's Gift: your Nature heals over time heal for "
             f'{GIFT_PCT}% more for {GIFT_DURATION_S} sec, stacking up to {GIFT_STACKS} times.')
WAVES_TEXT = 'Casting Rejuvenation grants a charge of Tidal Waves, or refreshes the charges you have.'

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_TIDECALLER, name='Tidecaller', item=ITEM_SCROLL_TIDECALLER,
        aura=SPELL_TIDECALLER_AURA, icon=TEXTURE,
        clauses=(
            Clause(BOON_TEXT, all_of(HEALING_RAIN)),
            Clause(EXTEND_TEXT, all_of(HEALING_RAIN), aura=SPELL_TIDECALLER_TICKS),
            Clause(GIFT_TEXT, all_of(HEALING_WAVE), aura=SPELL_TIDECALLER_WAVE),
            Clause(WAVES_TEXT, all_of(REJUVENATION, any_of(HEALING_WAVE, LESSER_HEALING_WAVE)),
                   aura=SPELL_TIDECALLER_REJUVENATION),
        ),
    ),
)

# The spells the enchant adds: none.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
