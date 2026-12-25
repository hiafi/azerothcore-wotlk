"""
Classless enchants W1, Consumed by Fire: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5). The spells are
`source/world/mystic_enchants_consumed_by_fire.py`, the server side
`src/server/game/Entities/Player/EnchantConsumedByFire.h` and
`src/server/scripts/Custom/custom_enchant_consumed_by_fire.cpp`.

Spells 226500-226519 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_CONSUMED_BY_FIRE = 16
SPELL_CONSUMED_BY_FIRE_AURA = 226500
SPELL_CONSUMED_BY_FIRE_HOT_STREAK_AURA = 226501     # clause 2's own aura: Soul Fire hits count toward Hot Streak
SPELL_CONSUMED_BY_FIRE_KEEP_AURA = 226502           # clause 4's own aura: Soul Fire rolls the keep buff
SPELL_CONSUMED_BY_FIRE_KEEP = 226503                # the visible buff: Backdraft loses no charges
ITEM_SCROLL_CONSUMED_BY_FIRE = 79214

# The player spells the enchant names (first ranks).
SOUL_FIRE = 6353                # Soul Fire
IMMOLATE = 348                  # Immolate
BACKDRAFT = 47258               # Backdraft, the talent (Destruction)
HOT_STREAK = 44445              # Hot Streak, the talent (Fire row 8)
PYROBLAST = 11366               # Pyroblast
CORRUPTION = 172                # Corruption
BACKDRAFT_BUFFS = (54274, 54276, 54277)     # the charges each talent rank grants

# The numbers (CASTER-MAPPING section 5, Consumed by Fire; [start]).
KEEP_CHANCE_PCT = 20
KEEP_DURATION_S = 8

# SpellIcon.dbc ids and texture paths (stock icons).
ICON_SOUL_FIRE, TEXTURE_SOUL_FIRE = 184, 'Interface\\Icons\\Spell_Fire_Fireball02'
ICON_BACKDRAFT = 3170           # Interface\Icons\Ability_Warlock_Backdraft

IMMOLATE_TEXT = 'Immolate triggers Backdraft.'
HOT_STREAK_TEXT = 'Soul Fire counts toward Hot Streak: a crit counts, and one that does not crit clears Heating Up.'
CORRUPTION_TEXT = 'Your Pyroblast hits refresh your Corruption on the target.'


def keep_text(chance: str, duration: str) -> str:
    """Clause 4; `chance` and `duration` as the reader sees them (`$s1` in a tooltip, a number in the tab)."""
    return f'Soul Fire has a {chance}% chance to keep your Backdraft from losing charges for {duration} sec.'


ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_CONSUMED_BY_FIRE, name='Consumed by Fire', item=ITEM_SCROLL_CONSUMED_BY_FIRE,
        aura=SPELL_CONSUMED_BY_FIRE_AURA, icon=TEXTURE_SOUL_FIRE,
        clauses=(
            Clause(IMMOLATE_TEXT, all_of(IMMOLATE, BACKDRAFT)),
            Clause(HOT_STREAK_TEXT, all_of(SOUL_FIRE, HOT_STREAK), aura=SPELL_CONSUMED_BY_FIRE_HOT_STREAK_AURA),
            Clause(CORRUPTION_TEXT, all_of(PYROBLAST, CORRUPTION)),
            Clause(keep_text(str(KEEP_CHANCE_PCT), str(KEEP_DURATION_S)), all_of(SOUL_FIRE, BACKDRAFT),
                   aura=SPELL_CONSUMED_BY_FIRE_KEEP_AURA),
        ),
    ),
)

# The enchant adds no spell the player learns, and none that counts as another.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
