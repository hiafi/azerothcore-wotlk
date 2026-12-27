"""
Classless enchants W4, Dragon Warrior: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 4, Dragon Warrior). The spells are
`source/world/mystic_enchants_dragon_warrior.py`, the server side
`src/server/game/Entities/Player/EnchantDragonWarrior.h` and
`src/server/scripts/Custom/custom_enchant_dragon_warrior.cpp`.

Spells 227110-227129 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_DRAGON_WARRIOR = 53
SPELL_DRAGON_WARRIOR_AURA = 227110      # the slotted enchant (hidden); its removal takes the buff away
SPELL_DRAGON_WARRIOR_BUFF = 227111      # the visible buff: the next Slam deals more and roars
SPELL_DRAGON_FURY = 227112              # the roar: Physical that ignores armor, within 8 yd, a slow
ITEM_SCROLL_DRAGON_WARRIOR = 79251

# The player spells the enchant names (first ranks).
SLAM = 1464           # Slam
BLOODTHIRST = 23881   # Bloodthirst
EXECUTE = 5308        # Execute

# Stock spells the scripts hook.
EXECUTE_DAMAGE = 20647  # Execute's damage: 5308's script casts it (triggered) with a custom base

# The numbers (MELEE-MAPPING section 4; [start] where marked).
BUFF_DURATION_S = 15
SLAM_BONUS_PCT = 50             # [start]
FURY_AP_POTENCY = 40.0          # [start] attack power only (decision 2)
FURY_RADIUS = 8
FURY_SLOW_PCT = 50
FURY_SLOW_S = 4
SPELL_LEVEL_SLAM = 30           # Slam 1464's level: the potency anchor of the roar

# SpellIcon.dbc ids and texture paths (stock icons).
ICON, TEXTURE = 2598, 'Interface\\Icons\\INV_Misc_Head_Dragon_Red'
ICON_DRAGON_FURY = 960          # Ability_Druid_DemoralizingRoar

TEXT = (
    f'Your Bloodthirst and Execute hits grant Dragon Warrior for {BUFF_DURATION_S} sec: the cooldown of your Slam is '
    f'reset, and your next Slam deals {SLAM_BONUS_PCT}% more damage and triggers Dragon Fury, a roar that deals '
    f'Physical damage that ignores armor to enemies within {FURY_RADIUS} yards and slows them by {FURY_SLOW_PCT}% for '
    f'{FURY_SLOW_S} sec.'
)

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_DRAGON_WARRIOR, name='Dragon Warrior', item=ITEM_SCROLL_DRAGON_WARRIOR,
        aura=SPELL_DRAGON_WARRIOR_AURA, icon=TEXTURE,
        clauses=(
            Clause(TEXT, all_of(SLAM, any_of(BLOODTHIRST, EXECUTE))),
        ),
    ),
)

# The enchant adds no spell the player learns, and none that counts as another.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
