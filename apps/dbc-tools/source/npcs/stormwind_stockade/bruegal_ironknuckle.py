"""
Stormwind Stockade build WP-D2: Bruegal Ironknuckle (1720), the 30% rare, "Cuffed Together", normal and heroic
(.agents/plans/stormwind-stockade-build/stormwind-stockade-build.HANDOFF.md s3.5 D2 digest, s3.6, s3.10; build spec
docs/dungeons/stormwind-stockade-rework.md "Bruegal Ironknuckle (rare)", BR1-BR5). WP-S0 wrote the binding; WP-D2 owns
this file (its spells: kSpellsBruegal 216640-216689 of modules/mod-dungeon-bosses src/Stockade/StockadeRework.h only;
BruegalLogic.h names the same ids). The 30% roll is the instance's (DATA_BRUEGAL_ROLL; the S0 rev drops his only
SmartAI row, the 70% despawn). No boss-kit adds, no new creatures, no hostages (ruling 12).

The binding (boss_columns, _common.py): the C++ script, SmartAI off, the normal HealthModifier of s3.6 (26,800 = 38.34
on the level 25 warrior base 699; WP-H's heroic 350,000 override), the stun immunity set 1972 (the stock -93 replaced,
s7 #9 A), INSTANCE_BIND with both assist flags, detection 12; the DamageModifier stays stock (1.7, BR5).

Spells. His damage is a percent of the reference row (the tank row on the tank): the snap, the Haymaker and the Rattle
through the registry (resolve copies; the Haymaker a Zone, the snap and the Rattle the kit's RegistryHit), the Shank
through the kit's spell_dungeon_refflat_periodic (hundredths in the value, heroic in EffectMiscValueB). Every damage
spell ignores caster modifiers (rule 2). No cast of his is interruptible and nothing of his is dispellable (s3.5 kick,
dispel and immunity table):

  216640  Slap on the Cuffs    BR1 the 1.5 s bar (not interruptible)
  216641  Cuffed               BR1 the marker on every cuffed player (12 s; heroic: kept on, refreshed every 1 s)
  216642  Cuffed Together      BR1 the chain beam (SV 12156): cast by him on link end B with link end A as the original
                               caster, so the State draws from A to B
  216643  Snapped Taut         BR1 the snap's hit: 30% / 40% Physical and Weakened (resolve copy)
  216644  Snapped Taut         BR1 the drag's look (Death Grip's chain, SV 10906), from a neighbor in the chain
  216645  Haymaker             BR2 the 2 s wind-up bar (not interruptible)
  216646  Haymaker             BR2 the 5 yd circle's hit: 40% / 60% Physical and Weakened (resolve copy, SV 2069)
  216647  Haymaker             BR2 the lunge's look on him (Charge, SV 867)
  216648  Rattle the Chain     BR3 heroic: 10% Physical to every chained player at each cuffing (resolve copy, SV 145)
  216649  Prison Shank         BR4 the draw's look on him (Shank, SV 611)
  216650  Prison Shank         BR4 the bleed: 2% of the reference row a second for 6 s, refreshed by every landed swing
  216651-216689 spare.

Visual ids are WP-V's (._visuals; every look is unconfirmed until seen in game).
"""

from lib.dsl import AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_template_columns, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    HEALTH_MODIFIER,
    TARGET_UNIT_TARGET_ANY,
    boss_columns,
    cast_bar,
    kit_raw,
    resolve_copy,
    self_visual,
)
from ._visuals import (
    BR_BLEED_TICK,
    BR_CAST,
    BR_CHAIN,
    BR_CUFFS,
    BR_HAYMAKER,
    BR_LUNGE,
    BR_RATTLE,
    BR_SHANK,
    BR_SNAP,
)

BRUEGAL = 1720
_D2 = 'Stormwind Stockade build WP-D2 (Bruegal Ironknuckle)'

bruegal_ironknuckle_1720 = creature_template_columns(
    BRUEGAL, **boss_columns('boss_bruegal_ironknuckle_rework', HEALTH_MODIFIER[BRUEGAL]),
)

_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # SpellDefines.h AURA_INTERRUPT_FLAG_CHANGE_MAP: leaving the map
_DEFENSE_MAGIC = 1
_MECHANIC_BLEED = 15

_SCRIPT_PCT = ('Stormwind Stockade D2: a percent of reference health (hundredths in the value, heroic in '
               'EffectMiscValueB), set by the kit\'s spell_dungeon_refflat_periodic (DungeonKit::RefFlatOn)')

# Icons of the stock spells each one stands in for (stock Spell.dbc SpellIconID, read 2026-12-06).
_ICON_SHACKLE = 27          # Shackle 38505
_ICON_DEATH_GRIP = 2723     # Death Grip 49576
_ICON_UPPERCUT = 314        # Uppercut 10966
_ICON_CHARGE = 457          # Charge 100
_ICON_THUNDER_CLAP = 199    # Thunder Clap 6343
_ICON_SHANK = 243           # Shank 15248

