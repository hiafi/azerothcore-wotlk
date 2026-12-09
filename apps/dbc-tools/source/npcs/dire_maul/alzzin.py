"""
Dire Maul build D4: Alzzin the Wildshaper (11492), the East section's end boss, normal and heroic, plus the hard mode
column D4 runs (.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md s3.5 D4 digest, s3.6, s3.8, s7 #12 A and
#24 A; build spec docs/dungeons/dire-maul-1-east.md "Alzzin the Wildshaper", Build spec 944-1031). WP-D4 owns this
file: the spells 217430-217453 (DireMaulRework.h kSpellsAlzzin 217430-217499; AlzzinLogic.h names the same ids), the
creatures 301645-301647, his binding and Alzzin's Minion 11460's. The engine side is modules/mod-dungeon-bosses
src/DireMaul/boss_alzzin_rework.cpp; the hard mode (The Nightmare Grove) is WP-D4H's alzzin_hard_mode.py.

- 11492 Alzzin the Wildshaper: bound by boss_columns (_common.py, S0's): boss_alzzin_rework, SmartAI off (D4's rev
  rev_alzzin_dire_maul.sql drops his stock rows 0-21 and action lists 1149200-1149203), the kit's stun immunity set
  1972 in place of the stock -251 (both stun immune; designer question 6), INSTANCE_BIND with both assist flags,
  detection 12, the normal HealthModifier 95.7771 (220,000 on base 2,297, class 2 level 58). Heroic 400,000 and the
  hard mode's 650,000 are WP-H's template and the script's (AlzzinLogic.h Tune::kBossHealth, set at every pull).
- 11460 Alzzin's Minion (stock entry, in place: it spawns only in this fight): npc_dm_alzzins_minion, SmartAI off
  (the rev drops row 0), HealthModifier 0.33346 (900 on base 2,699, class 1 level 56; R1 B), neither calls nor answers
  assistance. Its heroic body (level 60, 1,000) is WP-H's; the script sets 900 / 1,000 / 1,000.
- 301645 Felvine Node: a tendril's kill target at its tip (8,000 / 14,000 / 16,000, set by the script; the template's
  2.78649 is 8,000 at level 58 class 1). Rooted and passive (npc_dm_felvine_node), no loot, no XP. Heroic: WP-H.
- 301646 Felvine Tendril (stalker): a tendril's registry line owner at its Vine end; channels the beam to its Node.
- 301647 Felvine Seed (stalker): a planting imp's seed, its look while it is planted.

Spells. The tendrils' ticks, the Wither pulse and the wolf's lanes are mod-boss-mechanics registry hits through
dungeon copies of the resolve spell; the DoTs are the kit's spell_dungeon_refflat_periodic (the percent in hundredths,
heroic in EffectMiscValueB); the Pulse and the heal take the script's value; the rest are auras, bars and looks:

  217430  Shapeshift          AZ1 the change's flash (Dire Wolf Form 22660's SV 653)
  217431  Dire Wolf Form      AZ1 +75% melee attack speed (the shape's model is the script's)
  217432  Tree Form           AZ1 the tree's marker aura (the stats are Take Root's)
  217433  Creeping Felvine    AZ2 a tendril's tick: 5% / 25% / 30% Nature a second (resolve copy)
  217434  Creeping Felvine    AZ2 the tendril's beam, stalker to Node (WP-V's SV 94006)
  217435  Wither along the Vine  AZ4 the 2 s bar (not kickable)
  217436  Wither along the Vine  AZ4 the pulse: 50% / 70% / 80% Nature (resolve copy, Wither 22662's SV 139)
  217437  Wither              AZ4 the DoT: Disease, 5% / 8% every 3 s for 21 s (refflat periodic)
  217438  Enervate            AZ5 the 2 s kickable cast and its 10 s marker (the drain is the script's; SV 19)
  217439  Run the Vine        AZ6 a lane: 60% / 80% / 90% Physical (resolve copy)
  217440  Mangle              AZ6 / AZ7 the bleed (4% / 6% every 2 s for 20 s) and a 50% slow (SV 372)
  217441  Take Root           AZ8 +3,000 armor while rooted (the root is the script's SetControlled)
  217442  Wild Regeneration   AZ8 the heal (2% of his health per rooted tendril a second; SV 32)
  217443  Felvine Shard       AZ3 +10% damage and healing for 20 s
  217444  Felvine Shard       AZ3 the hard mode's rank: +25%
  217445  Felvine Pulse       AZ10 3% / 4% Nature per living tendril (the script's value)
  217446  Plant Seed          AZ9 a planting imp's marker (the bots' kill order reads it)
  217447  The First Satyr's Heir  AZ19 the 3 s change bar (D4H's phase 3 calls BeginHeir)
  217448  Felvine Seed        AZ9 the seed's look on its stalker (Entangling Roots 339's SV 38)
  217449  Run the Vine        AZ6 the dash's flash on him (SV 653)
  217450  Take Root           AZ8 the roots round his feet (SV 38)
  217451  Enervate            AZ5 a drain tick's flash on the victim (SV 19)
  217452  Felvine Contact     AZ2 0.9 s marker: one tendril tick a second however many overlap
  217453  Withered            AZ4 1 s marker: one Wither pulse a player however many tendrils overlap
  217454-217499 spare

Visual ids are WP-V's (._visuals AZ_*, DISPLAY_*); every look is unconfirmed until seen in game. Texts (creature_text
11492 groups 0-9) are in the rev, not here.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    DISPLAY_INVISIBLE_STALKER,
    FLAGS_EXTRA_DONT_CALL_ASSISTANCE,
    FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    KIT_CREATURE,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_ELEMENTAL,
    boss_columns,
    heroic_entry,
    cast_bar,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    AZ_ENERVATE,
    AZ_MANGLE,
    AZ_ROOT_HEAL,
    AZ_ROOTS,
    AZ_SHIFT,
    AZ_TENDRIL,
    AZ_WITHER,
    DISPLAY_NODE,
)

ALZZIN = 11492
ALZZINS_MINION = 11460
FELVINE_NODE = 301645
TENDRIL_STALKER = 301646
SEED_STALKER = 301647

# Spell ids (AlzzinLogic.h AlzzinSpells).
(SHIFT_LOOK, DIRE_WOLF_FORM, TREE_FORM, CREEPING_FELVINE, TENDRIL_BEAM, WITHER_BAR, WITHER_PULSE, WITHER_DOT,
 ENERVATE, RUN_THE_VINE, MANGLE, TAKE_ROOT, WILD_REGENERATION, FELVINE_SHARD, FELVINE_SHARD_HM, FELVINE_PULSE,
 PLANT_SEED, HEIR_BAR, SEED_LOOK, RUN_LOOK, ROOT_LOOK, ENERVATE_DRAIN_LOOK, FELVINE_CONTACT,
 WITHERED) = range(217430, 217454)

_D4 = 'Dire Maul build WP-D4 (Alzzin the Wildshaper)'
_SCRIPT_REFFLAT = ('Dire Maul: a percent of reference health in hundredths, set per tick by the kit\'s '
                   'spell_dungeon_refflat_periodic (DungeonKit::RefFlatOn; the tank row on the tank)')
_SCRIPT_BP = 'Dire Maul D4: the amount is the script\'s base point (a percent of a reference), not a potency value'
_REFFLAT_PERIODIC = 'spell_dungeon_refflat_periodic'

_ATTR0_DO_NOT_DISPLAY = 0x00000080
_ATTR0_DO_NOT_LOG = 0x00000100
_ATTR1_IS_CHANNELED = 0x00000004
_ATTR1_NO_THREAT = 0x00000400
_ATTR1_NO_REDIRECTION = 0x00000008      # rule 2: script hits are never grounded
_ATTR1_NO_REFLECTION = 0x00000080       # rule 2: nor reflected back at him
_ATTR1_SCRIPT_HIT = _ATTR1_NO_THREAT | _ATTR1_NO_REDIRECTION | _ATTR1_NO_REFLECTION
_INTERRUPT_KICK = 0x08                  # SPELL_INTERRUPT_FLAG_INTERRUPT (BM's InterruptibleCasts reads it too)
_PREVENTION_SILENCE = 1                 # Spell::EffectInterruptCast needs it with the flag
_ATTR2_IGNORE_LINE_OF_SIGHT = 0x00000004
_ATTR3_ALWAYS_HIT = 0x00040000
_ATTR3_NOT_A_PROC = 0x00000200

_TARGET_UNIT_TARGET_ENEMY = 6
_AURA_MOD_RESISTANCE = 22           # SPELL_AURA_MOD_RESISTANCE (SpellAuraDefines.h): flat armor with misc 1
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_SCHOOL_MASK_ALL = 127
_SCHOOL_MASK_PHYSICAL = 1
_DISPEL_DISEASE = 3
_MECHANIC_BLEED = 15
_MECHANIC_SNARE = 11
_DEFENSE_MAGIC = 1
_FLAGS_EXTRA_NO_XP = 0x40          # CREATURE_FLAG_EXTRA_NO_XP: a Node is a fight object, not a kill (R-1-E nit)

# Icons (the working-copy Spell.dbc, 2026-12-07).
_ICON_SHAPESHIFT = 67               # Dire Wolf Form 22660 / Tree Form 22688
_ICON_WITHER = 264                  # Wither 22662
_ICON_ENERVATE = 1719               # Enervate 22661
_ICON_MANGLE = 494                  # Mangle 22689
_ICON_REGENERATION = 64             # Wild Regeneration 7948
_ICON_ROOTS = 20                    # Entangling Roots 339
_ICON_VICIOUS_BITE = 146            # Vicious Bite 19319
_ICON_INSECT_SWARM = 1771           # Insect Swarm 5570 (a green Nature hit)
_ICON_CORRUPTION = 313              # Corruption 172

# Numbers (AlzzinLogic.h Tune; lib/test_dire_maul_alzzin.py pins them).
_WITHER_BAR_MS = 2000               # kWitherBarMs
_WITHER_DOT = (500, 800)            # kWitherDotHundredths (normal, heroic; the hard mode is heroic's)
_WITHER_DOT_TICK_MS = 3000          # kWitherDotTickMs
_WITHER_DOT_MS = 21000              # kWitherDotMs
_ENERVATE_CAST_MS = 2000            # kEnervateCastMs
_ENERVATE_MS = 10000                # kEnervateDrainMs
_ENERVATE_RANGE_YD = 30.0           # kEnervateRangeYd
_WOLF_HASTE_PCT = 75
_MANGLE = (400, 600)                # kMangleHundredths
_MANGLE_TICK_MS = 2000              # kMangleTickMs
_MANGLE_MS = 20000                  # kMangleMs
_MANGLE_SLOW_PCT = 50               # kMangleSlowPct
_ROOT_ARMOR = 3000                  # kRootArmor
_SHARD_PCT = (10, 25)               # kShardPct (normal and heroic, hard mode)
_SHARD_MS = 20000                   # kShardBuffMs
_HEIR_BAR_MS = 3000                 # kHeirBarMs
_CONTACT_MS = 900                   # one tendril tick a second
_WITHERED_MS = 1000                 # one pulse a player
_PLANT_MARKER_MS = 30000            # the script removes it with the imp

_FOREVER_MS = -1


# --- creatures --------------------------------------------------------------------------------------------------------

alzzin_11492 = creature_template_columns(ALZZIN, **boss_columns('boss_alzzin_rework', 95.7771))

alzzins_minion_11460 = creature_template_columns(
    ALZZINS_MINION, ScriptName='npc_dm_alzzins_minion', AIName='', HealthModifier=0.33346,
    flags_extra=FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
)

felvine_node_301645 = creature_template(
    FELVINE_NODE, 'Felvine Node', **{
        **KIT_CREATURE, 'type': TYPE_ELEMENTAL, 'minlevel': 58, 'maxlevel': 58, 'rank': 0, 'unit_class': 1,
        'HealthModifier': 2.78649, 'DamageModifier': 0.0, 'unit_flags': 0, 'BaseAttackTime': 2000,
        'flags_extra': FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS
        | _FLAGS_EXTRA_NO_XP,
        'detection_range': 0.0, 'lootid': 0, 'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0, 'maxgold': 0,
        'ScriptName': 'npc_dm_felvine_node', 'difficulty_entry_1': heroic_entry(FELVINE_NODE),
    },
)
creature_model(FELVINE_NODE, display_id=DISPLAY_NODE)

tendril_stalker_301646 = creature_template(
    TENDRIL_STALKER, 'Felvine Tendril', **{
        **KIT_HELPER, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1, 'ScriptName': '',
    },
)
creature_model(TENDRIL_STALKER, display_id=DISPLAY_INVISIBLE_STALKER)

seed_stalker_301647 = creature_template(
    SEED_STALKER, 'Felvine Seed', **{
        **KIT_HELPER, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1, 'ScriptName': '',
    },
)
creature_model(SEED_STALKER, display_id=DISPLAY_INVISIBLE_STALKER)


# --- builders ---------------------------------------------------------------------------------------------------------

def _look(spell_id: int, name: str, visual: int, icon: int, duration_ms: int, notes: str, *, target: int,
          debuff: bool = False, aura_desc: str = '', desc: str = ''):
    """A DUMMY aura that carries a look (its StateKit plays while the aura is up). Not passive (a passive aura is never
    sent to the client). No dispel type; lands through immunities; dropped on a map change."""
    attributes = ATTR0_NO_IMMUNITIES | (ATTR0_AURA_IS_DEBUFF if debuff else (_ATTR0_DO_NOT_DISPLAY | _ATTR0_DO_NOT_LOG))
    raw = kit_raw(desc, aura_desc, CastingTimeIndex=1, AttributesEx=_ATTR1_NO_THREAT,
                  AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0, attributes=attributes, cast_time_ms=0,
        cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
        range_yards=RANGE_SELF if target == TARGET_UNIT_CASTER else 100.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=target)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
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


def _target_look(spell_id: int, name: str, visual: int, icon: int, notes: str):
    """Visual only: an instant DUMMY he casts on a target (triggered)."""
    return spell(
        id=spell_id, name=name, school=School.NORMAL, attributes=_ATTR0_DO_NOT_DISPLAY | _ATTR0_DO_NOT_LOG,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=0, effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=_ATTR1_NO_THREAT,
                              AttributesEx2=_ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _marker(spell_id: int, name: str, duration_ms: int, notes: str):
    """A hidden DUMMY marker (the registry's rider): no icon, no log, no dispel, through immunities."""
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0,
        attributes=ATTR0_NO_IMMUNITIES | _ATTR0_DO_NOT_DISPLAY | _ATTR0_DO_NOT_LOG, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=1, notes=notes,
        raw_overrides=kit_raw(CastingTimeIndex=1, AttributesEx=_ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                              AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
    )


# --- AZ1 the shapes ---------------------------------------------------------------------------------------------------

shift_look_217430 = _self_look(
    SHIFT_LOOK, 'Shapeshift', AZ_SHIFT, _ICON_SHAPESHIFT,
    f'{_D4}, AZ1: the flash at each shape change (every 20 s: satyr, wolf, tree), on himself (triggered). Dire Wolf '
    'Form 22660\'s SV 653 (the stock 22660 and 22688 are never cast or edited); the model swap is the script\'s '
    '(the wolf CDI 20180, the tree 13173, the satyr his own model).',
)

dire_wolf_form_217431 = spell(
    id=DIRE_WOLF_FORM, name='Dire Wolf Form', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_FOREVER_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_MELEE_HASTE, base_points=_WOLF_HASTE_PCT,
                    die_sides=0, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded='Dire Wolf Form: an attack speed percent, not a damage or heal value')],
    spell_icon_id=_ICON_SHAPESHIFT,
    notes=f'{_D4}, AZ1 / AZ20: wolf form, +75% melee attack speed ("fast in wolf form"), on him while the wolf lasts '
          '(the script removes it at the next shape; reasserted every second, rule 25). The stock 22660\'s +50% '
          'damage is not carried (designer question 5). No dispel type, not stealable.',
    raw_overrides=kit_raw('Attack speed increased by $s1%.', 'Attack speed increased by $s1%.', CastingTimeIndex=1,
                          AttributesEx=_ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

tree_form_217432 = _look(
    TREE_FORM, 'Tree Form', 0, _ICON_SHAPESHIFT, _FOREVER_MS,
    f'{_D4}, AZ1: tree form\'s marker on him while the tree lasts (the bots and `.dbtest` read the shape from it). '
    'The stock 22688\'s armor moved to Take Root (217441; designer question 7).',
    target=TARGET_UNIT_CASTER,
)

# --- AZ2 Creeping Felvine ---------------------------------------------------------------------------------------------

creeping_felvine_217433 = resolve_copy(
    CREEPING_FELVINE, 'Creeping Felvine', School.NATURE, 'The Felvine burns whoever stands on it.',
    f'{_D4}, AZ2: a tendril\'s tick, 5% / 25% / 30% of the reference row a second to whoever stands on its 3 yd line '
    '(the tank row on the tank). A persistent registry Line owned by the tendril\'s stalker, rider Felvine Contact '
    '217452 and excludeAuras {217452, Turned 217220}: one tick a second however many tendrils overlap.',
    icon=_ICON_INSECT_SWARM,
)

tendril_beam_217434 = spell(
    id=TENDRIL_BEAM, name='Creeping Felvine', school=School.NATURE, dispel=0, mechanic=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=_FOREVER_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_ROOTS,
    notes=f'{_D4}, AZ2: the tendril\'s look, channeled by its stalker at the Vine end to its Node at the tip once the '
          '2 s growth is done (triggered), for the tendril\'s life (the stalker despawns with the cut). WP-V\'s SV '
          '94006 (a thick green vine beam; fallback 9920). Look only. Unconfirmed in game.',
    raw_overrides=kit_raw('', '', instant=True, InterruptFlags=0, ChannelInterruptFlags=0, PreventionType=0,
                          SpellVisualID_1=AZ_TENDRIL, AttributesEx=_ATTR1_IS_CHANNELED | _ATTR1_NO_THREAT,
                          AttributesEx2=_ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=_ATTR3_ALWAYS_HIT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

felvine_contact_217452 = _marker(
    FELVINE_CONTACT, 'Felvine Contact', _CONTACT_MS,
    f'{_D4}, AZ2: the tendril tick\'s rider; every tendril line excludes its holders, so a player where tendrils '
    'cross (or at the Vine, where they all start) takes one tick a second. 0.9 s.',
)

# --- AZ3 Felvine Shards -----------------------------------------------------------------------------------------------


def _shard(spell_id: int, pct: int, rank: str):
    return spell(
        id=spell_id, name='Felvine Shard', school=School.NATURE, dispel=0, mechanic=0,
        attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=0, range_yards=100.0, duration_ms=_SHARD_MS,
        effects=[
            Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, base_points=pct,
                   die_sides=0, misc_value=_SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                   potency_excluded='Felvine Shard: a flat damage percent, not a damage value'),
            Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_HEALING_DONE_PERCENT, base_points=pct,
                   die_sides=0, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                   potency_excluded='Felvine Shard: a flat healing percent, not a heal value'),
        ],
        spell_icon_id=_ICON_CORRUPTION,
        notes=f'{_D4}, AZ3: a Felvine Shard\'s buff ({rank}): the first player to touch a Shard (GO 301500, dropped '
              f'where a Node died, 2 yd, 30 s on the floor) gains +{pct}% damage and healing for 20 s (the script '
              'casts it, triggered). No dispel type; a second Shard refreshes it.',
        raw_overrides=kit_raw('Fel power: damage and healing increased.',
                              'Damage and healing done increased by $s1%.', CastingTimeIndex=1,
                              AttributesEx=_ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                              AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
    )


felvine_shard_217443 = _shard(FELVINE_SHARD, _SHARD_PCT[0], 'normal and heroic')
felvine_shard_hm_217444 = _shard(FELVINE_SHARD_HM, _SHARD_PCT[1], 'the hard mode')

# --- AZ4 Wither along the Vine ----------------------------------------------------------------------------------------

wither_bar_217435 = cast_bar(
    WITHER_BAR, 'Wither along the Vine', _WITHER_BAR_MS, 'The Felvine withers whoever stands on it.',
    f'{_D4}, AZ4: the 2 s bar, 5 s and 13 s into satyr form (the hard mode\'s phase 3: every 10 s). As it ends every '
    'grown tendril pulses (217436). Not kickable (cast_bar). Wither 22662\'s SV 139 belongs to the pulse.',
    icon=_ICON_WITHER, school=School.NATURE,
)

wither_pulse_217436 = resolve_copy(
    WITHER_PULSE, 'Wither along the Vine', School.NATURE, 'Withers whoever stands on the Felvine.',
    f'{_D4}, AZ4: the pulse along every tendril, 50% / 70% / 80% of the reference row (registry Lines, one a tendril, '
    'rider Withered 217453 and excludeAuras {217453, Turned}: one pulse a player). Each hit gains the Wither DoT '
    '(217437, the script). Wither 22662\'s SV 139.',
    icon=_ICON_WITHER, visual=AZ_WITHER,
)

wither_dot_217437 = spell(
    id=WITHER_DOT, name='Wither', school=School.NATURE, dispel=_DISPEL_DISEASE, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=_WITHER_DOT_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_points=_WITHER_DOT[0] - 1,
                    die_sides=1, amplitude=_WITHER_DOT_TICK_MS, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_SCRIPT_REFFLAT)],
    spell_icon_id=_ICON_WITHER,
    notes=f'{_D4}, AZ4: the Wither DoT on every player the pulse hit (cast by him, triggered): 5% / 8% / 8% of the '
          'reference row every 3 s for 21 s (spell_dungeon_refflat_periodic: hundredths, heroic in MiscValueB). '
          'Disease: the dispel list (a paladin\'s reward). Wither 22662\'s SV 139.',
    raw_overrides=kit_raw('Withered by the Felvine.', '$s1 Nature damage every $t1 sec.', CastingTimeIndex=1,
                          DefenseType=_DEFENSE_MAGIC, SpellVisualID_1=AZ_WITHER, EffectMiscValueB_1=_WITHER_DOT[1],
                          AttributesEx=_ATTR1_SCRIPT_HIT, AttributesEx2=_ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS | _ATTR3_ALWAYS_HIT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
scripted_by(wither_dot_217437, _REFFLAT_PERIODIC)

withered_217453 = _marker(
    WITHERED, 'Withered', _WITHERED_MS,
    f'{_D4}, AZ4: the pulse\'s rider; every Wither line excludes its holders, so a player where tendrils overlap takes '
    'one pulse. 1 s (the lines resolve together).',
)

# --- AZ5 Enervate -----------------------------------------------------------------------------------------------------

enervate_217438 = spell(
    id=ENERVATE, name='Enervate', school=School.SHADOW, dispel=0, mechanic=0, attributes=ATTR0_AURA_IS_DEBUFF,
    cast_time_ms=_ENERVATE_CAST_MS, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
    range_yards=_ENERVATE_RANGE_YD, duration_ms=_ENERVATE_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_ENERVATE,
    notes=f'{_D4}, AZ5: his own Enervate (the stock 22661 is never cast or edited), 9 s into satyr form: a 2 s cast '
          'on a random mana user within 30 yd, kickable (the interrupt list: InterruptFlags 0x08 and PreventionType '
          '1, which Spell::EffectInterruptCast and BM\'s InterruptibleCasts both need; R-1-E MAJOR-3). Lands a 10 s '
          'marker; while it is up the script drains 4% / 6% / 6% of their maximum mana a second (217451 flashes each '
          'tick). No dispel type (designer question 4: the stock one was a poison). Not grounded or reflected (rule '
          '2). Enervate 22661\'s SV 19.',
    raw_overrides=kit_raw('Drains the target\'s mana.', 'Losing $s1% of maximum mana every second.',
                          DefenseType=_DEFENSE_MAGIC, SpellVisualID_1=AZ_ENERVATE, AttributesEx4=ATTR4_NO_CAST_LOG,
                          InterruptFlags=_INTERRUPT_KICK, PreventionType=_PREVENTION_SILENCE,
                          AttributesEx=_ATTR1_NO_REDIRECTION | _ATTR1_NO_REFLECTION,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

enervate_drain_look_217451 = _target_look(
    ENERVATE_DRAIN_LOOK, 'Enervate', AZ_ENERVATE, _ICON_ENERVATE,
    f'{_D4}, AZ5: a drain tick\'s flash on the Enervated player (the script, triggered). SV 19. Look only.',
)

# --- AZ6 Run the Vine, AZ7 Mangle -------------------------------------------------------------------------------------

run_the_vine_217439 = resolve_copy(
    RUN_THE_VINE, 'Run the Vine', School.NORMAL, 'The wolf runs the Vine.',
    f'{_D4}, AZ6: a lane of the wolf\'s run, 60% / 80% / 90% of the reference row, Physical through armor (the '
    'resolve attribute set ignores it), rider Mangle 217440. One registry Line a tendril, each with its own 1.5 s '
    'marker (heroic and hard mode 10 yd past the tip).',
    icon=_ICON_VICIOUS_BITE,
)

run_look_217449 = _self_look(
    RUN_LOOK, 'Run the Vine', AZ_SHIFT, _ICON_VICIOUS_BITE,
    f'{_D4}, AZ6: the flash as he charges down each lane (on himself, triggered). SV 653. Look only.',
)

mangle_217440 = spell(
    id=MANGLE, name='Mangle', school=School.NORMAL, dispel=0, mechanic=_MECHANIC_BLEED,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=_MANGLE_MS,
    effects=[
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DECREASE_SPEED, base_points=-(_MANGLE_SLOW_PCT + 1),
               mechanic=_MECHANIC_SNARE, implicit_target_a=TARGET_UNIT_TARGET_ANY),
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_points=_MANGLE[0] - 1,
               die_sides=1, amplitude=_MANGLE_TICK_MS, implicit_target_a=TARGET_UNIT_TARGET_ANY,
               potency_excluded=_SCRIPT_REFFLAT),
    ],
    spell_icon_id=_ICON_MANGLE,
    notes=f'{_D4}, AZ6 / AZ7: his own Mangle (the stock 22689 is never cast or edited): the run\'s rider on every '
          'player a lane hits, and once on his target after the run. 50% slower and a bleed of 4% / 6% / 6% of the '
          'reference row every 2 s for 20 s (spell_dungeon_refflat_periodic on effect 2). Bleed mechanic, no '
          'dispel type. Mangle 22689\'s SV 372.',
    raw_overrides=kit_raw('Mangled: slowed and bleeding.', 'Movement slowed by $s1%. $s2 damage every $t2 sec.',
                          CastingTimeIndex=1, SpellVisualID_1=AZ_MANGLE, EffectMiscValueB_2=_MANGLE[1],
                          AttributesEx=_ATTR1_NO_THREAT, AttributesEx2=_ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS | _ATTR3_ALWAYS_HIT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
scripted_by(mangle_217440, _REFFLAT_PERIODIC)

# --- AZ8 Take Root ----------------------------------------------------------------------------------------------------

take_root_217441 = spell(
    id=TAKE_ROOT, name='Take Root', school=School.NATURE, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=_FOREVER_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=_AURA_MOD_RESISTANCE, base_points=_ROOT_ARMOR,
                    die_sides=0, misc_value=_SCHOOL_MASK_PHYSICAL, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded='Take Root: flat armor, not a damage or heal value')],
    spell_icon_id=_ICON_ROOTS,
    notes=f'{_D4}, AZ8: rooted at a Node (3 s into tree form; yell line 4): +3,000 armor while rooted (the stock Tree '
          'Form 22688\'s armor, designer question 7). The root itself is the script\'s SetControlled; the heal is '
          'Wild Regeneration 217442. No dispel type.',
    raw_overrides=kit_raw('Rooted to the Vine.', 'Armor increased by $s1.', CastingTimeIndex=1,
                          AttributesEx=_ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

root_look_217450 = _look(
    ROOT_LOOK, 'Take Root', AZ_ROOTS, _ICON_ROOTS, _FOREVER_MS,
    f'{_D4}, AZ8: the roots round his feet while rooted (Entangling Roots 339\'s SV 38; WP-V: right as the root '
    'look, wrong as the tendril). Look only.',
    target=TARGET_UNIT_CASTER,
)

wild_regeneration_217442 = spell(
    id=WILD_REGENERATION, name='Wild Regeneration', school=School.NATURE, dispel=0, mechanic=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL, base_points=0, die_sides=0, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded=_SCRIPT_BP)],
    spell_icon_id=_ICON_REGENERATION,
    notes=f'{_D4}, AZ8: rooted, he heals 2% of his health a second per rooted tendril (the script\'s value, '
          'CastCustomSpell on himself, triggered; heroic roots the 3 nearest tendrils within 30 yd (R24 B), the hard '
          'mode every one). Wild Regeneration 7948\'s SV 32 (the stock 7948 is never edited).',
    raw_overrides=kit_raw('Drinks from the Vine.', instant=True, SpellVisualID_1=AZ_ROOT_HEAL,
                          AttributesEx=_ATTR1_NO_THREAT,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS | _ATTR3_NOT_A_PROC,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- AZ9 the Breach ---------------------------------------------------------------------------------------------------

plant_seed_217446 = _look(
    PLANT_SEED, 'Plant Seed', 0, _ICON_ROOTS, _PLANT_MARKER_MS,
    f'{_D4}, AZ9: a planting imp\'s marker (the script, on the imp itself): the bots\' kill order puts a minion with '
    'it first. The plant clock (6 / 5 / 5 s, paused while the imp is stunned) is the script\'s.',
    target=TARGET_UNIT_CASTER, debuff=False,
)

seed_look_217448 = _look(
    SEED_LOOK, 'Felvine Seed', AZ_ROOTS, _ICON_ROOTS, _FOREVER_MS,
    f'{_D4}, AZ9: the seed\'s look on its stalker while it is planted (SV 38). Look only.',
    target=TARGET_UNIT_CASTER,
)

# --- AZ10 Felvine Pulse -----------------------------------------------------------------------------------------------

felvine_pulse_217445 = spell(
    id=FELVINE_PULSE, name='Felvine Pulse', school=School.NATURE, dispel=0, mechanic=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                    implicit_target_a=_TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_BP)],
    spell_icon_id=_ICON_INSECT_SWARM,
    notes=f'{_D4}, AZ10 (heroic and hard mode): every 5 s each fight player takes 3% / 4% of the reference row per '
          'living tendril, no cap (the fight\'s enrage is the count). The script sets the value (CastCustomSpell, '
          'RefFlatOn), triggered.',
    raw_overrides=kit_raw('The Felvine pulses.', instant=True, DefenseType=_DEFENSE_MAGIC,
                          AttributesEx=_ATTR1_SCRIPT_HIT, AttributesEx2=_ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS | _ATTR3_ALWAYS_HIT | _ATTR3_NOT_A_PROC,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- AZ19 the Heir's change (D4H's phase 3 calls BeginHeir) -----------------------------------------------------------

heir_bar_217447 = cast_bar(
    HEIR_BAR, 'The First Satyr\'s Heir', _HEIR_BAR_MS, 'Takes the first satyr\'s shape.',
    f'{_D4}, AZ19: the 3 s change into the fourth shape (hard mode only, at 30%: D4H calls AlzzinFight::BeginHeir). '
    'Not kickable (cast_bar). The shape is the script\'s (CDI 12334); no visual found yet (hub gap 12).',
    icon=_ICON_SHAPESHIFT, school=School.SHADOW,
)
