"""
Blackfathom Deeps build D8, Aku'mai (4829) (.agents/plans/blackfathom-deeps-build/blackfathom-deeps-build.HANDOFF.md
s3.5 D8, s3.6, s3.9 row 10; build spec docs/dungeons/blackfathom-deeps-rework.md "Aku'mai", S:1206-1425). WP-D8 owns
this file: its spells sit in 221420-221479, its creatures in 301950-301956 (with D8H: 301952 Void Globule, 301953
Voidspawn, 301955-301956 spare are akumai_hard_mode.py's) (modules/mod-dungeon-bosses
src/BlackfathomDeeps/BlackfathomDeepsRework.h); AkumaiLogic.h names the same ids at the same offsets
(lib/test_blackfathom_deeps_akumai.py pins both sides).

- 4829 Aku'mai: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the stock rows),
  the s3.6 normal HealthModifier, immunity 1977, INSTANCE_BIND with both assist flags, detection 12): warrior 24 base
  651 x 67.59 = 44,002; the stock DamageModifier 4.5 and faction 128 stay. The instance writes slot 6 and data 5 at
  her slot's DONE. One creature_template_columns call per entry (never declare it twice). Her spawn and stock patrol
  stay (the bots' tank drags her to the neck). Her texts: the D8 rev rev_akumai_blackfathom_deeps.sql (TEXTS below,
  rendered by creature_text_sql; the live table had no 4829 rows, SELECT 2026-12-11).
- 301950 Cleansing Pool: a pool itself, one at each of the user's four GPS spots, raised at her pull: V's water disc
  (DISPLAY_POOL_DISC 90830) at disc_scale(3), shrunk a step a wash on heroic and swapped to the void disc 90927 when
  dark (the script). A helper nobody targets (KIT_HELPER, no heroic template).
- 301951 Corrosive Globule: an add a stack washed, at the pool's rim, going for its washer
  (npc_corrosive_globule_rework: slow, melee). 300 health on normal (warrior 24 x 0.4609); the script sets 1,500 on
  heroic whatever the template (the heroic copy comes from WP-H's extra=: difficulty_entry_1 once predicted or
  minted).
- 301954 Corrosive Puddle: heroic: the Spit puddle's stalker (the invisible stalker skin, the goo State aura 221431).

Spells. Every number a hit carries is a percent of the reference row (the tank row on the tank): the registry's
resolve copies set it per target, the script's tick by CastCustomSpell (base point 0, DungeonKit::RefFlatOn). Nothing
here carries a damage number. The kick table (s3.5): nothing of hers is kickable; the Blast and the Cloud are must-land
bars (InterruptFlags 0, PreventionType 0). Corrosion is never dispelled (Dispel 0): the pools wash it.

  221420  Corrosive Blast     the 3 s mark bar (Nature, must land)
  221421  Corrosive Blast     a pass of the cone: resolve copy (Nature)
  221422  Corrosive Blast     the breath on her (V AK_BLAST, SV 94052)
  221423  Corrosion           the stack meter (V AK_CORROSION, SV 835)
  221424  Corrosion           the tick a stack (script hit, Nature)
  221425  Corrosive Bite      the look on her victim (SV 835; the stack is the script's)
  221426  Corrosive Cloud     the 1 s bar (the stock Poison Cloud 3815's copy, rule 84; must land)
  221427  Corrosive Cloud     the cloud on her as it lands (V AK_CLOUD, SV 90561)
  221428  Corrosive Spit      the glob in flight (V AK_SPIT, SV 90750, 20 yd/s)
  221429  Corrosive Spit      the 4 yd circle: resolve copy (Nature)
  221430  Corrosive Puddle    heroic: a puddle's tick: resolve copy (Nature)
  221431  Corrosive Puddle    heroic: the goo on the puddle's stalker (V AK_PUDDLE_STATE, SV 90343)
  221432  Globule Burst       heroic: a globule's burst: resolve copy (Nature)
  221433  Corrosive Blast     the mark on a Blast target (a 3 s clock)
  221434  Globule Burst       heroic: the burst on the globule (V AK_CLOUD)
  221435-221479 spare.

Visual ids are WP-V's (._visuals; every look is unconfirmed until seen in game).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR0_DO_NOT_LOG,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    RESOLVE_RAW,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    FLAGS_EXTRA_DONT_CALL_ASSISTANCE,
    FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    FLAGS_EXTRA_NO_XP,
    KIT_CREATURE,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TYPE_ELEMENTAL,
    TYPE_NOT_SPECIFIED,
    aura_text,
    boss_binding,
    boss_emote,
    heroic_entry,
    kit_raw,
    resolve_copy,
    self_visual,
    timer_aura,
)
from ._visuals import (
    ACID_GLOBULE_SCALE,
    AK_BLAST,
    AK_CLOUD,
    AK_CORROSION,
    AK_PUDDLE_STATE,
    AK_SPIT,
    DISPLAY_ACID_GLOBULE,
    DISPLAY_DARK_POOL_DISC,
    DISPLAY_INVISIBLE_STALKER,
    DISPLAY_POOL_DISC,
    disc_scale,
)

AKUMAI = 4829

akumai_4829 = creature_template_columns(AKUMAI, **boss_binding(AKUMAI))

_D8 = "Blackfathom Deeps build WP-D8 (Aku'mai)"

# --- ids (AkumaiLogic.h AkumaiSpells: kSpellSlice.first + n) ----------------------------------------------------------

SPELL_BLAST = 221420
SPELL_BLAST_HIT = 221421
SPELL_BLAST_LOOK = 221422
SPELL_CORROSION = 221423
SPELL_CORROSION_TICK = 221424
SPELL_BITE = 221425
SPELL_CLOUD = 221426
SPELL_CLOUD_LOOK = 221427
SPELL_SPIT_LOB = 221428
SPELL_SPIT_HIT = 221429
SPELL_PUDDLE_HIT = 221430
SPELL_PUDDLE_LOOK = 221431
SPELL_BURST_HIT = 221432
SPELL_BLAST_MARK = 221433
SPELL_BURST_LOOK = 221434
SPELLS_USED = 15

NPC_CLEANSING_POOL = 301950
NPC_CORROSIVE_GLOBULE = 301951
NPC_SPIT_PUDDLE = 301954
LEVEL = 24
POOL_RADIUS = 3.0                   # AkumaiLogic.h Tune::kPoolRadiusYd (the spec's 5 overlaps two GPS pools)
GLOBULE_HEALTH = 300                # normal; the script sets heroic 1,500
GLOBULE_BASE_HEALTH = 651           # creature_classlevelstats warrior 24 basehp0 (SELECT 2026-12-11)
GLOBULE_HEALTH_MODIFIER = 0.4609    # ceil(651 x 0.4609) = 301 (at least 300, within 5)
GLOBULE_SPEED = 0.6                 # a slow add: 0.6 of the walk and run speeds
GLOBULE_SCRIPT = 'npc_corrosive_globule_rework'
DARK_POOL_DISPLAY = DISPLAY_DARK_POOL_DISC     # boss_akumai_rework.cpp kDisplayDarkPool (the test pins both)

# --- numbers (AkumaiLogic.h Tune; the DT test pins them) --------------------------------------------------------------

BLAST_CAST_MS = 3000
BLAST_MARK_MS = 3000
CLOUD_CAST_MS = 1000
LOB_SPEED = 20.0                    # Tune::kGlobSpeed
STACK_LIMIT = 255                   # the aura counter's limit; the script's ceiling is 99 (rule 48)

# --- engine values (SharedDefines.h) ----------------------------------------------------------------------------------

_ATTR0_CANT_CANCEL = 0x80000000                     # Corrosion: the player cannot right-click it off
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000      # a finished cast leaves her swing timer alone
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_TARGET_DEST_DEST = 87
_TARGET_FLAG_DEST_LOCATION = 0x40
_MELEE_RANGE = 5.0

_SCRIPT_EXACT = f'{_D8}: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn)'

# Icons of the stock spells each one stands in for (stock Spell.dbc SpellIconID, read 2026-12-11).
_ICON_BLAST = 636                   # Corrosive Acid Breath 16359
_ICON_CORROSION = 68                # Corrosive Poison 3396 (the stack, the Bite, the Spit, the puddles, the globules)
_ICON_CLOUD = 149                   # Poison Cloud 3815

_RAW_BAR = dict(
    AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
    AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | _ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
)

# --- texts (rule 99): boss emotes, type 41, number-free. AkumaiLogic.h AkumaiTexts names the groups; 2 and 3 are the
# hard mode's lines (D8H calls them through AkumaiFight::Say). ---------------------------------------------------------

TEXT_COMMENT = "Aku'mai (Blackfathom Deeps build D8)"
TEXTS = [
    boss_emote(0, '%s rears back and takes aim at $n!'),                    # each Corrosive Blast mark
    boss_emote(1, '%s fouls a Cleansing Pool. It goes dark.'),             # heroic: a pool is spent
    boss_emote(2, '%s is wreathed in shadow. The rite is finished.'),       # D8H: the hard mode pull
    boss_emote(3, '%s draws the darkness around her! The pools stir.'),     # D8H: Dark Protection
]


# --- helpers ----------------------------------------------------------------------------------------------------------

def _bar(spell_id: int, name: str, cast_ms: int, desc: str, notes: str, *, icon: int):
    """A named must-land cast bar on herself with no effect of its own (the script lands the mechanic at its end,
    DungeonKit::BarLatch): InterruptFlags 0 and PreventionType 0 (neither a kick nor a silence stops it), DefenseType
    0 (no melee haste shortens it), her swing timer untouched."""
    raw = kit_raw(desc, InterruptFlags=0, PreventionType=0, DefenseType=0, **_RAW_BAR)
    return spell(
        id=spell_id, name=name, school=School.NATURE, dispel=0, mechanic=0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _script_hit(spell_id: int, name: str, desc: str, notes: str, *, icon: int):
    """A hit whose amount the script sets (CastCustomSpell base point 0, DieSides 0: exact; RefFlatOn of the reference
    row, the tank row on the tank) with the resolve attribute set: no active defense, no redirection or reflection,
    no threat, cannot crit, always hits, ignores line of sight and caster modifiers."""
    return spell(
        id=spell_id, name=name, school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)],
        spell_icon_id=icon, notes=notes, raw_overrides=kit_raw(desc, **RESOLVE_RAW),
    )


def _heroic_column(entry: int) -> dict:
    """difficulty_entry_1 once WP-H predicts or a write run mints the unit's heroic copy (_common.heroic_entry: the
    lock, then HEROIC_PREDICTED); until then the unit has none and the script sets the heroic health itself."""
    try:
        return {'difficulty_entry_1': heroic_entry(entry)}
    except KeyError:
        return {}


# --- the pool, the globule and the puddle -----------------------------------------------------------------------------

_HELPER_COLUMNS = {**KIT_HELPER, 'minlevel': LEVEL, 'maxlevel': LEVEL, 'rank': 0, 'unit_class': 1,
                   'type': TYPE_NOT_SPECIFIED}

cleansing_pool_301950 = creature_template(NPC_CLEANSING_POOL, 'Cleansing Pool', **_HELPER_COLUMNS)
creature_model(NPC_CLEANSING_POOL, display_id=DISPLAY_POOL_DISC, scale=round(disc_scale(POOL_RADIUS), 4))

corrosive_globule_301951 = creature_template(
    NPC_CORROSIVE_GLOBULE, 'Corrosive Globule',
    **{**KIT_CREATURE, 'type': TYPE_ELEMENTAL, 'minlevel': LEVEL, 'maxlevel': LEVEL, 'rank': 0, 'unit_class': 1,
       'unit_flags': 0, 'detection_range': 0.0, 'lootid': 0, 'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0,
       'maxgold': 0, 'speed_walk': GLOBULE_SPEED, 'speed_run': GLOBULE_SPEED, 'HealthModifier': GLOBULE_HEALTH_MODIFIER,
       'DamageModifier': 1.0, 'ScriptName': GLOBULE_SCRIPT, 'AIName': '',
       'flags_extra': FLAGS_EXTRA_NO_XP | FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
       **_heroic_column(NPC_CORROSIVE_GLOBULE)},
)
creature_model(NPC_CORROSIVE_GLOBULE, display_id=DISPLAY_ACID_GLOBULE, scale=ACID_GLOBULE_SCALE)

spit_puddle_301954 = creature_template(NPC_SPIT_PUDDLE, 'Corrosive Puddle', **_HELPER_COLUMNS)
creature_model(NPC_SPIT_PUDDLE, display_id=DISPLAY_INVISIBLE_STALKER, scale=1.0)

# --- AK1 Corrosive Blast ----------------------------------------------------------------------------------------------

blast_221420 = _bar(
    SPELL_BLAST, 'Corrosive Blast', BLAST_CAST_MS, 'Takes aim and breathes acid.',
    f'{_D8}, AK1: every 20 s from 8 s, a 3 s bar while she marks 1 (heroic 2) random players, the tank included, the '
    'unmarked first (emote 0 each, the mark 221433); a 30 yd 60 degree registry cone from her toward where each '
    'stood, locked at the mark (F66, tag 1030), resolves as the bar ends. Nature and must land (InterruptFlags 0, '
    'PreventionType 0): nothing of hers is kickable.', icon=_ICON_BLAST,
)

blast_hit_221421 = resolve_copy(
    SPELL_BLAST_HIT, 'Corrosive Blast', School.NATURE, 'Caught in a breath of acid.',
    f'{_D8}, AK1: the cone\'s three passes a second apart: 10% (heroic 20%) of the reference row a pass (30% / 60% '
    'over the breath), the tank row on the tank, a Corrosion stack a pass (the registry\'s OnHit), Weakened once on '
    'normal. Copy of the resolve spell (Nature).', icon=_ICON_BLAST,
)

blast_look_221422 = self_visual(
    SPELL_BLAST_LOOK, 'Corrosive Blast', AK_BLAST,
    f'{_D8}, AK1: the breath on her as the bar lands (she faces the first cone): V AK_BLAST, SV 94052, the Wailing '
    'Caverns acid cone (never SV 2619). Look only.', icon=_ICON_BLAST, school=School.NATURE,
)

blast_mark_221433 = timer_aura(
    SPELL_BLAST_MARK, 'Corrosive Blast', BLAST_MARK_MS, "Aku'mai takes aim.",
    aura_text("Aku'mai takes aim at you. Move from where you stand."),
    f'{_D8}, AK1: on each marked player for the 3 s bar (the clock the player reads; the cone is locked where the '
    'player stood at the mark). The mark also steers the next pick to the unmarked (rule 46).',
    icon=_ICON_BLAST, school=School.NATURE,
)

# --- AK2 Corrosion and Corrosive Bite ---------------------------------------------------------------------------------

corrosion_221423 = spell(
    id=SPELL_CORROSION, name='Corrosion', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES | _ATTR0_CANT_CANCEL, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_CORROSION,
    notes=f'{_D8}, AK2: the stack meter (D8\'s ledger is the truth, the aura follows it every second, rule 25; the '
          'technical ceiling 99, rule 48). Its work is the tick 221424: 1% (heroic 1.5%) of the reference row a second '
          'a stack. Sources: the Blast (a stack a pass), the Bite, the Cloud, the Spit, a heroic globule\'s burst. Not '
          'dispellable and not cancelable: 2 s in a Cleansing Pool washes every stack. The bots wash at 3 (heroic 4, '
          'the tank 5; BM-B1 ClaimAt reads this aura). V AK_CORROSION (SV 835, the green tint State).',
    raw_overrides=kit_raw('Corrodes the flesh until washed away.',
                          aura_text('Corroding. Taking Nature damage every second for each application. Wash it off '
                                    'in a Cleansing Pool.'), instant=True,
                          CumulativeAura=STACK_LIMIT, SpellVisualID_1=AK_CORROSION, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

corrosion_tick_221424 = _script_hit(
    SPELL_CORROSION_TICK, 'Corrosion', 'The acid eats away.',
    f'{_D8}, AK2: every second each player with Corrosion: 1% (heroic 1.5%) of the reference row a stack, the tank '
    'row on the tank. Unavoidable, no Weakened (the healer\'s check and the wash\'s reason). Exact amount from the '
    'script.', icon=_ICON_CORROSION,
)

bite_221425 = spell(
    id=SPELL_BITE, name='Corrosive Bite', school=School.NATURE, dispel=0, mechanic=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=_MELEE_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_CORROSION,
    notes=f'{_D8}, AK2: every 10 s (heroic 8 s) on her victim in melee: a Corrosion stack (the script) and this look '
          '(SV 835, Corrosive Poison 3396\'s). No damage of its own. Triggered: never a bar, never a kick.',
    raw_overrides=kit_raw('Bites with acid-slick fangs.', instant=True, SpellVisualID_1=AK_CORROSION,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS),
)

# --- AK3 Corrosive Cloud (the stock Poison Cloud 3815, changed: ruling 47) --------------------------------------------

cloud_221426 = _bar(
    SPELL_CLOUD, 'Corrosive Cloud', CLOUD_CAST_MS, 'Exhales a cloud of corrosive vapor.',
    f'{_D8}, AK3: the stock Poison Cloud 3815\'s copy (rule 84; its name changed, ruling 47): every 30 s from 25 s a '
    '1 s bar; as it lands every player in the fight takes a Corrosion stack (the script; the group\'s unavoidable '
    'stack, the damage floor). Nature and must land (InterruptFlags 0, PreventionType 0).', icon=_ICON_CLOUD,
)

cloud_look_221427 = self_visual(
    SPELL_CLOUD_LOOK, 'Corrosive Cloud', AK_CLOUD,
    f'{_D8}, AK3: the cloud on her as the bar lands: V AK_CLOUD (SV 90561, the Scarlet Monastery plague cloud; never '
    'SV 139). Look only.', icon=_ICON_CLOUD, school=School.NATURE,
)

# --- AK4 Corrosive Spit -----------------------------------------------------------------------------------------------

spit_lob_221428 = spell(
    id=SPELL_SPIT_LOB, name='Corrosive Spit', school=School.NATURE, attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=0, effects=[Effect(type=EffectType.DUMMY, implicit_target_a=_TARGET_DEST_DEST)],
    spell_icon_id=_ICON_CORROSION,
    notes=f'{_D8}, AK4: the glob in flight, cast by her (triggered) at a 4 yd circle\'s center, launched so it lands '
          'as the 2 s warning ends (AkumaiLogic.h LobLaunchDelayMs). V AK_SPIT (SV 90750, the Gnomeregan arcing glob) '
          'at 20 yd/s. Look only (the hit is 221429).',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=AK_SPIT, Speed=LOB_SPEED, Targets=_TARGET_FLAG_DEST_LOCATION,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

spit_hit_221429 = resolve_copy(
    SPELL_SPIT_HIT, 'Corrosive Spit', School.NATURE, 'Splashed by a glob of acid.',
    f'{_D8}, AK4 (ruling 55): every 20 s from 18 s, a 4 yd circle at every player\'s feet, the tank included, 2 s: 20% '
    '(heroic 40%) of the reference row, the tank row on the tank, a Corrosion stack, Weakened on normal (tag 1032). '
    'Copy of the resolve spell (Nature).', icon=_ICON_CORROSION,
)

puddle_hit_221430 = resolve_copy(
    SPELL_PUDDLE_HIT, 'Corrosive Puddle', School.NATURE, 'Standing in acid.',
    f'{_D8}, AK4 (heroic): each glob leaves a 4 yd puddle for 20 s (never on a pool, F67; tag 1036): 2% of the '
    'reference row a second to every player inside, the tank row on the tank. No stack, no Weakened (lingering). Copy '
    'of the resolve spell (Nature).', icon=_ICON_CORROSION,
)

puddle_look_221431 = spell(
    id=SPELL_PUDDLE_LOOK, name='Corrosive Puddle', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_CORROSION,
    notes=f'{_D8}, AK4 (heroic): the goo on a puddle\'s stalker 301954 for its life (the stalker casts it on itself '
          'and is despawned with the puddle). V AK_PUDDLE_STATE (SV 90343, the Deadmines goo). Look only.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=AK_PUDDLE_STATE, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- AK5 the globules' burst (heroic) ---------------------------------------------------------------------------------

burst_hit_221432 = resolve_copy(
    SPELL_BURST_HIT, 'Globule Burst', School.NATURE, 'Splashed by a bursting globule.',
    f'{_D8}, AK5 (heroic): a Corrosive Globule alive 10 s after it rose bursts: 20% of the reference row to every '
    'player in the fight, the tank row on the tank, and a Corrosion stack each (the script; tag 1035). No Weakened '
    '(unavoidable once it bursts: kill it first). Copy of the resolve spell (Nature).', icon=_ICON_CORROSION,
)

burst_look_221434 = self_visual(
    SPELL_BURST_LOOK, 'Globule Burst', AK_CLOUD,
    f'{_D8}, AK5 (heroic): the burst on the globule as it goes (V AK_CLOUD, SV 90561; it swells from 7 s by object '
    'scale). Look only.', icon=_ICON_CORROSION, school=School.NATURE,
)
