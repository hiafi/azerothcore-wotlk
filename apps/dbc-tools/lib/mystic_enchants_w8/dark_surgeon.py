"""
Classless enchants W8, Dark Surgeon: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Dark Surgeon (Assassination x
Holy Priest)). The spells are `source/world/mystic_enchants_dark_surgeon.py`, the server side
`src/server/game/Entities/Player/EnchantDarkSurgeon.h` and
`src/server/scripts/Custom/custom_enchant_dark_surgeon.cpp`.

Spells 227860-227879 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_kit import PRIEST
from lib.mystic_enchants_types import (
    SPIRIT_FOCUS, AddedSpell, Clause, Enchant, all_of, helper_spell, taught_spell,
)

ENCHANT_DARK_SURGEON = 83
SPELL_DARK_SURGEON_AURA = 227860        # the slotted enchant; its proc row sees Mutilate's hits
SPELL_DARK_SURGEON_FOCUS = 227861       # clause 1's hidden aura: on while the Hero has Spirit Focus
SPELL_DARK_SURGEON_BUFF = 227862        # Dark Surgeon: attack power to healing power
SPELL_DARK_TRANSFUSION = 227863         # taught: counts as Holy Nova 15237
SPELL_DARK_TRANSFUSION_HEAL = 227864    # its heal: counts as Holy Nova's heal 23455
SPELL_TRANSFUSION = 227865              # the stacks Dark Transfusion needs
SPELL_TRANSFUSION_TIMER = 227866        # while it is up, no new stack
ITEM_SCROLL_DARK_SURGEON = 79296

# The player spells the enchant names (first ranks).
MUTILATE = 1329         # Mutilate, a talent
HOLY_NOVA = 15237       # Holy Nova, the damage half
HOLY_NOVA_HEAL = 23455  # Holy Nova's heal half

# The numbers (mapping section 4; [start] where marked).
BUFF_DURATION_S = 20            # [start]
BUFF_HEALING_OF_AP_PCT = 25     # [start]
TRANSFUSION_MAX = 3
TRANSFUSION_DURATION_S = 30     # default: the spec names no duration
TRANSFUSION_INTERVAL_S = 8
DAMAGE_SP_POTENCY = 40.0        # [start]
DAMAGE_RADIUS = 10
HEAL_SP_POTENCY = 50.0          # [start]
HEAL_RADIUS = 15
HEAL_ALLIES = 6
MANA_COST_PCT = 20              # default: Holy Nova's
ENERGY = 10
COMBO_POINT_RANGE = 30

ICON, TEXTURE = 2118, 'Interface\\Icons\\Ability_Rogue_SinisterCalling'
ICON_DARK_TRANSFUSION = 546     # Spell_Shadow_LifeDrain02
ICON_TRANSFUSION = 2001         # INV_Misc_Gem_BloodGem_01
ICON_TRANSFUSION_TIMER = 2454   # INV_Misc_Gem_BloodGem_02

BUFF_TEXT = (
    f'Your Mutilate hits grant you Dark Surgeon for {BUFF_DURATION_S} sec, which increases your healing power by '
    f'{BUFF_HEALING_OF_AP_PCT}% of your attack power.'
)
TRANSFUSION_TEXT = (
    f'You learn Dark Transfusion, which counts as Holy Nova: it damages enemies within {DAMAGE_RADIUS} yards of you, '
    f'heals the {HEAL_ALLIES} most injured allies within {HEAL_RADIUS} yards, and grants {ENERGY} energy and, with an '
    f'enemy within {COMBO_POINT_RANGE} yards, 1 combo point. It spends a stack of Transfusion: your Mutilate hits '
    f'grant one, at most once every {TRANSFUSION_INTERVAL_S} sec, up to {TRANSFUSION_MAX}.'
)

# 1-based, the order of the clauses.
CLAUSE_CONVERSION, CLAUSE_DARK_TRANSFUSION = 1, 2

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_DARK_SURGEON, name='Dark Surgeon', item=ITEM_SCROLL_DARK_SURGEON,
        aura=SPELL_DARK_SURGEON_AURA, icon=TEXTURE,
        clauses=(
            # A clause aura that follows a focus can need nothing else; the text names Mutilate.
            Clause(BUFF_TEXT, all_of(SPIRIT_FOCUS), aura=SPELL_DARK_SURGEON_FOCUS),
            Clause(TRANSFUSION_TEXT, all_of(MUTILATE, HOLY_NOVA)),
        ),
    ),
)

ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_DARK_SURGEON, SPELL_DARK_TRANSFUSION, PRIEST, original=HOLY_NOVA),
    helper_spell(ENCHANT_DARK_SURGEON, SPELL_DARK_TRANSFUSION_HEAL, original=HOLY_NOVA_HEAL),
)
