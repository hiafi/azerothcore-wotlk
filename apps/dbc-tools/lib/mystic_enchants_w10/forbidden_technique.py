"""
Classless enchants W10, Forbidden Technique: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md` section 4, Forbidden Technique (Subtlety x
hunter shots)). The spells are `source/world/mystic_enchants_forbidden_technique.py`, the server side
`src/server/game/Entities/Player/EnchantForbiddenTechnique.h` and
`src/server/scripts/Custom/custom_enchant_forbidden_technique.cpp`. The Shadow (creature 300390) and its throw are
`source/world/mystic_enchants_shared.py`.

Spells 228200-228219 (`reservations.mystic_enchants_4`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, taught_spell

ENCHANT_FORBIDDEN_TECHNIQUE = 94
SPELL_FORBIDDEN_TECHNIQUE_AURA = 228200
SPELL_FORBIDDEN_TECHNIQUE = 228201      # taught: the shot
SPELL_FORBIDDEN_DANCE = 228202          # the 10 sec buff; its end brings the player back
SPELL_DUSK_DAGGER = 228203              # the player's hit per Ambush
ITEM_SCROLL_FORBIDDEN_TECHNIQUE = 79307

HUNTER = 3
LINE_HUNTER_MARKSMANSHIP = 163          # write_class_advancement.SPEC_SKILL_LINES[363]

# The player spells the enchant names (first ranks).
AMBUSH = 8676           # Ambush
SHADOW_DANCE = 51713    # Shadow Dance: the real one, cast triggered

# The spec's numbers [start].
SHOT_WEAPON_PCT = 250           # ranged weapon damage as Shadow
SHOT_COOLDOWN_MS = 45000
SHOT_RANGE_YARDS = 25
DANCE_MS = 10000
AMBUSH_ENERGY = 25              # less energy per Ambush
DAGGER_WEAPON_PCT = 60          # main hand weapon damage as Shadow
RETURN_YARDS = 60               # MysticEnchants::SafeReturn::MAX_RANGE

AMBUSH_MASK_D0 = 0x200          # rogue family: Ambush alone among the castable spells (census A 4.1)
SPELL_LEVEL = 1

# SpellIcon.dbc ids and texture paths (stock icons).
ICON, TEXTURE = 2959, 'Interface\\Icons\\Ability_Rogue_ShadowDance'
ICON_SHOT = 2117                # Ability_Rogue_ShadowStrikes
ICON_DANCE = 2111               # Ability_Rogue_EnvelopingShadows
ICON_DAGGER = 1834              # INV_ThrowingKnife_04

# 1-based, the order of the clauses (EnchantForbiddenTechnique.h Clauses).
CLAUSE_TECHNIQUE = 1

WEAPONS = 'a bow, gun or crossbow'
DANCE_TEXT = (
    f'Your Ambush costs {AMBUSH_ENERGY} less Energy, and each Ambush that hits makes your Shadow throw a Dusk Dagger '
    f'for {DAGGER_WEAPON_PCT}% weapon damage as Shadow.'
)
RETURN_TEXT = (
    f'When Forbidden Dance ends, you return to your Shadow, unless it is more than {RETURN_YARDS} yards away or out of '
    'sight.'
)
TECHNIQUE_TEXT = (
    f'Teaches you Forbidden Technique: an instant shot of {WEAPONS}, {SHOT_RANGE_YARDS} yard range, no minimum range, '
    f'{SHOT_COOLDOWN_MS // 1000} sec cooldown, that deals {SHOT_WEAPON_PCT}% ranged weapon damage as Shadow. If the '
    'enemy survives the hit, you leave your Shadow behind, appear behind the enemy and enter Shadow Dance with '
    f'Forbidden Dance for {DANCE_MS // 1000} sec. {DANCE_TEXT} {RETURN_TEXT}'
)

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_FORBIDDEN_TECHNIQUE, name='Forbidden Technique', item=ITEM_SCROLL_FORBIDDEN_TECHNIQUE,
        aura=SPELL_FORBIDDEN_TECHNIQUE_AURA, icon=TEXTURE,
        clauses=(
            Clause(TECHNIQUE_TEXT, all_of(AMBUSH)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
# The shot counts as no other shot; it is a hunter shot by its class bit.
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_FORBIDDEN_TECHNIQUE, SPELL_FORBIDDEN_TECHNIQUE, HUNTER),
)
