"""
Stormwind Stockade build WP-D4: Kam Deepfury (1666) (.agents/plans/stormwind-stockade-build/
stormwind-stockade-build.HANDOFF.md s3.5 D4 digest, the kick table, s3.6, s3.8, s3.9 row 5, s3.10, s7 #27 A, #28 A,
#30 A, s10; build spec docs/dungeons/stormwind-stockade-rework.md "## Kam Deepfury", KD1-KD6, rulings 22-25, 49).
WP-D4 owns this file: its spells (kSpellsKam 216750-216809 of modules/mod-dungeon-bosses
src/Stockade/StockadeRework.h only; KamLogic.h names the same ids and holds every number), the Powder Spark 301523 and
the Powder Keg 301524. His texts (creature_text 1666 groups 0-4, and the guards' lines on 301520 in Kam's band 30-39)
are the core SQL rev rev_kam_deepfury_stormwind_stockade.sql; the S0 rev already dropped his stock SmartAI.

- 1666 Kam Deepfury: bound here (S0's binding, boss_columns): boss_kam_deepfury_rework, SmartAI off, the normal health
  of s3.6, 39,997 = HealthModifier 57.22 on the level 25 warrior base 699, stun immunity 1972, INSTANCE_BIND with both
  assist flags, detection 12, the stock DamageModifier 3.0 (KD6: stock melee on normal; heroic WP-H's override). Heroic
  325,000 is WP-H's. His loot is L-1's.
- 301523 Powder Spark: a passive helper (KIT_HELPER, the invisible stalker skin). The KegSpark trick summons one on a
  trail and walks it to its keg (the kit's CrawlPickups straight trail); it wears the spark State 216752. No script,
  no heroic template (H: helpers get none).
- 301524 Powder Keg: a passive helper on the shipped Uldaman Dark Iron keg (V: CDI 90875 at 0.55, KD keg; a blown keg
  is swapped to CDI 90876 at 0.4 by the script). Kam keeps three at the keg spots as room dressing; each casts the
  chain (216543) on its guard. No script, no heroic template.

Spells. Registry hits are dungeon copies of the mod-boss-mechanics resolve spell (the registry sets each target's
number: a percent of the reference row, the tank row on a tank); Kam's hits are Fire but the Slam (Physical). The kick
table: Kam has no kickable cast (Light the Trail's bar is InterruptFlags 0; everything else is triggered); no dispel
(Singed cannot be dispelled, purged or stripped by a bubble, rule 27).

  216750  Light the Trail      KD1 the 1.5 s cast bar (InterruptFlags 0)
  216751  Light the Trail      KD1 the match flung at a trail start: a missile (SV 3819), look only
  216752  Powder Spark         KD1 the spark's State on 301523 (SV 10141; V's alternate 90957)
  216753  Stamped Out          KD1 the stamper's burn: resolve copy, Fire (SV 2519)
  216754  Singed               KD1 heroic: 30 s, the next stamp 60% (DUMMY; SV 90026)
  216755  Match Flash          KD1 heroic: 15% to everyone at each match: resolve copy, Fire (SV 2519)
  216756  Keg Blast            KD2 the 8 yd blast: resolve copy, Fire (Weakened by the registry)
  216757  Keg Blast            KD2 the shake on everyone: resolve copy, Fire
  216758  Keg Blast            KD2 the blast look (SV 1463)
  216759  Burning Powder       KD2 the 5 yd half circle's tick: resolve copy, Fire
  216760  Burning Powder       KD2 the floor look: a State on a fire stalker (SV 90651)
  216761  Dark Iron Bomb       KD3 the lob at a landing stalker: a missile (SV 3819)
  216762  Dark Iron Bomb       KD3 the 3 yd landing: resolve copy, Fire (no Weakened, s7 #28 A)
  216763  Burning Bomb         KD3 heroic: the 6 s fire's tick: resolve copy, Fire
  216764  Burning Bomb         KD3 heroic: the fire look, a State on a fire stalker (SV 90508)
  216765  Shield Up            KD4 DUMMY on Kam, 6 s (SV 8024): his front half's hits are zeroed by the script
  216766  Shield Up            KD4 the raise (SV 3442)
  216767  Shield Slam          KD5 the tank's hit: resolve copy, Physical
  216768  Shield Slam          KD5 the 2 s stun rider (SV 1103)
  216769  Powder Fuse          PT1 (user 2026-12-18): the rope along a trail, a DUMMY aura whose State (the minted SV
                               90958: Rope Beam 9759's rope as a State) draws from its caster to its holder: the Chain
                               Anchor 301536 at a trail vertex on the anchor at the next one; one per rope segment
  216770-216809 spare.

Looks (V, s3.10): Shredder Sparks' SV 6944 (the blue orb) is never wired on Kam; Explosion 12158's SV 2519 is the
stamp and match flash, never the keg blast (SV 1463); Burning Pitch's SV 14828 gave way to SV 90651 and SV 90508.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    HEALTH_MODIFIER,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_NOT_SPECIFIED,
    boss_columns,
    cast_bar,
    kit_raw,
    resolve_copy,
    self_visual,
)
from ._visuals import (
    DISPLAY_INVISIBLE_STALKER,
    DISPLAY_KEG,
    KD_BLAST,
    KD_BOMB,
    KD_BOMB_FIRE,
    KD_FLOOR,
    KD_MATCH_FLASH,
    KD_MATCH_THROW,
    KD_ROPE,
    KD_SHIELD,
    KD_SHIELD_START,
    KD_SINGED,
    KD_SLAM,
    KD_SPARK,
    KD_STAMP_FLASH,
)

_D4 = 'Stormwind Stockade build WP-D4 (Kam Deepfury)'

# --- constants (KamLogic.h; lib/test_stormwind_stockade_kam.py pins each against the header) ------------------------

KAM = 1666
POWDER_SPARK = 301523               # StockadeRework.h NPC_POWDER_SPARK
POWDER_KEG = 301524                 # StockadeRework.h NPC_POWDER_KEG
KEG_SCALE = 0.55                    # Tune::kKegScale (V KEG_SCALE_RANGE 0.5 to 0.6)
LIGHT_CAST_MS = 1500                # Tune::kLightCastMs
SINGED_MS = 30000                   # Tune::kSingedMs
SHIELD_MS = 6000                    # Tune::kShieldMs
SLAM_STUN_MS = 2000                 # Tune::kSlamStunMs
MATCH_MISSILE_SPEED = 15.0          # Tune::kBombMissileSpeed (the match and the bombs)

_MECHANIC_STUN = 12
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000         # SpellDefines.h AURA_INTERRUPT_FLAG_CHANGE_MAP
_ATTR0_NO_AURA_CANCEL = 0x80000000              # the shared Chained 216543's attributes (instance.py)
_ATTR5_DO_NOT_DISPLAY_DURATION = 0x00000400

# Stock icons (Spell.dbc SpellIconID of the named spell)
_ICON_FIRE = 33                     # Fire Nova 11969
_ICON_BOMB = 37                     # Dark Iron Bomb 19784
_ICON_EXPLOSION = 11                # Explosion 12158
_ICON_SPARKS = 141                  # Shredder Sparks 48457
_ICON_SHIELD_BLOCK = 276            # Shield Block 2565
_ICON_SHIELD_SLAM = 413             # Shield Slam 8242

# --- the creatures ---------------------------------------------------------------------------------------------------

kam_deepfury_1666 = creature_template_columns(KAM, **boss_columns('boss_kam_deepfury_rework', HEALTH_MODIFIER[KAM]))

_HELPER = {**KIT_HELPER, 'minlevel': 25, 'maxlevel': 25, 'rank': 0, 'unit_class': 1, 'type': TYPE_NOT_SPECIFIED}

powder_spark_301523 = creature_template(POWDER_SPARK, 'Powder Spark', **_HELPER)
creature_model(POWDER_SPARK, display_id=DISPLAY_INVISIBLE_STALKER)

powder_keg_301524 = creature_template(POWDER_KEG, 'Powder Keg', **_HELPER)
creature_model(POWDER_KEG, display_id=DISPLAY_KEG, scale=KEG_SCALE)


# --- helpers ---------------------------------------------------------------------------------------------------------

def _state(spell_id: int, name: str, visual: int, notes: str, *, icon: int, school: School = School.FIRE):
    """A look that lasts: a DUMMY state aura a unit wears on itself (the spark, the floor and bomb fire), triggered.
    Not purgeable; gone with the unit."""
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0,
        attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _lob(spell_id: int, name: str, visual: int, notes: str):
    """A thrown look: a DUMMY missile at a stalker (SV 3819, Dark Iron Bomb's bomb in hand), triggered."""
    return spell(
        id=spell_id, name=name, school=School.FIRE, attributes=ATTR0_DO_NOT_DISPLAY, dispel=0, mechanic=0,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=0, effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=_ICON_BOMB, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, Speed=MATCH_MISSILE_SPEED,
                              AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


# --- KD1 Light the Trail ---------------------------------------------------------------------------------------------

light_the_trail_216750 = cast_bar(
    216750, 'Light the Trail', LIGHT_CAST_MS, 'Kam lights a powder trail.',
    f'{_D4}, KD1: the 1.5 s bar (from 12 s, every 25 s; heroic 20 s) with the yell; the match lands as it ends and a '
    'spark runs the trail to its keg. Not interruptible (the kick table: Kam has no kickable cast). No effect: the '
    'KegSpark trick owns the spark.',
    icon=_ICON_SPARKS, school=School.FIRE,
)

match_throw_216751 = _lob(
    216751, 'Light the Trail', KD_MATCH_THROW,
    f'{_D4}, KD1: the match flung at a fire stalker on the trail\'s start (V KD_MATCH_THROW: SV 3819). Look only.',
)

spark_216752 = _state(
    216752, 'Powder Spark', KD_SPARK,
    f'{_D4}, KD1: the spark\'s look, worn by the Powder Spark 301523 from its lighting until it is stamped or reaches '
    'its keg. V: SV 10141 (stratholmefiresmokeembers; Shredder Sparks\' SV 6944 is the blue orb, WRONG on Kam); the '
    'alternate is the minted SV 90957 (KD_SPARK_ALT). Look only.',
    icon=_ICON_SPARKS,
)

spark_stamp_216753 = resolve_copy(
    216753, 'Stamped Out', School.FIRE, 'You stamp out a burning powder spark.',
    f'{_D4}, KD1: the first player to touch the spark (2 yd) stamps it: 15% (heroic 20%, 60% if Singed) of the '
    'reference row, the tank row on the tank, no Weakened (a done job; tag 4622). A copy of the resolve spell (Fire).',
    icon=_ICON_FIRE, visual=KD_STAMP_FLASH,
)

singed_216754 = spell(
    id=216754, name='Singed', school=School.FIRE, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES | ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=SINGED_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_FIRE,
    notes=f'{_D4}, KD1 heroic: a stamp leaves the stamper Singed for 30 s; a Singed stamper takes 60% in place of 20% '
          '(the script reads the aura). The bots claim sparks least Singed first. Not dispellable, NO_IMMUNITIES (rule '
          '27), dropped on a map change, removed from everyone at his reset, evade or death. SV 90026 (V KD_SINGED).',
    raw_overrides=kit_raw('Stamping a spark burns you.', 'Fire damage taken from sparks increased.', instant=True,
                          SpellVisualID_1=KD_SINGED, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

match_flash_216755 = resolve_copy(
    216755, 'Match Flash', School.FIRE, 'The powder flashes as the match lands.',
    f'{_D4}, KD1 heroic: every match, 15% to every player in the room, the tank row on the tank, no Weakened (the '
    'heroic\'s group damage floor; tag 4625). A copy of the resolve spell (Fire). V KD_MATCH_FLASH (SV 2519).',
    icon=_ICON_EXPLOSION, visual=KD_MATCH_FLASH,
)

# --- KD2 Keg blast ---------------------------------------------------------------------------------------------------

keg_blast_216756 = resolve_copy(
    216756, 'Keg Blast', School.FIRE, 'A powder keg explodes.',
    f'{_D4}, KD2: a spark reached its keg: 40% (heroic 60%) within 8 yd, the tank row on the tank, and Weakened (s7 '
    '#28 A: a single aimed hit keeps it; registered with the spark, its run the warning; tag 4621). The guard dies. A '
    'copy of the resolve spell (Fire).',
    icon=_ICON_EXPLOSION,
)

keg_shake_216757 = resolve_copy(
    216757, 'Keg Blast', School.FIRE, 'The cell block shakes as a keg blows.',
    f'{_D4}, KD2: every player in combat at a blow: 10% (heroic 25%), the tank row on the tank, no Weakened (the group '
    'failure, capped by the three kegs; tag 462 for a match-lit spark, 465 for a bomb-lit one). A copy of the resolve '
    'spell (Fire).',
    icon=_ICON_EXPLOSION,
)

keg_blast_look_216758 = self_visual(
    216758, 'Keg Blast', KD_BLAST,
    f'{_D4}, KD2: the blast, cast on itself by a fire stalker at the keg (triggered). V: Self Destruct\'s SV 1463 '
    '(FireNova ring and Bomb_ExplosionA; Explosion 12158\'s SV 2519 is one puff). Look only.',
    icon=_ICON_EXPLOSION, school=School.FIRE,
)

burning_floor_216759 = resolve_copy(
    216759, 'Burning Powder', School.FIRE, 'Spilled powder burns against the wall.',
    f'{_D4}, KD2: a blown keg\'s 5 yd half circle against the wall burns for the fight: 10% (heroic 15%) every 2 s, '
    'the tank row on the tank, no Weakened (lingering; tag 4623). A copy of the resolve spell (Fire).',
    icon=_ICON_FIRE,
)

burning_floor_look_216760 = _state(
    216760, 'Burning Powder', KD_FLOOR,
    f'{_D4}, KD2: the burning floor\'s look, worn by a fire stalker 301538 2.1 yd out from the keg (the half circle\'s '
    'centroid), beside the BM 180 degree cone. V: SV 90651 (groundcrack_fire_state). Look only.',
    icon=_ICON_FIRE,
)

# --- KD3 Dark Iron Bombs ---------------------------------------------------------------------------------------------

bomb_throw_216761 = _lob(
    216761, 'Dark Iron Bomb', KD_BOMB,
    f'{_D4}, KD3: the lob at a fire stalker on each landing, launched so it lands with the 1.5 s circle. Dark Iron '
    'Bomb 19784\'s SV 3819 (V: verified). Look only: the registry circle owns the hit.',
)

bomb_hit_216762 = resolve_copy(
    216762, 'Dark Iron Bomb', School.FIRE, 'A Dark Iron bomb bursts.',
    f'{_D4}, KD3: every 5 s from 5 s (heroic every 3 s from 3 s), 1 (heroic 2) plus one per blown keg, a 3 yd circle '
    'on a random player\'s spot each (the tank included, never a stunned one), landing in 1.5 s: 30% (heroic 40%), the '
    'tank row on the tank, no Weakened (s7 #28 A; tag 464). A landing within 1 yd of a trail lights a spark there. A '
    'copy of the resolve spell (Fire).',
    icon=_ICON_BOMB,
)

bomb_fire_216763 = resolve_copy(
    216763, 'Burning Bomb', School.FIRE, 'The bomb\'s powder burns on the floor.',
    f'{_D4}, KD3 heroic: each landing burns 6 s, 15% every 2 s, the tank row on the tank, no Weakened (s7 #28 A; tag '
    '4624). A copy of the resolve spell (Fire).',
    icon=_ICON_FIRE,
)

bomb_fire_look_216764 = _state(
    216764, 'Burning Bomb', KD_BOMB_FIRE,
    f'{_D4}, KD3 heroic: the fire\'s look on a fire stalker at the landing for 6 s. V: SV 90508 (Deadmines flamezone). '
    'Look only.',
    icon=_ICON_FIRE,
)

# --- KD4 Shield Up ---------------------------------------------------------------------------------------------------

shield_up_216765 = spell(
    id=216765, name='Shield Up', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=SHIELD_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_SHIELD_BLOCK,
    notes=f'{_D4}, KD4: every 20 s from 20 s, 6 s: every hit from his front half is blocked (the script zeroes it in '
          'DamageTaken; a DUMMY, rule 8: no aura of the stun-immune set on himself). The emote; the bots\' tank-exempt '
          '180 degree Frontal (no damage) moves them behind him. Replaces the stock Improved Blocking 3419. V: SV 8024 '
          'as the lasting State (KD_SHIELD).',
    raw_overrides=kit_raw('Kam raises his shield.', 'Blocking every attack from the front.', instant=True,
                          SpellVisualID_1=KD_SHIELD, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

shield_up_flash_216766 = self_visual(
    216766, 'Shield Up', KD_SHIELD_START,
    f'{_D4}, KD4: the raise, once (V: Shield Block 2565\'s SV 3442). Look only.',
    icon=_ICON_SHIELD_BLOCK,
)

# --- KD5 Shield Slam -------------------------------------------------------------------------------------------------

shield_slam_216767 = resolve_copy(
    216767, 'Shield Slam', School.NORMAL, 'Kam slams his shield into his target.',
    f'{_D4}, KD5: every 12 s from 6 s, his target: 15% (heroic 25%) of the tank row, Physical, no Weakened (tag 4627), '
    'with the 2 s stun rider 216768. A copy of the resolve spell; the stock Shield Slam 8242 is never edited '
    '(rule 16).',
    icon=_ICON_SHIELD_SLAM,
)

shield_slam_stun_216768 = spell(
    id=216768, name='Shield Slam', school=School.NORMAL, dispel=0, mechanic=_MECHANIC_STUN,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=SLAM_STUN_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_STUN, base_points=0,
                    mechanic=_MECHANIC_STUN, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_SHIELD_SLAM,
    notes=f'{_D4}, KD5: the Slam\'s 2 s stun (the loss-of-control limit), the registry hit\'s rider (or cast alone on '
          'a pet tank). V: SV 1103 (KD_SLAM). Stun mechanic: a stun-immune target ignores it, as stock.',
    raw_overrides=kit_raw('Stuns the target for $d.', 'Stunned.', instant=True, SpellVisualID_1=KD_SLAM,
                          AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- PT1 the fuse rope -----------------------------------------------------------------------------------------------

fuse_rope_216769 = spell(
    id=216769, name='Powder Fuse', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_SPARKS,
    notes=f'Stockade playtest PT1 (user 2026-12-18), {_D4}, KD1: the fuse is a rope, not a drawn line. In the fight a '
          'Chain Anchor 301536 (the plain stalker the chains use, visible to the client, display 11686) stands at '
          'every trail vertex and AddAuras this on the anchor at the next vertex: its State (V KD_ROPE, the minted SV '
          '90958: Rope Beam 43368\'s rope, chain effect 267, as a State kit) draws the rope from the caster to the '
          'holder with no channel to keep up. A segment\'s aura goes as the spark burns past it and comes back on a '
          'stamp; all go when the keg blows. Laid out as the shared Chained 216543 (the stock iron chain State that '
          'already draws from a stalker to its holder). Fallback KD_ROPE_FALLBACK (SV 12156). No handler.',
    raw_overrides=kit_raw('', 'A powder fuse.', instant=True, SpellVisualID_1=KD_ROPE, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AttributesEx5=_ATTR5_DO_NOT_DISPLAY_DURATION, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
