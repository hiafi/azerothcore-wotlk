"""
Dire Maul build WP-D15: King Gordok (11501) with Cho'Rush the Observer (14324), "The Tag Team", normal and heroic
(.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md s3.5 D15 digest, s3.6, s3.7, s3.8; build spec
docs/dungeons/dire-maul-3-north.md "King Gordok", KG1-KG13, HM2-HM5, HM9; hub rulings 92-111). WP-D15 owns this file:
its spells sit in kSpellsGordok 218270-218339 (modules/mod-dungeon-bosses src/DireMaul/DireMaulRework.h);
GordokLogic.h names the same ids (lib/test_dire_maul_gordok.py pins both sides). The hard mode Da Court (D15H) is
gordok_hard_mode.py with its own slice 218340-218459 and creatures 301735 and up.

- 11501 King Gordok: boss_king_gordok_rework (boss_columns: SmartAI off, this WP's rev drops his nine SmartAI rows;
  HealthModifier for 220,000 on the level 62 elite base 3,237; heroic 350,000 is WP-H's; the hard mode's 460,000 the
  script's; his stock immunity set -251 kept). DamageModifier stays the stock 6 (his melee; Bloodlust and the anger
  raise it).
- 14324 Cho'Rush the Observer: npc_dm_chorush_the_observer (SmartAI off, this WP's rev drops his rows and three action
  lists; HealthModifier for 40,000 on the level 60 elite base 2,442, class 2; heroic 65,000 is WP-H's; the script sets
  both too). Never killed: at zero he is knocked out 15 s (KG13). Both assist flags, no INSTANCE_BIND (he never dies).
- 301730 Lightning Totem: the combat add of KG5 (3,000; heroic 5,000 by the script and WP-H's extra), ogre faction 45,
  the Windfury totem look; npc_dm_gordok_lightning_totem (rooted, passive, zaps by the boss script).
- 301731 Flame Patch, 301732 look stalker: passive helpers nobody targets (KIT_HELPER, the invisible stalker).

Spells. Every shaped hit is a resolve copy the registry fires; the totem's zap is a script hit (exact amount);
Shadow Word: Pain and Rend are the kit's percent-of-reference periodics (spell_dungeon_refflat_periodic). Every damage
spell ignores caster modifiers (rule 2): the King's anger and Kreeg's Sloshed stacks reach his scripted hits through
the script's KingDamageMult. The three set-ups are kickable (InterruptFlags 0x08, PreventionType 1); every bar of the
King must land.

  218270  Teamwork                KG1 the bar's mirror on the King (a stack a point, 0-100)
  218271  Berserker Charge        KG2 / HM3 the 2 s mark on the charged player (red mark)
  218272  Berserker Charge        a charge lane's hit (resolve copy, Physical)
  218273  Berserker Charge        the charge on him (SV 4259)
  218274  War Stomp               KG3 / HM2 the 3 s bar (must land)
  218275  War Stomp               a stomp's hit (resolve copy, Physical)
  218276  War Stomp               the stomp on him (SV 8083)
  218277  Leap                    KG8 / HM9 the leap on him (SV 12500)
  218278  Lightning Totem         KG5 Cho'Rush's 2 s cast (Nature, kickable)
  218279  Flamestrike             KG6 Cho'Rush's 2 s cast (Fire, kickable)
  218280  Shadow Word: Pain       KG7 Cho'Rush's 2 s cast (Shadow, kickable)
  218281  Flamestrike             KG6 / KG9 the 6 yd hit (resolve copy, Fire)
  218282  Flamestrike             KG6 the patch's tick (resolve copy, Fire)
  218283  Flamestrike             KG6 the patch's fire on its stalker (SV 90900)
  218284  Shadow Word: Pain       KG7 15% / 20% every 3 s until dispelled or used (Magic)
  218285  Lightning               KG5 the totem's zap (script hit, Nature)
  218286  Lightning Totem         KG8 the totem's landing (SV 12200)
  218287  Thunder                 KG8 a totem's 8 yd circle (resolve copy, Nature)
  218288  Arcane Explosion        KG9 a patch's 10 yd burst (resolve copy, Arcane)
  218289  Arcane Explosion        the burst on the patch's stalker (SV 965)
  218290  Cleave                  KG10 the cone behind the charged player (resolve copy, Physical)
  218291  Rend                    KG10 4% / 6% a second for 10 s, 2 stacks (bleed)
  218292  Shadow Burst            KG10 a Pained player's 8 yd burst (resolve copy, Shadow)
  218293  No One Spared           KG10 the beat's charged player (the beat's shapes spare them)
  218294  Bloodlust               KG12 the King: attack speed (the script's value), 15 s (Magic, purgeable)
  218295  Knocked Out             KG13 Cho'Rush stunned 15 s
  218296  Anger of the King       KG13 the King's damage done (the script's value)
  218297  Struck                  KG8-KG10 a hidden 0.5 s marker: one hit a player a beat
  218298  Thunder Stomp           KG8 the King's 4 s tag team bar
  218299  Burning Path            KG9 the King's 4 s tag team bar
  218300  No One Spared           KG10 the King's 4 s tag team bar
  218301  Aftershock              HM4 the 10-35 yd donut's hit (resolve copy, Physical)
  218302  Royal Whirl             HM5 the 2 s bar (must land; SV 8377)
  218303  Royal Whirl             HM5 a cone's hit (resolve copy, Physical)
  218304  Flamestrike             KG6 / KG9 a Flamestrike landing on its look stalker (SV 10383)
  218305-218339 spare.

Visual ids are WP-V's (._visuals; every look is unconfirmed until seen in game).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR0_DO_NOT_LOG,
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    RESOLVE_RAW,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, scripted_by, spell
from lib.heroic_templates import health_modifier

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    BOSS_DETECTION_RANGE,
    DISPLAY_INVISIBLE_STALKER,
    FACTION_OGRE,
    FLAGS_EXTRA_DONT_CALL_ASSISTANCE,
    FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    KIT_CREATURE,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_ELEMENTAL,
    boss_columns,
    heroic_entry,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    DISPLAY_TOTEM,
    HM_SIGN_RED,
    HM_WHIRL,
    KG_ANGER,
    KG_BLOODLUST,
    KG_CHARGE,
    KG_EXPLOSION,
    KG_FLAME_PATCH,
    KG_KNOCKOUT,
    KG_LEAP,
    KG_REND,
    KG_STOMP,
    KG_SWP,
    KG_TOTEM_LAND,
    KG_TOTEM_ZAP,
)

_D15 = 'Dire Maul build WP-D15 (King Gordok)'

# --- ids (GordokLogic.h GordokSpells, GordokCreatures: the same names) ------------------------------------------------

KING_GORDOK = 11501
CHORUSH = 14324
LIGHTNING_TOTEM = 301730            # NPC_LIGHTNING_TOTEM
FLAME_PATCH = 301731                # NPC_FLAME_PATCH
LOOK_STALKER = 301732               # NPC_LOOK_STALKER

SPELL_TEAMWORK = 218270
SPELL_CHARGE_MARK = 218271
SPELL_CHARGE_HIT = 218272
SPELL_CHARGE_LOOK = 218273
SPELL_STOMP_BAR = 218274
SPELL_STOMP_HIT = 218275
SPELL_STOMP_LOOK = 218276
SPELL_LEAP_LOOK = 218277
SPELL_SETUP_TOTEM = 218278
SPELL_SETUP_FLAMESTRIKE = 218279
SPELL_SETUP_PAIN = 218280
SPELL_FLAMESTRIKE_HIT = 218281
SPELL_PATCH_BURN = 218282
SPELL_PATCH_LOOK = 218283
SPELL_PAIN = 218284
SPELL_TOTEM_ZAP = 218285
SPELL_TOTEM_LAND_LOOK = 218286
SPELL_TOTEM_HIT = 218287
SPELL_EXPLOSION_HIT = 218288
SPELL_EXPLOSION_LOOK = 218289
SPELL_CLEAVE_HIT = 218290
SPELL_REND = 218291
SPELL_PAIN_BURST_HIT = 218292
SPELL_SPARE_MARK = 218293
SPELL_BLOODLUST = 218294
SPELL_KNOCKOUT = 218295
SPELL_ANGER = 218296
SPELL_BEAT_STRUCK = 218297
SPELL_TAG_THUNDER = 218298
SPELL_TAG_PATH = 218299
SPELL_TAG_SPARED = 218300
SPELL_AFTERSHOCK_HIT = 218301
SPELL_WHIRL_BAR = 218302
SPELL_WHIRL_HIT = 218303
SPELL_FLAMESTRIKE_LOOK = 218304
SPELLS_USED = 35

# --- numbers (GordokLogic.h Tune; the test pins them) -----------------------------------------------------------------

BASE_HP_62_ELITE = 3237             # creature_classlevelstats level 62, class 1, basehp0 (his row)
BASE_HP_60_PALADIN = 2442           # level 60, class 2 (Cho'Rush's row)
BASE_HP_60_WARRIOR = 3052           # level 60, class 1 (the totem)
BOSS_HEALTH = 220000
CHORUSH_HEALTH = 40000
TOTEM_HEALTH = 3000
STOCK_IMMUNITY_SET = -251           # both ogres' live CreatureImmunitiesId, kept
TEAMWORK_MAX = 100
CHARGE_MARK_MS = 2000
STOMP_CAST_MS = 3000
SETUP_CAST_MS = 2000
TAG_WARN_MS = 4000
WHIRL_CAST_MS = 2000
PAIN_TICK_MS = 3000
PAIN_HUNDREDTHS = (1500, 2000)      # Tune::kPainHundredths / kPainHeroicHundredths (normal, heroic)
REND_MS = 10000
REND_TICK_MS = 1000
REND_HUNDREDTHS = (400, 600)        # Tune::kRendHundredths / kRendHeroicHundredths
REND_STACKS = 2                     # heroic: a Pained player's doubled Rend
BLOODLUST_MS = 15000
KNOCKOUT_MS = 15000
STRUCK_MS = 500
TOTEM_ZAP_RANGE = 40.0
PATCH_LOOK_MS = 600000              # Tune::kPatchLifeMs: the cleanup ends it

# --- engine values (SharedDefines.h, SpellAuraDefines.h) --------------------------------------------------------------

_SCHOOL_MASK_ALL = 127
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # leaving Dire Maul drops it
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000
_INTERRUPT_KICK = 0x08                      # SPELL_INTERRUPT_FLAG_INTERRUPT (the bots' kick check reads it too)
_PREVENTION_SILENCE = 1
_DEFENSE_MAGIC = 1
_DISPEL_MAGIC = 1
_MECHANIC_STUN = 12
_MECHANIC_BLEED = 15
_REFFLAT_PERIODIC = 'spell_dungeon_refflat_periodic'
_SV_FLAMESTRIKE = 10383                     # WP-V's Flamestrike landing (to be named KG_FLAMESTRIKE in _visuals.py)

_SCRIPT_PCT = f'{_D15}: a flat percent modifier the script sets (CastCustomSpell base point 0)'
_SCRIPT_EXACT = f'{_D15}: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn)'
_SCRIPT_REFFLAT = (f'{_D15}: a percent of reference health in hundredths, set per tick by the kit\'s '
                   'spell_dungeon_refflat_periodic (DungeonKit::RefFlatOn; the tank row on the tank)')

# Icons (cosmetic; the stock SpellIconID of the spell each stands in for where known, else generic 1).
_ICON_GENERIC = 1
_ICON_CHARGE = 559              # Charge
_ICON_STOMP = 103               # War Stomp
_ICON_FIRE = 18                 # Fire Nova (generic fire)
_ICON_SHADOW = 234              # Shadow Word: Pain
_ICON_NATURE = 1                # generic
_ICON_CLEAVE = 277              # Cleave
_ICON_WHIRLWIND = 83            # Whirlwind


# --- helpers ----------------------------------------------------------------------------------------------------------

def _look(*, spell_id: int, name: str, visual: int, notes: str, icon: int = _ICON_GENERIC, aura_ms: int = 0,
          school: School = School.NORMAL):
    """Look only, cast triggered by its owner on itself: DO_NOT_DISPLAY | DO_NOT_LOG. `aura_ms` > 0 makes it a lasting
    DUMMY aura, else an instant DUMMY. Range self."""
    if aura_ms:
        eff = Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                     implicit_target_a=TARGET_UNIT_CASTER)
    else:
        eff = Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)
    return spell(
        id=spell_id, name=name, school=school, attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=aura_ms, effects=[eff], spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _bar(*, spell_id: int, name: str, cast_ms: int, desc: str, notes: str, icon: int, school: School,
         visual: int = 0):
    """A named no-effect bar he must finish (the registry shapes beside it own the hits): not interruptible
    (InterruptFlags 0, PreventionType 0), his swing timer left alone."""
    raw = kit_raw(desc, InterruptFlags=0, PreventionType=0, AttributesEx=ATTR1_NO_THREAT,
                  AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS, AttributesEx4=ATTR4_NO_CAST_LOG)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _set_up(*, spell_id: int, name: str, school: School, desc: str, notes: str, icon: int):
    """Cho'Rush's kickable 2 s set-up at a random player (InterruptFlags 0x08, PreventionType 1): a DUMMY on the
    target with no handler; the script places the result when the cast completes (OnSpellCast). Range 100 and line of
    sight ignored (he stands back)."""
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=SETUP_CAST_MS, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, DefenseType=_DEFENSE_MAGIC, InterruptFlags=_INTERRUPT_KICK,
                              PreventionType=_PREVENTION_SILENCE, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _mark(*, spell_id: int, name: str, duration_ms: int, desc: str, aura_desc: str, notes: str, icon: int,
          visual: int = 0, hidden: bool = False, target: int = TARGET_UNIT_TARGET_ANY):
    """A DUMMY mark on a player (a triggered cast or a registry rider): not dispellable, no immunity strips it,
    dropped on leaving the instance. `hidden`: DO_NOT_DISPLAY (the beat's struck marker)."""
    attributes = ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES
    if hidden:
        attributes |= ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG
    raw = kit_raw(desc, aura_desc, instant=True, AttributesEx=ATTR1_NO_THREAT,
                  AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                  AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0, attributes=attributes, cast_time_ms=0,
        cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=target)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


# --- the creatures ----------------------------------------------------------------------------------------------------

king_gordok_11501 = creature_template_columns(KING_GORDOK, **boss_columns(
    'boss_king_gordok_rework', health_modifier(BASE_HP_62_ELITE, BOSS_HEALTH),
    CreatureImmunitiesId=STOCK_IMMUNITY_SET))

chorush_14324 = creature_template_columns(
    CHORUSH, ScriptName='npc_dm_chorush_the_observer', AIName='',
    HealthModifier=health_modifier(BASE_HP_60_PALADIN, CHORUSH_HEALTH), CreatureImmunitiesId=STOCK_IMMUNITY_SET,
    flags_extra=FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    detection_range=BOSS_DETECTION_RANGE)

lightning_totem_301730 = creature_template(
    LIGHTNING_TOTEM, 'Lightning Totem',
    **{**KIT_CREATURE, 'faction': FACTION_OGRE, 'type': TYPE_ELEMENTAL, 'minlevel': 60, 'maxlevel': 60, 'rank': 0,
       'unit_class': 1, 'HealthModifier': health_modifier(BASE_HP_60_WARRIOR, TOTEM_HEALTH), 'DamageModifier': 0.0,
       'detection_range': 0.0, 'lootid': 0, 'mingold': 0, 'maxgold': 0,
       'flags_extra': 0x40 | FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
       'ScriptName': 'npc_dm_gordok_lightning_totem', 'difficulty_entry_1': heroic_entry(LIGHTNING_TOTEM)},
)
creature_model(LIGHTNING_TOTEM, display_id=DISPLAY_TOTEM)

flame_patch_301731 = creature_template(
    FLAME_PATCH, 'Flame Patch', **{**KIT_HELPER, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1},
)
creature_model(FLAME_PATCH, display_id=DISPLAY_INVISIBLE_STALKER)

look_stalker_301732 = creature_template(
    LOOK_STALKER, 'King Gordok Look Stalker',
    **{**KIT_HELPER, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1},
)
creature_model(LOOK_STALKER, display_id=DISPLAY_INVISIBLE_STALKER)

# --- KG1 Teamwork -----------------------------------------------------------------------------------------------------

teamwork_218270 = spell(
    id=SPELL_TEAMWORK, name='Teamwork', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_GENERIC,
    notes=f'{_D15}, KG1: the Teamwork bar (0-100) is the King\'s Energy bar (DungeonKit::PowerMeter); its stack count '
          'mirrors the value (the fallback if the client draws no Energy bar on a boss frame). +20 a finished move of '
          'either ogre, none for a kicked cast; frozen in a tag team and while Cho\'Rush is knocked out. At 100 the '
          'tag team. Nothing it does on its own.',
    raw_overrides=kit_raw('', 'At 100 the King and Cho\'Rush tag team.', instant=True,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG, CumulativeAura=TEAMWORK_MAX),
)

# --- KG2 Berserker Charge ---------------------------------------------------------------------------------------------

charge_mark_218271 = _mark(
    spell_id=SPELL_CHARGE_MARK, name='Berserker Charge', duration_ms=CHARGE_MARK_MS + 500, icon=_ICON_CHARGE,
    visual=HM_SIGN_RED, desc='The King picks you.', aura_desc='The King charges at you.',
    notes=f'{_D15}, KG2 / HM3: the 2 s mark on the charged player (the tank included), the red mark over the head '
          '(SV 90903). The 6 yd lane is the registry\'s; the marked player is spared by it (the Moldar precedent, '
          'designer question). The script removes it as he charges; 2.5 s only bounds it.',
)

charge_hit_218272 = resolve_copy(
    SPELL_CHARGE_HIT, 'Berserker Charge', School.NORMAL, 'The King charges through you.',
    f'{_D15}, KG2 / HM2 / HM3 / KG9 / KG10: a lane\'s hit, 6 yd wide: 50% / 70% (hard mode 80%), the tag team\'s '
    'beats 60% / 80%, of the reference row times KingDamageMult, the tank row on the tank. Registry tags 600, 606, '
    '609, 617. Copy of the resolve spell (Physical).',
    icon=_ICON_CHARGE,
)

charge_look_218273 = _look(
    spell_id=SPELL_CHARGE_LOOK, name='Berserker Charge', visual=KG_CHARGE, icon=_ICON_CHARGE,
    notes=f'{_D15}: the charge on him as he goes (SV 4259). Look only.',
)

# --- KG3 War Stomp ----------------------------------------------------------------------------------------------------

stomp_bar_218274 = _bar(
    spell_id=SPELL_STOMP_BAR, name='War Stomp', cast_ms=STOMP_CAST_MS, school=School.NORMAL, icon=_ICON_STOMP,
    desc='The King raises his foot.',
    notes=f'{_D15}, KG3 / HM2: the 3 s bar; the 10 yd circle on him (218275) is the registry\'s. Must land.',
)

stomp_hit_218275 = resolve_copy(
    SPELL_STOMP_HIT, 'War Stomp', School.NORMAL, 'The King stomps.',
    f'{_D15}, KG3 / KG8 / HM2 / HM9: a stomp\'s 10 yd circle: 60% / 80% (hard mode 90%), KG8\'s beat 60% / 80%, of '
    'the reference row times KingDamageMult, the tank row on the tank. Registry tags 601, 605, 623. Copy of the '
    'resolve spell (Physical).',
    icon=_ICON_STOMP,
)

stomp_look_218276 = _look(
    spell_id=SPELL_STOMP_LOOK, name='War Stomp', visual=KG_STOMP, icon=_ICON_STOMP,
    notes=f'{_D15}: the stomp on him (SV 8083; never the War Stomp 4304 / 2355 state, a stun pose). Look only.',
)

leap_look_218277 = _look(
    spell_id=SPELL_LEAP_LOOK, name='Leap', visual=KG_LEAP, icon=_ICON_STOMP,
    notes=f'{_D15}, KG8 / HM9: the leap on him (SV 12500). Look only.',
)

# --- KG5-KG7 the set-ups ----------------------------------------------------------------------------------------------

_SETUP_NOTES = (f'{_D15}: Cho\'Rush\'s set-up, every 7 s from 7 s in his form (heroic: the pair\'s forms in turn), '
                'at a random player (the tank included). Kickable: a kick stops it and no Teamwork is gained. The '
                'bots\' interrupt list, priority 1.')

setup_totem_218278 = _set_up(
    spell_id=SPELL_SETUP_TOTEM, name='Lightning Totem', school=School.NATURE, icon=_ICON_NATURE,
    desc='Cho\'Rush calls a totem.',
    notes=f'{_SETUP_NOTES} KG5 Shaman form: a Lightning Totem 301730 at the player\'s feet (3,000 / 5,000), which '
          'zaps the nearest player for 10% / 15% every 3 s until killed.',
)

setup_flamestrike_218279 = _set_up(
    spell_id=SPELL_SETUP_FLAMESTRIKE, name='Flamestrike', school=School.FIRE, icon=_ICON_FIRE,
    desc='Cho\'Rush calls down fire.',
    notes=f'{_SETUP_NOTES} KG6 Mage form: the 6 yd circle under the player (registry, tag 602) lands with the cast, '
          '50% / 70%, then a patch stays (20% / 30% a second, tag 603) until the tag team uses it. A kick cancels '
          'the circle.',
)

setup_pain_218280 = _set_up(
    spell_id=SPELL_SETUP_PAIN, name='Shadow Word: Pain', school=School.SHADOW, icon=_ICON_SHADOW,
    desc='Cho\'Rush curses a player.',
    notes=f'{_SETUP_NOTES} KG7 Priest form: Shadow Word: Pain (218284) on the player when the cast completes.',
)

flamestrike_hit_218281 = resolve_copy(
    SPELL_FLAMESTRIKE_HIT, 'Flamestrike', School.FIRE, 'Fire falls from above.',
    f'{_D15}, KG6 / KG9: a 6 yd Flamestrike: 50% / 70% of the reference row at the set-up (not scaled by the King), '
    'KG9\'s path flames 60% / 80% a beat; the tank row on the tank. Registry tags 602, 607. Copy of the resolve spell '
    '(Fire).',
    icon=_ICON_FIRE,
)

patch_burn_218282 = resolve_copy(
    SPELL_PATCH_BURN, 'Flamestrike', School.FIRE, 'The ground burns.',
    f'{_D15}, KG6: the lasting patch, 6 yd, 20% / 30% of the reference row a second, the tank row on the tank. '
    'Registry tag 603 (a lingering zone; technical ceiling 12 patches, the oldest goes). Copy of the resolve spell '
    '(Fire).',
    icon=_ICON_FIRE,
)

patch_look_218283 = _look(
    spell_id=SPELL_PATCH_LOOK, name='Flamestrike', visual=KG_FLAME_PATCH, icon=_ICON_FIRE, school=School.FIRE,
    aura_ms=PATCH_LOOK_MS,
    notes=f'{_D15}, KG6: the patch\'s fire on its Flame Patch stalker 301731 (SV 90900), until used or the fight ends '
          '(the cleanup despawns the stalker; 600 s only bounds it). Look only.',
)

pain_218284 = spell(
    id=SPELL_PAIN, name='Shadow Word: Pain', school=School.SHADOW, dispel=_DISPEL_MAGIC, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_points=PAIN_HUNDREDTHS[0],
                    die_sides=0, amplitude=PAIN_TICK_MS, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_SCRIPT_REFFLAT)],
    spell_icon_id=_ICON_SHADOW,
    notes=f'{_D15}, KG7: 15% / 20% of the reference row every 3 s (spell_dungeon_refflat_periodic: hundredths in the '
          'base points, heroic in EffectMiscValueB), the tank row on the tank, until dispelled (Magic; the bots\' '
          'dispel list, rewarded, never required) or used by No One Spared (KG10: the beat\'s Pained player bursts; '
          'the script removes it). The script removes it from everyone at the fight\'s end. V KG_SWP (SV 71).',
    raw_overrides=kit_raw('Cho\'Rush\'s curse.', '$s1 Shadow damage every $t1 sec.', instant=True,
                          DefenseType=_DEFENSE_MAGIC, SpellVisualID_1=KG_SWP, EffectMiscValueB_1=PAIN_HUNDREDTHS[1],
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
scripted_by(pain_218284, _REFFLAT_PERIODIC)

# --- KG5 the totem ----------------------------------------------------------------------------------------------------

totem_zap_218285 = spell(
    id=SPELL_TOTEM_ZAP, name='Lightning', school=School.NATURE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=TOTEM_ZAP_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)],
    spell_icon_id=_ICON_NATURE,
    notes=f'{_D15}, KG5: the totem\'s zap on the nearest player within 40 yd every 3 s (the tank included): 10% / 15% '
          'of the reference row (RefFlatOn; not scaled by the King), the tank row on the tank. V KG_TOTEM_ZAP (SV 36).',
    raw_overrides=kit_raw('Lightning from the totem.', **{**RESOLVE_RAW, 'SpellVisualID_1': KG_TOTEM_ZAP}),
)

