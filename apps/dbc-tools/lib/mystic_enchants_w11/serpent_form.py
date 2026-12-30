"""
Classless enchants W11, Serpent Form: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md` section 4, Serpent Form (Cat x
Assassination)). The spells are `source/world/mystic_enchants_serpent_form.py`, the server side
`src/server/game/Entities/Player/EnchantSerpentForm.h` and `src/server/scripts/Custom/custom_enchant_serpent_form.cpp`.

Spells 228260-228279 (`reservations.mystic_enchants_4`).
"""

from __future__ import annotations

from lib.mystic_enchants_kit import DRUID
from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, helper_spell, taught_spell

ENCHANT_SERPENT_FORM = 97
SPELL_SERPENT_FORM_AURA = 228260
SPELL_SERPENT_FORM = 228261  # the form: Cat Form with another look
SPELL_POISONOUS_STRIKE = 228262     # Poisonous Strikes: the hit a landed auto attack adds
SPELL_SERPENT_STRIKE = 228263       # taught: counts as Shred
SPELL_PUNCTURE = 228264             # taught: counts as Rake, shares its place
SPELL_SERPENT_VENOM = 228265        # taught: counts as Rip, shares its place
SPELL_VENOMOUS_FURY = 228266        # taught: counts as Ferocious Bite
SPELL_VENOMOUS_FURY_SPLASH = 228267     # its hit on the others in front
SPELL_VENOMOUS_FURY_BURST = 228268      # what the target's Deadly Poison had left
ITEM_SCROLL_SERPENT_FORM = 79310

# The player spells the enchant names (first ranks).
CAT_FORM = 768  # Cat Form
SHRED = 5221
RAKE = 1822
RIP = 1079
FEROCIOUS_BITE = 22568
PRIMAL_WRATH = 200472       # its bleed shares Rip's place (druid_talents.py)
INSTANT_POISON = 8680       # Instant Poison's hit
DEADLY_POISON = 2818        # Deadly Poison's damage over time

GROUP_RIP = 1306            # spell_group: Rip and Primal Wrath (druid_talents.py), Serpent Venom joins it
GROUP_RAKE = 1392           # spell_group: Rake and its twin, one per caster

# The numbers ([start] in the mapping where marked, "default" where the mapping names none). The four abilities take
# their originals' potency; a lib test keeps it equal.
STRIKE_AP_POTENCY = 8.0     # [start] a landed auto attack: 8% hybrid
SERPENT_STRIKE_ENERGY = 45
PUNCTURE_ENERGY = 35
SERPENT_VENOM_ENERGY = 30
VENOMOUS_FURY_ENERGY = 35
SPLASH_PCT = 50             # [start]
SPLASH_TARGETS = 5
SPLASH_RADIUS_YARDS = 8.0   # default
BURST_PCT = 100             # [start]

ICON, TEXTURE = 2225, 'Interface\\Icons\\Ability_Hunter_SerpentSwiftness'
ICON_POISONOUS_STRIKES = 1759       # Ability_Creature_Poison_02
ICON_SERPENT_STRIKE = 2936          # Ability_Hunter_CobraStrikes
ICON_PUNCTURE = 3205                # INV_Misc_MonsterFang_02
ICON_SERPENT_VENOM = 1736           # Ability_Creature_Poison_01
ICON_VENOMOUS_FURY = 2956           # Ability_Rogue_DeviousPoisons

# 1-based, the order of the clauses (EnchantSerpentForm.h Clauses).
CLAUSE_FORM = 1

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_SERPENT_FORM, name='Serpent Form', item=ITEM_SCROLL_SERPENT_FORM,
        aura=SPELL_SERPENT_FORM_AURA, icon=TEXTURE,
        clauses=(
            Clause('Teaches you Serpent Form, a Cat Form that fights with poison, and four abilities you can use only '
                   'in it. Serpent Strike, Puncture, Serpent Venom and Venomous Fury deal Nature damage and count as '
                   f'Shred, Rake, Rip and Ferocious Bite. Venomous Fury also hits up to {SPLASH_TARGETS} other enemies '
                   'in front of you and detonates your Deadly Poison. In Serpent Form your auto attacks deal extra '
                   'Nature damage, which counts as Instant Poison.', all_of(CAT_FORM)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_SERPENT_FORM, SPELL_SERPENT_FORM, DRUID, original=CAT_FORM),
    taught_spell(ENCHANT_SERPENT_FORM, SPELL_SERPENT_STRIKE, DRUID, original=SHRED),
    taught_spell(ENCHANT_SERPENT_FORM, SPELL_PUNCTURE, DRUID, original=RAKE),
    taught_spell(ENCHANT_SERPENT_FORM, SPELL_SERPENT_VENOM, DRUID, original=RIP),
    taught_spell(ENCHANT_SERPENT_FORM, SPELL_VENOMOUS_FURY, DRUID, original=FEROCIOUS_BITE),
    helper_spell(ENCHANT_SERPENT_FORM, SPELL_POISONOUS_STRIKE, original=INSTANT_POISON),
)
