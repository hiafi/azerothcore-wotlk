"""
Dire Maul build WP-D9: Immol'thar (11496), "The Unchained", normal, heroic and the hard mode's D9 column
(.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md s3.5 D9 digest, s3.6, s3.7, s3.8; build spec
docs/dungeons/dire-maul-2-west.md "Immol'thar", IM1-IM11; hub rulings 51-59, 62). WP-D9 owns this file: its spells sit
in kSpellsImmolthar 217840-217899 (modules/mod-dungeon-bosses src/DireMaul/DireMaulRework.h); ImmoltharLogic.h names
the same ids at the same offsets (lib/test_dire_maul_immolthar.py pins both sides). Chain Him Yourselves (D9H) is
immolthar_hard_mode.py (kSpellsChainHim).

- 11496 Immol'thar: boss_immolthar_rework (boss_columns: SmartAI off, this WP's rev drops his nine SmartAI rows;
  HealthModifier for 240,000 on the level 61 class 1 base 3,144; heroic 340,000 is WP-H's; the hard mode's 630,000
  the script sets; immunity set -251 kept). DamageModifier stays the stock 8 (his melee).
- 11466 Highborne Summoner (18 on the ring): npc_dm_highborne_summoner, SmartAI off (their stock attack on him goes:
  this WP's rev drops their four rows), friendly, not attackable and not selectable: scenery the script kills as the
  chains go and stands back up at the encounter's end.
- 301680 Binding Pylon: the trigger on each pylon object that channels the chain beam into him (a kit helper).
- 301681 Eye of Immol'thar: IM3's add (npc_dm_eye_of_immolthar): 5,000 (heroic 5,000, hard mode 6,000: the script
  sets them), rooted, a demon, no melee. The stock Eye 14396 keeps its own script.

Spells. His hits are a percent of the reference row (the tank row on the tank): the lanes and circles through the
registry (resolve copies), the gaze's and the Bite's ticks by script (exact amounts, CastCustomSpell). Every damage
spell ignores caster modifiers (rule 2). No kick list: every bar must land (InterruptFlags 0).

  217840  Binding Chain           IM1 a pylon trigger's channel into him (V IM_CHAIN, SV 12814)
  217841  Chain Heat              IM2 the chain glows red for the 3 s strain (V IM_CHAIN_HEAT, SV 94013)
  217842  Strain                  IM2 his 3 s bar (not kickable)
  217843  Chain Snap              IM2 the 6 yd lane's hit, 60% / 70% / 70% (resolve copy, Physical)
  217844  Chain Snap              IM2 the shatter at the pylon (V IM_SNAP, SV 8097)
  217845  Withering Gaze          IM3 an Eye's channel on its player: 40% slower movement, 50% slower casts (V IM_GAZE)
  217846  Withering Gaze          IM3 the gaze's 1 s tick (Shadow, by script)
  217847  Infected Bite           IM4 the Disease: 10 s, more physical damage taken (the script sets it) (V IM_BITE)
  217848  Infected Bite           IM4 the Bite's 2 s tick (Nature, by script)
  217849  Portal of Immol'thar    IM5 the 6 yd circle's hit, 50% / 70% / 80% (resolve copy, Shadow)
  217850  Portal of Immol'thar    IM5 the throw's look on a caught player (V IM_PORTAL, SV 681)
  217851  Trample                 IM6 his 3 s bar (not kickable)
  217852  Trample                 IM6 a stomp's hit, 60% / 80% / 90% (resolve copy, Physical)
  217853  Trample                 IM6 the stomp ring (V IM_TRAMPLE, SV 8083; never SV 672)
  217854  Frenzy                  IM7 damage and attack speed by count (the script sets them), +15% size (V IM_FRENZY)
  217855  Unbound Fury            IM11 the no-reach pulse, 30% (resolve copy, Shadow)
  217856  Unbound Fury            IM11 the pulse ring on him (V IM_PULSE, SV 90753)
  217857-217899 spare.

Visual ids are WP-V's (._visuals; every look is unconfirmed until seen in game).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ATTR3_ALWAYS_HIT,
    IMMUNITY_BOSS_STUN,
    RESOLVE_RAW,
    TARGET_UNIT_TARGET_ENEMY,
    self_visual,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell
from lib.heroic_templates import health_modifier

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    DISPLAY_INVISIBLE_STALKER,
    FACTION_FRIENDLY,
    KIT_CREATURE,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_DEMON,
    boss_columns,
    heroic_entry,
    cast_bar,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    DISPLAY_EYE,
    IM_BITE,
    IM_CHAIN,
    IM_CHAIN_HEAT,
    IM_FRENZY,
    IM_GAZE,
    IM_PORTAL,
    IM_PULSE,
    IM_SNAP,
    IM_TRAMPLE,
)

_D9 = 'Dire Maul build WP-D9 (Immol\'thar)'

# --- ids (ImmoltharLogic.h ImmoltharSpells, ImmoltharCreatures: the same names at the same offsets) -------------------

IMMOLTHAR = 11496
HIGHBORNE_SUMMONER = 11466
NPC_PYLON_TRIGGER = 301680
NPC_EYE = 301681

(SPELL_CHAIN_BEAM, SPELL_CHAIN_HEAT, SPELL_STRAIN, SPELL_SNAP_HIT, SPELL_SNAP_LOOK, SPELL_GAZE, SPELL_GAZE_TICK,
 SPELL_BITE, SPELL_BITE_TICK, SPELL_PORTAL_HIT, SPELL_PORTAL_LOOK, SPELL_TRAMPLE_CAST, SPELL_TRAMPLE_HIT,
 SPELL_TRAMPLE_LOOK, SPELL_FRENZY, SPELL_PULSE_HIT, SPELL_PULSE_LOOK) = range(217840, 217857)
SPELLS_USED = 17

# --- numbers (ImmoltharLogic.h Tune; the test pins them) --------------------------------------------------------------

BASE_HP_61_ELITE = 3144             # creature_classlevelstats level 61, class 1, basehp0 (his row)
BASE_HP_60 = 3052                   # level 60, class 1 (the Eye's row)
BOSS_HEALTH = 240000
EYE_HEALTH = 5000                   # heroic 5,000, hard mode 6,000: the script sets them (Tune::kEyeHealth)
STRAIN_MS = 3000
TRAMPLE_CAST_MS = 3000
BITE_MS = 10000
GAZE_SLOW_PCT = 40
GAZE_CAST_SLOW_PCT = 50
FRENZY_SCALE_PCT = 15
CHANNEL_MS = 60000                  # the beams and the gaze: the script recasts them every second (60 s caps a loss)
CHAIN_HEAT_MS = 4000                # the strain's glow (3 s) with a second to spare; the snap interrupts it

# --- engine values (SharedDefines.h, SpellAuraDefines.h) --------------------------------------------------------------

_SCHOOL_MASK_ALL = 127
_SCHOOL_MASK_PHYSICAL = 1
_DISPEL_DISEASE = 3
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # leaving Dire Maul drops it
_FLAGS_EXTRA_NO_XP = 0x40
_UNIT_FLAG_NON_ATTACKABLE = 0x00000002
_UNIT_FLAG_NOT_SELECTABLE = 0x02000000
_ATTR1_IS_CHANNELED = 0x00000004
_ATTR3_SUPPRESS_CASTER_PROCS = 0x00080000
_ATTR3_SUPPRESS_TARGET_PROCS = 0x00100000
_ATTR5_ALLOW_ACTION_DURING_CHANNEL = 0x00000001

_SCRIPT_PCT = f'{_D9}: a flat percent modifier set by the script (CastCustomSpell base point), not a damage value'
_SCRIPT_EXACT = f'{_D9}: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn)'
_FIXED_PCT = f'{_D9}: a flat percent modifier, not a damage value'

# Icons of the stock spells each one stands in for (stock Spell.dbc SpellIconID).
_ICON_TRAMPLE = 168             # Trample 5568
_ICON_BITE = 1614               # Infected Bite 16128
_ICON_PORTAL = 1480             # Portal of Immol'thar 22950
_ICON_EYE = 210                 # Eye of Immol'thar 22899
_ICON_FRENZY = 95               # Frenzy 8269
_ICON_CHAINS = 2126             # Arcane Chains 45630

# --- the creatures ----------------------------------------------------------------------------------------------------

immolthar_11496 = creature_template_columns(
    IMMOLTHAR, **boss_columns('boss_immolthar_rework', health_modifier(BASE_HP_61_ELITE, BOSS_HEALTH),
                              CreatureImmunitiesId=-251),
)

highborne_summoner_11466 = creature_template_columns(
    HIGHBORNE_SUMMONER, ScriptName='npc_dm_highborne_summoner', AIName='', faction=FACTION_FRIENDLY,
    unit_flags=_UNIT_FLAG_NON_ATTACKABLE | _UNIT_FLAG_NOT_SELECTABLE,
)

pylon_trigger_301680 = creature_template(
    NPC_PYLON_TRIGGER, 'Binding Pylon',
    **{**KIT_HELPER, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1, 'ScriptName': ''},
)
creature_model(NPC_PYLON_TRIGGER, display_id=DISPLAY_INVISIBLE_STALKER)

eye_301681 = creature_template(
    NPC_EYE, 'Eye of Immol\'thar',
    **{**KIT_CREATURE, 'type': TYPE_DEMON, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1,
       'HealthModifier': health_modifier(BASE_HP_60, EYE_HEALTH), 'DamageModifier': 0.0,
       'detection_range': 0.0, 'CreatureImmunitiesId': IMMUNITY_BOSS_STUN, 'flags_extra': _FLAGS_EXTRA_NO_XP,
       'lootid': 0, 'ScriptName': 'npc_dm_eye_of_immolthar', 'difficulty_entry_1': heroic_entry(NPC_EYE)},
)
creature_model(NPC_EYE, display_id=DISPLAY_EYE)


def _channel(spell_id: int, name: str, school: School, visual: int, duration_ms: int, notes: str, desc: str):
    """A beam the script keeps up (the Lethtendris Flow pattern): IS_CHANNELED + NO_THREAT, ignores LoS, suppresses
    procs, always hits, ALLOW_ACTION_DURING_CHANNEL, no interrupt flags, a DUMMY aura with no handler."""
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=_ICON_CHAINS, notes=notes,
        raw_overrides=kit_raw(desc, 'Bound.', CastingTimeIndex=1, InterruptFlags=0, AuraInterruptFlags=0,
                              ChannelInterruptFlags=0, AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT,
                              AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                              AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS | _ATTR3_SUPPRESS_TARGET_PROCS
                              | ATTR3_ALWAYS_HIT,
                              AttributesEx4=ATTR4_NO_CAST_LOG, AttributesEx5=_ATTR5_ALLOW_ACTION_DURING_CHANNEL,
                              SpellVisualID_1=visual),
    )


def _script_hit(spell_id: int, name: str, school: School, desc: str, notes: str, icon: int, visual: int = 0):
    """A hit whose amount the script sets (CastCustomSpell base point 0, DieSides 0: exact; RefFlatOn of the reference
    row, the tank row on the tank) with the resolve attribute set (the Hydrospawn pattern)."""
    raw = kit_raw(desc, **RESOLVE_RAW)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


# --- IM1 / IM2 the chains ---------------------------------------------------------------------------------------------

chain_beam_217840 = _channel(
    SPELL_CHAIN_BEAM, 'Binding Chain', School.ARCANE, IM_CHAIN, CHANNEL_MS,
    f'{_D9}, IM1: each Binding Pylon\'s trigger (301680) channels it into him while its chain holds (normal and '
    'heroic from the pull; the hard mode while a forged chain holds; out of combat the idle look). The script recasts '
    'it every second. The thick iron chain (V IM_CHAIN, SV 12814; SV 10175 would put EnslaveDemon on him five times).',
    'A chain of the Shen\'dralar binding.',
)

chain_heat_217841 = _channel(
    SPELL_CHAIN_HEAT, 'Chain Heat', School.FIRE, IM_CHAIN_HEAT, CHAIN_HEAT_MS,
    f'{_D9}, IM2: the chain glows red from the pylon to him for the 3 s strain (the trigger swaps its beam for this); '
    'the snap interrupts it. V IM_CHAIN_HEAT (SV 94013, a DBC copy of the hook chain with Beam_FireRed; optional: the '
    'red lane is the warning).',
    'The chain strains.',
)

strain_217842 = cast_bar(
    SPELL_STRAIN, 'Strain', STRAIN_MS, 'Strains against a chain.',
    f'{_D9}, IM2: his 3 s bar as a chain is about to break (normal and heroic at 90 / 75 / 60 / 45 / 30% health; the '
    'hard mode 20 s after a chain is forged), with his strain emote. Not kickable (it must land). The 6 yd lane '
    '(217843) is the registry\'s, registered with the bar (tag 547).',
    icon=_ICON_CHAINS,
)

snap_hit_217843 = resolve_copy(
    SPELL_SNAP_HIT, 'Chain Snap', School.NORMAL, 'Whipped by a breaking chain.',
    f'{_D9}, IM2: the lane 6 yd wide from him to the chain\'s pylon (at least 6 yd long), 60% / 70% / 70% of the '
    'reference row, the tank included. Copy of the resolve spell (Physical).',
    icon=_ICON_CHAINS,
)

snap_look_217844 = self_visual(
    SPELL_SNAP_LOOK, 'Chain Snap', IM_SNAP,
    f'{_D9}, IM2: the pylon trigger\'s shatter as the chain breaks (V IM_SNAP, SV 8097). Visual only.',
    icon=_ICON_CHAINS,
)

# --- IM3 the Eyes -----------------------------------------------------------------------------------------------------

gaze_217845 = spell(
    id=SPELL_GAZE, name='Withering Gaze', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=CHANNEL_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DECREASE_SPEED,
                    base_points=-GAZE_SLOW_PCT - 1, die_sides=1, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_FIXED_PCT),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_CASTING_SPEED_NOT_STACK,
                    base_points=-GAZE_CAST_SLOW_PCT - 1, die_sides=1, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_FIXED_PCT)],
    spell_icon_id=_ICON_EYE,
    notes=f'{_D9}, IM3: an Eye of Immol\'thar\'s channel on its player (the tank included) until the Eye dies: 40% '
          'slower movement and 50% slower casts (the stock Eye 22909\'s slow). The damage is the script\'s tick '
          '(217846). No mechanic and no dispel type: kill the Eye (rule 27). The Eye Beam (V IM_GAZE, SV 10902; '
          'never SV 7434, a hand glow). The hard mode\'s Forge the Chain skips players carrying it.',
    raw_overrides=kit_raw('Gazes at a player.', 'Movement slowed by $s1%. Casting slowed by $s2%.',
                          CastingTimeIndex=1, InterruptFlags=0, ChannelInterruptFlags=0,
                          AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS | _ATTR3_SUPPRESS_TARGET_PROCS | ATTR3_ALWAYS_HIT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AttributesEx5=_ATTR5_ALLOW_ACTION_DURING_CHANNEL,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP, SpellVisualID_1=IM_GAZE),
)

gaze_tick_217846 = _script_hit(
    SPELL_GAZE_TICK, 'Withering Gaze', School.SHADOW, 'Withered by the Eye\'s gaze.',
    f'{_D9}, IM3: the gaze\'s tick every second from the Eye to its player: 4% of the reference row, rising 4% every '
    '3 s (heroic and hard mode 6% and 6%), the tank row on the tank. An Eye left alive is a player\'s health in about '
    '11 s with no healing.',
    _ICON_EYE,
)

# --- IM4 Infected Bite ------------------------------------------------------------------------------------------------

bite_217847 = spell(
    id=SPELL_BITE, name='Infected Bite', school=School.NATURE, dispel=_DISPEL_DISEASE, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=BITE_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN, base_points=0,
                    die_sides=0, misc_value=_SCHOOL_MASK_PHYSICAL, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_SCRIPT_PCT)],
    spell_icon_id=_ICON_BITE,
    notes=f'{_D9}, IM4: every 20 s on the tank, 10 s: 30% more physical damage taken (heroic and hard mode 40%, +10% a '
          'count past one; the script sets it), and the script\'s tick (217848) every 2 s while it lasts. It does '
          'not stack and ends before the next. A Disease: a paladin\'s Cleanse ends the window early (rewarded, '
          'never required). The stock Bite\'s look (V IM_BITE, SV 717).',
    raw_overrides=kit_raw('Bites the tank.', 'Physical damage taken increased by $s1%.', instant=True,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx3=ATTR3_ALWAYS_HIT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP, SpellVisualID_1=IM_BITE),
)

bite_tick_217848 = _script_hit(
    SPELL_BITE_TICK, 'Infected Bite', School.NATURE, 'The infection spreads.',
    f'{_D9}, IM4: the Bite\'s tick every 2 s on the bitten tank: 9% of the tank row (heroic and hard mode 12%, +3% a '
    'count past one). Stops when the Bite ends or is cleansed.',
    _ICON_BITE,
)

# --- IM5 the Portals --------------------------------------------------------------------------------------------------

portal_hit_217849 = resolve_copy(
    SPELL_PORTAL_HIT, 'Portal of Immol\'thar', School.SHADOW, 'Pulled through a portal.',
    f'{_D9}, IM5: a 6 yd circle under the count of players (the tank included), 2 s warning, 50% / 70% / 80% of the '
    'reference row (tag 545); the script throws anyone caught over him to land at his feet. Copy of the resolve '
    'spell (Shadow).',
    icon=_ICON_PORTAL,
)

portal_look_217850 = self_visual(
    SPELL_PORTAL_LOOK, 'Portal of Immol\'thar', IM_PORTAL,
    f'{_D9}, IM5: on a caught player as the throw starts (V IM_PORTAL, SV 681, the stock Portal\'s teleport). Visual '
    'only.',
    icon=_ICON_PORTAL, school=School.SHADOW,
)

# --- IM6 Trample ------------------------------------------------------------------------------------------------------

trample_cast_217851 = cast_bar(
    SPELL_TRAMPLE_CAST, 'Trample', TRAMPLE_CAST_MS, 'Tramples everything around him.',
    f'{_D9}, IM6: his 3 s bar 4 s after each Portal beat once the Limbs are loose. Not kickable (rule 15: a refused '
    'bar retries each second). The stomps (217852) are the registry\'s circles on him, the count of them 2 s apart, '
    '10 yd and 3 yd wider each (tag 546).',
    icon=_ICON_TRAMPLE,
)

trample_hit_217852 = resolve_copy(
    SPELL_TRAMPLE_HIT, 'Trample', School.NORMAL, 'Trampled.',
    f'{_D9}, IM6: a stomp round him, 60% / 80% / 90% of the reference row, the tank included. Copy of the resolve '
    'spell (Physical).',
    icon=_ICON_TRAMPLE,
)

trample_look_217853 = self_visual(
    SPELL_TRAMPLE_LOOK, 'Trample', IM_TRAMPLE,
    f'{_D9}, IM6: the stomp ring as each stomp lands (V IM_TRAMPLE, SV 8083; never SV 672, the stock Trample\'s taunt '
    'glyph). Visual only.',
    icon=_ICON_TRAMPLE,
)

# --- IM7 Frenzy -------------------------------------------------------------------------------------------------------

frenzy_217854 = spell(
    id=SPELL_FRENZY, name='Frenzy', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, base_points=0,
                    die_sides=0, misc_value=_SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded=_SCRIPT_PCT),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_MELEE_HASTE, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_SCRIPT_PCT),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_SCALE, base_points=FRENZY_SCALE_PCT - 1,
                    die_sides=1, implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_FIXED_PCT)],
    spell_icon_id=_ICON_FRENZY,
    notes=f'{_D9}, IM7: on him while the Rage part is loose (the last chain on normal and heroic, the pull on the hard '
          'mode): 25% more damage and 40% more attack speed (heroic and hard mode 30% and 50%, +10% and +10% a count '
          'past one; the script sets both and recasts it as the count changes), 15% larger. The stock Frenzy emote '
          'goes with it. Not dispellable. The stock Frenzy look (V IM_FRENZY, SV 870).',
    raw_overrides=kit_raw('Goes into a frenzy.', 'Damage done increased by $s1%. Attack speed increased by $s2%.',
                          instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          SpellVisualID_1=IM_FRENZY),
)

# --- IM11 no one in reach ---------------------------------------------------------------------------------------------

pulse_hit_217855 = resolve_copy(
    SPELL_PULSE_HIT, 'Unbound Fury', School.SHADOW, 'Nobody stands within his reach.',
    f'{_D9}, IM11 (normal and heroic, while any chain holds): with no player in his melee reach, 30% of the reference '
    'row to every player in the basin every 2 s (DungeonKit::RegistryHit, tag 548, no Weakened), so the tank stays on '
    'him. Copy of the resolve spell (Shadow).',
    icon=_ICON_CHAINS,
)

pulse_look_217856 = self_visual(
    SPELL_PULSE_LOOK, 'Unbound Fury', IM_PULSE,
    f'{_D9}, IM11: the pulse ring on him (V IM_PULSE, the shipped ThunderClap burst 90753). Visual only.',
    icon=_ICON_CHAINS, school=School.SHADOW,
)
