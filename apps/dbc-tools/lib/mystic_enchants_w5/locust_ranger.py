"""
Classless enchants W5, Locust Ranger: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 5, Locust Ranger; decision 7 A:
the engine is Locust Shot alone, Toxic Surge waits for amplifier (c)). The spells are
`source/world/mystic_enchants_locust_ranger.py`, the server side `src/server/game/Entities/Player/EnchantLocustRanger.h`
and `src/server/scripts/Custom/custom_enchant_locust_ranger.cpp`.

Spells 227270-227289 (`reservations.mystic_enchants_2`).

Locust Shot is a hunter shot on its own class bit, d1 b2 (`_masks.LOCUST_SHOT`, W5 WP1), never Steady Shot's d2 b29:
that bit would also fire Cobra Strikes, Wild Quiver, Master Marksman, Piercing Shots and take Cobra Shot's cast cut.
HUNTER_SHOTS holds d1 b2, so Mortal Shots, Ranged Weapon Specialization, Sniper Training and Point of No Escape reach
it. The Steady Shot talents that fit are copied by a hidden clause aura (227272) whose spell modifiers sit on d1 b2;
its C++ reads the player's own ranks (EnchantLocustRanger.h, the COPY_* tables).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, taught_spell

ENCHANT_LOCUST_RANGER = 61
SPELL_LOCUST_RANGER_AURA = 227270
SPELL_LOCUST_SHOT = 227271              # taught: the Nature shot
SPELL_LOCUST_SHOT_TALENTS = 227272      # clause 1's hidden aura: the copied Steady Shot talents on d1 b2
ITEM_SCROLL_LOCUST_RANGER = 79259

HUNTER = 3
LINE_HUNTER_MARKSMANSHIP = 163          # write_class_advancement.SPEC_SKILL_LINES[363]

# The player spells the enchant names (first ranks; one rank each in this fork).
CHIMERA_SHOT = 53209    # Chimera Shot
SERPENT_STING = 1978    # Serpent Sting (on the target)

# Locust Shot's class bit (source/classes/hunter/_masks.py LOCUST_SHOT, d1 b2).
LOCUST_SHOT_MASK_D1 = 0x4

# The Steady Shot talents copied onto d1 b2 (rank ids, live talent_dbc 2026-12-27), per copied modifier. The C++
# (EnchantLocustRanger.h) holds the same table; a test pins both.
COPY_DAMAGE = (                 # SPELLMOD_DAMAGE, percent
    ((19454, 19455, 19456), 0),         # Precise Shots (MM 2,2), effect 1: Steady Shot damage
    ((34455, 34459, 34460), 2),         # Ferocious Inspiration (BM 6,3), effect 3: Arcane Shot and Steady Shot damage
)
COPY_CRIT = (                   # SPELLMOD_CRITICAL_CHANCE, flat
    ((34494, 34496, 202091), 1),        # Survival Instincts (SV 1,3), effect 2: shot critical strike chance
)
COPY_PUSHBACK = (               # SPELLMOD_NOT_LOSE_CASTING_TIME, percent
    ((53620, 53621, 53622), 0),         # Focused Aim (MM 0,1), effect 1: pushback while casting Steady Shot
)

# The spec's numbers [start].
CAST_MS = 1000                  # CastingTimeIndex 4: the core adds 500 ms to a ranged-slot shot, so 1.5 sec live
LIVE_CAST_MS = 1500
COOLDOWN_MS = 8000
WEAPON_PCT = 120                # ranged weapon damage as Nature
MANA_COST_PCT = 5               # Steady Shot's (default: the spec gives none)
CHIMERA_CUT_MS = 2000           # Ascension's 954054
SPELL_LEVEL = 1

# SpellIcon.dbc ids and texture paths (stock icons).
ICON_LOCUST_SHOT = 1771         # Spell_Nature_InsectSwarm
ICON_ENCHANT, TEXTURE = 3961, 'Interface\\Icons\\Ability_Hunter_Pet_Silithid'
VISUAL_LOCUST_SHOT = 3181       # Viper Sting's green shot

LOCUST_SHOT_TEXT = (
    f'Teaches you Locust Shot: a {LIVE_CAST_MS / 1000:g} sec cast you can make while moving, '
    f'{COOLDOWN_MS // 1000} sec cooldown, that deals {WEAPON_PCT}% ranged weapon damage as Nature. It is a hunter '
    'shot and takes your Steady Shot damage, critical strike and pushback talents (Precise Shots, Ferocious '
    'Inspiration, Survival Instincts, Focused Aim). Needs a bow, gun or crossbow.'
)
CHIMERA_TEXT = (
    'Your Locust Shot hits on a target with your Serpent Sting reduce the remaining cooldown of your Chimera Shot by '
    f'{CHIMERA_CUT_MS // 1000} sec.'
)

# Clause 1 Locust Shot, clause 2 the Chimera Shot cut (EnchantLocustRanger.h CLAUSE_LOCUST_SHOT, CLAUSE_CHIMERA_CUT).
# The key ability goes first in `all_of`. Clause 1 needs Chimera Shot: the spec's "Needs" for the enchant.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_LOCUST_RANGER, name='Locust Ranger', item=ITEM_SCROLL_LOCUST_RANGER,
        aura=SPELL_LOCUST_RANGER_AURA, icon=TEXTURE,
        clauses=(
            Clause(LOCUST_SHOT_TEXT, all_of(CHIMERA_SHOT), aura=SPELL_LOCUST_SHOT_TALENTS),
            Clause(CHIMERA_TEXT, all_of(CHIMERA_SHOT, SERPENT_STING)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
# Locust Shot counts as nothing (a new shot; never Steady Shot).
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_LOCUST_RANGER, SPELL_LOCUST_SHOT, HUNTER),
)
