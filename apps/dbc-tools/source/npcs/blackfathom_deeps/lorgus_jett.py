"""
Blackfathom Deeps build D5, Lorgus Jett (12902), the counted shield
(.agents/plans/blackfathom-deeps-build/blackfathom-deeps-build.HANDOFF.md s3.5 D5 digest and kick table, s3.6, s3.8,
s3.9 row 7; build spec docs/dungeons/blackfathom-deeps-rework.md "Lorgus Jett", S:775-915). WP-D5 owns this file: its
spells sit in 221240-221299, its creatures in 301940-301942 (modules/mod-dungeon-bosses
src/BlackfathomDeeps/BlackfathomDeepsRework.h); LorgusJettLogic.h names the same ids at the same offsets, pinned both
sides by tests/blackfathom_deeps_lorgus_jett_test.cpp and lib/test_blackfathom_deeps_lorgus_jett.py.

- 12902 Lorgus Jett: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the stock
  rows), the s3.6 normal HealthModifier, immunity 1977, INSTANCE_BIND with both assist flags, detection 12): paladin
  24 base 571 x 60.25 = 34,403; the stock DamageModifier 1.7 and faction 128 stay; the rank is 3 (boss, user ruling
  2026-12-11, HANDOFF s10 Q9 B; the heroic row follows through _LORGUS_RANK in world/dungeons/blackfathom_deeps.py).
  One creature_template_columns call per entry (never declare it twice).
- 301940 Stormcall Totem: an air totem look (V DISPLAY_STORMCALL_TOTEM, CDI 90879), a totem, level 24, about 600
  health (HealthModifier 0.922 on the warrior base 651; the script sets 600, heroic 6,000), no melee, rooted and
  passive (npc_bfd_stormcall_totem_rework). While Lorgus is shielded each standing one adds a charge every 4 s.
- 301941 Grounding Totem (heroic only): an earth totem look (V DISPLAY_GROUNDING_TOTEM, CDI 90878, so it reads apart
  from the Stormcall's air look; INT repointed the constant), 8,000 health
  (HealthModifier 12.29; the script sets it), npc_bfd_grounding_totem_rework. While it stands Grounded gives no bonus.
- 301942 spare.

Spells. The hits are a percent of the reference row (the tank row on the tank) through the registry: resolve copies of
the resolve spell, so the damage is set per target by the registry's script and nothing here carries a number.
Weakened is the registry's own (rule 22). Both bars are kickable (the kick table: InterruptFlags 15, PreventionType 1);
nothing of his must land. Texts carry no number (rule 99).

  221240  Lightning Shield   his buff: the stack count is the charges (the script sets it); Magic, so a purge or
                             Dispel Magic strips it (normal: every charge; heroic: half of what is left, on every
                             dispel, the script's; HANDOFF s10 R-1 Q4 B)
  221241  Static             the zapped attacker's stacks, 10 s; not dispellable (the kick table)
  221242  Lightning Shield   the zap of a spent charge: resolve copy (Nature)
  221243  Lightning Bolt     the 3 s bar at a random player (a copy of 12167: SV 173); kickable
  221244  Lightning Bolt     its landing: resolve copy (Nature)
  221245  Overload           the 8 yd burst on him: resolve copy (Nature)
  221246  Overload           the burst's look (V LJ_OVERLOAD, SV 94119)
  221247  Grounded           the burn window: damage taken +50% (the script's amount), 8 s or more
  221248  Lightning Shield   the 3 s recast bar (SV 37); kickable
  221249  Lightning Bolt     heroic: a charge left at 12 s, thrown at a random player: resolve copy (Nature, SV 173)
  221250  Call Lightning     a Stormcall Totem's charge into him (V LJ_STRIKE, SV 90702), cast by the totem
  221251-221299 spare.

creature_text: TEXTS below, written by the hand rev
data/sql/updates/pending_db_world/rev_lorgus_jett_blackfathom_deeps.sql (dbc-tools has no creature_text table).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    FACTION_BLACKFATHOM,
    FLAGS_EXTRA_DONT_CALL_ASSISTANCE,
    FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    FLAGS_EXTRA_NO_XP,
    KIT_CREATURE,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    aura_text,
    boss_binding,
    boss_emote,
    heroic_entry,
    kit_raw,
    resolve_copy,
    self_visual,
    yell,
)
from ._visuals import (
    DISPLAY_GROUNDING_TOTEM,
    DISPLAY_STORMCALL_TOTEM,
    LJ_GROUNDED,
    LJ_OVERLOAD,
    LJ_SHIELD,
    LJ_STATIC,
    LJ_STRIKE,
)

LORGUS_JETT = 12902
STORMCALL_TOTEM = 301940
GROUNDING_TOTEM = 301941

_D5 = 'Blackfathom Deeps build WP-D5 (Lorgus Jett)'

# The spell ids (LorgusJettLogic.h LorgusJettSpells: kSpellSlice.first + n). lib/test_blackfathom_deeps_lorgus_jett.py
# pins them.
LIGHTNING_SHIELD = 221240
STATIC = 221241
ZAP = 221242
LIGHTNING_BOLT = 221243
LIGHTNING_BOLT_HIT = 221244
OVERLOAD_HIT = 221245
OVERLOAD_LOOK = 221246
GROUNDED = 221247
SHIELD_RECAST = 221248
CHARGE_BOLT = 221249
STORMCALL_PULSE = 221250
LORGUS_SPELLS = (221240, 221299)        # BlackfathomDeepsRework.h kSpellsLorgus

# LorgusJettLogic.h Tune (lib/test_blackfathom_deeps_lorgus_jett.py reads each back from the header).
BOLT_CAST_MS = 3000                     # kBoltCastMs
RECAST_CAST_MS = 3000                   # kRecastCastMs
STATIC_MS = 10000                       # kStaticMs
GROUNDED_MS = 8000                      # kGroundedMs
GROUNDED_PCT = 50                       # kGroundedPct
BOLT_RANGE_YD = 40.0                    # kBoltRangeYd

# Level 24 totems against creature_classlevelstats basehp0 (warrior 651, SELECT 2026-12-11): 651 x 0.922 = 601 and
# 651 x 12.29 = 8,001; the script sets the exact numbers (Tune kStormcallHealth, kGroundingHealth).
LEVEL = 24
STORMCALL_HEALTH_MODIFIER = 0.922
GROUNDING_HEALTH_MODIFIER = 12.29

TYPE_TOTEM = 11                         # the stock Grounding Totem 5925's type (SELECT 2026-12-11)

# Stock looks and icons (stock Spell.dbc): Lightning Bolt 12167 SV 173 icon 62; Lightning Shield 12550 SV 37 icon 19;
# Static Charge 31715 icon 122; Grounding Totem 8177 icon 1677.
_SV_LIGHTNING_BOLT = 173
_SV_LIGHTNING_SHIELD = 37
_ICON_LIGHTNING_BOLT = 62
_ICON_LIGHTNING_SHIELD = 19
_ICON_STATIC_CHARGE = 122
_ICON_GROUNDING = 1677

_DISPEL_MAGIC = 1
_STACK_LIMIT = 255                      # CumulativeAura: the client's counter (the script holds the real count)
_SCHOOL_MASK_ALL = 127
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000      # a finished cast leaves his swing timer alone
_ATTR4_CANNOT_BE_STOLEN = 0x00000040                # no Spellsteal: the charges are his alone
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000             # Static drops on a map change (the skum.py precedent)

LORGUS_RANK = 3  # CREATURE_ELITE_WORLDBOSS (user 2026-12-11, HANDOFF s10 Q9 B); the heroic row reads the same

# --- the creatures ---------------------------------------------------------------------------------------------------

lorgus_jett_12902 = creature_template_columns(LORGUS_JETT, **boss_binding(LORGUS_JETT, rank=LORGUS_RANK))


def _heroic_column(entry: int) -> dict:
    """`difficulty_entry_1` of a build unit once WP-H has predicted or minted its heroic entry (heroic_entry reads the
    lock, then HEROIC_PREDICTED); until then the unit has none and the script sets the heroic numbers itself."""
    try:
        return {'difficulty_entry_1': heroic_entry(entry)}
    except KeyError:
        return {}


_TOTEM = {
    **KIT_CREATURE, 'faction': FACTION_BLACKFATHOM, 'type': TYPE_TOTEM, 'minlevel': LEVEL, 'maxlevel': LEVEL,
    'unit_class': 1, 'rank': 0, 'unit_flags': 0, 'detection_range': 0.0, 'DamageModifier': 0.0, 'lootid': 0,
    'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0, 'maxgold': 0, 'AIName': '', 'RegenHealth': 0,
    'flags_extra': FLAGS_EXTRA_NO_XP | FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
}

stormcall_totem_301940 = creature_template(
    STORMCALL_TOTEM, 'Stormcall Totem',
    **{**_TOTEM, 'HealthModifier': STORMCALL_HEALTH_MODIFIER, 'ScriptName': 'npc_bfd_stormcall_totem_rework',
       **_heroic_column(STORMCALL_TOTEM)},
)
creature_model(STORMCALL_TOTEM, display_id=DISPLAY_STORMCALL_TOTEM)

grounding_totem_301941 = creature_template(
    GROUNDING_TOTEM, 'Grounding Totem',
    **{**_TOTEM, 'HealthModifier': GROUNDING_HEALTH_MODIFIER, 'ScriptName': 'npc_bfd_grounding_totem_rework',
       **_heroic_column(GROUNDING_TOTEM)},
)
creature_model(GROUNDING_TOTEM, display_id=DISPLAY_GROUNDING_TOTEM)

# --- Lightning Shield and Static -------------------------------------------------------------------------------------

lightning_shield_221240 = spell(
    id=LIGHTNING_SHIELD, name='Lightning Shield', school=School.NATURE, dispel=_DISPEL_MAGIC, mechanic=0,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_LIGHTNING_SHIELD,
    notes=f'{_D5}: his shield. The stack count is the charges (6 on normal; heroic 8, then 2 more each cycle), set by '
          'the script (AddAura, SetStackAmount): each direct hit on him spends one (at most one every 1.5 s per '
          'attacker) and zaps the attacker (221242). Magic (Dispel 1): a purge or Dispel Magic takes one stack, and '
          'the script reads it as a dispel (normal: every charge gone; heroic: half of what is left, on every dispel, '
          'HANDOFF s10 R-1 Q4 B). Not stealable. Heroic: the '
          'script sets a 12 s clock on it. Gone on his reset, evade or death. V LJ_SHIELD (SV 90751, the big '
          'lightning shield).',
    raw_overrides=kit_raw('Lightning crackles around the caster. Each strike against him spends a charge.',
                          aura_text('Strikes against Lorgus spend a charge and shock the attacker.'), instant=True,
                          CumulativeAura=_STACK_LIMIT, SpellVisualID_1=LJ_SHIELD, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG | _ATTR4_CANNOT_BE_STOLEN),
)

static_221241 = spell(
    id=STATIC, name='Static', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=STATIC_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_STATIC_CHARGE,
    notes=f'{_D5}: one stack per zap on the attacker, 10 s (refreshed by each zap). Normal: each stack makes the next '
          'zap 50% bigger (at most 3 counted). Heroic: the zap is a flat 15% (T-1 Q1 C); the stacks still count the '
          'shield\'s spends (no design cap, ceiling 20). Bots (not the tank) hold their attacks on him at 2 (heroic 6) '
          '(the descriptor\'s hold). Not dispellable (the kick table), NO_IMMUNITIES (rule 27). Static Charge '
          '31715\'s SV 7867 (V LJ_STATIC). Removed from every player on his reset, evade or death.',
    raw_overrides=kit_raw('Static builds up on you.', aura_text('Each shock from the shield grows stronger.'),
                          instant=True, CumulativeAura=_STACK_LIMIT, SpellVisualID_1=LJ_STATIC,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

zap_221242 = resolve_copy(
    ZAP, 'Lightning Shield', School.NATURE, 'The shield shocks the attacker.',
    f'{_D5}: a spent charge\'s zap on the attacker (a pet\'s or totem\'s hit zaps its owner): 8% of the reference '
    'row, 50% more per Static stack (at most 3); heroic a flat 15% (T-1 Q1 C) (live tag 984). A copy of the resolve '
    'spell (Nature).',
    icon=_ICON_LIGHTNING_SHIELD)

# --- Lightning Bolt --------------------------------------------------------------------------------------------------

lightning_bolt_221243 = spell(
    id=LIGHTNING_BOLT, name='Lightning Bolt', school=School.NATURE, dispel=0, mechanic=0, cast_time_ms=BOLT_CAST_MS,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=BOLT_RANGE_YD, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_LIGHTNING_BOLT,
    notes=f'{_D5}: a copy of 12167 (rule 84): a 3 s bar at a random player, the tank included, only while he is '
          'shielded (normal back to back, heroic every 10 s). Kickable (InterruptFlags 15, PreventionType 1: the kick '
          'table, rewarded on normal and expected on heroic). No effect of its own: landed, the script hits the '
          'target through the registry with 221244. His swing timer is left alone. Stock look SV 173.',
    raw_overrides=kit_raw('Hurls a bolt of lightning at an enemy.', InterruptFlags=15, PreventionType=1,
                          DefenseType=0, SpellVisualID_1=_SV_LIGHTNING_BOLT,
                          AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                          AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS, AttributesEx4=ATTR4_NO_CAST_LOG),
)

lightning_bolt_hit_221244 = resolve_copy(
    LIGHTNING_BOLT_HIT, 'Lightning Bolt', School.NATURE, 'A bolt of lightning strikes you.',
    f'{_D5}: the landed bolt: 20% (heroic 40%) of the reference row, the tank row on the tank, no Weakened (tag 982). '
    'A copy of the resolve spell (Nature).',
    icon=_ICON_LIGHTNING_BOLT)

charge_bolt_221249 = resolve_copy(
    CHARGE_BOLT, 'Lightning Bolt', School.NATURE, 'The shield\'s last charges strike out.',
    f'{_D5}: heroic, every charge still on him when the 12 s shield ends is thrown at a random player (round robin, '
    'one hit per player): 50% of the reference row per charge, no Weakened (live tag 985). A copy of the resolve '
    'spell (Nature) with the stock bolt look SV 173.',
    icon=_ICON_LIGHTNING_BOLT, visual=_SV_LIGHTNING_BOLT)

# --- Overload and Grounded -------------------------------------------------------------------------------------------

overload_hit_221245 = resolve_copy(
    OVERLOAD_HIT, 'Overload', School.NATURE, 'The shield bursts.',
    f'{_D5}: the shield bursts 2 s after its last charge goes (heroic also at the 12 s clock): an 8 yd Circle on him, '
    '35% (heroic 70%) of the reference row plus Weakened, the tank included (tag 980). A copy of the resolve spell '
    '(Nature).',
    icon=_ICON_LIGHTNING_SHIELD)

overload_look_221246 = self_visual(
    OVERLOAD_LOOK, 'Overload', LJ_OVERLOAD,
    f'{_D5}: the burst\'s look (V LJ_OVERLOAD, SV 94119: Lightning Nova at 0.5, about an 8 yd ring), cast by him on '
    'himself as the Circle resolves. Visual only.',
    school=School.NATURE)

grounded_221247 = spell(
    id=GROUNDED, name='Grounded', school=School.NATURE, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=GROUNDED_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                    base_points=GROUNDED_PCT, die_sides=0, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_GROUNDING,
    notes=f'{_D5}: the burn window after Overload: damage taken +50% (every school), no casts, 8 s; each kicked recast '
          'adds 4 s (the script sets the clock). Heroic: while a Grounding Totem stands the script sets the amount '
          'to 0 (reasserted every second, rule 25). Not dispellable. V LJ_GROUNDED (SV 90956, the gray tint).',
    raw_overrides=kit_raw('The shield is gone and the caster is grounded.',
                          aura_text('Damage taken increased while grounded.'), instant=True,
                          SpellVisualID_1=LJ_GROUNDED, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- the recast bar --------------------------------------------------------------------------------------------------

shield_recast_221248 = spell(
    id=SHIELD_RECAST, name='Lightning Shield', school=School.NATURE, dispel=0, mechanic=0,
    cast_time_ms=RECAST_CAST_MS, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
    range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_LIGHTNING_SHIELD,
    notes=f'{_D5}: the 3 s recast bar when Grounded ends. Kickable (InterruptFlags 15, PreventionType 1): a kick sends '
          'him back to Grounded for 4 s more; landed, the script raises the next shield (221240) and he yells. No '
          'effect of its own. Stock Lightning Shield 12550\'s look SV 37.',
    raw_overrides=kit_raw('Calls the storm back around the caster.', InterruptFlags=15, PreventionType=1,
                          DefenseType=0, SpellVisualID_1=_SV_LIGHTNING_SHIELD, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- the Stormcall Totem's pulse -------------------------------------------------------------------------------------

stormcall_pulse_221250 = self_visual(
    STORMCALL_PULSE, 'Call Lightning', LJ_STRIKE,
    f'{_D5}: a Stormcall Totem\'s charge into him (V LJ_STRIKE, SV 90702, the shipped lightning strike), cast by the '
    'totem on itself each 4 s beat it adds a charge. Visual only.',
    school=School.NATURE)

# --- creature_text (rule 99: no number; the hand rev renders these with creature_text_sql) ---------------------------

TEXTS = [
    yell(0, 'The Old Gods have no use for you. The storm does.'),
    boss_emote(1, "%s's Lightning Shield is about to burst!"),
    yell(2, 'Again the storm answers!'),
    yell(3, 'The Hammer... falls...'),
]
TEXT_COMMENT = 'Lorgus Jett'
