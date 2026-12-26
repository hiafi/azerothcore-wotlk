"""
Classless enchants W2, Sacred Embers (the Holy Fire amplifier; working name): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3b (Holy Fire)). The spells are
`source/world/mystic_enchants_amp_holy_fire.py`, the server side `src/server/game/Entities/Player/EnchantAmpHolyFire.h`
and `src/server/scripts/Custom/custom_enchant_amp_holy_fire.cpp`.

Spells 227000-227009 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_AMP_HOLY_FIRE = 38
SPELL_AMP_HOLY_FIRE_AURA = 227000
ITEM_SCROLL_AMP_HOLY_FIRE = 79244

# The player spells the enchant names (first ranks).
HOLY_FIRE = 14914               # Holy Fire

RESET_CHANCE_PCT = 5            # [start] per damage-over-time tick; Proc Chance raises it, as it does every proc row

ICON, TEXTURE = 156, 'Interface\\Icons\\Spell_Holy_SearingLight'   # Holy Fire's own icon

SACRED_EMBERS_TEXT = (
    f'Each damage-over-time tick of your Holy Fire has a {RESET_CHANCE_PCT}% chance to reset the cooldown of '
    'Holy Fire.')

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_AMP_HOLY_FIRE, name='Sacred Embers', item=ITEM_SCROLL_AMP_HOLY_FIRE,
        aura=SPELL_AMP_HOLY_FIRE_AURA, icon=TEXTURE,
        clauses=(
            Clause(SACRED_EMBERS_TEXT, all_of(HOLY_FIRE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
