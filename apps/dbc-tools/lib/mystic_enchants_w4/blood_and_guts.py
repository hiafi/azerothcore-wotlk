"""
Classless enchants W4, Blood and Guts: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 4, Blood and Guts). The spells are
`source/world/mystic_enchants_blood_and_guts.py`, the server side
`src/server/game/Entities/Player/EnchantBloodAndGuts.h` and
`src/server/scripts/Custom/custom_enchant_blood_and_guts.cpp`.

Spells 227050-227069 (`reservations.mystic_enchants_2`).

Disembowel is a rogue finisher: the rogue family, a bleed (mechanic 15), the finisher group bit d2 b18 (Ruthlessness's
damage and DoT, Find Weakness) and its own fresh bit d2 b25, which Hunger for Blood 51662 and Wound Poison 13218 read
(`source/classes/rogue/_masks.py` DISEMBOWEL); `Rogue::IsRogueBleed` names it (W4 WP1). Potency is one combo point's
worth; the script multiplies the tick by the points spent (Elemental Immolation's rule, W3). Execute's damage spell
20647 gets a second binding: on a target with your Disembowel it spends it, sends 50% of the hit to up to 5 other
enemies within 8 yards, and grants Remorseless Attacks if you know the talent.
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of, enchant_on, taught_spell
from lib.mystic_enchants_w4.fury_of_the_titans import ENCHANT_FURY_OF_THE_TITANS
from lib.mystic_enchants_w4.warriors_edge import ENCHANT_WARRIORS_EDGE

ENCHANT_BLOOD_AND_GUTS = 50
SPELL_BLOOD_AND_GUTS_AURA = 227050
SPELL_BLOOD_AND_GUTS_DISEMBOWEL = 227051       # taught: the rogue bleed finisher (W4 WP1 put it in IsRogueBleed)
SPELL_BLOOD_AND_GUTS_SPLASH = 227052           # the Physical splash an Execute on a Disemboweled target sends
ITEM_SCROLL_BLOOD_AND_GUTS = 79248

# The player spells the enchant names (first ranks).
EXECUTE = 5308            # Execute
SINISTER_STRIKE = 1752    # Sinister Strike
BACKSTAB = 53             # Backstab
MUTILATE = 1329           # Mutilate
ROGUE = 4

# Stock spells the scripts hook or copy.
EXECUTE_DAMAGE = 20647    # Execute's damage, cast by spell_warr_execute_fury (triggered, with a custom base)
RUPTURE = 1943            # Disembowel takes its cost type, range, weapon, attributes and look
HUNGER_FOR_BLOOD = 51662
WOUND_POISON = 13218

# The numbers (MELEE-MAPPING section 4; [start] where marked).
DISEMBOWEL_ENERGY = 25
DISEMBOWEL_AP_PER_POINT = 20.0      # [start] attack power potency per combo point, over the whole bleed
DISEMBOWEL_DURATION_MS = 6000
DISEMBOWEL_TICK_MS = 2000           # Rupture's: 3 ticks
DISEMBOWEL_TICKS = DISEMBOWEL_DURATION_MS // DISEMBOWEL_TICK_MS
DISEMBOWEL_TICK_PER_POINT = DISEMBOWEL_AP_PER_POINT / DISEMBOWEL_TICKS
MAX_COMBO_POINTS = 5
SPLASH_PCT = 50                     # [start] of the Execute hit
SPLASH_TARGETS = 5                  # other enemies
SPLASH_RADIUS = 8                   # yards around the Execute's target

# SpellIcon.dbc ids and texture paths (stock icons).
ICON_ENCHANT, TEXTURE = 2237, 'Interface\\Icons\\Ability_Rogue_Disembowel'
ICON_DISEMBOWEL = 494       # Ability_Druid_Disembowel (no enchant's icon; no core icon check reads it)
ICON_SPLASH = 2725          # Spell_DeathKnight_BloodBoil (Bathe in Blood keeps 2957)

TEXT = (
    f'Teaches you Disembowel: a finishing move that makes the target bleed for Physical damage over '
    f'{DISEMBOWEL_DURATION_MS // 1000} sec for each combo point. Your Execute on a target with your Disembowel '
    f'consumes it, deals {SPLASH_PCT}% of its damage as Physical damage to up to {SPLASH_TARGETS} other enemies within '
    f'{SPLASH_RADIUS} yards, and grants Remorseless Attacks if you know the talent.'
)

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_BLOOD_AND_GUTS, name='Blood and Guts', item=ITEM_SCROLL_BLOOD_AND_GUTS,
        aura=SPELL_BLOOD_AND_GUTS_AURA, icon=TEXTURE,
        clauses=(
            # One clause: Disembowel is only worth taking for its Execute (the spec's "Needs: Execute; combo points").
            # The points come from a rogue builder or a warrior one (Fury of the Titans or Warrior's Edge slotted:
            # Heroic Strike, Mortal Strike and Slam build them; W4 ruling B).
            Clause(TEXT, all_of(EXECUTE, any_of(SINISTER_STRIKE, BACKSTAB, MUTILATE,
                                                enchant_on(ENCHANT_FURY_OF_THE_TITANS),
                                                enchant_on(ENCHANT_WARRIORS_EDGE)))),
        ),
    ),
)

CLAUSE = 1

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_BLOOD_AND_GUTS, SPELL_BLOOD_AND_GUTS_DISEMBOWEL, ROGUE),
)
