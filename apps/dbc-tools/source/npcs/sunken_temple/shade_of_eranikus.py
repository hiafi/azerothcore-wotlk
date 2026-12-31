"""
Sunken Temple build D6, the Shade of Eranikus (5709)
(.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md s3.5 D6, s3.6; build spec
docs/dungeons/sunken-temple-rework.md S:1304-1546). WP-D6 owns this file: its spells sit in 224060-224159, its creatures
in 302160-302174 (modules/mod-dungeon-bosses src/SunkenTemple/SunkenTempleRework.h; ShadeOfEranikusLogic.h names the
same ids; lib/test_sunk_shade_of_eranikus.py pins both lists; the texts and the SmartAI drop are the core SQL rev
rev_shade_of_eranikus_sunken_temple.sql).

- 5709 the Shade of Eranikus: WP-S0's binding below (boss_binding: the boss script, SmartAI off, the s3.6 normal
  HealthModifier, immunity 1981 (-325 less INTERRUPT and SILENCE, the S0 rev's row), INSTANCE_BIND with both assist
  flags, detection 12): warrior 50 base 2,215 x 135.441 = 300,002; the stock DamageModifier, level, rank and faction
  stay. One creature_template_columns call per entry (never declare it twice). The instance keeps him NOT_SELECTABLE
  until Jammal'an and Ogom are dead (rule 144).
- 302160 Lumbering Dreamwalker: walks out of him as he sleeps (SH6), never fights (its script; the pulse is the
  boss's registry hit). DragonSpawn blue CDI 196 (V SH_DREAMWALKER_CDI). 12,000 (warrior 50 base 2,215 x 5.418; the
  script sets 12,000 / 20,000 itself). Elite, his faction and type.
- 302161 Nightmare Whelp (heroic, SH7): two every 20 s from the north openings; melee; runs at a sleeper (its touch
  wakes them). Nightmare Whelp 8319's look (CDI 621, V SH_BROOD_CDI) and DamageModifier 1.5. 4,000 (x 1.806).
- 302162 Nightmare (heroic, SH7): a sleeper's own, fixed on its player at 5 yd a second; melee. Nightmare Phantasm
  CDI 10553 (V SH_PERSONAL_NIGHTMARE_CDI). 8,000 (x 3.612; the script sets 8,000 + 2,000 per earlier sleep).
- 302163 the cloud's look carrier: a kit helper (the invisible stalker) that wears the 30 s cloud (SH1).

The combat adds have no heroic template until WP-H lists them in `extra=` (_heroic_column adds nothing until then): the
script sets their health on both difficulties.

Spells. Every hit is the registry's resolve copy (DungeonKit::RegistryHit or a registry shape) or a kit percent spell;
the Roar is the one kick (the bots' boss data: interrupt priority 2), the poison the one dispel (priority 1: a reward).

  224060  Dream Cloud            SH1 the cloud's lasting look on its carrier (SV 94212)
  224061  Deep Slumber           SH1 asleep 2 s: a sleep stun and 90% less damage taken (Zzz SV 94216)
  224062  Restless               SH1 cannot sleep; a cloud hurts (the script sets 10 s, heroic +5 s a sleep)
  224063  Restless               SH1 5% a second in a cloud while Restless (resolve copy, Nature)
  224064  Waking Nightmare       SH2 the 4 s bar (must land: InterruptFlags 0; SV 94214)
  224065  Waking Nightmare       SH2 75% (heroic 120%) awake, 7% asleep (resolve copy, Shadow)
  224066  Bellowing Roar         SH3 the 3 s kickable bar (SV 4939)
  224067  Bellowing Roar         SH3 20% (heroic 40%) on everyone (resolve copy, Physical)
  224068  Bellowing Roar         SH3 the 2 s fear (registry rider)
  224069  Corrosive Breath       SH4 the breath's look at the warning (SV 2619)
  224070  Corrosive Breath       SH4 40% (heroic 50%) in the Frontal, Weakened (resolve copy, Nature)
  224071  Corrosion              SH4 the tank's armor -33% for 12 s
  224072  Tail Sweep             SH4 the sweep's look at the resolve (SV 94215)
  224073  Tail Sweep             SH4 40% (heroic 50%) behind him, Weakened, 10 yd throw (resolve copy, Physical)
  224074  Lethargic Poison       SH5 4% every 3 s for 15 s, costs doubled; Poison (SV 90812)
  224075  Lethargic Poison       SH5 the impact on a poisoned player (SV 5100)
  224076  The Dreamer Sleeps     SH6 his 10 s sleep's look (SV 94216)
  224077  Dream Pulse            SH6 the Dreamwalker's 10% (heroic 15%) every 3 s (resolve copy, Nature)
  224078  The Dream Returns      SH6 his 5% heal (the script's amount)
  224079  Slept                  SH7 heroic: a stack for each sleep (the Soak's order; no effect)
  224080-224159 spare.

The stock spells his script casts as they are (never redeclared): the translucent look 12535 and Thrash 8876 (his
SmartAI's reset rows 0 and 1). Acid Breath 12884, War Stomp 11876 and Deep Slumber 12890 are never cast.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.constants import DispelType
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR0_DO_NOT_LOG,
    ATTR1_NO_THREAT,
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
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TEXT_TYPE_BOSS_EMOTE,
    TYPE_DRAGONKIN,
    TYPE_NOT_SPECIFIED,
    aura_text,
    boss_binding,
    boss_emote,
    cast_bar,
    heroic_entry,
    kit_creature,
    kit_helper,
    kit_raw,
    resolve_copy,
    say,
    self_visual,
    yell,
)
from ._visuals import (
    DISPLAY_INVISIBLE_STALKER,
    SH_BROOD_CDI,
    SH_CLOUD,
    SH_CORROSIVE_BREATH,
    SH_DREAMWALKER_CDI,
    SH_NIGHTMARE,
    SH_PERSONAL_NIGHTMARE_CDI,
    SH_POISON_IMPACT,
    SH_POISON_TINT,
    SH_ROAR,
    SH_SLEEP,
    SH_TAIL_SWEEP,
)

SHADE_OF_ERANIKUS = 5709
LUMBERING_DREAMWALKER = 302160
NIGHTMARE_WHELP = 302161
NIGHTMARE = 302162
DREAM_CLOUD = 302163

shade_of_eranikus_5709 = creature_template_columns(SHADE_OF_ERANIKUS, **boss_binding(SHADE_OF_ERANIKUS))

_D6 = 'Sunken Temple build WP-D6 (the Shade of Eranikus)'
_SCRIPT_AMOUNT = 'Sunken Temple Shade: the script\'s amount (5% of his maximum health), not a damage or heal value'
_PERCENT_PERIODIC = 'spell_dungeon_refflat_periodic'
_PERCENT_EXCLUDED = ('Sunken Temple Shade: a percent of reference health in hundredths, set at each tick by the kit\'s '
                     'spell_dungeon_refflat_periodic (DungeonKit::RefFlatOn)')

# --- constants (ShadeOfEranikusLogic.h Tune; lib/test_sunk_shade_of_eranikus.py pins each against the header) --------

LEVEL = 50
FACTION_SHADE = 50                  # 5709's stock faction
SLEEP_MS = 2000                     # kSleepMs
SLEEP_TAKEN_PCT = 90                # kSleepTakenReductionPct
RESTLESS_MS = 10000                 # kRestlessMs (the script sets the heroic length)
NIGHTMARE_CAST_MS = 4000            # kNightmareCastMs
ROAR_CAST_MS = 3000                 # kRoarCastMs
ROAR_FEAR_MS = 2000                 # kRoarFearMs
CORROSION_MS = 12000                # kCorrosionMs
CORROSION_ARMOR_PCT = 33            # kCorrosionArmorPct
POISON_MS = 15000                   # kPoisonMs
POISON_TICK_MS = 3000               # kPoisonTickMs
POISON_TICK_HUNDREDTHS = 400        # kPoisonTickPct 4% (both difficulties)
POISON_COST_PCT = 100               # kPoisonCostPct
DREAMER_SLEEP_MS = 10000            # kDreamerSleepMs
SLEPT_STACK_CAP = 255
CAST_RANGE = 100.0

# creature_classlevelstats basehp0, warrior level 50 (SunkenTempleRework.h kBaseHealthWarrior50): 2,215.
DREAMWALKER_HEALTH_MODIFIER = 5.418     # 12,000.9 (Tune::kDreamwalkerHealth normal 12,000)
WHELP_HEALTH_MODIFIER = 1.806           # 4,000.3 (Tune::kWhelpHealth)
NIGHTMARE_HEALTH_MODIFIER = 3.612       # 8,000.6 (Tune::kNightmareAddBase)
ADD_DAMAGE_MODIFIER = 1.5               # Nightmare Whelp 8319's stock DamageModifier

# Stock icons (Spell.dbc SpellIconID of the named spell).
_ICON_SLEEP = 44                    # Deep Sleep 9256, Naralex's Nightmare 7967
_ICON_ROAR = 11                     # Bellowing Roar 18431
_ICON_ACID = 636                    # Corrosive Acid 8245
_ICON_SUNDER = 565                  # Sunder Armor 11971
_ICON_TAIL_SWEEP = 1525             # Tail Sweep 15847
_ICON_POISON = 68                   # Corrosive Poison 3396
_ICON_HEAL = 962                    # Healing Touch 5187

_SCHOOL_MASK_ALL = 127
_SCHOOL_MASK_NORMAL = 1             # the armor "resistance" of MOD_RESISTANCE_PCT
_MECHANIC_FEAR = 5
_MECHANIC_SLEEP = 10
_DEFENSE_MAGIC = 1
_INTERRUPT_KICK = 0x08              # SPELL_INTERRUPT_FLAG_INTERRUPT: a kick stops it
_PREVENTION_SILENCE = 1
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000         # SpellDefines.h AURA_INTERRUPT_FLAG_CHANGE_MAP: leaving the map

_ADD_FLAGS_EXTRA = FLAGS_EXTRA_NO_XP | FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS
_KIT = kit_creature(faction=FACTION_SHADE, type=TYPE_DRAGONKIN)


def _heroic_column(entry: int) -> dict:
    """`difficulty_entry_1` of a build unit once WP-H has predicted or minted its heroic entry (heroic_entry reads the
    lock, then HEROIC_PREDICTED); until then the unit has none and the script sets the heroic health itself."""
    try:
        return {'difficulty_entry_1': heroic_entry(entry)}
    except KeyError:
        return {}


def _add(entry: int, script: str, health_modifier: float, damage_modifier: float, *,
         creature_type: int = TYPE_DRAGONKIN) -> dict:
    """A combat add of his fight: level 50 elite (rank 1) of his faction, no XP, no loot, both assist flags."""
    return {**_KIT, 'type': creature_type, 'minlevel': LEVEL, 'maxlevel': LEVEL, 'unit_class': 1, 'rank': 1,
            'unit_flags': 0, 'HealthModifier': health_modifier, 'DamageModifier': damage_modifier,
            'detection_range': 0.0, 'lootid': 0, 'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0, 'maxgold': 0,
            'flags_extra': _ADD_FLAGS_EXTRA, 'ScriptName': script, **_heroic_column(entry)}


def _look(spell_id: int, name: str, visual: int, aura_desc: str, notes: str, *, icon: int, duration_ms: int):
    """A DUMMY aura the caster puts on itself (no handler): the look a State visual plays while it is up."""
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(aura_desc, aura_text(aura_desc), instant=True, SpellVisualID_1=visual,
                              AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
    )


def _debuff(spell_id: int, name: str, duration_ms: int, effects: list, desc: str, aura_desc: str, notes: str, *,
            icon: int, mechanic: int = 0, dispel: int = 0, visual: int = 0, attributes: int = ATTR0_AURA_IS_DEBUFF,
            school: School = School.NORMAL, **raw):
    """A debuff he puts on a player (AddAura, a registry rider or a triggered cast): no threat, CHANGE_MAP. The aura
    text is number-free (rule 99)."""
    overrides = kit_raw(desc, aura_text(aura_desc), CastingTimeIndex=1, AttributesEx=ATTR1_NO_THREAT,
                        AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                        AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP, **raw)
    if visual:
        overrides['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, dispel=dispel, mechanic=mechanic, attributes=attributes,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=CAST_RANGE,
        duration_ms=duration_ms, effects=effects, spell_icon_id=icon, notes=notes, raw_overrides=overrides,
    )


# --- creatures -------------------------------------------------------------------------------------------------------

lumbering_dreamwalker_302160 = creature_template(
    LUMBERING_DREAMWALKER, 'Lumbering Dreamwalker',
    **_add(LUMBERING_DREAMWALKER, 'npc_lumbering_dreamwalker_rework', DREAMWALKER_HEALTH_MODIFIER, 1.0),
)
creature_model(LUMBERING_DREAMWALKER, display_id=SH_DREAMWALKER_CDI)

nightmare_whelp_302161 = creature_template(
    NIGHTMARE_WHELP, 'Nightmare Whelp',
    **_add(NIGHTMARE_WHELP, 'npc_shade_nightmare_whelp_rework', WHELP_HEALTH_MODIFIER, ADD_DAMAGE_MODIFIER),
)
creature_model(NIGHTMARE_WHELP, display_id=SH_BROOD_CDI)

nightmare_302162 = creature_template(
    NIGHTMARE, 'Nightmare',
    **_add(NIGHTMARE, 'npc_shade_personal_nightmare_rework', NIGHTMARE_HEALTH_MODIFIER, ADD_DAMAGE_MODIFIER,
           creature_type=TYPE_NOT_SPECIFIED),
)
creature_model(NIGHTMARE, display_id=SH_PERSONAL_NIGHTMARE_CDI)

dream_cloud_302163 = creature_template(
    DREAM_CLOUD, 'Dream Cloud',
    **{**kit_helper(_KIT), 'minlevel': LEVEL, 'maxlevel': LEVEL, 'rank': 0, 'unit_class': 1, 'ScriptName': ''},
)
creature_model(DREAM_CLOUD, display_id=DISPLAY_INVISIBLE_STALKER)

# --- SH1 Deep Slumber cloud ------------------------------------------------------------------------------------------

dream_cloud_224060 = _look(
    224060, 'Dream Cloud', SH_CLOUD, 'A cloud of dreams.',
    f'{_D6}, SH1: the cloud\'s lasting look on its carrier 302163 for the cloud\'s life (the carrier despawns with it; '
    'the 5 yd circle and its 2 s warning are the registry\'s). V\'s Dream Cloud State 94212 (fog x0.9 for the 5 yd '
    'radius; Dream Cloud 70876 is a 16 yd fog). Look only.',
    icon=_ICON_SLEEP, duration_ms=-1,
)

deep_slumber_224061 = _debuff(
    224061, 'Deep Slumber', SLEEP_MS,
    [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_STUN, mechanic=_MECHANIC_SLEEP,
            implicit_target_a=TARGET_UNIT_TARGET_ANY),
     Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
            base_points=-SLEEP_TAKEN_PCT - 1, die_sides=1, misc_value=_SCHOOL_MASK_ALL,
            implicit_target_a=TARGET_UNIT_TARGET_ANY,
            potency_excluded='Deep Slumber: a flat 90% less damage taken, not a damage or heal value')],
    'Asleep in the dream.', 'Asleep. Damage taken greatly reduced.',
    f'{_D6}, SH1: stepping into an armed cloud (heroic: a cloud nobody sleeps in) puts the player to sleep for 2 s '
    '(the 2 s control rule; entered during the Nightmare\'s bar, the script holds it until just past the landing): '
    'a sleep stun (Mechanic 10, so a stun or sleep breaker ends it early) with 90% less damage '
    'taken from every school. The shelter from Waking Nightmare: its 70% registry hit lands as 7%. When it ends (by '
    'time, a breaker or a heroic whelp\'s touch) the script puts on Restless (224062). Also D6H\'s Lull (ShadeFight '
    'PutToSleep). Not dispellable. V\'s Zzz State 94216 (Sleep 700 plays the stun pose).',
    icon=_ICON_SLEEP, mechanic=_MECHANIC_SLEEP, visual=SH_SLEEP,
)

restless_224062 = _debuff(
    224062, 'Restless', RESTLESS_MS,
    [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    'Too restless to sleep.', 'Restless. Cannot sleep, and the dream clouds hurt.',
    f'{_D6}, SH1: after every sleep: a player who is Restless cannot sleep (the clouds no longer shelter them) and '
    'takes 5% a second while inside one (224063). 10 s; heroic 5 s more for every earlier sleep (the script sets the '
    'duration: ShadeOfEranikusLogic.h RestlessMs, the 120 s technical ceiling logged). The Nightmare\'s Soaks bar a '
    'Restless player (Eligibility excludeAuras). No handler; lands through immunities (NO_IMMUNITIES); not '
    'dispellable.',
    icon=_ICON_SLEEP, attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES,
)

restless_hit_224063 = resolve_copy(
    224063, 'Restless', School.NATURE, 'The dream rejects the restless.',
    f'{_D6}, SH1: a Restless player inside a cloud: 5% of the reference row (the tank row on the tank) for each whole '
    'second inside, counted from the moment they are both Restless and inside (RegistryHit, tag 1510; '
    'ShadeOfEranikusLogic.h RestlessClock). No Weakened. Copy of the resolve spell 205004 (Nature).',
    icon=_ICON_SLEEP,
)

# --- SH2 Waking Nightmare --------------------------------------------------------------------------------------------

waking_nightmare_bar_224064 = cast_bar(
    224064, 'Waking Nightmare', NIGHTMARE_CAST_MS, 'Sleep through it.',
    f'{_D6}, SH2: at 22 s of each 30 s cycle (heroic and hard mode too), the 4 s bar with the emote (group 1) and the '
    'yell (group 2). Must land: not kickable (InterruptFlags 0) through the kit\'s BarLatch (rule 86); the landing at '
    '26 s is the fight clock\'s, so a lost bar never skips the hit. Meanwhile one get-in Soak per cloud (tag 1511) '
    'tells the bots to step in 1.5 s before the landing (BM-MA1 ClaimWindow). V\'s SV 94214 (SV 336\'s cast kit with a '
    'red Nightmare impact; 66552 is a fear swirl).',
    icon=_ICON_SLEEP, visual=SH_NIGHTMARE, school=School.SHADOW,
)

waking_nightmare_224065 = resolve_copy(
    224065, 'Waking Nightmare', School.SHADOW, 'A nightmare wakes.',
    f'{_D6}, SH2: as the bar lands, 75% (heroic 120%) of the reference row on every player awake, and 70% on a sleeper '
    '(the sleep\'s 90% cut makes it 7%) (RegistryHit, tag 1519). No Weakened (a large hit). Heroic: each sleeper wakes '
    'with a Nightmare of its own (302162). Copy of the resolve spell 205006 (Shadow).',
    icon=_ICON_SLEEP,
)

# --- SH3 Bellowing Roar ----------------------------------------------------------------------------------------------

bellowing_roar_bar_224066 = spell(
    id=224066, name='Bellowing Roar', school=School.NORMAL, dispel=0, mechanic=0, cast_time_ms=ROAR_CAST_MS,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_ROAR,
    notes=f'{_D6}, SH3: at 12 s of each cycle, a 3 s bar (skipped at 72 and 162 s, where it would land as one of his '
          'sleeps starts: decision 59). Kickable (InterruptFlags 0x08) and silence-preventable (PreventionType 1): '
          'his immunity row 1981 leaves INTERRUPT and SILENCE open. A counted kick is the reward (BarLatch kickable). '
          'Landed: 224067 and the fear 224068 on everyone. The bots\' boss data: interrupt priority 2, every 30 s. '
          'Bellowing Roar 18431\'s look (V SH_ROAR: SV 4939, anim 74 and a shake).',
    raw_overrides=kit_raw('Draws breath for a terrifying roar.', InterruptFlags=_INTERRUPT_KICK,
                          PreventionType=_PREVENTION_SILENCE, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, SpellVisualID_1=SH_ROAR),
)

bellowing_roar_224067 = resolve_copy(
    224067, 'Bellowing Roar', School.NORMAL, 'A terrifying roar.',
    f'{_D6}, SH3: the Roar not kicked: 20% (heroic 40%) of the reference row on everyone (the tank row on the tank) '
    'with the 2 s fear 224068 as the rider (RegistryHit, tag 1512). No Weakened (the fear is the cost). Copy of the '
    'resolve spell 205001 (Physical).',
    icon=_ICON_ROAR,
)

bellowing_roar_fear_224068 = _debuff(
    224068, 'Bellowing Roar', ROAR_FEAR_MS,
    [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_FEAR, mechanic=_MECHANIC_FEAR,
            implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    'Terrifies the target.', 'Fleeing in terror.',
    f'{_D6}, SH3: the Roar\'s rider: feared 2 s (the 2 s control rule). A fear can walk a player into a cloud: asleep '
    'now, Restless at the Nightmare 11 s later (S:1347). Fear breakers work; not dispellable (the kick is the answer).',
    icon=_ICON_ROAR, mechanic=_MECHANIC_FEAR,
)

# --- SH4 Corrosive Breath and Tail Sweep -----------------------------------------------------------------------------

corrosive_breath_look_224069 = self_visual(
    224069, 'Corrosive Breath', SH_CORROSIVE_BREATH,
    f'{_D6}, SH4: his breath\'s look as the 2 s Frontal warning starts (5, 15 and 25 s of each cycle), cast on himself '
    '(triggered; skipped while a bar casts). Acid Breath 12884\'s SV 2619 (V SH_CORROSIVE_BREATH); 12884 itself is '
    'never cast. Look only.',
    icon=_ICON_ACID, school=School.NATURE,
)

corrosive_breath_224070 = resolve_copy(
    224070, 'Corrosive Breath', School.NATURE, 'A gout of corrosive breath.',
    f'{_D6}, SH4: a 60 degree, 20 yd Frontal on his tank (TankExempt: the tank is never hit; the armor cut 224071 is '
    'the tank\'s): 40% (heroic 50%) of the reference row on anyone else in it, with Weakened (tag 1513). Copy of the '
    'resolve spell 205004 (Nature).',
    icon=_ICON_ACID,
)

corrosion_224071 = _debuff(
    224071, 'Corrosion', CORROSION_MS,
    [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_RESISTANCE_PCT,
            base_points=-CORROSION_ARMOR_PCT - 1, die_sides=1, misc_value=_SCHOOL_MASK_NORMAL,
            implicit_target_a=TARGET_UNIT_TARGET_ANY,
            potency_excluded='Corrosion: a flat armor cut, not a damage or heal value')],
    'Armor corroded.', 'Armor corroded.',
    f'{_D6}, SH4: each Corrosive Breath\'s resolve puts this on his victim (AddAura, on the boss\'s clock): armor -33% '
    'for 12 s, refreshed by the next breath 10 s later (one tank, no swap: ride it out, S:1371). Not dispellable.',
    icon=_ICON_SUNDER,
)

tail_sweep_look_224072 = self_visual(
    224072, 'Tail Sweep', SH_TAIL_SWEEP,
    f'{_D6}, SH4: his tail\'s look as the rear cone resolves (10 and 20 s of each cycle), cast on himself (triggered). '
    'V\'s SV 94215 (Tail Sweep 15847\'s SV 3879 with a DustCloud_Land impact); 15847 itself is never cast. Look only.',
    icon=_ICON_TAIL_SWEEP,
)

tail_sweep_224073 = resolve_copy(
    224073, 'Tail Sweep', School.NORMAL, 'A sweep of the tail.',
    f'{_D6}, SH4: a 90 degree, 15 yd cone behind him (`Rear()`), 2 s warning: 40% (heroic 50%) of the reference row '
    '(the tank row on the tank) with Weakened, and each player hit is thrown 10 yd straight away from him (OnHit: '
    'SunkenTempleRework::ThrowFrom on the room\'s floor) (tag 1514). Replaces War Stomp 11876. Copy of the resolve '
    'spell 205001 (Physical).',
    icon=_ICON_TAIL_SWEEP,
)

# --- SH5 Lethargic Poison --------------------------------------------------------------------------------------------

lethargic_poison_224074 = _debuff(
    224074, 'Lethargic Poison', POISON_MS,
    [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_points=POISON_TICK_HUNDREDTHS - 1,
            die_sides=1, amplitude=POISON_TICK_MS, implicit_target_a=TARGET_UNIT_TARGET_ANY,
            potency_excluded=_PERCENT_EXCLUDED),
     Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_POWER_COST_SCHOOL_PCT, base_points=POISON_COST_PCT - 1,
            die_sides=1, misc_value=_SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_TARGET_ANY,
            potency_excluded='Lethargic Poison: abilities cost double, not a damage or heal value')],
    'A lethargic poison.', 'Poisoned. Abilities cost more.',
    f'{_D6}, SH5: at 27 s of each cycle on two random players (the tank included, rule 16): 4% of the reference row '
    'every 3 s for 15 s (the kit\'s spell_dungeon_refflat_periodic: 400 hundredths, MiscValueB the same; the tank row '
    'on a tank) and abilities cost double (power cost +100%, every school). A Poison: the bots\' boss data lists it as '
    'a dispel (priority 1, a reward, not a must). The Jade green tint State 90812 (V SH_POISON_TINT); the impact '
    '224075 beside it.',
    icon=_ICON_POISON, dispel=int(DispelType.POISON), visual=SH_POISON_TINT, school=School.NATURE,
    EffectMiscValueB_1=POISON_TICK_HUNDREDTHS, DefenseType=_DEFENSE_MAGIC,
    AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS,
)
scripted_by(lethargic_poison_224074, _PERCENT_PERIODIC)

lethargic_poison_impact_224075 = spell(
    id=224075, name='Lethargic Poison', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=CAST_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_POISON,
    notes=f'{_D6}, SH5: the poison\'s impact on each poisoned player (cast by him, triggered, with 224074). '
          'Poison_Impact_Chest SV 5100 (V SH_POISON_IMPACT). Visual only (DO_NOT_DISPLAY | DO_NOT_LOG).',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=SH_POISON_IMPACT, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=ATTR3_ALWAYS_HIT | ATTR3_NOT_A_PROC,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- SH6 The Dreamer Sleeps ------------------------------------------------------------------------------------------

dreamer_sleeps_224076 = _look(
    224076, 'The Dreamer Sleeps', SH_SLEEP, 'He sleeps, and something walks out of his dream.',
    f'{_D6}, SH6: at 30 s, then every 45 s, he sinks into sleep for 10 s (the emote, group 3): this look on himself '
    '(triggered), taken off at his wake. He can be hit the whole time and still casts (S:1351); he does not melee '
    'while it is up. V\'s Zzz State 94216 ([unverified] the stand state on the Shade). Look only.',
    icon=_ICON_SLEEP, duration_ms=DREAMER_SLEEP_MS,
)

dream_pulse_224077 = resolve_copy(
    224077, 'Dream Pulse', School.NATURE, 'The dream spills out.',
    f'{_D6}, SH6: while the Lumbering Dreamwalker (302160) lives: 10% (heroic 15%) of the reference row on everyone '
    'every 3 s (RegistryHit, tag 1522). No Weakened. Copy of the resolve spell 205004 (Nature).',
    icon=_ICON_SLEEP,
)

dream_returns_224078 = spell(
    id=224078, name='The Dream Returns', school=School.NATURE, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL, base_points=0, die_sides=0, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded=_SCRIPT_AMOUNT)],
    spell_icon_id=_ICON_HEAL,
    notes=f'{_D6}, SH6: a Dreamwalker still standing at his wake is taken back (despawned; the yell, group 4) and he '
          'heals 5% of his maximum health (the script\'s amount, CastCustomSpell on himself, triggered); twice at most '
          'on normal, no cap on heroic. No look of its own.',
    raw_overrides=kit_raw('The dream returns to him.', instant=True, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS | ATTR3_NOT_A_PROC,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- SH7 heroic: the times slept -------------------------------------------------------------------------------------

slept_224079 = _debuff(
    224079, 'Slept', -1,
    [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    'Has slept through the nightmare.',
    'Has slept in the dream. Restless lasts longer, and the nightmare that follows grows.',
    f'{_D6}, SH7 heroic: a stack for each sleep this pull (DungeonKit::AddStacks from the boss): the heroic Soak\'s '
    'order (the least slept claim first) and the player\'s own count of what the next sleep costs (Restless 5 s '
    'longer, the personal Nightmare 2,000 bigger, each per stack). The whole pull; removed at the fight\'s end. No '
    'handler; lands through immunities; not dispellable.',
    icon=_ICON_SLEEP, attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, CumulativeAura=SLEPT_STACK_CAP,
)

# --- texts (hand SQL in rev_shade_of_eranikus_sunken_temple.sql, rendered by _common.creature_text_sql;
# ShadeOfEranikusLogic.h ShadeOfEranikusTexts names the groups). Group 0 is his stock pull yell (kept, never rendered
# here); D6 owns groups 0-9, D6H 10 and up. ----------------------------------------------------------------------------

TEXT_COMMENT = 'Shade of Eranikus (Sunken Temple build D6)'
TEXTS = [
    boss_emote(1, '%s begins to cast Waking Nightmare. Sleep through it!'),
    yell(2, 'You will not wake from this.'),
    boss_emote(3, '%s sinks into slumber. Something walks out of his dream!'),
    yell(4, 'The dream returns to me.'),
    # Heroic, a sleeper wakes: names the sleeper (Talk's target, $n), so not boss_emote's "%s " lead.
    {**yell(5, '$n wakes, and the nightmare wakes with them.'), 'type': TEXT_TYPE_BOSS_EMOTE},
    say(6, 'Ysera... I kept the watch.'),
]
