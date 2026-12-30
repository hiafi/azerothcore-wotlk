"""
Classless enchants W11, Curse of Arugal: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md` section 4, Curse of Arugal (Cat x Shadow
priest)). The spells are `source/world/mystic_enchants_curse_of_arugal.py`, the server side
`src/server/game/Entities/Player/EnchantCurseOfArugal.h` and
`src/server/scripts/Custom/custom_enchant_curse_of_arugal.cpp`.

Spells 228280-228299 (`reservations.mystic_enchants_4`).
"""

from __future__ import annotations

from lib.mystic_enchants_kit import DRUID
from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of, taught_spell

ENCHANT_CURSE_OF_ARUGAL = 98
SPELL_CURSE_OF_ARUGAL_AURA = 228280
SPELL_WORGEN_FORM = 228281  # the form: Cat Form with another look
SPELL_WORGEN_SPELLS = 228282    # on only in the form: the priest spells can be cast in it
SPELL_WORGEN_SHADOW = 228283    # on only in the form, with Shadowform known: more Shadow damage
SPELL_GOLDRINNS_GUILE = 228284  # the next Mind Blast or Vampiric Touch
ITEM_SCROLL_CURSE_OF_ARUGAL = 79311

# The player spells the enchant names (first ranks).
CAT_FORM = 768  # Cat Form
MIND_BLAST = 8092  # Mind Blast
VAMPIRIC_TOUCH = 34914  # Vampiric Touch
SHADOWFORM = 15473  # Shadowform

SHADOW_DAMAGE_PCT = 5               # Shadowform's own (user ruling 3 A)
GUILE_CHANCE_PER_POINT = 20         # percent, before Proc Chance
GUILE_DURATION_S = 12
GUILE_DAMAGE_PCT = 50               # [start]
GUILE_COMBO_POINTS = 2

ICON, TEXTURE = 1178, 'Interface\\Icons\\Ability_Mount_BlackDireWolf'

ICON_GUILE = 1988                   # Spell_Shadow_Shadowfury

# 1-based, the order of the clauses (EnchantCurseOfArugal.h Clauses).
CLAUSE_FORM = 1
CLAUSE_SHADOWFORM = 2
CLAUSE_GUILE = 3

# The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_CURSE_OF_ARUGAL, name='Curse of Arugal', item=ITEM_SCROLL_CURSE_OF_ARUGAL,
        aura=SPELL_CURSE_OF_ARUGAL_AURA, icon=TEXTURE,
        clauses=(
            Clause('Teaches you Worgen Form: a Cat Form in which you can also cast Mind Blast, Mind Flay, Mind Sear, '
                   'Shadow Word: Pain and Devouring Plague without leaving it.',
                   all_of(CAT_FORM, any_of(MIND_BLAST, VAMPIRIC_TOUCH))),
            Clause(f'Worgen Form also increases your Shadow damage by {SHADOW_DAMAGE_PCT}%, as Shadowform does.',
                   all_of(SHADOWFORM, CAT_FORM)),
            Clause(f'In Worgen Form, your finishing moves have a {GUILE_CHANCE_PER_POINT}% chance per combo point to '
                   f"grant Goldrinn's Guile for {GUILE_DURATION_S} sec: your next Mind Blast or Vampiric Touch is "
                   f'instant, costs no mana, deals {GUILE_DAMAGE_PCT}% more damage and awards {GUILE_COMBO_POINTS} '
                   'combo points when it hits.', all_of(any_of(MIND_BLAST, VAMPIRIC_TOUCH), CAT_FORM)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_CURSE_OF_ARUGAL, SPELL_WORGEN_FORM, DRUID, original=CAT_FORM),
)
