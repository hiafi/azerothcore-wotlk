"""
Molten Core build D7: Sulfuron Harbinger (12098) and his four Flamewaker Priests (11662), docs/dungeons/
molten-core-sulfuron-harbinger-rework.md. Spells 225400-225424 of the slice 225400-225479, creatures 302320-302323 of
302320-302334 (`._common` SPELL_SLICES). No gameobject: a standard is a creature with a spell click. The C++ twin is
modules/mod-dungeon-bosses src/MoltenCore/SulfuronLogic.h (ids and numbers) and boss_sulfuron_rework.cpp;
lib/test_mcore_sulfuron.py pins both sides. The texts and the spell clicks are rev_sulfuron_molten_core.sql.

Health is the script's (the raid frame's for him, 65,000 and heroic 75,000 a player for each priest), and the stock
immunity rows stay: he takes no interrupt, stun or snare; a priest takes an interrupt. The heroic templates are WP H's.

Creatures:
- 302320, 302321, 302322 the standing spear by kind (Fire, Shadow, Force): faction 35 and selectable, so a player
  clicks it (npc_spellclick_spells, 225403). One spear display for the three; the ground under it tells the kind.
- 302323 the disc under a Force standard (not selectable).

Spells. Every percent hit is a copy of the registry's resolve spell; the script multiplies Inspire's +25% in.

  225400  Flame Spear           40% within 8 yd (Fire)
  225401  Burning Standard      10% every 2 s within 10 yd (Fire)
  225402  Inspired              twice the attack and cast speed, +25% damage done
  225403  Pull the Spear        a player's 2 s cast at a standard (the click)
  225404  Pull the Spear        30% to the puller (Fire)
  225405  Pierced               a priest: +50% damage taken for 10 s; the script stops its casts
  225406  Pierced               him: +10% damage taken a stack, 10 s
  225407  Pierced               heroic, a priest: +25% damage taken a stack
  225408  Shadow Spear          heroic, in a priest: no healing taken; the script stops its casts
  225409  Force Spear           heroic, in a flamewaker: half the attack speed; the script bars Inspire
  225410  Rallying Shout        the 1 s bar
  225411  Rallying Shout        5% and 2% a standard to everyone (Physical)
  225412  Hand of Ragnaros      the 2 s bar
  225413  Hand of Ragnaros      30% within 10 yd (Fire)
  225414  Shadow Word: Pain     5% every 3 s for 18 s, Magic
  225415  Dark Mending          a priest's 2 s heal, the kick (the script's amount)
  225416  Impale                the 3 s bar
  225417  Impale                60% to his tank (Physical)
  225418  Impaled               double damage from the next Impale, 30 s
  225419  Shadow Mending        heroic: a Shadow standard mends (the script's amount)
  225420  Force Spear           heroic: a Force standard throws players back (look)
  225421  Burning Standard      the fire under a standard (look)
  225422  Shadow Standard       heroic: its ground (look)
  225423  Shadow Spear          heroic: its flight (look)
  225424  Shadow Spear          heroic, in him: his next Rallying Shout is halved
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR2_IGNORE_LINE_OF_SIGHT
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
    ATTR3_ALWAYS_HIT,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    KIT_CREATURE,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    add_binding,
    aura_text,
    boss_binding,
    kit_raw,
    resolve_copy,
    self_visual,
    timer_aura,
)
from ._visuals import (
    SUL_CDI_FORCE_GROUND,
    SUL_CDI_STANDARD,
    SUL_SV_DARK_MENDING,
    SUL_SV_HAND,
    SUL_SV_INSPIRE,
    SUL_SV_RALLYING_SHOUT,
    SUL_SV_SHADOW,
    SUL_SV_SHADOW_GROUND,
    SUL_SV_SHADOW_WORD_PAIN,
    SUL_SV_STANDARD_FIRE,
)

_D7 = 'Molten Core WP D7, Sulfuron Harbinger'

# --- ids (SulfuronLogic.h: the same names; the test pins them) --------------------------------------------------------

SULFURON = 12098
FLAMEWAKER_PRIEST = 11662
SCRIPT_PRIEST = 'npc_mcore_flamewaker_priest'

SPELL_SPEAR_HIT = 225400
SPELL_STANDARD_BURN = 225401
SPELL_INSPIRED = 225402
SPELL_PULL = 225403
SPELL_PULL_HIT = 225404
SPELL_PIERCED_PRIEST = 225405
SPELL_PIERCED_HIM = 225406
SPELL_PIERCED_PRIEST_H = 225407
SPELL_SHADOWED = 225408
SPELL_FORCED = 225409
SPELL_SHOUT_CAST = 225410
SPELL_SHOUT_HIT = 225411
SPELL_HAND_CAST = 225412
SPELL_HAND_HIT = 225413
SPELL_PAIN = 225414
SPELL_DARK_MENDING = 225415
SPELL_IMPALE_CAST = 225416
SPELL_IMPALE_HIT = 225417
SPELL_IMPALED = 225418
SPELL_SHADOW_MENDING = 225419
SPELL_FORCE_PULSE = 225420
SPELL_STANDARD_FIRE = 225421
SPELL_SHADOW_GROUND = 225422
SPELL_SHADOW_FLIGHT = 225423
SPELL_VOICE_BOUND = 225424

NPC_STANDARD_FIRE = 302320
NPC_STANDARD_SHADOW = 302321
NPC_STANDARD_FORCE = 302322
NPC_FORCE_GROUND = 302323

# --- numbers (SulfuronLogic.h Tune; the test pins each pair) ----------------------------------------------------------

INSPIRE_MS = 5000                   # put back while the unit stands near a standard
INSPIRE_SPEED_PCT = 100
INSPIRE_DAMAGE_PCT = 25
PULL_MS = 2000
PULL_RANGE_YD = 10.0
PULL_MARKER_MS = 2000               # the click's hidden aura on the standard (the job polls it)
PIERCED_MS = 10000
PIERCED_PRIEST_PCT = 50
PIERCED_HIM_PCT = 10
PIERCED_PRIEST_HEROIC_PCT = 25
PIERCED_CEILING = 40
LODGED_AURA_MS = 60000              # a safety net: the script takes it off when the spear falls out
SHOUT_CAST_MS = 1000
HAND_CAST_MS = 2000
PAIN_MS = 18000
PAIN_TICK_MS = 3000
MEND_CAST_MS = 2000
IMPALE_CAST_MS = 3000
IMPALED_MS = 30000
FLIGHT_SPEED = 24.0                 # the kit's flight clock (StandardSpec.flightSpeed)

# --- engine values (SharedDefines.h, SpellAuraDefines.h) --------------------------------------------------------------

_DISPEL_MAGIC = 1
_SCHOOL_MASK_ALL = 127
_DEFENSE_NONE = 0                   # its cast time ignores cast speed (WorldObject::ModSpellCastTime)
_DEFENSE_MAGIC = 1                  # its cast time follows cast speed
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # leaving Molten Core drops it
_INTERRUPT_KICK = 15                # movement, pushback, the interrupt, the auto attack
_INTERRUPT_MOVE_INTERRUPT = 13      # the same without pushback
_PREVENTION_SILENCE = 1
_FACTION_FRIENDLY = 35
_TYPE_NOT_SPECIFIED = 10
_FLAGS_EXTRA_NO_XP = 0x40
_FLAGS_EXTRA_NO_ASSIST = 0x02000000 | 0x04000000    # neither calls for help nor answers a call

# Stock icons (client Spell.dbc).
_ICON_FLAME_SPEAR = 251             # Flame Spear 19781, Impale 15860
_ICON_INSPIRE = 456                 # Inspire 19779
_ICON_SHOUT = 282                   # Demoralizing Shout 19778
_ICON_HAND = 12                     # Hand of Ragnaros 19780
_ICON_PAIN = 234                    # Shadow Word: Pain 19776
_ICON_DARK_MENDING = 55             # Dark Mending 19775

_FIXED_PCT = f'{_D7}: a flat percent the design fixes, not a damage or healing value'
_SCRIPT_AMOUNT = f'{_D7}: the script sets the amount from the reference row or from the target\'s maximum health'


# --- the creatures ----------------------------------------------------------------------------------------------------

sulfuron_12098 = creature_template_columns(SULFURON, **boss_binding(SULFURON))
flamewaker_priest_11662 = creature_template_columns(FLAMEWAKER_PRIEST, **add_binding(SCRIPT_PRIEST))


def _standard(entry: int, name: str) -> dict:
    row = creature_template(
        entry, name,
        **{**KIT_CREATURE, 'faction': _FACTION_FRIENDLY, 'type': _TYPE_NOT_SPECIFIED, 'unit_flags': 0, 'minlevel': 60,
           'maxlevel': 60, 'rank': 0, 'unit_class': 1, 'HealthModifier': 1.0, 'DamageModifier': 0.0, 'lootid': 0,
           'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0, 'maxgold': 0, 'detection_range': 0.0, 'RegenHealth': 0,
           'flags_extra': _FLAGS_EXTRA_NO_XP | _FLAGS_EXTRA_NO_ASSIST, 'ScriptName': ''},
    )
    creature_model(entry, display_id=SUL_CDI_STANDARD)
    return row


standard_fire_302320 = _standard(NPC_STANDARD_FIRE, 'Burning Standard')
standard_shadow_302321 = _standard(NPC_STANDARD_SHADOW, 'Shadow Standard')
standard_force_302322 = _standard(NPC_STANDARD_FORCE, 'Force Standard')

force_ground_302323 = creature_template(
    NPC_FORCE_GROUND, 'Force Standard',
    **{**KIT_HELPER, 'minlevel': 63, 'maxlevel': 63, 'rank': 0, 'unit_class': 1, 'ScriptName': ''},
)
creature_model(NPC_FORCE_GROUND, display_id=SUL_CDI_FORCE_GROUND)


# --- builders ---------------------------------------------------------------------------------------------------------

def _pct(aura: AuraType, amount: int, *, misc: int = 0) -> Effect:
    return Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=amount, die_sides=0, misc_value=misc,
                  implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_FIXED_PCT)


def _on_flamewaker(spell_id: int, name: str, duration_ms: int, effects: list, desc: str, text: str, notes: str, *,
                   icon: int = _ICON_FLAME_SPEAR, school: School = School.FIRE, debuff: bool = True, visual: int = 0,
                   stacks: int = 0):
    """What a spear or a standard puts on a flamewaker: no dispel, never dodged by an immunity."""
    raw = kit_raw(desc, aura_text(text), instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG)
    if visual:
        raw['SpellVisualID_1'] = visual
    if stacks:
        raw['CumulativeAura'] = stacks
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0,
        attributes=ATTR0_NO_IMMUNITIES | (ATTR0_AURA_IS_DEBUFF if debuff else 0), cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=duration_ms,
        effects=effects, spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _bar(spell_id: int, name: str, cast_ms: int, desc: str, notes: str, *, icon: int, visual: int = 0,
         school: School = School.NORMAL):
    """His cast bars: a DUMMY on himself, not interruptible; the script lands the hit at its end. DefenseType none, so
    Inspire never shortens a warning."""
    raw = kit_raw(desc, InterruptFlags=0, PreventionType=0, DefenseType=_DEFENSE_NONE,
                  AttributesEx4=ATTR4_NO_CAST_LOG)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, cast_time_ms=cast_ms, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _ground(spell_id: int, name: str, visual: int, notes: str, *, school: School):
    """A look a standard wears until it goes."""
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0,
        cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=_ICON_FLAME_SPEAR, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT, InterruptFlags=0,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _heal(spell_id: int, name: str, desc: str, notes: str, *, cast_ms: int, visual: int, kick: bool):
    raw = kit_raw(desc, instant=not cast_ms, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                  AttributesEx2=ATTR2_CANT_CRIT | ATTR2_IGNORE_LINE_OF_SIGHT,
                  AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG,
                  DefenseType=_DEFENSE_MAGIC, InterruptFlags=_INTERRUPT_KICK if kick else 0,
                  PreventionType=_PREVENTION_SILENCE if kick else 0)
    return spell(
        id=spell_id, name=name, school=School.SHADOW, dispel=0, mechanic=0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.HEAL, base_points=0, die_sides=1, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                        potency_excluded=_SCRIPT_AMOUNT)],
        spell_icon_id=_ICON_DARK_MENDING, notes=notes, raw_overrides=raw,
    )


# --- N1, N2 the spear and the standard --------------------------------------------------------------------------------

spear_hit_225400 = resolve_copy(
    SPELL_SPEAR_HIT, 'Flame Spear', School.FIRE, 'A flame spear lands.',
    f'{_D7}, N1: 40% of the reference row within 8 yd of the target, Weakened (s10 #21 A), and to the target itself. '
    'A copy of the resolve spell (Fire).', icon=_ICON_FLAME_SPEAR,
)

standard_burn_225401 = resolve_copy(
    SPELL_STANDARD_BURN, 'Burning Standard', School.FIRE, 'The ground round the standard burns.',
    f'{_D7}, N2: 10% of the reference row every 2 s within 10 yd of a standard, once however many stand there (one '
    'ZoneSet), from 2 s after it lands. A copy of the resolve spell (Fire).', icon=_ICON_FLAME_SPEAR,
)

inspired_225402 = _on_flamewaker(
    SPELL_INSPIRED, 'Inspired', INSPIRE_MS,
    [_pct(AuraType.MOD_MELEE_HASTE, INSPIRE_SPEED_PCT),
     _pct(AuraType.MOD_CASTING_SPEED_NOT_STACK, INSPIRE_SPEED_PCT),
     _pct(AuraType.MOD_DAMAGE_PERCENT_DONE, INSPIRE_DAMAGE_PCT, misc=_SCHOOL_MASK_ALL)],
    'Attack and cast speed increased by $s1%, damage done by $s3%.',
    'Attack speed, cast speed and damage done increased.',
    f'{_D7}, N2: on a flamewaker within 10 yd of a standard, until 5 s after it left (the script puts the 5 s back). '
    'A priest mends in 1 s with it. His percent hits ignore caster modifiers, so the script multiplies the 25% in. '
    'Inspire\'s look (SV 290). Not dispellable.',
    icon=_ICON_INSPIRE, school=School.NORMAL, debuff=False, visual=SUL_SV_INSPIRE,
)

# --- N3 the pull ------------------------------------------------------------------------------------------------------

pull_225403 = spell(
    id=SPELL_PULL, name='Pull the Spear', school=School.FIRE, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=PULL_MS, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
    range_yards=PULL_RANGE_YD, duration_ms=PULL_MARKER_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_FLAME_SPEAR,
    notes=f'{_D7}, N3: the creature-click job (DungeonKit::ClickJobs). A player clicks a standard '
          '(npc_spellclick_spells 302320-302322, cast_flags 1, user_type 0) and casts this at it: 2 s, not triggered; '
          'moving, a Force standard\'s throw or an interrupt breaks it, damage does not push it back. Its hidden 2 s '
          'aura on the standard, the player as caster, is the marker the kit polls. DefenseType none: haste does not '
          'shorten it. A bot takes the job by standing at it 2 s.',
    raw_overrides=kit_raw('Pull the spear out and send it into your target.', InterruptFlags=_INTERRUPT_MOVE_INTERRUPT,
                          DefenseType=_DEFENSE_NONE, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

pull_hit_225404 = resolve_copy(
    SPELL_PULL_HIT, 'Pull the Spear', School.FIRE, 'The spear burns your hands.',
    f'{_D7}, N3: 30% of the reference row to whoever pulled it (the job\'s price, never Weakened). A copy of the '
    'resolve spell (Fire).', icon=_ICON_FLAME_SPEAR,
)

pierced_priest_225405 = _on_flamewaker(
    SPELL_PIERCED_PRIEST, 'Pierced', PIERCED_MS,
    [_pct(AuraType.MOD_DAMAGE_PERCENT_TAKEN, PIERCED_PRIEST_PCT, misc=_SCHOOL_MASK_ALL)],
    'Damage taken increased by $s1%. Cannot cast.', 'Damage taken increased. Cannot cast.',
    f'{_D7}, N3, normal: a pulled spear in a priest: +50% damage taken and no casts for 10 s (the script breaks the '
    'cast and starts none: a priest is immune to the silence mechanic). The tenth of its health is the script\'s.',
)

pierced_him_225406 = _on_flamewaker(
    SPELL_PIERCED_HIM, 'Pierced', PIERCED_MS,
    [_pct(AuraType.MOD_DAMAGE_PERCENT_TAKEN, PIERCED_HIM_PCT, misc=_SCHOOL_MASK_ALL)],
    'Damage taken increased by $s1%. Stacks.', 'Damage taken increased.',
    f'{_D7}, N3 and H10: a spear in him: +10% damage taken for 10 s. Normal: one stack, renewed by the next. Heroic: '
    'one a Fire spear standing in him, by script, no cap by design; the ceiling of 40 is past every Fire spear a raid '
    'of 40 can hold (19 by the kill).', stacks=PIERCED_CEILING,
)

pierced_priest_h_225407 = _on_flamewaker(
    SPELL_PIERCED_PRIEST_H, 'Pierced', LODGED_AURA_MS,
    [_pct(AuraType.MOD_DAMAGE_PERCENT_TAKEN, PIERCED_PRIEST_HEROIC_PCT, misc=_SCHOOL_MASK_ALL)],
    'Damage taken increased by $s1%. Stacks.', 'Damage taken increased.',
    f'{_D7}, H10: one stack a Fire spear standing in the priest, by script; the ceiling as 225406\'s. It does not '
    'stop casts: that is the Shadow spear\'s.', stacks=PIERCED_CEILING,
)

# --- H9 the other two kinds -------------------------------------------------------------------------------------------

shadowed_225408 = _on_flamewaker(
    SPELL_SHADOWED, 'Shadow Spear', LODGED_AURA_MS, [_pct(AuraType.MOD_HEALING_PCT, -100)],
    'Cannot cast or be healed.', 'Cannot cast or be healed.',
    f'{_D7}, H9: a Shadow spear in a priest, while it stands there (10 s): healing taken -100%; the script breaks the '
    'cast and starts none.', icon=_ICON_PAIN, school=School.SHADOW,
)

forced_225409 = _on_flamewaker(
    SPELL_FORCED, 'Force Spear', LODGED_AURA_MS, [_pct(AuraType.MOD_MELEE_HASTE, -100)],
    'Attacks at half speed. Cannot be Inspired.', 'Attacks at half speed. Cannot be Inspired.',
    f'{_D7}, H9: a Force spear in a flamewaker, while it stands there (10 s): melee haste -100 doubles the time '
    'between swings (Unit::ApplyAttackTimePercentMod), which is half the speed. The script takes Inspired off and '
    'puts none on.', school=School.ARCANE,
)

voice_bound_225424 = _on_flamewaker(
    SPELL_VOICE_BOUND, 'Shadow Spear', LODGED_AURA_MS, [Effect(
        type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    'The next Rallying Shout is halved.', 'The next Rallying Shout is halved.',
    f'{_D7}, H9: a Shadow spear in him: the marker the next Rallying Shout reads and takes off.',
    icon=_ICON_PAIN, school=School.SHADOW,
)

shadow_mending_225419 = _heal(
    SPELL_SHADOW_MENDING, 'Shadow Mending', 'Mended by the standard.',
    f'{_D7}, H9: 2% of its maximum health a second to a flamewaker within 10 yd of a Shadow standard, once however '
    'many stand there. The script\'s amount.', cast_ms=0, visual=0, kick=False,
)

force_pulse_225420 = self_visual(
    SPELL_FORCE_PULSE, 'Force Spear', SUL_SV_HAND,
    f'{_D7}, H9: a Force standard throws the players within 10 yd back, every 5 s from its landing (the script\'s '
    'throw). The Hand of Ragnaros\'s blast (SV 5420). Look only.', icon=_ICON_FLAME_SPEAR, school=School.ARCANE,
)

standard_fire_225421 = _ground(
    SPELL_STANDARD_FIRE, 'Burning Standard', SUL_SV_STANDARD_FIRE,
    f'{_D7}, N2: the fire under a standard, the shipped Flame Zone State; the registry\'s ring shows the exact 10 yd. '
    'Look only.', school=School.FIRE,
)

shadow_ground_225422 = _ground(
    SPELL_SHADOW_GROUND, 'Shadow Standard', SUL_SV_SHADOW_GROUND,
    f'{_D7}, H9: the ground of a Shadow standard, over its fire (SV 9735). Look only.', school=School.SHADOW,
)

shadow_flight_225423 = spell(
    id=SPELL_SHADOW_FLIGHT, name='Shadow Spear', school=School.SHADOW, dispel=0, mechanic=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=200.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_FLAME_SPEAR,
    notes=f'{_D7}, H9: a Shadow spear in flight, thrown or pulled (SV 8680) at 24 yd a second (the kit\'s clock). The '
          'Fire and Force spears fly as the kit\'s 224839. A DUMMY with no handler: look only.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=SUL_SV_SHADOW, Speed=FLIGHT_SPEED,
                          AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- N4 Rallying Shout, N5 Hand of Ragnaros ---------------------------------------------------------------------------

shout_cast_225410 = _bar(
    SPELL_SHOUT_CAST, 'Rallying Shout', SHOUT_CAST_MS, 'Rallies the flamewakers.',
    f'{_D7}, N4: the 1 s bar on the beat (every 10 s from 0:08); the hit is 225411. Demoralizing Shout\'s SV 210.',
    icon=_ICON_SHOUT, visual=SUL_SV_RALLYING_SHOUT,
)

shout_hit_225411 = resolve_copy(
    SPELL_SHOUT_HIT, 'Rallying Shout', School.NORMAL, 'His voice shakes the hall.',
    f'{_D7}, N4: 5% of the reference row to every player and 2% more for each standard standing; half with a Shadow '
    'spear in him (heroic). A copy of the resolve spell (Physical).', icon=_ICON_SHOUT,
)

hand_cast_225412 = _bar(
    SPELL_HAND_CAST, 'Hand of Ragnaros', HAND_CAST_MS, 'Raises his spear.',
    f'{_D7}, N5: the 2 s bar (every 30 s from 0:12); the registry\'s circle of 10 yd owns the hit.', icon=_ICON_HAND,
    school=School.FIRE,
)

hand_hit_225413 = resolve_copy(
    SPELL_HAND_HIT, 'Hand of Ragnaros', School.FIRE, 'The Hand of Ragnaros strikes.',
    f'{_D7}, N5: 30% of the reference row within 10 yd of him, his tank spared; the script throws everyone it hits '
    '15 yd back. No stun and no Weakened (the throw is the price). A copy of the resolve spell (Fire), the stock '
    'Hand\'s SV 5420.', icon=_ICON_HAND, visual=SUL_SV_HAND,
)

# --- N6 Shadow Word: Pain, N8 Dark Mending ----------------------------------------------------------------------------

pain_225414 = spell(
    id=SPELL_PAIN, name='Shadow Word: Pain', school=School.SHADOW, dispel=_DISPEL_MAGIC, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=200.0, duration_ms=PAIN_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_points=0, die_sides=1,
                    amplitude=PAIN_TICK_MS, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_SCRIPT_AMOUNT)],
    spell_icon_id=_ICON_PAIN,
    notes=f'{_D7}, N6: 5% of the reference row every 3 s for 18 s, on 1 per 5 players every 15 s from the priests '
          'together; the script\'s amount, times 1.25 from an Inspired priest. Magic: the dispel of the fight. It ends '
          'with the last priest. The stock look (SV 71).',
    raw_overrides=kit_raw('Shadow damage every $t1 sec. Lasts $d.', aura_text('Shadow damage over time.'),
                          instant=True, SpellVisualID_1=SUL_SV_SHADOW_WORD_PAIN,
                          AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT,
                          AttributesEx3=ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
                          AttributesEx4=ATTR4_NO_CAST_LOG, DefenseType=_DEFENSE_MAGIC,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

dark_mending_225415 = _heal(
    SPELL_DARK_MENDING, 'Dark Mending', 'Heals an ally.',
    f'{_D7}, N8: a priest\'s 2 s heal on the lowest friend within 60 yd, 15% of a priest and 3% of him (the script\'s '
    'amount; the stock 27,750 is gone). DefenseType Magic, so an Inspired priest casts it in 1 s. Interruptible: the '
    'kick of the fight. The stock look (SV 27).', cast_ms=MEND_CAST_MS, visual=SUL_SV_DARK_MENDING, kick=True,
)

# --- N7 Impale --------------------------------------------------------------------------------------------------------

impale_cast_225416 = _bar(
    SPELL_IMPALE_CAST, 'Impale', IMPALE_CAST_MS, 'Draws back his spear.',
    f'{_D7}, N7: the 3 s bar (s7 #20 A) every 20 s once the last priest is dead; the hit is 225417. The stock visuals '
    '121 and 11765 are not usable, so his body plays the cast alone.', icon=_ICON_FLAME_SPEAR,
)

impale_hit_225417 = resolve_copy(
    SPELL_IMPALE_HIT, 'Impale', School.NORMAL, 'Run through.',
    f'{_D7}, N7: 60% of the tank row to whoever tanks him when the bar ends, double while Impaled. A copy of the '
    'resolve spell (Physical).', icon=_ICON_FLAME_SPEAR,
)

impaled_225418 = timer_aura(
    SPELL_IMPALED, 'Impaled', IMPALED_MS, 'The next Impale deals double damage. Lasts $d.',
    aura_text('The next Impale deals double damage.'),
    f'{_D7}, N7: 30 s on the tank he impaled: the next Impale hits it twice as hard. The tanks trade every thrust. '
    'Not dispellable.', icon=_ICON_FLAME_SPEAR,
)
