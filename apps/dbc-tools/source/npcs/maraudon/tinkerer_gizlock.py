"""
Maraudon build D8, Tinkerer Gizlock (13601) (.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.5 D8, s3.6; build
spec docs/dungeons/maraudon-rework.md "Tinkerer Gizlock"). WP-D8 owns this file: its spells sit in 222760-222829, its
creatures in 302084-302091 (modules/mod-dungeon-bosses src/Maraudon/MaraudonRework.h; GizlockLogic.h names the same
ids; the texts and the stock SmartAI rows are the core SQL rev rev_tinkerer_gizlock_maraudon.sql).

- 13601 Tinkerer Gizlock: WP-S0's binding below (boss_binding: the boss script, SmartAI off, the s3.6 normal
  HealthModifier, immunity -65 (stock, kept), INSTANCE_BIND with both assist flags, detection 12): warrior 48 base 2,062
  x 111.543 = 230,002; the stock DamageModifier, level, rank and faction stay. One creature_template_columns call per
  entry (never declare it twice). His heroic 480,000 is WP-H's (source/world/dungeons/maraudon.py).
- 302084 Hypertech Mine: the look of a mine (no script, nobody targets it; the kit's TwoRingMines / MineField own the
  trigger and the blast). Goblin Land Mine 7527's model (CDI 6271) while it arms; the script swaps it to the mound
  (CDI 90422, normal) or to nothing (CDI 11686, heroic) once it buries itself.
- 302085 Bomb Blast: an invisible stalker on a Bomb's landing that plays the blast.

Neither helper gets a heroic template (s3.12: stalkers and helpers nobody targets get none).

The S0 rev moves his spawn to ruling 6's point and hides the four Diemetradons there (spawnMask 0).

Spells. Everything but the three bars is cast triggered by the script (instant, no lockout):

  222760  Bomb               the 2 s bar (the registry's two 5 yd circles land with it)
  222761  Bomb               the circle's resolve copy: 30% (heroic 60%), Fire, Weakened
  222762  Bomb               the blast on the landing's stalker, SV 94180
  222763  Hypertech Mine     a mine's blast, resolve copy: 35% (heroic 70%), Fire, Weakened
  222764  Hypertech Mine     the blast on the mine as it goes, SV 889
  222765  Mine Glow          the blink while it arms and the glow under a flash (6 s), SV 94183
  222766  Hypertech Mine     a blast within 5 yd of him: 1% of his health (the script's amount)
  222767  Flash Bomb         the 1.5 s bar
  222768  Flash Bomb         8% (heroic 15%) on every fight player, Fire, SV 94181
  222769  Flash Bomb         6 s: the mines' markers show (invisibility detection type 11 at 10)
  222770  Goblin Dragon Gun  the 2 s wind-up bar
  222771  Goblin Dragon Gun  the flame's channel look (channel fields only, never cast), SV 94182
  222772  Goblin Dragon Gun  the cone's tick, resolve copy: 8% (heroic 15%) a second, Fire
  222773  Mine, Not Yours    heroic: the 8 s mark over the pointed-at player, SV 94014
  222774  Mine Furrow        heroic: the furrow on a digging mine, SV 94184
  222775  Shoot              the bullet on his stock Shoot 16100 (it has none), SV 567
  222776-222829 spare.

Visual ids are WP-V's ._visuals (GZ_*); the mine blast 889 and the invisible display are stock.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR0_DO_NOT_LOG,
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ATTR3_ALWAYS_HIT,
    RESOLVE_RAW,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_NOT_SPECIFIED,
    aura_text,
    boss_binding,
    boss_emote,
    cast_bar,
    kit_creature,
    kit_helper,
    kit_raw,
    resolve_copy,
    self_visual,
    yell,
)
from ._visuals import (
    DISPLAY_INVISIBLE_STALKER,
    GZ_BEACONS,
    GZ_BOMB,
    GZ_FLASH,
    GZ_FURROW,
    GZ_GLOW,
    GZ_GUN,
    GZ_MINE_CDI,
    GZ_SHOT,
)

GIZLOCK = 13601
HYPERTECH_MINE = 302084
BOMB_BLAST = 302085

tinkerer_gizlock_13601 = creature_template_columns(GIZLOCK, **boss_binding(GIZLOCK))

_D8 = 'Maraudon build WP-D8 (Tinkerer Gizlock)'

# --- ids (GizlockLogic.h GizlockSpells: kSpellSlice.first + n) -------------------------------------------------------

SPELL_BOMB_BAR = 222760
SPELL_BOMB_HIT = 222761
SPELL_BOMB_LOOK = 222762
SPELL_MINE_HIT = 222763
SPELL_MINE_BLAST_LOOK = 222764
SPELL_MINE_GLOW = 222765
SPELL_MINE_SELF_HIT = 222766
SPELL_FLASH_BAR = 222767
SPELL_FLASH_HIT = 222768
SPELL_FLASH_SIGHT = 222769
SPELL_GUN_WINDUP = 222770
SPELL_GUN_CHANNEL = 222771
SPELL_GUN_FLAME = 222772
SPELL_BEACON = 222773
SPELL_FURROW = 222774
SPELL_SHOOT_LOOK = 222775
SPELLS_USED = 16

# --- numbers (GizlockLogic.h Tune; lib/test_mara_gizlock.py pins each against the header) ----------------------------

BOMB_CAST_MS = 2000                 # Tune::kBombCastMs
FLASH_CAST_MS = 1500                # Tune::kFlashCastMs
FLASH_GLOW_MS = 6000                # Tune::kFlashGlowMs (the glow and the sight)
GUN_WINDUP_MS = 2000                # Tune::kGunWindupMs
GUN_CHANNEL_MS = 8000               # Tune::kGunChannelMs
BEACON_MS = 8000                    # Tune::kBeaconMs
SIGHT_TYPE = 11                     # Tune::kSightType (the markers' InvisibilityType, ZF F11)
SIGHT_DETECT = 10                   # Tune::kSightDetect (the markers carry 1)
SHOT_SPEED = 40.0                   # the stock Shoot 16100's missile speed
HELPER_LEVEL = 48

# Stock and minted looks (VISUALS-REPORT GIZLOCK, ._visuals GZ_*).
SV_MINE_BLAST = 889                 # stock (VR: 10865 RISKY, 10873 WRONG); ._visuals has no GZ_ name for it yet
SV_BEACON = GZ_BEACONS[0]           # 94014, the first Dire Maul Raid_UI_FX column

# Icons of the stock spells each one stands in for (stock Spell.dbc SpellIconID, read 2026-12-17).
_ICON_BOMB = 37                     # Bomb 9143
_ICON_FLASH = 170                   # Flash Bomb 29419
_ICON_GUN = 937                     # Goblin Dragon Gun 21833
_ICON_SHOOT = 126                   # Shoot 16100
_ICON_MINE = 90                     # Goblin Land Mine 4100
_ICON_FLARE = 136                   # Flare 1543 (the sight)

# --- engine values (SharedDefines.h, SpellAuraDefines.h) --------------------------------------------------------------

_ATTR1_IS_CHANNELED = 0x00000004
_AURA_MOD_INVISIBILITY_DETECT = 19  # SPELL_AURA_MOD_INVISIBILITY_DETECT (the Zum'rah and Jin'do precedent)

_SCRIPT_EXACT = f'{_D8}: an exact amount from the script (CastCustomSpell base point 0)'
_FIXED_VALUE = f'{_D8}: a detection value, not a damage or heal value'

# --- texts (rule 99: a yell type 14 and boss emotes type 41; hand SQL in rev_tinkerer_gizlock_maraudon.sql, rendered
# by _common.creature_text_sql(GIZLOCK, TEXTS, TEXT_COMMENT); GizlockLogic.h GizlockTexts names the groups). Group 0
# is his stock aggro yell (BroadcastTextId 8852), kept and never rewritten. -------------------------------------------

TEXT_COMMENT = 'Tinkerer Gizlock (Maraudon build D8)'
TEXTS = [
    yell(1, 'Hey! That one was MINE!'),
    boss_emote(2, '%s fires up the Goblin Dragon Gun!'),
    boss_emote(3, '%s points at $n. "Mine!"'),
]


# --- helpers ----------------------------------------------------------------------------------------------------------

def _worn_look(spell_id: int, name: str, visual: int, duration_ms: int, notes: str, *, icon: int):
    """A look a unit wears on itself (DUMMY aura, no handler) for `duration_ms` (-1: until the script removes it): the
    State kit draws on the unit. Hidden from the log and the aura bar."""
    return spell(
        id=spell_id, name=name, school=School.FIRE, dispel=0, mechanic=0,
        attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _script_hit(spell_id: int, name: str, desc: str, notes: str, *, target: int, visual: int = 0, icon: int):
    """A Fire hit whose amount the script sets (CastCustomSpell base point 0, DieSides 0: exact) with the resolve
    attribute set: no active defense, no redirection or reflection, no threat, cannot crit, always hits, ignores line
    of sight and caster modifiers; NO_IMMUNITIES (his own -65 set never refuses the hit near him)."""
    raw = {**RESOLVE_RAW, 'Attributes': RESOLVE_RAW['Attributes'] | ATTR0_NO_IMMUNITIES}
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=School.FIRE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0, implicit_target_a=target,
                        potency_excluded=_SCRIPT_EXACT)],
        spell_icon_id=icon, notes=notes, raw_overrides=kit_raw(desc, **raw),
    )


# --- the helpers ------------------------------------------------------------------------------------------------------

_HELPER = kit_helper(kit_creature(faction=14, type=TYPE_NOT_SPECIFIED), minlevel=HELPER_LEVEL,
                     maxlevel=HELPER_LEVEL, rank=0, unit_class=1)

hypertech_mine_302084 = creature_template(HYPERTECH_MINE, 'Hypertech Mine', **_HELPER)
creature_model(HYPERTECH_MINE, display_id=GZ_MINE_CDI)

bomb_blast_302085 = creature_template(BOMB_BLAST, 'Bomb Blast', **_HELPER)
creature_model(BOMB_BLAST, display_id=DISPLAY_INVISIBLE_STALKER)

# --- Bomb -------------------------------------------------------------------------------------------------------------

bomb_bar_222760 = cast_bar(
    SPELL_BOMB_BAR, 'Bomb', BOMB_CAST_MS, 'Gizlock lobs bombs.',
    f'{_D8}, Bomb: from 6 s, every 12 s: the 2 s bar on himself. The registry\'s 5 yd circle under each of two random '
    'players on his ledge (the tank included) lands with it (222761, tag 1340); each landing scatters 2 (heroic 3) '
    'Hypertech Mines. Waits for a running bar and for the Dragon Gun. Not interruptible (the kick table: none).',
    icon=_ICON_BOMB, school=School.FIRE,
)

bomb_hit_222761 = resolve_copy(
    SPELL_BOMB_HIT, 'Bomb', School.FIRE, 'Caught in the blast.',
    f'{_D8}, Bomb: everyone in a 5 yd circle as the bar ends, the tank included: 30% (heroic 60%) of the reference row '
    '(the tank row on the tank) and Weakened. Copy of the resolve spell (Fire).', icon=_ICON_BOMB,
)

bomb_look_222762 = self_visual(
    SPELL_BOMB_LOOK, 'Bomb', GZ_BOMB,
    f'{_D8}, Bomb: the blast on a landing\'s stalker (302085) as the bar ends. WP-V\'s SV 94180 (a copy of the mine '
    'blast; the stock SV 148 is a StunSwirl and is never wired). Look only.', icon=_ICON_BOMB, school=School.FIRE,
)

# --- Hypertech Mine ---------------------------------------------------------------------------------------------------

mine_hit_222763 = resolve_copy(
    SPELL_MINE_HIT, 'Hypertech Mine', School.FIRE, 'A mine goes off.',
    f'{_D8}, Hypertech Mine: a mine 3 s after it lands is armed; a player within 3 yd sets it off (normal: after the '
    'kit\'s 0.5 s grace; heroic at once) and everyone within 5 yd, the tank included, takes 35% (heroic 70%) of the '
    'reference row (the tank row on the tank) and Weakened. Normal: the kit\'s TwoRingMines, a cap of 16 (tag '
    '1341). Heroic: ONE kit MineField (one ZoneSet, tag 1342), no cap, a blast sets off every mine within 8 yd. The '
    'flame sets off every mine it sweeps (tag 1344). Copy of the resolve spell (Fire).', icon=_ICON_MINE,
)

mine_blast_look_222764 = self_visual(
    SPELL_MINE_BLAST_LOOK, 'Hypertech Mine', SV_MINE_BLAST,
    f'{_D8}, Hypertech Mine: the blast on the mine\'s look (302084) as it goes, which then despawns. The stock SV 889 '
    '(VR: 10865 RISKY, 10873 WRONG). Look only.', icon=_ICON_MINE, school=School.FIRE,
)

mine_glow_222765 = _worn_look(
    SPELL_MINE_GLOW, 'Mine Glow', GZ_GLOW, FLASH_GLOW_MS,
    f'{_D8}, Hypertech Mine: the blink on a mine\'s look while it arms (the script takes it off when the mine buries '
    'itself) and the glow on every mine under a Flash Bomb (6 s; on heroic the glow is the only look a buried mine '
    'has). WP-V\'s SV 94183 (flare_state_base at 0.3). Look only.', icon=_ICON_FLARE,
)

mine_self_hit_222766 = _script_hit(
    SPELL_MINE_SELF_HIT, 'Hypertech Mine', 'His own mine goes off under him.',
    f'{_D8}, Mine near him: a mine that goes off within 5 yd of him takes 1% of his maximum health (the spec\'s 2% '
    'halved). Cast on himself with the amount; never the killing blow (the script skips it when it would be). Tag '
    '1346 in the log.', target=TARGET_UNIT_CASTER, icon=_ICON_MINE,
)

# --- Flash Bomb -------------------------------------------------------------------------------------------------------

flash_bar_222767 = cast_bar(
    SPELL_FLASH_BAR, 'Flash Bomb', FLASH_CAST_MS, 'Gizlock primes a flash bomb.',
    f'{_D8}, Flash Bomb: from 10 s, every 20 s: the 1.5 s bar on himself, then 222768 on every fight player and the '
    'mines glow 6 s. Waits for a running bar and for the Dragon Gun. Not interruptible.',
    icon=_ICON_FLASH, school=School.FIRE,
)

flash_hit_222768 = _script_hit(
    SPELL_FLASH_HIT, 'Flash Bomb', 'A blinding flash.',
    f'{_D8}, Flash Bomb: 8% (heroic 15%) of the reference row on every fight player (his threat list), the tank row on '
    'the tank. Unavoidable (the healer\'s check). Exact amount from the script. WP-V\'s SV 94181 (the stock 12861 '
    'without its Fear State).', target=TARGET_UNIT_TARGET_ENEMY, visual=GZ_FLASH, icon=_ICON_FLASH,
)

flash_sight_222769 = spell(
    id=SPELL_FLASH_SIGHT, name='Flash Bomb', school=School.FIRE, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=FLASH_GLOW_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=_AURA_MOD_INVISIBILITY_DETECT,
                    base_points=SIGHT_DETECT, die_sides=0, misc_value=SIGHT_TYPE,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_FIXED_VALUE)],
    spell_icon_id=_ICON_FLARE,
    notes=f'{_D8}, Flash Bomb: 6 s on every fight player with the flash: sees the mines\' registry markers (normal: '
          'the trigger and blast rings are drawn SeenOnlyWith invisibility type 11; the markers carry 1, this aura '
          'detects 10). Heroic draws no ring (the glow is the look). A debuff so it cannot be clicked off; not '
          'dispellable; removed with his cleanup.',
    raw_overrides=kit_raw('The flash shows the buried mines.', aura_text('You can see the buried mines.'),
                          instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- Goblin Dragon Gun ------------------------------------------------------------------------------------------------

gun_windup_222770 = cast_bar(
    SPELL_GUN_WINDUP, 'Goblin Dragon Gun', GUN_WINDUP_MS, 'Gizlock fires up the Goblin Dragon Gun.',
    f'{_D8}, Goblin Dragon Gun: from 18 s, every 25 s: the emote and the 2 s wind-up at his target, rooted. Then the '
    '8 s channel (222771\'s look, 222772\'s ticks). Bomb and Flash Bomb wait for the whole gun. Not interruptible.',
    icon=_ICON_GUN, school=School.FIRE,
)

gun_channel_222771 = spell(
    id=SPELL_GUN_CHANNEL, name='Goblin Dragon Gun', school=School.FIRE, dispel=0, mechanic=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=GUN_CHANNEL_MS,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_GUN,
    notes=f'{_D8}, Goblin Dragon Gun: the flame\'s look for the 8 s channel. Never cast: the script writes this id '
          'into his channel fields (UNIT_CHANNEL_SPELL, the Zul\'Farrak precedent) while he turns after his target '
          'at 30 degrees a second; the registry\'s turning cone owns the hit (222772). WP-V\'s SV 94182 (the stock '
          '2857 at 1.6, about 20 yd; 2857 itself is 12.5 yd and is never wired). Unconfirmed in game.',
    raw_overrides=kit_raw('', '', instant=True, InterruptFlags=0, ChannelInterruptFlags=0, PreventionType=0,
                          SpellVisualID_1=GZ_GUN, AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

gun_flame_222772 = resolve_copy(
    SPELL_GUN_FLAME, 'Goblin Dragon Gun', School.FIRE, 'Burned by the flame.',
    f'{_D8}, Goblin Dragon Gun: a tick a second for the 8 s channel on everyone in the 20 yd, 30 degree cone on his '
    'facing, the tank included: 8% (heroic 15%) of the reference row (the tank row on the tank). No Weakened (a '
    'lingering hit). Every mine the cone sweeps goes off. Copy of the resolve spell (Fire).', icon=_ICON_GUN,
)

# --- Mine, Not Yours (heroic) -----------------------------------------------------------------------------------------

beacon_222773 = spell(
    id=SPELL_BEACON, name='Mine, Not Yours', school=School.FIRE, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=BEACON_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_MINE,
    notes=f'{_D8}, Mine, Not Yours (heroic): 8 s before each Dragon Gun wind-up he points at a random player on his '
          'ledge (the tank included; the emote "%s points at $n. "Mine!"") and every armed mine within 20 yd of them '
          'digs toward them at 3.5 yd/s for 8 s (the kit\'s MineField dig, tag 1345): run them into the gun\'s flame '
          'or away. The mark is a job, it deals nothing. Not dispellable. The shipped Dire Maul beacon SV 94014.',
    raw_overrides=kit_raw('The mines are coming for you.', aura_text('The mines are digging toward you.'),
                          CastingTimeIndex=1, SpellVisualID_1=SV_BEACON, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

furrow_222774 = _worn_look(
    SPELL_FURROW, 'Mine Furrow', GZ_FURROW, -1,
    f'{_D8}, Mine, Not Yours (heroic): the furrow on a digging mine\'s look while it moves (the script takes it off '
    'when the dig ends). WP-V\'s SV 94184 (BurrowEarth_Brown at 0.35). Look only.', icon=_ICON_MINE,
)

# --- Shoot ------------------------------------------------------------------------------------------------------------

shoot_look_222775 = spell(
    id=SPELL_SHOOT_LOOK, name='Shoot', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_SHOOT,
    notes=f'{_D8}, Shoot: the bullet beside his stock Shoot 16100 (every 2 s on his target while out of melee; 16100 '
          'has no SpellVisual). The images\' missile SV 567 at 40 yd/s. Look only.',
    raw_overrides=kit_raw(instant=True, DefenseType=0, Speed=SHOT_SPEED, SpellVisualID_1=GZ_SHOT,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx3=ATTR3_ALWAYS_HIT, AttributesEx4=ATTR4_NO_CAST_LOG),
)
