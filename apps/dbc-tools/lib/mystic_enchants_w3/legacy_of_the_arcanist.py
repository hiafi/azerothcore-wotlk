"""
Classless enchants W3, Legacy of the Arcanist: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5, Legacy of the Arcanist). The spells
are `source/world/mystic_enchants_legacy_of_the_arcanist.py`, the server side
`src/server/game/Entities/Player/EnchantLegacyOfTheArcanist.h` and
`src/server/scripts/Custom/custom_enchant_legacy_of_the_arcanist.cpp`.

Spells 226880-226899 (`reservations.mystic_enchants_2`).

A direct damage hit of the player's own Arcane, Fire, Frost or Nature spell (not triggered: no copy, cleave, tick or
meteor) calls a Meteor of that school on the target: 40% of spell power to it and to up to 4 more enemies within
8 yards of it that are in combat with the caster. Each school has its own 8 sec limit, per caster. A spell of two of
these schools calls both (the two-school ruling). Arcane Missiles' missiles are triggered by its channel, so a second
script on the missile 7268 counts them as the spell's hits; Shadow Missiles is Shadow and calls nothing. The second
half of the Ascension text (Potential and Resonance) waits as an amplifier.
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant

ENCHANT_LEGACY_OF_THE_ARCANIST = 46
SPELL_LEGACY_OF_THE_ARCANIST_AURA = 226880  # the slotted enchant; its proc row sees every direct spell hit
SPELL_ARCANE_METEOR = 226881
SPELL_FIRE_METEOR = 226882
SPELL_FROST_METEOR = 226883
SPELL_NATURE_METEOR = 226884
ITEM_SCROLL_LEGACY_OF_THE_ARCANIST = 79233

# Stock spells the scripts hook.
ARCANE_MISSILE = 7268           # Arcane Missiles' missile (triggered by the channel 5143)

# The numbers (CASTER-MAPPING section 5; [start], first guesses for feel).
METEOR_POTENCY = 40.0
METEOR_NEARBY = 4               # more enemies besides the target
METEOR_RADIUS = 8               # not in the spec: the default taken here (the W2 Comet's)
LIMIT_S = 8                     # per school, per caster

TEXTURE = 'Interface\\Icons\\Spell_Fire_MeteorStorm'
ICON_ENCHANT = 45               # Spell_Fire_MeteorStorm

# Per school: (spell, name, school mask, SpellIconID, SpellVisualID). Stock looks only (CENSUS-W3-A section 5).
METEORS = (
    (SPELL_ARCANE_METEOR, 'Arcane Meteor', 0x40, 1952, 12302),     # Spell_Arcane_Arcane04; Arcane Bomb 56431
    (SPELL_FIRE_METEOR, 'Fire Meteor', 0x04, 184, 7479),           # Spell_Fire_Fireball02; Meteor 24340
    (SPELL_FROST_METEOR, 'Frost Meteor', 0x10, 188, 2315),         # Spell_Frost_FrostBolt02; Hail Storm 10734
    (SPELL_NATURE_METEOR, 'Nature Meteor', 0x08, 320, 4229),       # Spell_Lightning_LightningBolt01; Lightning Strike
)

LEGACY_TEXT = (
    'Your Arcane, Fire, Frost and Nature spells call down a Meteor of their school on the target, dealing damage to it '
    f'and up to {METEOR_NEARBY} enemies near it. Each school can call one Meteor every {LIMIT_S} sec.')

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_LEGACY_OF_THE_ARCANIST, name='Legacy of the Arcanist', item=ITEM_SCROLL_LEGACY_OF_THE_ARCANIST,
        aura=SPELL_LEGACY_OF_THE_ARCANIST_AURA, icon=TEXTURE,
        clauses=(
            Clause(LEGACY_TEXT),
        ),
    ),
)

# The enchant adds no spell the player learns. The Meteors are not helpers of any original: registered with one they
# would count as that spell for every OriginalOf site.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
