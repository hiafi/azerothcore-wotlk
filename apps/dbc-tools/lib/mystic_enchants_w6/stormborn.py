"""
Classless enchants W6, Stormborn (epic): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 5, Stormborn (epic), and decision 8 A: the
Elemental Mastery, Shamanism and "Air Ascendancy" parts key on Shamanistic Rage). The spells are
`source/world/mystic_enchants_stormborn.py`, the server side `src/server/game/Entities/Player/EnchantStormborn.h` and
`src/server/scripts/Custom/custom_enchant_stormborn.cpp`.

Spells 227490-227509 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_STORMBORN = 72
SPELL_STORMBORN_AURA = 227490
SPELL_STORMBORN_COOLDOWN = 227491   # clause 1's hidden aura: Stormstrike's cooldown -3 sec
SPELL_STORMBORN_HASTE = 227492      # the buff Shamanistic Rage gives: 15% melee haste
SPELL_RAGING_GALE = 227493          # the Nature cone Stormstrike sends during Shamanistic Rage
ITEM_SCROLL_STORMBORN = 79270

# The player spells the enchant names (first ranks).
STORMSTRIKE = 17364         # Stormstrike
SHAMANISTIC_RAGE = 30823    # Shamanistic Rage (decision 8 A)
LIGHTNING_SHIELD = 324      # Lightning Shield; its orb is 26364
LIGHTNING_SHIELD_ORB = 26364
MAELSTROM_WEAPON = 51528    # Maelstrom Weapon, the talent (rank 1); the buff is 53817
LIGHTNING_BOLT = 403        # Lightning Bolt
CHAIN_LIGHTNING = 421       # Chain Lightning
ENERGY_BOLT = 226781        # Elemental Destruction's taught twin of Lightning Bolt

FAMILY_SHAMAN = 11
STORMSTRIKE_COOLDOWN_MASK_D1 = 0x1000000    # Stormstrike 17364's own bit (d1 b24); d1 0x10 is shared with the strikes

# The numbers (MELEE-MAPPING section 5; [start] where marked).
STORMSTRIKE_COOLDOWN_CUT_MS = 3000  # 8 sec to 5 sec
RAGE_HASTE_PCT = 15
RAGE_DURATION_MS = 15000            # Shamanistic Rage's (DurationIndex 8); the buff is cut to the rage's time left
CONE_AP_POTENCY = 40.0              # [start] attack power only (decision 2)
CONE_FULL_TARGETS = 5               # default falloff: past 5 targets each takes 5/N, so the total stays at 5 targets'
CONE_RADIUS_YARDS = 8.0             # default: a melee cleave's reach (Lava Sweep's)
SHIELD_CUT_MS = 5000
SHIELD_CUT_LIMIT_S = 5              # default: at most one Lightning Shield cut every 5 sec
MAELSTROM_CUT_MS = 3000             # [start]
MAELSTROM_CUT_STACKS = 3
MAELSTROM_PCT_PER_STACK = 10
SPELL_LEVEL = 40                    # Stormstrike's (the cone's potency anchor)

ICON, TEXTURE = 2024, 'Interface\\Icons\\Spell_Nature_ShamanRage'

COOLDOWN_TEXT = f'Stormstrike\'s cooldown is {STORMSTRIKE_COOLDOWN_CUT_MS // 1000} sec shorter.'
HASTE_TEXT = f'Shamanistic Rage also increases your melee haste by {RAGE_HASTE_PCT}%.'
CONE_TEXT = ('While Shamanistic Rage is active, Stormstrike also deals Nature damage to every enemy in a cone in front '
             f'of you, less to each when it hits more than {CONE_FULL_TARGETS}.')
SHIELD_TEXT = (f'Lightning Shield damage reduces the cooldown of Shamanistic Rage by {SHIELD_CUT_MS // 1000} sec, at '
               f'most once every {SHIELD_CUT_LIMIT_S} sec.')
MAELSTROM_CUT_TEXT = (f'Casting Lightning Bolt or Chain Lightning with {MAELSTROM_CUT_STACKS} or more stacks of '
                      'Maelstrom Weapon reduces the cooldown of Shamanistic Rage by '
                      f'{MAELSTROM_CUT_MS // 1000} sec.')
MAELSTROM_DAMAGE_TEXT = (f'Lightning Bolt and Chain Lightning deal {MAELSTROM_PCT_PER_STACK}% more damage for each '
                         'stack of Maelstrom Weapon they spend.')

# The enchant aura's tooltip (550 characters at most with the damage written out): the six clauses, shorter.
AURA_TEXT = (
    f'Stormstrike\'s cooldown is {STORMSTRIKE_COOLDOWN_CUT_MS // 1000} sec shorter. Shamanistic Rage also gives '
    f'{RAGE_HASTE_PCT}% melee haste, and while it lasts Stormstrike deals Nature damage in a cone in front of you '
    f'(less each past {CONE_FULL_TARGETS} targets). Lightning Shield damage cuts Shamanistic Rage\'s cooldown by '
    f'{SHIELD_CUT_MS // 1000} sec, once per {SHIELD_CUT_LIMIT_S} sec; Lightning Bolt or Chain Lightning cast with '
    f'{MAELSTROM_CUT_STACKS}+ Maelstrom Weapon cuts it by {MAELSTROM_CUT_MS // 1000} sec. Each Maelstrom Weapon stack '
    f'spent adds {MAELSTROM_PCT_PER_STACK}% to Lightning Bolt and Chain Lightning.'
)

CLAUSE_COOLDOWN = 1
CLAUSE_HASTE = 2
CLAUSE_CONE = 3
CLAUSE_SHIELD_CUT = 4
CLAUSE_MAELSTROM_CUT = 5
CLAUSE_MAELSTROM_DAMAGE = 6

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_STORMBORN, name='Stormborn', item=ITEM_SCROLL_STORMBORN,
        aura=SPELL_STORMBORN_AURA, icon=TEXTURE,
        clauses=(
            Clause(COOLDOWN_TEXT, all_of(STORMSTRIKE), aura=SPELL_STORMBORN_COOLDOWN),
            Clause(HASTE_TEXT, all_of(SHAMANISTIC_RAGE)),
            Clause(CONE_TEXT, all_of(STORMSTRIKE, SHAMANISTIC_RAGE)),
            Clause(SHIELD_TEXT, all_of(SHAMANISTIC_RAGE, LIGHTNING_SHIELD)),
            Clause(MAELSTROM_CUT_TEXT,
                   all_of(SHAMANISTIC_RAGE, MAELSTROM_WEAPON, any_of(LIGHTNING_BOLT, CHAIN_LIGHTNING))),
            Clause(MAELSTROM_DAMAGE_TEXT, all_of(MAELSTROM_WEAPON, any_of(LIGHTNING_BOLT, CHAIN_LIGHTNING))),
        ),
    ),
)

# The spells the enchant adds: none is taught; the cone and the haste buff count as no other spell.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()

# The second bindings on stock and twin spells (source/world/mystic_enchants_stormborn.py).
BOLT_SPELLS = (LIGHTNING_BOLT, CHAIN_LIGHTNING, ENERGY_BOLT)
