"""
Stormwind Stockade build D6: Bazil Thredd (1716), normal and heroic
(.agents/plans/stormwind-stockade-build/stormwind-stockade-build.HANDOFF.md s3.5 D6 digest, s3.6, s3.8, s10 #20;
build spec docs/dungeons/stormwind-stockade-rework.md "Bazil Thredd", SP 1390-1778). WP-D6 owns this file: its spells
216870-216888 (StockadeRework.h kSpellsBazil 216870-216929; BazilLogic.h names the same ids), the Stockade Rioter
301526, and the boss's binding. The engine side is modules/mod-dungeon-bosses src/Stockade/boss_bazil_thredd_rework.cpp.

- 1716 Bazil Thredd: bound by boss_columns (_common.py; S0's): boss_bazil_thredd_rework, SmartAI off (the S0 rev drops
  stock rows 0-3: Dual Wield, line 0, Smoke Bomb 7964, Battle Shout 9128; the script casts Dual Wield 674 and replaces
  the other two with the copies below, 7964 and 9128 are never edited), the normal HealthModifier 60.09 (42,003, s3.6),
  immunity set 1972 (stun immune, s7 #9 A), INSTANCE_BIND with both assist flags, detection 12; the stock
  DamageModifier 1.7 stays (BT7 "stock melee"). Heroic 250,000 and the hard mode's 375,000 are WP-H's override and the
  script's (StockadeRework.h Health). He is summoned by the instance at Hamhock's death (ruling 46) and runs out into
  Hamhock's hall at the pull (s10 #20).
- 301526 Stockade Rioter (Defias Rioter 5043 is taken): the waves (BT1) and the hard mode's stream. Faction 17 (s7 #10
  A), humanoid, level 24-25, ordinary threat, the stock rioter's four looks, no loot (s7 #30 i), neither calls nor
  answers assistance. Health is the script's (600 / 7,500, StockadeRework.h Health::kStockadeRioter; heroic waves 3,750
  below 9 rescued guards, BazilLogic.h RioterHealth, rioter waves A; the template's 0.86 is 600 at level 25); its
  heroic body is WP-H's (world/dungeons/stormwind_stockade.py extra= and _KIT_ADD_HEROIC). npc_stockade_rioter.

Spells. The registry hits (the cloud's tick, the marks, the Flurry's cone, the ambush) deal their damage through dungeon
copies of the mod-boss-mechanics resolve spell; the burst, the Flurry's tick on the tank and a guard's soaked mark are
the kit's generic percent spell (spell_dungeon_refflat_damage: the percent in hundredths, heroic in MiscValueB); the
rest are auras, cast bars and looks:

  216870  Rally              BT1 the 1.5 s shout (yell line 9; the Last Rally line 13); Battle Shout's SV 246
  216871  Riled              BT1 +25% damage done a stack on a rioter (cap 3 normal by script; 100 the DBC ceiling)
  216872  Smoke Bomb         BT2 the 1.5 s palm (emote line 10); Smoke Bomb 8817's SV 1164 (its cast kit only)
  216873  Smoke Bomb         BT2 the burst to everyone: 8% / 15% Nature
  216874  Smoke              BT2 the cloud stalker's look (SV 90950, the Ascension Tol Dagor smoke)
  216875  Choking            BT2 the cloud's tick: 10% / 20% Nature every 2 s (resolve copy)
  216876  Choking            BT2 a player in smoke: -50% hit chance, melee, ranged and spells (SV 90810)
  216877  Shrouded           BT2 Bazil in smoke: -75% damage taken (SV 90956)
  216878  Into the Smoke     BT4 / BT5 the vanish look on him or a rioter (Vanish's SV 255)
  216879  Marked             BT4 / BT5 the mark's clock on a player (Hunter's Mark's SV 3239)
  216880  Out of the Smoke   BT4 the strike: 40% / 60% Physical + Weakened (resolve copy; Ambush's SV 155)
  216881  Flurry             BT6 the 1.5 s wind-up (emote line 12)
  216882  Flurry             BT6 the 3 s blades look on him (SV 90955)
  216883  Flurry             BT6 the cone's tick: 10% / 15% Physical every 0.5 s (resolve copy)
  216884  Flurry             BT6 the same tick on his victim (the frontal is TankExempt; rule 17)
  216885  Into the Smoke     BT3 the dash look (Charge's SV 867)
  216886  Smoke Clears       BT6 heroic / HM4: a cloud blown away (SV 12200 on its stalker)
  216887  Ambush             BT5 heroic: a rioter's strike, 60% Physical, no Weakened (s7 #28 A; resolve copy)
  216888  Out of the Smoke   HM9: a player soaking a guard's mark takes 60%, no Weakened
  216889-216929 spare

Visual ids are WP-V's (._visuals BT_*); every look is unconfirmed until seen in game.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    FLAGS_EXTRA_DONT_CALL_ASSISTANCE,
    FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    HEALTH_MODIFIER,
    KIT_CREATURE,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    boss_columns,
    cast_bar,
    heroic_entry,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    BT_CHOKE,
    BT_CLEAR_CLOUD,
    BT_CLOUD,
    BT_DASH,
    BT_FLURRY,
    BT_MARK,
    BT_RALLY,
    BT_RILED,
    BT_SHROUDED,
    BT_SMOKE_BOMB_PALM,
    BT_STRIKE,
    BT_VANISH,
    DISPLAY_RIOTERS,
)

BAZIL = 1716
STOCKADE_RIOTER = 301526

bazil_thredd_1716 = creature_template_columns(BAZIL, **boss_columns('boss_bazil_thredd_rework', HEALTH_MODIFIER[BAZIL]))

_D6 = 'Stormwind Stockade build WP-D6 (Bazil Thredd)'
_SCRIPT_REFFLAT = ('Stormwind Stockade: a percent of reference health in hundredths, set at launch by the kit\'s '
                   'spell_dungeon_refflat_damage (DungeonKit::RefFlatOn; the tank row on the tank)')
_REFFLAT = 'spell_dungeon_refflat_damage'

# Spell ids (BazilLogic.h BazilSpells).
(RALLY, RILED, SMOKE_BOMB, SMOKE_BURST, SMOKE_CLOUD, CHOKING_TICK, CHOKING, SHROUDED, INTO_THE_SMOKE, MARKED,
 OUT_OF_THE_SMOKE, FLURRY, FLURRY_BLADES, FLURRY_TICK, FLURRY_TANK, DASH, CLOUD_CLEARED, AMBUSH,
 GUARDED_STRIKE) = range(216870, 216889)

_TARGET_UNIT_TARGET_ENEMY = 6
_AURA_MOD_HIT_CHANCE = 54           # SPELL_AURA_MOD_HIT_CHANCE (SpellAuraDefines.h): melee and ranged hit chance

_ATTR0_DO_NOT_DISPLAY = 0x00000080
_ATTR0_DO_NOT_LOG = 0x00000100
_ATTR0_NO_ACTIVE_DEFENSE = 0x00200000
_ATTR1_NO_REDIRECTION = 0x00000008
_ATTR1_NO_REFLECTION = 0x00000080
_ATTR1_NO_THREAT = 0x00000400
_ATTR2_IGNORE_LINE_OF_SIGHT = 0x00000004
_ATTR2_CANT_CRIT = 0x20000000
_ATTR3_NOT_A_PROC = 0x00000200
_ATTR3_ALWAYS_HIT = 0x00040000

# AURA_INTERRUPT_FLAG_CHANGE_MAP (SpellDefines.h): a map change or a logout drops it, so nothing outlives the instance.
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_SCHOOL_MASK_ALL = 127
_DEFENSE_MAGIC = 1
_DEFENSE_MELEE = 2

# Icons (the working-copy Spell.dbc).
_ICON_BATTLE_SHOUT = 456            # Battle Shout 2048 / 9128
_ICON_SMOKE_BOMB = 157              # Smoke Bomb 7964
_ICON_VANISH = 252                  # Vanish 1856
_ICON_STEALTH = 250                 # Stealth 1784
_ICON_HUNTERS_MARK = 538            # Hunter's Mark 1130
_ICON_AMBUSH = 856                  # Ambush 8676
_ICON_BLADE_FLURRY = 1477           # Blade Flurry 13877
_ICON_CHARGE = 457                  # Charge 100

# Numbers (BazilLogic.h Tune; lib/test_stormwind_stockade_bazil.py pins them).
_RALLY_CAST_MS = 1500               # kRallyCastMs
_SMOKE_CAST_MS = 1500               # kSmokeCastMs
_FLURRY_WINDUP_MS = 1500            # kFlurryWindupMs
_FLURRY_MS = 3000                   # kFlurryMs
_SMOKE_AURA_MS = 1500               # kSmokeAuraMs (refreshed every 0.5 s while inside)
_MARK_AURA_MS = 30000               # the script sets each mark's clock to its strike (2 s, then 1.5 s apart)
_RILED_PCT = 25                     # kRiledPctPerStack
_RILED_STACKS = 100                 # kRiledCeiling: the heroic technical ceiling (normal capped at 3 by script)
_CHOKE_MISS = -50                   # kChokeMissPct
_SHROUDED_TAKEN = -75               # kShroudedTakenPct
_BURST = (800, 1500)                # kBurstPct x 100 (normal, heroic)
_FLURRY_TANK = (1000, 1500)         # kFlurryPct x 100
_GUARDED = (6000, 6000)             # kAmbushPct x 100 (HM9: 60%, the hard mode only)


def _refflat(spell_id: int, name: str, school: School, pct: tuple[int, int], desc: str, notes: str, *, icon: int,
             visual: int = 0, defense: int = _DEFENSE_MAGIC):
    """An instant hit of `pct` hundredths of the reference row (heroic in MiscValueB), cast by Bazil (triggered) on
    its target: spell_dungeon_refflat_damage sets the value at launch. Ignores caster modifiers, no redirection or
    reflection, always hits, cannot crit (rule 2)."""
    raw = kit_raw(desc, instant=True, DefenseType=defense, InterruptFlags=0, PreventionType=0,
                  EffectMiscValueB_1=pct[1],
                  AttributesEx=_ATTR1_NO_REDIRECTION | _ATTR1_NO_REFLECTION | _ATTR1_NO_THREAT,
                  AttributesEx2=_ATTR2_IGNORE_LINE_OF_SIGHT | _ATTR2_CANT_CRIT,
                  AttributesEx3=_ATTR3_NOT_A_PROC | _ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
                  AttributesEx4=ATTR4_NO_CAST_LOG)
    if visual:
        raw['SpellVisualID_1'] = visual
    s = spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, attributes=_ATTR0_NO_ACTIVE_DEFENSE,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=pct[0] - 1, die_sides=1,
                        implicit_target_a=_TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_REFFLAT)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )
    scripted_by(s, _REFFLAT)
    return s


def _look(spell_id: int, name: str, visual: int, icon: int, duration_ms: int, notes: str, *, target: int,
          debuff: bool = False, aura_desc: str = '', desc: str = ''):
    """A DUMMY aura that carries a look (its StateKit plays while the aura is up). Not passive: a passive aura is never
    sent to the client (custom-spells.md). No dispel type; lands through immunities; dropped on a map change."""
    attributes = ATTR0_NO_IMMUNITIES | (ATTR0_AURA_IS_DEBUFF if debuff else (_ATTR0_DO_NOT_DISPLAY | _ATTR0_DO_NOT_LOG))
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0, attributes=attributes, cast_time_ms=0,
        cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
        range_yards=RANGE_SELF if target == TARGET_UNIT_CASTER else 100.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=target)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, aura_desc, CastingTimeIndex=1, SpellVisualID_1=visual,
                              AttributesEx=_ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                              AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
    )


def _self_look(spell_id: int, name: str, visual: int, icon: int, notes: str):
    """Visual only: an instant DUMMY the caster casts on itself (triggered)."""
    return spell(
        id=spell_id, name=name, school=School.NORMAL, attributes=_ATTR0_DO_NOT_DISPLAY | _ATTR0_DO_NOT_LOG,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=0, effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx4=ATTR4_NO_CAST_LOG),
    )


# --- 301526 Stockade Rioter -------------------------------------------------------------------------------------------

stockade_rioter_301526 = creature_template(
    STOCKADE_RIOTER, 'Stockade Rioter', **{
        **KIT_CREATURE, 'minlevel': 24, 'maxlevel': 25, 'rank': 0, 'unit_class': 1, 'HealthModifier': 0.86,
        'DamageModifier': 1.0, 'unit_flags': 0,
        'flags_extra': FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
        'detection_range': 12.0, 'lootid': 0, 'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0, 'maxgold': 0,
        'ScriptName': 'npc_stockade_rioter', 'difficulty_entry_1': heroic_entry(STOCKADE_RIOTER),
    },
)
for _idx, _display in enumerate(DISPLAY_RIOTERS):
    creature_model(STOCKADE_RIOTER, display_id=_display, idx=_idx)

# --- BT1 Rally --------------------------------------------------------------------------------------------------------

rally_216870 = cast_bar(
    RALLY, 'Rally', _RALLY_CAST_MS, 'Calls the riot through the door.',
    f'{_D6}, BT1: the Rally (the stock Battle Shout 9128, changed; never cast), at 10 s, then every 25 s, and once at '
    '50% (the Last Rally): a 1.5 s shout (yell line 9; the Last Rally line 13). When it ends every living rioter gains '
    'Riled (216871), then a wave comes through his door: 6 less one per three rescued guards (normal), 6 plus one per '
    'earlier Rally less the guards\' share (heroic); the stopped ones fall to the door roster. Not kickable '
    '(cast_bar). Battle Shout 2048\'s SV 246.',
    icon=_ICON_BATTLE_SHOUT, visual=BT_RALLY,
)

riled_216871 = spell(
    id=RILED, name='Riled', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, base_points=_RILED_PCT,
                    die_sides=0, misc_value=_SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded='Riled: a flat +25% damage done a stack, not a damage or heal value')],
    spell_icon_id=_ICON_BATTLE_SHOUT,
    notes=f'{_D6}, BT1: Riled. Every rioter alive at a Rally gains a stack (DungeonKit::AddStacks, caster Bazil): +25% '
          'damage dealt a stack, all schools; normal capped at 3 by the script (75%), heroic no design cap (the DBC '
          'limit 100 is the technical ceiling, logged; rule 48). Reasserted every second (rule 25). No dispel type, '
          'not stealable (s3.5 table: not dispellable). Lasts until the rioter dies. Shipped red aura SV 90554.',
    raw_overrides=kit_raw('Damage dealt increased.', 'Damage dealt increased by $s1%.', CastingTimeIndex=1,
                          CumulativeAura=_RILED_STACKS, SpellVisualID_1=BT_RILED, AttributesEx=_ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- BT2 Smoke Bomb and the clouds ------------------------------------------------------------------------------------

smoke_bomb_216872 = cast_bar(
    SMOKE_BOMB, 'Smoke Bomb', _SMOKE_CAST_MS, 'Palms a smoke bomb.',
    f'{_D6}, BT2: the palm (the stock Smoke Bomb 7964, changed: no stun; never cast), at 8 s, then every 15 s: a 1.5 s '
    'bar (emote line 10), then a 5 yd cloud at his feet (25 s normal, heroic until a Flurry clears it) and the burst '
    '(216873). Not kickable (cast_bar). Smoke Bomb 8817\'s SV 1164 as the cast kit only (its State is a stun pose and '
    'never plays here: the bar is a DUMMY with no aura).',
    icon=_ICON_SMOKE_BOMB, visual=BT_SMOKE_BOMB_PALM,
)

smoke_burst_216873 = _refflat(
    SMOKE_BURST, 'Smoke Bomb', School.NATURE, _BURST, 'The smoke bursts.',
    f'{_D6}, BT2: the burst as the cloud lands: 8% (heroic 15%) of the reference row to every player of the fight (the '
    'tank row on the tank), Nature, unavoidable, cast by Bazil (triggered) on each. No look of its own (the cloud is '
    'the look).',
    icon=_ICON_SMOKE_BOMB,
)

smoke_cloud_216874 = _look(
    SMOKE_CLOUD, 'Smoke', BT_CLOUD, _ICON_SMOKE_BOMB, -1,
    f'{_D6}, BT2: the cloud\'s look. The shared cloud stalker 301537 casts it on itself (triggered) where the bomb '
    'lands and keeps it for the cloud\'s life (25 s normal; heroic until a Flurry or a torch clears it). V\'s SV 90950 '
    '(the Ascension Tol Dagor smoke at 0.25, about 10 yd across; fallback SV 14902). The registry\'s persistent zone '
    'draws the marker and deals the tick (216875).',
    target=TARGET_UNIT_CASTER,
)

choking_tick_216875 = resolve_copy(
    CHOKING_TICK, 'Choking', School.NATURE, 'The smoke chokes everyone inside it.',
    f'{_D6}, BT2: the cloud\'s tick: 10% (heroic 20%) of the reference row every 2 s to anyone inside a 5 yd cloud, '
    'the tank too (its own row), through the registry (a persistent zone, owner Bazil). Copy of the resolve spell '
    '205004 (Nature). No Weakened (lingering, SP BT2 "None").',
    icon=_ICON_SMOKE_BOMB,
)

choking_216876 = spell(
    id=CHOKING, name='Choking', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=_SMOKE_AURA_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=_AURA_MOD_HIT_CHANCE, base_points=_CHOKE_MISS, die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded='Choking: a flat -50% hit chance, not a damage or heal value'),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_SPELL_HIT_CHANCE, base_points=_CHOKE_MISS,
                    die_sides=0, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded='Choking: a flat -50% spell hit chance, not a damage or heal value')],
    spell_icon_id=_ICON_SMOKE_BOMB,
    notes=f'{_D6}, BT2: a player standing in smoke (a cloud, or the hard mode\'s dark at Lights Out) misses half of '
          'their attacks and spells: -50% melee and ranged hit chance, -50% spell hit chance. Bazil puts it on '
          '(caster Bazil) every 0.5 s while they stand inside, so it falls off 1.5 s after they leave. Not dispellable '
          '(rule 27), lands through immunities, dropped on a map change. The shipped choking look SV 90810.',
    raw_overrides=kit_raw('Choking. Attacks and spells may miss.', 'Choking. Attacks and spells may miss.',
                          CastingTimeIndex=1, SpellVisualID_1=BT_CHOKE, AttributesEx=_ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

shrouded_216877 = spell(
    id=SHROUDED, name='Shrouded', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=_SMOKE_AURA_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                    base_points=_SHROUDED_TAKEN, die_sides=0, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded='Shrouded: a flat -75% damage taken, not a damage or heal value')],
    spell_icon_id=_ICON_STEALTH,
    notes=f'{_D6}, BT2: Shrouded. While Bazil stands in smoke the AI keeps it on him (every 0.5 s), so it ends 1.5 s '
          'after he leaves: -75% damage taken, every school. A damage-taken aura, not one of set 1972\'s mechanics '
          '(RB-5). Not dispellable or stealable (the tank answers it by walking him out). V\'s gray tint SV 90956 '
          '(fallback SV 1845).',
    raw_overrides=kit_raw('Hidden in the smoke.', 'Damage taken reduced.', CastingTimeIndex=1,
                          SpellVisualID_1=BT_SHROUDED, AttributesEx=_ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- BT4 Out of the Smoke, BT5 the ambush -----------------------------------------------------------------------------

into_the_smoke_216878 = _look(
    INTO_THE_SMOKE, 'Into the Smoke', BT_VANISH, _ICON_VANISH, _MARK_AURA_MS,
    f'{_D6}, BT4 / BT5: the vanish look. Bazil wears it from a mark cast until his last strike (the script sets the '
    'clock); a rioter (BT5, heroic) wears it while it hides in a cloud (the script swaps its display to the invisible '
    'stalker skin and makes it unselectable; the bots\' boss data ignores a rioter with this aura). Vanish 1856\'s SV '
    '255. Look only.',
    target=TARGET_UNIT_CASTER,
)

marked_216879 = _look(
    MARKED, 'Marked', BT_MARK, _ICON_HUNTERS_MARK, _MARK_AURA_MS,
    f'{_D6}, BT4 / BT5: the mark on a player (the tank included), cast by Bazil; the script sets its clock to the '
    'strike (2 s, then 1.5 s apart on heroic) while a 4 yd circle sits on the spot. Not dispellable (rule 27), lands '
    'through immunities. Hunter\'s Mark 1130\'s SV 3239.',
    target=TARGET_UNIT_TARGET_ANY, debuff=True, desc='About to be struck from the shadows.',
    aura_desc='About to be struck from the shadows.',
)

out_of_the_smoke_216880 = resolve_copy(
    OUT_OF_THE_SMOKE, 'Out of the Smoke', School.NORMAL, 'He steps out of the smoke and strikes.',
    f'{_D6}, BT4: the strike on a marked spot: 40% (heroic 60%) of the row + Weakened to everyone in the 4 yd circle, '
    'the tank too (its own row), through the registry; he steps out 2 yd behind the spot (on the hall\'s floor). A '
    'marked player standing in smoke gets no circle: the same hit lands at once in 1 yd of them. Copy of the resolve '
    'spell 205001 (Physical). Ambush 8676\'s SV 155 on every unit hit.',
    icon=_ICON_AMBUSH, visual=BT_STRIKE,
)

# --- BT6 Flurry -------------------------------------------------------------------------------------------------------

flurry_216881 = cast_bar(
    FLURRY, 'Flurry', _FLURRY_WINDUP_MS, 'Raises both blades.',
    f'{_D6}, BT6: the 1.5 s wind-up (emote line 12): normal below 50% every 12 s, heroic from 12 s every 12 s. Then '
    '3 s of blades: an 8 yd 90 degree frontal (s7 #24 A; 216883 to anyone in it, 216884 on his victim). Not kickable '
    '(cast_bar). No look of its own (the blades are 216882).',
    icon=_ICON_BLADE_FLURRY,
)

flurry_blades_216882 = _look(
    FLURRY_BLADES, 'Flurry', BT_FLURRY, _ICON_BLADE_FLURRY, _FLURRY_MS,
    f'{_D6}, BT6: the blades on Bazil for the Flurry\'s 3 s (cast on himself, triggered, as the wind-up ends). V\'s SV '
    '90955 (the Ascension rogue blade flurry; fallback the shipped Fan of Knives SV 90376; never SV 211, a holy fire '
    'ring). The BM frontal draws the cone.',
    target=TARGET_UNIT_CASTER,
)

flurry_tick_216883 = resolve_copy(
    FLURRY_TICK, 'Flurry', School.NORMAL, 'Both blades cut everything in front of him.',
    f'{_D6}, BT6: the cone\'s tick: 10% (heroic 15%) of the row every 0.5 s for 3 s to anyone in the 8 yd 90 degree '
    'cone in front of him, through the registry. The frontal is TankExempt (BM-S Q4: the bot tank learns the source '
    'and the hard mode\'s protect list can turn it); his victim takes 216884 instead. Heroic: every cloud the cone '
    'touches is blown away. Copy of the resolve spell 205001 (Physical).',
    icon=_ICON_BLADE_FLURRY,
)

flurry_tank_216884 = _refflat(
    FLURRY_TANK, 'Flurry', School.NORMAL, _FLURRY_TANK, 'Both blades cut the target.',
    f'{_D6}, BT6 (rule 17, mechanics include the tank): the Flurry\'s tick on his victim in front of him, every 0.5 s '
    'for 3 s: 10% (heroic 15%) of the tank row, Physical (armor applies: SP "against a tank\'s health and armor"), '
    '60% / 90% in all. Cast by Bazil (triggered). Melee defense type, always hits.',
    icon=_ICON_BLADE_FLURRY, defense=_DEFENSE_MELEE,
)

# --- BT3 the dash, the cloud cleared ----------------------------------------------------------------------------------

dash_216885 = _self_look(
    DASH, 'Into the Smoke', BT_DASH, _ICON_CHARGE,
    f'{_D6}, BT3: the dash into the nearest cloud (normal below 50%, heroic from the pull, every 15 s between bombs): '
    'Charge 100\'s SV 867 (the trail and dust) on Bazil as he moves. Look only; the move is the script\'s MoveCharge.',
)

cloud_cleared_216886 = _self_look(
    CLOUD_CLEARED, 'Smoke Clears', BT_CLEAR_CLOUD, _ICON_SMOKE_BOMB,
    f'{_D6}, BT6 heroic and the hard mode\'s torches: a cloud blown away. Its stalker casts it on itself as the cloud '
    'aura goes, then despawns 1 s later. SV 12200 (a dust poof; alternate SV 8083). Look only.',
)

# --- BT5 heroic ambush, HM9 a guard's mark ----------------------------------------------------------------------------

ambush_216887 = resolve_copy(
    AMBUSH, 'Ambush', School.NORMAL, 'A rioter steps out of the smoke and strikes.',
    f'{_D6}, BT5 heroic: a rioter that reaches a cloud vanishes, marks a player (2 s, a 4 yd circle) and steps out '
    'behind the spot: 60% of the row to everyone in the circle, the tank too, through the registry (owner Bazil, rule '
    '2). No Weakened (s7 #28 A: many sources). A marked player in smoke gets no circle (the hit lands at once). Copy '
    'of the resolve spell 205001 (Physical). Ambush 8676\'s SV 155 on every unit hit.',
    icon=_ICON_AMBUSH, visual=BT_STRIKE,
)

guarded_strike_216888 = _refflat(
    GUARDED_STRIKE, 'Out of the Smoke', School.NORMAL, _GUARDED, 'Takes the strike for a guard.',
    f'{_D6}, HM9 (the hard mode; the package marks the guards, D6 strikes them): a player standing in a marked '
    'guard\'s 4 yd circle (a 1-body Soak) takes the strike for him: 60% of the row, Physical, no Weakened (SP: "the '
    'job done right"). Cast by Bazil (triggered) on the first soaker. Ambush 8676\'s SV 155.',
    icon=_ICON_AMBUSH, visual=BT_STRIKE,
)