totem_land_look_218286 = _look(
    spell_id=SPELL_TOTEM_LAND_LOOK, name='Lightning Totem', visual=KG_TOTEM_LAND, icon=_ICON_NATURE,
    school=School.NATURE,
    notes=f'{_D15}, KG5 / KG8: the totem\'s landing, cast by the totem on itself (SV 12200). Look only.',
)

# --- KG8-KG10 the tag teams -------------------------------------------------------------------------------------------

totem_hit_218287 = resolve_copy(
    SPELL_TOTEM_HIT, 'Thunder', School.NATURE, 'The totem\'s thunder.',
    f'{_D15}, KG8 Thunder Stomp: an 8 yd circle round each totem each stomp beat, 60% / 80% of the reference row (not '
    'scaled by the King), the tank row on the tank; one hit a player a beat (the Struck rider). Registry tag 604. Copy '
    'of the resolve spell (Nature).',
    icon=_ICON_NATURE,
)

explosion_hit_218288 = resolve_copy(
    SPELL_EXPLOSION_HIT, 'Arcane Explosion', School.ARCANE, 'The patch bursts.',
    f'{_D15}, KG9 Burning Path: on the first, third and fifth path beats every patch bursts, 10 yd, 60% / 80% of the '
    'reference row (not scaled by the King), the tank row on the tank. Registry tag 608. Copy of the resolve spell '
    '(Arcane).',
    icon=_ICON_GENERIC,
)

