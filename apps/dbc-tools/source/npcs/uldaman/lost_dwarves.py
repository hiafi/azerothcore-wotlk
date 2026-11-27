"""
Uldaman build WP-D2: the Lost Dwarves, Baelog (6906), Eric "The Swift" (6907) and Olaf (6908)
(.agents/plans/uldaman-build/uldaman-build.HANDOFF.md s3.5 row D2 and its kick and dispel table, s3.6, s3.8, s3.9 row
3, s7 #5 A, #9 A, #10 A, #11 A, #12 A, #24 A, #26 (b) A; build spec docs/dungeons/uldaman-rework.md "## The Lost
Dwarves", LD1-LD8, rulings 12, 13, 14 and 36). WP-D2 owns this file (its spells: kSpellsLostDwarves 214780-214819 of
modules/mod-dungeon-bosses src/Uldaman/UldamanRework.h only; LostDwarvesLogic.h names the same ids and holds every
number; their texts and Baelog's start gossip are the core SQL rev rev_lost_dwarves_uldaman.sql).

- 6906 Baelog, 6907 Eric, 6908 Olaf: S0's binding (one script each, SmartAI off: rev_skeleton_uldaman.sql drops their
  Shoot / Strike / Rushing Charge / Shield Slam rows; each body at the pool's normal health of s3.6, 105,000 =
  HealthModifier 71.97 on the level 39 warrior base 1,459, synced into one pool by the script; stun immunity 1972;
  INSTANCE_BIND with both assist flags; detection range 12; the stock DamageModifier 2.4), plus s7 #12 A: faction 35
  (friendly to both factions; stock 122 was friendly to Alliance only) until a player picks Baelog's "We came for that
  Medallion." (gossip 5300023, npc_text 900030: Baelog's npcflag 3 = gossip and quest giver, his quests 2398 / 2240
  kept); the script turns them hostile (faction 14) for the fight and friendly again at a wipe. Eric and Olaf keep the
  stock npcflag 2 (the heroic copy must match the normal row's npcflag; WP-H's roles= makes them bosses). Heroic
  400,000 per body is WP-H's override.
- 301205 Olaf's Guard Stalker: the Guard cone's own invisible stalker (TurningLights summons it; the registry cone is
  the look), a passive helper on the stalker skin like D1's 301211, no script; from the shared spare creatures
  301205-301209 (F-1 queue: no other boss's helper is reused). boss_lost_dwarves_rework.cpp kGuardStalkerEntry.

Spells. Registry hits are dungeon copies of the mod-boss-mechanics resolve spell (the registry sets each target's
number: a percent of the reference row, the tank row on a tank); script hits take the script's base point (a percent
of the reference row through DungeonKit::RefFlatOn, the boss as the owner). Every damage spell ignores the caster's
modifiers (rule 2). The kick table (s7 #9 A): the three heroic play calls are the only kickable casts and the only
Arcane spells; Volley, Laps and Guard are script-timed (no bar); Strike and Shield Slam are the stock spells on normal
(cast, never edited: rule 16). The Pin cannot be dispelled; Dazed, the marker and the Guard are the dwarves' own auras
(DUMMY or damage taken, rule 8).

  214780  Switch Viking        LD1 the active dwarf's marker (DUMMY, shown; the bots' tank and DPS target)
  214781  Strike               LD1a heroic: Baelog's Strike, 10% of the tank row (script)
  214782  Shield Slam          LD1a heroic: Olaf's Shield Slam, 10% of the tank row (script) + a 2 s stun
  214783  Arrow Volley         LD2 a 5 yd circle: resolve copy, Physical
  214784  Arrow Volley         LD2 the arrows on the circle's spot (dest look, SV 10384)
  214785  Headbutt Laps        LD3 the lap line: resolve copy, Physical
  214786  Headlong Rush        LD3 / LD6 / LD8 Eric's run (self look, SV 2416)
  214787  Headbutt             LD3 / LD8 the impact on a player hit (rider look, SV 392)
  214788  Olaf's Guard         LD4 his raised shield while out back (DUMMY state, SV 8024)
  214789  Raise Shield         LD4 / LD7 the shield at a turn (self look, SV 345)
  214790  Shield Bash          LD4 the pulse inside the cone: script hit, Physical (SV 1103)
  214791  Shielded Off         LD4 the player's debuff while inside (DUMMY, 2.5 s, refreshed each pulse)
  214792  Shield Bounce!       LD5 heroic: Olaf's call, 2 s Arcane, kickable
  214793  Over the Top!        LD5 heroic: Baelog's call, 2 s Arcane, kickable
  214794  Pin and Charge!      LD5 heroic: Eric's call, 2 s Arcane, kickable
  214795  Dazed                LD5 kicked: the caller, 4 s, +25% damage taken (SV 84)
  214796  Shield Bounce        LD6 an 8 yd burst round Olaf: resolve copy, Physical
  214797  Shield Bounce        LD6 the burst on Olaf (self look, SV 145)
  214798  Over the Top         LD7 the volley outside the shadow: resolve copy, Physical
  214799  Over the Top         LD7 the arrows on a player hit (rider look, SV 10384)
  214800  Pin                  LD8 a 1.5 s root, not dispellable (SV 5287)
  214801  Pin and Charge       LD8 the pinned player's 30%: script hit, Physical (SV 392)
  214802  Pin and Charge       LD8 the line: resolve copy, Physical
  214803-214819 spare.

Looks (V, s3.10, appendix C): every pick is _visuals' LD_* constant; Olaf's lasting shield is SV 8024 (SV 345 is a
one-shot at the turn, never the lasting look).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR0_DO_NOT_LOG,
    ATTR0_NO_ACTIVE_DEFENSE,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ATTR3_ALWAYS_HIT,
    ATTR3_NOT_A_PROC,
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
    TYPE_HUMANOID,
    boss_columns,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    DISPLAY_INVISIBLE_STALKER,
    LD_BASH,
    LD_BOUNCE,
    LD_CHARGE,
    LD_DAZED,
    LD_IMPACT,
    LD_PIN,
    LD_SHIELD_GUARD,
    LD_SHIELD_START,
    LD_VOLLEY,
)

_D2 = 'Uldaman build WP-D2 (the Lost Dwarves)'

# --- constants (LostDwarvesLogic.h; lib/test_uldaman_dwarves.py pins each against the header) ------------------------

BAELOG = 6906
ERIC = 6907
OLAF = 6908
GUARD_STALKER = 301205              # boss_lost_dwarves_rework.cpp kGuardStalkerEntry (a shared spare, F-1 queue)
HEALTH_MODIFIER = 71.97             # UldamanRework.h HealthModifier::kLostDwarves (each body carries the pool)
FACTION_IDLE = 35                   # kFactionIdle: friendly to both factions until the gossip (s7 #12 A)
NPCFLAG_BAELOG = 3                  # UNIT_NPC_FLAG_GOSSIP | UNIT_NPC_FLAG_QUESTGIVER (his quests 2398, 2240)
GOSSIP_MENU = 5300023               # kGossipMenuStart
NPC_TEXT = 900030                   # kNpcTextStart
CALL_CAST_MS = 2000                 # Tune::kCallCastMs
DAZED_MS = 4000                     # Tune::kDazedMs
DAZED_TAKEN_PCT = 25                # Tune::kDazedTakenPct
SHIELD_SLAM_STUN_MS = 2000          # Tune::kShieldSlamStunMs
PIN_MS = 1500                       # Tune::kPinMs
SHIELDED_OFF_MS = 2500              # Tune::kShieldedOffMs

_DEFENSE_MAGIC = 1
_DEFENSE_MELEE = 2
_PREVENTION_SILENCE = 1
_INTERRUPT_FLAGS_KICKABLE = 15                  # the whitemane.py / revelosh.py recipe
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000  # SharedDefines.h: the cast leaves the swing timer alone
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000         # SpellDefines.h AURA_INTERRUPT_FLAG_CHANGE_MAP
_TARGET_DEST_DEST = 87
_TARGET_FLAG_DEST_LOCATION = 0x40
_SCHOOL_MASK_ALL = 127
_MECHANIC_STUN = 12
_SCRIPT_BP = 'the boss script sets the damage as the base point (a percent of the reference row, RefFlatOn)'
_TAKEN_EXCLUDED = 'a flat damage-taken percent on a dwarf, not a damage or heal value'

# Stock icons (Spell.dbc SpellIconID of the named spell)
_ICON_STRIKE = 856                  # Strike 14516
_ICON_SHIELD_SLAM = 280             # Shield Slam 8242 (Olaf's stock)
_ICON_VOLLEY = 126                  # Volley 1510
_ICON_CHARGE = 129                  # Rushing Charge 6268
_ICON_HEAD_BUTT = 314               # Head Butt 6730
_ICON_SHIELD_WALL = 281             # Shield Wall 871
_ICON_SHIELD_BASH = 280             # Shield Bash 72
_ICON_DAZED = 15                    # Dazed 1604
_ICON_THUNDERCLAP = 199             # Thunderclap 8078
_ICON_PIN = 2679                    # Pin 50245
_ICON_GENERIC = 1

_SCRIPT_HIT_RAW = dict(
    Attributes=ATTR0_NO_ACTIVE_DEFENSE,
    AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
    AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT | _ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
    AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
    DefenseType=_DEFENSE_MAGIC,
)

# --- the creatures (S0's binding, plus s7 #12 A) ---------------------------------------------------------------------

baelog_6906 = creature_template_columns(BAELOG, **boss_columns(
    'boss_baelog_rework', HEALTH_MODIFIER, faction=FACTION_IDLE, npcflag=NPCFLAG_BAELOG, gossip_menu_id=GOSSIP_MENU))
eric_6907 = creature_template_columns(ERIC, **boss_columns('boss_eric_rework', HEALTH_MODIFIER, faction=FACTION_IDLE))
olaf_6908 = creature_template_columns(OLAF, **boss_columns('boss_olaf_rework', HEALTH_MODIFIER, faction=FACTION_IDLE))

guard_stalker_301205 = creature_template(
    GUARD_STALKER, "Olaf's Guard Stalker", **{**KIT_HELPER, 'minlevel': 39, 'maxlevel': 39, 'rank': 0, 'unit_class': 1,
                                              'type': TYPE_HUMANOID},
)
creature_model(GUARD_STALKER, display_id=DISPLAY_INVISIBLE_STALKER)


# --- helpers ---------------------------------------------------------------------------------------------------------

def _script_hit(spell_id: int, name: str, desc: str, notes: str, *, icon: int, visual: int = 0,
                range_yards: float = 100.0):
    """A hit whose number the script sets (the base point: a percent of the reference row, the tank row on the tank;
    rule 2), cast triggered at one player: Physical (armor applies, as every Physical registry hit), no crit, no miss,
    no active defense, no threat, no reflection or redirection, ignores the caster's modifiers."""
    raw = kit_raw(desc, instant=True, **_SCRIPT_HIT_RAW)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=range_yards, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_BP)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _tank_hit(spell_id: int, name: str, desc: str, notes: str, *, icon: int, stun_ms: int = 0):
    """LD1a heroic: the active dwarf's tank hit at 10% of the tank row (the script's base point), a melee attack the
    tank can dodge, parry or block (Physical, melee defense), no crit; with `stun_ms`, a stun on the target too (Shield
    Slam's 2 s)."""
    effects = [Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                      implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_BP)]
    if stun_ms:
        effects.append(Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_STUN, base_points=0,
                              mechanic=_MECHANIC_STUN, implicit_target_a=TARGET_UNIT_TARGET_ENEMY))
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=5.0, duration_ms=stun_ms,
        effects=effects, spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, 'Stunned.' if stun_ms else '', instant=True, DefenseType=_DEFENSE_MELEE,
                              AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                              AttributesEx2=ATTR2_CANT_CRIT, AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _self_aura(spell_id: int, name: str, *, duration_ms: int, visual: int, icon: int, desc: str, aura_desc: str,
               notes: str, taken_pct: int = 0, debuff: bool = False):
    """A dwarf's own aura (rule 8: DUMMY or damage taken, never a control effect his immunity would refuse): with
    `taken_pct`, +taken_pct% damage taken from every school. Not purgeable, NO_IMMUNITIES."""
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
        attributes=(ATTR0_AURA_IS_DEBUFF if debuff else 0) | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=duration_ms,
        effects=effects, spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _unit_look(spell_id: int, name: str, visual: int, notes: str, *, icon: int):
    """Visual only on a unit: an instant DUMMY effect (no aura, no handler) on the target; the registry casts it as a
    rider on every player a hit lands on (with the owner, Baelog, as the caster). DO_NOT_DISPLAY | DO_NOT_LOG."""
    return spell(
        id=spell_id, name=name, school=School.NORMAL, attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=0, effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _call(spell_id: int, name: str, caller: str, play: str, desc: str, icon: int):
    """LD5 heroic: a play call, the 2 s cast of the out-back caller (every 25 s from 12 s, the call yell at its start).
    Kickable (InterruptFlags 15, silence) and on the descriptor's interrupt list, priority 2. Arcane: the dwarves cast
    nothing else of the school (their specialties are script-timed, their tank kit Physical), so a kick's lockout
    locks only the calls (s7 #9 A). Kicked: Dazed (214795) on the caller. Finished: the play. No effect of its own."""
    return spell(
        id=spell_id, name=name, school=School.ARCANE, dispel=0, mechanic=0, cast_time_ms=CALL_CAST_MS,
        cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon,
        notes=f'{_D2}, LD5 heroic: {caller}\'s call of {play} (the two out back), a 2 s cast every 25 s from 12 s. '
              'Kickable (InterruptFlags 15, silence), the interrupt list priority 2; the only Arcane spell of the '
              'three (s7 #9 A). Kicked: the caller is Dazed (214795). Finished: the play runs.',
        raw_overrides=kit_raw(desc, InterruptFlags=_INTERRUPT_FLAGS_KICKABLE, PreventionType=_PREVENTION_SILENCE,
                              AttributesEx=ATTR1_NO_THREAT, AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


# --- LD1 Switch Viking -----------------------------------------------------------------------------------------------

switch_viking_214780 = _self_aura(
    214780, 'Switch Viking', duration_ms=-1, visual=0, icon=_ICON_GENERIC,
    desc='This dwarf takes his turn at the front.', aura_desc='Fighting at the front. The other two play their part.',
    notes=f'{_D2}, LD1: the active dwarf\'s marker, on him from the swap that brings him in to the swap that sends him '
          'out back (KT-U SwapRotation). The bots\' tank and DPS target entries read it (descriptor HasAura: priority '
          '2, the two out back 1). DUMMY, shown, not purgeable; gone at every end.',
)

# --- LD1a the heroic tank kits ---------------------------------------------------------------------------------------

strike_heroic_214781 = _tank_hit(
    214781, 'Strike', 'A heavy sword strike.',
    f'{_D2}, LD1a heroic: Baelog\'s Strike while he is active (the stock timers: first 4-7 s into his turn, every 9-13 '
    's), 10% of the tank row (the script\'s base point; normal casts the stock Strike 14516). Melee defense.',
    icon=_ICON_STRIKE,
)

shield_slam_heroic_214782 = _tank_hit(
    214782, 'Shield Slam', 'Slams the target with a shield, stunning it.',
    f'{_D2}, LD1a heroic: Olaf\'s Shield Slam while he is active (first 3-5 s into his turn, every 8-11 s), 10% of the '
    'tank row (the script\'s base point) and a 2 s stun (the shared rule); normal casts the stock Shield Slam 8242. '
    'Melee defense.',
    icon=_ICON_SHIELD_SLAM, stun_ms=SHIELD_SLAM_STUN_MS,
)

# --- LD2 Arrow Volley ------------------------------------------------------------------------------------------------

arrow_volley_hit_214783 = resolve_copy(
    214783, 'Arrow Volley', School.NORMAL, 'Arrows rain down.',
    f'{_D2}, LD2: Baelog out back marks two 5 yd circles under two players (tank included), 2 s, then 35% (heroic 45%) '
    'of the reference row, the tank row on the tank, Weakened (registry tag 24). A copy of the resolve spell '
    '(Physical).',
    icon=_ICON_VOLLEY,
)

arrow_volley_look_214784 = spell(
    id=214784, name='Arrow Volley', school=School.NORMAL, attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=0, effects=[Effect(type=EffectType.DUMMY, implicit_target_a=_TARGET_DEST_DEST)],
    spell_icon_id=_ICON_VOLLEY,
    notes=f'{_D2}, LD2: the arrows landing on a volley circle\'s spot, cast by Baelog (triggered) at the spot as the '
          'circle resolves. V: Volley 1510\'s SV 10384 (LD_VOLLEY; its PersistentArea part draws only for a dynamic '
          'object, unchecked whether a dest-only spell plays the impact). Look only.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=LD_VOLLEY, Targets=_TARGET_FLAG_DEST_LOCATION,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- LD3 Headbutt Laps -----------------------------------------------------------------------------------------------

headbutt_laps_hit_214785 = resolve_copy(
    214785, 'Headbutt Laps', School.NORMAL, 'Eric runs the room head first.',
    f'{_D2}, LD3: Eric out back shows a 3 yd line from himself through a player (tank included) to the wall (at least '
    '10 yd, else along the room: s7 #26 (b)), 1.5 s, then runs it at 20 yd/s; the hit rides his body (Projectile '
    '+ ProjectileUnit): 30% (heroic 45%) of the reference row, the tank row on the tank, Weakened (registry tag 25). '
    'A copy of the resolve spell (Physical).',
    icon=_ICON_CHARGE,
)

headlong_rush_214786 = self_visual(
    214786, 'Headlong Rush', LD_CHARGE,
    f'{_D2}, LD3 / LD6 / LD8: Eric\'s run, cast on himself (triggered) as he starts a lap, a bounce or the charge. V: '
    'Rushing Charge 6268\'s SV 2416 (LD_CHARGE). Look only.',
    icon=_ICON_CHARGE,
)

headbutt_impact_214787 = _unit_look(
    214787, 'Headbutt', LD_IMPACT,
    f'{_D2}, LD3 / LD8: the impact on every player a lap or the charge line hits (the registry\'s rider). V: Head Butt '
    '6730\'s SV 392 (LD_IMPACT: anim 121, shake 3). Look only.',
    icon=_ICON_HEAD_BUTT,
)

# --- LD4 Olaf's Guard ------------------------------------------------------------------------------------------------

olafs_guard_214788 = _self_aura(
    214788, 'Olaf\'s Guard', duration_ms=-1, visual=LD_SHIELD_GUARD, icon=_ICON_SHIELD_WALL,
    desc='Olaf raises his shield.',
    aura_desc='Shield raised: enemies in front of it deal 75% less damage to the dwarves and are bashed.',
    notes=f'{_D2}, LD4: on Olaf while he guards out back (from the swap that sends him out back to the one that brings '
          'him in). V: Spell Shield\'s SV 8024 (LD_SHIELD_GUARD, a lasting State; SV 345 is a one-shot). The cone '
          '(120 degrees, 10 yd, the registry\'s orange cone on KT-U TurningLights, tag 22) and its effects are the '
          'script\'s. DUMMY, not purgeable.',
)

raise_shield_214789 = self_visual(
    214789, 'Raise Shield', LD_SHIELD_START,
    f'{_D2}, LD4 / LD7: the shield going up as Olaf takes his guard, at each 2 s turn and as he plants it for Over the '
    'Top, cast on himself (triggered). V: Shield Wall 871\'s SV 345 (LD_SHIELD_START, a one-shot). Look only.',
    icon=_ICON_SHIELD_WALL,
)

shield_bash_214790 = _script_hit(
    214790, 'Shield Bash', 'Olaf bashes anyone in front of his shield.',
    f'{_D2}, LD4: every 2 s to each player inside Olaf\'s Guard (the kit\'s per-player latch): 15% (heroic 25%) of the '
    'reference row, the tank row on the tank, no Weakened (a lingering zone). Cast by Olaf (triggered) with the '
    'script\'s base point. V: Shield Slam 8242\'s SV 1103 (LD_BASH).',
    icon=_ICON_SHIELD_BASH, visual=LD_BASH, range_yards=30.0,
)

shielded_off_214791 = spell(
    id=214791, name='Shielded Off', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=30.0, duration_ms=SHIELDED_OFF_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_SHIELD_WALL,
    notes=f'{_D2}, LD4: the tell on a player inside Olaf\'s Guard, 2.5 s, refreshed by every Shield Bash (2 s). The '
          '75% cut itself is the script\'s (any hit on a dwarf from a player the cone covers at that moment), so '
          'leaving the cone ends it at once. DUMMY, not dispellable; dropped on a map change and at every end.',
    raw_overrides=kit_raw('Olaf\'s shield is in your way.', 'Your damage to the Lost Dwarves is reduced by 75% while '
                          'you stand in front of Olaf\'s shield.', instant=True, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

# --- LD5 the heroic play calls and Dazed ------------------------------------------------------------------------------

call_shield_bounce_214792 = _call(214792, 'Shield Bounce!', 'Olaf', 'Shield Bounce (LD6, Olaf and Eric out back)',
                                  'Olaf, shield! Eric, go!', _ICON_THUNDERCLAP)
call_over_the_top_214793 = _call(214793, 'Over the Top!', 'Baelog', 'Over the Top (LD7, Olaf and Baelog out back)',
                                 'Shield up, Olaf! Over the top!', _ICON_VOLLEY)
call_pin_and_charge_214794 = _call(214794, 'Pin and Charge!', 'Eric', 'Pin and Charge (LD8, Baelog and Eric out back)',
                                   'Pin \'im, Baelog! I\'m going in!', _ICON_PIN)

dazed_214795 = _self_aura(
    214795, 'Dazed', duration_ms=DAZED_MS, visual=LD_DAZED, icon=_ICON_DAZED, taken_pct=DAZED_TAKEN_PCT, debuff=True,
    desc='The play fell apart.', aura_desc='Dazed. Damage taken increased by $s1%.',
    notes=f'{_D2}, LD5 kicked: the reward on the caller, 4 s, +25% damage taken from every school (a hit on him takes '
          'more off the shared pool). V: Dazed 1604\'s SV 84 (LD_DAZED, the stars). Not purgeable.',
)

# --- LD6 Shield Bounce -----------------------------------------------------------------------------------------------

shield_bounce_hit_214796 = resolve_copy(
    214796, 'Shield Bounce', School.NORMAL, 'Eric slams into Olaf\'s shield.',
    f'{_D2}, LD6 heroic: three bursts round Olaf, 8 yd, each shown 1.5 s before as Eric turns back from the wall, 2 s '
    'apart: 45% of the reference row, the tank row on the tank and melee included, Weakened (registry tag 27). A '
    'copy of the resolve spell (Physical).',
    icon=_ICON_THUNDERCLAP,
)

shield_bounce_look_214797 = self_visual(
    214797, 'Shield Bounce', LD_BOUNCE,
    f'{_D2}, LD6 heroic: the burst on Olaf as each bounce lands, cast on himself (triggered). V: Thunderclap 8078\'s '
    'SV 145 (LD_BOUNCE, the ring about 6.9 yd). Look only.',
    icon=_ICON_THUNDERCLAP,
)

# --- LD7 Over the Top ------------------------------------------------------------------------------------------------

over_the_top_hit_214798 = resolve_copy(
    214798, 'Over the Top', School.NORMAL, 'Arrows arc over Olaf\'s shield and rain on the room.',
    f'{_D2}, LD7 heroic (s7 #11 A): 3 s after the call, everyone outside the 6 yd shadow 5 yd behind Olaf (a Stack for '
    'the bots, registry tag 28): 60% of the reference row, the tank row on the tank, no Weakened (over 50%) '
    '(registry Donut, tag 29, not drawn: the shadow is). A copy of the resolve spell (Physical).',
    icon=_ICON_VOLLEY,
)

over_the_top_look_214799 = _unit_look(
    214799, 'Over the Top', LD_VOLLEY,
    f'{_D2}, LD7 heroic: the arrows on every player the volley hits (the registry\'s rider, Baelog the caster). V: '
    'Volley 1510\'s SV 10384 (LD_VOLLEY). Look only.',
    icon=_ICON_VOLLEY,
)

# --- LD8 Pin and Charge ----------------------------------------------------------------------------------------------

pin_214800 = spell(
    id=214800, name='Pin', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=PIN_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_ROOT, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_PIN,
    notes=f'{_D2}, LD8 heroic: Baelog pins a player (tank included) for the 1.5 s of the line\'s warning; Eric charges '
          'the 3 yd line to him. Not dispellable, mechanic none (a freedom effect does not lift it), NO_IMMUNITIES '
          '(rule 27). V: Pin 50245\'s SV 5287 (LD_PIN). Dropped on a map change and at every end.',
    raw_overrides=kit_raw('Pinned in place.', 'Rooted.', instant=True,
                          AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          SpellVisualID_1=LD_PIN, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

pin_hit_214801 = _script_hit(
    214801, 'Pin and Charge', 'Eric arrives head first.',
    f'{_D2}, LD8 heroic: the pinned player as Eric arrives: 30% of the reference row, the tank row on the tank, no '
    'Weakened (the healer\'s job). Cast by Eric (triggered) with the script\'s base point. V: Head Butt 6730\'s SV 392 '
    '(LD_IMPACT).',
    icon=_ICON_HEAD_BUTT, visual=LD_IMPACT,
)

charge_hit_214802 = resolve_copy(
    214802, 'Pin and Charge', School.NORMAL, 'Eric charges through anyone in the way.',
    f'{_D2}, LD8 heroic: the 3 yd line from Eric to the pinned player, 1.5 s, the hit riding his body: 45% of the '
    'reference row, the tank row on the tank, Weakened, to anyone but the pinned player (registry Eligible; tag 30). '
    'A copy of the resolve spell (Physical).',
    icon=_ICON_CHARGE,
)
