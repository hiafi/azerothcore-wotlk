"""
Zul'Gurub build WP-D4H: High Priest Thekal's hard mode, Tigers (heroic only; .agents/plans/zul-gurub-build/
zul-gurub-build.HANDOFF.md s3.7.4, s3.5 rule 32; build spec docs/dungeons/zul-gurub-rework.md "## High Priest Thekal",
"Hard mode", rulings 86 and 95-98, the Build spec's HM columns). WP-D4H owns this file; WP-S0 wrote the stub. The
engine side is modules/mod-dungeon-bosses src/ZulGurub/thekal_hard_mode.cpp (on D4's ThekalFight.h hooks), the pure
rules ThekalHardModeLogic.h (lib/test_zul_gurub_thekal_hard_mode.py pins both sides). Thekal's yell (group 8) is
data/sql/updates/pending_db_world/rev_thekal_hard_mode_zul_gurub.sql. The trigger, the kill slot and the GM arming are
S0's (the instance, the altar of Shirvallah, `.dbtest zg hardmode thekal on`).

No new creature: the three tigers are Thekal (the stock Tigon form 24169) and the zealots on WP-V's displays
DISPLAY_LORKHAN_TIGER 90924 and DISPLAY_ZATH_TIGER 90925 (set by the script, no scale passed); the troll spirits are
D4's 301435-301437 (301435 was minted for this WP). The rest of phase 2 reuses D4's spells (Lacerate 215733, Pounce
215725-215728, Force Punch 215729-215731, Maul 215734, Broken Oath 215700, Oathbound Fury 215701, the spirits'
Bladestorm 215704-215707, Prayer 215708-215709, Smite volley 215714, Frenzy 215736, Enrage 215737, Lost to the Tiger
215738).

Spells (the slice 215770-215799; 215776-215799 spare):

  215770  Roar of Shirvallah  TK13 HM: 20% of the reference row and 2% more a Lacerate stack on the player (the script
                              sets the amount: RefFlatOn with Thekal as the owner), then a Lacerate stack on everyone
  215771  Lick Wounds         TK18 Lor'Khan: a 4 s cast that heals the lowest tiger 10% (the script's amount); Nature,
                              interruptible: the bots' kick list (rule 20: he casts nothing else, no lockout clash)
  215772  Bloodletting        TK19 Lor'Khan: the marked player's tell for the 6 s RunOut (the registry's 8 yd ring)
  215773  Scent of Blood      TK20 Zath: the prey's tell for the 1.5 s warning (the white mark SV 7262)
  215774  Scent of Blood      TK20 the leap's circle: resolve copy, Physical (30%, the tank row on the tank)
  215775  Rake                TK20 Zath rakes the player nearest his landing: 15% (designer question 2), Physical
"""

from lib.dsl import AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR2_IGNORE_LINE_OF_SIGHT, ICON_GENERIC
from lib.dsl.registry import custom_attr, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
    ATTR3_ALWAYS_HIT,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    TARGET_UNIT_TARGET_ANY,
    kit_raw,
    resolve_copy,
)
from ._visuals import TK_GREAT_HEAL, TK_LACERATE, TK_MAUL, TK_ROAR, TK_SCENT

_D4H = "Zul'Gurub build WP-D4H (Thekal's hard mode, Tigers)"
_CU_IGNORE_ARMOR = 0x00008000           # SPELL_ATTR0_CU_IGNORE_ARMOR: Unit::IsDamageReducedByArmor skips it

# --- ids (ThekalHardModeLogic.h; the test pins each against the header) -----------------------------------------------

SPELL_HM_ROAR = 215770
SPELL_LICK_WOUNDS = 215771
SPELL_BLOODLETTING = 215772
SPELL_SCENT_OF_BLOOD = 215773
SPELL_SCENT_LEAP_HIT = 215774
SPELL_RAKE = 215775

# --- numbers (ThekalHardModeLogic.h Tune) -----------------------------------------------------------------------------

LICK_CAST_MS = 4000                     # Tune::kLickCastMs
BLOODLETTING_MARK_MS = 6500             # Tune::kBloodlettingMs 6 s + 0.5 s (the ring resolves at 6 s)
SCENT_MARK_MS = 2000                    # Tune::kScentWarnMs 1.5 s + 0.5 s
RAKE_HUNDREDTHS = 1500                  # Tune::kRakePct 15

_DEFENSE_MELEE = 2
_INTERRUPT_KICK = 15                    # SpellInterruptFlags: movement, pushback, interrupt, auto attack
_PREVENTION_SILENCE = 1

_SCRIPT_AMOUNT = f"{_D4H}: the amount is set by the script (CastCustomSpell base point 0)"
_SCRIPT_REFFLAT = f"{_D4H}: a percent of the reference row (the kit's spell_dungeon_refflat_damage)"

_RAW_HIT = dict(
    AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION | ATTR1_NO_THREAT,
    AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT,
    AttributesEx3=ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
    InterruptFlags=0,
    PreventionType=0,
)


