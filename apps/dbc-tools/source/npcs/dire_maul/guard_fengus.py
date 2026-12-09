"""
Dire Maul build WP-D12: Guard Fengus (14321), "Run Him Ragged", normal and heroic, plus his Da Court moves
(.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md s3.5 D12 digest, s3.6, s3.8; build spec
docs/dungeons/dire-maul-3-north.md "Guard Fengus", GF1-GF8, and Da Court HM6 / HM7; hub rulings 75-79, 102, 112, 121,
124, 130). WP-D12 owns this file: its spells sit in kSpellsFengus 218080-218139 (modules/mod-dungeon-bosses
src/DireMaul/DireMaulRework.h); FengusLogic.h names the same ids at the same offsets (lib/test_dire_maul_fengus.py pins
both sides).

- 14321 Guard Fengus: boss_guard_fengus_rework (boss_columns: SmartAI off, this WP's rev drops his eight SmartAI rows;
  HealthModifier for 180,000 on the level 59 elite base 2,961; heroic 290,000 is WP-H's). Immunity set 1976 (this
  WP's rev): the stock -248 without root, snare, freeze and daze, and no stun bit, so every control lands and Shrug It
  Off counts it (GF3). DamageModifier stays the stock 7 (his scripted blows are percent hits; his melee only when
  nobody can be marked).

Spells. His hits are a percent of the reference row (the tank row on the tank). Every damage spell ignores caster
modifiers (rule 2). The kick table (s3.5): none kickable; the Shield Charge and Whirlwind bars must land.

  218080  Chased                  GF1 / HM6 the chase mark on the chased player (DUMMY, not dispellable)
  218081  Ferocity                GF2 the stack count on him (DUMMY; the script sets speed and swing)
  218082  Strike                  GF2 / HM6 a blow on the chased player (Physical, melee class: dodge, parry, miss and
                                  armor apply; script amount)
  218083  Shield Charge           GF4 the 2 s bar (Physical, not kickable)
  218084  Shield Charge           GF4 the 4 yd lane's hit, 50% (heroic 70%) (resolve copy, Physical)
  218085  Shield Charge           GF4 the charge's look on him (SV 4259)
  218086  Winded                  GF5 stunned 5 s, 50% more damage taken
  218087  Shrug It Off            GF3 a control shrugged off (SV 4343)
  218088  Blood in the Air        GF6 heroic: 1% of his health a blow landed (script amount)
  218089  Whirlwind               HM7 the 1 s bar (Physical, not kickable)
  218090  Whirlwind               HM7 the 8 yd circle's hit, 90% (resolve copy, Physical)
  218091  Whirlwind               HM7 the spin as it lands (SV 8377, Kreeg's SK_WHIRL until a GF alias exists)
  218092-218139 spare.

Visual ids are WP-V's (._visuals; every look is unconfirmed until seen in game).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR3_NOT_A_PROC,
    TARGET_UNIT_TARGET_ENEMY,
    self_visual,
)
from lib.dsl.registry import creature_template_columns, spell
from lib.heroic_templates import health_modifier

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    boss_columns,
    cast_bar,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    GF_BLOOD_AIR,
    GF_CHARGE,
    GF_FEROCITY,
    GF_MARK,
    GF_SHRUG,
    GF_WINDED,
    SK_WHIRL,
)

_D12 = 'Dire Maul build WP-D12 (Guard Fengus)'

# --- ids (FengusLogic.h FengusSpells: the same names at the same offsets) --------------------------------------------

FENGUS = 14321

SPELL_MARK = 218080
SPELL_FEROCITY = 218081
SPELL_STRIKE = 218082
SPELL_CHARGE_CAST = 218083
SPELL_CHARGE_HIT = 218084
SPELL_CHARGE_LOOK = 218085
SPELL_WINDED = 218086
SPELL_SHRUG_LOOK = 218087
SPELL_BLOOD_HEAL = 218088
SPELL_COURT_WHIRL_CAST = 218089
SPELL_COURT_WHIRL_HIT = 218090
SPELL_COURT_WHIRL_LOOK = 218091
SPELLS_USED = 12

IMMUNITY_FENGUS = 1976              # this WP's rev: -248 without root, snare, freeze and daze

# --- numbers (FengusLogic.h Tune; the test pins them) -----------------------------------------------------------------

BASE_HP_59_ELITE = 2961             # creature_classlevelstats level 59, class 1, basehp0 (his row)
BOSS_HEALTH = 180000
MARK_MS = 32000                     # the 2 s mark and the 30 s chase (the script sets it; Da Court 4 s or 5 s)
CHARGE_CAST_MS = 2000
WINDED_MS = 5000
WINDED_DAMAGE_TAKEN_PCT = 50
FEROCITY_STACK_CEILING = 100        # rule 48: heroic has no cap; the technical ceiling
WHIRL_CAST_MS = 1000                # ruling 102: Da Court's 1 s telegraph

# --- engine values (SharedDefines.h, SpellAuraDefines.h) --------------------------------------------------------------

_SCHOOL_MASK_ALL = 127
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # leaving Dire Maul drops it
_DMG_CLASS_MELEE = 2                        # SPELL_DAMAGE_CLASS_MELEE (the DBC DefenseType column)
_RANGE_MELEE = 5.0

_SCRIPT_EXACT = f'{_D12}: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn)'
_SCRIPT_HEAL = f'{_D12}: an exact amount from the script (1% of his maximum health)'
_SCRIPT_PCT = f'{_D12}: a flat percent modifier, not a damage value'

# Icons of the stock spells each one stands in for (stock Spell.dbc SpellIconID).
_ICON_SHIELD_CHARGE = 1584      # Shield Charge 15749 (a charge icon)
_ICON_STRIKE = 34               # Strike 15580 (Heroic Strike's icon)
_ICON_FRENZY = 2091             # Frenzy 8269
_ICON_STUN = 15                 # a generic stun
_ICON_WHIRLWIND = 83            # Whirlwind 1680
_ICON_HUNTERS_MARK = 3002       # a mark over the chased player


def _self_aura(*, spell_id: int, name: str, duration_ms: int, desc: str, aura_desc: str, notes: str, icon: int,
               effects: list, visual: int = 0, stacks: int = 0):
    """An aura he casts on himself (triggered): no immunity strips it (rule 8: NO_IMMUNITIES, Dispel none, not
    purgeable)."""
    raw = kit_raw(desc, aura_desc, instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG)
    if visual:
        raw['SpellVisualID_1'] = visual
    if stacks:
        raw['CumulativeAura'] = stacks
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=duration_ms, effects=effects, spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


# --- the boss ---------------------------------------------------------------------------------------------------------

guard_fengus_14321 = creature_template_columns(
    FENGUS, **boss_columns('boss_guard_fengus_rework', health_modifier(BASE_HP_59_ELITE, BOSS_HEALTH),
                           CreatureImmunitiesId=IMMUNITY_FENGUS),
)

# --- GF1 The Chase, GF2 Ferocity --------------------------------------------------------------------------------------

mark_218080 = spell(
    id=SPELL_MARK, name='Chased', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=MARK_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_HUNTERS_MARK,
    notes=f'{_D12}, GF1 / HM6: on the player he chases (2 s mark, then 30 s; Da Court the rest of the 5 s chase: the '
          'script sets the duration). He attacks only that player and ignores threat. The bots\' flee rule (tags 568 / '
          '620) and their controls\' Protect read it. Not dispellable (rule 27). V GF_MARK (the shipped red cat mark).',
    raw_overrides=kit_raw('Fengus is coming for you.', 'Fengus chases you. Run, round the pillars, toward the casters.',
                          instant=True, SpellVisualID_1=GF_MARK, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

ferocity_218081 = _self_aura(
    spell_id=SPELL_FEROCITY, name='Ferocity', duration_ms=-1, icon=_ICON_FRENZY, visual=GF_FEROCITY,
    stacks=FEROCITY_STACK_CEILING,
    desc='Faster with every step.', aura_desc='Faster and swinging faster with every stack.',
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    notes=f'{_D12}, GF2: the stack count on him (a stack every 3 s of a chase; normal ten; heroic no cap and one more '
          'a blow landed; every stack dropped at each mark, heroic too: R20 D). A DUMMY: the script sets his run speed '
          '(70% of a player\'s plus 10% a stack, slows on top) and his swing (2 s at 10% more attack speed a stack). '
          'V GF_FEROCITY (SV 6682).',
)

strike_218082 = spell(
    id=SPELL_STRIKE, name='Strike', school=School.NORMAL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=_RANGE_MELEE, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)],
    spell_icon_id=_ICON_STRIKE,
    notes=f'{_D12}, GF2 / HM6: his blow on the chased player at the Ferocity swing: 30% (heroic 40%; Da Court 90%) of '
          'the reference row, the tank row on the tank. Physical and melee class: dodge, parry, miss and armor apply '
          '(GF6: nothing on a dodge, parry or miss; SpellHitTarget fires on a hit only). No threat, cannot crit, '
          'ignores his modifiers (rule 2). A hit on a player spoils the chase\'s Winded.',
    raw_overrides=kit_raw('A heavy blow.', instant=True, DefenseType=_DMG_CLASS_MELEE, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_CANT_CRIT,
                          AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_IGNORE_CASTER_MODIFIERS,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- GF4 Shield Charge ------------------------------------------------------------------------------------------------

charge_cast_218083 = cast_bar(
    SPELL_CHARGE_CAST, 'Shield Charge', CHARGE_CAST_MS, 'Lowers his shield and charges.',
    f'{_D12}, GF4: the 2 s bar when the chased player is over 20 yd away, at most every 10 s. Physical, not kickable '
    '(a stun still stops it: the lane goes and the next try is 1 s later). The 4 yd lane (218084) is the registry\'s, '
    'registered with the bar (tag 569); he charges down it as the bar ends.',
    icon=_ICON_SHIELD_CHARGE,
)

charge_hit_218084 = resolve_copy(
    SPELL_CHARGE_HIT, 'Shield Charge', School.NORMAL, 'Run down by a charging ogre.',
    f'{_D12}, GF4: the 4 yd lane from him to the chased player\'s spot (1.5 yd short of a pillar, the block or the '
    'courtyard\'s edge): 50% (heroic 70%) of the reference row to every player in it, the tank included. Copy of the '
    'resolve spell (Physical).',
    icon=_ICON_SHIELD_CHARGE,
)

charge_look_218085 = self_visual(
    SPELL_CHARGE_LOOK, 'Shield Charge', GF_CHARGE,
    f'{_D12}, GF4: the charge on him (V GF_CHARGE, SV 4259). Visual only.',
    icon=_ICON_SHIELD_CHARGE,
)

# --- GF5 Winded, GF3 Shrug It Off, GF6 Blood in the Air ---------------------------------------------------------------

winded_218086 = _self_aura(
    spell_id=SPELL_WINDED, name='Winded', duration_ms=WINDED_MS, icon=_ICON_STUN, visual=GF_WINDED,
    desc='Out of breath.', aura_desc='Stunned. Damage taken increased by $s2%.',
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_STUN, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                    base_points=WINDED_DAMAGE_TAKEN_PCT - 1, die_sides=1, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_SCRIPT_PCT)],
    notes=f'{_D12}, GF5: a chase that runs its 30 s with no blow landed on a player: stunned 5 s and 50% more damage '
          'taken (the burn window). Two before 10% health and he yields (GF7). His own aura: Shrug It Off never counts '
          'it (only player-side casters count). V GF_WINDED (SV 6859).',
)

shrug_look_218087 = self_visual(
    SPELL_SHRUG_LOOK, 'Shrug It Off', GF_SHRUG,
    f'{_D12}, GF3: a control he shrugs off (the third of a kind in a chase, or a taunt past its second), with "Dat '
    'not work twice!" (V GF_SHRUG, SV 4343). Visual only.',
    icon=_ICON_FRENZY,
)

blood_heal_218088 = spell(
    id=SPELL_BLOOD_HEAL, name='Blood in the Air', school=School.NORMAL, attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL, base_points=0, die_sides=0, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded=_SCRIPT_HEAL)],
    spell_icon_id=_ICON_FRENZY,
    notes=f'{_D12}, GF6 heroic: every blow that lands on a player (not a dodge, parry or miss) heals him 1% of his '
          'maximum health (the script\'s exact amount) and gives one Ferocity stack (R20 D: was two; "More! MORE!"). '
          'V GF_BLOOD_AIR (SV 32).',
    raw_overrides=kit_raw('Smells blood.', instant=True, SpellVisualID_1=GF_BLOOD_AIR, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- HM7 Da Court's Whirlwind -----------------------------------------------------------------------------------------

court_whirl_cast_218089 = cast_bar(
    SPELL_COURT_WHIRL_CAST, 'Whirlwind', WHIRL_CAST_MS, 'Spins with his weapon out.',
    f'{_D12}, HM7 (Da Court, MOVE_FENGUS_WHIRLWIND and the last second of chases one to three): his 1 s bar where he '
    'stands (ruling 102: the hard mode\'s 1 s telegraph). Physical, not kickable. The 8 yd circle (218090) is the '
    'registry\'s (tag 621).',
    icon=_ICON_WHIRLWIND,
)

court_whirl_hit_218090 = resolve_copy(
    SPELL_COURT_WHIRL_HIT, 'Whirlwind', School.NORMAL, 'Caught in a spinning ogre.',
    f'{_D12}, HM7: 8 yd round him, 90% of the reference row to every player inside, the tank included (a move run '
    'with hardMode false: 30% / 40%). Copy of the resolve spell (Physical).',
    icon=_ICON_WHIRLWIND,
)

court_whirl_look_218091 = self_visual(
    SPELL_COURT_WHIRL_LOOK, 'Whirlwind', SK_WHIRL,
    f'{_D12}, HM7: the spin as the Whirlwind lands (V SK_WHIRL, SV 8377: Kreeg\'s whirl look; a GF_WHIRL alias is a '
    'shared-file request in the D12 report). Visual only.',
    icon=_ICON_WHIRLWIND,
)
