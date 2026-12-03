"""
T1 world bosses build WP-W2: Lord Kazzak (12397, map 0, the Blasted Lands)
(.agents/plans/world-bosses-t1-build/world-bosses-t1-build.HANDOFF.md s3.7.2, s3.5 rules 1-39 and the kick and dispel
table, s3.6, s3.10, s7 #7 A, #10 A, #11 A, #18 A, #24 A, #26 A, #27 A, s10 STAGE-G1 Q1; build spec
docs/dungeons/world-bosses-t1-rework.md "## Lord Kazzak", KZ1-KZ15, rulings 9, 26-44). WP-W2 owns this file (spells
215290-215369 and creatures 301315-301334 only; modules/mod-dungeon-bosses src/WorldBosses/KazzakLogic.h names the
same ids and holds every number; his texts, the creature_immunities row and the drop of his SmartAI are the W2 rev
rev_1796255881190112979.sql).

- 12397 Lord Kazzak: bound here (boss_lord_kazzak_rework, SmartAI off: AIName ''; the WS0 rev sets the same ScriptName
  first), and his immunity set 1975 (stock -346 plus GRIP, s7 #26 A: a Death Grip no longer drags him against the
  leash; inserted by the W2 rev, never an edit of the negative set). Health comes from the raid count at the pull (the
  C++ frame: 198,000 a player), so his HealthModifier only shows out of combat and stays stock. Level 63, his stock
  melee and loot table (L owns the loot).
- 301315 Harvested Soul and 301316 the death shade: the stock wisp CDI 1825 at 2.0 and 1.5 (s7 #24 A), 50,000 flat at
  the pull's test scale (the script sets it), passive (npc_kazzak_shade: the boss walks them in at 2.5 yd/s, the walk
  speed 1.0), not immune to stuns, roots or slows (ruling 42), creature type 10 (no polymorph, banish or shackle).
- 301317 Kazzak's Infernal: CDI 7029 (the Stratholme infernal, display scale 2.0), 100,000 flat, level 62 elite, the
  kit's stun immunity set 1972 (tauntable), npc_kazzak_infernal. Its melee is INFERNAL_DAMAGE_MODIFIER (a first guess,
  about 10% of the tank row a swing).
- 301318 the fel rift stalker: a kit helper on the invisible stalker CDI 11686 at 0.35 wearing the portal (SV 10491) and
  the fel flame ring (SV 90855); the script also summons it as the ground disc (CDI 90874 at 8 / 4.8, SetDisplayId).

Spells. Percent hits are the kit's spell_dungeon_refflat_damage (the percent in hundredths in the effect, RefFlatOn: the
60h row through BM's entry key) and ignore his modifiers; the area ones add spell_kazzak_fight_only (s3.5 rule 27: only
units already fighting him). Registry hits are resolve copies. Heals are flat. Shadow damage unless noted (Voidbound
raises it). The kick table: he is interrupt immune (stock); Void Bolt's 1.5 s bar must land (InterruptFlags 0).
Dispels: Twisted Reflection Magic (expected, first), Mark of Kazzak Curse (a reward, second); Brand, Scar, Voidbound
and Siphoned Soul cannot be dispelled.

  215290  Supreme Mode            KZ1 the Doom Clock on him, 4 min (SV 8349, the pocket-watch icon)
  215291  Shadow Bolt Volley      KZ1 at zero: 30% to everyone every second (SV 2318)
  215292  Shadow Bolt Volley      KZ3 15% to everyone every 8 s (SV 2318)
  215293  Twisted Reflection      KZ4 Magic, 45 s, procs on damage taken (SV 5922)
  215294  Twisted Reflection      KZ4 33,000 on him (SV 5921)
  215295  Mark of Kazzak          KZ5 Curse, 9 s, the mana drain (SV 561)
  215296  Mark of Kazzak          KZ5 50% on the others in 10 yd (resolve copy)
  215297  Brand of the Legion     KZ6 the bearer's glow, 10 s (SV 90613)
  215298  Brand of the Legion     KZ6 a share of the 200% split (script hit, SV 5679)
  215299  Legion's Scar           KZ7 1 s, x11 Brand damage (icon only)
  215300  Frenzy                  KZ8 +30% damage done, 10 s (SV 47)
  215301  Shadow Bolt Volley      KZ8 the Frenzy volley, 19.5% (SV 2318)
  215302  Void Bolt               KZ12 1.5 s cast, 60% of the tank row; a missed swap at most 75% (SV 758)
  215303  Voidbound               KZ12 +50% Shadow damage taken, 20 s (icon only)
  215304  Thunderclap             KZ13 15% within 20 yd, attack speed -30% 10 s, Nature (SV 145)
  215305  Soul Harvest            KZ11 the tear on a harvested player, 2 s (SV 12656)
  215306  Capture Soul            KZ2 95,000 on him (SV 5899)
  215307  Capture Soul            KZ2 a death: 47,500 on him (SV 5899)
  215308  Fel Rift                KZ9 the portal on the stalker (SV 10491)
  215309  Inferno                 KZ9 the meteor, 2.5 s before the landing (SV 4859)
  215310  Infernal Landing        KZ9 8 yd, 50% (resolve copy, Fire)
  215311  Immolation              KZ10 the flame ring on the infernal (SV 8313; S 19483 is SV 0, WRONG)
  215312  Immolation              KZ10 the zone's tick on ranged and healers (resolve copy, Fire)
  215313  Siphoned Soul           KZ14 the 15 min mark on release (dbc-tools lockout_mark)
  215314  Siphoned Soul           KZ14 -50% damage done, 30 s (SV 90854)
  215315  Mark of Kazzak          KZ5 the carrier's own 25% (SV 5919)
  215316  Immolation              KZ10 the burn on melee and tanks inside, 10% (Fire)
  215317  Fel Rift                KZ9 the fel flame ring under the portal (SV 90855)
  215318  Capture Soul            KZ2 the soul's streak to him (SV 9253)
  215319  Soul Release            KZ11 the shade's flash as it reaches him (SV 4490)
  215320-215369 spare.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR0_DO_NOT_LOG,
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ATTR3_ALWAYS_HIT,
    IMMUNITY_BOSS_STUN,
    TARGET_SRC_CASTER,
    TARGET_UNIT_SRC_AREA_ENEMY,
    TARGET_UNIT_TARGET_ENEMY,
    self_visual,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, procs_on, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    LORD_KAZZAK,
    SCRIPT_KAZZAK,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    boss_columns,
    kit_creature,
    kit_helper,
    kit_raw,
    lockout_mark,
    resolve_copy,
)
from ._visuals import (
    DISPLAY_INFERNAL,
    DISPLAY_RIFT_STALKER,
    DISPLAY_SHADE,
    KZ_BRAND_BURST,
    KZ_BRAND_RING,
    KZ_CAPTURE_HEAL,
    KZ_CAPTURE_STREAK,
    KZ_CLOCK,
    KZ_CLOCK_ICON,
    KZ_FRENZY,
    KZ_HARVEST_TEAR,
    KZ_IMMOLATION,
    KZ_INFERNO,
    KZ_MARK_BURST,
    KZ_MARK_FUSE,
    KZ_RIFT,
    KZ_RIFT_GROUND,
    KZ_SHADE_ARRIVE,
    KZ_SIPHONED,
    KZ_THUNDERCLAP,
    KZ_TWISTED,
    KZ_TWISTED_END,
    KZ_VOID_BOLT,
    KZ_VOLLEY,
    RIFT_SCALE,
)

_W2 = 'T1 world bosses build WP-W2 (Lord Kazzak)'

# --- constants (KazzakLogic.h; lib/test_world_bosses_t1_kazzak.py pins each against the header) ----------------------

HARVESTED_SOUL = 301315             # KazzakLogic.h NPC_HARVESTED_SOUL
DEATH_SHADE = 301316                # NPC_DEATH_SHADE
KAZZAK_INFERNAL = 301317            # NPC_KAZZAK_INFERNAL
FEL_RIFT = 301318                   # NPC_FEL_RIFT

# s7 #26 A: the stock set -346 plus GRIP (mechanic 6, bit 1 << 6), a new positive id (the W2 rev inserts it).
IMMUNITY_KAZZAK = 1975
IMMUNITY_KAZZAK_MECHANICS = 1301708534     # -346's 1301708470 | 64 (the test pins the sum)

FACTION_KAZZAK = 90                 # his own (the Blasted Lands demons): his units never fight his neighbors
TYPE_DEMON = 3
TYPE_NOT_SPECIFIED = 10

CLOCK_MS = 240000                   # Tune::kClockMs
CLOCK_VOLLEY_PCT = 3000             # hundredths: Tune::kClockVolleyPct 30
VOLLEY_PCT = 1500                   # Tune::kVolleyPct 15
FRENZY_VOLLEY_PCT = 1950            # Tune::kFrenzyVolleyPct 19.5
VOLLEY_RANGE_YD = 100.0             # Tune::kVolleyRangeYd
VOLLEY_MISSILE_SPEED = 40.0         # Tune::kVolleyMissileSpeed
TWISTED_MS = 45000                  # Tune::kTwistedMs
TWISTED_HEAL = 33000                # Tune::kTwistedHeal
MARK_AURA_MS = 9000                 # Tune::kMarkAuraMs (the 8 s fuse + 1 s, rule 37)
MARK_CARRIER_PCT = 2500             # Tune::kMarkCarrierPct 25
BRAND_AURA_MS = 10000               # Tune::kBrandAuraMs
SCAR_MS = 1000                      # Tune::kScarMs
FRENZY_MS = 10000                   # Tune::kFrenzyMs
FRENZY_DAMAGE_PCT = 30              # Tune::kFrenzyDamagePct
VOID_BOLT_CAST_MS = 1500            # Tune::kVoidBoltCastMs
VOID_BOLT_TANK_PCT = 6000           # Tune::kVoidBoltTankPct 60 (RefFlatOn takes the tank row on the tank)
VOIDBOUND_MS = 20000                # Tune::kVoidboundMs
VOIDBOUND_TAKEN_PCT = 50            # Tune::kVoidboundTakenPct
MISSED_SWAP_CAP_PCT = 75            # Tune::kMissedSwapCapPct (design batch 9 A)
THUNDERCLAP_PCT = 1500              # Tune::kThunderclapPct 15
THUNDERCLAP_YD = 20.0               # Tune::kThunderclapYd
THUNDERCLAP_SLOW_PCT = 30           # Tune::kThunderclapSlowPct
THUNDERCLAP_SLOW_MS = 10000         # Tune::kThunderclapSlowMs
HARVEST_LOOK_MS = 2000
CAPTURE_SOUL_HEAL = 95000           # Tune::kCaptureSoulHeal
DEATH_SOUL_HEAL = 47500             # Tune::kDeathSoulHeal
IMMOLATION_PCT = 1000               # Tune::kImmolationPct 10
SIPHONED_MS = 30000                 # Tune::kSiphonedMs
SIPHONED_DONE_PCT = 50              # Tune::kSiphonedDonePct

SHADE_HEALTH = 50000                # Tune::kShadeHealth (the script sets it; the template is the GM spawn's)
INFERNAL_HEALTH = 100000            # Tune::kInfernalHealth
SHADE_SCALE = 2.0                   # Tune::kShadeScale (V SHADE_SCALE)
DEATH_SHADE_SCALE = 1.5             # Tune::kDeathShadeScale (V DEATH_SHADE_SCALE)
# Level 60 / 62 warrior base health (creature_classlevelstats basehp0 3,052 / 3,237): the template's out-of-combat
# health only.
SHADE_HEALTH_MODIFIER = round(SHADE_HEALTH / 3052, 2)
INFERNAL_HEALTH_MODIFIER = round(INFERNAL_HEALTH / 3237, 2)
# Designer question (report Q4): the infernal's melee. Level 62 warrior base damage 35.24 x 10 plus attack power: about
# 400-600 a swing before armor, about 10% of the tank row.
INFERNAL_DAMAGE_MODIFIER = 10.0

_DISPEL_MAGIC = 1
_DISPEL_CURSE = 2
_SCHOOL_MASK_SHADOW = 32
_SCHOOL_MASK_ALL = 127
_AURA_PERIODIC_MANA_LEECH = 64      # SPELL_AURA_PERIODIC_MANA_LEECH (the stock Mark 21056's)
_POWER_MANA = 0
_DEFENSE_MAGIC = 1
_FLAGS_EXTRA_NO_XP = 0x40
# Twisted Reflection's proc (the stock 21063's ProcTypeMask): taken melee and ranged auto attacks, taken melee, ranged,
# none and magic class spells (negative), taken periodic damage. Damage spells only, and triggered spells too (every hit
# of his is a triggered cast: PROC_ATTR_TRIGGERED_CAN_PROC, custom-spells.md). No SpellPhaseMask: these are TAKEN
# flags, outside REQ_SPELL_PHASE_PROC_FLAG_MASK, so a phase is never read and SpellMgr logs a boot ERROR for one
# (R-1 SIM m-7).
_TWISTED_PROC_FLAGS = 664232
_PROC_SPELL_TYPE_DAMAGE = 1
_PROC_ATTR_TRIGGERED_CAN_PROC = 2

_SCRIPT_REFFLAT = ('World bosses W2: a percent of the reference row (the kit\'s spell_dungeon_refflat_damage, '
                   'DungeonKit::RefFlatOn from the percent in hundredths)')
_SCRIPT_SHARE = ('World bosses W2: a Brand share set by the script (CastCustomSpell base point 0, '
                 'DungeonKit::SplitShares)')
_SCRIPT_EXACT = 'World bosses W2: a flat heal, never scaled'
_SCRIPT_TAKEN = 'World bosses W2: a flat damage-taken or damage-done percent, not a damage or heal value'

# Stock icons (Spell.dbc SpellIconID of the named spell).
_ICON_VOLLEY = 213                  # Shadow Bolt Volley 30354
_ICON_TWISTED = 1479                # Twisted Reflection 21063
_ICON_MARK = 207                    # Mark of Kazzak 21056
_ICON_VOID_BOLT = 113               # Void Bolt 21066
_ICON_THUNDERCLAP = 199             # Thunderclap 36706
_ICON_FRENZY = 169                  # Frenzy 32964
_ICON_CAPTURE_SOUL = 9              # Capture Soul 21054
_ICON_INFERNO = 460                 # Inferno 1122, Immolation 19483
_ICON_RIFT = 1481                   # Boss Fel Portal State 46907
_ICON_DRAIN_SOUL = 113              # Drain Soul 1120
_ICON_SCAR = 232                    # Unstable Affliction 31117 (a shadow wound)

_RAW_HIT = dict(
    AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION | ATTR1_NO_THREAT,
    AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT,
    AttributesEx3=ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
    DefenseType=_DEFENSE_MAGIC,
    InterruptFlags=0,
    PreventionType=0,
)

# --- the creatures ---------------------------------------------------------------------------------------------------

lord_kazzak_12397 = creature_template_columns(LORD_KAZZAK, **boss_columns(SCRIPT_KAZZAK, immunities=IMMUNITY_KAZZAK))

_KZ_CREATURE = kit_creature(faction=FACTION_KAZZAK, type=TYPE_NOT_SPECIFIED)


def _shade(entry: int, name: str, scale: float) -> dict:
    row = creature_template(
        entry, name, **{**_KZ_CREATURE, 'minlevel': 60, 'maxlevel': 60, 'rank': 1, 'unit_class': 1,
                        'HealthModifier': SHADE_HEALTH_MODIFIER, 'DamageModifier': 0.0, 'speed_walk': 1.0,
                        'speed_run': 1.0, 'detection_range': 0.0, 'flags_extra': _FLAGS_EXTRA_NO_XP,
                        'ScriptName': 'npc_kazzak_shade'},
    )
    creature_model(entry, display_id=DISPLAY_SHADE, scale=scale)
    return row


harvested_soul_301315 = _shade(HARVESTED_SOUL, 'Harvested Soul', SHADE_SCALE)
death_shade_301316 = _shade(DEATH_SHADE, 'Lingering Soul', DEATH_SHADE_SCALE)

kazzak_infernal_301317 = creature_template(
    KAZZAK_INFERNAL, "Kazzak's Infernal",
    **{**_KZ_CREATURE, 'type': TYPE_DEMON, 'minlevel': 62, 'maxlevel': 62, 'rank': 1, 'unit_class': 1,
       'HealthModifier': INFERNAL_HEALTH_MODIFIER, 'DamageModifier': INFERNAL_DAMAGE_MODIFIER,
       'CreatureImmunitiesId': IMMUNITY_BOSS_STUN, 'flags_extra': _FLAGS_EXTRA_NO_XP,
       'ScriptName': 'npc_kazzak_infernal'},
)
creature_model(KAZZAK_INFERNAL, display_id=DISPLAY_INFERNAL)

fel_rift_301318 = creature_template(
    FEL_RIFT, 'Fel Rift', **{**kit_helper(_KZ_CREATURE), 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1},
)
creature_model(FEL_RIFT, display_id=DISPLAY_RIFT_STALKER, scale=RIFT_SCALE)


# --- builders --------------------------------------------------------------------------------------------------------

def _refflat_area(spell_id: int, name: str, school: School, hundredths: int, radius: float, visual: int, icon: int,
                  desc: str, notes: str, *, speed: float = 0.0, more_effects: tuple[Effect, ...] = (),
                  duration_ms: int = 0, aura_desc: str = ''):
    """A pulse of his on everyone fighting him within `radius` (cast on himself, triggered): the kit's percent spell
    (hundredths in the effect) plus the fight filter (s3.5 rule 27)."""
    raw = kit_raw(desc, aura_desc, instant=True, SpellVisualID_1=visual, **_RAW_HIT)
    if speed:
        raw['Speed'] = speed
    s = spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=hundredths - 1, die_sides=1,
                        implicit_target_a=TARGET_SRC_CASTER, implicit_target_b=TARGET_UNIT_SRC_AREA_ENEMY,
                        radius_yards=radius, potency_excluded=_SCRIPT_REFFLAT), *more_effects],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )
    scripted_by(s, 'spell_dungeon_refflat_damage', 'spell_kazzak_fight_only')
    return s


def _refflat_hit(spell_id: int, name: str, school: School, hundredths: int, visual: int, icon: int, desc: str,
                 notes: str, *, cast_ms: int = 0, target: int = TARGET_UNIT_TARGET_ANY):
    """One hit at a percent of the reference row on one target (the kit's spell_dungeon_refflat_damage)."""
    raw = kit_raw(desc, instant=not cast_ms, SpellVisualID_1=visual, **_RAW_HIT)
    s = spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=hundredths - 1, die_sides=1,
                        implicit_target_a=target, potency_excluded=_SCRIPT_REFFLAT)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )
    scripted_by(s, 'spell_dungeon_refflat_damage')
    return s