# BruegalLogic.h Tune: kCuffCastMs, kCuffMs, kHaymakerCastMs, kShankTickHundredths, kShankMs, kShankTickMs.
CUFF_CAST_MS = 1500
CUFF_MS = 12000
HAYMAKER_CAST_MS = 2000
SHANK_TICK = (200, 200)
SHANK_MS = 6000
SHANK_TICK_MS = 1000


def _cuff_aura(spell_id: int, name: str, visual: int, desc: str, aura_desc: str, notes: str):
    """A cuff aura on a player: DUMMY, 12 s (the script refreshes it every 1 s on heroic, where the cuffs never come
    off), not dispellable and NO_IMMUNITIES (rule 27: a later beat needs it; it lands through Divine Shield), leaving
    the map drops it. TARGET_UNIT_TARGET_ANY: he casts it on players (and with a player as the original caster)."""
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0,
        attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=CUFF_MS,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=_ICON_SHACKLE, notes=notes,
        raw_overrides=kit_raw(desc, aura_desc, CastingTimeIndex=1, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                              AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP, SpellVisualID_1=visual),
    )


# --- BR1 Cuffed Together ---------------------------------------------------------------------------------------------

slap_on_the_cuffs_216640 = cast_bar(
    216640, 'Slap on the Cuffs', CUFF_CAST_MS, 'He snaps a pair of jimmied cuffs onto two of you.',
    f'{_D2}, BR1: the 1.5 s bar at 5 s, then every 20 s (heroic 12 s), on him, with emote line 1. Not interruptible '
    '(InterruptFlags 0, PreventionType 0: a bar that must land, s3.5 table). When it ends the script cuffs two random '
    'players (the tank included; heroic: one more, linked to the last one added, or every link 1 yd shorter once '
    'nobody is left to add), registers the bots\' carried 8 yd Stacks with the bar (4.5 s: the bar and the 3 s to '
    'close) and whispers each new player the partner\'s name. Shackle 38505\'s precast and cast kits only (V BR_CAST, '
    'SV 68; never as the chain).',
    icon=_ICON_SHACKLE, visual=BR_CAST,
)

cuffed_216641 = _cuff_aura(
    216641, 'Cuffed', BR_CUFFS, 'Cuffed to another player.',
    'Chained to another player. Stay close: past the chain\'s length it snaps taut.',
    f'{_D2}, BR1: the marker on every cuffed player, cast by him (triggered) when the bar ends: 12 s on normal (the '
    'pair\'s cuffs), refreshed every 1 s on heroic (the chain never comes off) and reapplied if lost (rule 25). The '
    'script reads the chain from its own state, not from this aura. The optional chains on the chest (V BR_CUFFS, the '
    'minted SV 90954; fallback: none, the beam alone).',
)

cuffed_together_216642 = _cuff_aura(
    216642, 'Cuffed Together', BR_CHAIN, 'The chain between two cuffed players.',
    'The chain to your partner.',
    f'{_D2}, BR1: the chain beam of one link. He casts it (triggered) on link end B with link end A as the original '
    'caster, so the State chain (V BR_CHAIN, SV 12156 Obedience Chains, Beam_ChainIron) draws from A to B; never SV '
    '68 or 8371 as the chain (s3.10). One per link: player i holds the one from player i - 1; redrawn when the chain '
    'changes, refreshed every 1 s on heroic.',
)

snapped_taut_216643 = resolve_copy(
    216643, 'Snapped Taut', School.NORMAL, 'The chain snaps taut.',
    f'{_D2}, BR1: the snap\'s hit on every chained player (normal: the pair) when any link is stretched past its '
    'length after its 3 s to close: 30% (heroic 40%) of the reference row (the tank row on the tank) plus Weakened, '
    'through the kit\'s RegistryHit; the script drags them to the gang\'s middle first. At most one snap every 3 s. '
    'Physical (armor applies, as the spec\'s other Physical hits). Copy of the resolve spell 205001 (Physical). No '
    'look (the drag is 216644).',
    icon=_ICON_SHACKLE,
)

snap_drag_216644 = spell(
    id=216644, name='Snapped Taut', school=School.NORMAL, dispel=0, mechanic=0, attributes=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_DEATH_GRIP,
    notes=f'{_D2}, BR1: the drag\'s look, cast by him (triggered) on each dragged player with a chain neighbor as '
          'the original caster, as the script jumps the player to the gang\'s middle (DungeonKit::JumpTo; the '
          'position change is the script\'s). No effect. Death Grip 49576\'s chain (V BR_SNAP, SV 10906).',
    raw_overrides=kit_raw('Dragged by the chain.', instant=True, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          SpellVisualID_1=BR_SNAP),
)

