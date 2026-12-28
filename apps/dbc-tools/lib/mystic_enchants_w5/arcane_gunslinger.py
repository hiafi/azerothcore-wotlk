"""
Classless enchants W5, Arcane Gunslinger: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 5, Arcane Gunslinger). The spells
are `source/world/mystic_enchants_arcane_gunslinger.py`, the server side
`src/server/game/Entities/Player/EnchantArcaneGunslinger.h` and
`src/server/scripts/Custom/custom_enchant_arcane_gunslinger.cpp`.

Spells 227210-227229 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, taught_spell

ENCHANT_ARCANE_GUNSLINGER = 58
SPELL_ARCANE_GUNSLINGER_AURA = 227210   # the slotted enchant; its proc row grants Gunslinger
SPELL_ARCANE_BULLET = 227211            # taught: the Arcane weapon shot
SPELL_GUNSLINGER = 227212               # the stacks, up to 5: Arcane Shot and Arcane Bullet damage (family 9 mod)
ITEM_SCROLL_ARCANE_GUNSLINGER = 79256

# The player spells the enchant names (first ranks).
ARCANE_SHOT = 3044          # Arcane Shot (twins count through OriginalOf)
AUTO_SHOT = 75              # Auto Shot (the stacks count id 75 only, never the Wild Quiver shot 53254 on its bit)
ARCANE_SHOT_FREE = 201933   # Improved Aimed Shot's free Arcane Shot: an Arcane Shot hit, on Arcane Shot's bit
ARCANE_BARRAGE = 44425      # Arcane Barrage (family 3, one rank): raised by spell_custom_arcane_gunslinger_barrage
MISSILE_BARRAGE = 44401     # the Missile Barrage buff: gaining it removes Gunslinger

HUNTER = 3
LINE_HUNTER_MARKSMANSHIP = 163  # write_class_advancement.SPEC_SKILL_LINES: talent tab 363

# Hunter family bits (source/classes/hunter/_masks.py): ARCANE_SHOT d0 0x800 (Arcane Shot and its free echo) and
# ARCANE_BULLET d0 b29 (W5 WP1: the Tamed Pet Passive 05 backup bit, in HUNTER_SHOTS).
ARCANE_SHOT_D0 = 0x800
ARCANE_BULLET_D0 = 0x20000000

# The numbers (MELEE-MAPPING section 4; [start] where marked).
GUNSLINGER_MAX = 5              # [start]
GUNSLINGER_DURATION_S = 15      # [start]
GUNSLINGER_PCT = 4              # [start] per stack
BULLET_COOLDOWN_S = 12          # [start]
BULLET_WEAPON_PCT = 150         # [start] ranged weapon damage as Arcane
BULLET_MANA_PCT = 5             # default: Arcane Shot's cost (the spec names none)
SPELL_LEVEL_ARCANE_SHOT = 6     # Arcane Shot 3044's level

# SpellIcon.dbc ids and texture paths (stock icons).
ICON, TEXTURE = 2244, 'Interface\\Icons\\INV_Weapon_Rifle_19'
ICON_ARCANE_BULLET = 2913       # INV_Misc_Ammo_Bullet_05
ICON_GUNSLINGER = 2120          # Spell_Arcane_ArcanePotency

WEAPONS_TEXT = 'Needs a bow, gun or crossbow.'

GUNSLINGER_TEXT = (
    f'Your Auto Shot and Arcane Shot hits grant Gunslinger, stacking up to {GUNSLINGER_MAX} times for '
    f'{GUNSLINGER_DURATION_S} sec. Each stack increases the damage of Arcane Shot, Arcane Barrage and Arcane Bullet by '
    f'{GUNSLINGER_PCT}%. Gaining Missile Barrage removes them.'
)
ARCANE_BULLET_TEXT = (
    f'You learn Arcane Bullet: an instant shot for {BULLET_WEAPON_PCT}% weapon damage as Arcane, '
    f'{BULLET_COOLDOWN_S} sec cooldown. {WEAPONS_TEXT}'
)

# 1-based, the order of the clauses.
CLAUSE_GUNSLINGER, CLAUSE_ARCANE_BULLET = 1, 2

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_ARCANE_GUNSLINGER, name='Arcane Gunslinger', item=ITEM_SCROLL_ARCANE_GUNSLINGER,
        aura=SPELL_ARCANE_GUNSLINGER_AURA, icon=TEXTURE,
        clauses=(
            # A ranged weapon is no requirement kind: Auto Shot, Arcane Shot and Arcane Bullet each need one
            # themselves (EquippedItemClass 2).
            Clause(GUNSLINGER_TEXT, all_of(ARCANE_SHOT)),
            Clause(ARCANE_BULLET_TEXT, all_of(ARCANE_SHOT)),
        ),
    ),
)

# The button is learned while the enchant is on; it counts as no other spell.
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_ARCANE_GUNSLINGER, SPELL_ARCANE_BULLET, HUNTER),
)