explosion_look_218289 = _look(
    spell_id=SPELL_EXPLOSION_LOOK, name='Arcane Explosion', visual=KG_EXPLOSION, school=School.ARCANE,
    notes=f'{_D15}, KG9: the burst on the patch\'s stalker (SV 965). Look only.',
)

cleave_hit_218290 = resolve_copy(
    SPELL_CLEAVE_HIT, 'Cleave', School.NORMAL, 'The King cleaves through.',
    f'{_D15}, KG10 No One Spared: the 10 yd 60 degree cone behind the charged player (the angle unruled, designer '
    'question), 60% / 80% of the reference row times KingDamageMult, the tank row on the tank; the charged player is '
    'spared (Rend instead). Registry tag 610. Copy of the resolve spell (Physical).',
    icon=_ICON_CLEAVE,
)

rend_218291 = spell(
    id=SPELL_REND, name='Rend', school=School.NORMAL, dispel=0, mechanic=_MECHANIC_BLEED,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=REND_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_points=REND_HUNDREDTHS[0],
                    die_sides=0, amplitude=REND_TICK_MS, mechanic=_MECHANIC_BLEED,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_SCRIPT_REFFLAT)],
    spell_icon_id=_ICON_CLEAVE,
    notes=f'{_D15}, KG10: the charged player\'s Rend, 4% / 6% of the reference row a second for 10 s '
          '(spell_dungeon_refflat_periodic, heroic in EffectMiscValueB), the tank row on the tank. Heroic: a Pained '
          'player gets it twice (2 stacks). Bleed, not dispellable. V KG_REND (SV 372).',
    raw_overrides=kit_raw('Rent by the King.', '$s1 damage every $t1 sec.', instant=True, SpellVisualID_1=KG_REND,
                          EffectMiscValueB_1=REND_HUNDREDTHS[1], CumulativeAura=REND_STACKS,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
scripted_by(rend_218291, _REFFLAT_PERIODIC)

pain_burst_hit_218292 = resolve_copy(
    SPELL_PAIN_BURST_HIT, 'Shadow Burst', School.SHADOW, 'The curse bursts.',
    f'{_D15}, KG10: a Pained charged player bursts, 8 yd on the others: 30% / 50% of the reference row (not scaled by '
    'the King), the tank row on the tank. Registry RunOut, tag 611. Copy of the resolve spell (Shadow).',
    icon=_ICON_SHADOW,
)

spare_mark_218293 = _mark(
    spell_id=SPELL_SPARE_MARK, name='No One Spared', duration_ms=3000, icon=_ICON_CLEAVE, target=TARGET_UNIT_CASTER,
    desc='The King is coming for you.', aura_desc='The King charges at you.',
    notes=f'{_D15}, KG10: the beat\'s charged player, cast by the player on itself (triggered); the beat\'s lane and '
          'cone exclude it, the player gets Rend instead. The script removes it at the beat; 3 s only bounds it.',
)

bloodlust_218294 = spell(
    id=SPELL_BLOODLUST, name='Bloodlust', school=School.NATURE, dispel=_DISPEL_MAGIC, mechanic=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=BLOODLUST_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_MELEE_HASTE, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_SCRIPT_PCT)],
    spell_icon_id=_ICON_GENERIC,
    notes=f'{_D15}, KG12: after a tag team that hit a player Cho\'Rush lusts the King: +30% / +50% attack speed (the '
          'script\'s base point 0) for 15 s. Magic: purgeable (the bots\' purge list). V KG_BLOODLUST (SV 6682).',
    raw_overrides=kit_raw('Cho\'Rush drives the King on.', 'Attack speed increased by $s1%.', instant=True,
                          SpellVisualID_1=KG_BLOODLUST, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

knockout_218295 = spell(
    id=SPELL_KNOCKOUT, name='Knocked Out', school=School.NORMAL, dispel=0, mechanic=_MECHANIC_STUN,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=KNOCKOUT_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_STUN, base_points=0,
                    mechanic=_MECHANIC_STUN, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_GENERIC,
    notes=f'{_D15}, KG13: Cho\'Rush at zero health (never killed, LethalGuard) is knocked out 15 s: no casts, '
          'Teamwork frozen, then full health. NO_IMMUNITIES: lands through his stun immunity set -251. The King '
          'gains the anger (218296). V KG_KNOCKOUT (SV 149).',
    raw_overrides=kit_raw('', 'Knocked out.', instant=True, SpellVisualID_1=KG_KNOCKOUT,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

anger_218296 = spell(
    id=SPELL_ANGER, name='Anger of the King', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, base_points=0,
                    die_sides=0, misc_value=_SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded=_SCRIPT_PCT)],
    spell_icon_id=_ICON_GENERIC,
    notes=f'{_D15}, KG13 / HM16: the King\'s damage done for the rest of the fight: +20% / +25% a knock-out (the '
          'script recasts it with the total as base point 0; technical ceiling 1000%), and D15H\'s sudden death '
          'adds to it. His melee by the aura; his scripted hits by KingDamageMult (rule 2). Not purgeable. '
          'V KG_ANGER (SV 90554).',
    raw_overrides=kit_raw('', 'Damage done increased by $s1%.', instant=True, SpellVisualID_1=KG_ANGER,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

beat_struck_218297 = _mark(
    spell_id=SPELL_BEAT_STRUCK, name='Struck', duration_ms=STRUCK_MS, icon=_ICON_GENERIC, hidden=True,
    desc='', aura_desc='',
    notes=f'{_D15}, KG8-KG10: hidden 0.5 s marker, the rider of every beat\'s hit; each beat\'s shapes exclude it, '
          'so a player takes one hit a beat (the D4 precedent). Shorter than any beat gap (2 s).',
)

_TAG_NOTES = (f'{_D15}: the King\'s 4 s tag team bar at 100 Teamwork, with both yells and the boss emote; then the '
              'beats (5 at 2.5 s; heroic 6, one more each time, 2 s, the pair\'s two kinds interwoven). Must land.')

tag_thunder_218298 = _bar(
    spell_id=SPELL_TAG_THUNDER, name='Thunder Stomp', cast_ms=TAG_WARN_MS, school=School.NATURE, icon=_ICON_STOMP,
    desc='The King and Cho\'Rush tag team.',
    notes=f'{_TAG_NOTES} KG8: he leaps at each player in turn, 10 yd where they stood; 8 yd round each totem, which '
          'then jumps beside a random player.',
)

tag_path_218299 = _bar(
    spell_id=SPELL_TAG_PATH, name='Burning Path', cast_ms=TAG_WARN_MS, school=School.FIRE, icon=_ICON_FIRE,
    desc='The King and Cho\'Rush tag team.',
    notes=f'{_TAG_NOTES} KG9: a 6 yd lane at each player in turn, a 6 yd Flamestrike under every player, and the '
          'patches burst on alternate beats.',
)

tag_spared_218300 = _bar(
    spell_id=SPELL_TAG_SPARED, name='No One Spared', cast_ms=TAG_WARN_MS, school=School.NORMAL, icon=_ICON_CLEAVE,
    desc='The King and Cho\'Rush tag team.',
    notes=f'{_TAG_NOTES} KG10: a charge at each player in turn, the Cleave cone through them and a Rend; a Pained '
          'player bursts.',
)

# --- HM2-HM9 the King's own moves (hard mode; D15H drives the gains) --------------------------------------------------

aftershock_hit_218301 = resolve_copy(
    SPELL_AFTERSHOCK_HIT, 'Aftershock', School.NORMAL, 'The ground shakes again.',
    f'{_D15}, HM4: 2 s after each Stomp once gained, the 10-35 yd donut on him, 90% of the reference row times '
    'KingDamageMult, the tank row on the tank. Registry tag 618. Copy of the resolve spell (Physical).',
    icon=_ICON_STOMP,
)

whirl_bar_218302 = _bar(
    spell_id=SPELL_WHIRL_BAR, name='Royal Whirl', cast_ms=WHIRL_CAST_MS, school=School.NORMAL, icon=_ICON_WHIRLWIND,
    visual=HM_WHIRL, desc='The King spins.',
    notes=f'{_D15}, HM5: the 2 s bar, then four 45 degree cones, 35 yd, turning 45 degrees a step, four steps 1.5 s '
          'apart (the drill\'s width; V\'s 90 would leave no gap: designer question). Must land. SV 8377.',
)

whirl_hit_218303 = resolve_copy(
    SPELL_WHIRL_HIT, 'Royal Whirl', School.NORMAL, 'The King\'s spin catches you.',
    f'{_D15}, HM5: a Royal Whirl cone, 90% of the reference row times KingDamageMult, the tank row on the tank. '
    'Registry tag 619. Copy of the resolve spell (Physical).',
    icon=_ICON_WHIRLWIND,
)

flamestrike_look_218304 = _look(
    spell_id=SPELL_FLAMESTRIKE_LOOK, name='Flamestrike', visual=_SV_FLAMESTRIKE, icon=_ICON_FIRE, school=School.FIRE,
    notes=f'{_D15}, KG6 / KG9: a Flamestrike landing, on the patch\'s stalker or a look stalker 301732 (SV 10383). '
          'Look only.',
)
