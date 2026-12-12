"""
Blackfathom Deeps build D7, Old Serra'kis (4830), the hunter in the dark
(.agents/plans/blackfathom-deeps-build/blackfathom-deeps-build.HANDOFF.md s3.5 D7 digest, s3.6, s3.8, s3.9 row 9;
build spec docs/dungeons/blackfathom-deeps-rework.md "Old Serra'kis", S:1082-1205). WP-D7 owns this file: its spells
sit in 221360-221419, its creatures in 301947-301949 (modules/mod-dungeon-bosses
src/BlackfathomDeeps/BlackfathomDeepsRework.h); OldSerrakisLogic.h names the same ids at the same offsets, pinned both
sides by tests/blackfathom_deeps_old_serrakis_test.cpp and lib/test_blackfathom_deeps_old_serrakis.py.

- 4830 Old Serra'kis: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the stock
  rows), the s3.6 normal HealthModifier, immunity 1977, INSTANCE_BIND with both assist flags, detection 12): warrior
  24 base 651 x 59.91 = 39,002; the stock DamageModifier 1.7, faction 16 and swim-only movement stay (he had no
  SmartAI). One creature_template_columns call per entry (never declare it twice); D7 adds no column. His stock patrol
  (path 274020) runs out of combat; his fight is the script's floor chase.
- 301947 Frenzied Threshfin (heroic only: the script summons it on a bleed): the stock Threshfin look (V
  DISPLAY_THRESHFIN, CDI 2836), a beast, level 24 on this row (the heroic copy's level is WP-H's), 5,000 health
  (HealthModifier 7.68 on the warrior base 651; the script sets 5,000), npc_bfd_frenzied_threshfin_rework: it chases
  its bleeder and ignores threat. No loot, no XP, both assist flags (rule 29).
- 301948 the current: an invisible helper (kit_helper, the stalker skin) at the dive's foot for 60 s after his death,
  npc_bfd_serrakis_current_rework: the pool's breath for 60 s more and the throw up onto the walkway.
- 301949 spare.

Spells. The hits are a percent of the reference row (the tank row on the tank) through the registry: resolve copies of
the resolve spell, so the damage is set per target by the registry's script and nothing here carries a number.
Weakened is the registry's own (rule 22). Nothing is kickable (the kick table: Thresher's Rush is a bar that must land);
Bleeding is not dispellable. Texts carry no number (rule 99).

  221360  Breath of the Deep  the pool's water breathing (SPELL_AURA_WATER_BREATHING 82), 5 s kept up every second on
                              every player in the Forgotten Pool's water box while he lives and 60 s after
  221361  Into the Murk       his 4 s aura as he circles the group (V SE_MURK, SV 94120)
  221362  Thresher's Rush     the 3 s bar (must land: InterruptFlags 0)
  221363  Thresher's Rush     the lane's hit: resolve copy (Physical)
  221364  Thresher's Rush     the run's look (V SE_CHARGE, SV 867)
  221365  Wake                the wake on everyone as he runs: resolve copy (Physical)
  221366  Thrash              the 8 yd circle's ticks: resolve copy (Physical)
  221367  Thrash              the 2 s bar (must land)
  221368  Thrash              his 6 s aura while it lasts
  221369  Rending Bite        heroic: the bite on the tank (no damage of its own: it leaves Bleeding)
  221370  Bleeding            heroic: 15 s, 4% of the reference row a second (refflat periodic), a bleed (Mechanic 15)
  221371  Thresher's Rush     the aimed player's 3 s clock
  221372  Current             the current's splash (V BA_SPAT, SV 94112: Baron's Spat Back reused, spec ruling 1)
  221373-221419 spare.

creature_text: TEXTS below, written by the hand rev
data/sql/updates/pending_db_world/rev_old_serrakis_blackfathom_deeps.sql (dbc-tools has no creature_text table).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR1_NO_THREAT, TARGET_UNIT_TARGET_ENEMY, cast_bar, timer_aura
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    FACTION_MONSTER,
    FLAGS_EXTRA_DONT_CALL_ASSISTANCE,
    FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    FLAGS_EXTRA_NO_XP,
    KIT_CREATURE,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_BEAST,
    TYPE_NOT_SPECIFIED,
    aura_text,
    boss_binding,
    boss_emote,
    heroic_entry,
    kit_raw,
    resolve_copy,
    self_visual,
)
from ._visuals import (
    BA_SPAT,
    DISPLAY_INVISIBLE_STALKER,
    DISPLAY_THRESHFIN,
    SE_BLEED,
    SE_BREATH_AURA,
    SE_CHARGE,
    SE_MURK,
)

OLD_SERRAKIS = 4830
FRENZIED_THRESHFIN = 301947
SERRAKIS_CURRENT = 301948

_D7 = 'Blackfathom Deeps build WP-D7 (Old Serra\'kis)'

# The spell ids (OldSerrakisLogic.h OldSerrakisSpells: kSpellSlice.first + n);
# lib/test_blackfathom_deeps_old_serrakis.py pins them.
BREATH = 221360
MURK = 221361
RUSH_BAR = 221362
RUSH_HIT = 221363
RUSH_LOOK = 221364
WAKE_HIT = 221365
THRASH_HIT = 221366
THRASH_BAR = 221367
THRASH = 221368
RENDING_BITE = 221369
BLEEDING = 221370
RUSH_MARK = 221371
CURRENT_LOOK = 221372
SERRAKIS_SPELLS = (221360, 221419)      # BlackfathomDeepsRework.h kSpellsSerrakis

# OldSerrakisLogic.h Tune (lib/test_blackfathom_deeps_old_serrakis.py reads each back from the header).
RUSH_WARN_MS = 3000                     # kRushWarnMs
THRASH_WARN_MS = 2000                   # kThrashWarnMs
THRASH_MS = 6000                        # kThrashMs
MURK_MS = 4000                          # kMurkMs
BLEED_MS = 15000                        # kBleedMs
BLEED_HUNDREDTHS = 400                  # kBleedHundredths: 4% a tick (heroic only; EffectMiscValueB the same)
BREATH_MS = 5000                        # kBreathMs
FIN_HEALTH = 5000                       # kFinHealth

# Level 24 against creature_classlevelstats basehp0 (warrior 651, SELECT 2026-12-11): 651 x 7.68 = 5,000; the script
# sets the exact number (Tune kFinHealth).
LEVEL = 24
FIN_HEALTH_MODIFIER = 7.68

# Stock icons (stock Spell.dbc): Water Breathing 7178 icon 36; Thrash 3417 icon 108; Rend 11977 icon 245; Threshalisk
# Charge 35385 icon 457 (its SV 3783 is WRONG, never wired). The murk takes the generic icon.
_ICON_BREATH = 36
_ICON_THRASH = 108
_ICON_REND = 245
_ICON_RUSH = 457

_AURA_WATER_BREATHING = 82              # SPELL_AURA_WATER_BREATHING (SpellAuraDefines.h; not in the DSL's AuraType)
_MECHANIC_BLEED = 15
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_REFFLAT_PERIODIC = 'spell_dungeon_refflat_periodic'
_SCRIPT_REFFLAT = (f'{_D7}: a percent of reference health in hundredths, set per tick by the kit\'s '
                   'spell_dungeon_refflat_periodic')

# --- the creatures ---------------------------------------------------------------------------------------------------

old_serrakis_4830 = creature_template_columns(OLD_SERRAKIS, **boss_binding(OLD_SERRAKIS))


def _heroic_column(entry: int) -> dict:
    """`difficulty_entry_1` of a build unit once WP-H has predicted or minted its heroic entry (heroic_entry reads the
    lock, then HEROIC_PREDICTED); until then the unit has none and the script sets the heroic numbers itself."""
    try:
        return {'difficulty_entry_1': heroic_entry(entry)}
    except KeyError:
        return {}


frenzied_threshfin_301947 = creature_template(
    FRENZIED_THRESHFIN, 'Frenzied Threshfin',
    **{**KIT_CREATURE, 'faction': FACTION_MONSTER, 'type': TYPE_BEAST, 'minlevel': LEVEL, 'maxlevel': LEVEL,
       'unit_class': 1, 'rank': 0, 'unit_flags': 0, 'HealthModifier': FIN_HEALTH_MODIFIER, 'DamageModifier': 1.0,
       'detection_range': 0.0, 'lootid': 0, 'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0, 'maxgold': 0,
       'flags_extra': FLAGS_EXTRA_NO_XP | FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
       'ScriptName': 'npc_bfd_frenzied_threshfin_rework', **_heroic_column(FRENZIED_THRESHFIN)},
)
creature_model(FRENZIED_THRESHFIN, display_id=DISPLAY_THRESHFIN)

serrakis_current_301948 = creature_template(
    SERRAKIS_CURRENT, 'Current',
    **{**KIT_HELPER, 'minlevel': LEVEL, 'maxlevel': LEVEL, 'rank': 0, 'unit_class': 1, 'type': TYPE_NOT_SPECIFIED,
       'ScriptName': 'npc_bfd_serrakis_current_rework'},
)
creature_model(SERRAKIS_CURRENT, display_id=DISPLAY_INVISIBLE_STALKER)

# --- the breath ------------------------------------------------------------------------------------------------------

breath_221360 = spell(
    id=BREATH, name='Breath of the Deep', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=BREATH_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=_AURA_WATER_BREATHING, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_BREATH,
    notes=f'{_D7}: the pool\'s breath (ruling 1): water breathing on every live player in the Forgotten Pool\'s water '
          'box (rule 100: S0\'s WaterBoxWatch on BM-B2\'s volume box, surface -31.77), set by the script with AddAura '
          'and held at 5 s every second while Old Serra\'kis lives (in combat or not), then 60 s more by the '
          'current\'s helper (301948). Not a debuff, not dispellable. V SE_BREATH_AURA (SV 8399, a head bubble; '
          'never 7178\'s SV 633). AuraInterruptFlags CHANGE_MAP.',
    raw_overrides=kit_raw('The pool lends you its breath.', aura_text('You can breathe under water.'), instant=True,
                          SpellVisualID_1=SE_BREATH_AURA, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

# --- Into the Murk ---------------------------------------------------------------------------------------------------

murk_221361 = spell(
    id=MURK, name='Into the Murk', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=MURK_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    notes=f'{_D7}: his aura for the 4 s he circles the group at about 30 yd (the boss emote goes with it); he stays '
          'attackable the whole time (no immunity). The look of the murk (V SE_MURK, SV 94120: the ink-dark fog, '
          'section 7 #28). Not dispellable.',
    raw_overrides=kit_raw('The caster slips away into the dark water.', aura_text('Circling in the murk.'),
                          instant=True, SpellVisualID_1=SE_MURK, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- Thresher's Rush -------------------------------------------------------------------------------------------------

rush_bar_221362 = cast_bar(
    RUSH_BAR, "Thresher's Rush", RUSH_WARN_MS, 'Rushes through the water in a line.',
    f'{_D7}: the 3 s bar of each rush (normal 2 a murk; heroic 3, 4, 5 and on). Must land (the kick table): '
    'InterruptFlags 0. The registry lane registered with it owns the hit (221363); the aimed player carries 221371.',
    icon=_ICON_RUSH)

rush_hit_221363 = resolve_copy(
    RUSH_HIT, "Thresher's Rush", School.NORMAL, 'Old Serra\'kis rushes through you.',
    f'{_D7}: the lane, 40 by 6 yd through a random player (the tank included; heroic a bleeding one first), a column '
    'from the pool floor to the surface (ruling 1 A): 40% (heroic 70%) of the reference row, Weakened, a short knock '
    'aside from the lane; heroic also Bleeding (tag 1010). A copy of the resolve spell (Physical).',
    icon=_ICON_RUSH)

rush_look_221364 = self_visual(
    RUSH_LOOK, "Thresher's Rush", SE_CHARGE,
    f'{_D7}: the run\'s look (V SE_CHARGE, SV 867: the stock charge trail; never 3783 or 8750), cast by him on himself '
    'as each run goes out. Visual only.')

wake_hit_221365 = resolve_copy(
    WAKE_HIT, 'Wake', School.NORMAL, 'The wake of the rush tears at you.',
    f'{_D7}: every player in the fight as each rush goes out: 5% (heroic 8%) of the reference row, no Weakened (live '
    'tag 1012). A copy of the resolve spell (Physical).',
    icon=_ICON_RUSH)

rush_mark_221371 = timer_aura(
    RUSH_MARK, "Thresher's Rush", RUSH_WARN_MS, 'Old Serra\'kis is coming for you.',
    aura_text('Old Serra\'kis is rushing at you. Move aside.'),
    f'{_D7}: the aimed player\'s clock for the 3 s of the bar (the tell while rule 108 keeps the lane undrawn). No '
    'effect of its own.',
    icon=_ICON_RUSH)

# --- Thrash ----------------------------------------------------------------------------------------------------------

thrash_hit_221366 = resolve_copy(
    THRASH_HIT, 'Thrash', School.NORMAL, 'Old Serra\'kis thrashes.',
    f'{_D7}: 8 yd round him for 6 s, his front 60 degrees spared (the tank at his head is never in it), a tick a '
    'second: 10% (heroic 25%) of the reference row, no Weakened (tag 1011). A column from the floor to the surface. A '
    'copy of the resolve spell (Physical).',
    icon=_ICON_THRASH)

thrash_bar_221367 = cast_bar(
    THRASH_BAR, 'Thrash', THRASH_WARN_MS, 'Thrashes about in the water.',
    f'{_D7}: the 2 s bar on his return from the rushes; the circle (221366) registered with it goes live at its end. '
    'Must land: InterruptFlags 0.',
    icon=_ICON_THRASH)

thrash_221368 = spell(
    id=THRASH, name='Thrash', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=THRASH_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_THRASH,
    notes=f'{_D7}: his aura for the 6 s the Thrash circle is live (the tell while rule 108 keeps it undrawn). No look '
          'yet (a V request). Not dispellable.',
    raw_overrides=kit_raw('Thrashes about in the water.', aura_text('Thrashing. Stay at his head or away.'),
                          instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- heroic: Rending Bite and Bleeding -------------------------------------------------------------------------------

rending_bite_221369 = spell(
    id=RENDING_BITE, name='Rending Bite', school=School.NORMAL, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=10.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_REND,
    notes=f'{_D7}: heroic, every 20 s on the tank while he is at its head (deferred while he is off it): no damage of '
          'its own; the script leaves Bleeding (221370) and two Frenzied Threshfins come. His swing timer is left '
          'alone.',
    raw_overrides=kit_raw('Bites deep, leaving the target bleeding.', instant=True,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

bleeding_221370 = spell(
    id=BLEEDING, name='Bleeding', school=School.NORMAL, dispel=0, mechanic=_MECHANIC_BLEED,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=BLEED_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_points=BLEED_HUNDREDTHS,
                    die_sides=0, amplitude=1000, mechanic=_MECHANIC_BLEED, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_SCRIPT_REFFLAT)],
    spell_icon_id=_ICON_REND,
    notes=f'{_D7}: heroic Blood in the Water: a rush hit or Rending Bite leaves it, 15 s (refreshed by the next): 4% '
          'of the reference row a second (spell_dungeon_refflat_periodic: hundredths in the base points, '
          'EffectMiscValueB the same), the tank row on the tank. A bleed (Mechanic 15): armor does not apply; not '
          'dispellable (the kick table). The rushes go for bleeding players first; each bleed draws two Frenzied '
          'Threshfins. V SE_BLEED (SV 376, the lasting chest bleed; never the one-shot 372). Removed at every end of '
          'the pull.',
    raw_overrides=kit_raw('Bleeding in the water.', aura_text('Bleeding. Old Serra\'kis and his kin smell it.'),
                          instant=True, SpellVisualID_1=SE_BLEED, EffectMiscValueB_1=BLEED_HUNDREDTHS,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
scripted_by(bleeding_221370, _REFFLAT_PERIODIC)

# --- the current -----------------------------------------------------------------------------------------------------

current_look_221372 = self_visual(
    CURRENT_LOOK, 'Current', BA_SPAT,
    f'{_D7}: the current\'s splash as it throws a swimmer up onto the walkway (V BA_SPAT, SV 94112: Baron\'s Spat Back '
    'look, reused per the spec), cast by the helper (301948) on itself. Visual only.')

# --- creature_text (rule 99: no number; the hand rev renders these with creature_text_sql) ---------------------------

TEXTS = [
    boss_emote(0, '%s slips away into the dark water!'),
    boss_emote(1, '%s tastes blood in the water!'),
]
TEXT_COMMENT = "Old Serra'kis"
