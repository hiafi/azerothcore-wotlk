"""
Sunken Temple build D8, the six statue Defenders (.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md
s3.5 D8, s3.6; build spec docs/dungeons/sunken-temple-rework.md S:1719-1813). WP-D8 owns this file: its spells sit in
224310-224369 (21 used, 224310-224330), its creatures in 302210-302219 (6 used, 302210-302215)
(modules/mod-dungeon-bosses src/SunkenTemple/SunkenTempleRework.h). The C++ names the same ids at the same offsets
(DefendersLogic.h); lib/test_sunk_defenders.py checks both.

- 5713 Gasher, 5716 Zul'Lor, 5712 Zolo, 5714 Loro, 5715 Hukku, 5717 Mijan (statues 1 to 6): WP-S0's binding below
  (boss_binding: the one script boss_atalai_defender_rework, SmartAI off, the s3.6 normal HealthModifier on the class
  and level base (38,000: warrior 49 x 17.774, paladin 49 x 22.223, mage 49 x 25.385), immunity 1982 (-93 plus STUN,
  the S0 rev's row), INSTANCE_BIND with both assist flags, detection 12); the stock DamageModifier, level, rank and
  faction stay. source/world/dungeons/sunken_temple.py gives them the boss role. Each keeps its stock lootid
  (5712-5717): the carrier of the shared list's one roll at 36% (reference 35010, group 1; section 7 #26).
- 302210-302212 Hukku's Guardians (Voidwalker, Succubus, Imp) and 302215 the raised Atal'ai Skeleton: combat adds on
  npc_sunk_defender_add_rework (the script sets their health by difficulty).
- 302213 Healing Ward (KT-ST's ward, Mijan) and 302214 Atal'ai Skeleton Totem (Zolo): attackable, passive, rooted by
  the script, no melee, no script of their own.

One creature_template_columns call per Defender entry (never declare it twice). The S0 rev moves their spawns to
kDefenderSpots (their statues' ledges); the D8 rev (rev_defenders_sunken_temple.sql) drops their stock SmartAI rows
(rule 151; each set instance data 11 on death, the instance's slot DONE does it now). They have no texts (the spec
names none and stock has none).

Spells (224310-224330):
  224310  Strike             Gasher's Strike on his tank (refflat, Physical): 10% / 15% of the tank row
  224311  Rending Strikes    the stacking bleed (refflat periodic, 0.50% / 1.00% a stack every 2 s; the kit caps it)
  224312  Frailty            Zul'Lor's 2 s bar (not kickable)
  224313  Frailty            normal: 15% more damage taken for 15 s (Magic)
  224314  Frailty            heroic: 25% more damage taken for 15 s (Magic)
  224315  Cleave             Zul'Lor's Cleave cone's hit (resolve copy, Physical)
  224316  Forked Lightning   the bolt at the first target (a look)
  224317  Forked Lightning   the fork's hit (resolve copy, Nature): 20% / 30%
  224318  Shield Wall        Loro's buff (the label; the kit takes 75% off hits from his front)
  224319  Shield Slam        on a casting tank (refflat, Physical, 2 s stun)
  224320  Shadow Bolt Volley Hukku's 3 s bar (kickable)
  224321  Shadow Bolt Volley the Volley's hit (resolve copy, Shadow): 20% / 40%
  224322  Shadow Bolt        Hukku's 3 s bar at his tank (kickable)
  224323  Shadow Bolt        the landed bolt (refflat, Shadow): 8% / 12%
  224324  Healing Wave       Mijan's 3 s bar on himself below half health (kickable)
  224325  Healing Wave       the landed heal (script amount: 5% of his maximum)
  224326  Renew              Mijan's HoT on a hurt ally (script amount: 1% of its maximum every 3 s, 15 s; Magic)
  224327  Healing Ward       a ward's tick on Mijan (kit amount: 3%)
  224328  Lash of Pain       the Succubus's lash (refflat, Shadow): 5% / 8%
  224329  Seduction          the Succubus's 1.5 s cast (kickable): 8 s, breaks on damage (Magic)
  224330  Firebolt           the Imp's 2 s cast (kickable; refflat, Fire): 4% / 6%

Visual ids are VISUALS-REPORT's picks and F-1e's (F1E-VISUALS-READY: the bars, Shield Wall, Hukku's and Mijan's kept
kit, the Guardians), imported from ._visuals (AT_*); every spell has a look. Icons are stock SpellIcon.dbc rows by name
(DBFilesClient/SpellIcon.dbc) or the stock spell's own icon (source/spells/npc.csv).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ATTR3_ALWAYS_HIT,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    FLAGS_EXTRA_DONT_CALL_ASSISTANCE,
    FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    FLAGS_EXTRA_NO_XP,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_NOT_SPECIFIED,
    TYPE_UNDEAD,
    aura_text,
    boss_binding,
    cast_bar,
    heroic_entry,
    kit_creature,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    AT_CHAIN_LIGHTNING,
    AT_FIREBOLT,
    AT_FRAILTY,
    AT_FRAILTY_BAR,
    AT_GUARDIAN_CDI,
    AT_HEALING_WARD,
    AT_HEALING_WAVE,
    AT_HEALING_WAVE_BAR,
    AT_LASH,
    AT_REND_FLESH,
    AT_REND_MARK,
    AT_RENEW,
    AT_SEDUCTION,
    AT_SHADOW_BOLT,
    AT_SHADOW_BOLT_BAR,
    AT_SHADOW_BOLT_VOLLEY,
    AT_SHIELD_WALL,
    AT_SKELETON_CDI,
    AT_SKELETON_TOTEM_CDI,
    AT_WARD_CDI,
)

# The missiles' flight (yd/s): SV 64 and SV 67 fly their missile only with a Speed (stock Shadow Bolt 686 and Firebolt
# 3110). The hit lands on arrival (a few tenths of a second at 40 yd).
BOLT_SPEED = 20.0
FIREBOLT_SPEED = 16.0

_D8 = 'Sunken Temple build WP-D8 (the statue Defenders)'

GASHER = 5713
ZULLOR = 5716
ZOLO = 5712
LORO = 5714
HUKKU = 5715
MIJAN = 5717

# --- ids (DefendersLogic.h; lib/test_sunk_defenders.py pins both) ----------------------------------------------------

SPELL_STRIKE = 224310
SPELL_REND = 224311
SPELL_FRAILTY_BAR = 224312
SPELL_FRAILTY = 224313
SPELL_FRAILTY_H = 224314
SPELL_CLEAVE = 224315
SPELL_FORK_LOOK = 224316
SPELL_FORK = 224317
SPELL_SHIELD_WALL = 224318
SPELL_SHIELD_SLAM = 224319
SPELL_VOLLEY_BAR = 224320
SPELL_VOLLEY = 224321
SPELL_BOLT_BAR = 224322
SPELL_BOLT = 224323
SPELL_WAVE_BAR = 224324
SPELL_WAVE = 224325
SPELL_RENEW = 224326
SPELL_WARD_HEAL = 224327
SPELL_LASH = 224328
SPELL_SEDUCTION = 224329
SPELL_FIREBOLT = 224330
SPELLS_USED = 21

NPC_VOIDWALKER = 302210
NPC_SUCCUBUS = 302211
NPC_IMP = 302212
NPC_HEALING_WARD = 302213
NPC_SKELETON_TOTEM = 302214
NPC_SKELETON = 302215
CREATURES_USED = 6

ADD_SCRIPT = 'npc_sunk_defender_add_rework'     # Defenders::kAddScriptName

# --- the C++ Tune (DefendersLogic.h and the kit's StatueDefenderKit; the DT test reads both) -------------------------

FRAILTY_CAST_MS = 2000              # FrailtyValues::castMs
FRAILTY_MS = 15000                  # FrailtyValues::durationMs
FRAILTY_PCT = (15, 25)              # StatueDefenderKit: damageTakenPct normal / heroic
REND_TICK_MS = 2000                 # RendingValues::tickMs
REND_HUNDREDTHS = (50, 100)         # StatueDefenderKit: pctPerStack 0.5 / 1
REND_STACK_LIMIT = 255              # the aura's byte; the kit passes its own cap (5 normal, none heroic)
VOLLEY_CAST_MS = 3000               # VolleyValues::castMs
BOLT_CAST_MS = 3000                 # Tune::kBoltCastMs
WAVE_CAST_MS = 3000                 # Tune::kWaveCastMs
RENEW_TICK_MS = 3000                # Tune::kRenewTickMs
RENEW_MS = 15000                    # Tune::kRenewMs
SEDUCTION_CAST_MS = 1500            # Tune::kSeductionCastMs
SEDUCTION_MS = 8000                 # Tune::kSeductionMs
FIREBOLT_CAST_MS = 2000             # Tune::kFireboltCastMs
SLAM_STUN_MS = 2000                 # Tune::kSlamStunMs
STRIKE_HUNDREDTHS = (1000, 1500)    # Tune::kStrikePct
SLAM_HUNDREDTHS = (1000, 1500)      # Tune::kSlamPct
BOLT_HUNDREDTHS = (800, 1200)       # Tune::kBoltPct
LASH_HUNDREDTHS = (500, 800)        # Tune::kLashPct
FIREBOLT_HUNDREDTHS = (400, 600)    # Tune::kFireboltPct

LEVEL = 49
FACTION_DEFENDER = 37               # the Defenders' stock faction (SELECT 2026-12-19); their adds share it

# Stock icons: SpellIcon.dbc rows by name, or the stock spell's (source/spells/npc.csv).
_ICON_REND = 245                    # Ability_Gouge (Rend)
_ICON_FRAILTY = 692                 # Spell_Shadow_CurseOfTounges
_ICON_CLEAVE = 277                  # Ability_Warrior_Cleave
_ICON_LIGHTNING = 165               # Spell_Nature_ChainLightning
_ICON_SHIELD_WALL = 281             # Ability_Warrior_ShieldWall
_ICON_SHIELD_SLAM = 413             # INV_Shield_05
_ICON_SHADOW_BOLT = 213             # Spell_Shadow_ShadowBolt
_ICON_HEALING_WAVE = 13             # Healing Wave 547's
_ICON_RENEW = 321                   # Spell_Holy_Renew
_ICON_LASH = 596                    # Spell_Shadow_Curse (Lash of Pain)
_ICON_SEDUCTION = 48                # Seduction 6358's
_ICON_FIREBOLT = 18                 # Firebolt 11762's

_MECHANIC_STUN = 12
_MECHANIC_BLEED = 15
_DISPEL_MAGIC = 1
_DEFENSE_MAGIC = 1
_DEFENSE_MELEE = 2
_SCHOOL_MASK_ALL = 127
_INTERRUPT_FLAGS_STANDARD = 15      # movement, pushback, interrupt, auto-attack: a kickable cast
_PREVENTION_SILENCE = 1
_AURA_INTERRUPT_TAKE_DAMAGE = 0x00000002
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_ADD_FLAGS_EXTRA = FLAGS_EXTRA_NO_XP | FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS

_SCRIPT_REFFLAT = (f'{_D8}: a percent of the reference row (hundredths in the value, heroic in EffectMiscValueB) '
                   'through the kit\'s spell_dungeon_refflat_damage / _periodic (DungeonKit::RefFlatOn)')
_SCRIPT_EXACT = f'{_D8}: an exact amount from the script (CastCustomSpell base point 0)'
_FIXED_PCT = f'{_D8}: a flat percent of a stat, not a damage or heal value'


# --- the units --------------------------------------------------------------------------------------------------------

gasher_5713 = creature_template_columns(GASHER, **boss_binding(GASHER))
zullor_5716 = creature_template_columns(ZULLOR, **boss_binding(ZULLOR))
zolo_5712 = creature_template_columns(ZOLO, **boss_binding(ZOLO))
loro_5714 = creature_template_columns(LORO, **boss_binding(LORO))
hukku_5715 = creature_template_columns(HUKKU, **boss_binding(HUKKU))
mijan_5717 = creature_template_columns(MIJAN, **boss_binding(MIJAN))


def _heroic_column(entry: int) -> dict:
    """`difficulty_entry_1` of a build unit once WP-H has predicted or minted its heroic entry; until then the unit
    has none and the script sets the heroic health itself."""
    try:
        return {'difficulty_entry_1': heroic_entry(entry)}
    except KeyError:
        return {}


def _add(entry: int, creature_type: int) -> dict:
    """A combat add of a Defender: level 49 elite of the Defenders' faction on the add script, no XP, no loot, both
    assist flags. The script sets its health by difficulty (Tune::kGuardianHealth, kSkeletonHealth)."""
    return {**kit_creature(faction=FACTION_DEFENDER, type=creature_type), 'minlevel': LEVEL, 'maxlevel': LEVEL,
            'unit_class': 1, 'rank': 1, 'unit_flags': 0, 'HealthModifier': 1.0, 'DamageModifier': 1.0,
            'detection_range': 0.0, 'lootid': 0, 'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0, 'maxgold': 0,
            'flags_extra': _ADD_FLAGS_EXTRA, 'ScriptName': ADD_SCRIPT, **_heroic_column(entry)}


def _object(entry: int) -> dict:
    """A kill target with no melee and no script (the ward, the totem): attackable, made passive and rooted by the
    summoner, no XP, no loot. The summoner sets its health (the kit's wardHealth; Tune::kTotemHealth)."""
    return {**kit_creature(faction=FACTION_DEFENDER, type=TYPE_NOT_SPECIFIED), 'minlevel': LEVEL, 'maxlevel': LEVEL,
            'unit_class': 1, 'rank': 0, 'unit_flags': 0, 'HealthModifier': 1.0, 'DamageModifier': 0.0,
            'detection_range': 0.0, 'lootid': 0, 'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0, 'maxgold': 0,
            'flags_extra': _ADD_FLAGS_EXTRA, 'ScriptName': '', **_heroic_column(entry)}


voidwalker_302210 = creature_template(NPC_VOIDWALKER, "Hukku's Voidwalker", **_add(NPC_VOIDWALKER, TYPE_NOT_SPECIFIED))
creature_model(NPC_VOIDWALKER, display_id=AT_GUARDIAN_CDI[0])

succubus_302211 = creature_template(NPC_SUCCUBUS, "Hukku's Succubus", **_add(NPC_SUCCUBUS, TYPE_NOT_SPECIFIED))
creature_model(NPC_SUCCUBUS, display_id=AT_GUARDIAN_CDI[1])

imp_302212 = creature_template(NPC_IMP, "Hukku's Imp", **_add(NPC_IMP, TYPE_NOT_SPECIFIED))
creature_model(NPC_IMP, display_id=AT_GUARDIAN_CDI[2])

healing_ward_302213 = creature_template(NPC_HEALING_WARD, 'Healing Ward', **_object(NPC_HEALING_WARD))
creature_model(NPC_HEALING_WARD, display_id=AT_WARD_CDI)

skeleton_totem_302214 = creature_template(NPC_SKELETON_TOTEM, "Atal'ai Skeleton Totem",
                                          **_object(NPC_SKELETON_TOTEM))
creature_model(NPC_SKELETON_TOTEM, display_id=AT_SKELETON_TOTEM_CDI)

skeleton_302215 = creature_template(NPC_SKELETON, "Atal'ai Skeleton", **_add(NPC_SKELETON, TYPE_UNDEAD))
creature_model(NPC_SKELETON, display_id=AT_SKELETON_CDI)


# --- helpers ----------------------------------------------------------------------------------------------------------

def _refflat_hit(spell_id: int, name: str, school: School, hundredths: tuple[int, int], icon: int, desc: str,
                 notes: str, *, visual: int = 0, cast_ms: int = 0, kickable: bool = False, extra: tuple = (),
                 duration_ms: int = 0, speed: float = 0.0):
    """A hit at a percent of the reference row (the kit's spell_dungeon_refflat_damage; the tank row on a tank):
    always hits, cannot crit, ignores the caster's modifiers. `cast_ms` with `kickable` makes it a kickable cast (the
    Imp's Firebolt); `extra` effects ride along (Shield Slam's stun)."""
    raw = kit_raw(desc, instant=not cast_ms, InterruptFlags=0, PreventionType=0, EffectMiscValueB_1=hundredths[1],
                  AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT,
                  AttributesEx3=ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG)
    if kickable:
        raw.update(InterruptFlags=_INTERRUPT_FLAGS_STANDARD, PreventionType=_PREVENTION_SILENCE,
                   DefenseType=_DEFENSE_MAGIC)
    if visual:
        raw['SpellVisualID_1'] = visual
    if speed:
        raw['Speed'] = speed
    s = spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=40.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=hundredths[0] - 1, die_sides=1,
                        implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_REFFLAT), *extra],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )
    scripted_by(s, 'spell_dungeon_refflat_damage')
    return s


