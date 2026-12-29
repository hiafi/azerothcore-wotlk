"""
Classless enchants W7, Carnage Incarnate: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Carnage Incarnate (Bear x
Arms)). The spells are `source/world/mystic_enchants_carnage_incarnate.py`, the server side
`src/server/game/Entities/Player/EnchantCarnageIncarnate.h` and
`src/server/scripts/Custom/custom_enchant_carnage_incarnate.cpp`.

Spells 227760-227779 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, taught_spell

ENCHANT_CARNAGE_INCARNATE = 78
SPELL_CARNAGE_INCARNATE_AURA = 227760
SPELL_REND_CARNAGE = 227761         # taught: counts as Rend, shares its place
SPELL_EMPOWERED_SWIPE = 227762      # the next Swipe (Bear): more threat, draws Blood
SPELL_BLOOD = 227763                # the stacks
SPELL_CARNAGE_INCARNATE = 227764    # the 10 sec state
SPELL_CARNAGE_PULSE = 227765        # its damage each second
SPELL_CARNAGE_HEAL = 227766         # its heal's combat log row
ITEM_SCROLL_CARNAGE_INCARNATE = 79291

# The player spells the enchant names (first ranks).
TASTE_FOR_BLOOD = 56636     # Taste for Blood, the talent (rank 1)
OVERPOWER_CHARGE = 204403   # what a Taste for Blood proc gives
SWIPE_BEAR = 779            # Swipe (Bear)
REND = 772
DRUID = 11
# Every rank in the client's data. Only 779 and 772 are learned here.
SWIPE_BEAR_RANKS = (779, 780, 769, 9754, 9908, 26997, 48561, 48562)
REND_RANKS = (772, 6546, 6547, 6548, 11572, 11573, 11574, 25208, 46845, 47465)
GROUP_REND = 1323                   # spell_group: Rend and its twins, one per caster

# The numbers ([start] in the mapping where marked, "default" where the mapping names none).
SWIPE_THREAT_PCT = 100      # [start]
EMPOWERED_DURATION_S = 20   # default: the Overpower charge's own
MAX_BLOOD = 12
BLOOD_DURATION_S = 60       # default: outlasts the gap between two procs, refreshed by each gain
STATE_DURATION_S = 10       # [start]
PHYSICAL_TAKEN_PCT = 15     # [start]
HEAL_PCT = 1                # [start] of maximum health each second
PULSE_AP_POTENCY = 10.0     # [start]
PULSE_RADIUS_YARDS = 8.0
PULSE_THREAT = 1.5          # as Swipe (Bear)'s own spell_threat row

ICON, TEXTURE = 2005, 'Interface\\Icons\\Ability_Warrior_BloodFrenzy'
ICON_REND_CARNAGE = 2857            # Ability_Druid_InfectedWound
ICON_EMPOWERED_SWIPE = 496          # Ability_Druid_Swipe
ICON_BLOOD = 2724                   # Spell_DeathKnight_BloodTap
ICON_PULSE = 2968                   # Ability_Warrior_BloodNova

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_CARNAGE_INCARNATE, name='Carnage Incarnate', item=ITEM_SCROLL_CARNAGE_INCARNATE,
        aura=SPELL_CARNAGE_INCARNATE_AURA, icon=TEXTURE,
        clauses=(
            Clause('Teaches you Rend (Carnage), a bleed you can use as a bear and without a weapon. Counts as Rend.',
                   all_of(SWIPE_BEAR)),
            Clause('In Bear Form or Dire Bear Form, Taste for Blood empowers your next Swipe: it causes '
                   f'{SWIPE_THREAT_PCT}% more threat and draws 1 Blood from each enemy it hits, up to {MAX_BLOOD}.',
                   all_of(TASTE_FOR_BLOOD, SWIPE_BEAR)),
            Clause(f'At {MAX_BLOOD} Blood you spend it to become Carnage Incarnate for {STATE_DURATION_S} sec: you '
                   f'take {PHYSICAL_TAKEN_PCT}% less Physical damage, and each second you heal {HEAL_PCT}% of your '
                   'maximum health and deal Physical damage to nearby enemies in combat.',
                   all_of(TASTE_FOR_BLOOD, SWIPE_BEAR)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_CARNAGE_INCARNATE, SPELL_REND_CARNAGE, DRUID, original=REND),
)
