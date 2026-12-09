"""
Wailing Caverns build D2, Kresh (3653), the old turtle of the river, normal and heroic
(.agents/plans/wailing-caverns-build/wailing-caverns-build.HANDOFF.md s3.5 D2 digest, s3.6, s3.8, s3.9 row 3, s10 #14 B,
#26 B amended, #28 A; build spec docs/dungeons/wailing-caverns-rework.md "Kresh", S:598-733). WP-D2 owns this file: its
spells sit in kSpellsKresh 219520-219559 (modules/mod-dungeon-bosses src/WailingCaverns/WailingCavernsRework.h);
KreshLogic.h names the same ids at the same offsets (lib/test_wailing_caverns_kresh.py pins both sides). No creatures
of its own: every shape is a registry Zone on him.

- 3653 Kresh: WP-S0's binding below (boss_columns: boss_kresh_rework, SmartAI off (he has none), the s3.6 normal
  HealthModifier for 35,000, the stun immunity set 1977, INSTANCE_BIND with both assist flags, detection 12). Faction 7
  stays (s10 #14 B: he never aggroes; the group starts his fight; path 273680 is kept). The stock display 5126 stays
  (s10 #26 B amended). Heroic 350,000 is WP-H's. One creature_template_columns call for 3653 (never declare it twice).

Spells. The lanes, the churn and the spin are resolve copies the registry fires; the quake and the bite are script hits
(an exact amount, RefFlatOn with the boss as the owner). Every damage spell ignores caster modifiers (rule 2). No
kickable cast (InterruptFlags 0): the wind-up, the leg bars and the spin must land (handoff s3.5 kick table).

  219520  Ancient Shell           KR1 damage taken -50% (normal), the scaled shell bubble (V KR_SHELL, SV 94050)
  219521  Ancient Shell           KR1 heroic: -75%
  219522  Shell Slide             KR2 the 2.5 s wind-up bar (must land)
  219523  Ricochet                KR7 heroic: a later leg's 1.5 s bar (must land)
  219524  Shell Slide             KR2 / KR7 the 6 yd lane's hit, 40% (heroic 60%) and Weakened (resolve copy, Physical)
  219525  Shell Slide             KR2 the slide's trail on him (V KR_SLIDE, SV 867)
  219526  Flipped                 KR4 the 8 s window: damage taken +100%, the stun stars (V KR_STUN, SV 8538)
  219527  Cavern Quake            KR3 an impact: 5% (heroic 8%) to everyone, unavoidable (script hit, Nature)
  219528  Cavern Quake            KR3 the impact's ring and shake (V KR_QUAKE, SV 8083)
  219529  Righting Spin           KR5 the 2 s bar, usable while he is held stunned (must land)
  219530  Righting Spin           KR5 the 8 yd circle's hit, 30% (heroic 60%) and Weakened (resolve copy, Physical)
  219531  Crushing Bite           KR6 his swing: 20% of the tank row (script hit, Physical, melee class)
  219532  Churning Water          KR7 heroic: a used lane, 20% a second for 5 s (resolve copy, Frost)
  219533  Unbroken                KR7 heroic: a stack per chain that ended without a flip, one leg each for good
  219534-219559 spare.

Visual ids are WP-V's (._visuals; every look is unconfirmed until seen in game).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ATTR3_ALWAYS_HIT,
    ATTR3_NOT_A_PROC,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_template_columns, spell

from ._common import (
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    TARGET_UNIT_CASTER,
    boss_binding,
    cast_bar,
    kit_raw,
    resolve_copy,
    self_visual,
)
from ._visuals import KR_QUAKE, KR_SHELL, KR_SLIDE, KR_SPIN_SPLASH, KR_STUN

_D2 = 'Wailing Caverns build WP-D2 (Kresh)'

# --- ids (KreshLogic.h KreshSpells: the same names at the same offsets) -----------------------------------------------

KRESH = 3653

SPELL_KR_ANCIENT_SHELL = 219520
SPELL_KR_ANCIENT_SHELL_H = 219521
SPELL_KR_SLIDE_CAST = 219522
SPELL_KR_RICOCHET_CAST = 219523
SPELL_KR_SLIDE_HIT = 219524
SPELL_KR_SLIDE_LOOK = 219525
SPELL_KR_FLIPPED = 219526
SPELL_KR_CAVERN_QUAKE = 219527
SPELL_KR_QUAKE_LOOK = 219528
SPELL_KR_SPIN_CAST = 219529
SPELL_KR_SPIN_HIT = 219530
SPELL_KR_CRUSHING_BITE = 219531
SPELL_KR_CHURNING_WATER = 219532
SPELL_KR_UNBROKEN = 219533
SPELLS_USED = 14

# --- numbers (KreshLogic.h Tune; the test pins them) ------------------------------------------------------------------

SHELL_TAKEN_PCT = (-50, -75)        # normal, heroic
FLIPPED_TAKEN_PCT = 100             # double damage on his back
FLIP_MS = 8000
SLIDE_WINDUP_MS = 2500
LEG_WARN_MS = 1500
SPIN_WARN_MS = 2000
UNBROKEN_STACK_LIMIT = 99           # Tune::kUnbrokenAuraMax

# --- engine values (SharedDefines.h) ----------------------------------------------------------------------------------

_SCHOOL_MASK_ALL = 127
_DMG_CLASS_MAGIC = 1                        # SPELL_DAMAGE_CLASS_MAGIC: a script hit no defense roll bends
_DMG_CLASS_MELEE = 2                        # SPELL_DAMAGE_CLASS_MELEE (the DBC DefenseType column)
_RANGE_MELEE = 8.0                          # his reach on the stock row is short (VR flag 10); triggered anyway
_ATTR5_ALLOW_WHILE_STUNNED = 0x00000008     # the spin's bar while the script holds him stunned
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000

_SCRIPT_EXACT = f'{_D2}: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn)'
_SCRIPT_PCT = f'{_D2}: a flat percent modifier, not a damage value'

# Icons: generic (cosmetic); no stock turtle ability icon was checked.
_ICON = 1


# --- helpers ----------------------------------------------------------------------------------------------------------

def _shell(spell_id: int, heroic: bool):
    pct = SHELL_TAKEN_PCT[1 if heroic else 0]
    which = 'heroic' if heroic else 'normal'
    return spell(
        id=spell_id, name='Ancient Shell', school=School.NORMAL, dispel=0, mechanic=0,
        attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                        base_points=pct - 1, die_sides=1, misc_value=_SCHOOL_MASK_ALL,
                        implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_SCRIPT_PCT)],
        spell_icon_id=_ICON,
        notes=f'{_D2}, KR1 ({which}): his shell, {-pct}% less damage taken, the whole fight but the 8 s on his back '
              '(the script removes it at the flip and puts it back as he rights himself; reasserted every second, '
              'rule 25). Not dispellable or purgeable (Dispel none), no mechanic: his stun immunity set 1977 never '
              'touches it. V KR_SHELL (SV 94050: Shell Shield 26064\'s bubble scaled to a 4.4 yd turtle).',
        raw_overrides=kit_raw('An ancient shell turns most blows aside.', 'Damage taken reduced.', instant=True,
                              SpellVisualID_1=KR_SHELL, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _script_hit(*, spell_id: int, name: str, school: School, desc: str, notes: str):
    """A hit whose amount the script sets (CastCustomSpell base point 0: exact; RefFlatOn of the reference row, the tank
    row on the tank), single target, no threat, always hits, cannot crit, ignores his modifiers and line of sight (the
    Dire Maul _script_hit pattern)."""
    return spell(
        id=spell_id, name=name, school=school, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)],
        spell_icon_id=_ICON, notes=notes,
        raw_overrides=kit_raw(desc, instant=True, AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION
                              | ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT,
                              AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
                              AttributesEx4=ATTR4_NO_CAST_LOG, DefenseType=_DMG_CLASS_MAGIC),
    )


# --- the boss ---------------------------------------------------------------------------------------------------------

kresh_3653 = creature_template_columns(KRESH, **boss_binding(KRESH))

# --- KR1 Ancient Shell ------------------------------------------------------------------------------------------------

ancient_shell_219520 = _shell(SPELL_KR_ANCIENT_SHELL, heroic=False)
ancient_shell_heroic_219521 = _shell(SPELL_KR_ANCIENT_SHELL_H, heroic=True)

# --- KR2 Shell Slide, KR7 Ricochet ------------------------------------------------------------------------------------

slide_cast_219522 = cast_bar(
    SPELL_KR_SLIDE_CAST, 'Shell Slide', SLIDE_WINDUP_MS, 'Pulls into his shell and turns toward a far foe.',
    f'{_D2}, KR2: the 2.5 s wind-up on himself (emote line 0). The 6 yd lane (219524, tag 660) from him through the '
    'farthest player to the wall locks as it starts and lands as it ends; then he slides down it. Not kickable '
    '(InterruptFlags 0) and he is stun immune: it always lands. No emote animation (s10 #26 B amended: the stock '
    'turtle has none).',
)

ricochet_cast_219523 = cast_bar(
    SPELL_KR_RICOCHET_CAST, 'Ricochet', LEG_WARN_MS, 'Caroms off the rock toward a far foe.',
    f'{_D2}, KR7 heroic: a later leg\'s 1.5 s bar at an impact; the new lane (219524, tag 661) is aimed at the player '
    'then farthest from him. Not kickable; a refused bar only loses the look (the registry lane still lands).',
)

slide_hit_219524 = resolve_copy(
    SPELL_KR_SLIDE_HIT, 'Shell Slide', School.NORMAL, 'Run down by a sliding shell.',
    f'{_D2}, KR2 / KR7: the 6 yd lane from him to the wall: 40% (heroic 60%) of the reference row to everyone in it, '
    'the baiter and the tank included (the tank row on the tank), and Weakened (the registry). Copy of the resolve '
    'spell (Physical).',
)

slide_look_219525 = self_visual(
    SPELL_KR_SLIDE_LOOK, 'Shell Slide', KR_SLIDE,
    f'{_D2}, KR2: the trail and dust on him as he slides (V KR_SLIDE, SV 867: Charge\'s). Visual only.',
)

# --- KR4 on his back --------------------------------------------------------------------------------------------------

flipped_219526 = spell(
    id=SPELL_KR_FLIPPED, name='Flipped', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=FLIP_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                    base_points=FLIPPED_TAKEN_PCT - 1, die_sides=1, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_SCRIPT_PCT)],
    spell_icon_id=_ICON,
    notes=f'{_D2}, KR4: a run of 30 yd or more (heroic: every leg) cracks him on the rock: 8 s with his shell off and '
          'double damage taken. s10 #26 B amended: shown as a stun on the stock turtle: the stars overhead (V '
          'KR_STUN, SV 8538, StunSwirl with no animation), and the script holds him with SetControlled(true, '
          'UNIT_STATE_STUNNED) for the 8 s, not a stun spell (he is stun immune, set 1977, which blocks player stuns '
          'only). This aura has no stun effect and no mechanic, so the set never strips it (rule 8). Not dispellable.',
    raw_overrides=kit_raw('Cracked against the rock.', 'On his back: damage taken doubled.', instant=True,
                          SpellVisualID_1=KR_STUN, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- KR3 Cavern Quake -------------------------------------------------------------------------------------------------

cavern_quake_219527 = _script_hit(
    spell_id=SPELL_KR_CAVERN_QUAKE, name='Cavern Quake', school=School.NATURE,
    desc='The cavern shakes as a great shell strikes the rock.',
    notes=f'{_D2}, KR3: every impact (each leg\'s end, a flip or not): 5% (heroic 8%) of the reference row to everyone '
          'in the fight, the tank row on the tank. Unavoidable, no Weakened (a healer check). Nature, so armor does '
          'not bend the number.',
)

quake_look_219528 = self_visual(
    SPELL_KR_QUAKE_LOOK, 'Cavern Quake', KR_QUAKE,
    f'{_D2}, KR3: the impact\'s ring and camera shake on him (V KR_QUAKE, SV 8083). Visual only.',
)

# --- KR5 Righting Spin ------------------------------------------------------------------------------------------------

spin_cast_219529 = spell(
    id=SPELL_KR_SPIN_CAST, name='Righting Spin', school=School.NORMAL, cast_time_ms=SPIN_WARN_MS, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON,
    notes=f'{_D2}, KR5: the 2 s bar in the last 2 s on his back (emote line 3), cast while the script holds him '
          'stunned (SPELL_ATTR5_ALLOW_WHILE_STUNNED). The 8 yd circle (219530, tag 663) is the hit; a refused bar '
          'only loses the look. Not kickable (InterruptFlags 0).',
    raw_overrides=kit_raw('Spins back onto his feet.', InterruptFlags=0, PreventionType=0,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AttributesEx5=_ATTR5_ALLOW_WHILE_STUNNED),
)

spin_hit_219530 = resolve_copy(
    SPELL_KR_SPIN_HIT, 'Righting Spin', School.NORMAL, 'Struck by a spinning shell.',
    f'{_D2}, KR5: the 8 yd circle on him as the 8 s end: 30% (heroic 60%) of the reference row, the tank included (the '
    'tank row), Weakened (the registry), and a 5 yd push by script (a jump away from him, landing checked against his '
    'corridor and the collision). Copy of the resolve spell (Physical). V KR_SPIN_SPLASH (SV 7680, the water '
    'elemental\'s splash).',
    visual=KR_SPIN_SPLASH,
)

# --- KR6 Crushing Bite ------------------------------------------------------------------------------------------------

crushing_bite_219531 = spell(
    id=SPELL_KR_CRUSHING_BITE, name='Crushing Bite', school=School.NORMAL, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=_RANGE_MELEE, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)],
    spell_icon_id=_ICON,
    notes=f'{_D2}, KR6: his swing in place of his stock melee, every 3 s on his victim in reach: about 20% of the tank '
          'row (a guess, s7 #29 A: one retune after the clears; the spec names one number for both difficulties). '
          'Physical and melee class: miss, dodge, parry and armor apply. No threat, cannot crit, ignores his '
          'modifiers (rule 2).',
    raw_overrides=kit_raw('A slow, crushing bite.', instant=True, DefenseType=_DMG_CLASS_MELEE,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_CANT_CRIT,
                          AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_IGNORE_CASTER_MODIFIERS,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- KR7 Churning Water, Unbroken -------------------------------------------------------------------------------------

churning_water_219532 = resolve_copy(
    SPELL_KR_CHURNING_WATER, 'Churning Water', School.FROST, 'The water churns in a shell\'s wake.',
    f'{_D2}, KR7 heroic: each used lane lingers 5 s as a persistent Zone (tag 662), 20% of the reference row a second '
    'to everyone in it (the tank row on the tank). No Weakened (a lingering zone). Copy of the resolve spell (Frost).',
)

unbroken_219533 = spell(
    id=SPELL_KR_UNBROKEN, name='Unbroken', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON,
    notes=f'{_D2}, KR7 heroic: a stack each time a chain ends without a flip; each stack adds one leg to every later '
          'Shell Slide (no cap; the leg count\'s technical ceiling is 16, logged). Stacks set by DungeonKit::AddStacks '
          'and reasserted every second (rule 25). Not dispellable. No look of its own (the buff\'s counter).',
    raw_overrides=kit_raw('The shell held.', 'Each stack adds a leg to his slides.', instant=True,
                          CumulativeAura=UNBROKEN_STACK_LIMIT, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
