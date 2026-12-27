"""
Classless enchants W4, Blood for the Blood God: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 4, Blood for the Blood God). The
spells are `source/world/mystic_enchants_blood_for_the_blood_god.py`, the server side
`src/server/game/Entities/Player/EnchantBloodForTheBloodGod.h` and
`src/server/scripts/Custom/custom_enchant_blood_for_the_blood_god.cpp`.

Spells 227150-227169 (`reservations.mystic_enchants_2`).

Eviscerate, Envenom and Deadly Throw (and any twin of them, through `MysticEnchants::OriginalOf`) that land on their
target roll 20% per combo point spent (Proc Chance raises it); a success gives one Bathe in Blood per bleed the player
applied on the target (`MysticEnchants::Bleeds::CountOwn`, any bleed by mechanic: decision 3 A), up to 30. Hunger for
Blood consumes the stacks for Favour of the Soulflayer, a Physical hit on the enemies within 8 yards, potency 15 on
attack power per stack (decision 2: attack power only). The stacks do nothing else (the amplifiers wait).

Bathe in Blood lasts 60 sec [start: the spec gives none; Hunger for Blood's cooldown is 2 min]. Each gain while below
30 stacks refreshes it; once at 30 it can no longer be refreshed, so the 60 sec from the gain that reached 30 run out
unless Hunger for Blood spends it first.
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_BLOOD_FOR_THE_BLOOD_GOD = 55
SPELL_BLOOD_FOR_THE_BLOOD_GOD_AURA = 227150     # the slotted enchant
SPELL_BATHE_IN_BLOOD = 227151                   # the visible stacks
SPELL_FAVOUR_OF_THE_SOULFLAYER = 227152         # the hit Hunger for Blood casts. EFFECT_1 carries the stacks spent
ITEM_SCROLL_BLOOD_FOR_THE_BLOOD_GOD = 79253

# The player spells the enchant names (first ranks).
HUNGER_FOR_BLOOD = 51662   # Hunger for Blood
EVISCERATE = 2098          # Eviscerate
ENVENOM = 32645            # Envenom
DEADLY_THROW = 26679       # Deadly Throw
FINISHERS = (EVISCERATE, ENVENOM, DEADLY_THROW)

# The spec's numbers. [start] where marked.
CHANCE_PCT_PER_POINT = 20           # per combo point spent
MAX_STACKS = 30
STACK_DURATION_S = 60               # [start]: the spec gives none
FAVOUR_POTENCY_PER_STACK = 15.0     # [start] percent of attack power, Physical
FAVOUR_RADIUS = 8.0
FAVOUR_SPELL_LEVEL = 50             # Hunger for Blood's talent tier (TierID 8: level 50)

# SpellIcon.dbc ids and texture paths (the full SpellIcon.dbc).
ICON_ENCHANT, TEXTURE = 2774, 'Interface\\Icons\\Ability_Warrior_BloodBath'
ICON_BATHE_IN_BLOOD = 2957          # Ability_Rogue_BloodSplatter
ICON_FAVOUR = 2968                  # Ability_Warrior_BloodNova
VISUAL_FAVOUR = 11117               # Blood Boil 48721's burst around the caster

CLAUSE_TEXT = (
    f'Your Eviscerate, Envenom and Deadly Throw have a {CHANCE_PCT_PER_POINT}% chance per combo point to give you 1 '
    f'stack of Bathe in Blood for each of your bleeds on the target, up to {MAX_STACKS}, for {STACK_DURATION_S} sec. '
    f'At {MAX_STACKS} stacks it can no longer be refreshed. Hunger for Blood consumes the stacks for Favour of the '
    f'Soulflayer: Physical damage for each stack to enemies within {FAVOUR_RADIUS:g} yards.'
)

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_BLOOD_FOR_THE_BLOOD_GOD, name='Blood for the Blood God', item=ITEM_SCROLL_BLOOD_FOR_THE_BLOOD_GOD,
        aura=SPELL_BLOOD_FOR_THE_BLOOD_GOD_AURA, icon=TEXTURE,
        clauses=(
            Clause(CLAUSE_TEXT, all_of(HUNGER_FOR_BLOOD, any_of(*FINISHERS))),
        ),
    ),
)

# Nothing is taught and nothing counts as another spell: Bathe in Blood and Favour of the Soulflayer are new.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
