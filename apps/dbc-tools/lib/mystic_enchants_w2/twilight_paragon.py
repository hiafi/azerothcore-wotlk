"""
Classless enchants W2, Twilight Paragon: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Twilight Paragon). The spells are
`source/world/mystic_enchants_twilight_paragon.py`, the server side
`src/server/game/Entities/Player/EnchantTwilightParagon.h` and
`src/server/scripts/Custom/custom_enchant_twilight_paragon.cpp`.

Spells 226680-226699 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_TWILIGHT_PARAGON = 33
SPELL_TWILIGHT_PARAGON_AURA = 226680    # the slotted enchant; its removal takes both Paragon buffs away
SPELL_PARAGON_ENGINE_AURA = 226681      # clause 1: the builders' and Exorcism's proc
SPELL_PARAGON_OF_LIGHT = 226682         # the visible stacks
SPELL_PARAGON_OF_DARKNESS = 226683      # clause 2: the visible window, 1 sec per stack spent
SPELL_TWILIGHT_EXORCISM = 226684        # clause 1: Exorcism's extra Shadow + Holy hit
SPELL_TWILIGHT_FLAY = 226685            # clause 2: a Mind Flay tick's extra Shadow + Holy hit
SPELL_TWILIGHT_SEAR = 226686            # clause 2: a Mind Sear tick's extra Shadow + Holy hit
ITEM_SCROLL_TWILIGHT_PARAGON = 79223

# The player spells the enchant names (first ranks).
EXORCISM = 879                  # Exorcism
SMITE = 585                     # Smite
HOLY_FIRE = 14914               # Holy Fire
PENANCE = 47540                 # Penance (the cast); its damage bolt is 47666
MIND_FLAY = 15407               # Mind Flay (the channel); its damage tick is 58381
MIND_SEAR = 48045               # Mind Sear (the channel); its damage tick is 49821
BUILDERS = (SMITE, HOLY_FIRE, PENANCE)

# Stock spells the scripts hook.
MIND_FLAY_TICK = 58381
MIND_SEAR_TICK = 49821

# The numbers (CASTER-MAPPING section 4; [start], first guesses for feel).
LIGHT_MAX_STACKS = 10
LIGHT_DURATION_S = 20
SPEND_PCT_PER_STACK = 15        # of Exorcism's potency, per stack spent
DARKNESS_S_PER_STACK = 1
DARKNESS_BONUS_PCT = 30         # of the tick's potency
DARKNESS_MAX_S = LIGHT_MAX_STACKS * DARKNESS_S_PER_STACK

# The stock potencies the extra hits are a share of (a test checks them against the class sources).
EXORCISM_SP_POTENCY = 55.7019   # 879 effect 1, spell power and attack power alike (a hybrid)
EXORCISM_AP_POTENCY = 55.7019
MIND_FLAY_TICK_POTENCY = 46.70995   # priest_trigger_spells.MIND_FLAY_TICK_POTENCY (58381, a 1 sec tick)
MIND_SEAR_TICK_POTENCY = 53.463     # 49821 effect 1

# Spell levels of the stock spells (the potency curve starts there).
SPELL_LEVEL_EXORCISM = 20
SPELL_LEVEL_MIND_FLAY = 20      # 15407's; its tick 58381 carries no base of its own
SPELL_LEVEL_MIND_SEAR = 75      # 49821's

# SpellIcon.dbc ids and texture paths (stock icons).
ICON_TWILIGHT, TEXTURE_TWILIGHT = 164, 'Interface\\Icons\\Spell_Shadow_Twilight'
ICON_LIGHT = 2139               # Spell_Holy_HolyGuidance
ICON_EXORCISM = 292             # Exorcism's
ICON_MIND_FLAY = 548            # Mind Flay's
ICON_MIND_SEAR = 2895           # Mind Sear's

LIGHT_TEXT = (
    'Your Smite, Holy Fire and Penance direct hits grant Paragon of Light, stacking up to '
    f'{LIGHT_MAX_STACKS} times for {LIGHT_DURATION_S} sec. Your Exorcism spends them to deal an extra '
    f'{SPEND_PCT_PER_STACK}% of its damage per stack as Shadow and Holy damage. Smite and Holy Fire cannot be cast in '
    'Shadowform.'
)
DARKNESS_TEXT = (
    f'Exorcism also makes you a Paragon of Darkness for {DARKNESS_S_PER_STACK} sec per stack it spends: your Mind '
    f'Flay ticks deal {DARKNESS_BONUS_PCT}% more damage to their target, and each Mind Sear tick to the enemy it hits '
    'nearest your Mind Sear target, as extra Shadow and Holy damage.'
)
TWILIGHT_PARAGON_TEXT = ' '.join((LIGHT_TEXT, DARKNESS_TEXT))

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_TWILIGHT_PARAGON, name='Twilight Paragon', item=ITEM_SCROLL_TWILIGHT_PARAGON,
        aura=SPELL_TWILIGHT_PARAGON_AURA, icon=TEXTURE_TWILIGHT,
        clauses=(
            Clause(LIGHT_TEXT, all_of(EXORCISM, any_of(*BUILDERS)), aura=SPELL_PARAGON_ENGINE_AURA),
            # Darkness comes only from stacks the first clause spends, so it needs that clause's spells too.
            Clause(DARKNESS_TEXT, all_of(EXORCISM, any_of(*BUILDERS), any_of(MIND_FLAY, MIND_SEAR))),
        ),
    ),
)

# The enchant adds no spell the player learns, and none that counts as another.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
