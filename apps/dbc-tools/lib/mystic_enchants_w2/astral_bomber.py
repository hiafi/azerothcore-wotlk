"""
Classless enchants W2, Astral Bomber: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Astral Bomber). The spells are
`source/world/mystic_enchants_astral_bomber.py`, the server side `src/server/game/Entities/Player/EnchantAstralBomber.h`
and `src/server/scripts/Custom/custom_enchant_astral_bomber.cpp`.

Spells 226600-226619 (`reservations.mystic_enchants_2`).

Astral Flare and Astral Plasma are Starfire and Starsurge as Fire and Arcane damage. They keep the original's druid
family and class bit (the Shadow Missiles pattern), so every Balance talent, glyph and proc row keyed on the original
reaches them, and they count as the original (`taught_spell(..., original=...)`): Astral Flare's hits enter Solar
Eclipse through the talent's own proc, as Starfire's do. Astral Flare's cleave is its own Fire and Arcane helper that
counts as Starfire's cleave 200337, never as Starfire, so it triggers no Eclipse (as 200337 does not). Astral Plasma
has its own id, so its 10 sec cooldown is its own.
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of, helper_spell, taught_spell

ENCHANT_ASTRAL_BOMBER = 29
SPELL_ASTRAL_BOMBER_AURA = 226600       # the enchant
SPELL_ASTRAL_FLARE = 226601             # taught: counts as Starfire
SPELL_ASTRAL_PLASMA = 226602            # taught: counts as Starsurge
SPELL_ASTRAL_FLARE_CLEAVE = 226603      # cast by Astral Flare's hit: counts as Starfire's cleave
SPELL_ASTRAL_BOMBER_LUNAR_AURA = 226604     # clause 3's hidden aura: its proc row is a direct Fire hit
ITEM_SCROLL_ASTRAL_BOMBER = 79219

# The player spells the enchant names (first ranks).
STARFIRE = 2912                 # Starfire
STARFIRE_CLEAVE = 200337        # Starfire's cleave (cast by its hit)
STARSURGE = 200333              # Starsurge
FIREBALL = 133                  # Fireball
FIRE_BLAST = 2136               # Fire Blast
ECLIPSE = 48516                 # Eclipse, the talent (Balance row 8)
DRUID = 11

# Copied from the originals (source/classes/druid/): test_mystic_enchants_astral_bomber.py fails when either is retuned
# alone.
STARFIRE_POTENCY = 24.72391
STARFIRE_CLEAVE_POTENCY = 27.71054
STARSURGE_POTENCY = 54.78667
PLASMA_COOLDOWN_MS = 10000      # Starsurge's, but its own

CLEAVE_RADIUS = 8
CLEAVE_TARGETS = 2

ICON_FLARE = 2446               # Spell_Fire_BlueFlameBolt
ICON_PLASMA = 1952              # Spell_Arcane_Arcane04
TEXTURE = 'Interface\\Icons\\Spell_Fire_BlueFlameBolt'

FLARE_TEXT = ('Teaches you Astral Flare: Starfire that deals Fire and Arcane damage, with the same cast, damage and '
              'cleave. Counts as Starfire, so its hits enter Solar Eclipse and your Balance talents raise it.')
PLASMA_TEXT = ('Teaches you Astral Plasma: Starsurge that deals Fire and Arcane damage, with its own 10 sec cooldown. '
               'Counts as Starsurge, so Shooting Stars, Starweaver and Fury of Elune work on it.')
LUNAR_TEXT = ("Your Fireball and Fire Blast hits trigger Lunar Eclipse, on your Eclipse talent's rules: one side at a "
              'time, each once per 30 sec. Lunar Eclipse raises both Astral spells.')

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_ASTRAL_BOMBER, name='Astral Bomber', item=ITEM_SCROLL_ASTRAL_BOMBER,
        aura=SPELL_ASTRAL_BOMBER_AURA, icon=TEXTURE,
        clauses=(
            Clause(FLARE_TEXT, all_of(STARFIRE)),
            Clause(PLASMA_TEXT, all_of(STARSURGE)),
            Clause(LUNAR_TEXT, all_of(any_of(FIREBALL, FIRE_BLAST), ECLIPSE), aura=SPELL_ASTRAL_BOMBER_LUNAR_AURA),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_ASTRAL_BOMBER, SPELL_ASTRAL_FLARE, DRUID, original=STARFIRE),
    taught_spell(ENCHANT_ASTRAL_BOMBER, SPELL_ASTRAL_PLASMA, DRUID, original=STARSURGE),
    helper_spell(ENCHANT_ASTRAL_BOMBER, SPELL_ASTRAL_FLARE_CLEAVE, STARFIRE_CLEAVE),
)
