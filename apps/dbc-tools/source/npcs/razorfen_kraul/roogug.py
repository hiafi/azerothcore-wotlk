"""
Razorfen Kraul build D1, Roogug (6168), the Kraul's alchemist, normal and heroic (.agents/plans/razorfen-kraul-build/
razorfen-kraul-build.HANDOFF.md s3.5 D1 digest, s3.6, s3.9 rows 1 and 2, s7 #9 A; build spec
docs/dungeons/razorfen-kraul-rework.md "Roogug"). WP-D1 owns this file: its spells sit in the kSpells slice
220440-220489 (modules/mod-dungeon-bosses src/RazorfenKraul/RazorfenKraulRework.h), its creatures in 301880-301881;
RoogugLogic.h names the same ids at the same offsets (lib/test_razorfen_kraul_roogug.py pins both sides).

- 6168 Roogug: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the stock rows),
  the s3.6 normal HealthModifier, immunity 1977, INSTANCE_BIND with both assist flags, detection 12). One
  creature_template_columns call per entry (never declare it twice). His spawn moves onto the trunk (the D1 rev
  rev_roogug_razorfen_kraul.sql, with his texts).
- 301880 Phlogiston Slick: the stalker under each slick; it wears the slick's look, then the burning pool's
  (KIT_HELPER, invisible stalker display, no heroic template). 301881 is spare.

Spells. Every number a hit carries is a percent of the reference row (the tank row on the tank): the registry's
resolve copies set it per target, the script hits by CastCustomSpell (base point 0, DungeonKit::RefFlatOn). Nothing
here carries a damage number. The kick table (s3.5): Spark is his one kickable cast (Nature, InterruptFlags 15,
silence); Swig (Physical), the Belch (Fire) and Lightning Bolt (Nature) are InterruptFlags 0 and PreventionType 0.
Lightning Bolt shares Spark's school: a kick on Spark locks Nature, which only delays a bolt the kick could never stop
(rule 26 checked: no must-land cast is lost to a lockout, the bolt waits for its next window).

  220440  Phlogiston Pour     the thrown vial at a player (missile, SV 94080 the orange bottle)
  220441  Phlogiston Slick    the unlit slick's look on its stalker (State SV 94082)
  220442  Spark               the 3 s bar at a slick's stalker: Nature, kickable (Lightning Bolt's look, SV 173)
  220443  Spark               a slick lighting under a player: resolve copy (Fire)
  220444  Flash Fire          each slick lit: everyone, unavoidable (script hit, Fire, SV 7140)
  220445  Burning Phlogiston  a burning pool's tick: resolve copy (Fire)
  220446  Burning Phlogiston  the burning pool's look on its stalker (State SV 90900)
  220447  Swig                the 2 s drink at 50% (Physical, must land, SV 147)
  220448  Fire-Belly          phase 2 on him for the rest of the fight (SV 8581)
  220449  Heartburn           every 3 s in phase 2: everyone, unavoidable (script hit, Fire)
  220450  Phlogiston Belch    the 2 s bar at a player (Fire, must land, SV 94083)
  220451  Phlogiston Belch    the 60 degree, 20 yd cone's hit: resolve copy (Fire)
  220452  Lightning Bolt      the filler: a 3 s bar at his victim (a copy of 9532: SV 173), not kickable
  220453  Lightning Bolt      its landing on the victim (script hit, Nature)
  220454  Evaporate           an unlit slick gone: the dust poof on its stalker (SV 12200)
  220455-220489 spare.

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
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_NOT_SPECIFIED,
    aura_text,
    boss_binding,
    boss_emote,
    kit_raw,
    resolve_copy,
    self_visual,
    yell,
)
from ._visuals import (
    DISPLAY_INVISIBLE_STALKER,
    RO_BELCH,
    RO_BELLY,
    RO_BURN,
    RO_EVAP,
    RO_FLASH,
    RO_SLICK_STATE,
    RO_SPARK,
    RO_SWIG,
    RO_VIAL,
)

ROOGUG = 6168

roogug_6168 = creature_template_columns(ROOGUG, **boss_binding(ROOGUG))

_D1 = 'Razorfen Kraul build WP-D1 (Roogug)'

# --- ids (RoogugLogic.h RoogugSpells: kSpellSlice.first + n) ----------------------------------------------------------

SPELL_POUR = 220440
SPELL_SLICK_LOOK = 220441
SPELL_SPARK = 220442
SPELL_SPARK_HIT = 220443
SPELL_FLASH = 220444
SPELL_BURN = 220445
SPELL_BURN_LOOK = 220446
SPELL_SWIG = 220447
SPELL_FIRE_BELLY = 220448
SPELL_HEARTBURN = 220449
SPELL_BELCH = 220450
SPELL_BELCH_HIT = 220451
SPELL_LIGHTNING_BOLT = 220452
SPELL_LIGHTNING_BOLT_HIT = 220453
SPELL_EVAPORATE_LOOK = 220454
SPELLS_USED = 15

NPC_ROOGUG_SLICK = 301880
HELPER_LEVEL = 26

# --- numbers (RoogugLogic.h Tune; the DT test pins them) --------------------------------------------------------------

SPARK_CAST_MS = 3000
SWIG_CAST_MS = 2000
BELCH_CAST_MS = 2000
BOLT_CAST_MS = 3000
POUR_SPEED = 20.0                   # Throw Liquid Fire 23970's missile speed
BOLT_SPEED = 24.0                   # Lightning Bolt 9532's

# --- engine values (SharedDefines.h) ----------------------------------------------------------------------------------

_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000      # a finished cast leaves his swing timer alone
_INTERRUPT_FLAGS_ALL = 15                           # movement, pushback, interrupt, abort on damage: kickable
_PREVENTION_SILENCE = 1
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000

_SCRIPT_EXACT = f'{_D1}: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn)'

# Icons of the stock spells each one stands in for (stock Spell.dbc SpellIconID, read 2026-12-10).
_ICON_POUR = 45                     # Throw Liquid Fire 23970
_ICON_FLASH = 937                   # Summon Liquid Fire 23971
_ICON_BOLT = 62                     # Lightning Bolt 9532 (Spark and the filler)
_ICON_SWIG = 104                    # Drink Potion 3359
_ICON_BELCH = 11                    # Flame Breath 8873
_ICON_BELLY = 31                    # Fire Shield 134
_ICON_HEARTBURN = 33                # Fire Nova 23462

_RAW_BAR = dict(
    AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
    AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | _ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
)

# --- texts (rule 99: yells type 14, boss emotes type 41; hand SQL in rev_roogug_razorfen_kraul.sql, rendered by
# _common.creature_text_sql(ROOGUG, TEXTS, TEXT_COMMENT); RoogugLogic.h RoogugTexts names the groups) ----------------

TEXT_COMMENT = 'Roogug (Razorfen Kraul build D1)'
TEXTS = [
    yell(0, 'Careful! You will spill it!'),
    boss_emote(1, "%s splashes phlogiston at $N's feet!"),
    yell(2, 'Fine. Roogug drinks the rest!'),
    boss_emote(3, '%s takes a long swig from the vial.'),
    yell(4, 'Do not... drop... the vial.'),
]


# --- helpers ----------------------------------------------------------------------------------------------------------

def _bar(spell_id: int, name: str, school: School, cast_ms: int, desc: str, notes: str, *, icon: int, visual: int,
         target: int, range_yd: float, kickable: bool = False, speed: float = 0.0):
    """A named cast bar with no effect of its own (the script lands the mechanic at its end, DungeonKit::BarLatch).
    Must-land bars: InterruptFlags 0 and PreventionType 0 (neither a kick nor a silence stops them). The kickable one
    (Spark): InterruptFlags 15 and the silence prevention. DefenseType 0: no melee haste shortens it."""
    raw = kit_raw(desc, InterruptFlags=_INTERRUPT_FLAGS_ALL if kickable else 0,
                  PreventionType=_PREVENTION_SILENCE if kickable else 0, DefenseType=0, SpellVisualID_1=visual,
                  **_RAW_BAR)
    if speed:
        raw['Speed'] = speed
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=range_yd, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=target)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _script_hit(spell_id: int, name: str, school: School, desc: str, notes: str, *, icon: int, visual: int = 0):
    """A hit whose amount the script sets (CastCustomSpell base point 0, DieSides 0: exact; RefFlatOn of the reference
    row, the tank row on the tank) with the resolve attribute set: no active defense, no redirection or reflection,
    no threat, cannot crit, always hits, ignores line of sight and caster modifiers."""
    raw = kit_raw(desc, **RESOLVE_RAW)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _stalker_look(spell_id: int, name: str, visual: int, notes: str, *, icon: int):
    """A look the slick's stalker wears on itself until the script removes it (duration -1, DUMMY aura, no handler):
    the State kit draws on the stalker's base. Hidden from the log and the aura bar."""
    return spell(
        id=spell_id, name=name, school=School.FIRE, dispel=0, mechanic=0,
        attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


# --- the slick's stalker ----------------------------------------------------------------------------------------------

roogug_slick_301880 = creature_template(
    NPC_ROOGUG_SLICK, 'Phlogiston Slick', **{**KIT_HELPER, 'minlevel': HELPER_LEVEL, 'maxlevel': HELPER_LEVEL,
                                             'rank': 0, 'unit_class': 1, 'type': TYPE_NOT_SPECIFIED},
)
creature_model(NPC_ROOGUG_SLICK, display_id=DISPLAY_INVISIBLE_STALKER)

# --- RO1 Pour ---------------------------------------------------------------------------------------------------------

pour_220440 = spell(
    id=SPELL_POUR, name='Phlogiston Pour', school=School.FIRE, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_POUR,
    notes=f'{_D1}, RO1: every 12 s from 6 s (phase 2: two at once, under two different players) he throws the vial '
          'at a random player\'s feet, the tank included (emote line 1); the slick (a 5 yd unlit puddle, tag 750) '
          'lands where the player stood. The missile only (Throw Liquid Fire 23970\'s speed 20): no effect of its own, '
          'triggered, no threat. V RO_VIAL (SV 94080, the orange bottle; fallback SV 14859).',
    raw_overrides=kit_raw('Splashes phlogiston at an enemy\'s feet.', instant=True, Speed=POUR_SPEED,
                          SpellVisualID_1=RO_VIAL, **_RAW_BAR),
)

slick_look_220441 = _stalker_look(
    SPELL_SLICK_LOOK, 'Phlogiston Slick', RO_SLICK_STATE,
    f'{_D1}, RO1: the unlit slick on its stalker (V RO_SLICK_STATE, SV 94082, an amber goo quad of 5 yd; fallback the '
    'Deadmines goo 90343). Worn until the slick lights (swapped for 220446) or evaporates (220454): normal 8 s, heroic '
    'until lit. Harmless.', icon=_ICON_POUR,
)

evaporate_look_220454 = self_visual(
    SPELL_EVAPORATE_LOOK, 'Evaporate', RO_EVAP,
    f'{_D1}, RO1: an unlit slick gone (8 s on normal, or a kicked Spark\'s slicks): the dust poof on its stalker as it '
    'despawns (V RO_EVAP, SV 12200). Visual only.', icon=_ICON_POUR, school=School.FIRE,
)

# --- RO2 Spark, Flash Fire, the burning pool --------------------------------------------------------------------------

spark_220442 = _bar(
    SPELL_SPARK, 'Spark', School.NATURE, SPARK_CAST_MS, 'Sparks a puddle of phlogiston.',
    f'{_D1}, RO2: one second after a Pour he turns to its first slick and casts Spark, 3 s, at the slick\'s stalker. '
    'His one kickable cast: Nature, InterruptFlags 15, silence prevention. A kick leaves that Pour\'s slicks unlit '
    '(normal: they evaporate; heroic: they stay until a later fire reaches them). When it lands, every slick of that '
    'Pour lights (heroic: with every unlit slick touching it, a chain). Lightning Bolt 9532\'s look (V RO_SPARK, '
    'SV 173, speed 24). Bots kick it on normal (priority 2); on heroic the script sets the priority per cast (BM '
    'README F17: 3 when a seed\'s chain is 2 slicks or more, else 0, hold).',
    icon=_ICON_BOLT, visual=RO_SPARK, target=TARGET_UNIT_TARGET_ANY, range_yd=100.0, kickable=True, speed=BOLT_SPEED,
)

spark_hit_220443 = resolve_copy(
    SPELL_SPARK_HIT, 'Spark', School.FIRE, 'Caught in a slick as it lit.',
    f'{_D1}, RO2: anyone inside a slick as it lights (5 yd, tags 755 the Spark\'s slicks, 756 a chain slick, 757 a '
    'slick the Belch lit): 40% (heroic 60%) of the reference row, the tank row on the tank, and Weakened (the '
    'registry). Copy of the resolve spell (Fire).', icon=_ICON_POUR,
)

flash_220444 = _script_hit(
    SPELL_FLASH, 'Flash Fire', School.FIRE, 'A slick goes up in a flash.',
    f'{_D1}, RO2: each slick that lights deals 5% (heroic 8%) of the reference row to everyone in the fight, the tank '
    'row on the tank, unavoidable, no Weakened; a chain of N slicks deals N times that in one summed hit per player '
    '(the spec: every slick adds its Flash, no cap). Fire, so armor never bends it. V RO_FLASH (SV 7140, Summon Liquid '
    'Fire 23971\'s nova). Exact amount from the script.',
    icon=_ICON_FLASH, visual=RO_FLASH,
)

burn_220445 = resolve_copy(
    SPELL_BURN, 'Burning Phlogiston', School.FIRE, 'Standing in burning phlogiston.',
    f'{_D1}, RO2: a lit slick burns 10 s (heroic 20 s) as a 5 yd lingering zone (tag 751): 5% (heroic 20%) of the '
    'reference row a second to everyone in it, the tank row on the tank. No Weakened (lingering). Copy of the resolve '
    'spell (Fire).', icon=_ICON_FLASH,
)

burn_look_220446 = _stalker_look(
    SPELL_BURN_LOOK, 'Burning Phlogiston', RO_BURN,
    f'{_D1}, RO2: the burning pool on its stalker (V RO_BURN, the shipped 6 yd flamezone 90900 under the 5 yd circle; '
    'fallback 90508, 8 yd). Worn until the fire burns out; then the stalker despawns.', icon=_ICON_FLASH,
)

# --- RO3 Swig, Fire-Belly, Heartburn ----------------------------------------------------------------------------------

swig_220447 = _bar(
    SPELL_SWIG, 'Swig', School.NORMAL, SWIG_CAST_MS, 'Drinks from the vial of phlogiston.',
    f'{_D1}, RO3: at 50% health he yells (line 2), emotes (line 3) and drinks for 2 s. Physical and must land '
    '(InterruptFlags 0, PreventionType 0: never kickable). When it lands he gains Fire-Belly (220448) for the rest of '
    'the fight; the Pours pause during it and resume 12 s after. Drink Potion 3359\'s look (V RO_SWIG, SV 147).',
    icon=_ICON_SWIG, visual=RO_SWIG, target=TARGET_UNIT_CASTER, range_yd=RANGE_SELF,
)

fire_belly_220448 = spell(
    id=SPELL_FIRE_BELLY, name='Fire-Belly', school=School.FIRE, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_BELLY,
    notes=f'{_D1}, RO3: phase 2 on him from the Swig to the end: the flag for Heartburn (220449, every 3 s) and the '
          'Belch (220450). No effect of its own (the script reads it), reasserted every Heartburn beat (rule 25), '
          'removed at a reset. Not dispellable or purgeable. V RO_BELLY (SV 8581, the belly flare; fallback SV 3946).',
    raw_overrides=kit_raw(aura_text('Full of phlogiston.'), aura_text('Full of phlogiston. Burns everyone nearby.'),
                          instant=True, SpellVisualID_1=RO_BELLY, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

heartburn_220449 = _script_hit(
    SPELL_HEARTBURN, 'Heartburn', School.FIRE, 'Heat rolls off a belly full of phlogiston.',
    f'{_D1}, RO3: while Fire-Belly lasts, every 3 s: 3% (heroic 5%) of the reference row to everyone in the fight, the '
    'tank row on the tank. Unavoidable, no Weakened (a healer check). Exact amount from the script.',
    icon=_ICON_HEARTBURN,
)

# --- RO4 Phlogiston Belch ---------------------------------------------------------------------------------------------

belch_220450 = _bar(
    SPELL_BELCH, 'Phlogiston Belch', School.FIRE, BELCH_CAST_MS, 'Belches burning phlogiston.',
    f'{_D1}, RO4: every 12 s, first 6 s after the Swig (between Pours), he turns to a random player, the tank '
    'included, and belches a 60 degree, 20 yd cone (registry tag 760, locked as the bar starts) after this 2 s bar. '
    'Fire and must land (InterruptFlags 0, PreventionType 0). Heroic: the cone lights every slick it crosses, each '
    'with its chain. V RO_BELCH (SV 94083, Fire Brew 49737\'s belch at 20 yd; fallback SV 10940).',
    icon=_ICON_BELCH, visual=RO_BELCH, target=TARGET_UNIT_TARGET_ENEMY, range_yd=100.0,
)

belch_hit_220451 = resolve_copy(
    SPELL_BELCH_HIT, 'Phlogiston Belch', School.FIRE, 'Caught in a gout of burning phlogiston.',
    f'{_D1}, RO4: the cone\'s hit: 30% (heroic 50%) of the reference row to everyone in it, the tank row on the tank, '
    'and Weakened (the registry). Copy of the resolve spell (Fire).', icon=_ICON_BELCH,
)

# --- RO5 Lightning Bolt (the stock filler, kept) ----------------------------------------------------------------------

lightning_bolt_220452 = _bar(
    SPELL_LIGHTNING_BOLT, 'Lightning Bolt', School.NATURE, BOLT_CAST_MS, 'Hurls a bolt of lightning at an enemy.',
    f'{_D1}, RO5: the stock Lightning Bolt 9532\'s copy (rule 84), his filler on his victim between his other casts, '
    'started only when it ends before his next timed bar (BoltFits). Nature and not kickable (InterruptFlags 0, '
    'PreventionType 0: his one kickable cast is Spark, and a kick must not look as if it stopped a bolt the script '
    'lands). The stock look (V RO_SPARK, SV 173).',
    icon=_ICON_BOLT, visual=RO_SPARK, target=TARGET_UNIT_TARGET_ENEMY, range_yd=100.0, speed=BOLT_SPEED,
)

lightning_bolt_hit_220453 = _script_hit(
    SPELL_LIGHTNING_BOLT_HIT, 'Lightning Bolt', School.NATURE, 'Struck by lightning.',
    f'{_D1}, RO5: the bolt\'s landing on his victim: 5% (heroic 8%) of the reference row, the tank row on the tank '
    '(normal: about the stock 65 to 87 on a level 26 tank row). Nature, unavoidable. Exact amount from the script.',
    icon=_ICON_BOLT,
)
