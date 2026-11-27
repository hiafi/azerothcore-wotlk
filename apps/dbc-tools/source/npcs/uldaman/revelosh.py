"""
Uldaman build WP-D1: Revelosh (6910) (.agents/plans/uldaman-build/uldaman-build.HANDOFF.md s3.5 row D1 and its kick and
dispel table, s3.6, s3.8, s3.9 rows 1-2, s7 #9 A, #10 A, #26 (a) A, #27 A; build spec docs/dungeons/uldaman-rework.md
"## Revelosh", RV1-RV8, rulings 7, 10, 11, 36). WP-D1 owns this file (its spells: kSpellsRevelosh 214740-214779 of
modules/mod-dungeon-bosses src/Uldaman/UldamanRework.h only; ReveloshLogic.h names the same ids and holds every number;
his texts and his held stave are the core SQL rev rev_revelosh_uldaman.sql).

- 6910 Revelosh: S0's binding kept as it is (boss_revelosh_rework, SmartAI off: rev_skeleton_uldaman.sql drops his
  Lightning Bolt 15801 and Chain Lightning 16006; the normal health of s3.6, 105,000 = HealthModifier 88.98 on the level
  39 paladin base 1,180; stun immunity 1972; INSTANCE_BIND with both assist flags; detection range 12; the stock
  DamageModifier 2.4). Heroic 400,000 is WP-H's override. His loot (the Shaft of Tsol 7741 at 100%) is untouched.
- 301210 Grounded Shaft: a passive helper (KIT_HELPER, the invisible stalker skin, attachments for the arc beam) the
  boss summons where he plants the Shaft (RV6), wearing the blue Shaft glow; it casts the arc's beam. No script, no
  heroic template.
- 301211 Wild Spark: a passive helper (the same skin) the boss summons on heroic as a drifting spark (RV8, wearing its
  color's glow), and on both difficulties as the short-lived look stalkers of the Gold runes (RV3) and the Blue beams
  (RV2). The boss tracks each by guid (rule 32). No script, no heroic template.

Spells. Registry hits are dungeon copies of the mod-boss-mechanics resolve spell (the registry sets each target's
number: a percent of the reference row, the tank row on a tank); every damage spell ignores the caster's modifiers
(rule 2). The kick table (s7 #9 A): Command the Shaft is his one kickable cast and his only Shadow spell; the Wild Surge
bar is Physical and the Wild Bolts cannot be interrupted (the script rerolls a bolt off a locked school). Static cannot
be dispelled, purged or stripped by a bubble (rule 27); Backfire, Overcharged and Empty-handed are his own auras (DUMMY
or damage taken, rule 8: the frog is the script's SetDisplayId, the stun its SetControlled).

  214740  Wild Bolt            RV1 Arcane: 2.5 s at his target, the script's base point (SV 271)
  214741  Wild Bolt            RV1 Fire (SV 67)
  214742  Wild Bolt            RV1 Frost (SV 13)
  214743  Wild Bolt            RV1 Nature (SV 173)
  214744  Wild Surge           RV2-RV4 the 3 s bar (Physical, not interruptible)
  214745  Arc Lattice          RV2 an arc: resolve copy, Nature (SV 11653)
  214746  Arc Lattice          RV2 the beam between a pair, cast by a look stalker (SV 36)
  214747  Rune Floor           RV3 a rune: resolve copy, Arcane
  214748  Rune Floor           RV3 the gold rune look on a stalker (SV 90509)
  214749  Recoil               RV4 the blast: resolve copy, Fire (SV 1463)
  214750  Shaft of Tsol        the blue glow (SV 90800): his Shaft, a blue spark, the Grounded Shaft
  214751  Shaft of Tsol        the gold glow (SV 90801)
  214752  Shaft of Tsol        the red glow (SV 90802)
  214753  Command the Shaft    RV5 the 3 s Shadow cast (kickable)
  214754  Backfire             RV5 kicked: 6 s on him, +25% damage taken (SV 12780)
  214755  Magic Backlash       RV5 / RV6 the shadow puff (SV 153)
  214756  Overcharged          RV5 missed: the marker on him until the next surge
  214757  Overcharged          RV5 missed, heroic: 25% to everyone, resolve copy, Arcane
  214758  Shaft Stun           RV6 the 3 s stun's look on him (SV 6859)
  214759  Empty-handed         RV6b on him, +20% damage taken
  214760  Shaft Arc            RV6 an arc: resolve copy, Nature
  214761  Shaft Arc            RV6 the beam from the Shaft to the arc's target (SV 8371)
  214762  Static               RV7 heroic: stacks on an arc's target, 10 s
  214763  Wild Spark           RV8 heroic: a blue spark's touch, resolve copy, Nature
  214764  Wild Spark           RV8 heroic: a gold spark's touch, resolve copy, Arcane
  214765  Wild Spark           RV8 heroic: a red spark's touch, resolve copy, Fire
  214766-214779 spare.

Looks (V, s3.10, s7 #27 A): SV 13125 (Rune of Death) and 13035 (Overload) are never wired; the gold rune is the shipped
gold holy zone (RV_RUNE_GOLD) and the recoil Self Destruct's SV 1463.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    TARGET_UNIT_TARGET_ENEMY,
    self_visual,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_ELEMENTAL,
    boss_columns,
    cast_bar,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    DISPLAY_INVISIBLE_STALKER,
    RV_ARC_BLUE,
    RV_ARC_CHAIN,
    RV_BACKFIRE,
    RV_BACKLASH,
    RV_BOLT_ARCANE,
    RV_BOLT_FIRE,
    RV_BOLT_FROST,
    RV_BOLT_NATURE,
    RV_RECOIL,
    RV_RUNE_GOLD,
    RV_SHAFT_ARC,
    RV_SHAFT_GLOW_BLUE,
    RV_SHAFT_GLOW_GOLD,
    RV_SHAFT_GLOW_RED,
    RV_STUN,
)

_D1 = 'Uldaman build WP-D1 (Revelosh)'

# --- constants (ReveloshLogic.h; lib/test_uldaman_revelosh.py pins each against the header) -----------------------

REVELOSH = 6910
GROUNDED_SHAFT = 301210             # UldamanRework.h NPC_GROUNDED_SHAFT
WILD_SPARK = 301211                 # UldamanRework.h NPC_WILD_SPARK
HEALTH_MODIFIER = 88.98             # UldamanRework.h HealthModifier::kRevelosh
BOLT_CAST_MS = 2500                 # Tune::kBoltCastMs
SURGE_CAST_MS = 3000                # Tune::kSurgeCastMs
COMMAND_CAST_MS = 3000              # Tune::kCommandCastMs
BACKFIRE_MS = 6000                  # Tune::kBackfireMs
BACKFIRE_TAKEN_PCT = 25             # Tune::kBackfireDamageTakenPct
EMPTY_HANDED_TAKEN_PCT = 20         # SP RV6b
STUN_MS = 3000                      # Tune::kStunMs
STATIC_MS = 10000                   # SP RV7
STACK_LIMIT = 255                   # Tune::kStaticStackLimit (the client's counter)
RUNE_LOOK_MS = 3500                 # Tune::kRuneLookMs
SHAFT_ARC_LOOK_MS = 1500            # the beam's channel
FROG_DISPLAY = 6297                 # boss_revelosh_rework.cpp kFrogDisplay (_visuals DISPLAY_FROG_4)

_DEFENSE_MAGIC = 1
_PREVENTION_SILENCE = 1
_INTERRUPT_FLAGS_KICKABLE = 15                  # the whitemane.py / jergosh.py / electrocutioner.py recipe
_ATTR1_IS_CHANNELED = 0x00000004                # SPELL_ATTR1_IS_CHANNELED (the beams)
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000  # SharedDefines.h: the cast leaves his swing timer alone
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000         # SpellDefines.h AURA_INTERRUPT_FLAG_CHANGE_MAP
_SCHOOL_MASK_ALL = 127
_SCRIPT_BP = 'Wild Bolt: the boss script sets the damage as the base point (stock 129-173 / 10% of the tank row)'
_TAKEN_EXCLUDED = 'a flat damage-taken percent on the boss, not a damage or heal value'

# Stock icons (Spell.dbc SpellIconID of the named spell, as the other dungeon files read them)
_ICON_ARCANE = 122                  # Arcane Explosion 1449
_ICON_FIREBALL = 185                # Fireball 133
_ICON_FROSTBOLT = 188               # Frostbolt 12675
_ICON_LIGHTNING = 19                # Lightning Shield 324, Static Electricity 3742
_ICON_CHAIN_LIGHTNING = 165         # Chain Lightning 16006
_ICON_FIRE_NOVA = 33                # Fire Nova 11969
_ICON_SHADOW = 213                  # Shadow Bolt 12739
_ICON_HEX = 3058                    # Hex 16097
_ICON_GENERIC = 1

_RAW_HIT_ATTRS = dict(
    AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
    AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | _ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
    AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
)

# --- the creatures ---------------------------------------------------------------------------------------------------

revelosh_6910 = creature_template_columns(REVELOSH, **boss_columns('boss_revelosh_rework', HEALTH_MODIFIER))

grounded_shaft_301210 = creature_template(
    GROUNDED_SHAFT, 'Grounded Shaft', **{**KIT_HELPER, 'minlevel': 39, 'maxlevel': 39, 'rank': 0, 'unit_class': 1,
                                         'type': TYPE_ELEMENTAL},
)
creature_model(GROUNDED_SHAFT, display_id=DISPLAY_INVISIBLE_STALKER)

wild_spark_301211 = creature_template(
    WILD_SPARK, 'Wild Spark', **{**KIT_HELPER, 'minlevel': 39, 'maxlevel': 39, 'rank': 0, 'unit_class': 1,
                                 'type': TYPE_ELEMENTAL},
)
creature_model(WILD_SPARK, display_id=DISPLAY_INVISIBLE_STALKER)


# --- helpers ---------------------------------------------------------------------------------------------------------

def _bolt(spell_id: int, school: School, visual: int, icon: int, label: str):
    """RV1: a 2.5 s cast at his target that lands as a bolt (SCHOOL_DAMAGE; the boss script passes the damage as the
    base point). Not interruptible (InterruptFlags 0, s7 #9 A) and not triggered, so a lockout of its school refuses
    it and the script rerolls the school. Magic defense, so it can crit a tank (SP Roles); no reflection or
    redirection; his swing timer is left alone."""
    return spell(
        id=spell_id, name='Wild Bolt', school=school, dispel=0, mechanic=0, cast_time_ms=BOLT_CAST_MS,
        cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=40.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_BP)],
        spell_icon_id=icon,
        notes=f'{_D1}, RV1: the {label} Wild Bolt, the filler on his target (first 0 to 1 s, then every 3 to 4 s while '
              'he casts nothing else); its school is rolled per cast among the four and rerolled off a locked school. '
              'Normal the stock Lightning Bolt 15801 at level 39 (129 to 173), heroic 10% of the tank row (the '
              f'script\'s base point). Not interruptible (s7 #9 A). SV {visual} (the stock bolt of the school).',
        raw_overrides=kit_raw('The Shaft of Tsol lashes out with wild magic.', InterruptFlags=0,
                              PreventionType=_PREVENTION_SILENCE, DefenseType=_DEFENSE_MAGIC,
                              SpellVisualID_1=visual, Speed=20.0, **_RAW_HIT_ATTRS),
    )


def _glow(spell_id: int, color: str, visual: int):
    """The Shaft's color: a DUMMY state aura (no end by itself) on Revelosh during a surge of that color (removed at the
    surge's end), on a Wild Spark of that color, and (blue) on the Grounded Shaft. Look only, not purgeable."""
    shaft = ' and on the Grounded Shaft (RV6)' if color == 'blue' else ''
    return spell(
        id=spell_id, name='Shaft of Tsol', school=School.NORMAL, dispel=0, mechanic=0,
        attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=_ICON_GENERIC,
        notes=f'{_D1}: the {color} glow of the Shaft of Tsol (V: SV {visual}, a State on the right hand), on him for '
              f'a {color} surge (RV2-RV4) and on a {color} Wild Spark (RV8){shaft}. Look only.',
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _beam(spell_id: int, name: str, visual: int, notes: str, icon: int):
    """A beam look: a short channel (DUMMY aura on the target) a look stalker or the Grounded Shaft casts (triggered)
    at a player, so the channel chain of `visual` draws between them. No damage (the registry hit is separate)."""
    return spell(
        id=spell_id, name=name, school=School.NATURE, dispel=0, mechanic=0, attributes=ATTR0_DO_NOT_DISPLAY,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=SHAFT_ARC_LOOK_MS,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(CastingTimeIndex=1, InterruptFlags=0, ChannelInterruptFlags=0, PreventionType=0,
                              SpellVisualID_1=visual, AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT,
                              AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _self_aura(spell_id: int, name: str, *, duration_ms: int, visual: int, icon: int, desc: str, aura_desc: str,
               notes: str, taken_pct: int = 0):
    """An aura he puts on himself (rule 8: DUMMY or damage taken, never a control effect his immunity would refuse):
    with `taken_pct`, +taken_pct% damage taken from every school; shown in his debuff list, not purgeable."""
    effects = [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                      implicit_target_a=TARGET_UNIT_CASTER)]
    if taken_pct:
        effects = [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                          base_points=taken_pct, die_sides=0, misc_value=_SCHOOL_MASK_ALL,
                          implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_TAKEN_EXCLUDED)]
    raw = kit_raw(desc, aura_desc, instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0,
        attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=duration_ms,
        effects=effects, spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


# --- RV1 Wild Bolt ---------------------------------------------------------------------------------------------------

wild_bolt_arcane_214740 = _bolt(214740, School.ARCANE, RV_BOLT_ARCANE, _ICON_ARCANE, 'Arcane')
wild_bolt_fire_214741 = _bolt(214741, School.FIRE, RV_BOLT_FIRE, _ICON_FIREBALL, 'Fire')
wild_bolt_frost_214742 = _bolt(214742, School.FROST, RV_BOLT_FROST, _ICON_FROSTBOLT, 'Frost')
wild_bolt_nature_214743 = _bolt(214743, School.NATURE, RV_BOLT_NATURE, _ICON_LIGHTNING, 'Nature')

# --- RV2-RV4 Wild Surge ----------------------------------------------------------------------------------------------

wild_surge_214744 = cast_bar(
    214744, 'Wild Surge', SURGE_CAST_MS, 'Revelosh loses his grip, and the Shaft of Tsol acts on its own.',
    f'{_D1}, RV2-RV4: the 3 s bar of a surge (every 18 s, heroic 14 s, from 8 s; paused while the Grounded Shaft '
    'stands). Physical and not interruptible (s7 #9 A: his kickable Command locks Shadow only). The colors\' emotes '
    'and glows start with it; the registry shapes beside it are the hits.',
    icon=_ICON_LIGHTNING,
)

arc_lattice_hit_214745 = resolve_copy(
    214745, 'Arc Lattice', School.NATURE, 'An arc leaps between allies standing close together.',
    f'{_D1}, RV2 Blue: at the bar\'s end an arc between every two players within 7 yd of each other, to both: 25% '
    '(heroic 40%) of the reference row each arc, the tank row on the tank, Weakened per arc (registry tag 1). A '
    'copy of the resolve spell (Nature), Arc Lightning 52921\'s SV 11653.',
    icon=_ICON_CHAIN_LIGHTNING, visual=RV_ARC_BLUE,
)

arc_lattice_beam_214746 = _beam(
    214746, 'Arc Lattice', RV_ARC_CHAIN,
    f'{_D1}, RV2 Blue: the beam of one arc, cast (triggered) by a Wild Spark 301211 look stalker standing at one '
    'player of the pair at the other (1.5 s). V: the ShockLightning chain SV 36. Look only.',
    _ICON_CHAIN_LIGHTNING,
)

rune_floor_hit_214747 = resolve_copy(
    214747, 'Rune Floor', School.ARCANE, 'Titan runes burst under your feet.',
    f'{_D1}, RV3 Gold: the 4 yd rune placed under every player at the bar\'s start bursts at its end: 40% (heroic 45%) '
    'of the reference row, the tank row on the tank, Weakened (registry tag 2). A copy of the '
    'resolve spell (Arcane).',
    icon=_ICON_ARCANE,
)

rune_floor_look_214748 = spell(
    id=214748, name='Rune Floor', school=School.ARCANE, dispel=0, mechanic=0,
    attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=RUNE_LOOK_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_ARCANE,
    notes=f'{_D1}, RV3 Gold: the gold rune\'s look, a State on a Wild Spark 301211 look stalker under each player for '
          'the 3 s bar (the stalker despawns at 3.5 s). V: the shipped 4 yd gold holy zone (RV_RUNE_GOLD; Rune of '
          'Death 62269\'s SV 13125 is WRONG and never wired), beside the BM yellow circle. Look only.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=RV_RUNE_GOLD, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

recoil_hit_214749 = resolve_copy(
    214749, 'Recoil', School.FIRE, 'The Shaft of Tsol blows up in his hands.',
    f'{_D1}, RV4 Red: the filled 10 yd circle on him at the bar\'s end, the tank included: 40% (heroic 70%) of the '
    'reference row, the tank row on the tank, no Weakened (heroic over 50%; registry tag 3). He takes 3% of his own '
    'health (the script). A copy of the resolve spell (Fire), Self Destruct\'s SV 1463 (V: Overload 61869\'s SV '
    '13035 is WRONG and never wired).',
    icon=_ICON_FIRE_NOVA, visual=RV_RECOIL,
)

shaft_glow_blue_214750 = _glow(214750, 'blue', RV_SHAFT_GLOW_BLUE)
shaft_glow_gold_214751 = _glow(214751, 'gold', RV_SHAFT_GLOW_GOLD)
shaft_glow_red_214752 = _glow(214752, 'red', RV_SHAFT_GLOW_RED)

# --- RV5 Command the Shaft -------------------------------------------------------------------------------------------

command_the_shaft_214753 = spell(
    id=214753, name='Command the Shaft', school=School.SHADOW, dispel=0, mechanic=0, cast_time_ms=COMMAND_CAST_MS,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_SHADOW,
    notes=f'{_D1}, RV5: the 3 s cast (first 17 s, heroic 15 s; every 18 s, heroic 14 s, halfway between surges; '
          'paused while the Grounded Shaft stands), the emote line 4 at its start. Kickable (InterruptFlags 15, '
          'silence) and on the descriptor\'s interrupt list, priority 2. Shadow: no other cast of his is Shadow, so '
          'the kick\'s lockout locks nothing else (s7 #9 A). Kicked: Backfire (214754). Finished: Overcharged '
          '(214756; heroic also 214757). No effect of its own.',
    raw_overrides=kit_raw('Revelosh tries to bend the Shaft of Tsol to his will.',
                          InterruptFlags=_INTERRUPT_FLAGS_KICKABLE, PreventionType=_PREVENTION_SILENCE,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

backfire_214754 = _self_aura(
    214754, 'Backfire', duration_ms=BACKFIRE_MS, visual=RV_BACKFIRE, icon=_ICON_HEX, taken_pct=BACKFIRE_TAKEN_PCT,
    desc='The Shaft\'s magic turns on Revelosh.', aura_desc='A frog. Damage taken increased by $s1%.',
    notes=f'{_D1}, RV5 kicked: the reward. 6 s on him, +25% damage taken from every school; the script makes him a '
          'frog '
          f'(SetDisplayId {FROG_DISPLAY}, scale 3.5: V DISPLAY_FROG_4 and FROG_SCALE_RANGE) and neither casts nor '
          'melees until it ends (SP "pacify and silence", held by the script: rule 8, no pacify or silence aura on a '
          'boss). Hex 51514\'s SV 12780 (the polymorph puff). Not purgeable.',
)

backlash_look_214755 = self_visual(
    214755, 'Magic Backlash', RV_BACKLASH,
    f'{_D1}, RV5 / RV6: the shadow puff as the Command backfires and as he plants the Shaft, cast on himself '
    '(triggered). Magic Backlash 4947\'s SV 153. Look only.',
    icon=_ICON_SHADOW, school=School.SHADOW,
)

overcharged_214756 = _self_aura(
    214756, 'Overcharged', duration_ms=-1, visual=0, icon=_ICON_LIGHTNING,
    desc='The Shaft of Tsol crackles with stored power.',
    aura_desc='The next Wild Surge fires more than one color.',
    notes=f'{_D1}, RV5 missed: the marker on him until the next surge, which fires two colors (heroic all three). One '
          'at most: it never stacks. DUMMY, not purgeable; gone on his reset, evade or death.',
)

overcharged_pulse_214757 = resolve_copy(
    214757, 'Overcharged', School.ARCANE, 'Stored power lashes out at everyone.',
    f'{_D1}, RV5 missed, heroic: 25% of the reference row to every player at once (the tank row on the tank), no '
    'Weakened (unavoidable; registry tag 7). A copy of the resolve spell (Arcane).',
    icon=_ICON_LIGHTNING,
)

# --- RV6 the Grounded Shaft ------------------------------------------------------------------------------------------

shaft_stun_214758 = _self_aura(
    214758, 'Shaft Stun', duration_ms=STUN_MS, visual=RV_STUN, icon=_ICON_GENERIC,
    desc='Thrown back by the Shaft\'s recoil.', aura_desc='Stunned.',
    notes=f'{_D1}, RV6: the 3 s stun\'s look where he lands (the stun itself is the script\'s SetControlled: his stun '
          'immunity stays, rule 8). Self Stun 45066\'s SV 6859 (StunSwirl_State_Head; the Troglodyte has no anim 14, '
          'so the swirl plays and the pose does not). DUMMY.',
)

empty_handed_214759 = _self_aura(
    214759, 'Empty-handed', duration_ms=-1, visual=0, icon=_ICON_GENERIC, taken_pct=EMPTY_HANDED_TAKEN_PCT,
    desc='Revelosh has lost the Shaft of Tsol.', aura_desc='Damage taken increased by $s1%.',
    notes=f'{_D1}, RV6b: from the throw until he pulls the Shaft out (about 13 s): +20% damage taken from every '
          'school; '
          'the script holds him passive (no casts, no melee, no target changes). Not purgeable.',
)

shaft_arc_hit_214760 = resolve_copy(
    214760, 'Shaft Arc', School.NATURE, 'The Grounded Shaft arcs to the nearest enemy.',
    f'{_D1}, RV6: every 2 s while the Shaft stands, to the nearest player within 10 yd, else to everyone: 10% (heroic '
    '15%, times 1 + 0.5 per Static stack) of the reference row, the tank row on the tank, no Weakened (registry tag '
    '6). A copy of the resolve spell (Nature).',
    icon=_ICON_LIGHTNING,
)

shaft_arc_look_214761 = _beam(
    214761, 'Shaft Arc', RV_SHAFT_ARC,
    f'{_D1}, RV6: the arc\'s beam, cast (triggered) by the Grounded Shaft 301210 at the arc\'s target (1.5 s). '
    'Lightning Tether 33628\'s SV 8371 (a channel chain). Look only.',
    _ICON_LIGHTNING,
)

# --- RV7 Static (heroic) ---------------------------------------------------------------------------------------------

static_214762 = spell(
    id=214762, name='Static', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES | ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=STATIC_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_LIGHTNING,
    notes=f'{_D1}, RV7 heroic: every Shaft arc adds a stack to its target for 10 s (refreshed per arc): +50% Shaft arc '
          'damage per stack (the script reads the count). The bots\' Soak claims by the fewest stacks, capped at 3, '
          'so the soaker swaps after two or three arcs. Not dispellable, NO_IMMUNITIES (rule 27); dropped on a map '
          'change; removed from everyone on his reset, evade or death.',
    raw_overrides=kit_raw('Charged by the Shaft of Tsol.', 'Shaft arcs deal 50% more damage per stack.', instant=True,
                          CumulativeAura=STACK_LIMIT, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

# --- RV8 Wild Sparks (heroic) ----------------------------------------------------------------------------------------

spark_touch_blue_214763 = resolve_copy(
    214763, 'Wild Spark', School.NATURE, 'A blue spark of the Shaft\'s magic.',
    f'{_D1}, RV8 heroic: a blue spark\'s 3 yd circle, every 1 s while touched: 35% of the reference row, the tank row '
    'on the tank, Weakened (registry tag 4). A copy of the resolve spell (Nature).',
    icon=_ICON_LIGHTNING,
)

spark_touch_gold_214764 = resolve_copy(
    214764, 'Wild Spark', School.ARCANE, 'A gold spark of the Shaft\'s magic.',
    f'{_D1}, RV8 heroic: a gold spark\'s 3 yd circle, as 214763 (Arcane).',
    icon=_ICON_ARCANE,
)

spark_touch_red_214765 = resolve_copy(
    214765, 'Wild Spark', School.FIRE, 'A red spark of the Shaft\'s magic.',
    f'{_D1}, RV8 heroic: a red spark\'s 3 yd circle, as 214763 (Fire).',
    icon=_ICON_FIRE_NOVA,
)
