"""
Classless enchants W2, Prophet of Wrath: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Prophet of Wrath). The spells are
`source/world/mystic_enchants_prophet_of_wrath.py`, the server side
`src/server/game/Entities/Player/EnchantProphetOfWrath.h` and
`src/server/scripts/Custom/custom_enchant_prophet_of_wrath.cpp`.

Spells 226660-226679 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_p1.arugal import ENCHANT_ARUGAL
from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of, enchant_on

ENCHANT_PROPHET_OF_WRATH = 32
SPELL_PROPHET_OF_WRATH_AURA = 226660            # clause 1: its proc row is every finished harmful spell cast
SPELL_PROPHET_OF_WRATH_WINDOW_AURA = 226661     # clause 2's hidden aura: opens and closes the window
SPELL_PROPHET_OF_WRATH_WINDOW = 226662          # the visible window buff, up only while Divine Illumination is
ITEM_SCROLL_PROPHET_OF_WRATH = 79222

# The player spells the enchant names (first ranks).
DIVINE_ILLUMINATION = 31842     # Divine Illumination (Holy Paladin row 6)
SMITE = 585                     # Smite
HOLY_FIRE = 14914               # Holy Fire
ARCANE_BLAST = 30451            # Arcane Blast
ARCANE_MISSILES = 5143          # Arcane Missiles, the channel (its missile is 7268)
# Disciple of Arugal's Shadow Missiles counts as Arcane Missiles, but it is not a rank of 5143, so the window's OR
# group names the enchant too (its Shadow Missiles clause has no requirement: Arugal on = Shadow Missiles known).
SHADOW_MISSILES_KNOWN = enchant_on(ENCHANT_ARUGAL)

# The spells whose hits get the window (EnchantProphetOfWrath.h IsWindowSpell): Arcane Blast itself and the missile
# Arcane Missiles fires. Shadow Missile 226322 counts as 7268 (Disciple of Arugal).
ARCANE_MISSILE = 7268
SHADOW_MISSILE = 226322
WINDOW_SPELLS = (ARCANE_BLAST, ARCANE_MISSILE)

# The numbers (CASTER-MAPPING.md section 4; [start] where marked).
COOLDOWN_CUT_S = 6
EXTEND_MS = 500                 # per hit
CAP_S = 15                      # [start] for each application of Divine Illumination
CRIT_DAMAGE_PCT = 30            # [start]

SCHOOL_MASK_HOLY = 2
SCHOOL_MASK_ARCANE = 64
SCHOOL_MASK_ARCANE_HOLY = SCHOOL_MASK_ARCANE | SCHOOL_MASK_HOLY

# SpellIcon.dbc ids and texture paths: Divine Illumination's for the enchant, Arcane Blast's for the window.
ICON, TEXTURE = 2138, 'Interface\\Icons\\Spell_Holy_DivineIllumination'
ICON_WINDOW = 2294              # Spell_Arcane_Blast

CUT_TEXT = (f'Each Smite and Holy Fire you cast cuts the remaining cooldown of your Divine Illumination by '
            f'{COOLDOWN_CUT_S} sec.')
WINDOW_TEXT = (
    f'While Divine Illumination is up, your Arcane and Holy critical strikes deal {CRIT_DAMAGE_PCT}% more damage, and '
    'Arcane Blast and Arcane Missiles deal Arcane and Holy damage. Each of their hits lengthens Divine Illumination '
    f'by 0.5 sec, up to {CAP_S} sec more. Shadow Missiles counts as Arcane Missiles and deals Shadow and Holy damage.'
)

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_PROPHET_OF_WRATH, name='Prophet of Wrath', item=ITEM_SCROLL_PROPHET_OF_WRATH,
        aura=SPELL_PROPHET_OF_WRATH_AURA, icon=TEXTURE,
        clauses=(
            Clause(CUT_TEXT, all_of(DIVINE_ILLUMINATION, any_of(SMITE, HOLY_FIRE))),
            Clause(WINDOW_TEXT,
                   all_of(DIVINE_ILLUMINATION, any_of(ARCANE_BLAST, ARCANE_MISSILES, SHADOW_MISSILES_KNOWN)),
                   aura=SPELL_PROPHET_OF_WRATH_WINDOW_AURA),
        ),
    ),
)

# The enchant adds no spell the player learns, and none that counts as another.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
