"""
Uldaman build WP-D6: Galgann Firehammer (7291) (.agents/plans/uldaman-build/uldaman-build.HANDOFF.md s3.5 row D6 and its
kick and dispel table, s3.6, s3.8, s3.9 row 7, s7 #10 A, #21 A, #24 A, #25 A, #26 (h) A, #27 A; build spec
docs/dungeons/uldaman-rework.md "## Galgann Firehammer", GF0-GF5, rulings 21, 22, 23, 36). WP-D6 owns this file (its
spells: kSpellsGalgann 214950-214989 of modules/mod-dungeon-bosses src/Uldaman/UldamanRework.h only; GalgannLogic.h
names the same ids and holds every number; his texts and the drop of his SmartAI are the core SQL rev
rev_galgann_firehammer_uldaman.sql).

- 7291 Galgann Firehammer: bound here (the second half binds its own bosses, _common.py):
  boss_galgann_firehammer_rework, SmartAI off (the rev drops his five smart_scripts rows: Amplify Flames 9482, Fire
  Nova 11969, Flame Lash 3356 and Flame Shock 8053 retired as casts, the aggro line said by the script), the normal
  health of s3.6, 105,000 = HealthModifier 85.64 on the level 40 paladin base 1,226 (UldamanRework.h
  HealthModifier::kGalgann), stun immunity
  1972 (stock -93), INSTANCE_BIND with both assist flags, detection range 12, the stock DamageModifier 2.4 (GF0: stock
  melee on normal). Heroic 346,667 and its melee (about 10% of the tank row a hit) are WP-H's overrides. His loot is
  untouched (L-1).
- 301235 Blasting Charge: a passive helper (KIT_HELPER: not attackable, not selectable) on the Dark Iron keg (V: CDI
  90875 at scale 0.55, GF_KEG; blown, the script swaps it to the broken keg CDI 90876 at 0.4). The boss summons four at
  the pull on the s7 #21 A wall spots; each blows once. No script, no heroic template (H: helpers get none).
- 301236 Lit Fuse: a passive helper (the invisible stalker skin). The kit's CrawlPickups summons it at his feet as a
  fuse's burning head (it wears the embers, 214950) and runs it to its charge; the boss also uses the entry for its
  look stalkers (the rubble's fire, the firebombs' landing spots), each tracked by guid (rule 32). No script, no heroic
  template.

Spells. Registry hits are dungeon copies of the mod-boss-mechanics resolve spell (the registry sets each target's
number: a percent of the reference row, the tank row on a tank); every damage spell is Fire (SP: every hit is Fire, so
Amplify Flames raises it by half) and ignores the caster's modifiers (rule 2). The kick table: Galgann has no kickable
cast and no cast bar (every cast of his is triggered). Amplify Flames is the expected Magic dispel (s7 #10 A); Choking
Smoke cannot be dispelled, purged or stripped by a bubble (rule 27).

  214950  Fire in the Hole     GF1 the head's embers: a State on the Lit Fuse (SV 10141)
  214951  Fire in the Hole     GF1 the snuffer's burn: resolve copy, Fire
  214952  Cave-in              GF2 the 8 yd half circle: resolve copy, Fire (SV 1463 on the charge is 214956)
  214953  Cave-in              GF2 the shake on everyone in the cave: resolve copy, Fire
  214954  Burning Rubble       GF2 the lasting zone's tick: resolve copy, Fire
  214955  Burning Rubble       GF2 the rider: -50% speed, 2 s
  214956  Cave-in              GF2 the blast on the charge (SV 1463)
  214957  Falling Rubble       GF2 the rock spray at the wall (SV 7443)
  214958  Falling Rubble       GF2 the dust ring (SV 13495)
  214959  Burning Rubble       GF2 the burning powder: a State on a stalker in the half circle (SV 90651)
  214960  Firebombs            GF3 the lob at a landing stalker: a missile (SV 3819)
  214961  Firebombs            GF3 the 5 yd landing: resolve copy, Fire
  214962  Amplify Flames       GF4 Magic, 15 s, +50% Fire damage taken (SV 1505)
  214963  Choking Smoke        GF5 heroic: one stack per blown charge on everyone (SV 2718)
  214964  Choking Smoke        GF5 heroic: 1% a second a stack: resolve copy, Fire
  214965-214989 spare.

Looks (V, s3.10, s7 #27 A): Shredder Sparks' SV 6944 (the blue orb) is never wired: the fuse is SV 10141 (embers and
smoke). Explosion 12158's SV 2519 and Burning Pitch's SV 14828 gave way to V's picks (SV 1463, SV 90651 plus the BM
180 degree cone); the landing marker is the BM red circle (Fire Bomb 42628's SV 9602 is a flare missile).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    self_visual,
    standing_in_it,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_ELEMENTAL,
    boss_columns,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    DISPLAY_INVISIBLE_STALKER,
    GF_AMPLIFY,
    GF_BLAST,
    GF_BOMB,
    GF_FALL,
    GF_FALL_RING,
    GF_FUSE,
    GF_KEG,
    GF_RUBBLE,
    GF_SMOKE,
)

_D6 = 'Uldaman build WP-D6 (Galgann Firehammer)'

# --- constants (GalgannLogic.h; lib/test_uldaman_galgann.py pins each against the header) ----------------------------

GALGANN = 7291
BLASTING_CHARGE = 301235            # UldamanRework.h NPC_BLASTING_CHARGE
LIT_FUSE = 301236                   # UldamanRework.h NPC_FUSE_HEAD
HEALTH_MODIFIER = 85.64             # UldamanRework.h HealthModifier::kGalgann
KEG_SCALE = 0.55                    # V KEG_SCALE_RANGE (0.5, 0.6): 1.5 yd
AMPLIFY_MS = 15000                  # Tune::kAmplifyMs
AMPLIFY_TAKEN_PCT = 50              # Tune::kAmplifyTakenPct
RUBBLE_SLOW_MS = 2000               # Tune::kRubbleSlowMs
RUBBLE_SLOW_PCT = 50                # Tune::kRubbleSlowPct
SMOKE_STACK_LIMIT = 4               # Tune::kSmokeStackLimit
BOMB_MISSILE_SPEED = 15.0           # Tune::kBombMissileSpeed

_DISPEL_MAGIC = 1
_SCHOOL_MASK_FIRE = 4
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000         # SpellDefines.h AURA_INTERRUPT_FLAG_CHANGE_MAP
_TAKEN_EXCLUDED = 'Uldaman D6: Amplify Flames is a flat +50% Fire damage taken, not a damage or heal value'

# Stock icons (Spell.dbc SpellIconID of the named spell)
_ICON_AMPLIFY_FLAMES = 12           # Amplify Flames 9482
_ICON_FIRE_NOVA = 33                # Fire Nova 11969
_ICON_BOMB = 37                     # Dark Iron Bomb 19784
_ICON_EXPLOSION = 11                # Explosion 12158
_ICON_FALLING_RUBBLE = 2337         # Falling Rubble 63821
_ICON_SMOKE = 31                    # Smoke Aura Visual 12898
_ICON_SPARKS = 141                  # Shredder Sparks 48457

# --- the creatures ---------------------------------------------------------------------------------------------------

galgann_7291 = creature_template_columns(GALGANN, **boss_columns('boss_galgann_firehammer_rework', HEALTH_MODIFIER))

blasting_charge_301235 = creature_template(
    BLASTING_CHARGE, 'Blasting Charge', **{**KIT_HELPER, 'minlevel': 40, 'maxlevel': 40, 'rank': 0, 'unit_class': 1,
                                           'type': TYPE_ELEMENTAL},
)
creature_model(BLASTING_CHARGE, display_id=GF_KEG, scale=KEG_SCALE)

lit_fuse_301236 = creature_template(
    LIT_FUSE, 'Lit Fuse', **{**KIT_HELPER, 'minlevel': 40, 'maxlevel': 40, 'rank': 0, 'unit_class': 1,
                             'type': TYPE_ELEMENTAL},
)
creature_model(LIT_FUSE, display_id=DISPLAY_INVISIBLE_STALKER)


# --- helpers ---------------------------------------------------------------------------------------------------------

def _state(spell_id: int, name: str, visual: int, notes: str, *, icon: int):
    """A look that lasts: a DUMMY state aura (no end by itself) a unit wears on itself (the head's embers, the
    rubble's fire), triggered. Not purgeable; gone with the unit."""
    return spell(
        id=spell_id, name=name, school=School.FIRE, dispel=0, mechanic=0,
        attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


# --- GF1 Fire in the Hole --------------------------------------------------------------------------------------------

fuse_embers_214950 = _state(
    214950, 'Fire in the Hole', GF_FUSE,
    f'{_D6}, GF1: the burning head\'s look, worn by the Lit Fuse 301236 from the lighting until it is snuffed or '
    'reaches its charge. V: SV 10141 (stratholmefiresmokeembers, embers and smoke; Shredder Sparks\' SV 6944 is the '
    'blue orb, WRONG, never wired). Look only.',
    icon=_ICON_SPARKS,
)

fuse_snuff_214951 = resolve_copy(
    214951, 'Fire in the Hole', School.FIRE, 'You stamp out a burning fuse.',
    f'{_D6}, GF1: a player without Amplify Flames who touches the head (2 yd) snuffs it: 15% (heroic 25%) of the '
    'reference row, the tank row on the tank, no Weakened (a soak; registry tag 85). Amplified players cannot take it '
    '(s7 #24 A). A copy of the resolve spell (Fire).',
    icon=_ICON_FIRE_NOVA,
)

# --- GF2 Cave-in -----------------------------------------------------------------------------------------------------

cave_in_blast_214952 = resolve_copy(
    214952, 'Cave-in', School.FIRE, 'A blasting charge brings the wall down.',
    f'{_D6}, GF2: the 8 yd half circle at the charge, facing into the cave, registered with the fuse (its run is the '
    'warning) and cancelled on the snuff; an arriving head detonates it: 50% (heroic 75%), the tank row on the tank, '
    'no Weakened (registry tag 81). A copy of the resolve spell (Fire).',
    icon=_ICON_EXPLOSION,
)

cave_in_shake_214953 = resolve_copy(
    214953, 'Cave-in', School.FIRE, 'The cave shakes as the charge blows.',
    f'{_D6}, GF2: every player in the cave at a blow: 10% (heroic 15%), the tank row on the tank, no Weakened (the '
    'group failure, capped by the four charges; registry tag 82). A copy of the resolve spell (Fire).',
    icon=_ICON_EXPLOSION,
)

burning_rubble_214954 = resolve_copy(
    214954, 'Burning Rubble', School.FIRE, 'Dark Iron blasting powder burns in the rubble.',
    f'{_D6}, GF2: the blown charge\'s half circle stays for the fight: 10% (heroic 20%) a second, the tank row on the '
    'tank, no Weakened (lingering), with the -50% speed rider 214955 (registry tag 83, persistent). A copy of the '
    'resolve spell (Fire).',
    icon=_ICON_FALLING_RUBBLE,
)

rubble_slow_214955 = standing_in_it(
    214955,
    f'{_D6}, GF2: Burning Rubble\'s rider, -50% speed for 2 s, re-applied by every tick that hits (SP: "-50% speed '
    'inside").',
    name='Burning Rubble', slow_pct=RUBBLE_SLOW_PCT, duration_ms=RUBBLE_SLOW_MS,
    desc='Burning rubble slows you. Lasts $d.', aura_desc='Movement speed reduced.',
)

blast_look_214956 = self_visual(
    214956, 'Cave-in', GF_BLAST,
    f'{_D6}, GF2: the blast, cast by the charge on itself (triggered) as it blows. V: Self Destruct\'s SV 1463 '
    '(FireNova_Area ring, Bomb_ExplosionA; Explosion 12158\'s SV 2519 is one chest puff). Look only.',
    icon=_ICON_EXPLOSION, school=School.FIRE,
)

fall_look_214957 = self_visual(
    214957, 'Falling Rubble', GF_FALL,
    f'{_D6}, GF2: the rock and dirt spray at the wall, cast by the charge (triggered) as it blows. V: SV 7443 '
    '(BurrowEarth_Brown_Missile area). Look only.',
    icon=_ICON_FALLING_RUBBLE,
)

fall_ring_look_214958 = self_visual(
    214958, 'Falling Rubble', GF_FALL_RING,
    f'{_D6}, GF2: the dust ring with the spray, cast by the charge (triggered). Falling Rubble 63821\'s SV 13495 '
    '(dustnova_cast_base). Look only.',
    icon=_ICON_FALLING_RUBBLE,
)

rubble_look_214959 = _state(
    214959, 'Burning Rubble', GF_RUBBLE,
    f'{_D6}, GF2: the burning powder in the rubble for the rest of the fight, worn by a Lit Fuse 301236 stalker 3.4 yd '
    'into the half circle (its area centroid), beside the BM 180 degree cone. V: SV 90651 (groundcrack_fire_state, a '
    '10.3 yd quad; Burning Pitch\'s SV 14828 lasts only as a dynamic object). Look only.',
    icon=_ICON_FALLING_RUBBLE,
)

# --- GF3 Firebombs ---------------------------------------------------------------------------------------------------

firebomb_throw_214960 = spell(
    id=214960, name='Firebombs', school=School.FIRE, attributes=ATTR0_DO_NOT_DISPLAY, dispel=0, mechanic=0,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=0, effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_BOMB,
    notes=f'{_D6}, GF3: the lob, cast by him (triggered) at a Lit Fuse 301236 stalker on each landing spot: a missile '
          'at 15 yd/s, launched so it lands with the 2 s circle. Dark Iron Bomb 19784\'s SV 3819 (the bomb in hand, '
          'missile_bomb, Bomb_ExplosionA on landing; V: verified). Look only: the registry circle owns the hit.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=GF_BOMB, Speed=BOMB_MISSILE_SPEED,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

firebomb_hit_214961 = resolve_copy(
    214961, 'Firebombs', School.FIRE, 'A Dark Iron firebomb bursts.',
    f'{_D6}, GF3: every 15 s (heroic 12 s) from 8 s, one 5 yd circle at each of 3 (heroic 5) players\' spots, the tank '
    'included, landing after 2 s: 30% (heroic 45%), the tank row on the tank, and Weakened (registry tag 84). Normal: '
    'never during a fuse\'s run. A copy of the resolve spell (Fire).',
    icon=_ICON_BOMB,
)

# --- GF4 Amplify Flames ----------------------------------------------------------------------------------------------

amplify_flames_214962 = spell(
    id=214962, name='Amplify Flames', school=School.FIRE, dispel=_DISPEL_MAGIC, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=AMPLIFY_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                    base_points=AMPLIFY_TAKEN_PCT, die_sides=0, misc_value=_SCHOOL_MASK_FIRE,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_TAKEN_EXCLUDED)],
    spell_icon_id=_ICON_AMPLIFY_FLAMES,
    notes=f'{_D6}, GF4: every 20 s from 5 s on a random player in the cave, the tank included (cast triggered: no bar, '
          'nothing to kick): Magic, 15 s, +50% Fire damage taken, so every hit of his (all Fire) is half again. The '
          'expected dispel (s7 #10 A, the descriptor\'s dispel list, priority 2); nobody carrying it can take a fuse '
          '(s7 #24 A). A copy of the stock 9482 (+100 Fire per hit, 30 s), never an edit of it (rule 16). Its stock '
          'SV 1505.',
    raw_overrides=kit_raw('Increases Fire damage taken.', 'Fire damage taken increased by $s1%.', CastingTimeIndex=1,
                          SpellVisualID_1=GF_AMPLIFY,
                          AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- GF5 Choking Smoke (heroic) --------------------------------------------------------------------------------------

choking_smoke_214963 = spell(
    id=214963, name='Choking Smoke', school=School.FIRE, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES | ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_SMOKE,
    notes=f'{_D6}, GF5 heroic: every blown charge adds a stack on everyone in the cave for the rest of the fight (four '
          'at most); the script reasserts the count every second and deals 1% a stack (214964). Not dispellable, '
          'NO_IMMUNITIES (rule 27); dropped on a map change; removed from everyone on his reset, evade or death. Smoke '
          'Aura Visual 12898\'s SV 2718 (V: pale wisps; the minted ember smoke 90810 is the alternate).',
    raw_overrides=kit_raw('Smoke from the burning rubble fills the cave.',
                          'Fire damage every second for each blown charge.', instant=True,
                          SpellVisualID_1=GF_SMOKE, CumulativeAura=SMOKE_STACK_LIMIT, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

choking_smoke_hit_214964 = resolve_copy(
    214964, 'Choking Smoke', School.FIRE, 'Burning smoke chokes you.',
    f'{_D6}, GF5 heroic: every second while a charge has blown, every player in the cave: 1% of the reference row per '
    'blown charge (up to 4%), the tank row on the tank, no Weakened (the group failure, capped by the four charges; '
    'registry tag 86). A copy of the resolve spell (Fire), so an amplified player takes 1.5% a stack.',
    icon=_ICON_SMOKE,
)
