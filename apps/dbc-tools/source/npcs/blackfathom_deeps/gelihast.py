"""
Blackfathom Deeps build D4, Gelihast (6243), the tribe in the water
(.agents/plans/blackfathom-deeps-build/blackfathom-deeps-build.HANDOFF.md s3.5 D4 digest, s3.6, s3.8, s3.9 rows 5 and
6; build spec docs/dungeons/blackfathom-deeps-rework.md "Gelihast", S:607-774). WP-D4 owns this file: its spells sit
in 221180-221239, its creatures in 301934-301939 (modules/mod-dungeon-bosses
src/BlackfathomDeeps/BlackfathomDeepsRework.h); GelihastLogic.h names the same ids at the same offsets, pinned both
sides by tests/blackfathom_deeps_gelihast_test.cpp and lib/test_blackfathom_deeps_gelihast.py.

- 6243 Gelihast: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the stock rows),
  the s3.6 normal HealthModifier, immunity 1977, INSTANCE_BIND with both assist flags, detection 12): warrior 24 base
  651 x 49.16 = 32,004; the stock DamageModifier 1.7 and faction 18 stay. The instance writes the shrine (data 0) at
  his slot's DONE. One creature_template_columns call per entry (never declare it twice); D4 adds no column.
- 301934 Tribe Oracle: the stock Blindlight Oracle's look (CDI 3617 at 1.3), level 23 elite paladin, faction 18 like
  the stock murlocs; 1,500 health (heroic 9,000; the script sets both), stands back about 22 yd and casts (Mending
  Tide, Lightning Bolt). npc_bfd_tribe_oracle_rework.
- 301935 Tribe Muckdweller: the stock Muckdweller's look (CDI 11293 at 1.75), level 23 normal warrior, 250 health
  (heroic 1,500), DamageModifier 0.85 (about 28-37 a 2 s swing before armor), Leech Poison.
  npc_bfd_tribe_muckdweller_rework.
- 301936 Gelihast's Net: the net model (V DISPLAY_NET 90731), level 24, 300 health (heroic 1,250), no melee, no
  regen, rooted (npc_bfd_gelihast_net_rework).
- 301937 Puffer Carrier (heroic only): a murloc (CDI 11293 at 1.5), level 60, 4,000 health, no melee, passive; it walks
  at a player (npc_bfd_puffer_carrier_rework). Its heroic entry carries the level (WP-H; until then the script's
  health stands and the normal row is already level 60).
- 301938 Marching Murloc: the March's look (V DISPLAY_MARCHER, Baby Murloc), a kit helper (not selectable): the front
  director's carriers.
- 301939 Pufferfish: the hauled fish (V DISPLAY_PUFFER_CARRIER, the Ascension pufferfish), a kit helper; it follows its
  Carrier and drops where the Carrier dies.

Spells. Registry hits are resolve copies (the registry's script sets the damage per target; nothing here carries a
number). The bars have no effect of their own unless named: the bolt is a script-exact hit (CastCustomSpell base point
0 = RefFlatOn). Mending Tide is the only kick (InterruptFlags 15, PreventionType 1); every other bar must land
(InterruptFlags 0, PreventionType 0). Texts carry no number (rule 99).

  221180  Net                his 1.5 s throw (must land, Physical); no effect: landed, the script nets each mark
  221181  Net                the 1.5 s mark on each target (a clock)
  221182  Net                the net missile (Throw Net 66474's SV 10362), look only
  221183  Net                the root, 6 s (Net 6533's SV 683); mechanic none, not dispellable (designer question)
  221184  Feeding Frenzy     a Muckdweller on a netted player: +50% damage done
  221185  Mending Tide       the Oracle's 3 s cast (Frost, kickable; Riptide's look)
  221186  Mending Tide       its heal on Gelihast (script amount: 10%, heroic 25% of his maximum health)
  221187  Lightning Bolt     the Oracle's 2 s bolt (Nature, must land; script amount 6.5% of the reference row)
  221188  Leech Poison       the Muckdweller's Poison: 0.3% of the reference row a second for 45 s (cure: Poison)
  221189  March of the Murlocs  the row's hit: resolve copy (Physical)
  221190  Hurl Spear         heroic, the 2 s bar at a random player (must land, Physical; the spear missile)
  221191  Hurl Spear         its 4 yd hit: resolve copy (Physical)
  221192  Rending Spear      heroic, the tank stack: Physical damage taken +5% a stack (no cap; the counter is 255)
  221193  Pufferfish Burst   heroic, the arrival burst on players within 8 yd: resolve copy (Nature)
  221194  Pufferfish Burst   heroic, the dropped fish on each Muckdweller within 8 yd (script amount: its health)
  221195  Hunted             heroic, the mark on the player a Puffer Carrier walks at
  221196  Hurl Spear         heroic, the 2 s mark on the spear's target (a clock; R-1-B m3)
  221197-221239 spare.

creature_text: TEXTS below, written by the hand rev
data/sql/updates/pending_db_world/rev_gelihast_blackfathom_deeps.sql (dbc-tools has no creature_text table).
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
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    FLAGS_EXTRA_DONT_CALL_ASSISTANCE,
    FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    FLAGS_EXTRA_NO_XP,
    KIT_CREATURE,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_NOT_SPECIFIED,
    aura_text,
    boss_binding,
    boss_emote,
    heroic_entry,
    kit_raw,
    resolve_copy,
    yell,
)
from ._visuals import (
    DISPLAY_GELIHAST_NET,
    DISPLAY_MARCHER,
    DISPLAY_MUCKDWELLER,
    DISPLAY_ORACLE,
    DISPLAY_PUFFER_CARRIER,
    GE_BOLT,
    GE_LEECH,
    GE_MENDING,
    GE_NET,
    GE_NET_THROW,
    GE_THROW_SPEAR,
    MUCKDWELLER_SCALE,
    NET_SCALE,
    ORACLE_SCALE,
)

GELIHAST = 6243
TRIBE_ORACLE = 301934
TRIBE_MUCKDWELLER = 301935
GELIHAST_NET = 301936
PUFFER_CARRIER = 301937
MURLOC_MARCHER = 301938
PUFFERFISH = 301939

_D4 = 'Blackfathom Deeps build WP-D4 (Gelihast)'

# The spell ids (GelihastLogic.h GelihastSpells: kSpellSlice.first + n). lib/test_blackfathom_deeps_gelihast.py pins
# them.
NET_THROW = 221180
NET_MARK = 221181
NET_LOOK = 221182
NET_ROOT = 221183
FEEDING_FRENZY = 221184
MENDING_TIDE = 221185
MENDING_HEAL = 221186
TRIBE_BOLT = 221187
LEECH_POISON = 221188
MARCH_HIT = 221189
SPEAR_BAR = 221190
SPEAR_HIT = 221191
RENDING_SPEAR = 221192
PUFFER_BURST = 221193
PUFFER_BURST_ADDS = 221194
PUFFER_FIXATE = 221195
SPEAR_MARK = 221196
GELIHAST_SPELLS = (221180, 221239)      # BlackfathomDeepsRework.h kSpellsGelihast

# GelihastLogic.h Tune (lib/test_blackfathom_deeps_gelihast.py reads each back from the header).
NET_THROW_MS = 1500                     # kNetThrowMs
NET_ROOT_MS = 6000                      # kNetRootMs
FRENZY_PCT = 50                         # kFrenzyPct
MENDING_CAST_MS = 3000                  # kMendingCastMs
BOLT_CAST_MS = 2000                     # kBoltCastMs
ORACLE_RANGE_YD = 40.0                  # kOracleRangeYd
LEECH_HUNDREDTHS = 30                   # kLeechHundredths
LEECH_MS = 45000                        # kLeechMs
SPEAR_WARN_MS = 2000                    # kSpearWarnMs
RENDING_PCT = 5                         # kRendingPct
RENDING_CEILING = 255                   # kRendingCeiling
PUFFER_WALK_MAX_MS = 45000              # kPufferWalkMaxMs

# Levels and health against creature_classlevelstats basehp0 (SELECT 2026-12-11): paladin 23 533, warrior 23 605,
# warrior 24 651, warrior 60 3052. The scripts set the exact numbers on every summon (GelihastLogic.h Health).
ADD_LEVEL = 23
NET_LEVEL = 24
CARRIER_LEVEL = 60
ORACLE_HEALTH_MODIFIER = 2.815          # 533 x 2.815 = 1,500
MUCKDWELLER_HEALTH_MODIFIER = 0.414     # 605 x 0.414 = 250
NET_HEALTH_MODIFIER = 0.461             # 651 x 0.461 = 300
CARRIER_HEALTH_MODIFIER = 1.311         # 3052 x 1.311 = 4,001
MUCKDWELLER_DAMAGE_MODIFIER = 0.85      # (10.81 + 80 / 14) x 0.85 x 2 = 28, to 37 at 1.5x weapon: a 2 s swing at 23
ORACLE_DAMAGE_MODIFIER = 1.0
CARRIER_SCALE = 1.5
MARCHER_SCALE = 1.0
TRIBE_RUN_SPEED = 0.9                   # wading (the stock murlocs run 1.14)

FACTION_MURLOC = 18                     # the stock Blindlight murlocs and Gelihast (SELECT 2026-12-11)
TYPE_HUMANOID = 7

# Stock icons (stock Spell.dbc): Net 6533 icon 69; Leech Poison 8382 icon 194; Lightning Bolt 9532 icon 62; Riptide
# 61295 icon 3786; Hurl Spear 71466 icon 1236; Enrage 8599 icon 95; Mortal Strike 12294 icon 564; Poison 13298 icon 68.
_ICON_NET = 69
_ICON_LEECH = 194
_ICON_BOLT = 62
_ICON_MENDING = 3786
_ICON_SPEAR = 1236
_ICON_FRENZY = 95
_ICON_RENDING = 564
_ICON_PUFFER = 68

_SCHOOL_MASK_ALL = 127
_SCHOOL_MASK_PHYSICAL = 1
_DISPEL_POISON = 4
_STACK_LIMIT = 255                      # CumulativeAura: the client's counter (no design cap)
_INTERRUPT_FLAGS_KICKABLE = 15          # movement, pushback, interrupt, auto attack (the stock 9532 value)
_PREVENTION_SILENCE = 1
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000      # a finished cast leaves the caster's swing timer alone
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000             # dropped on a map change (the skum.py precedent)
_REFFLAT_PERIODIC = 'spell_dungeon_refflat_periodic'
_SCRIPT_EXACT = (f'{_D4}: an exact amount from the script (CastCustomSpell base point 0: RefFlatOn, a percent of '
                 'Gelihast\'s health, or the Muckdweller\'s health)')
_REFFLAT_EXCLUDED = (f'{_D4}: a percent of the reference row (hundredths in the value) through the kit\'s '
                     'spell_dungeon_refflat_periodic')
_FIXED_PCT = f'{_D4}: a flat percent aura (damage done or taken), not a damage value'

_RAW_BAR = dict(
    AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
    AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
)


def _bar(spell_id: int, name: str, school: School, cast_ms: int, desc: str, notes: str, *, visual: int, icon: int,
         kickable: bool, target: int = TARGET_UNIT_CASTER, range_yd: float = RANGE_SELF):
    """A named cast with no effect of its own (DUMMY; the script lands the mechanic at its end, the kit's BarLatch).
    Kickable: InterruptFlags 15 and silence; must land: InterruptFlags 0 and PreventionType 0. DefenseType 0 (no haste
    shortens it); the caster's swing timer is left alone."""
    extra = dict(_RAW_BAR)
    if kickable:
        extra.update(InterruptFlags=_INTERRUPT_FLAGS_KICKABLE, PreventionType=_PREVENTION_SILENCE)
    else:
        extra.update(InterruptFlags=0, PreventionType=0)
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=range_yd, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=target)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, DefenseType=0, SpellVisualID_1=visual, **extra),
    )


