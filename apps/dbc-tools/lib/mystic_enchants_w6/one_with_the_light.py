"""
Classless enchants W6, One With The Light: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 6, One With The Light). The spells
are `source/world/mystic_enchants_one_with_the_light.py`, the server side
`src/server/game/Entities/Player/EnchantOneWithTheLight.h` and
`src/server/scripts/Custom/custom_enchant_one_with_the_light.cpp`.

Spells 227450-227469 (`reservations.mystic_enchants_2`).

Crusader Strike and Divine Storm also deal a Holy hit on each target they strike: 40% attack power plus a quarter of
that on spell power (decision 2), the shared magic hit off a melee strike (`mystic_enchants_kit.strike_hit`: family 0,
no Crusader Strike or Divine Storm bit, so no Ret talent, no Art of War and no Divine Storm heal reads it). Each
strike that lands gives Empowered Light (once per cast), up to 4: Holy Fire's cast 25% shorter per stack. A Holy Fire
cast spends them in C++, unless Kindled Faith's buff 200190 already makes it instant. No Physical halving (decision
10 A).

"Empowered Light" is also the name of a stock Twin Val'kyr buff (65748 and its difficulty copies). Duplicate names
are allowed, and nothing in `src/` or `modules/` looks an aura up by that name (checked 2026-12-28), so it stays.
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_ONE_WITH_THE_LIGHT = 70
SPELL_ONE_WITH_THE_LIGHT_AURA = 227450  # the enchant
SPELL_HOLY_HIT = 227451                 # clause 1: the Holy hit (a strike_hit helper)
SPELL_EMPOWERED_LIGHT = 227452          # clause 2: the stacks, Holy Fire's cast 25% shorter per stack
ITEM_SCROLL_ONE_WITH_THE_LIGHT = 79268

# The player spells the enchant names (first ranks).
CRUSADER_STRIKE = 35395 # Crusader Strike
DIVINE_STORM = 53385    # Divine Storm
HOLY_FIRE = 14914       # Holy Fire
KINDLED_FAITH_BUFF = 200190     # Kindled Faith's buff: Holy Fire -100% cast (1 charge)

# The spec's numbers ([start] where marked).
HOLY_HIT_AP_POTENCY = 40.0      # [start] attack power; the kit adds a quarter of it (10) on spell power
EMPOWERED_LIGHT_PCT = 25        # [start] shorter Holy Fire cast per stack
EMPOWERED_LIGHT_MAX_STACKS = 4
EMPOWERED_LIGHT_DURATION_S = 30 # default (the spec gives none; Maelstrom Weapon's 30 sec)
SPELL_LEVEL = 1                 # Crusader Strike's level (the potency anchor; Divine Storm's is 40)

# Holy Fire's class bit: family 6 (priest), dword 1 0x100000. Carried only by Holy Fire 14914 and its old stock ranks
# (15261-15267, 17140-17142, 18165, 18167, 23860, 25384, 29563, 36947, 38585, 48134, 48135), stock Spell.dbc plus live
# spell_dbc, 2026-12-28.
FAMILY_PRIEST = 6
HOLY_FIRE_MASK_D1 = 0x100000

# SpellIcon.dbc ids and texture paths (stock icons).
ICON_ENCHANT, TEXTURE = 51, 'Interface\\Icons\\Spell_Holy_InnerFire'
ICON_HOLY_HIT = 2309            # Spell_Holy_CrusaderStrike
ICON_EMPOWERED_LIGHT = 156      # Spell_Holy_SearingLight (Holy Fire's)
VISUAL_HOLY_HIT = 324           # Exorcism 879's: an instant Holy burst on the target, no missile

HOLY_HIT_TEXT = (
    'Your Crusader Strike and Divine Storm also deal Holy damage to each target they hit, based on your attack power '
    'and spell power, a critical strike when the strike was one. This Holy damage gains no Crusader Strike or Divine '
    'Storm talents, does not trigger The Art of War, and Divine Storm\'s healing does not count it.'
)
EMPOWERED_LIGHT_TEXT = (
    f'Each Crusader Strike or Divine Storm that hits grants Empowered Light for {EMPOWERED_LIGHT_DURATION_S} sec, '
    f'stacking up to {EMPOWERED_LIGHT_MAX_STACKS} times: your Holy Fire\'s cast time is {EMPOWERED_LIGHT_PCT}% shorter '
    f'per stack. Holy Fire spends them, unless Kindled Faith already makes it instant.'
)

# The key ability goes first in `all_of`. Each clause works alone: the Holy hit needs only a strike; Empowered Light
# needs a strike to build it and Holy Fire to spend it.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_ONE_WITH_THE_LIGHT, name='One With The Light', item=ITEM_SCROLL_ONE_WITH_THE_LIGHT,
        aura=SPELL_ONE_WITH_THE_LIGHT_AURA, icon=TEXTURE,
        clauses=(
            Clause(HOLY_HIT_TEXT, all_of(any_of(CRUSADER_STRIKE, DIVINE_STORM))),
            Clause(EMPOWERED_LIGHT_TEXT, all_of(any_of(CRUSADER_STRIKE, DIVINE_STORM), HOLY_FIRE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
# Nothing is taught, and the Holy hit counts as nothing.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
