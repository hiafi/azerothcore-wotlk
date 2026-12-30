"""
Classless enchants W10, Steward of Eternity: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md` section 4, Steward of Eternity (Discipline x
Arcane Missiles)). The spells are `source/world/mystic_enchants_steward_of_eternity.py`, the server side
`src/server/game/Entities/Player/EnchantStewardOfEternity.h` and
`src/server/scripts/Custom/custom_enchant_steward_of_eternity.cpp`.

Spells 228240-228259 (`reservations.mystic_enchants_4`).
"""

from __future__ import annotations

from lib.mystic_enchants_kit import MAGE, PRIEST
from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, taught_spell

ENCHANT_STEWARD_OF_ETERNITY = 96
SPELL_STEWARD_OF_ETERNITY_AURA = 228240     # the slotted enchant; its proc row is Align's Missile Barrage roll
SPELL_ALIGN = 228241                        # taught: counts as Flash Heal 2061
SPELL_ALIGNED = 228242                      # the mark Align leaves
SPELL_TIME_BIND = 228243                    # taught: counts as Renew 139
SPELL_TIME_BOUND = 228244                   # the bond: one ally, stores the damage it takes
SPELL_TIME_BIND_HOT = 228245                # what the bond pays when it ends
SPELL_SYNCHRONIZE = 228246                  # taught: counts as Arcane Missiles 5143
SPELL_SYNCHRONIZE_HEAL = 228247             # one ally's heal of one tick
SPELL_SYNCHRONIZE_CHARGES = 228248
SPELL_SYNCHRONIZE_RECHARGE = 228249
SPELL_TEMPORAL_DISTORTION = 228250
SPELL_ETERNITY = 228251
SPELL_ETERNITY_WAVE = 228252                # one ally's heal of one wave
ITEM_SCROLL_STEWARD_OF_ETERNITY = 79309

# The player spells the enchant names.
BORROWED_TIME = 52795                       # Borrowed Time (first rank: any rank meets the requirement)
BORROWED_TIME_BUFFS = (59887, 59888, 59889)
FLASH_HEAL = 2061
RENEW = 139
ARCANE_MISSILES = 5143
MISSILE_BARRAGE_BUFF = 44401

# The numbers (mapping section 4; [start] where marked).
ALIGN_CAST_MS = 1800
ALIGN_POTENCY = 69.774                      # [start] Flash Heal's
ALIGN_MANA_PCT = 18                         # [start] Flash Heal's
ALIGN_ENERGY = 10
ALIGNED_DURATION_S = 8
TIME_BIND_MANA_PCT = 13                     # [start]
TIME_BIND_ENERGY = 30
TIME_BIND_COOLDOWN_S = 6
TIME_BIND_DURATION_S = 6
TIME_BIND_STORE_PCT = 30
TIME_BIND_POTENCY = 45.0                    # [start] the whole heal over time, not a tick
TIME_BIND_HOT_S = 6
TIME_BIND_HOT_TICK_S = 3                    # Ascension's
SYNC_CHANNEL_S = 4
SYNC_TICK_S = 1
SYNC_MANA_PCT = 18                          # [start]
SYNC_ENERGY = 70
SYNC_CHARGES = 2
SYNC_RECHARGE_S = 6
SYNC_POTENCY = 40.0                         # [start]
SYNC_FULL_ALLIES = 5
SYNC_RANGE_YARDS = 40
DISTORTION_REGEN_PCT = 20
DISTORTION_MAX = 20
DISTORTION_DURATION_S = 30
ETERNITY_BASE_MS = 2000
ETERNITY_MS_PER_STACK = 600
ETERNITY_WAVE_MS = 1500
ETERNITY_POTENCY = 40.0                     # [start]
ETERNITY_PCT_PER_STACK = 25
ETERNITY_MANA_PCT = 5                       # of missing mana, per wave
ETERNITY_REGEN_PCT = 250
ETERNITY_HASTE_PCT = 20
ETERNITY_RANGE_YARDS = 30
RANGE_YARDS = 40                            # Flash Heal's and Renew's
SPELL_LEVEL = 20                            # Flash Heal's, the potency anchor of all heals

ICON, TEXTURE = 2899, 'Interface\\Icons\\Spell_Holy_BorrowedTime'
ICON_ALIGN = 1957                           # Spell_Arcane_Arcane03
ICON_TIME_BIND = 1784                       # INV_Misc_PocketWatch_01
ICON_SYNCHRONIZE = 1961                     # Spell_Arcane_Arcane02
ICON_DISTORTION = 58                        # Spell_Nature_TimeStop
ICON_ETERNITY = 1701                        # INV_Misc_Head_Dragon_Bronze

HEALS_TEXT = (
    'You learn Align, Time-bind and Synchronize, three Arcane heals. Besides mana they drain '
    f'{ALIGN_ENERGY}, {TIME_BIND_ENERGY} and {SYNC_ENERGY} energy, or what is left if you have less. Each one grants '
    'you Borrowed Time at the rank of your talent. Align can trigger Missile Barrage as Arcane Blast does, and '
    'Synchronize uses it.'
)
ETERNITY_TEXT = (
    f'Align, Time-bind and Synchronize add a stack of Temporal Distortion, up to {DISTORTION_MAX}. Each stack lowers '
    f'your energy regeneration by {DISTORTION_REGEN_PCT}%: at 5 stacks it stops, and from 6 stacks your energy drains '
    'by itself. When your energy reaches 0, whatever emptied it, all stacks are spent to release Eternity: waves that '
    'heal injured allies around you and restore your mana, stronger and longer with more stacks. '
    'While it lasts, your heals add no stacks. '
    f'More than {SYNC_FULL_ALLIES} allies share the total.'
)

# 1-based, the order of the clauses (EnchantStewardOfEternity.h Clauses).
CLAUSE_HEALS, CLAUSE_ETERNITY = 1, 2

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_STEWARD_OF_ETERNITY, name='Steward of Eternity', item=ITEM_SCROLL_STEWARD_OF_ETERNITY,
        aura=SPELL_STEWARD_OF_ETERNITY_AURA, icon=TEXTURE,
        clauses=(
            Clause(HEALS_TEXT, all_of(BORROWED_TIME)),
            Clause(ETERNITY_TEXT, all_of(BORROWED_TIME)),
        ),
    ),
)

ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_STEWARD_OF_ETERNITY, SPELL_ALIGN, PRIEST, original=FLASH_HEAL),
    taught_spell(ENCHANT_STEWARD_OF_ETERNITY, SPELL_TIME_BIND, PRIEST, original=RENEW),
    taught_spell(ENCHANT_STEWARD_OF_ETERNITY, SPELL_SYNCHRONIZE, MAGE, original=ARCANE_MISSILES),
)
