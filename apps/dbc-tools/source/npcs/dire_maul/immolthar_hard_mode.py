"""
Dire Maul build D9H: Chain Him Yourselves, Immol'thar's heroic hard mode (IM9 Forge the Chain, the Summoners as the
supply, IM10 No One Left; .agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md s3.5 D9H digest, s3.7, s7 #15 A;
build spec docs/dungeons/dire-maul-2-west.md "Hard mode" 978-1029 and the Build spec's HM column 1064-1129). WP-D9H owns
this file: the spells 217900-217901 (DireMaulRework.h kSpellsChainHim 217900-217959; ImmoltharHardModeLogic.h names the
same ids) and the creature 301682 (D9 / D9H's 301680-301689; D9 took 301680-301681). The engine side is
modules/mod-dungeon-bosses src/DireMaul/immolthar_hard_mode.cpp (the package D9's boss_immolthar_rework.cpp asks for at
an armed pull). The human's Forge the Chain cast (217225), its marker (217226) and the bots' dwell anchor (301621) are
KT-DM's (kit.py), not declared here; the pylon objects and every other hard mode number are D9's (immolthar.py).

- 301682 Forge Heat: an invisible helper floating on each Binding Pylon (the fight's Summon at the pull, despawned by
  D9's cleanup) that throws the heated chain (217901) onto whoever forges that pylon.

Spells:

  217900  Forge the Chain    IM9 12% of the reference row a second to a player forging (Arcane; the script's value)
  217901  Heated Chain       IM9 the chain heating from the pylon onto the forger (a look the script keeps up)
  217902-217959 spare

Visual ids are WP-V's (._visuals IM_*); every look is unconfirmed until seen in game. No text (D9's rev carries the
Summoners' hard mode lines; the snap emote's count is built at run time).
"""

from lib.dsl import AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ATTR3_ALWAYS_HIT,
    RESOLVE_RAW,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_model, creature_template, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    DISPLAY_INVISIBLE_STALKER,
    KIT_HELPER,
    TARGET_UNIT_TARGET_ANY,
    kit_raw,
)
from ._visuals import IM_CHAIN_HEAT

_D9H = 'Dire Maul build WP-D9H (Chain Him Yourselves, Immol\'thar\'s hard mode)'
_SCRIPT_EXACT = f'{_D9H}: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn)'

# --- ids (ImmoltharHardModeLogic.h ChainHimSpells, ChainHimCreatures) -------------------------------------------------

NPC_FORGE_HEAT = 301682
(SPELL_FORGE_BURN, SPELL_FORGE_HEAT) = range(217900, 217902)
SPELLS_USED = 2

# --- numbers (ImmoltharHardModeLogic.h Tune; the test pins them) ------------------------------------------------------

FORGE_BURN_PCT = 12                 # kForgeBurnPct, a second
HEAT_CHANNEL_MS = 10000             # kHeatChannelMs: the script recasts the look while the forge runs

# --- engine values (SharedDefines.h, SpellAuraDefines.h) --------------------------------------------------------------

_ATTR0_DO_NOT_DISPLAY = 0x00000080
_ATTR1_IS_CHANNELED = 0x00000004
_ATTR3_SUPPRESS_CASTER_PROCS = 0x00080000
_ATTR3_SUPPRESS_TARGET_PROCS = 0x00100000
_ATTR5_ALLOW_ACTION_DURING_CHANNEL = 0x00000001
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_ATTR7_DONT_CAUSE_SPELL_PUSHBACK = 0x00000040     # SharedDefines.h; Unit::DealDamage skips Spell::Delayed

_ICON_CHAINS = 2126                 # Arcane Chains 45630 (D9's chain icon)

# --- the creature -----------------------------------------------------------------------------------------------------

forge_heat_301682 = creature_template(
    NPC_FORGE_HEAT, 'Forge Heat',
    **{**KIT_HELPER, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1, 'ScriptName': ''},
)
creature_model(NPC_FORGE_HEAT, display_id=DISPLAY_INVISIBLE_STALKER)

# --- IM9 Forge the Chain ----------------------------------------------------------------------------------------------

forge_burn_217900 = spell(
    id=SPELL_FORGE_BURN, name='Forge the Chain', school=School.ARCANE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)],
    spell_icon_id=_ICON_CHAINS,
    notes=f'{_D9H}, IM9: while a player forges a dark Binding Pylon (a human\'s 5 s Forge the Chain cast 217225, or '
          'the bot holding the named pylon\'s held Soak), Immol\'thar burns them for 12% of the reference row at once '
          'and every second after (five ticks, 60%), the tank row on the tank. The script\'s amount (CastCustomSpell, '
          'RefFlatOn with him as the owner, rule 2) with the resolve attribute set: no caster modifiers, never misses, '
          'never redirected or reflected. It never pushes back the forger\'s cast (R-1-W m1: each tick delayed '
          'Forge the Chain 500 ms, a sixth tick, 72%).',
    raw_overrides=kit_raw('The chain burns as it is forged.', **RESOLVE_RAW,
                          AttributesEx7=_ATTR7_DONT_CAUSE_SPELL_PUSHBACK),
)

forge_heat_217901 = spell(
    id=SPELL_FORGE_HEAT, name='Heated Chain', school=School.ARCANE, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES | _ATTR0_DO_NOT_DISPLAY, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=HEAT_CHANNEL_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_CHAINS,
    notes=f'{_D9H}, IM9: the pylon\'s heat stalker (301682) channels the red chain onto the player forging it while '
          'the forge runs (the script keeps it up each 250 ms poll and interrupts it when the forge ends). A look '
          'only: the DUMMY aura has no handler and is hidden. V IM_CHAIN_HEAT (SV 94013, the Scourge Hook channel '
          'with a red chain; the digest\'s "chain heating"). Dropped on a map change.',
    raw_overrides=kit_raw('The chain heats.', CastingTimeIndex=1, InterruptFlags=0, ChannelInterruptFlags=0,
                          AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS | _ATTR3_SUPPRESS_TARGET_PROCS | ATTR3_ALWAYS_HIT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AttributesEx5=_ATTR5_ALLOW_ACTION_DURING_CHANNEL,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP, SpellVisualID_1=IM_CHAIN_HEAT),
)