def _kick_bar(spell_id: int, name: str, school: School, cast_ms: int, icon: int, desc: str, notes: str, *,
              at_enemy: bool, visual: int = 0):
    """A kickable no-effect bar (InterruptFlags standard, PreventionType silence): on the caster, or at an enemy
    (`at_enemy`). The kit BarLatch casts it; the landed bar is the script's effect. `visual` (a SpellVisual id) is set
    only when non-zero."""
    raw = kit_raw(desc, InterruptFlags=_INTERRUPT_FLAGS_STANDARD, PreventionType=_PREVENTION_SILENCE,
                  AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=40.0 if at_enemy else RANGE_SELF,
        duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY,
                        implicit_target_a=TARGET_UNIT_TARGET_ENEMY if at_enemy else TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _script_heal(spell_id: int, name: str, school: School, icon: int, desc: str, notes: str, *, visual: int = 0):
    """A heal of exactly the amount the script (or the kit) computes (CastCustomSpell base point 0)."""
    raw = kit_raw(desc, instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_CANT_CRIT,
                  AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=0, range_yards=40.0, duration_ms=0,
        effects=[Effect(type=EffectType.HEAL, base_points=0, die_sides=0, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                        potency_excluded=_SCRIPT_EXACT)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _frailty(spell_id: int, pct: int, label: str):
    """Zul'Lor's Frailty debuff (one row per difficulty; KitFor picks it)."""
    return spell(
        id=spell_id, name='Frailty', school=School.SHADOW, dispel=_DISPEL_MAGIC, mechanic=0,
        attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=0, range_yards=100.0, duration_ms=FRAILTY_MS,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN, base_points=pct,
                        die_sides=0, misc_value=_SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                        potency_excluded=_FIXED_PCT)],
        spell_icon_id=_ICON_FRAILTY,
        notes=f'{_D8}: Zul\'Lor\'s Frailty ({label}): the kit puts it (AddAura) on every player within 30 yd as his '
              f'2 s bar lands, every 12 s: {pct}% more damage taken from every school for 15 s. Magic: the bots\' '
              'dispel (the kit\'s DispelEntry); undispelled it is tag 1571 (live-only). The kit takes it off every '
              'player at his death, wipe or evade. V AT_FRAILTY = Frailty 12530\'s SV 183.',
        raw_overrides=kit_raw('Weakens everyone near the caster.',
                              aura_text('Weakened. Taking more damage from all sources.'), instant=True,
                              DefenseType=_DEFENSE_MAGIC, SpellVisualID_1=AT_FRAILTY, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                              AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
    )


# --- Gasher: Rending Strikes ------------------------------------------------------------------------------------------

strike_224310 = _refflat_hit(
    SPELL_STRIKE, 'Strike', School.NORMAL, STRIKE_HUNDREDTHS, _ICON_REND, 'Strikes the target, rending its flesh.',
    f'{_D8}: Gasher\'s Strike on his tank every 6 s (first at 4 s; KT-ST RendingValues cadence), cast (triggered) by '
    'the kit just before it adds one bleed stack: 10% (heroic 15%) of the tank row. Physical. V AT_REND_FLESH = Rend '
    'Flesh 3147\'s SV 110 (the impact).',
    visual=AT_REND_FLESH,
)

rend_224311 = spell(
    id=SPELL_REND, name='Rending Strikes', school=School.NORMAL, dispel=0, mechanic=_MECHANIC_BLEED,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_points=REND_HUNDREDTHS[0],
                    die_sides=0, amplitude=REND_TICK_MS, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_SCRIPT_REFFLAT)],
    spell_icon_id=_ICON_REND,
    notes=f'{_D8}: Gasher\'s bleed, one stack a Strike: 0.50% (heroic 1.00%) of the reference row a stack every 2 s '
          '(the tank row on the tank) through spell_dungeon_refflat_periodic. Normal caps at 5 stacks, heroic has no '
          'cap: the kit\'s AddStacks passes the cap (CumulativeAura 255 is the aura byte). It lasts until he dies: '
          'the kit takes it off every player at his death, wipe or evade (tag 1570, live-only: the tank\'s healer). '
          'A bleed (mechanic 15: armor does not reduce it), not dispellable. V AT_REND_MARK = the shipped red State '
          '90554.',
    raw_overrides=kit_raw('Rends the target. Stacks.', aura_text('Bleeding. Grows with every Strike.'),
                          instant=True, DefenseType=_DEFENSE_MELEE, CumulativeAura=REND_STACK_LIMIT,
                          EffectMiscValueB_1=REND_HUNDREDTHS[1], SpellVisualID_1=AT_REND_MARK,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
scripted_by(rend_224311, 'spell_dungeon_refflat_periodic')

# --- Zul'Lor: Frailty and Cleave --------------------------------------------------------------------------------------

frailty_bar_224312 = cast_bar(
    SPELL_FRAILTY_BAR, 'Frailty', FRAILTY_CAST_MS, 'Weakens everyone near the caster.',
    f'{_D8}: Zul\'Lor\'s 2 s Frailty bar every 12 s (KT-ST\'s FrailtyBar through the kit BarLatch). Not kickable '
    '(InterruptFlags 0): the dispel is the answer. V AT_FRAILTY_BAR = SV 4082, shadow hands only (F-1e).',
    icon=_ICON_FRAILTY, school=School.SHADOW, visual=AT_FRAILTY_BAR,
)

frailty_224313 = _frailty(SPELL_FRAILTY, FRAILTY_PCT[0], 'normal')
frailty_heroic_224314 = _frailty(SPELL_FRAILTY_H, FRAILTY_PCT[1], 'heroic')

cleave_224315 = resolve_copy(
    SPELL_CLEAVE, 'Cleave', School.NORMAL, 'Cleaves everyone in front of the caster.',
    f'{_D8}: Zul\'Lor\'s Cleave, his kept stock kit: a 120-degree 8 yd cone on his tank every 10 s (first at 4 s), '
    '1.5 s warning: the tank row 10% (heroic 15%) on the tank, 25% (heroic 35%) and Weakened on anyone else in front '
    '(tag 1572). A copy of the mod-boss-mechanics resolve spell (Physical).',
    icon=_ICON_CLEAVE,
)

# --- Zolo: Forked Lightning -------------------------------------------------------------------------------------------

fork_look_224316 = spell(
    id=SPELL_FORK_LOOK, name='Forked Lightning', school=School.NATURE, dispel=0, mechanic=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_LIGHTNING,
    notes=f'{_D8}: the bolt at Forked Lightning\'s first target (the kit casts it, triggered, every 10 s on a random '
          'player); the fork\'s hit is 224317. V AT_CHAIN_LIGHTNING = Chain Lightning 12058\'s SV 36. Look only.',
    raw_overrides=kit_raw('Lightning strikes the target and forks to everyone near it.', instant=True,
                          SpellVisualID_1=AT_CHAIN_LIGHTNING, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

fork_224317 = resolve_copy(
    SPELL_FORK, 'Forked Lightning', School.NATURE, 'Lightning forks to everyone near the target.',
    f'{_D8}: Forked Lightning\'s hit: the first target, then everyone within 8 yd of anyone hit (the kit\'s '
    'ForkChain): 20% (heroic 30%) of the reference row each, the tank row on the tank (tag 1573, a Spread the bots '
    'keep, melee included). A copy of the mod-boss-mechanics resolve spell (Nature).',
    icon=_ICON_LIGHTNING,
)

# --- Loro: Shield Wall and Shield Slam --------------------------------------------------------------------------------

shield_wall_224318 = spell(
    id=SPELL_SHIELD_WALL, name='Shield Wall', school=School.NORMAL, dispel=0, mechanic=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_SHIELD_WALL,
    notes=f'{_D8}: Loro\'s Shield Wall, the label: the kit casts it on him at the pull and the C++ takes 75% off every '
          'hit from his front half (KT-ST ShieldWallDamage; the bots\' front judge, tag 1575). Removed at his death, '
          'wipe or evade. V AT_SHIELD_WALL = Shield Wall 871\'s SV 345, the flash once at the pull (F-1e; the front '
          'half stays the BM cone marker).',
    raw_overrides=kit_raw('Raises a shield wall.', aura_text('Hits from the front are mostly blocked.'),
                          instant=True, SpellVisualID_1=AT_SHIELD_WALL, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

shield_slam_224319 = _refflat_hit(
    SPELL_SHIELD_SLAM, 'Shield Slam', School.NORMAL, SLAM_HUNDREDTHS, _ICON_SHIELD_SLAM,
    'Slams the target with a shield, stunning it.',
    f'{_D8}: Loro\'s Shield Slam, his kept stock kit: on his tank while the tank casts, at most every 8 s: 10% '
    '(heroic 15%) of the tank row and a 2 s stun (tag 1579, live-only). Physical.',
    duration_ms=SLAM_STUN_MS,
    extra=(Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_STUN, mechanic=_MECHANIC_STUN,
                  implicit_target_a=TARGET_UNIT_TARGET_ENEMY),),
)

# --- Hukku: the Volley and Shadow Bolt --------------------------------------------------------------------------------

volley_bar_224320 = _kick_bar(
    SPELL_VOLLEY_BAR, 'Shadow Bolt Volley', School.SHADOW, VOLLEY_CAST_MS, _ICON_SHADOW_BOLT,
    'Prepares a volley of shadow bolts.',
    f'{_D8}: Hukku\'s 3 s Volley bar every 12 s (KT-ST\'s VolleyBar through the kit BarLatch). Kickable: the kick '
    'stops the Volley (the bots\' InterruptEntry, priority 3); a Volley that lands is tag 1576.',
    at_enemy=False,
)

volley_224321 = resolve_copy(
    SPELL_VOLLEY, 'Shadow Bolt Volley', School.SHADOW, 'Shadow bolts strike everyone near the caster.',
    f'{_D8}: the landed Volley: 20% (heroic 40%) of the reference row on everyone within 60 yd, the tank row on the '
    'tank. A copy of the mod-boss-mechanics resolve spell (Shadow). V AT_SHADOW_BOLT_VOLLEY = Shadow Bolt Volley '
    '14887\'s SV 2318.',
    icon=_ICON_SHADOW_BOLT, visual=AT_SHADOW_BOLT_VOLLEY,
)

bolt_bar_224322 = _kick_bar(
    SPELL_BOLT_BAR, 'Shadow Bolt', School.SHADOW, BOLT_CAST_MS, _ICON_SHADOW_BOLT, 'Prepares a shadow bolt.',
    f'{_D8}: Hukku\'s 3 s Shadow Bolt bar at his tank every 6 s (first at 2 s). Kickable: the kick is the reward '
    '(the bots\' InterruptEntry, priority 1, below the Volley). V AT_SHADOW_BOLT_BAR = SV 4082, shadow hands.',
    at_enemy=True, visual=AT_SHADOW_BOLT_BAR,
)

bolt_224323 = _refflat_hit(
    SPELL_BOLT, 'Shadow Bolt', School.SHADOW, BOLT_HUNDREDTHS, _ICON_SHADOW_BOLT, 'A bolt of shadow.',
    f'{_D8}: the landed Shadow Bolt, cast (triggered) by Hukku at the bar\'s target: 8% (heroic 12%) of the tank row '
    'on the tank (tag 1579, live-only). Shadow. V AT_SHADOW_BOLT = Shadow Bolt 686\'s SV 64 (its missile at Speed '
    '20).',
    visual=AT_SHADOW_BOLT, speed=BOLT_SPEED,
)

# --- Mijan: Healing Wave, Renew and the ward's heal -------------------------------------------------------------------

wave_bar_224324 = _kick_bar(
    SPELL_WAVE_BAR, 'Healing Wave', School.NATURE, WAVE_CAST_MS, _ICON_HEALING_WAVE, 'Prepares a healing wave.',
    f'{_D8}: Mijan\'s 3 s Healing Wave bar on himself below half health, every 10 s. Kickable: the kick is the reward '
    '(the bots\' InterruptEntry, priority 2). V AT_HEALING_WAVE_BAR = SV 5781, nature hands.',
    at_enemy=False, visual=AT_HEALING_WAVE_BAR,
)

wave_224325 = _script_heal(
    SPELL_WAVE, 'Healing Wave', School.NATURE, _ICON_HEALING_WAVE, 'Heals the caster.',
    f'{_D8}: the landed Healing Wave: 5% of Mijan\'s maximum health (both difficulties), the base point the script '
    'computes (tag 1579, live-only). V AT_HEALING_WAVE = SV 2499, the restoration impact on Mijan.',
    visual=AT_HEALING_WAVE,
)

renew_224326 = spell(
    id=SPELL_RENEW, name='Renew', school=School.HOLY, dispel=_DISPEL_MAGIC, mechanic=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=40.0, duration_ms=RENEW_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_HEAL, base_points=0, die_sides=0,
                    amplitude=RENEW_TICK_MS, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_SCRIPT_EXACT)],
    spell_icon_id=_ICON_RENEW,
    notes=f'{_D8}: Mijan\'s Renew, his kept stock kit: every 20 s (first at 5 s) on the most hurt of himself and his '
          'guards below 90%: 1% of the target\'s maximum health every 3 s for 15 s, the base point the script '
          'computes (tag 1579, live-only). Magic (a purge takes it). V AT_RENEW = Renew 139\'s SV 280.',
    raw_overrides=kit_raw('Heals the target over time.', aura_text('Healing over time.'), instant=True,
                          SpellVisualID_1=AT_RENEW, AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_CANT_CRIT,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG),
)

ward_heal_224327 = _script_heal(
    SPELL_WARD_HEAL, 'Healing Ward', School.NATURE, _ICON_HEALING_WAVE, 'Heals the ward\'s master.',
    f'{_D8}: a Healing Ward 302213\'s tick on Mijan every 2 s: 3% of his maximum health, the base point the kit '
    'computes (KT-ST WardHeal). The ward (2,000 health for 30 s; heroic 5,000 until killed) is the bots\' kill '
    'target (priority 3, tag 1578). V AT_HEALING_WARD = Healing Ward 11899\'s SV 135.',
    visual=AT_HEALING_WARD,
)

# --- Hukku's Guardians ------------------------------------------------------------------------------------------------

lash_224328 = _refflat_hit(
    SPELL_LASH, 'Lash of Pain', School.SHADOW, LASH_HUNDREDTHS, _ICON_LASH, 'Lashes the target.',
    f'{_D8}: the Succubus\'s Lash of Pain on her target every 10 s (first at 4 s): 5% (heroic 8%) of the reference '
    'row, the tank row on the tank. Shadow. V AT_LASH = Lash of Pain 7814\'s SV 792.',
    visual=AT_LASH,
)

seduction_224329 = spell(
    id=SPELL_SEDUCTION, name='Seduction', school=School.SHADOW, dispel=_DISPEL_MAGIC, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=SEDUCTION_CAST_MS, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=30.0, duration_ms=SEDUCTION_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_STUN, mechanic=_MECHANIC_STUN,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_SEDUCTION,
    notes=f'{_D8}: the Succubus\'s Seduction every 25 s (first at 8 s) on a player who is not the tank (a lone tank '
          'may be picked): a 1.5 s cast (kickable), then 8 s stunned; any damage breaks it. Magic (a dispel takes '
          'it). V AT_SEDUCTION = Seduction 6358\'s SV 2576.',
    raw_overrides=kit_raw('Seduces the target.', aura_text('Seduced. Any damage breaks it.'),
                          SpellVisualID_1=AT_SEDUCTION, InterruptFlags=_INTERRUPT_FLAGS_STANDARD,
                          PreventionType=_PREVENTION_SILENCE,
                          DefenseType=_DEFENSE_MAGIC, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_TAKE_DAMAGE | _AURA_INTERRUPT_CHANGE_MAP),
)

firebolt_224330 = _refflat_hit(
    SPELL_FIREBOLT, 'Firebolt', School.FIRE, FIREBOLT_HUNDREDTHS, _ICON_FIREBOLT, 'Hurls a bolt of fire.',
    f'{_D8}: the Imp\'s Firebolt at its target every 3 s: a 2 s cast (kickable), 4% (heroic 6%) of the reference '
    'row, the tank row on the tank. Fire. V AT_FIREBOLT = Firebolt 3110\'s SV 67 (its missile at Speed 16).',
    cast_ms=FIREBOLT_CAST_MS, kickable=True, visual=AT_FIREBOLT, speed=FIREBOLT_SPEED,
)
