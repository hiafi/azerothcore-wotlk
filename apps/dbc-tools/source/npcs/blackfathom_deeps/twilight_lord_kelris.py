"""
Blackfathom Deeps build D6, Twilight Lord Kelris (4832), the Dreamer
(.agents/plans/blackfathom-deeps-build/blackfathom-deeps-build.HANDOFF.md s3.5 D6 digest and kick table, s3.6, s3.8,
s3.9 row 8, s3.11 F52 and F55; build spec docs/dungeons/blackfathom-deeps-rework.md "Twilight Lord Kelris",
S:916-1063). WP-D6 owns this file: its spells sit in 221300-221359, its creatures in 301943-301946 (light, nightmare,
Waking Nightmare, twin) (modules/mod-dungeon-bosses src/BlackfathomDeeps/BlackfathomDeepsRework.h); KelrisLogic.h
names the same ids at the same offsets, pinned both sides by tests/blackfathom_deeps_kelris_test.cpp and
lib/test_blackfathom_deeps_kelris.py.

- 4832 Twilight Lord Kelris: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the
  stock rows), the s3.6 normal HealthModifier, immunity 1977, INSTANCE_BIND with both assist flags, detection 12):
  paladin 24 base 571 x 70.06 = 40,005; the stock DamageModifier 1.7, faction 128 and his addon's kneel (bytes1 8,
  the script also kneels him on every reset) stay. One creature_template_columns call per entry; D6 adds no column.
- 301943 Waking Light: an invisible stalker wearing the pillar (221305, SV 7402: the Wailing Caverns Waking Light's
  look). Normal: summoned in the dream (phase 2), the dreamer's way out. Heroic: summoned awake (phase 1), it says its
  dreamer's name (text 0) and an awake player standing on it lights its twin. KIT_HELPER, npc_bfd_kelris_light_rework
  (rooted, passive).
- 301944 Nightmare: a dream drifter (V DISPLAY_WAKING_NIGHTMARE, the red wisp), crossing the dreamer's way; a
  dreamer's touch wakes it. KIT_HELPER, npc_bfd_kelris_nightmare_rework (passive, walks where Kelris sends it).
- 301945 Waking Nightmare: the add a touch makes, awake, going for the healer: level 24 warrior, 800 health (warrior
  base 651 x 1.23 = 801; the script sets 800, heroic 7,500), melee, no XP, both assist flags (rule 29),
  npc_bfd_waking_nightmare_rework.
- 301946 Waking Light (twin): heroic, the lit light's dream twin, summoned by the kit's OccupancyTwin in phase 2;
  the same stalker and script as 301943.

Spells. The hits are a percent of the reference row (the tank row on the tank) through the registry: resolve copies of
the resolve spell, so nothing here carries a number. Weakened is the registry's own (rule 22). The dream itself is the
Wailing Caverns kit's (219440 Dreaming, 219441 the overlay, 219444 the wake's look; source/npcs/wailing_caverns/kit.py)
and nothing of it is declared here. The kick table: Mind Blast is his one kickable cast (Shadow, InterruptFlags 15,
PreventionType 1); the Dream must land (Nature, InterruptFlags 0, PreventionType 0). Texts carry no number (rule 99).

  221300  The Dream            the 1.5 s must-land bar at the first dreamer (Nature; Deep Sleep 9256's icon and SV 87)
  221301  Rude Awakening       the 12 s timeout: resolve copy (Shadow); the registry adds Weakened
  221302  Lucid                a clean wake: +30% damage and healing done, 10 s
  221303  Mind Blast           the 2 s kickable bar at his victim (8092's look: SV 3057, icon 95)
  221304  Mind Blast           its landing: resolve copy (Shadow)
  221305  Waking Light         the pillar on the light's stalker (V KE_LIGHT, SV 7402)
  221306-221359 spare.

creature_text: TEXTS below (4832 group 3) and LIGHT_TEXTS (301943 group 0), written by the hand rev
data/sql/updates/pending_db_world/rev_kelris_blackfathom_deeps.sql (dbc-tools has no creature_text table). His stock
groups 0-2 (the aggro yell, "Sleep..." and the death yell, with their sounds) stay as they are.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    FACTION_BLACKFATHOM,
    FLAGS_EXTRA_DONT_CALL_ASSISTANCE,
    FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    FLAGS_EXTRA_NO_XP,
    KIT_CREATURE,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TYPE_NOT_SPECIFIED,
    aura_text,
    boss_binding,
    boss_emote,
    heroic_entry,
    kit_raw,
    resolve_copy,
    say,
)
from ._visuals import DISPLAY_INVISIBLE_STALKER, DISPLAY_WAKING_NIGHTMARE, KE_LIGHT, KE_MIND_BLAST

TWILIGHT_LORD_KELRIS = 4832
WAKING_LIGHT = 301943
NIGHTMARE = 301944
WAKING_NIGHTMARE = 301945
WAKING_LIGHT_TWIN = 301946

_D6 = 'Blackfathom Deeps build WP-D6 (Twilight Lord Kelris)'

# The spell ids (KelrisLogic.h KelrisSpells: kSpellSlice.first + n). lib/test_blackfathom_deeps_kelris.py pins them.
THE_DREAM = 221300
RUDE_AWAKENING = 221301
LUCID = 221302
MIND_BLAST = 221303
MIND_BLAST_HIT = 221304
WAKING_LIGHT_LOOK = 221305
KELRIS_SPELLS = (221300, 221359)        # BlackfathomDeepsRework.h kSpellsKelris

# KelrisLogic.h Tune (lib/test_blackfathom_deeps_kelris.py reads each back from the header).
DREAM_CAST_MS = 1500                    # kDreamCastMs
DREAM_RANGE_YD = 100.0                  # kDreamRangeYd
LUCID_MS = 10000                        # kLucidMs
LUCID_PCT = 30                          # kLucidPct
MIND_BLAST_CAST_MS = 2000               # kMindBlastCastMs
MIND_BLAST_RANGE_YD = 40.0              # kMindBlastRangeYd

# Level 24 units against creature_classlevelstats basehp0 (warrior 651, SELECT 2026-12-11): 651 x 1.23 = 801; the
# script sets the exact number (Tune kWakingHealth 800, heroic 7,500).
LEVEL = 24
WAKING_HEALTH_MODIFIER = 1.23

# Stock looks and icons (stock Spell.dbc, read 2026-12-11): Mind Blast 8092 SV 3057 icon 95; Deep Sleep 9256 SV 87 icon
# 44; Mark of the Wild 1126 icon 123 (Lucid).
_SV_SLEEP_CAST = 87
_ICON_SLEEP = 44
_ICON_MIND_BLAST = 95
_ICON_LUCID = 123

_SCHOOL_MASK_ALL = 127
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000      # a finished cast leaves his swing timer alone
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000             # Lucid drops on a map change (the skum.py precedent)

# --- the creatures ---------------------------------------------------------------------------------------------------

twilight_lord_kelris_4832 = creature_template_columns(TWILIGHT_LORD_KELRIS, **boss_binding(TWILIGHT_LORD_KELRIS))


def _heroic_column(entry: int) -> dict:
    """`difficulty_entry_1` of a build unit once WP-H has predicted or minted its heroic entry (heroic_entry reads the
    lock, then HEROIC_PREDICTED); until then the unit has none and the script sets the heroic numbers itself."""
    try:
        return {'difficulty_entry_1': heroic_entry(entry)}
    except KeyError:
        return {}


_HELPER = {
    **KIT_HELPER, 'minlevel': LEVEL, 'maxlevel': LEVEL, 'rank': 0, 'unit_class': 1, 'type': TYPE_NOT_SPECIFIED,
}

waking_light_301943 = creature_template(
    WAKING_LIGHT, 'Waking Light', **{**_HELPER, 'ScriptName': 'npc_bfd_kelris_light_rework'},
)
creature_model(WAKING_LIGHT, display_id=DISPLAY_INVISIBLE_STALKER)

nightmare_301944 = creature_template(
    NIGHTMARE, 'Nightmare', **{**_HELPER, 'ScriptName': 'npc_bfd_kelris_nightmare_rework'},
)
creature_model(NIGHTMARE, display_id=DISPLAY_WAKING_NIGHTMARE)

waking_nightmare_301945 = creature_template(
    WAKING_NIGHTMARE, 'Waking Nightmare',
    **{**KIT_CREATURE, 'faction': FACTION_BLACKFATHOM, 'type': TYPE_NOT_SPECIFIED, 'minlevel': LEVEL,
       'maxlevel': LEVEL, 'unit_class': 1, 'rank': 0, 'unit_flags': 0, 'HealthModifier': WAKING_HEALTH_MODIFIER,
       'DamageModifier': 1.0, 'lootid': 0, 'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0, 'maxgold': 0,
       'AIName': '', 'ScriptName': 'npc_bfd_waking_nightmare_rework',
       'flags_extra': FLAGS_EXTRA_NO_XP | FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
       **_heroic_column(WAKING_NIGHTMARE)},
)
creature_model(WAKING_NIGHTMARE, display_id=DISPLAY_WAKING_NIGHTMARE)

waking_light_twin_301946 = creature_template(
    WAKING_LIGHT_TWIN, 'Waking Light', **{**_HELPER, 'ScriptName': 'npc_bfd_kelris_light_rework'},
)
creature_model(WAKING_LIGHT_TWIN, display_id=DISPLAY_INVISIBLE_STALKER)

# --- The Dream -------------------------------------------------------------------------------------------------------

the_dream_221300 = spell(
    id=THE_DREAM, name='The Dream', school=School.NATURE, dispel=0, mechanic=0, cast_time_ms=DREAM_CAST_MS,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=DREAM_RANGE_YD, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_SLEEP,
    notes=f'{_D6}: the 1.5 s bar at the first dreamer (a random non-tank; heroic two), with his stock "Sleep..." '
          'yell, first at 12 s, then every 20 s. Must land (rule 83): InterruptFlags 0, PreventionType 0, Nature; a '
          'stopped one is tried again. No effect of its own: landed, the script puts each dreamer in the Wailing '
          'Caverns kit\'s dream (219440) for at most 12 s. Deep Sleep 9256\'s look SV 87 (cast hands only).',
    raw_overrides=kit_raw('Draws an enemy into the caster\'s meditation.', InterruptFlags=0, PreventionType=0,
                          DefenseType=0, SpellVisualID_1=_SV_SLEEP_CAST,
                          AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                          AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS, AttributesEx4=ATTR4_NO_CAST_LOG),
)

rude_awakening_221301 = resolve_copy(
    RUDE_AWAKENING, 'Rude Awakening', School.SHADOW, 'The dream ends badly.',
    f'{_D6}: a dreamer still in the dream at 12 s: 40% (heroic 80%) of the reference row plus Weakened (live tag '
    '1006). A copy of the resolve spell (Shadow).',
    icon=_ICON_SLEEP)

lucid_221302 = spell(
    id=LUCID, name='Lucid', school=School.NATURE, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=LUCID_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, base_points=LUCID_PCT,
                    die_sides=0, misc_value=_SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_CASTER),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_HEALING_DONE_PERCENT, base_points=LUCID_PCT,
                    die_sides=0, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_LUCID,
    notes=f'{_D6}: a dreamer who reached its light wakes clean (the kit\'s look 219444) and casts this on itself, '
          'triggered: damage and healing done +30% for 10 s. Not dispellable; a map change drops it.',
    raw_overrides=kit_raw('Awake, and clear of mind.', aura_text('Damage and healing done increased.'),
                          instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

# --- Mind Blast ------------------------------------------------------------------------------------------------------

mind_blast_221303 = spell(
    id=MIND_BLAST, name='Mind Blast', school=School.SHADOW, dispel=0, mechanic=0, cast_time_ms=MIND_BLAST_CAST_MS,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=MIND_BLAST_RANGE_YD,
    duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_MIND_BLAST,
    notes=f'{_D6}: the 2 s bar at his victim, every 8 s (heroic 10 s). Kickable (InterruptFlags 15, PreventionType 1: '
          'the kick table, rewarded on normal and expected on heroic). No effect of its own: landed, the script hits '
          'the target through the registry with 221304. His swing timer is left alone. Mind Blast 8092\'s look (V '
          'KE_MIND_BLAST, SV 3057).',
    raw_overrides=kit_raw('Blasts the target\'s mind.', InterruptFlags=15, PreventionType=1, DefenseType=0,
                          SpellVisualID_1=KE_MIND_BLAST,
                          AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                          AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS, AttributesEx4=ATTR4_NO_CAST_LOG),
)

mind_blast_hit_221304 = resolve_copy(
    MIND_BLAST_HIT, 'Mind Blast', School.SHADOW, 'A blast of shadow strikes your mind.',
    f'{_D6}: the landed Mind Blast: 30% (heroic 50%) of the reference row, the tank row on the tank, no Weakened (tag '
    '1004). A copy of the resolve spell (Shadow).',
    icon=_ICON_MIND_BLAST)

# --- the light's look ------------------------------------------------------------------------------------------------

waking_light_look_221305 = spell(
    id=WAKING_LIGHT_LOOK, name='Waking Light', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES | ATTR0_DO_NOT_DISPLAY, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_SLEEP,
    notes=f'{_D6}: the pillar the light\'s stalker wears for its life (V KE_LIGHT, SV 7402 MoonBeam_Impact_Base: the '
          'Wailing Caverns Waking Light 219577\'s look), on 301943 and on the heroic twin 301946. Look only.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=KE_LIGHT, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- creature_text (rule 99: no number; the hand rev renders these with creature_text_sql) ---------------------------

TEXTS = [
    boss_emote(3, 'draws $n into his meditation!'),
]
TEXT_COMMENT = 'Twilight Lord Kelris'

LIGHT_TEXTS = [
    say(0, "The light of $n's dream."),
]
LIGHT_TEXT_COMMENT = 'Waking Light (Kelris)'
