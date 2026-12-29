"""
Classless enchants W7, Corrupted Bear Form: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Corrupted Bear Form (Bear x
Affliction)). The spells are `source/world/mystic_enchants_corrupted_bear_form.py`, the server side
`src/server/game/Entities/Player/EnchantCorruptedBearForm.h` and
`src/server/scripts/Custom/custom_enchant_corrupted_bear_form.cpp`.

Spells 227740-227759 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_CORRUPTED_BEAR_FORM = 77
SPELL_CORRUPTED_BEAR_FORM_AURA = 227740     # the enchant; its spell_proc row sees the auto attacks
SPELL_CORRUPTED_BEAR_FORM_FORM = 227741     # -30% Physical damage, on only in form 8 (the bear gate)
SPELL_CORRUPTED_STRIKE = 227742             # the Shadow hit (a strike_hit helper)
ITEM_SCROLL_CORRUPTED_BEAR_FORM = 79290

# The player spells the enchant names. Each has one rank in this fork (no spell_ranks rows).
BEAR_FORM = 5487            # Bear Form
DIRE_BEAR_FORM = 9634       # Dire Bear Form (not a rank of Bear Form: spell_ranks has neither)
CORRUPTION = 172            # Corruption
MAUL = 6807                 # Maul: an instant attack in this fork, not an on-next-swing one
MANGLE_BEAR = 33878         # Mangle (Bear)

# The numbers ([start]: TANK-HEALER-MAPPING section 4).
PHYSICAL_DAMAGE_PCT = -30           # decision 11; multiplies with the form's own +80%
STRIKE_AP_POTENCY = 25.0            # [start] attack power; the kit adds a quarter of it (6.25) on spell power
STRIKE_THREAT = 2.0                 # [start] its spell_threat multiplier
CORRUPTION_CHANCE_PCT = 30          # [start], EnchantCorruptedBearForm.h
SPELL_LEVEL = 10                    # Bear Form's, Maul's and Mangle (Bear)'s level (the potency anchor)

ICON, TEXTURE = 107, 'Interface\\Icons\\Ability_Racial_BearForm'
ICON_STRIKE = 2179                  # Spell_Shadow_ShadowPower
VISUAL_STRIKE = 3057                # Shadowburn 17877's, as Master of Shadows' Shadow Strike: no missile

STRIKE_TEXT = (
    f'In Bear Form and Dire Bear Form you deal {-PHYSICAL_DAMAGE_PCT}% less Physical damage, but your auto attacks, '
    'Maul and Mangle (Bear) also hit with a Corrupted Strike, dealing Shadow damage based on your attack power and '
    'spell power and causing high threat. It is a critical strike when the attack was one. Does not work in Bestial '
    'Fury.'
)
CORRUPTION_TEXT = (
    f'In Bear Form and Dire Bear Form, your Maul and Mangle (Bear) hits have a {CORRUPTION_CHANCE_PCT}% chance to '
    'apply your Corruption to the target. It is your own Corruption: your talents affect it and it can trigger '
    'Nightfall.'
)

# The key ability goes first in `all_of`. Each clause works alone.
_BEAR = any_of(BEAR_FORM, DIRE_BEAR_FORM)
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_CORRUPTED_BEAR_FORM, name='Corrupted Bear Form', item=ITEM_SCROLL_CORRUPTED_BEAR_FORM,
        aura=SPELL_CORRUPTED_BEAR_FORM_AURA, icon=TEXTURE,
        clauses=(
            Clause(STRIKE_TEXT, all_of(_BEAR)),
            Clause(CORRUPTION_TEXT, all_of(CORRUPTION, _BEAR)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
# Nothing is taught, and the Corrupted Strike counts as nothing. The Corruption is the real 172.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
