"""
Classless enchants W3, Arcane Thunder Seer: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Arcane Thunder Seer). The spells are
`source/world/mystic_enchants_arcane_thunder_seer.py`, the server side
`src/server/game/Entities/Player/EnchantArcaneThunderSeer.h` and
`src/server/scripts/Custom/custom_enchant_arcane_thunder_seer.cpp`.

Spells 226740-226759 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_p1.arugal import ENCHANT_ARUGAL
from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of, enchant_on

ENCHANT_ARCANE_THUNDER_SEER = 39
SPELL_ARCANE_THUNDER_SEER_AURA = 226740     # the slotted enchant; its removal takes the two buffs away
SPELL_ARCANE_THUNDER = 226741               # the visible Lightning Bolt / Chain Lightning bonus (stacks)
SPELL_THUNDER_SEER = 226742                 # the visible Arcane Missiles channel cut (stacks)
ITEM_SCROLL_ARCANE_THUNDER_SEER = 79226

# The player spells the enchant names (first ranks).
ARCANE_MISSILES = 5143          # Arcane Missiles, the channel (its missile is 7268)
LIGHTNING_BOLT = 403            # Lightning Bolt
CHAIN_LIGHTNING = 421           # Chain Lightning
# Disciple of Arugal's Shadow Missiles (226321, missile 226322) counts as Arcane Missiles, but it is not a rank of 5143,
# so the OR group names the enchant too (Prophet of Wrath does the same).
SHADOW_MISSILES_KNOWN = enchant_on(ENCHANT_ARUGAL)

# The stock spells the scripts hook: the missiles (hits build Arcane Thunder) and the channels (Thunder Seer's spend).
ARCANE_MISSILE = 7268
SHADOW_MISSILE = 226322
SHADOW_MISSILES = 226321
MISSILE_SPELLS = (ARCANE_MISSILE, SHADOW_MISSILE)
CHANNEL_SPELLS = (ARCANE_MISSILES, SHADOW_MISSILES)

# The numbers (CASTER-MAPPING.md section 4; [start] where marked).
THUNDER_PCT_PER_STACK = 10      # [start]
THUNDER_MAX_STACKS = 5
THUNDER_DURATION_S = 15
SEER_CUT_PCT_PER_STACK = 15     # [start]
SEER_MAX_STACKS = 3
SEER_DURATION_S = 20

# SpellIcon.dbc ids and texture paths: Thunderstorm's for the enchant, Arcane Torrent's for Arcane Thunder and Arcane
# Missiles' for Thunder Seer.
ICON, TEXTURE = 3080, 'Interface\\Icons\\Spell_Shaman_ThunderStorm'
ICON_THUNDER = 2281             # Spell_Arcane_ArcaneTorrent
ICON_SEER = 225                 # Spell_Nature_StarFall (Arcane Missiles)

THUNDER_TEXT = (
    f'Each Arcane Missiles hit grants Arcane Thunder, stacking up to {THUNDER_MAX_STACKS} times for '
    f'{THUNDER_DURATION_S} sec. Your next Lightning Bolt or Chain Lightning deals {THUNDER_PCT_PER_STACK}% more damage '
    'for each stack and spends them. Shadow Missiles counts as Arcane Missiles.'
)
SEER_TEXT = (
    f'A Lightning Bolt that spends Arcane Thunder grants Thunder Seer, stacking up to {SEER_MAX_STACKS} times for '
    f'{SEER_DURATION_S} sec. Your next Arcane Missiles channel is {SEER_CUT_PCT_PER_STACK}% shorter for each stack, '
    'with the same number of missiles, and spends them. With Missile Barrage both apply and both are spent: the cuts '
    'multiply.'
)

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_ARCANE_THUNDER_SEER, name='Arcane Thunder Seer', item=ITEM_SCROLL_ARCANE_THUNDER_SEER,
        aura=SPELL_ARCANE_THUNDER_SEER_AURA, icon=TEXTURE,
        clauses=(
            Clause(THUNDER_TEXT,
                   all_of(any_of(ARCANE_MISSILES, SHADOW_MISSILES_KNOWN), any_of(LIGHTNING_BOLT, CHAIN_LIGHTNING))),
            Clause(SEER_TEXT, all_of(any_of(ARCANE_MISSILES, SHADOW_MISSILES_KNOWN), LIGHTNING_BOLT)),
        ),
    ),
)

# The enchant adds no spell the player learns, and none that counts as another.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
