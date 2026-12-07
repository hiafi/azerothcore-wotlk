"""
Dire Maul build WP-D11: Stomper Kreeg (14322), "The Drunkard", normal and heroic, plus his Da Court move
(.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md s3.5 D11 digest, s3.6, s3.8; build spec
docs/dungeons/dire-maul-3-north.md "Stomper Kreeg", SK1-SK7, and Da Court HM12; hub rulings 69-74). WP-D11 owns this
file: its spells sit in kSpellsKreeg 218020-218079 (modules/mod-dungeon-bosses src/DireMaul/DireMaulRework.h);
KreegLogic.h names the same ids at the same offsets (lib/test_dire_maul_kreeg.py pins both sides).

- 14322 Stomper Kreeg: boss_stomper_kreeg_rework (boss_columns: SmartAI off, this WP's rev drops his eight SmartAI rows
  and their three action lists; HealthModifier for 140,000 on the level 59 elite base 2,961; heroic 225,000 is WP-H's;
  his stock immunity set -251 kept). DamageModifier stays the stock 5 (his melee; Sloshed raises it).
- 301695 Firewater Puddle, 301696 Mug Disc: passive helpers nobody targets (KIT_HELPER, the invisible stalker; the disc
  takes its drink's display from the script).
- Game objects 301512-301516 (the five mugs, GODI 6153): hand SQL in this WP's rev (gameobject_template).

Spells. His single-target stomp is a script hit (exact amount); every shaped hit is a resolve copy the registry fires.
Every damage spell ignores caster modifiers (rule 2): Sloshed reaches his scripted hits through the script's
DamageMult. No kickable cast (InterruptFlags 0): the Spit and the Whirlwind must land.

  218020  Another Round           SK1 the stomp's hit, 15% (heroic 25%; after a Rum 50%): a script hit, Physical
  218021  Another Round           SK1 the stomp on him (SV 8083)
  218022  Drunk                   SK2 a player: -10% damage and healing done a stack, 40 s (not dispellable)
  218023  Sloshed                 SK2 him: +15% damage a stack, the fight long
  218024  Stagger                 SK6 the dust at a lurch (SV 12200)
  218025  Booze Spit              SK4 the 2 s bar (Nature, not kickable)
  218026  Booze Spit              SK4 the 15 yd cone's hit, 50% (heroic 70%) (resolve copy, Nature)
  218027  Whirlwind               SK5 the 3 s bar (not kickable)
  218028  Whirlwind               SK5 the circle's hit, 60% (heroic 80%) (resolve copy, Physical)
  218029  Rum Burst               SK3 H the Rum drinker's 8 yd burst on the others, 70% (resolve copy, Fire)
  218030  Lit Fuse                SK3 H the Rum drinker's 4 s fuse (not dispellable)
  218031  Rum Burst               SK3 H the burst on the drinker (SV 1463)
  218032  Firewater               SK3 H the 6 yd puddle's tick, 20% (resolve copy, Fire)
  218033  Firewater               SK3 H the puddle's fire on its stalker, 20 s
  218034  Lit Spit                SK3 H the lit Spit's hit, 90% (resolve copy, Fire)
  218035  Lit Spit                SK3 H the lit cone's burn, 20% a second for 10 s (resolve copy, Fire)
  218036  Lit Spit                SK3 H the breath on him (SV 94004)
  218037  Evermurky               SK3 H a player: -50% healing taken, 15 s
  218038  Evermurky               SK3 H he heals 5% of his health (the script's amount)
  218039  Whirlwind               HM12 Da Court: the path's hit, 90% (resolve copy, Physical)
  218040  Whirlwind               HM12 Da Court: the spin on the owner while he walks the path (SV 8377)
  218041-218079 spare.

Visual ids are WP-V's (._visuals; every look is unconfirmed until seen in game).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR0_DO_NOT_LOG,
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    RESOLVE_RAW,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell
from lib.heroic_templates import health_modifier

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    DISPLAY_INVISIBLE_STALKER,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    boss_columns,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    SK_DRUNK,
    SK_EVERMURKY,
    SK_FIREWATER,
    SK_LIT_SPIT,
    SK_RUM,
    SK_SLOSHED,
    SK_SPIT,
    SK_STOMP,
    SK_WHIRL,
)

_D11 = 'Dire Maul build WP-D11 (Stomper Kreeg)'

# --- ids (KreegLogic.h KreegSpells, KreegCreatures: the same names at the same offsets) -------------------------------

KREEG = 14322
FIREWATER_PUDDLE = 301695           # NPC_FIREWATER_PUDDLE
MUG_DISC = 301696                   # NPC_MUG_DISC

SPELL_STOMP_HIT = 218020
SPELL_STOMP_LOOK = 218021
SPELL_DRUNK = 218022
SPELL_SLOSHED = 218023
SPELL_STAGGER_LOOK = 218024
SPELL_BOOZE_SPIT = 218025
SPELL_BOOZE_SPIT_HIT = 218026
SPELL_WHIRLWIND = 218027
SPELL_WHIRLWIND_HIT = 218028
SPELL_RUM_BURST = 218029
SPELL_RUM_FUSE = 218030
SPELL_RUM_BURST_LOOK = 218031
SPELL_FIREWATER_BURN = 218032
SPELL_FIREWATER_LOOK = 218033
SPELL_LIT_SPIT_HIT = 218034
SPELL_LIT_SPIT_BURN = 218035
SPELL_LIT_SPIT_LOOK = 218036
SPELL_EVERMURKY = 218037
SPELL_EVERMURKY_HEAL = 218038
SPELL_COURT_WHIRL_HIT = 218039
SPELL_COURT_WHIRL_LOOK = 218040
SPELLS_USED = 21

# --- numbers (KreegLogic.h Tune; the test pins them) ------------------------------------------------------------------

BASE_HP_59_ELITE = 2961             # creature_classlevelstats level 59, class 1, basehp0 (his row)
BOSS_HEALTH = 140000
STOCK_IMMUNITY_SET = -251           # his live CreatureImmunitiesId, kept
DRUNK_MS = 40000
DRUNK_PCT = 10                      # per stack, damage and healing done
SLOSHED_PCT = 15                    # per stack, his damage
STACK_CEILING = 255                 # the client's aura counter (Tune::kStackCeiling)
SPIT_CAST_MS = 2000
WHIRL_CAST_MS = 3000
RUM_FUSE_MS = 4000
FIREWATER_MS = 20000
EVERMURKY_MS = 15000
EVERMURKY_HEALING_PCT = 50
COURT_ROUND_MS = 12500              # Tune::kCourtRoundMs: the spin look outlasts it by 2.5 s (the script removes it)
COURT_LOOK_MS = 15000

# --- engine values (SharedDefines.h, SpellAuraDefines.h) --------------------------------------------------------------

_SCHOOL_MASK_ALL = 127
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # leaving Dire Maul drops it
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000
_ATTR3_NOT_A_PROC = 0x00010000              # the heal is never a proc source
_SV_STAGGER_DUST = 12200                    # the stock dust kick (WP-V to name it SK_STAGGER in _visuals.py)

_SCRIPT_PCT = f'{_D11}: a flat percent modifier, not a damage value'
_SCRIPT_EXACT = f'{_D11}: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn)'
_SCRIPT_AMOUNT = f'{_D11}: an amount the script sets (5% of his health)'

# Icons of the stock spells each one stands in for (stock Spell.dbc SpellIconID).
_ICON_STOMP = 103               # War Stomp
_ICON_WHIRLWIND = 83            # Whirlwind 1680
_ICON_DRUNK = 1                 # generic: no stock drink icon checked (cosmetic)
_ICON_FIRE = 18                 # Fire Nova (generic fire)
_ICON_NATURE = 1                # generic


# --- helpers ----------------------------------------------------------------------------------------------------------

def _script_hit(*, spell_id: int, name: str, desc: str, notes: str, icon: int):
    """A hit whose amount the script sets (CastCustomSpell base point 0, DieSides 0: exact; RefFlatOn of the reference
    row, the tank row on the tank), single target, with the resolve attribute set: no threat, always hits, cannot crit,
    ignores his modifiers and line of sight (the Hydrospawn D2 pattern)."""
    return spell(
        id=spell_id, name=name, school=School.NORMAL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)],
        spell_icon_id=icon, notes=notes, raw_overrides=kit_raw(desc, **RESOLVE_RAW),
    )


def _look(*, spell_id: int, name: str, visual: int, notes: str, icon: int, aura_ms: int = 0,
          school: School = School.NORMAL):
    """Look only, cast triggered by its owner on itself: DO_NOT_DISPLAY | DO_NOT_LOG. `aura_ms` > 0 makes it a lasting
    DUMMY aura, else an instant DUMMY. Range self (rule: a look spell never needs a range row)."""
    if aura_ms:
        eff = Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                     implicit_target_a=TARGET_UNIT_CASTER)
    else:
        eff = Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)
    return spell(
        id=spell_id, name=name, school=school, attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=aura_ms, effects=[eff], spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _bar(*, spell_id: int, name: str, cast_ms: int, desc: str, notes: str, icon: int, visual: int, school: School):
    """A named no-effect bar he must finish (the registry shape beside it owns the hit): not interruptible
    (InterruptFlags 0, PreventionType 0) and his swing timer left alone (the Hydrospawn Riptide pattern)."""
    return spell(
        id=spell_id, name=name, school=school, cast_time_ms=cast_ms, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, InterruptFlags=0, PreventionType=0,
                              AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS, AttributesEx4=ATTR4_NO_CAST_LOG,
                              SpellVisualID_1=visual),
    )


def _pct_effect(aura: int, pct: int, target: int, misc: int = 0):
    return Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=pct - 1, die_sides=1, misc_value=misc,
                  implicit_target_a=target, potency_excluded=_SCRIPT_PCT)


def _debuff(*, spell_id: int, name: str, duration_ms: int, desc: str, aura_desc: str, notes: str, icon: int,
            effects: list, visual: int, school: School = School.NORMAL, stacks: int = 0):
    """A mark he puts on a player (AddAura or a triggered cast): not dispellable, no immunity strips it, dropped on
    leaving the instance."""
    raw = kit_raw(desc, aura_desc, instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                  AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                  AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP)
    if stacks:
        raw['CumulativeAura'] = stacks
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0,
        attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=duration_ms, effects=effects,
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


# --- the creatures ----------------------------------------------------------------------------------------------------

stomper_kreeg_14322 = creature_template_columns(KREEG, **boss_columns(
    'boss_stomper_kreeg_rework', health_modifier(BASE_HP_59_ELITE, BOSS_HEALTH),
    CreatureImmunitiesId=STOCK_IMMUNITY_SET))

firewater_puddle_301695 = creature_template(
    FIREWATER_PUDDLE, 'Firewater Puddle',
    **{**KIT_HELPER, 'minlevel': 59, 'maxlevel': 59, 'rank': 0, 'unit_class': 1},
)
creature_model(FIREWATER_PUDDLE, display_id=DISPLAY_INVISIBLE_STALKER)

mug_disc_301696 = creature_template(
    MUG_DISC, 'Mug Disc', **{**KIT_HELPER, 'minlevel': 59, 'maxlevel': 59, 'rank': 0, 'unit_class': 1},
)
creature_model(MUG_DISC, display_id=DISPLAY_INVISIBLE_STALKER)

# --- SK1 Another Round ------------------------------------------------------------------------------------------------

stomp_hit_218020 = _script_hit(
    spell_id=SPELL_STOMP_HIT, name='Another Round', icon=_ICON_STOMP, desc='Kreeg stomps for another round.',
    notes=f'{_D11}, SK1: every player within 8 yd of him (the tank included) at each round: 15% (heroic 25%) of the '
          'reference row, the tank row on the tank, times DamageMult(Sloshed), then thrown back 10 yd (shortened at '
          'the floor\'s edge). After a Rum he drank: 16 yd and 50%. Unavoidable: no registry shape, no tag.',
)

stomp_look_218021 = _look(
    spell_id=SPELL_STOMP_LOOK, name='Another Round', visual=SK_STOMP, icon=_ICON_STOMP,
    notes=f'{_D11}, SK1 and Da Court HM12: the stomp on him (SV 8083). Look only.',
)

# --- SK2 the mugs: Drunk and Sloshed ----------------------------------------------------------------------------------

drunk_218022 = _debuff(
    spell_id=SPELL_DRUNK, name='Drunk', duration_ms=DRUNK_MS, icon=_ICON_DRUNK, visual=SK_DRUNK, school=School.NATURE,
    stacks=STACK_CEILING, desc='Too much of Kreeg\'s brew.', aura_desc='Damage and healing done reduced by $s1%.',
    effects=[_pct_effect(AuraType.MOD_DAMAGE_PERCENT_DONE, -DRUNK_PCT, TARGET_UNIT_TARGET_ANY, _SCHOOL_MASK_ALL),
             _pct_effect(AuraType.MOD_HEALING_DONE_PERCENT, -DRUNK_PCT, TARGET_UNIT_TARGET_ANY)],
    notes=f'{_D11}, SK2: a stack a mug drunk (a Stout two), a stack from the Spit\'s cone and a Da Court mug: -10% '
          'damage and healing done a stack (stacking without a cap; at 10 the player does nothing), 40 s refreshed by '
          'each stack. The script adds the stock drunken screen (Player::SetDrunkValue +20 a stack) and SK6\'s '
          'lurch from 3 stacks. Not dispellable (rule: drinking is a choice). V SK_DRUNK (SV 94008).',
)

sloshed_218023 = spell(
    id=SPELL_SLOSHED, name='Sloshed', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=-1,
    effects=[_pct_effect(AuraType.MOD_DAMAGE_PERCENT_DONE, SLOSHED_PCT, TARGET_UNIT_TARGET_ANY, _SCHOOL_MASK_ALL)],
    spell_icon_id=_ICON_DRUNK,
    notes=f'{_D11}, SK2: a stack each mug he drinks himself (a Stout two): +15% damage a stack for the fight (his '
          'melee by the aura; his scripted hits by the script\'s DamageMult, rule 2) and 1 yd more Whirlwind a stack. '
          'Da Court HM12: the owner puts the round\'s left mugs on King Gordok (D15 reads the stacks). Not '
          'dispellable or purgeable. V SK_SLOSHED.',
    raw_overrides=kit_raw('Kreeg drank it himself.', 'Damage done increased by $s1%.', instant=True,
                          SpellVisualID_1=SK_SLOSHED, CumulativeAura=STACK_CEILING, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- SK6 Stagger ------------------------------------------------------------------------------------------------------

stagger_look_218024 = _look(
    spell_id=SPELL_STAGGER_LOOK, name='Stagger', visual=_SV_STAGGER_DUST, icon=_ICON_DRUNK,
    notes=f'{_D11}, SK6: the dust at a lurch, cast by the lurching player on itself (SV 12200). Look only.',
)

# --- SK4 Booze Spit ---------------------------------------------------------------------------------------------------

booze_spit_218025 = _bar(
    spell_id=SPELL_BOOZE_SPIT, name='Booze Spit', cast_ms=SPIT_CAST_MS, icon=_ICON_NATURE, visual=SK_SPIT,
    school=School.NATURE, desc='Kreeg sprays his brew.',
    notes=f'{_D11}, SK4: a 2 s bar at 14 s, then every 18 s, facing a random player; the 15 yd 60 degree cone '
          '(218026, or 218034 when lit) is the registry\'s. Not interruptible. V SK_SPIT (SV 94009, never 6665).',
)

booze_spit_hit_218026 = resolve_copy(
    SPELL_BOOZE_SPIT_HIT, 'Booze Spit', School.NATURE, 'Kreeg\'s brew splashes over you.',
    f'{_D11}, SK4: the 15 yd 60 degree cone, 50% (heroic 70%) of the reference row times DamageMult(Sloshed), the tank '
    'row on the tank, and a stack of Drunk to each player hit (not counted in the tally). Registry tag 559. Copy of '
    'the resolve spell (Nature).',
    icon=_ICON_NATURE,
)

# --- SK5 Whirlwind ----------------------------------------------------------------------------------------------------

whirlwind_218027 = _bar(
    spell_id=SPELL_WHIRLWIND, name='Whirlwind', cast_ms=WHIRL_CAST_MS, icon=_ICON_WHIRLWIND, visual=SK_WHIRL,
    school=School.NORMAL, desc='Kreeg spins.',
    notes=f'{_D11}, SK5: a 3 s bar at 20 s, then every 20 s; the circle on him (218028, 8 yd + 1 yd a Sloshed) is '
          'the registry\'s. Not interruptible. SV 8377.',
)

whirlwind_hit_218028 = resolve_copy(
    SPELL_WHIRLWIND_HIT, 'Whirlwind', School.NORMAL, 'Kreeg\'s spin catches you.',
    f'{_D11}, SK5: every player within 8 yd + 1 yd a Sloshed (technical ceiling 40 yd, logged): 60% (heroic 80%) of '
    'the reference row times DamageMult(Sloshed), the tank row on the tank. Registry tag 560. Copy of the resolve '
    'spell (Physical).',
    icon=_ICON_WHIRLWIND,
)

# --- SK3 heroic: The Hard Stuff ---------------------------------------------------------------------------------------

rum_burst_218029 = resolve_copy(
    SPELL_RUM_BURST, 'Rum Burst', School.FIRE, 'The rum goes off.',
    f'{_D11}, SK3 heroic Rum (a player drank it): 4 s later an 8 yd burst on the drinker hits every other player in '
    'it: 70% of the reference row times DamageMult(Sloshed), the tank row on the tank (the drinker is spared). '
    'Registry RunOut, tag 561. Copy of the resolve spell (Fire).',
    icon=_ICON_FIRE,
)

rum_fuse_218030 = _debuff(
    spell_id=SPELL_RUM_FUSE, name='Lit Fuse', duration_ms=RUM_FUSE_MS, icon=_ICON_FIRE, visual=0,
    school=School.FIRE, desc='The rum is about to go off.', aura_desc='Run from your friends.',
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    notes=f'{_D11}, SK3 heroic Rum: the drinker\'s 4 s mark before the burst (218029). Not dispellable. The registry '
          'RunOut draws the 8 yd ring on the drinker.',
)

rum_burst_look_218031 = _look(
    spell_id=SPELL_RUM_BURST_LOOK, name='Rum Burst', visual=SK_RUM, icon=_ICON_FIRE, school=School.FIRE,
    notes=f'{_D11}, SK3 heroic Rum: the burst on the drinker, cast by the drinker on itself (SV 1463). Look only.',
)

firewater_burn_218032 = resolve_copy(
    SPELL_FIREWATER_BURN, 'Firewater', School.FIRE, 'The firewater burns.',
    f'{_D11}, SK3 heroic Firewater (a player drank it): the drinker carries a 6 yd ring 2 s, then it drops as a puddle '
    'for 20 s that ticks every second: 20% of the reference row times DamageMult(Sloshed), the tank row on the tank. '
    'Registry tags 564 (the carry) and 562 (the puddle). Copy of the resolve spell (Fire).',
    icon=_ICON_FIRE,
)

firewater_look_218033 = _look(
    spell_id=SPELL_FIREWATER_LOOK, name='Firewater', visual=SK_FIREWATER, icon=_ICON_FIRE, school=School.FIRE,
    aura_ms=FIREWATER_MS,
    notes=f'{_D11}, SK3 heroic Firewater: the puddle\'s fire on its Firewater Puddle 301695 for 20 s (V SK_FIREWATER), '
          'under the registry\'s orange circle. Look only.',
)

lit_spit_hit_218034 = resolve_copy(
    SPELL_LIT_SPIT_HIT, 'Lit Spit', School.FIRE, 'Kreeg breathes burning brew.',
    f'{_D11}, SK3 heroic Firewater (he drank it): his next Spit is lit: the same cone at 90% of the reference row '
    'times DamageMult(Sloshed), the tank row on the tank, plus a stack of Drunk; the cone then burns 10 s (218035). '
    'Registry tag 559. Copy of the resolve spell (Fire).',
    icon=_ICON_FIRE,
)

lit_spit_burn_218035 = resolve_copy(
    SPELL_LIT_SPIT_BURN, 'Lit Spit', School.FIRE, 'The spilled brew burns.',
    f'{_D11}, SK3 heroic: the lit cone burns 10 s, a tick a second from 0.5 s after the Spit lands: 20% of the '
    'reference row times DamageMult(Sloshed) (unruled; the Firewater puddle\'s tick, designer question), the tank row '
    'on the tank. Registry tag 563. Copy of the resolve spell (Fire).',
    icon=_ICON_FIRE,
)

lit_spit_look_218036 = _look(
    spell_id=SPELL_LIT_SPIT_LOOK, name='Lit Spit', visual=SK_LIT_SPIT, icon=_ICON_FIRE, school=School.FIRE,
    notes=f'{_D11}, SK3 heroic: the breath on him as the lit Spit lands (V SK_LIT_SPIT, SV 94004). Look only.',
)

evermurky_218037 = _debuff(
    spell_id=SPELL_EVERMURKY, name='Evermurky', duration_ms=EVERMURKY_MS, icon=_ICON_NATURE, visual=SK_EVERMURKY,
    school=School.NATURE, desc='Murky to the bottom.', aura_desc='Healing taken reduced by $s1%.',
    effects=[_pct_effect(AuraType.MOD_HEALING_PCT, -EVERMURKY_HEALING_PCT, TARGET_UNIT_TARGET_ANY)],
    notes=f'{_D11}, SK3 heroic Evermurky (a player drank it): -50% healing taken for 15 s. Not dispellable. '
          'V SK_EVERMURKY.',
)

evermurky_heal_218038 = spell(
    id=SPELL_EVERMURKY_HEAL, name='Evermurky', school=School.NATURE, dispel=0, mechanic=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL, base_points=0, die_sides=0, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded=_SCRIPT_AMOUNT)],
    spell_icon_id=_ICON_NATURE,
    notes=f'{_D11}, SK3 heroic Evermurky (he drank it): he heals 5% of his health (the script\'s amount, '
          'CastCustomSpell on himself, triggered). V SK_EVERMURKY.',
    raw_overrides=kit_raw('Kreeg drinks the murk.', instant=True, SpellVisualID_1=SK_EVERMURKY,
                          AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS | _ATTR3_NOT_A_PROC,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- HM12 Da Court ----------------------------------------------------------------------------------------------------

court_whirl_hit_218039 = resolve_copy(
    SPELL_COURT_WHIRL_HIT, 'Whirlwind', School.NORMAL, 'Kreeg spins through the court.',
    f'{_D11}, Da Court HM12: the Whirlwind along his four-leg path (16 yd wide, a leg a beat): 90% of the reference '
    'row in the hard mode (80% otherwise), the tank row on the tank. Registry tag 630. Copy of the resolve spell '
    '(Physical).',
    icon=_ICON_WHIRLWIND,
)

court_whirl_look_218040 = _look(
    spell_id=SPELL_COURT_WHIRL_LOOK, name='Whirlwind', visual=SK_WHIRL, icon=_ICON_WHIRLWIND, aura_ms=COURT_LOOK_MS,
    notes=f'{_D11}, Da Court HM12: the spin on the owner while he walks the path (SV 8377); the script removes it at '
          'the round\'s end (12.5 s), the 15 s duration only bounds it. Look only.',
)
