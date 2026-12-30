"""
Sunken Temple build D4, Jammal'an the Prophet (5710) and Ogom the Wretched (5711), "The Prophet and the Wretched"
(.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md s3.5 D4, s3.6; build spec
docs/dungeons/sunken-temple-rework.md, Jammal'an and Ogom, S:926-1117, Build spec S:1089). WP-D4 owns this file: its
spells sit in 223860-223959, its creatures in 302145-302149 (none used; modules/mod-dungeon-bosses
src/SunkenTemple/SunkenTempleRework.h; JammalanOgomLogic.h names the same ids; the texts and the stock SmartAI rows are
the core SQL rev rev_jammalan_ogom_sunken_temple.sql).

- 5710 Jammal'an the Prophet: WP-S0's binding below (boss_binding: the boss script, SmartAI off, the s3.6 normal
  HealthModifier, immunity 1981 (-325 less INTERRUPT and SILENCE, the S0 rev's row), INSTANCE_BIND with both assist
  flags, detection 12): paladin 50 base 1,772 x 84.651 = 150,002; the stock DamageModifier, level, rank and faction
  stay. As the survivor the script raises him to 230,000 (heroic 275,000).
- 5711 Ogom the Wretched: WP-S0's binding below (boss_binding: the boss script, SmartAI off, the s3.6 normal
  HealthModifier, immunity 1981 (stock -127; the S0 rev's row), INSTANCE_BIND with both assist flags, detection 12):
  paladin 49 base 1,710 x 87.720 = 150,002; the stock DamageModifier, level, rank and faction stay.

One creature_template_columns call per entry (never declare it twice). Encounter 488 is credited by spell 224500
(instance.py) when the second of the two dies (the script skips BossAI's DONE at the first death and leaves that corpse
lootless); the instance clears their stock IMMUNE_TO_PC (FS flag 11).

Spells. The hits are dungeon copies of the mod-boss-mechanics resolve spell (the registry's percent of the reference
row; Devoured scales them in the script, as the copies ignore caster modifiers); the DoTs are the kit's generic percent
spell (spell_dungeon_refflat_periodic: hundredths, heroic in EffectMiscValueB; Devoured grows a landed DoT with
AuraEffect::ChangeAmount):

  223860  Smite                 Jammal'an's 2 s kickable bar on the tank, every 12 s (SV 128)
  223861  Smite                 the landed hit, 25% (heroic 60%) of the tank row, Holy
  223862  Holy Nova             the 6 yd circle's impact, 40% (heroic 50%), Weakened, Holy
  223863  Holy Nova             the lasting circle's burst, 10% every 2 s for 12 s, Holy
  223864  Holy Nova             the lasting circle's look: holyzone SV 94230, 14 s (a dynamic object, visual only)
  223865  Holy Fire             12 s Magic DoT, 4% (heroic 6%) every 2 s (SV 3400 + gold tint 90803)
  223866  Shadow Bolt           Ogom's 2 s kickable bar on a random player, every 4 s (the kick a reward)
  223867  Shadow Bolt           the landed bolt, 10%, Shadow
  223868  Agonizing Weakness    16 s curse, 4% every 2 s, damage done down 25% (SV 824)
  223869  Draining...           Jammal'an's 4 s cast at Ogom's corpse (SV 12656)
  223870  Eating...             Ogom's 4 s cast at the Prophet's corpse (SV 5724)
  223871  Shadow Sermon: Pain   normal: 16 s Magic DoT, 3% every 2 s (SV 71)
  223872  Shadow Sermon: Pain   heroic: 20 s, 6% every 2 s
  223873  Psychic Scream        the 2.5 s bar (not kickable)
  223874  Psychic Scream        the 2 s fear on a player still within 15 yd (the tank exempt)
  223875  Psychic Scream        the 15 yd ring at the scream (SV 94213)
  223876  Mass Penance          the 3 s channel (SV 10980; not kickable)
  223877  Mass Penance          a pulse on everyone, 10% (heroic 15%) a second, Holy
  223878  Holy Strike           Ogom's strike on the tank: weapon damage as Holy, 50% more Holy taken 30 s
  223879  Consecration          the 10 yd look under Ogom, 60 s (SV 5600; a dynamic object, visual only)
  223880  Consecration          a tick, 10% (heroic 20%) a second, the tank 15% (heroic 30%), Holy
  223881  Divine Storm          the 2 s bar (not kickable)
  223882  Divine Storm          the storm on Ogom as everyone lands (SV 12006)
  223883  Divine Storm          the hit on everyone, 30% (heroic 40%), Holy
  223884  Hammers of Justice    2 s stun, Magic (SV 322)
  223885  Devoured              heroic: 20% more damage done a stack, no design cap (counter 255)
  223886  Shadowform            Jammal'an's stage 2 look (SV 3619)
  223887  Light of the Prophet  Ogom's stage 2 look (gold tint 90803)
  223888  Mass Penance          a pulse's holy bolt from Jammal'an to each player (SV 10982, look only)
  223889-223959 spare.

Visual ids are the VISUALS-REPORT picks (VR "Jammal'an and Ogom"; JammalanOgomLogic.h Look), imported from ._visuals
(JO_*). The Psychic Scream fear carries no visual (SV 247 is on the do-not-wire list; the fear itself shows).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY, ATTR0_DO_NOT_LOG, ATTR0_IS_ABILITY, ATTR1_NO_THREAT, ATTR2_IGNORE_LINE_OF_SIGHT,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_template_columns, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    aura_text,
    boss_binding,
    boss_emote,
    cast_bar,
    kit_raw,
    resolve_copy,
    self_visual,
    yell,
)
from ._visuals import (
    JO_CANNIBALIZE, JO_CONSECRATION, JO_CURSE_OF_AGONY, JO_DIVINE_STORM, JO_DRAIN_SOUL, JO_HAMMER_OF_JUSTICE,
    JO_HOLY_FIRE, JO_HOLY_FIRE_TINT, JO_NOVA_ZONE, JO_OGOM_TINT, JO_PENANCE, JO_PENANCE_BOLT, JO_PSYCHIC_SCREAM,
    JO_SHADOW_WORD_PAIN, JO_SHADOWFORM, JO_SMITE,
)

JAMMALAN = 5710
OGOM = 5711

jammalan_5710 = creature_template_columns(JAMMALAN, **boss_binding(JAMMALAN))
ogom_5711 = creature_template_columns(OGOM, **boss_binding(OGOM))

_D4 = "Sunken Temple build WP-D4 (Jammal'an and Ogom)"

# --- ids (JammalanOgomLogic.h JammalanOgomSpells: kSpellSlice.first + n; lib/test_sunk_jammalan_ogom.py pins both) ---

SPELL_SMITE_BAR = 223860
SPELL_SMITE_HIT = 223861
SPELL_NOVA_HIT = 223862
SPELL_NOVA_BURST = 223863
SPELL_NOVA_ZONE = 223864
SPELL_HOLY_FIRE = 223865
SPELL_BOLT_BAR = 223866
SPELL_BOLT_HIT = 223867
SPELL_WEAKNESS = 223868
SPELL_DRAINING = 223869
SPELL_EATING = 223870
SPELL_SERMON = 223871
SPELL_SERMON_H = 223872
SPELL_SCREAM_BAR = 223873
SPELL_SCREAM_FEAR = 223874
SPELL_SCREAM_RING = 223875
SPELL_PENANCE = 223876
SPELL_PENANCE_HIT = 223877
SPELL_HOLY_STRIKE = 223878
SPELL_CONSECRATION_ZONE = 223879
SPELL_CONSECRATION_HIT = 223880
SPELL_STORM_BAR = 223881
SPELL_STORM_LOOK = 223882
SPELL_STORM_HIT = 223883
SPELL_HAMMER = 223884
SPELL_DEVOURED = 223885
SPELL_SHADOWFORM = 223886
SPELL_OGOM_LIGHT = 223887
SPELL_PENANCE_BOLT = 223888
SPELLS_USED = 29

# --- numbers (JammalanOgomLogic.h Tune; lib/test_sunk_jammalan_ogom.py pins each against the header) ---------------

SMITE_CAST_MS = 2000                # Tune::kSmiteCastMs
BOLT_CAST_MS = 2000                 # Tune::kBoltCastMs
NOVA_RADIUS_YD = 6.0                # Tune::kNovaRadiusYd
NOVA_LOOK_MS = 14000                # Tune::kNovaLookMs (the 2 s warning and the 12 s circle)
HOLY_FIRE_MS = 12000                # Tune::kHolyFireMs
HOLY_FIRE_TICK_MS = 2000            # Tune::kHolyFireTickMs
HOLY_FIRE_HUNDREDTHS = 400          # Tune::kHolyFireHundredths normal (4%)
HOLY_FIRE_HUNDREDTHS_HEROIC = 600   # Tune::kHolyFireHundredths heroic (6%)
WEAKNESS_MS = 16000                 # Tune::kWeaknessMs
WEAKNESS_TICK_MS = 2000             # Tune::kWeaknessTickMs
WEAKNESS_HUNDREDTHS = 400           # Tune::kWeaknessHundredths (4%, both)
WEAKNESS_DAMAGE_DONE_PCT = -25      # Tune::kWeaknessDamageDonePct
DEVOUR_CAST_MS = 4000               # Tune::kDevourCastMs
SERMON_MS = 16000                   # Tune::kSermonMs normal
SERMON_MS_HEROIC = 20000            # Tune::kSermonMs heroic
SERMON_TICK_MS = 2000               # Tune::kSermonTickMs
SERMON_HUNDREDTHS = 300             # Tune::kSermonHundredths normal (3%)
SERMON_HUNDREDTHS_HEROIC = 600      # Tune::kSermonHundredths heroic (6%)
SCREAM_CAST_MS = 2500               # Tune::kScreamCastMs
SCREAM_FEAR_MS = 2000               # Tune::kScreamFearMs
PENANCE_MS = 3000                   # Tune::kPenanceMs
PENANCE_BOLT_SPEED = 40.0           # the stock bolt's (Penance 47666)
HOLY_STRIKE_MS = 30000              # Tune::kHolyStrikeMs
HOLY_STRIKE_TAKEN_PCT = 50          # Tune::kHolyStrikeTakenPct
HOLY_STRIKE_WEAPON_PCT = 100        # Tune::kHolyStrikeWeaponPct
CONSECRATION_RADIUS_YD = 10.0       # Tune::kConsecrationRadiusYd
CONSECRATION_MS = 60000             # Tune::kConsecrationMs
STORM_CAST_MS = 2000                # Tune::kStormCastMs
HAMMER_MS = 2000                    # Tune::kHammerMs
DEVOURED_PCT = 20                   # Tune::kDevouredDamagePct
STACK_LIMIT = 255                   # CumulativeAura: the client's counter (the script holds the ceiling, 60)
SCHOOL_MASK_ALL = 127
SCHOOL_MASK_HOLY = 2

# Stock icons (Spell.dbc SpellIconID of the named spell; read from the stock DBC 2026-12-19).
_ICON_SMITE = 237                   # Smite 585
_ICON_HOLY_NOVA = 1874              # Holy Nova 15237
_ICON_HOLY_FIRE = 156               # Holy Fire 14914
_ICON_SHADOW_BOLT = 213             # Shadow Bolt 686
_ICON_CURSE = 544                   # Curse of Agony 980
_ICON_DRAIN_SOUL = 113              # Drain Soul 1120
_ICON_CANNIBALIZE = 146             # Cannibalize 20578
_ICON_SWP = 234                     # Shadow Word: Pain 589
_ICON_SCREAM = 1488                 # Psychic Scream 8122
_ICON_PENANCE = 2818                # Penance 47540
_ICON_HOLY_STRIKE = 25              # Holy Strike 13953
_ICON_CONSECRATION = 51             # Consecration 26573
_ICON_DIVINE_STORM = 3027           # Divine Storm 53385
_ICON_HAMMER = 302                  # Hammer of Justice 853
_ICON_SHADOWFORM = 1552             # Shadowform 15473
_ICON_WRATH = 2168                  # Avenging Wrath 31884

_ATTR1_IS_CHANNELED = 0x00000004
_ATTR2_CAN_TARGET_DEAD = 0x00000001
_INTERRUPT_FLAGS_STANDARD = 15      # movement, pushback, interrupt, auto-attack: a kickable cast
_PREVENTION_SILENCE = 1
_PREVENTION_PACIFY = 2
_DISPEL_MAGIC = 1
_DISPEL_CURSE = 2
_DEFENSE_MAGIC = 1
_DEFENSE_MELEE = 2
_MECHANIC_FEAR = 5
_MECHANIC_STUN = 12
_TARGET_DEST_DYNOBJ_ENEMY = 28
_TARGET_FLAG_DEST_LOCATION = 0x40
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # leaving the temple drops it

_FIXED_PCT = f'{_D4}: a flat percent of a stat, not a damage or heal value'
_SCRIPT_REFFLAT = (f'{_D4}: a percent of the reference row (hundredths in the value, heroic in EffectMiscValueB) '
                   'through spell_dungeon_refflat_periodic (DungeonKit::RefFlatOn)')

# --- texts (rule 99: yells type 14, boss emotes type 41; hand SQL in rev_jammalan_ogom_sunken_temple.sql, rendered by
# _common.creature_text_sql; boss_jammalan_ogom_rework.cpp JammalanTexts / OgomTexts name the groups) ---------------

JAMMALAN_TEXT_COMMENT = "Jammal'an the Prophet (Sunken Temple build D4)"
JAMMALAN_TEXTS = [
    yell(0, 'The Soulflayer comes!'),
    yell(1, 'Join us!'),
    boss_emote(2, "%s tears the soul from Ogom's body!"),
    boss_emote(3, '%s begins a Mass Penance!'),
    yell(4, 'Hakkar shall live again!'),
]
OGOM_TEXT_COMMENT = 'Ogom the Wretched (Sunken Temple build D4)'
OGOM_TEXTS = [
    boss_emote(0, "%s falls upon the Prophet's body and begins to eat!"),
    yell(1, 'His light... mine now. Mine!'),
    boss_emote(2, '%s raises a Divine Storm!'),
    yell(3, 'Still... hungry...'),
]


# --- helpers ----------------------------------------------------------------------------------------------------------

def _kick_bar(spell_id: int, name: str, school: School, cast_ms: int, icon: int, visual: int, desc: str, notes: str):
    """A kickable bar at a unit (InterruptFlags standard, PreventionType silence); the landed bar is the script's
    registry hit."""
    raw = kit_raw(desc, InterruptFlags=_INTERRUPT_FLAGS_STANDARD, PreventionType=_PREVENTION_SILENCE,
                  AttributesEx=ATTR1_NO_THREAT)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=40.0, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _dot(spell_id: int, name: str, school: School, dispel: int, duration_ms: int, tick_ms: int, hundredths: int,
         hundredths_heroic: int, icon: int, visual: int, desc: str, aura_desc: str, notes: str, *,
         extra: tuple = (), visual_2: int = 0):
    """A DoT of the fight: a percent of the reference row every tick through spell_dungeon_refflat_periodic (the tank
    row on the tank), ignoring his modifiers (Devoured grows it in the script). `extra` effects ride along."""
    raw = kit_raw(desc, aura_desc, CastingTimeIndex=1, DefenseType=_DEFENSE_MAGIC, SpellVisualID_1=visual,
                  AttributesEx=ATTR1_NO_THREAT, AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS,
                  AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP,
                  EffectMiscValueB_1=hundredths_heroic)
    if visual_2:
        raw['SpellVisualID_2'] = visual_2
    s = spell(
        id=spell_id, name=name, school=school, dispel=dispel, mechanic=0, attributes=ATTR0_AURA_IS_DEBUFF,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_points=hundredths,
                        die_sides=0, amplitude=tick_ms, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                        potency_excluded=_SCRIPT_REFFLAT), *extra],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )
    scripted_by(s, 'spell_dungeon_refflat_periodic')
    return s


def _ground_look(spell_id: int, name: str, radius: float, duration_ms: int, visual: int, icon: int, notes: str):
    """A ground look the boss casts (triggered) at a spot (CastSpell(x, y, z)): a dynamic object carrying the visual
    (the Stratholme Plagued Grain precedent). Its DUMMY aura does nothing; the registry owns the hits. His death or
    the wipe takes it with him."""
    return spell(
        id=spell_id, name=name, school=School.HOLY, attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=duration_ms,
        effects=[Effect(type=EffectType.PERSISTENT_AREA_AURA, apply_aura=AuraType.DUMMY,
                        implicit_target_a=_TARGET_DEST_DYNOBJ_ENEMY, radius_yards=radius)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, Targets=_TARGET_FLAG_DEST_LOCATION,
                              InterruptFlags=0, PreventionType=0, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _devour_cast(spell_id: int, name: str, visual: int, icon: int, desc: str, notes: str):
    """The survivor's 4 s cast at the partner's corpse (CAN_TARGET_DEAD): the look and the bar only; the script raises
    him at the 4 s mark whatever the cast does. Not interruptible."""
    return spell(
        id=spell_id, name=name, school=School.SHADOW, dispel=0, mechanic=0, cast_time_ms=DEVOUR_CAST_MS,
        cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, InterruptFlags=0, PreventionType=0, SpellVisualID_1=visual,
                              AttributesEx=ATTR1_NO_THREAT, AttributesEx2=_ATTR2_CAN_TARGET_DEAD |
                              ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _look(spell_id: int, name: str, visual: int, icon: int, notes: str):
    """A lasting look on the survivor for the rest of the fight (a DUMMY aura carrying a state visual)."""
    return spell(
        id=spell_id, name=name, school=School.HOLY, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


# --- Smite (Jammal'an, stage 1; heroic also his stage 2) --------------------------------------------------------------

smite_bar_223860 = _kick_bar(
    SPELL_SMITE_BAR, 'Smite', School.HOLY, SMITE_CAST_MS, _ICON_SMITE, JO_SMITE, 'Smites an enemy with holy light.',
    f'{_D4}: Smite, a 2 s bar on his victim (the tank) every 12 s from 6 s (stage 1; heroic also his stage 2). '
    'Kickable (InterruptFlags standard, PreventionType silence): the fight\'s kick (kick order 2); a landed bar is the '
    'registry hit 223861. SV 128 (Smite 585).',
)

smite_hit_223861 = resolve_copy(
    SPELL_SMITE_HIT, 'Smite', School.HOLY, 'Holy light sears the target.',
    f'{_D4}: the landed Smite on its target, 25% (heroic 60%) of the reference row (the tank row on the tank) times '
    'Devoured (heroic, by the script). Tag 1471 (a Smite not kicked). Resolve copy (Holy).',
    icon=_ICON_SMITE,
)

# --- Holy Nova (Jammal'an, stage 1 every 12 s and his stage 2 cycle at 3 and 15; heroic Ogom's stage 2) ------------

nova_hit_223862 = resolve_copy(
    SPELL_NOVA_HIT, 'Holy Nova', School.HOLY, 'Holy light bursts from the ground.',
    f'{_D4}: Holy Nova\'s impact: a 6 yd circle under a random player (the tank included) after a 2 s warning, 40% '
    '(heroic 50%) of the reference row (the tank row on the tank), Weakened. Tag 1470. Resolve copy (Holy).',
    icon=_ICON_HOLY_NOVA,
)

nova_burst_223863 = resolve_copy(
    SPELL_NOVA_BURST, 'Holy Nova', School.HOLY, 'The holy ground keeps bursting.',
    f'{_D4}: the circle stays 12 s and bursts every 2 s: 10% of the reference row on everyone inside (the kit\'s '
    'linger with its Standing in It slow). Tag 1470. Resolve copy (Holy).',
    icon=_ICON_HOLY_NOVA,
)

nova_zone_223864 = _ground_look(
    SPELL_NOVA_ZONE, 'Holy Nova', NOVA_RADIUS_YD, NOVA_LOOK_MS, JO_NOVA_ZONE, _ICON_HOLY_NOVA,
    f'{_D4}: the circle\'s look, cast by the boss (triggered) at the circle\'s spot as it is registered: a dynamic '
    'object with SV 94230, the shipped 6 yd holyzone as a PersistentAreaKit (a State such as 90509 never shows on a '
    'dynamic object; SV 3643 is a one-shot and on the do-not-wire list) for the 2 s warning and the 12 s circle. '
    'Visual only.',
)

# --- Holy Fire (Jammal'an, stage 1; heroic both stage 2s) -------------------------------------------------------------

holy_fire_223865 = _dot(
    SPELL_HOLY_FIRE, 'Holy Fire', School.HOLY, _DISPEL_MAGIC, HOLY_FIRE_MS, HOLY_FIRE_TICK_MS, HOLY_FIRE_HUNDREDTHS,
    HOLY_FIRE_HUNDREDTHS_HEROIC, _ICON_HOLY_FIRE, JO_HOLY_FIRE,
    'Burns the target with holy fire every $t1 sec.', aura_text('Burning with holy fire.'),
    f'{_D4}: every 15 s from 8 s on two random players (the tank included) / heroic everyone: 4% (heroic 6%: '
    'EffectMiscValueB) of the reference row every 2 s for 12 s. Magic: dispel priority 2. SV 3400 (a one-shot column) '
    'with the gold tint 90803 as the second visual (VR).',
    visual_2=JO_HOLY_FIRE_TINT,
)

# --- Shadow Bolt (Ogom, stage 1; heroic both stage 2s) ----------------------------------------------------------------

bolt_bar_223866 = _kick_bar(
    SPELL_BOLT_BAR, 'Shadow Bolt', School.SHADOW, BOLT_CAST_MS, _ICON_SHADOW_BOLT, 0,
    'Sends a shadowy bolt at an enemy.',
    f'{_D4}: Shadow Bolt, a 2 s bar on a random player (the tank included) every 4 s from 2 s (Ogom stage 1; heroic '
    'both stage 2s). Kickable: a reward (kick order 1, below Smite). No visual (none picked by the VR); the landed bar '
    'is the registry hit 223867.',
)

bolt_hit_223867 = resolve_copy(
    SPELL_BOLT_HIT, 'Shadow Bolt', School.SHADOW, 'A bolt of shadow.',
    f'{_D4}: the landed Shadow Bolt, 10% of the reference row (the tank row on the tank) times Devoured. Tag 1477. '
    'Resolve copy (Shadow).',
    icon=_ICON_SHADOW_BOLT,
)

# --- Agonizing Weakness (Ogom, stage 1; heroic both stage 2s) ---------------------------------------------------------

weakness_223868 = _dot(
    SPELL_WEAKNESS, 'Agonizing Weakness', School.SHADOW, _DISPEL_CURSE, WEAKNESS_MS, WEAKNESS_TICK_MS,
    WEAKNESS_HUNDREDTHS, WEAKNESS_HUNDREDTHS, _ICON_CURSE, JO_CURSE_OF_AGONY,
    'Deals Shadow damage every $t1 sec and reduces damage done by $s2%.',
    aura_text('Taking Shadow damage over time. Damage done reduced.'),
    f'{_D4}: every 15 s from 10 s on a random player (the tank included): 4% of the reference row every 2 s for 16 s '
    'and 25% less damage done. Curse: dispel priority 1. SV 824 (Curse of Agony 980).',
    extra=(Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE,
                  base_points=WEAKNESS_DAMAGE_DONE_PCT, die_sides=0, misc_value=SCHOOL_MASK_ALL,
                  implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_FIXED_PCT),),
)

# --- the devouring ----------------------------------------------------------------------------------------------------

draining_223869 = _devour_cast(
    SPELL_DRAINING, 'Draining...', JO_DRAIN_SOUL, _ICON_DRAIN_SOUL, "Draws the soul from Ogom's body.",
    f'{_D4}: Ogom dead first: Jammal\'an casts this 4 s at the corpse (yell "Join us!", boss emote), then rises to '
    'the survivor\'s 230,000 (heroic 275,000), full, and his stage 2 list starts. SV 12656 (SoulFunnel, the purple '
    'chain). Not interruptible.',
)

eating_223870 = _devour_cast(
    SPELL_EATING, 'Eating...', JO_CANNIBALIZE, _ICON_CANNIBALIZE, "Feeds on the Prophet's body.",
    f'{_D4}: Jammal\'an dead first: Ogom casts this 4 s at the corpse (boss emote, yell), then rises to the '
    'survivor\'s health, full, and his stage 2 list starts. SV 5724 (the eating anim 203). Not interruptible.',
)

# --- Shadow Sermon: Pain (Jammal'an's stage 2, 6 s of the 25 s cycle) -------------------------------------------------

sermon_223871 = _dot(
    SPELL_SERMON, 'Shadow Sermon: Pain', School.SHADOW, _DISPEL_MAGIC, SERMON_MS, SERMON_TICK_MS, SERMON_HUNDREDTHS,
    SERMON_HUNDREDTHS, _ICON_SWP, JO_SHADOW_WORD_PAIN, 'Deals Shadow damage every $t1 sec.',
    aura_text('Taking Shadow damage over time.'),
    f'{_D4}: normal. Three random players (the tank included) at 6 s of his 25 s cycle: 3% of the reference row every '
    '2 s for 16 s. Magic: dispel priority 3. SV 71 (Shadow Word: Pain 589).',
)

sermon_h_223872 = _dot(
    SPELL_SERMON_H, 'Shadow Sermon: Pain', School.SHADOW, _DISPEL_MAGIC, SERMON_MS_HEROIC, SERMON_TICK_MS,
    SERMON_HUNDREDTHS_HEROIC, SERMON_HUNDREDTHS_HEROIC, _ICON_SWP, JO_SHADOW_WORD_PAIN,
    'Deals Shadow damage every $t1 sec.', aura_text('Taking Shadow damage over time.'),
    f'{_D4}: heroic. Everyone at 6 s of his 25 s cycle: 6% of the reference row every 2 s for 20 s (the longer '
    'duration is why it is its own spell). Magic: dispel priority 3. SV 71.',
)

# --- Psychic Scream (Jammal'an's stage 2, 12 s of the cycle) ----------------------------------------------------------

scream_bar_223873 = cast_bar(
    SPELL_SCREAM_BAR, 'Psychic Scream', SCREAM_CAST_MS, 'Gathers a terrifying scream.',
    f'{_D4}: the 2.5 s bar at 12 s of his cycle; the registry RunOut (15 yd from him, tag 1472) resolves with it: '
    'everyone but the tank still within 15 yd is feared 2 s (223874). Not interruptible. The ring is 223875 at the '
    'bar\'s end.',
    icon=_ICON_SCREAM, school=School.SHADOW,
)

scream_fear_223874 = spell(
    id=SPELL_SCREAM_FEAR, name='Psychic Scream', school=School.SHADOW, dispel=0, mechanic=_MECHANIC_FEAR,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=SCREAM_FEAR_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_FEAR, mechanic=_MECHANIC_FEAR,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_SCREAM,
    notes=f'{_D4}: the Scream RunOut\'s rider: feared 2 s (a player still within 15 yd of him at the bar\'s end; the '
          'tank is exempt). Not dispellable (the run-out is the answer). No visual: the stock ring SV 247 is on the '
          'do-not-wire list.',
    raw_overrides=kit_raw('Terrifies the target.', aura_text('Fleeing in terror.'), CastingTimeIndex=1,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

scream_ring_223875 = self_visual(
    SPELL_SCREAM_RING, 'Psychic Scream', JO_PSYCHIC_SCREAM,
    f'{_D4}: the scream\'s look on him as the bar ends: SV 94213 (SV 247 with its ring at x7.4: 15 yd). Look only.',
    icon=_ICON_SCREAM, school=School.SHADOW,
)

# --- Mass Penance (Jammal'an's stage 2, 20 s of the cycle) ------------------------------------------------------------

penance_223876 = spell(
    id=SPELL_PENANCE, name='Mass Penance', school=School.HOLY, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=PENANCE_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_PENANCE,
    notes=f'{_D4}: his 3 s channel at 20 s of his cycle (boss emote line 3): the script hits everyone each second, 10% '
          '(heroic 15%) of the reference row (223877; the third pulse with the channel\'s end). Not kickable '
          '(InterruptFlags 0, ChannelInterruptFlags 0). SV 10980 (the hands; the bolts are 223888).',
    raw_overrides=kit_raw('Channels holy light over all enemies.', aura_text('Channeling a Mass Penance.'),
                          CastingTimeIndex=1, InterruptFlags=0, ChannelInterruptFlags=0, PreventionType=0,
                          SpellVisualID_1=JO_PENANCE, AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

penance_hit_223877 = resolve_copy(
    SPELL_PENANCE_HIT, 'Mass Penance', School.HOLY, 'Holy light strikes every enemy.',
    f'{_D4}: a Mass Penance pulse on everyone: 10% (heroic 15%) of the reference row (the tank row on the tank) times '
    'Devoured, three a channel. Tag 1477. Resolve copy (Holy).',
    icon=_ICON_PENANCE,
)

penance_bolt_223888 = spell(
    id=SPELL_PENANCE_BOLT, name='Mass Penance', school=School.HOLY, dispel=0, mechanic=0,
    attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_PENANCE,
    notes=f'{_D4}: with each Mass Penance pulse he casts one at every player (triggered): SV 10982 (Penance 47666: the '
          'holy bolt and its chest impact). Look only: the damage is 223877.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=JO_PENANCE_BOLT, Speed=PENANCE_BOLT_SPEED,
                          AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- Holy Strike (Ogom's stage 2, 2 s of the 20 s cycle) --------------------------------------------------------------

holy_strike_223878 = spell(
    id=SPELL_HOLY_STRIKE, name='Holy Strike', school=School.HOLY, dispel=0, mechanic=0,
    attributes=ATTR0_IS_ABILITY | ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=HOLY_STRIKE_MS,
    effects=[Effect(type=EffectType.WEAPON_PERCENT_DAMAGE, weapon_potency=HOLY_STRIKE_WEAPON_PCT,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                    base_points=HOLY_STRIKE_TAKEN_PCT, die_sides=0, misc_value=SCHOOL_MASK_HOLY,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_FIXED_PCT)],
    spell_icon_id=_ICON_HOLY_STRIKE,
    notes=f'{_D4}: at 2 s of his cycle on his victim (the tank), cast triggered: 100% weapon damage as Holy (the '
          'spell\'s school; WEAPON_PERCENT_DAMAGE, weapon_potency 100: the potency lint takes no flat weapon bonus) '
          'and 50% more Holy damage taken for 30 s (the next strike refreshes it). Not dispellable. No visual (no '
          'source, VR gap 13): the debuff icon.',
    raw_overrides=kit_raw('Inflicts $s1% weapon damage as Holy and increases Holy damage taken by $s2%.',
                          aura_text('Holy damage taken increased.'), instant=True, DefenseType=_DEFENSE_MELEE,
                          PreventionType=_PREVENTION_PACIFY, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

# --- Consecration (Ogom's stage 2, 5 s of the cycle) ------------------------------------------------------------------

consecration_zone_223879 = _ground_look(
    SPELL_CONSECRATION_ZONE, 'Consecration', CONSECRATION_RADIUS_YD, CONSECRATION_MS, JO_CONSECRATION,
    _ICON_CONSECRATION,
    f'{_D4}: the 10 yd look under Ogom for 60 s, cast by him (triggered) at his spot: a dynamic object with SV 5600 '
    '(PersistentAreaKit consecration_impact_base, 23.2 yd across; a 10 yd radius fits). Visual only: the registry\'s '
    'persistent circle (tag 1473) owns the ticks.',
)

consecration_hit_223880 = resolve_copy(
    SPELL_CONSECRATION_HIT, 'Consecration', School.HOLY, 'The consecrated ground burns.',
    f'{_D4}: a Consecration tick every second for 60 s on everyone inside its 10 yd: 10% (heroic 20%) of the '
    'reference row, the tank 15% (heroic 30%) of the tank row, times Devoured; the kit\'s Standing in It slow rides '
    'every tick. The tank drags him out. Tag 1473. Resolve copy (Holy).',
    icon=_ICON_CONSECRATION,
)

# --- Divine Storm (Ogom's stage 2, 12 s of the cycle) -----------------------------------------------------------------

storm_bar_223881 = cast_bar(
    SPELL_STORM_BAR, 'Divine Storm', STORM_CAST_MS, 'Gathers a storm of holy light.',
    f'{_D4}: the 2 s bar at 12 s of his cycle (boss emote line 2). At its end everyone is pulled onto a 3 yd ring '
    'round him (the kit\'s JumpTo, 0.6 s), then hit (223883). Not interruptible.',
    icon=_ICON_DIVINE_STORM, school=School.HOLY,
)

storm_look_223882 = self_visual(
    SPELL_STORM_LOOK, 'Divine Storm', JO_DIVINE_STORM,
    f'{_D4}: the storm on him as everyone lands: SV 12006 (Divine Storm 53385, 6.7 x 6.8 x 16.7 yd). Look only.',
    icon=_ICON_DIVINE_STORM, school=School.HOLY,
)

storm_hit_223883 = resolve_copy(
    SPELL_STORM_HIT, 'Divine Storm', School.HOLY, 'A storm of holy light strikes everyone.',
    f'{_D4}: 0.7 s after the pull, everyone: 30% (heroic 40%) of the reference row (the tank row on the tank) times '
    'Devoured. Unavoidable (the pull). Tag 1474. Resolve copy (Holy).',
    icon=_ICON_DIVINE_STORM,
)

# --- Hammers of Justice (Ogom's stage 2, 13 s of the cycle) -----------------------------------------------------------

hammer_223884 = spell(
    id=SPELL_HAMMER, name='Hammers of Justice', school=School.HOLY, dispel=_DISPEL_MAGIC, mechanic=_MECHANIC_STUN,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=HAMMER_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_STUN, mechanic=_MECHANIC_STUN,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_HAMMER,
    notes=f'{_D4}: at 13 s of his cycle on two random players (the tank included): stunned 2 s. Magic: dispel '
          'priority 3, urgent (a loss of control). SV 322 (Hammer of Justice 853).',
    raw_overrides=kit_raw('Stuns the target.', aura_text('Stunned.'), CastingTimeIndex=1, DefenseType=_DEFENSE_MAGIC,
                          SpellVisualID_1=JO_HAMMER_OF_JUSTICE, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

# --- Devoured (heroic, the survivor) ----------------------------------------------------------------------------------

devoured_223885 = spell(
    id=SPELL_DEVOURED, name='Devoured', school=School.SHADOW, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, base_points=DEVOURED_PCT,
                    die_sides=0, misc_value=SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded=_FIXED_PCT)],
    spell_icon_id=_ICON_CANNIBALIZE,
    notes=f'{_D4}: heroic, stage 2: each player death heals the survivor 10% (the script) and adds a stack, 20% more '
          'damage done a stack (his melee and Holy Strike; his scripted hits and DoTs take the same factor in the '
          'script). No design cap (rule 148): CumulativeAura 255, the script holds a technical ceiling of 60 and logs '
          'it (RB-121). Removed on his reset, evade or death.',
    raw_overrides=kit_raw('Damage done increased.', aura_text('Fed on the fallen. Hits harder.'), instant=True,
                          CumulativeAura=STACK_LIMIT, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- the stage 2 looks ------------------------------------------------------------------------------------------------

shadowform_223886 = _look(
    SPELL_SHADOWFORM, 'Shadowform', JO_SHADOWFORM, _ICON_SHADOWFORM,
    f'{_D4}: Jammal\'an as the survivor, from the end of Draining... to his death or the wipe: SV 3619 (the shadow '
    'column, VR). Look only.',
)

ogom_light_223887 = _look(
    SPELL_OGOM_LIGHT, 'Light of the Prophet', JO_OGOM_TINT, _ICON_WRATH,
    f'{_D4}: Ogom as the survivor, from the end of Eating... to his death or the wipe: the gold tint 90803 (VR). '
    'Look only.',
)