# --- BR2 Haymaker ----------------------------------------------------------------------------------------------------

haymaker_cast_216645 = cast_bar(
    216645, 'Haymaker', HAYMAKER_CAST_MS, 'He winds up a haymaker.',
    f'{_D2}, BR2: the 2 s wind-up at 10 s, then every 10 s, on him while he faces a random player (a cuffed one '
    'while any are cuffed; the tank included), with emote line 2; the registry\'s 5 yd circle on that spot owns the '
    'hit (216646). Not interruptible. Heroic: the second circle (1.5 s after the first, on another chained player) '
    'has no bar of its own: emote line 2 and the circle are its tell. No look (the lunge and the impact are).',
    icon=_ICON_UPPERCUT,
)

haymaker_216646 = resolve_copy(
    216646, 'Haymaker', School.NORMAL, 'A haymaker from a dwarf who ruled the yard.',
    f'{_D2}, BR2: the 5 yd circle\'s hit on everyone inside as it lands (he lunges to its spot): 40% (heroic 60%) of '
    'the reference row (the tank row on the tank) plus Weakened, through the registry Zone. Physical (armor applies). '
    'Copy of the resolve spell 205001 (Physical). Uppercut 10966\'s impact (V BR_HAYMAKER, SV 2069) on each player '
    'hit.',
    icon=_ICON_UPPERCUT, visual=BR_HAYMAKER,
)

haymaker_lunge_216647 = self_visual(
    216647, 'Haymaker', BR_LUNGE,
    f'{_D2}, BR2: the lunge\'s look, on him (triggered) as he charges to the circle\'s spot when it lands (the move '
    'is the script\'s MoveCharge; he returns to his top threat target after it). Charge 100\'s trail (V BR_LUNGE, SV '
    '867).',
    icon=_ICON_CHARGE,
)

# --- BR3 Rattle the Chain (heroic) -----------------------------------------------------------------------------------

rattle_the_chain_216648 = resolve_copy(
    216648, 'Rattle the Chain', School.NORMAL, 'A jolt down the chain.',
    f'{_D2}, BR3 (heroic): at each cuffing\'s landing, every chained player (two at first, five from 41 s) takes 10% '
    'of the reference row (the tank row on the tank), unavoidable and with no Weakened (the heroic\'s group damage '
    'floor), through the kit\'s RegistryHit. Physical (armor applies). Copy of the resolve spell 205001 (Physical). '
    'Thunder Clap 6343\'s impact (V BR_RATTLE, SV 145) on each player hit.',
    icon=_ICON_THUNDER_CLAP, visual=BR_RATTLE,
)

# --- BR4 Prison Shank ------------------------------------------------------------------------------------------------

prison_shank_draw_216649 = self_visual(
    216649, 'Prison Shank', BR_SHANK,
    f'{_D2}, BR4: the draw\'s look, on him (triggered) at 50% with emote line 3 and yell line 4 (heroic: at the pull, '
    'the emote only). Shank 15248\'s claw impact (V BR_SHANK, SV 611).',
    icon=_ICON_SHANK,
)

prison_shank_216650 = spell(
    id=216650, name='Prison Shank', school=School.NORMAL, dispel=0, mechanic=_MECHANIC_BLEED,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=SHANK_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_points=SHANK_TICK[0],
                    die_sides=0, amplitude=SHANK_TICK_MS, mechanic=_MECHANIC_BLEED,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_PCT)],
    spell_icon_id=_ICON_SHANK,
    notes=f'{_D2}, BR4: the bleed his melee keeps on its target once the shank is out (50% on normal, the pull on '
          'heroic): cast by him (triggered) on every landed swing, which refreshes it (StackAmount 0: never stacks). '
          '6 s, a tick a second of 2% of the reference row (200 hundredths, heroic the same), the tank row on the '
          'tank: about 31 a second on normal, 82 on heroic. Physical with the bleed mechanic, so armor does not '
          'reduce it (Unit::IsDamageReducedByArmor); Dispel none (Physical, not dispellable: the healer heals '
          'through it). Damage over time, so no Weakened. Rend\'s per-tick flash (V BR_BLEED_TICK, SV 372; the '
          'stock client has no bleed State). Leaving the map drops it.',
    raw_overrides=kit_raw('A rusted prison shank.', 'Bleeding. Taking Physical damage every $t1 sec.', instant=True,
                          InterruptFlags=0, PreventionType=0, DefenseType=_DEFENSE_MAGIC,
                          EffectMiscValueB_1=SHANK_TICK[1], AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP,
                          SpellVisualID_1=BR_BLEED_TICK),
)
scripted_by(prison_shank_216650, 'spell_dungeon_refflat_periodic')