def _script_hit(spell_id: int, name: str, school: School, desc: str, notes: str, *, cast_ms: int = 0,
                target: int = TARGET_UNIT_TARGET_ENEMY, range_yd: float = 100.0, visual: int = 0, icon: int):
    """A hit whose amount the script sets (CastCustomSpell base point 0): single target, no threat, always hits,
    cannot crit, ignores the caster's modifiers. With `cast_ms` it is its own bar (must land: InterruptFlags 0,
    PreventionType 0). Never Physical (armor would bend the script's number)."""
    raw = dict(AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION | ATTR1_NO_THREAT,
               AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT
               | (_ATTR2_DO_NOT_RESET_COMBAT_TIMERS if cast_ms else 0),
               AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
               AttributesEx4=ATTR4_NO_CAST_LOG, DefenseType=0, InterruptFlags=0, PreventionType=0)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=range_yd, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0, implicit_target_a=target,
                        potency_excluded=_SCRIPT_EXACT)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, instant=not cast_ms, **raw),
    )


def _debuff_clock(spell_id: int, name: str, duration_ms: int, desc: str, aura_desc: str, notes: str, *, icon: int,
                  visual: int = 0):
    """A DUMMY debuff that shows a clock (a mark): AURA_IS_DEBUFF | NO_IMMUNITIES, Dispel none, put on by the script."""
    raw = kit_raw(desc, aura_text(aura_desc), instant=True, AttributesEx=ATTR1_NO_THREAT,
                  AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0,
        attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _heroic_column(entry: int) -> dict:
    """`difficulty_entry_1` of a build unit once WP-H has predicted or minted its heroic entry (heroic_entry reads the
    lock, then HEROIC_PREDICTED); until then the unit has none and the script sets the heroic numbers itself."""
    try:
        return {'difficulty_entry_1': heroic_entry(entry)}
    except KeyError:
        return {}


# --- the creatures ---------------------------------------------------------------------------------------------------

gelihast_6243 = creature_template_columns(GELIHAST, **boss_binding(GELIHAST))

_NO_LOOT = {'lootid': 0, 'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0, 'maxgold': 0}
_ADD_FLAGS_EXTRA = FLAGS_EXTRA_NO_XP | FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS
_TRIBE = {
    **KIT_CREATURE, 'faction': FACTION_MURLOC, 'type': TYPE_HUMANOID, 'unit_flags': 0, 'minlevel': ADD_LEVEL,
    'maxlevel': ADD_LEVEL, 'speed_run': TRIBE_RUN_SPEED, 'detection_range': 12.0, 'flags_extra': _ADD_FLAGS_EXTRA,
    **_NO_LOOT,
}

tribe_oracle_301934 = creature_template(
    TRIBE_ORACLE, 'Tribe Oracle',
    **{**_TRIBE, 'rank': 1, 'unit_class': 2, 'HealthModifier': ORACLE_HEALTH_MODIFIER,
       'DamageModifier': ORACLE_DAMAGE_MODIFIER, 'ScriptName': 'npc_bfd_tribe_oracle_rework',
       **_heroic_column(TRIBE_ORACLE)},
)
creature_model(TRIBE_ORACLE, display_id=DISPLAY_ORACLE, scale=ORACLE_SCALE)

tribe_muckdweller_301935 = creature_template(
    TRIBE_MUCKDWELLER, 'Tribe Muckdweller',
    **{**_TRIBE, 'rank': 0, 'unit_class': 1, 'HealthModifier': MUCKDWELLER_HEALTH_MODIFIER,
       'DamageModifier': MUCKDWELLER_DAMAGE_MODIFIER, 'ScriptName': 'npc_bfd_tribe_muckdweller_rework',
       **_heroic_column(TRIBE_MUCKDWELLER)},
)
creature_model(TRIBE_MUCKDWELLER, display_id=DISPLAY_MUCKDWELLER, scale=MUCKDWELLER_SCALE)

gelihast_net_301936 = creature_template(
    GELIHAST_NET, "Gelihast's Net",
    **{**_TRIBE, 'type': TYPE_NOT_SPECIFIED, 'rank': 0, 'unit_class': 1, 'minlevel': NET_LEVEL,
       'maxlevel': NET_LEVEL, 'HealthModifier': NET_HEALTH_MODIFIER, 'DamageModifier': 0.0, 'RegenHealth': 0,
       'detection_range': 0.0, 'speed_run': 1.0, 'ScriptName': 'npc_bfd_gelihast_net_rework',
       **_heroic_column(GELIHAST_NET)},
)
creature_model(GELIHAST_NET, display_id=DISPLAY_GELIHAST_NET, scale=NET_SCALE)

puffer_carrier_301937 = creature_template(
    PUFFER_CARRIER, 'Puffer Carrier',
    **{**_TRIBE, 'rank': 0, 'unit_class': 1, 'minlevel': CARRIER_LEVEL, 'maxlevel': CARRIER_LEVEL,
       'HealthModifier': CARRIER_HEALTH_MODIFIER, 'DamageModifier': 0.0, 'detection_range': 0.0,
       'ScriptName': 'npc_bfd_puffer_carrier_rework', **_heroic_column(PUFFER_CARRIER)},
)
creature_model(PUFFER_CARRIER, display_id=DISPLAY_MUCKDWELLER, scale=CARRIER_SCALE)

_HELPER = {**KIT_HELPER, 'minlevel': NET_LEVEL, 'maxlevel': NET_LEVEL, 'rank': 0, 'unit_class': 1,
           'type': TYPE_NOT_SPECIFIED, 'ScriptName': ''}

murloc_marcher_301938 = creature_template(MURLOC_MARCHER, 'Marching Murloc', **_HELPER)
creature_model(MURLOC_MARCHER, display_id=DISPLAY_MARCHER, scale=MARCHER_SCALE)

pufferfish_301939 = creature_template(PUFFERFISH, 'Pufferfish', **_HELPER)
creature_model(PUFFERFISH, display_id=DISPLAY_PUFFER_CARRIER)

# --- GE3 Net and Feeding Frenzy --------------------------------------------------------------------------------------

net_throw_221180 = _bar(
    NET_THROW, 'Net', School.NORMAL, NET_THROW_MS, 'Throws a net at an enemy.',
    f'{_D4}: his 1.5 s throw (rule 7), 16 s into the fight, then every 15 s, never in the 6 s before a March nor '
    'during one. Must land (InterruptFlags 0, PreventionType 0): a stun only delays it. No effect of its own: landed, '
    'the script throws the net missile (221182), roots each marked player (221183) and summons the net (301936).',
    visual=0, icon=_ICON_NET, kickable=False)

net_mark_221181 = _debuff_clock(
    NET_MARK, 'Net', NET_THROW_MS, 'A net is coming for you.', 'A net is coming for you.',
    f'{_D4}: the mark on each target while the throw casts (normal one player, heroic two; the tank can be one). '
    'The script times it to the throw and removes it as the net lands or the throw fails.',
    icon=_ICON_NET)

net_look_221182 = spell(
    id=NET_LOOK, name='Net', school=School.NORMAL, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_NET,
    notes=f'{_D4}: the net missile at a netted player (Throw Net 66474\'s SV 10362, the Net_Missile), cast by him, '
          'triggered. Look only.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=GE_NET_THROW, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

net_root_221183 = spell(
    id=NET_ROOT, name='Net', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=NET_ROOT_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_ROOT, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_NET,
    notes=f'{_D4}: the root, 6 s, until the net (301936) dies, 6 s pass or the player dies (the script ends it). '
          'Mechanic none and Dispel none: no freedom effect or cleanse frees the player, the net does (designer '
          'question). NO_IMMUNITIES. Net 6533\'s SV 683 (the draped net). Removed from every player on his reset, '
          'evade or death.',
    raw_overrides=kit_raw('Netted.', aura_text('Held by a net. Break it to get free.'), instant=True,
                          SpellVisualID_1=GE_NET, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

feeding_frenzy_221184 = spell(
    id=FEEDING_FRENZY, name='Feeding Frenzy', school=School.NORMAL, dispel=0, mechanic=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, base_points=FRENZY_PCT,
                    die_sides=0, misc_value=_SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded=_FIXED_PCT)],
    spell_icon_id=_ICON_FRENZY,
    notes=f'{_D4}: a Muckdweller turned on a netted player: damage done +50% while the net holds (the script puts it '
          'on with the chase and takes it off when the net ends). Not dispellable.',
    raw_overrides=kit_raw('Frenzied by a netted meal.', aura_text('Damage done increased.'), instant=True,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- GE2 the Oracles -------------------------------------------------------------------------------------------------

mending_tide_221185 = _bar(
    MENDING_TIDE, 'Mending Tide', School.FROST, MENDING_CAST_MS, 'Calls the tide to mend Gelihast.',
    f'{_D4}: the Oracle\'s 3 s cast: on arrival and every 8 s (heroic: the Oracles take turns, one cast every 10 s). '
    'Kickable (InterruptFlags 15, PreventionType 1; the descriptor lists it, priority 2). Landed, the Oracle heals '
    'him with 221186. Frost (the tide). Riptide\'s look (V GE_MENDING, SV 5939).',
    visual=GE_MENDING, icon=_ICON_MENDING, kickable=True)

mending_heal_221186 = spell(
    id=MENDING_HEAL, name='Mending Tide', school=School.FROST, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL, base_points=0, die_sides=0, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_SCRIPT_EXACT)],
    spell_icon_id=_ICON_MENDING,
    notes=f'{_D4}: the landed tide on Gelihast: 10% (heroic 25%) of his maximum health, the script\'s amount '
          '(CastCustomSpell base point 0), triggered.',
    raw_overrides=kit_raw('Mends Gelihast.', instant=True, SpellVisualID_1=GE_MENDING, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT,
                          AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_IGNORE_CASTER_MODIFIERS,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

tribe_bolt_221187 = _script_hit(
    TRIBE_BOLT, 'Lightning Bolt', School.NATURE, 'Hurls a bolt of lightning at an enemy.',
    f'{_D4}: a copy of 9532 (rule 84), the Oracle\'s 2 s bolt at a random player within 40 yd, the tank included: '
    '6.5% of the reference row (the tank row on the tank), the script\'s amount (RefFlatOn). Must land (not on the '
    'kick list: the Mending Tide is the kick). Stock look SV 173.',
    cast_ms=BOLT_CAST_MS, range_yd=ORACLE_RANGE_YD, visual=GE_BOLT, icon=_ICON_BOLT)

# --- GE1 Leech Poison ------------------------------------------------------------------------------------------------

leech_poison_221188 = spell(
    id=LEECH_POISON, name='Leech Poison', school=School.NATURE, dispel=_DISPEL_POISON, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=LEECH_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE,
                    base_points=LEECH_HUNDREDTHS - 1, die_sides=1, amplitude=1000,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_REFFLAT_EXCLUDED)],
    spell_icon_id=_ICON_LEECH,
    notes=f'{_D4}: a copy of 8382 (rule 84), the Muckdweller\'s poison on its target (the stock SmartAI cadence: '
          '3-9 s, then every 10-18 s): 0.3% of the reference row a second (the tank row on the tank) for 45 s, '
          'refreshed, through spell_dungeon_refflat_periodic. Poison (the descriptor\'s cure). Stock look SV 908.',
    raw_overrides=kit_raw('Poisons the target.', aura_text('Poisoned. Damage over time.'), instant=True,
                          SpellVisualID_1=GE_LEECH,
                          AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
scripted_by(leech_poison_221188, _REFFLAT_PERIODIC)

# --- GE4 March of the Murlocs ----------------------------------------------------------------------------------------

march_hit_221189 = resolve_copy(
    MARCH_HIT, 'March of the Murlocs', School.NORMAL, 'The murlocs trample you.',
    f'{_D4}: a row of tiny murlocs crossing the cavern (KT-BFD F41: two 6 yd gaps): 30% plus Weakened (heroic 60% '
    'plus Weakened, HANDOFF s10 R-1 Q5 A) of the reference row, the tank included (tags 960 normal, 961 heroic). '
    'A copy of the resolve spell (Physical, the spec).',
    icon=_ICON_SPEAR)

# --- GE5 heroic ------------------------------------------------------------------------------------------------------

spear_bar_221190 = _bar(
    SPEAR_BAR, 'Hurl Spear', School.NORMAL, SPEAR_WARN_MS, 'Hurls a spear at an enemy.',
    f'{_D4}: heroic, every 12 s: a 2 s bar at a random player, the tank included. Must land. The 4 yd circle on the '
    'player\'s spot at the bar\'s start owns the hit (221191); never a netted player while anyone else qualifies '
    '(R-1-B M1); the target carries the 2 s mark (221196); the bar is the throw (Throw Spear 43413\'s missile, '
    'V GE_THROW_SPEAR SV 11993).',
    visual=GE_THROW_SPEAR, icon=_ICON_SPEAR, kickable=False, target=TARGET_UNIT_TARGET_ENEMY, range_yd=100.0)

spear_hit_221191 = resolve_copy(
    SPEAR_HIT, 'Hurl Spear', School.NORMAL, 'A spear strikes the ground.',
    f'{_D4}: heroic Hurl Spear\'s 4 yd circle: 60% of the reference row, no Weakened (the spec\'s Penalty column; '
    'R-1-B m2), the tank included (tag 962). '
    'A copy of the resolve spell (Physical).',
    icon=_ICON_SPEAR)

rending_spear_221192 = spell(
    id=RENDING_SPEAR, name='Rending Spear', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                    base_points=RENDING_PCT, die_sides=0, misc_value=_SCHOOL_MASK_PHYSICAL,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_FIXED_PCT)],
    spell_icon_id=_ICON_RENDING,
    notes=f'{_D4}: heroic, each of his melee hits on the tank adds a stack: Physical damage taken +5% a stack, no cap '
          '(the counter tops at 255), cleared from everyone when he raises his spear (March). Not dispellable '
          '(the spec: the March is the reset). Removed on his reset, evade or death.',
    raw_overrides=kit_raw('Rent by the spear.', aura_text('Physical damage taken increased.'), instant=True,
                          CumulativeAura=_STACK_LIMIT, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

puffer_burst_221193 = resolve_copy(
    PUFFER_BURST, 'Pufferfish Burst', School.NATURE, 'The pufferfish bursts.',
    f'{_D4}: heroic, a Puffer Carrier reaching its player (or walking 45 s): 60% of the reference row on every '
    'player within 8 yd of it, the tank included (tag 968; the moving circle the bots read). A copy of the resolve '
    'spell (Nature).',
    icon=_ICON_PUFFER)

puffer_burst_adds_221194 = _script_hit(
    PUFFER_BURST_ADDS, 'Pufferfish Burst', School.NATURE, 'The dropped pufferfish bursts.',
    f'{_D4}: heroic, a killed Carrier\'s fish bursts 2 s later on each Muckdweller within 8 yd: the script\'s amount '
    'is its full health (and the script finishes one that lives). Cast by the fish (a kit helper, faction 14) on the '
    'murlocs: TARGET_UNIT_TARGET_ANY.',
    target=TARGET_UNIT_TARGET_ANY, icon=_ICON_PUFFER)

puffer_fixate_221195 = _debuff_clock(
    PUFFER_FIXATE, 'Hunted', PUFFER_WALK_MAX_MS, 'A Puffer Carrier is walking at you.',
    'A Puffer Carrier is walking at you. Keep away or kill it.',
    f'{_D4}: heroic, the mark on the player a Puffer Carrier walks at (45 s, its walk; never a netted player while '
    'anyone else qualifies, R-1-B M1); the script moves it to the new player when the Carrier picks another (R-1-B '
    'm4) and removes it when the Carrier bursts or dies.',
    icon=_ICON_PUFFER)

spear_mark_221196 = _debuff_clock(
    SPEAR_MARK, 'Hurl Spear', SPEAR_WARN_MS, 'A spear is coming for you.', 'A spear is coming for you. Move!',
    f'{_D4}: heroic, the mark on Hurl Spear\'s target while the bar casts (R-1-B m3: the target\'s own tell while '
    'rule 108 keeps the floor undrawn). The script times it to the bar; it ends on its own.',
    icon=_ICON_SPEAR)

# --- creature_text (rule 99: no number; the hand rev renders these with creature_text_sql) ---------------------------

TEXTS = [
    yell(0, 'Mrrglglgl! Grrlmmgr!'),
    boss_emote(1, '%s calls his tribe from the water!'),
    boss_emote(2, '%s raises his spear. The murlocs are marching!'),
]
TEXT_COMMENT = 'Gelihast'
