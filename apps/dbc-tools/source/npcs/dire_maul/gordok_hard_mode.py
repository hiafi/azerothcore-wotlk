"""
Dire Maul build WP-D15H: Da Court, King Gordok's heroic hard mode (HM1 the challenge circle, the knights, the rounds,
HM13 the King's Yank, HM16 sudden death; .agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md s3.5 D15H digest,
s3.7, s7 #26 A; build spec docs/dungeons/dire-maul-3-north.md "Hard mode" 1426-1570 and the Build spec's HM rows
1640-1710). WP-D15H owns this file: the spells 218340-218344 (DireMaulRework.h kSpellsDaCourt 218340-218459;
GordokHardModeLogic.h names the same ids) and the creatures 301735-301739 (D15 / D15H's 301730-301749; D15 took
301730-301732). The engine side is modules/mod-dungeon-bosses src/DireMaul/gordok_hard_mode.cpp (the package D15's
boss_king_gordok_rework.cpp asks for at an armed pull). The King's own hard mode moves (Triple Charge, Aftershock,
Royal Whirl, the leap) are D15's (king_gordok.py); each henchman's court move is its own WP's.

- 301735-301739 the knights: stand-ins for the five yielded henchmen (Mol'dar, Kreeg, Fengus, Slip'kik, Kromcrush, by
  favor order) at their posts round the challenge circle (the fight's Summon at the pull, despawned by D15's
  cleanup). Each is the owner of his henchman's court move (HenchmanMoves.h): ogre faction 45 so its hits land,
  passive, never assisting, not selectable or attackable (the Fengus knight is opened in the rounds he chases, for the
  players' controls), no loot, no XP, no melee; npc_dm_court_knight zeroes any damage. The stock henchmen's skins;
  the script puts on their stock weapons.

Spells:

  218340  Out of Bounds      HM1 50% of the reference row a second outside the circle (resolve copy, Fire)
  218341  Yank               HM13 the 1.5 s mark on the yanked player (the chain look, HM_YANK)
  218342  Yank               HM13 the drag's hit: 30% times the King's multiplier (script hit, Physical)
  218343  Ice Trap           HM13 a web trap sprung on the drag: 90% (script hit, Frost)
  218344  Sudden Death       HM16 the King's anger pulse at each step (look only, HM_SUDDEN)
  218345-218459 spare

Visual ids are WP-V's (._visuals HM_*); every look is unconfirmed until seen in game. No text: the round calls, the
cheating call and the sudden death yell are D15's rev (Cho'Rush groups 5-10, the King's group 7).
"""

from lib.dsl import AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    RESOLVE_RAW,
    TARGET_UNIT_TARGET_ENEMY,
    self_visual,
)
from lib.dsl.registry import creature_model, creature_template, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    FACTION_OGRE,
    FLAGS_EXTRA_DONT_CALL_ASSISTANCE,
    FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    KIT_HELPER,
    TARGET_UNIT_TARGET_ANY,
    kit_raw,
    resolve_copy,
)
from ._visuals import HM_SUDDEN, HM_YANK

_D15H = 'Dire Maul build WP-D15H (Da Court, King Gordok\'s hard mode)'
_SCRIPT_EXACT = f'{_D15H}: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn)'

# --- ids (GordokHardModeLogic.h CourtSpells, CourtCreatures) ---------------------------------------------------------

(SPELL_OUT_OF_BOUNDS, SPELL_YANK_MARK, SPELL_YANK_HIT, SPELL_YANK_TRAP_HIT,
 SPELL_SUDDEN_LOOK) = range(218340, 218345)
SPELLS_USED = 5

(NPC_KNIGHT_MOLDAR, NPC_KNIGHT_KREEG, NPC_KNIGHT_FENGUS, NPC_KNIGHT_SLIPKIK,
 NPC_KNIGHT_KROMCRUSH) = range(301735, 301740)

# --- numbers (GordokHardModeLogic.h Tune; the test pins them) ---------------------------------------------------------

OUT_OF_BOUNDS_PCT = 50              # kOutOfBoundsPct, a second
YANK_PCT = 30                       # kYankPct (times KingDamageMult)
YANK_MARK_MS = 1500                 # kYankMarkMs
YANK_TRAP_PCT = 90                  # kYankTrapPct

# --- engine values (SharedDefines.h, SpellAuraDefines.h) --------------------------------------------------------------

_AURA_INTERRUPT_CHANGE_MAP = 0x00080000

_ICON_CHAIN = 2126                  # Arcane Chains 45630 (the chain icon D9 and D13 use)
_ICON_FIRE = 18                     # Fire Nova (generic fire)
_ICON_FROST_TRAP = 679              # Freezing Trap
_ICON_ANGER = 1                     # generic

# --- the knights ------------------------------------------------------------------------------------------------------

# The stock henchmen's skins (creature_template_model Idx 0 of 14326, 14322, 14321, 14323, 14325; the live DB,
# 2026-12-07). Their weapons are the script's (kKnightEquipment).
_KNIGHTS = (
    (NPC_KNIGHT_MOLDAR, 'Guard Mol\'dar', 11561, 59),
    (NPC_KNIGHT_KREEG, 'Stomper Kreeg', 11545, 59),
    (NPC_KNIGHT_FENGUS, 'Guard Fengus', 11561, 59),
    (NPC_KNIGHT_SLIPKIK, 'Guard Slip\'kik', 11561, 59),
    (NPC_KNIGHT_KROMCRUSH, 'Captain Kromcrush', 11564, 61),
)

