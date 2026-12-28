"""
Classless enchants W5, Dark Ranger: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 5, Dark Ranger). The spells are
`source/world/mystic_enchants_dark_ranger.py`, the server side `src/server/game/Entities/Player/EnchantDarkRanger.h` and
`src/server/scripts/Custom/custom_enchant_dark_ranger.cpp`.

Spells 227250-227269 (`reservations.mystic_enchants_2`).

The two arrows are warlock spells with a ranged weapon's damage (the spec's rule): the warlock family and the
original's class bit, so every Corruption or Drain Life talent reaches them, and they count as the original
(`taught_spell(..., original=...)`). Their weapon hit is the ranged slot's (DmgClass RANGED plus USES_RANGED_SLOT, a
bow, gun, crossbow or wand; census-w5 CENSUS-W5-D item 8): a warlock with a wand shoots the wand. Shadow Arrow shares
Corruption's place through the stock SPELL_SPECIFIC_WARLOCK_CORRUPTION rule (family 5 with d0 0x2), so no spell group.
Shadow Artillery reads ranged attack power only (decision 2).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of, taught_spell

ENCHANT_DARK_RANGER = 60
SPELL_DARK_RANGER_AURA = 227250     # the enchant
SPELL_SHADOW_ARROW = 227251         # taught: counts as Corruption (clause 1)
SPELL_BLOOD_ARROW = 227252          # taught: counts as Drain Life (clause 2)
SPELL_SHADOW_ARTILLERY = 227253     # taught: spends 3 Shadow Shells (clause 3)
SPELL_SHADOW_SHELLS = 227254        # clause 3's visible stacks
ITEM_SCROLL_DARK_RANGER = 79258

# The player spells the enchant names (first ranks).
CORRUPTION = 172    # Corruption
DRAIN_LIFE = 689    # Drain Life
WARLOCK = 9

# Drain Life's place: one per caster on the target (the P1 ruling "twins share one place"). Drain Life has no
# SPELL_SPECIFIC and the core has no twin-aware exclusivity, so a new spell_group with rule 2 (exclusive from the same
# caster), as Harbinger's 1320 does (reservation mystic_enchants_2: groups 1320-1339). Every Drain Life rank of the
# stock Spell.dbc is a member (this fork trains only 689; no rank chain in spell_ranks carries the others), and every
# Drain Life twin (a test checks every enchant's added spells with original 689).
GROUP_DRAIN_LIFE = 1321
DRAIN_LIFE_RANKS = (689, 699, 709, 7651, 11699, 11700, 27219, 27220, 47857)

# The spec's numbers ([start] where marked). Potency is percent of the stat; weapon potency the weapon percent.
SHADOW_ARROW_WEAPON_PCT = 60                # [start] ranged weapon damage as Shadow
SHADOW_ARROW_DOT_POTENCY = 12.5494          # Corruption 172's EFFECT_0 (a test keeps them equal)
SHADOW_ARROW_DURATION_MS = 18000            # Corruption's
SHADOW_ARROW_TICK_MS = 2000                 # Corruption's
BLOOD_ARROW_WEAPON_PCT = 80                 # [start] ranged weapon damage as Shadow
BLOOD_ARROW_COOLDOWN_MS = 8000              # [start]
BLOOD_ARROW_DURATION_MS = 6000              # the spec's 6 sec
BLOOD_ARROW_TICK_MS = 1000                  # Drain Life's 1 sec ticks
BLOOD_ARROW_DOT_POTENCY = 12.5              # default: its own potency, about Corruption's rate (Drain Life is hand-set)
BLOOD_ARROW_HEAL_PCT = 10                   # the DoT heals you for 10% of its damage (EffectMultipleValue 0.1)
SHELLS_MAX = 3                              # up to 3
SHELLS_NEEDED = 3                           # Artillery needs 3
SHELLS_DURATION_S = 30                      # default (the spec gives none)
ARTILLERY_AP_POTENCY = 80.0                 # [start] ranged attack power only (decision 2)
ARTILLERY_DOT_AP_POTENCY = 10.0             # default: per 2 sec tick, 40 over the 6 sec (half the hit)
ARTILLERY_DURATION_MS = 6000                # the spec's 6 sec
ARTILLERY_TICK_MS = 2000
ARTILLERY_RANGE_YARDS = 30.0
ARTILLERY_RADIUS_YARDS = 8.0
ARTILLERY_FALLOFF_PCT = 25                  # default: each enemy past the first adds 25% to the divisor
ARTILLERY_MANA_PCT = 35                     # of base mana
SHADOW_ARROW_MANA_PCT = 14                  # Corruption's cost
BLOOD_ARROW_MANA_PCT = 17                   # Drain Life's cost
ARROW_RANGE_YARDS = 30.0                    # the originals' range
SPELL_LEVEL = 4                             # Corruption's level (Shadow Arrow, Artillery)
SPELL_LEVEL_BLOOD_ARROW = 14                # Drain Life's

# SpellIcon.dbc ids and texture paths (stock icons).
ICON_ENCHANT, TEXTURE = 127, 'Interface\\Icons\\Ability_TheBlackArrow'
ICON_SHADOW_ARROW = 1939                    # Spell_Shadow_PainSpike (the retired Black Arrow's)
ICON_BLOOD_ARROW = 1987                     # Spell_Shadow_SoulLeech
ICON_SHADOW_ARTILLERY = 547                 # Spell_Shadow_RainOfFire
ICON_SHADOW_SHELLS = 2336                   # INV_Misc_Ammo_Bullet_04

WEAPONS = 'a bow, gun, crossbow or wand'


def falloff_pct(enemies: int) -> int:
    """Each enemy's share of Artillery's damage, percent: 100 / (1 + 25% per enemy past the first), the rule
    `EnchantDarkRanger.h` FalloffPct follows (rounded here for the text)."""
    return round(100 * 100 / (100 + ARTILLERY_FALLOFF_PCT * (max(enemies, 1) - 1)))


FALLOFF_TEXT = f'2 enemies: {falloff_pct(2)}% each, 3: {falloff_pct(3)}%, 5: {falloff_pct(5)}%'

SHADOW_ARROW_TEXT = (
    f'Teaches you Shadow Arrow: an instant shot of {WEAPONS} that deals {SHADOW_ARROW_WEAPON_PCT}% weapon damage as '
    'Shadow and corrupts the target as Corruption does. Counts as Corruption and takes its place on the target, so '
    'your Corruption talents affect it.'
)
BLOOD_ARROW_TEXT = (
    f'Teaches you Blood Arrow: an instant shot of {WEAPONS} with an {BLOOD_ARROW_COOLDOWN_MS // 1000} sec cooldown '
    f'that deals {BLOOD_ARROW_WEAPON_PCT}% weapon damage as Shadow and Shadow damage over '
    f'{BLOOD_ARROW_DURATION_MS // 1000} sec, healing you for {BLOOD_ARROW_HEAL_PCT}% of that damage. Counts as Drain '
    'Life and takes its place on the target, so your Drain Life talents affect it: like Shadow Arrow, a warlock '
    'spell shot from your ranged weapon.'
)
ARTILLERY_TEXT = (
    f'Your hunter shots, Explosive Shot, Serpent Sting, Shadow Arrow and Blood Arrow grant Shadow Shells, stacking up '
    f'to {SHELLS_MAX} times. Teaches '
    f'you Shadow Artillery: spends {SHELLS_NEEDED} Shadow Shells to deal Shadow damage based on your ranged attack '
    f'power to enemies within {ARTILLERY_RADIUS_YARDS:g} yards of a spot up to {ARTILLERY_RANGE_YARDS:g} yards away, '
    f'and more over {ARTILLERY_DURATION_MS // 1000} sec; each enemy past the first lowers the damage to all of them '
    f'({FALLOFF_TEXT}). Restores {ARTILLERY_MANA_PCT}% of your base mana. Needs {WEAPONS}.'
)

# The key ability goes first in `all_of`. Each clause works alone: an arrow needs its original; the Shells and
# Artillery need either (the spec's "Needs").
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_DARK_RANGER, name='Dark Ranger', item=ITEM_SCROLL_DARK_RANGER,
        aura=SPELL_DARK_RANGER_AURA, icon=TEXTURE,
        clauses=(
            Clause(SHADOW_ARROW_TEXT, all_of(CORRUPTION)),
            Clause(BLOOD_ARROW_TEXT, all_of(DRAIN_LIFE)),
            Clause(ARTILLERY_TEXT, all_of(any_of(CORRUPTION, DRAIN_LIFE))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_DARK_RANGER, SPELL_SHADOW_ARROW, WARLOCK, original=CORRUPTION),
    taught_spell(ENCHANT_DARK_RANGER, SPELL_BLOOD_ARROW, WARLOCK, original=DRAIN_LIFE),
    taught_spell(ENCHANT_DARK_RANGER, SPELL_SHADOW_ARTILLERY, WARLOCK),
)
