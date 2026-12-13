"""
Razorfen Downs build D5, Ragglesnout, the rare (7354)
(.agents/plans/razorfen-downs-build/razorfen-downs-build.HANDOFF.md s3.5 D5, s3.6; build spec
docs/dungeons/razorfen-downs-rework.md "Ragglesnout (rare)", ruling 21). WP-D5 owns this file: its spells sit in
221880-221899, its creature slot 301988 stays unused (modules/mod-dungeon-bosses src/RazorfenDowns/
RazorfenDownsRework.h; RagglesnoutLogic.h names the same spell ids; the texts are the core SQL rev
rev_ragglesnout_razorfen_downs.sql).

- 7354 Ragglesnout, the rare: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the
  stock rows), the s3.6 normal HealthModifier, immunity 1977, INSTANCE_BIND with both assist flags, detection 12): mage
  37 base 970 x 82.475 = 80,001; the stock DamageModifier, level, rare elite rank and faction 152 stay. One
  creature_template_columns call per entry (never declare it twice): a WP adds its columns to this call. His heroic
  275,000 is WP-H's override (source/world/dungeons/razorfen_downs.py).
- No creature or object of its own: the burst's look is cast by the marked player on themselves (a stalker would only
  have to be cleaned up).

His 30% roll is the instance's (s7 #17 A, saved once per instance), not this file's.

Spells. The mark, the seizure, Pain and the burst's look are cast triggered by the script, so no school lockout of a
kick on his two bars ever stops them (rule 124). The two bars are real casts:

  221880  Shadow Bolt      RG3 the 3 s bar on his target, 15% (heroic 25%) of the reference row (the tank row on the
                           tank), Shadow; interruptible (SV 64)
  221881  Heal             RG2 the 3 s bar on himself below 40% health, every 15 s, 10% (heroic 20%) of his own health
                           (HEAL_PCT, the script's base point); Holy; interruptible (SV 135)
  221882  Shadow Word: Pain  RG4 a random player, 18 s, 2% (heroic 4%) of the reference row every 3 s (the kit's
                           spell_dungeon_refflat_periodic, the tank row on the tank); Magic (SV 71)
  221883  Dominate Mind    RG1 the 3.5 s mark on a player (the registry's Spread carrier; SV 7645); Magic: a dispel
                           inside the 3 s takes the ring away
  221884  Dominate Mind    RG1 the seizure, 2 s (a stun; SV 7645): the seized player takes nothing
  221885  Dominate Mind    RG1 the burst on the others (resolve copy, Shadow), 40% (heroic 60%) and Weakened
  221886  Dominate Mind    RG1 the burst's ring on the seized player (SV 94150, about 8 yd)
  221887-221899 spare.

Visual ids are WP-V's (._visuals); V's constants for the stock Shadow Bolt, Heal and Pain looks do not exist yet, so the
three stock ids are local below (a shared-file request in the D5 report asks V to move them).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ATTR3_ALWAYS_HIT,
    self_visual,
)
from lib.dsl.registry import creature_template_columns, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    aura_text,
    boss_binding,
    boss_emote,
    kit_raw,
    resolve_copy,
)
from ._visuals import RG_DOMINATE, RG_SHADOW_BURST

RAGGLESNOUT = 7354

ragglesnout_7354 = creature_template_columns(RAGGLESNOUT, **boss_binding(RAGGLESNOUT))

_D5 = 'Razorfen Downs build WP-D5 (Ragglesnout)'
_SCRIPT_BP = ('Razorfen Downs Ragglesnout: a percent of reference health the script sets as the base point '
              '(DungeonKit::RefFlatOn, the tank row on the tank)')
_SCRIPT_HEAL = 'Razorfen Downs Ragglesnout: a percent of his own maximum health (the script\'s base point)'
_SCRIPT_REFFLAT = ('Razorfen Downs Ragglesnout: a percent of reference health in hundredths, set at every tick by the '
                   'kit\'s spell_dungeon_refflat_periodic (DungeonKit::RefFlatOn)')

# --- constants (RagglesnoutLogic.h Tune; lib/test_razorfen_downs_ragglesnout.py pins each against the header) --------

BOLT_CAST_MS = 3000                 # kBoltCastMs
HEAL_CAST_MS = 3000                 # kHealCastMs
HEAL_PCT = 10                       # kHealPct normal (heroic 20 through the script's base point)
CAST_RANGE = 40.0                   # the stock bolt's reach
PAIN_MS = 18000                     # kPainDurationMs
PAIN_TICK_MS = 3000                 # kPainTickMs
PAIN_PCT_HUNDREDTHS = 200           # kPainPct normal (2%)
PAIN_PCT_HUNDREDTHS_HEROIC = 400    # kPainPct heroic (4%)
MARK_MS = 3500                      # kMarkAuraMs: the ring warns 3 s (kMarkWarnMs); the aura outlasts it by 0.5 s
SEIZE_MS = 2000                     # kSeizeMs

# V's looks of the stock spells (Spell.dbc SpellVisualID_1 of the named spell; read from the stock DBC 2026-12-12):
# local until V's file names them.
RG_SHADOW_BOLT = 64                 # Shadow Bolt 12471
RG_HEAL = 135                       # Heal 12039
RG_PAIN = 71                        # Shadow Word: Pain 11639

# Stock icons (Spell.dbc SpellIconID of the named spell; read from the stock DBC 2026-12-12).
_ICON_SHADOW_BOLT = 213             # Shadow Bolt 12471
_ICON_HEAL = 104                    # Heal 12039
_ICON_PAIN = 234                    # Shadow Word: Pain 11639
_ICON_DOMINATE = 235                # Dominate Mind 7645

_TARGET_UNIT_TARGET_ENEMY = 6
_DEFENSE_MAGIC = 1
_DISPEL_MAGIC = 1
_MECHANIC_STUN = 12
_PREVENTION_SILENCE = 1
_INTERRUPT_FLAGS_KICKABLE = 15
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # SpellDefines.h AURA_INTERRUPT_FLAG_CHANGE_MAP: leaving the map

# --- RG3 Shadow Bolt, RG2 Heal ---------------------------------------------------------------------------------------

shadow_bolt_221880 = spell(
    id=221880, name='Shadow Bolt', school=School.SHADOW, dispel=0, mechanic=0, cast_time_ms=BOLT_CAST_MS,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=CAST_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                    implicit_target_a=_TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_BP)],
    spell_icon_id=_ICON_SHADOW_BOLT,
    notes=f'{_D5}, RG3: from 2 s, every 3.5 s: a 3 s cast on his target, 15% (heroic 25%) of the reference row, the '
          'tank row on the tank (the script\'s base point). Cast for real (the bar shows), 40 yd, interruptible and '
          'silence-preventable (InterruptFlags 15, PreventionType silence; his immunity set 1977 holds no interrupt '
          'or silence): the descriptor\'s interrupt list, priority 1 (a reward). Shadow, so it never shares a school '
          'lockout with the Holy Heal (rule 124). Needs line of sight (he closes in when a pillar hides his target). '
          'Shadow Bolt 12471\'s SV 64.',
    raw_overrides=kit_raw('Hurls a bolt of shadow at an enemy.', InterruptFlags=_INTERRUPT_FLAGS_KICKABLE,
                          PreventionType=_PREVENTION_SILENCE, DefenseType=_DEFENSE_MAGIC,
                          SpellVisualID_1=RG_SHADOW_BOLT, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_CANT_CRIT,
                          AttributesEx3=ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

heal_221881 = spell(
    id=221881, name='Heal', school=School.HOLY, dispel=0, mechanic=0, cast_time_ms=HEAL_CAST_MS, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL_PCT, base_points=HEAL_PCT, die_sides=0,
                    implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_SCRIPT_HEAL)],
    spell_icon_id=_ICON_HEAL,
    notes=f'{_D5}, RG2: below 40% of his health, every 15 s: a 3 s cast on himself, 10% (heroic 20%: the script\'s '
          'base point) of his maximum health. Cast for real (not triggered: the bar shows), interruptible and '
          'silence-preventable (InterruptFlags 15, PreventionType silence): the descriptor\'s interrupt list, '
          'priority 2 normal (a reward), 4 heroic (expected: an unkicked heroic Heal is 55,000 health). Holy: the '
          'Shadow Bolt and Dominate Mind never share its lockout (rule 124). Heal 12039\'s SV 135.',
    raw_overrides=kit_raw('Heals Ragglesnout.', InterruptFlags=_INTERRUPT_FLAGS_KICKABLE,
                          PreventionType=_PREVENTION_SILENCE, DefenseType=_DEFENSE_MAGIC,
                          SpellVisualID_1=RG_HEAL, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- RG4 Shadow Word: Pain -------------------------------------------------------------------------------------------

pain_221882 = spell(
    id=221882, name='Shadow Word: Pain', school=School.SHADOW, dispel=_DISPEL_MAGIC, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=PAIN_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE,
                    base_points=PAIN_PCT_HUNDREDTHS - 1, die_sides=1, amplitude=PAIN_TICK_MS,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_SCRIPT_REFFLAT)],
    spell_icon_id=_ICON_PAIN,
    notes=f'{_D5}, RG4: from 8 s, every 15 s, on a random player not already in it (the tank too): 18 s, a tick every '
          '3 s of 2% (heroic 4%) of the reference row (EffectBasePoints 200 hundredths, EffectMiscValueB 400 on '
          'heroic; the tank row on the tank) through the kit\'s spell_dungeon_refflat_periodic; ignores caster '
          'modifiers. Cast triggered by the script, so no lockout stops it. Magic: the dispel list, priority 1 (a '
          'reward). Shadow Word: Pain 11639\'s SV 71. AuraInterruptFlags CHANGE_MAP.',
    raw_overrides=kit_raw('Shadow damage over time.', aura_text('Taking Shadow damage over time.'), instant=True,
                          InterruptFlags=0, PreventionType=0, DefenseType=_DEFENSE_MAGIC,
                          EffectMiscValueB_1=PAIN_PCT_HUNDREDTHS_HEROIC, SpellVisualID_1=RG_PAIN,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
scripted_by(pain_221882, 'spell_dungeon_refflat_periodic')

# --- RG1 Dominate Mind -----------------------------------------------------------------------------------------------

mark_221883 = spell(
    id=221883, name='Dominate Mind', school=School.SHADOW, dispel=_DISPEL_MAGIC, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=MARK_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_DOMINATE,
    notes=f'{_D5}, RG1: first at 10 s, then every 20 s: one random player who is not his target (heroic two, and '
          'every player a burst hits next, the tank excepted) carries the mark and his emote "%s reaches into $N\'s '
          'mind!". The registry\'s Spread (8 yd, 3 s warning, SelfTrigger on this aura) is carried by whoever holds '
          'it, so a Magic dispel inside the 3 s takes the ring away (the reward). The aura outlasts the warning by '
          '0.5 s so its carrier still holds it when the ring lands; the script removes it then. Cast triggered '
          '(instant, no bar), never a school lockout. Lands through immunities (Divine Shield cannot shed it). '
          'Dominate Mind 7645\'s SV 7645 (V RG_DOMINATE).',
    raw_overrides=kit_raw('Marks a player for the burst of Ragglesnout\'s mind control.',
                          aura_text('The mind control erupts in a burst of shadow. Dispel it to stop the burst.'),
                          instant=True, InterruptFlags=0, PreventionType=0, DefenseType=_DEFENSE_MAGIC,
                          SpellVisualID_1=RG_DOMINATE, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

seized_221884 = spell(
    id=221884, name='Dominate Mind', school=School.SHADOW, dispel=0, mechanic=_MECHANIC_STUN,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=SEIZE_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_STUN, base_points=0, mechanic=_MECHANIC_STUN,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_DOMINATE,
    notes=f'{_D5}, RG1: the marked player\'s seizure, 2 s, as the ring lands (the 2 s loss-of-control limit; a stun, '
          'stun mechanic: trinkets and immunities answer it). The seized player takes nothing from their own burst '
          '(the registry skips its carrier). Not dispellable (it is short). Dominate Mind 7645\'s SV 7645.',
    raw_overrides=kit_raw('Seized by Ragglesnout.', aura_text('Seized.'), instant=True, InterruptFlags=0,
                          PreventionType=0, SpellVisualID_1=RG_DOMINATE, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

burst_221885 = resolve_copy(
    221885, 'Dominate Mind', School.SHADOW, 'A burst of shadow erupts from the seized.',
    f'{_D5}, RG1: the 8 yd burst from each seized player on every other player inside: 40% (heroic 60%) of the '
    'reference row (the tank row on the tank) and 1 Weakened; the seized player takes nothing. Heroic: every player '
    'it hits (the tank excepted) is marked next. Copy of the resolve spell 205001 (Shadow).',
    icon=_ICON_DOMINATE,
)

burst_look_221886 = self_visual(
    221886, 'Dominate Mind', RG_SHADOW_BURST,
    f'{_D5}, RG1: the burst\'s ring on the seized player, cast by that player on themselves as the ring lands (V '
    'RG_SHADOW_BURST, SV 94150: the shadow burst at 0.65, about 8 yd). Visual only; nothing stands on the ground.',
    icon=_ICON_DOMINATE, school=School.SHADOW,
)

# --- texts (rule 99: a boss emote, type 41; hand SQL in rev_ragglesnout_razorfen_downs.sql, rendered by
# _common.creature_text_sql(RAGGLESNOUT, TEXTS, TEXT_COMMENT); RagglesnoutLogic.h RagglesnoutTexts names the group) ----

TEXT_COMMENT = 'Ragglesnout (Razorfen Downs build D5)'
TEXTS = [
    boss_emote(0, "%s reaches into $N's mind!"),
]