def _heal(spell_id: int, name: str, amount: int, visual: int, desc: str, notes: str):
    """A flat heal he casts on himself (triggered); ignores his modifiers, a healing reduction on him cuts it."""
    return spell(
        id=spell_id, name=name, school=School.SHADOW, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
        effects=[Effect(type=EffectType.HEAL, base_points=amount, die_sides=0, implicit_target_a=TARGET_UNIT_CASTER,
                        potency_excluded=_SCRIPT_EXACT)],
        spell_icon_id=_ICON_CAPTURE_SOUL, notes=notes,
        raw_overrides=kit_raw(desc, instant=True, SpellVisualID_1=visual, InterruptFlags=0, PreventionType=0,
                              AttributesEx=ATTR1_NO_THREAT, AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _state(spell_id: int, name: str, visual: int, icon: int, notes: str, *, school: School = School.SHADOW):
    """A look a unit wears on itself until it goes (DUMMY, no end, not shown, not purgeable)."""
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0,
        attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _mark_debuff(spell_id: int, name: str, duration_ms: int, visual: int, icon: int, desc: str, aura_desc: str,
                 notes: str):
    """A marker debuff (DUMMY) that cannot be dispelled, purged or stripped by a bubble (s3.5 rule 25)."""
    raw = kit_raw(desc, aura_desc, CastingTimeIndex=1, AttributesEx=ATTR1_NO_THREAT,
                  AttributesEx4=ATTR4_NO_CAST_LOG)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=School.SHADOW, dispel=0, mechanic=0,
        attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


# --- KZ1 the Doom Clock ----------------------------------------------------------------------------------------------

supreme_mode_215290 = spell(
    id=215290, name='Supreme Mode', school=School.SHADOW, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=CLOCK_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=KZ_CLOCK_ICON,
    notes=f'{_W2}, KZ1: the Doom Clock, a visible countdown buff on him from the pull (ruling 9: a hard 4 min). The '
          'script keeps its time left equal to the clock every second and on every bite (a soul 10 s, a failed mark '
          '5 s); at zero it goes and he casts 215291 every second. Not purgeable. Look: Power of the Legion 35596\'s '
          'fel base SV 8349, the pocket-watch icon 1784 (V K1).',
    raw_overrides=kit_raw('The Legion\'s patience runs out.', 'When the clock runs out, Lord Kazzak unleashes a '
                          'Shadow Bolt Volley every second.', instant=True, SpellVisualID_1=KZ_CLOCK,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

clock_volley_215291 = _refflat_area(
    215291, 'Shadow Bolt Volley', School.SHADOW, CLOCK_VOLLEY_PCT, VOLLEY_RANGE_YD, KZ_VOLLEY, _ICON_VOLLEY,
    'Shadow bolts strike everyone fighting Lord Kazzak.',
    f'{_W2}, KZ1: the clock at zero: 30% of the reference row (the tank row on the tank) to everyone fighting him '
    'within 100 yd, every second until the fight ends (the wipe). Shadow Bolt Volley 30354\'s SV 2318.',
    speed=VOLLEY_MISSILE_SPEED,
)

# --- KZ3 / KZ8 the volleys -------------------------------------------------------------------------------------------

shadow_bolt_volley_215292 = _refflat_area(
    215292, 'Shadow Bolt Volley', School.SHADOW, VOLLEY_PCT, VOLLEY_RANGE_YD, KZ_VOLLEY, _ICON_VOLLEY,
    'Shadow bolts strike everyone fighting Lord Kazzak.',
    f'{_W2}, KZ3: 15% of the reference row (the tank row on the tank) to everyone fighting him within 100 yd, every '
    '8 s from 8 s; every second volley is followed 1.5 s later (the bolts land: 40 yd/s) by Twisted Reflection. A '
    'copy of 30354 (shared with Doom Lord Kazzak 18728: never edited, s7 #7 A), its SV 2318.',
    speed=VOLLEY_MISSILE_SPEED,
)

frenzy_volley_215301 = _refflat_area(
    215301, 'Shadow Bolt Volley', School.SHADOW, FRENZY_VOLLEY_PCT, VOLLEY_RANGE_YD, KZ_VOLLEY, _ICON_VOLLEY,
    'Shadow bolts strike everyone fighting Lord Kazzak.',
    f'{_W2}, KZ8: the volley under Frenzy, every 2 s (five a Frenzy; s7 #27 A: the KZ3 volley under +30%): 19.5% '
    '(15% x 1.3; his script hits ignore his modifiers, so the percent carries Frenzy). A beat volley on the same '
    'second merges into it. SV 2318.',
    speed=VOLLEY_MISSILE_SPEED,
)

frenzy_215300 = spell(
    id=215300, name='Frenzy', school=School.SHADOW, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=FRENZY_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE,
                    base_points=FRENZY_DAMAGE_PCT, die_sides=0, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_SCRIPT_TAKEN)],
    spell_icon_id=_ICON_FRENZY,
    notes=f'{_W2}, KZ8: at 1:00, 2:00 and 3:00 (ruling 38: every minute): +30% damage done for 10 s (his melee); the '
          'script casts the Frenzy volley 215301 every 2 s and plants the fel rifts. A copy of 32964 (shared with Doom '
          'Lord Kazzak 18728) without its periodic trigger. Not purgeable. SV 47.',
    raw_overrides=kit_raw('Lord Kazzak goes into a frenzy.', 'Damage done increased by $s1%.', instant=True,
                          SpellVisualID_1=KZ_FRENZY, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- KZ4 Twisted Reflection ------------------------------------------------------------------------------------------

twisted_reflection_215293 = spell(
    id=215293, name='Twisted Reflection', school=School.SHADOW, dispel=_DISPEL_MAGIC, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=TWISTED_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_TWISTED,
    notes=f'{_W2}, KZ4: after every second volley, 1 per 5 players, never a tank (s7 #27 A), players with no wave '
          'job first (design batch 7 A: no Mark of Kazzak, no Brand, not in a live Brand\'s share; a busy player only '
          'when nobody else is left, logged): Magic, 45 s; every hit above 0 after absorbs on the bearer heals HIM '
          '33,000 (215294; spell_kazzak_twisted_reflection, the SPEC: the stock 21063 healed the damage dealer). The '
          'expected dispel, first on the bots\' list. A copy of 21063 (shared with Doom Lord Kazzak 18728), its SV '
          '5922.',
    raw_overrides=kit_raw('Damage taken heals Lord Kazzak.', 'Damage you take heals Lord Kazzak.', CastingTimeIndex=1,
                          SpellVisualID_1=KZ_TWISTED, ProcTypeMask=_TWISTED_PROC_FLAGS, ProcChance=100,
                          AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION | ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)
scripted_by(twisted_reflection_215293, 'spell_kazzak_twisted_reflection')
procs_on(twisted_reflection_215293, proc_flags=_TWISTED_PROC_FLAGS, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         attributes_mask=_PROC_ATTR_TRIGGERED_CAN_PROC, chance=100.0)

twisted_heal_215294 = _heal(
    215294, 'Twisted Reflection', TWISTED_HEAL, KZ_TWISTED_END, 'Lord Kazzak feeds on the reflection.',
    f'{_W2}, KZ4: 33,000 on him for each hit on a Twisted Reflection bearer (ruling 30: stock 25,000 x 4/3). A plain '
    'heal (design batch 11 A: Mortal Strike style healing reduction on him cuts it). A copy of 21064 (shared), its SV '
    '5921.',
)

# --- KZ5 Mark of Kazzak ----------------------------------------------------------------------------------------------

mark_of_kazzak_215295 = spell(
    id=215295, name='Mark of Kazzak', school=School.SHADOW, dispel=_DISPEL_CURSE, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=MARK_AURA_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=_AURA_PERIODIC_MANA_LEECH, base_points=0, die_sides=0,
                    amplitude=1000, misc_value=_POWER_MANA, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded='World bosses W2: the drain is 5% of the carrier\'s max mana, set by the script')],
    spell_icon_id=_ICON_MARK,
    notes=f'{_W2}, KZ5: from 0:10 every 20 s, 1 per 5 players, never a tank (ruling 34, design batch 8 A): a Curse '
          'with an 8 s fuse (the aura lasts 9 s, rule 37: the burst is the registry RunOut\'s resolve). A mana drain '
          'of 5% of max mana a second (flavor, the script\'s base point). At 8 s: the carrier 25% (215315), the others '
          'within 10 yd 50% (215296) and 5 s off the clock. A removed curse cancels the burst '
          '(spell_kazzak_mark_of_kazzak; a reward, second on the bots\' dispel list). A copy of 21056, its SV 561.',
    raw_overrides=kit_raw('Run from your allies before it bursts.', 'Drains $s1 mana every second. Bursts in 8 sec, '
                          'striking allies within 10 yards.', CastingTimeIndex=1, SpellVisualID_1=KZ_MARK_FUSE,
                          AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION | ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)
scripted_by(mark_of_kazzak_215295, 'spell_kazzak_mark_of_kazzak')

mark_burst_215296 = resolve_copy(
    215296, 'Mark of Kazzak', School.SHADOW, 'The mark bursts.',
    f'{_W2}, KZ5: the burst on everyone else within 10 yd of the carrier at the 8 s resolve (the registry RunOut, tag '
    '50): 50% of the reference row, the tank row on the tank, no Weakened. A copy of the resolve spell (Shadow).',
    icon=_ICON_MARK,
)

mark_carrier_burst_215315 = _refflat_hit(
    215315, 'Mark of Kazzak', School.SHADOW, MARK_CARRIER_PCT, KZ_MARK_BURST, _ICON_MARK, 'The mark bursts.',
    f'{_W2}, KZ5: the carrier\'s own 25% at the burst (ruling 34). Mark of Kazzak 21058\'s SV 5919 (the dome on the '
    'carrier; V K3 RISKY: a blue arcane dome, alternate SV 1463).',
)

# --- KZ6 / KZ7 Brand of the Legion, Legion's Scar --------------------------------------------------------------------

brand_215297 = _mark_debuff(
    215297, 'Brand of the Legion', BRAND_AURA_MS, KZ_BRAND_RING, _ICON_MARK, 'Allies must share the blow.',
    'Bursts in 8 sec for heavy Shadow damage split among everyone within 8 yards.',
    f'{_W2}, KZ6: with the Marks, 1 per 10 players, tanks included (ruling 35), the bearers drawn apart where the raid '
    'allows: the glow (the fuse) under the bearer; the registry Soak (8 yd, three others besides the bearer, '
    'exclusive claims, ineligible bots keep out; tag 51) bursts at 8 s, the next Brand 0.3 s later; a dead or released '
    'bearer\'s Brand fizzles (no shares, no bite). No Brand lets a bearer in (eligibility). The shipped Odyn rune ring '
    'SV 90613 (V K6).',
)

brand_burst_215298 = spell(
    id=215298, name='Brand of the Legion', school=School.SHADOW, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_SCRIPT_SHARE)],
    spell_icon_id=_ICON_MARK,
    notes=f'{_W2}, KZ6: one share of the burst: 200% of the reference row split evenly among everyone fighting him '
          'within 8 yd of the bearer, the bearer included (2: 100% each; 4: 50%), x11 on a player with Legion\'s Scar '
          '(ruling 40: a second Brand within 1 s kills); fewer than four inside: 5 s off the clock. The script sets '
          'the share. Living Bomb Explosion\'s SV 5679 (V K7).',
    raw_overrides=kit_raw('The brand bursts.', instant=True, SpellVisualID_1=KZ_BRAND_BURST, **_RAW_HIT),
)

legions_scar_215299 = _mark_debuff(
    215299, 'Legion\'s Scar', SCAR_MS, 0, _ICON_SCAR, 'Brand of the Legion scars you.',
    'Brand of the Legion damage taken increased by 1000%.',
    f'{_W2}, KZ7: 1 s on every sharer of a Brand (ruling 40): the script multiplies a later Brand share on a Scarred '
    'player by eleven (Brand damage only, so a volley or a Void Bolt in the same second never kills by accident). An '
    'icon only (V K7).',
)

# --- KZ12 Void Bolt, Voidbound ---------------------------------------------------------------------------------------

void_bolt_215302 = _refflat_hit(
    215302, 'Void Bolt', School.SHADOW, VOID_BOLT_TANK_PCT, KZ_VOID_BOLT, _ICON_VOID_BOLT,
    'A bolt of void energy strikes the target.',
    f'{_W2}, KZ12: every 16 s a 1.5 s cast on his current tank: 60% of the tank row (RefFlatOn), then Voidbound '
    '(215303, the script). On a tank still Voidbound (a missed swap, 60% x 1.5) the hit is capped at 75% of the '
    'tank\'s max health (design batch 9 A; spell_kazzak_void_bolt). The bar must land: InterruptFlags 0 (he is '
    'interrupt immune anyway). The stock 50% slow is gone. A copy of 21066, its SV 758.',
    cast_ms=VOID_BOLT_CAST_MS, target=TARGET_UNIT_TARGET_ENEMY,
)
scripted_by(void_bolt_215302, 'spell_kazzak_void_bolt')

voidbound_215303 = spell(
    id=215303, name='Voidbound', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=VOIDBOUND_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                    base_points=VOIDBOUND_TAKEN_PCT, die_sides=0, misc_value=_SCHOOL_MASK_SHADOW,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_SCRIPT_TAKEN)],
    spell_icon_id=_ICON_VOID_BOLT,
    notes=f'{_W2}, KZ12: on the tank a Void Bolt hits: +50% Shadow damage taken for 20 s, so the other tank takes the '
          'next bolt (L27; the bots\' one-stack taunt swap). Not dispellable, NO_IMMUNITIES (rule 25). An icon only '
          '(V K17).',
    raw_overrides=kit_raw('Shadow damage taken increased.', 'Shadow damage taken increased by $s1%. Void Bolt strikes '
                          f'for at most {MISSED_SWAP_CAP_PCT}% of your maximum health.', CastingTimeIndex=1,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- KZ13 Thunderclap ------------------------------------------------------------------------------------------------

thunderclap_215304 = _refflat_area(
    215304, 'Thunderclap', School.NATURE, THUNDERCLAP_PCT, THUNDERCLAP_YD, KZ_THUNDERCLAP, _ICON_THUNDERCLAP,
    'Lord Kazzak strikes the ground, slowing the attacks of everyone nearby.',
    f'{_W2}, KZ13: every 10 to 14 s: 15% of the reference row to everyone fighting him within 20 yd and their attack '
    'speed -30% for 10 s (ruling 39: not Magic, never a dispel). A copy of 36706 (shared with Doom Lord Kazzak 18728) '
    'without its 60% move slow, its SV 145.',
    more_effects=(Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_MELEE_HASTE,
                         base_points=-THUNDERCLAP_SLOW_PCT, die_sides=0, implicit_target_a=TARGET_SRC_CASTER,
                         implicit_target_b=TARGET_UNIT_SRC_AREA_ENEMY, radius_yards=THUNDERCLAP_YD,
                         potency_excluded=_SCRIPT_TAKEN),),
    duration_ms=THUNDERCLAP_SLOW_MS, aura_desc='Attack speed reduced by $s2%.',
)

# --- KZ11 / KZ2 Soul Harvest, Capture Soul ---------------------------------------------------------------------------

soul_harvest_215305 = _mark_debuff(
    215305, 'Soul Harvest', HARVEST_LOOK_MS, KZ_HARVEST_TEAR, _ICON_DRAIN_SOUL, 'Lord Kazzak tears your soul out.',
    'Your soul walks toward Lord Kazzak. Kill it before it reaches him.',
    f'{_W2}, KZ11: the tear\'s look on each harvested player (1 per 5 players, tanks included) at 0:30, 1:30, 2:30, '
    'beside the shade it leaves 30 yd out; the player is unharmed. Drain Soul\'s SV 12656 (V K9, the soul funnel).',
)

capture_soul_215306 = _heal(
    215306, 'Capture Soul', CAPTURE_SOUL_HEAL, KZ_CAPTURE_HEAL, 'Lord Kazzak consumes a soul.',
    f'{_W2}, KZ2: a shade that reaches him: 95,000 on him (ruling 30: stock 70,000 x 4/3) and 10 s off the clock. A '
    'plain heal (design batch 11 A: healing reduction on him cuts it). A copy of 21054, its SV 5899.',
)

death_soul_215307 = _heal(
    215307, 'Capture Soul', DEATH_SOUL_HEAL, KZ_CAPTURE_HEAL, 'Lord Kazzak feeds on the fallen.',
    f'{_W2}, KZ2 (ruling 43): a player of the fight dies within 50 yd: half a soul, 47,500 on him at once, and a death '
    'shade where they fell (a full soul if it arrives). SV 5899.',
)

soul_streak_215318 = spell(
    id=215318, name='Capture Soul', school=School.SHADOW, attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG,
    dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
    range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_CAPTURE_SOUL,
    notes=f'{_W2}, KZ2: the arriving shade\'s streak into him (cast by the shade on him, triggered). Akama Soul '
          'Retrieve 40854\'s SV 9253 (the purple soul missiles; V K5). Look only.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=KZ_CAPTURE_STREAK, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

soul_release_215319 = self_visual(
    215319, 'Soul Release', KZ_SHADE_ARRIVE,
    f'{_W2}, KZ11: the shade\'s flash as it reaches him (cast by the shade on itself, triggered). SV 4490 (V K11). '
    'Look only.',
    icon=_ICON_CAPTURE_SOUL, school=School.SHADOW,
)

# --- KZ9 / KZ10 the fel rifts and the infernal -----------------------------------------------------------------------

fel_rift_215308 = _state(
    215308, 'Fel Rift', KZ_RIFT, _ICON_RIFT,
    f'{_W2}, KZ9: the portal on the rift stalker 301318 (creature scale 0.35) from the rift to the landing. Boss Fel '
    'Portal State 46907\'s SV 10491 (V K12). Look only.',
)

fel_rift_ground_215317 = _state(
    215317, 'Fel Rift', KZ_RIFT_GROUND, _ICON_RIFT,
    f'{_W2}, KZ9: the fel flame ring on the ground under the portal (the same stalker). V\'s minted SV 90855 '
    '(Fel_FlameCircleEffect at a tuned scale). Look only.',
)

inferno_215309 = self_visual(
    215309, 'Inferno', KZ_INFERNO,
    f'{_W2}, KZ9: the meteor, cast by the rift stalker on itself 2.5 s before the landing (V K13). Inferno 1122\'s SV '
    '4859 (alternate: the minted visual-only copy 90857). Look only: the registry circle owns the hit.',
    icon=_ICON_INFERNO, school=School.FIRE,
)

infernal_landing_215310 = resolve_copy(
    215310, 'Infernal Landing', School.FIRE, 'An infernal crashes down.',
    f'{_W2}, KZ9: 5 s after each rift (1 per 10 players, 25 yd out on a ground bearing) an infernal lands: Circle '
    '8 yd, 50% of the reference row, the tank row on the tank, no Weakened (50% is its own penalty; registry tag 52). '
    'A copy of the resolve spell (Fire).',
    icon=_ICON_INFERNO,
)

immolation_215311 = _state(
    215311, 'Immolation', KZ_IMMOLATION, _ICON_INFERNO,
    f'{_W2}, KZ10: the flame ring on the infernal for its life. Flame Patch Periodic 35380\'s SV 8313 (V K15: '
    'Immolation 19483 has SpellVisual 0, WRONG, never wired); the infernal model burns by itself. Look only.',
    school=School.FIRE,
)

immolation_zone_215312 = resolve_copy(
    215312, 'Immolation', School.FIRE, 'The infernal burns everything near it.',
    f'{_W2}, KZ10: the registry zone on each infernal (8 yd, every 2 s, for its life; tag 53) takes the ranged and the '
    'healers (s7 #11 A: they keep out): 10% of the reference row, no Weakened. A copy of the resolve spell (Fire).',
    icon=_ICON_INFERNO,
)

immolation_burn_215316 = _refflat_hit(
    215316, 'Immolation', School.FIRE, IMMOLATION_PCT, 0, _ICON_INFERNO, 'The infernal burns everything near it.',
    f'{_W2}, KZ10: every 2 s the infernal burns the melee and the tanks within 8 yd (whom its zone does not take): 10% '
    'of the reference row, the tank row on the tank (s7 #11 A: they stand in it and are healed). Cast by the '
    'infernal, triggered.',
)

# --- KZ14 Siphoned Soul ----------------------------------------------------------------------------------------------

siphoned_soul_mark_215313 = lockout_mark(
    215313, 'Siphoned Soul', 'Lord Kazzak holds a piece of your soul.',
    'Returning to Lord Kazzak while he fights siphons your strength.',
    f'{_W2}, KZ14 (rulings 28, 37): the 15 min mark the frame puts on a player who died in the fight when they release '
    '(a battle resurrection escapes it); coming back within 50 yd while he fights swaps it for 215314. Cleared when '
    'his fight ends (s7 #4 A).',
    icon=_ICON_DRAIN_SOUL, school=School.SHADOW,
)

siphoned_soul_215314 = spell(
    id=215314, name='Siphoned Soul', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=SIPHONED_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE,
                    base_points=-SIPHONED_DONE_PCT, die_sides=0, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_SCRIPT_TAKEN)],
    spell_icon_id=_ICON_DRAIN_SOUL,
    notes=f'{_W2}, KZ14 (ruling 28): the graveyard lockout\'s effect: damage done -50% for 30 s (the frame applies it '
          'and takes the mark). Not dispellable, NO_IMMUNITIES (rule 25). V\'s minted SV 90854 (a state-only soul '
          'funnel, magenta).',
    raw_overrides=kit_raw('Lord Kazzak siphons your strength.', 'Damage done reduced by $s1%.', CastingTimeIndex=1,
                          SpellVisualID_1=KZ_SIPHONED, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)