def _tell(spell_id: int, name: str, duration_ms: int, visual: int, aura_desc: str, notes: str):
    """A player's tell (a dummy debuff the script puts on, triggered): no dispel, nothing it does on its own."""
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_AURA_IS_DEBUFF,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=ICON_GENERIC, notes=notes,
        raw_overrides=kit_raw('', aura_desc, instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                              InterruptFlags=0, PreventionType=0),
    )


# --- TK13 HM the Roar -------------------------------------------------------------------------------------------------

hm_roar_215770 = spell(
    id=SPELL_HM_ROAR, name='Roar of Shirvallah', school=School.NORMAL, dispel=0, mechanic=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_SCRIPT_AMOUNT)],
    spell_icon_id=ICON_GENERIC,
    notes=f'{_D4H}, TK13 HM (rulings 96, 98): every 20 s from the tigers\' form, on everyone fighting: 20% of the '
          'reference row and 2% more a Lacerate stack on the player (RefFlatOn with Thekal as the owner, the tank row '
          'on a tank: the script\'s amount, exact with die sides 0), then a Lacerate stack (215733) on each. Ten Roars '
          'in a 3:30 phase leave ten stacks and a 40% last Roar: the heal check. Healed through. SV 3949.',
    raw_overrides=kit_raw('The tiger roars and every wound opens.', instant=True, SpellVisualID_1=TK_ROAR,
                          DefenseType=_DEFENSE_MELEE, **_RAW_HIT),
)

# --- TK18 Lick Wounds, TK19 Bloodletting (Lor'Khan, the Pale Tiger) ---------------------------------------------------

lick_wounds_215771 = spell(
    id=SPELL_LICK_WOUNDS, name='Lick Wounds', school=School.NATURE, dispel=0, mechanic=0, cast_time_ms=LICK_CAST_MS,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL, base_points=0, die_sides=0, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_SCRIPT_AMOUNT)],
    spell_icon_id=ICON_GENERIC,
    notes=f'{_D4H}, TK18: every 25 s Lor\'Khan casts it on the lowest standing tiger, 4 s, 10% of its max health (the '
          'script\'s amount). Interruptible (InterruptFlags 15) and silence-preventable: on the bots\' kick list '
          '(priority 3). A stun or a silence also stops it (his -225 immunity set leaves both open). Nature, the only '
          'school he casts (rule 20). SV 7261 (Great Heal\'s glow).',
    raw_overrides=kit_raw('The pale tiger licks a brother\'s wounds.', SpellVisualID_1=TK_GREAT_HEAL,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG,
                          InterruptFlags=_INTERRUPT_KICK, PreventionType=_PREVENTION_SILENCE),
)

bloodletting_215772 = _tell(
    SPELL_BLOODLETTING, 'Bloodletting', BLOODLETTING_MARK_MS, TK_LACERATE,
    'Your blood runs. When this ends, everyone within 8 yards of you takes half your Lacerate stacks.',
    f'{_D4H}, TK19: every 30 s 1 per 5 players are marked for 6 s (a RunOut, the registry\'s 8 yd ring); when it '
    'ends, everyone within 8 yd of a marked player gains half that player\'s Lacerate stacks, rounded down (the script '
    'adds them to Thekal\'s Lacerate). SV 802.')

# --- TK20 Scent of Blood (Zath, the Stalker) --------------------------------------------------------------------------

scent_of_blood_215773 = _tell(
    SPELL_SCENT_OF_BLOOD, 'Scent of Blood', SCENT_MARK_MS, TK_SCENT,
    'Zath has your scent. He lands where you stand.',
    f'{_D4H}, TK20: every 8 s Zath hunts the player with the most Lacerate stacks (ties random): this tell for the '
    '1.5 s warning while a 6 yd circle marks their spot. SV 7262 (the white mark).')

scent_leap_hit_215774 = resolve_copy(
    SPELL_SCENT_LEAP_HIT, 'Scent of Blood', School.NORMAL, 'Zath lands.',
    f'{_D4H}, TK20: the leap\'s 6 yd circle on the prey\'s spot, 30% (the tank row on a tank), a Lacerate stack on '
    'each hit by the script.')

rake_215775 = spell(
    id=SPELL_RAKE, name='Rake', school=School.NORMAL, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=RAKE_HUNDREDTHS - 1, die_sides=1,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_SCRIPT_REFFLAT)],
    spell_icon_id=ICON_GENERIC,
    notes=f'{_D4H}, TK20: after each landing Zath rakes the player nearest his spot (within 8 yd), 15% of the '
          'reference row (the spec gives no number: designer question 2). SV 166 (Maul\'s swipe).',
    raw_overrides=kit_raw('Zath rakes the nearest.', instant=True, SpellVisualID_1=TK_MAUL,
                          DefenseType=_DEFENSE_MELEE, **_RAW_HIT),
)
scripted_by(rake_215775, 'spell_dungeon_refflat_damage')

# The Physical percent hits ignore armor (as D4's: the percent is exact on cloth and plate, ruling 96's heal check).
PHYSICAL_PERCENT_SPELLS = (hm_roar_215770, scent_leap_hit_215774, rake_215775)
for _physical in PHYSICAL_PERCENT_SPELLS:
    custom_attr(_physical, _CU_IGNORE_ARMOR)