_KNIGHT_COLUMNS = {
    **KIT_HELPER, 'faction': FACTION_OGRE, 'rank': 1, 'unit_class': 1, 'speed_run': 1.14286,
    'flags_extra': 0x40 | FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    'ScriptName': 'npc_dm_court_knight',
}

knight_moldar_301735 = creature_template(
    NPC_KNIGHT_MOLDAR, _KNIGHTS[0][1], **{**_KNIGHT_COLUMNS, 'minlevel': _KNIGHTS[0][3], 'maxlevel': _KNIGHTS[0][3]})
creature_model(NPC_KNIGHT_MOLDAR, display_id=_KNIGHTS[0][2])

knight_kreeg_301736 = creature_template(
    NPC_KNIGHT_KREEG, _KNIGHTS[1][1], **{**_KNIGHT_COLUMNS, 'minlevel': _KNIGHTS[1][3], 'maxlevel': _KNIGHTS[1][3]})
creature_model(NPC_KNIGHT_KREEG, display_id=_KNIGHTS[1][2])

knight_fengus_301737 = creature_template(
    NPC_KNIGHT_FENGUS, _KNIGHTS[2][1], **{**_KNIGHT_COLUMNS, 'minlevel': _KNIGHTS[2][3], 'maxlevel': _KNIGHTS[2][3]})
creature_model(NPC_KNIGHT_FENGUS, display_id=_KNIGHTS[2][2])

knight_slipkik_301738 = creature_template(
    NPC_KNIGHT_SLIPKIK, _KNIGHTS[3][1], **{**_KNIGHT_COLUMNS, 'minlevel': _KNIGHTS[3][3], 'maxlevel': _KNIGHTS[3][3]})
creature_model(NPC_KNIGHT_SLIPKIK, display_id=_KNIGHTS[3][2])

knight_kromcrush_301739 = creature_template(
    NPC_KNIGHT_KROMCRUSH, _KNIGHTS[4][1],
    **{**_KNIGHT_COLUMNS, 'minlevel': _KNIGHTS[4][3], 'maxlevel': _KNIGHTS[4][3]})
creature_model(NPC_KNIGHT_KROMCRUSH, display_id=_KNIGHTS[4][2])

# --- HM1 the challenge circle -----------------------------------------------------------------------------------------

out_of_bounds_218340 = resolve_copy(
    SPELL_OUT_OF_BOUNDS, 'Out of Bounds', School.FIRE, 'The judge\'s fire outside the challenge circle.',
    f'{_D15H}, HM1: the burning donut from the circle\'s 35 yd edge out past the hall (registry tag 616, persistent, '
    'a tick a second): 50% of the reference row a second, the tank row on the tank (R2). The King owns it (rule 2); '
    'not his multiplier (the judge\'s call). Copy of the resolve spell (Fire).',
    icon=_ICON_FIRE,
)

# --- HM13 the King's Yank ---------------------------------------------------------------------------------------------

yank_mark_218341 = spell(
    id=SPELL_YANK_MARK, name='Yank', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=YANK_MARK_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_CHAIN,
    notes=f'{_D15H}, HM13: round 2 beats 5 to 8, the King\'s 1.5 s mark on the farthest player (the registry\'s '
          'orange line beside it, tag 637, no damage), then the drag (218342). A mark only: not dispellable, no '
          'immunity strips it (the drag is the script\'s), dropped on a map change. V HM_YANK (SV 11055, the chain '
          'look D13 uses).',
    raw_overrides=kit_raw('The King hooks the farthest foe.', 'Hooked: the King drags you to him.', instant=True,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP,
                          SpellVisualID_1=HM_YANK),
)

yank_hit_218342 = spell(
    id=SPELL_YANK_HIT, name='Yank', school=School.NORMAL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)],
    spell_icon_id=_ICON_CHAIN,
    notes=f'{_D15H}, HM13: the farthest player dragged to 2.5 yd in front of the King: 30% of the reference row (the '
          'tank row on the tank) times KingDamageMult (his anger and Kreeg\'s Sloshed stacks). The script\'s amount '
          '(CastCustomSpell, RefFlatOn with him as the owner, rule 2) with the resolve attribute set: no caster '
          'modifiers, never misses, never redirected or reflected. Not avoidable: the group keeps the line clear '
          '(the bots\' standing clear line, tag 631).',
    raw_overrides=kit_raw('Dragged in by the King\'s chain.', **RESOLVE_RAW),
)

yank_trap_hit_218343 = spell(
    id=SPELL_YANK_TRAP_HIT, name='Ice Trap', school=School.FROST, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)],
    spell_icon_id=_ICON_FROST_TRAP,
    notes=f'{_D15H}, HM13: an armed web trap (D13\'s court mine, tag 626) on the Yank\'s drag goes off on the dragged '
          'player where they land: 90% of the reference row (the tank row on the tank), one hit a trap, with D13\'s '
          '6 s root (218142). Cast by the Slip\'kik knight (the King when he is missing). The script\'s amount with '
          'the resolve attribute set.',
    raw_overrides=kit_raw('A trap snaps shut on the drag.', **RESOLVE_RAW),
)

# --- HM16 sudden death ------------------------------------------------------------------------------------------------

sudden_look_218344 = self_visual(
    SPELL_SUDDEN_LOOK, 'Sudden Death', HM_SUDDEN,
    f'{_D15H}, HM16: the King\'s pulse when sudden death begins (245 s, R15 B) and at each +10% step after; the damage '
    'is D15\'s anger aura (SetExtraDamagePct). V HM_SUDDEN (SV 870). Visual only.',
    icon=_ICON_ANGER,
)
