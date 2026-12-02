"""
Uldaman build WP-D7: Grimlok (4854) and his basilisk (301244) (.agents/plans/uldaman-build/uldaman-build.HANDOFF.md
s3.5 row D7 and its kick and dispel table, s3.6, s3.8, s3.9 row 8, s7 #9 A, #10 A, #11 A, #24 A, #25 A, #26 (g) A, #28
A; build spec docs/dungeons/uldaman-rework.md "## Grimlok", GK0-GK6, rulings 8, 24, 36). WP-D7 owns this file (its
spells: kSpellsGrimlok 214990-215029 of modules/mod-dungeon-bosses src/Uldaman/UldamanRework.h only; GrimlokLogic.h
names the same ids and holds every number; his texts, the drop of his SmartAI and guid 27529's entry change are the
core SQL rev rev_grimlok_uldaman.sql).

- 4854 Grimlok: bound here (the second half binds its own bosses, _common.py): boss_grimlok_rework, SmartAI off (the
  rev drops his seven smart_scripts rows: Lightning Bolt 9532, Chain Bolt 8292, Shrink 11892 and Tremor Totem 8143
  retired as casts, Bloodlust 6742 replaced by the copy 215005, lines 0 and 1 said by the script), the normal health
  of s3.6, 112,500 = HealthModifier 91.76 on the level 40 paladin base 1,226 (UldamanRework.h HealthModifier::kGrimlok),
  stun immunity 1972 (stock -93), INSTANCE_BIND with both assist flags, detection range 12, the stock DamageModifier
  2.4 ("his melee small"). Heroic 466,667 is WP-H's override. His loot is untouched (L-1).
- 301240-301243 the totems (Stoneskin, Windfury, Healing Spring, Magma): attackable combat units on the Troll totem
  clones (V: CDI 90878-90881, own model info 0.7 / 1.5, s7 #28 A), faction 59 (the troggs), 2,000 health (HealthModifier
  1.3123 on the level 40 warrior base 1,524), no melee, no XP, no loot, rooted and passive by npc_uldaman_grimlok_totem.
  Heroic 12,500 is WP-H's `_KIT_ADD_HEROIC`; each row names its heroic entry (heroic_entry, H's `extra=`).
- 301244 Grimlok's basilisk: a copy of the Jadespine Basilisk 4863 for guid 27529 only (s7 #26 (g) A: the three trash
  basilisks keep 4863 and its SmartAI, Reflection 9906 and Crystalline Slumber 3636): level 37 elite warrior, the
  normal health of s3.6, 45,000 = HealthModifier 33.68 on the level 37 warrior base 1,336, the stock DamageModifier 2.4,
  stun immunity 1972, both assist flags (no bind: it is not a boss), faction 59 (its king's: the totems' fields and his
  Bloodlust land on a friend), detection range 12, no loot or gold (s7 #29 A: "his basilisk carries nothing"; its stock
  skinning stays), npc_uldaman_grimloks_basilisk. Heroic 183,333 is WP-H's.
- 301245 Totem Field: a passive helper (the invisible stalker skin; KIT_HELPER) under each field's ring (the earth and
  water discs, the magma floor), each heroic arc's channel and each thrown totem's and spike's landing. A spare of the
  build's creature block (requested in the WP-D7 report). No script, no heroic template.

Spells. Registry hits are dungeon copies of the mod-boss-mechanics resolve spell; every hit ignores the caster's
modifiers (rule 2). The kick table (s7 #9 A): Chain Bolt is Grimlok's only Nature cast and his only kickable one; the
plant and Earthen Spikes are Physical bars that cannot be interrupted (InterruptFlags 0, PreventionType 0), so a kick's
Nature lockout never refuses them. Every bar is DefenseType 0: no haste (the Windfury field, Bloodlust) shortens a bar
against its registry warning. Bloodlust is a Magic buff (the purge reward, s7 #10 A); Jade Spines and the field auras
cannot be dispelled or purged.

  214990  Stoneskin Totem       GK1 the plant's 1.5 s Physical bar (the field's name on the bar)
  214991  Windfury Totem        GK1 the same
  214992  Healing Spring Totem  GK1 the same
  214993  Magma Totem           GK1 the same
  214994  Stoneskin             GK1 the field: -50% damage taken, 1.5 s, refreshed every 0.5 s inside
  214995  Windfury              GK1 the field: +30% attack and cast speed, the same
  214996  Healing Spring        GK1 the field's mark (the heal is 214997)
  214997  Healing Spring        GK1 1% of max health a second, the script's exact heal
  214998  Magma                 GK1 the Magma field's tick: resolve copy, Fire
  214999  Jade Spines           GK2 +10% damage done and +3% size a stack, up to 8, on the basilisk
  215000  Chain Bolt            GK3 the 2.5 s Nature bar at a player: the kick (SV 90705)
  215001  Chain Bolt            GK3 each strike: resolve copy, Nature
  215002  Earthen Spikes        GK4 the 2 s Physical bar
  215003  Earthen Spikes        GK4 a 5 yd circle: resolve copy, Nature
  215004  Earthen Spikes        GK4 the eruption on a stalker (SV 12718)
  215005  Bloodlust             GK5 Magic, +30% melee haste, 30 s (a copy of 6742)
  215006  Magma Totem           GK6 heroic: the throw, a missile at a landing stalker (SV 3819)
  215007  Magma Totem           GK6 heroic: the 6 yd landing: resolve copy, Fire
  215008  Linked Totems         GK6 heroic: an arc's tick: resolve copy, Nature
  215009  Linked Totems         GK6 heroic: the arc's channel chain (SV 8371)
  215010  Magma                 GK1 the 8 yd magma floor on a stalker (SV 90610)
  215011  Magma                 GK6 heroic: the 6 yd lava ring on a stalker (SV 90608)
  215012-215029 spare.

Looks (V, s3.10, s7 #27 A): Crystal Spikes' SV 10658 is an empty row (never wired): the eruption is Ground Spike's SV
12718; the stock plant visuals (319, 221, 369) are not V constants and stay off the bars; the field rings are V's
(earth disc 90872, the Zul'Farrak water disc 90830, magmazone 90610 and the 6 yd lava ring 90608; Windfury the BM white
disc of its Stack), set by the script.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    self_visual,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    FACTION_TROGG,
    FLAGS_EXTRA_DONT_CALL_ASSISTANCE,
    FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    IMMUNITY_BOSS_STUN,
    KIT_CREATURE,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    boss_columns,
    heroic_entry,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    DISPLAY_INVISIBLE_STALKER,
    GK_ARC,
    GK_BLOODLUST,
    GK_CHAIN,
    GK_RING_MAGMA,
    GK_SPIKE_ERUPT,
    GK_SPINES,
    GK_TOTEM_HEALING,
    GK_TOTEM_LANDING,
    GK_TOTEM_LANDING_RING,
    GK_TOTEM_MAGMA,
    GK_TOTEM_STONESKIN,
    GK_TOTEM_WINDFURY,
)

_D7 = 'Uldaman build WP-D7 (Grimlok)'

# --- constants (GrimlokLogic.h; lib/test_uldaman_grimlok.py pins each against the header) ----------------------------

GRIMLOK = 4854
STONESKIN_TOTEM = 301240            # UldamanRework.h NPC_STONESKIN_TOTEM
WINDFURY_TOTEM = 301241             # NPC_WINDFURY_TOTEM
HEALING_SPRING_TOTEM = 301242       # NPC_HEALING_SPRING_TOTEM
MAGMA_TOTEM = 301243                # NPC_MAGMA_TOTEM
GRIMLOKS_BASILISK = 301244          # NPC_GRIMLOKS_BASILISK
TOTEM_FIELD_LOOK = 301245           # GrimlokLogic.h NPC_TOTEM_FIELD_LOOK (requested)
STOCK_BASILISK = 4863               # the trash basilisks (never edited, rule 40)
BASILISK_DISPLAY = 4486             # 4863's creature_template_model (scale 1)

HEALTH_MODIFIER = 91.76             # UldamanRework.h HealthModifier::kGrimlok
BASILISK_HEALTH_MODIFIER = 33.68    # UldamanRework.h HealthModifier::kGrimloksBasilisk
TOTEM_HEALTH_MODIFIER = 1.3123      # 2,000 on the level 40 warrior base 1,524 (Tune::kTotemHealthNormal)
TOTEM_LEVEL = 40
BASILISK_LEVEL = 37
BASILISK_DAMAGE_MODIFIER = 2.4      # 4863's (GK0: stock melee on normal)

PLANT_CAST_MS = 1500                # Tune::kPlantCastMs
CHAIN_CAST_MS = 2500                # Tune::kChainCastMs
SPIKES_CAST_MS = 2000               # Tune::kSpikesCastMs
FIELD_AURA_MS = 1500                # Tune::kFieldAuraMs
STONESKIN_TAKEN_PCT = -50           # Tune::kStoneskinTakenPct
WINDFURY_HASTE_PCT = 30             # Tune::kWindfuryHastePct
SPINE_DAMAGE_PCT = 10               # Tune::kSpineDamagePct
SPINE_SCALE_PCT = 3                 # Tune::kSpineScalePct
SPINE_STACK_LIMIT = 8               # Tune::kSpineMax heroic
BLOODLUST_MS = 30000                # Tune::kBloodlustMs
BLOODLUST_HASTE_PCT = 30            # Tune::kBloodlustHastePct (6742: +30% melee haste)
LOB_MISSILE_SPEED = 15.0            # Tune::kLobMissileSpeed
ARC_LOOK_MS = 36000                 # Tune::kHeroicTotemLifeMs: an arc never outlasts its totems

_DISPEL_MAGIC = 1
_SCHOOL_MASK_ALL = 127
_INTERRUPT_FLAGS_KICKABLE = 15                  # the revelosh.py / obsidian_sentinel.py recipe
_PREVENTION_SILENCE = 1
_TARGET_UNIT_TARGET_ENEMY = 6
_ATTR1_IS_CHANNELED = 0x00000004                # SPELL_ATTR1_IS_CHANNELED (the arcs)
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000  # SharedDefines.h: a finished cast leaves his swing timer alone
_FLAGS_EXTRA_NO_XP = 0x40
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000         # SpellDefines.h AURA_INTERRUPT_FLAG_CHANGE_MAP
_SCRIPT_EXACT = 'the boss script sets the exact amount (a percent of the healed unit\'s own health)'
_FLAT_PCT = 'Uldaman D7: a flat field or stack percent, not a damage or heal value'

# Stock icons (Spell.dbc SpellIconID of the named spell, read from the stock client 2026-11-27)
_ICON_STONESKIN = 690               # Stoneskin Totem 8071
_ICON_WINDFURY = 1397               # Windfury Totem 8512
_ICON_HEALING_STREAM = 1647         # Healing Stream Totem 5394
_ICON_MAGMA = 37                    # Magma Totem 8190
_ICON_CRYSTAL_SPIKES = 176          # Crystal Spikes 47958
_ICON_CHAIN_BOLT = 165              # Chain Bolt 8292
_ICON_BLOODLUST = 38                # Bloodlust 6742
_ICON_TETHER = 2018                 # Lightning Tether 33628

_RAW_TRIGGERED_ATTRS = dict(
    AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
    AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | _ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
)

# --- the creatures ---------------------------------------------------------------------------------------------------

grimlok_4854 = creature_template_columns(GRIMLOK, **boss_columns('boss_grimlok_rework', HEALTH_MODIFIER))


def _totem(entry: int, name: str, display: int):
    """A field totem: an attackable combat unit that never moves or attacks (the script roots it and keeps it
    passive), on its Troll totem clone; its heroic body is WP-H's (`difficulty_entry_1` names it)."""
    row = creature_template(
        entry, name, **{
            **KIT_CREATURE, 'faction': FACTION_TROGG, 'minlevel': TOTEM_LEVEL, 'maxlevel': TOTEM_LEVEL, 'rank': 0,
            'unit_class': 1, 'HealthModifier': TOTEM_HEALTH_MODIFIER, 'DamageModifier': 0.0, 'unit_flags': 0,
            'flags_extra': _FLAGS_EXTRA_NO_XP, 'detection_range': 0.0, 'RegenHealth': 0, 'lootid': 0,
            'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0, 'maxgold': 0,
            'ScriptName': 'npc_uldaman_grimlok_totem', 'difficulty_entry_1': heroic_entry(entry),
        },
    )
    creature_model(entry, display_id=display)
    return row


stoneskin_totem_301240 = _totem(STONESKIN_TOTEM, 'Stoneskin Totem', GK_TOTEM_STONESKIN)
windfury_totem_301241 = _totem(WINDFURY_TOTEM, 'Windfury Totem', GK_TOTEM_WINDFURY)
healing_spring_totem_301242 = _totem(HEALING_SPRING_TOTEM, 'Healing Spring Totem', GK_TOTEM_HEALING)
magma_totem_301243 = _totem(MAGMA_TOTEM, 'Magma Totem', GK_TOTEM_MAGMA)

grimloks_basilisk_301244 = creature_template(
    GRIMLOKS_BASILISK, 'Jadespine Basilisk', **{
        **KIT_CREATURE, 'subname': "Grimlok's Pet", 'faction': FACTION_TROGG, 'type': 1, 'minlevel': BASILISK_LEVEL,
        'maxlevel': BASILISK_LEVEL, 'rank': 1, 'unit_class': 1, 'HealthModifier': BASILISK_HEALTH_MODIFIER,
        'DamageModifier': BASILISK_DAMAGE_MODIFIER, 'speed_walk': 1.11111, 'speed_run': 1.14286, 'unit_flags': 0,
        'ExperienceModifier': 1.25, 'CreatureImmunitiesId': IMMUNITY_BOSS_STUN,
        'flags_extra': FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
        'detection_range': 12.0, 'lootid': 0, 'pickpocketloot': 0, 'skinloot': STOCK_BASILISK, 'mingold': 0,
        'maxgold': 0, 'ScriptName': 'npc_uldaman_grimloks_basilisk',
        'difficulty_entry_1': heroic_entry(GRIMLOKS_BASILISK),
    },
)
creature_model(GRIMLOKS_BASILISK, display_id=BASILISK_DISPLAY)

totem_field_look_301245 = creature_template(
    TOTEM_FIELD_LOOK, 'Totem Field', **{**KIT_HELPER, 'minlevel': TOTEM_LEVEL, 'maxlevel': TOTEM_LEVEL, 'rank': 0,
                                        'unit_class': 1},
)
creature_model(TOTEM_FIELD_LOOK, display_id=DISPLAY_INVISIBLE_STALKER)


# --- helpers ---------------------------------------------------------------------------------------------------------

def _bar(spell_id: int, name: str, cast_ms: int, desc: str, notes: str, *, icon: int):
    """A must-land bar (s7 #9 A): Physical, InterruptFlags 0 and PreventionType 0, so neither a kick nor a silence
    stops it and a kick of Chain Bolt (Nature) never locks it; DefenseType 0 (no haste shortens it); no effect of its
    own (the registry shapes beside it are the hits); his swing timer is left alone."""
    raw = kit_raw(desc, InterruptFlags=0, PreventionType=0, DefenseType=0, AttributesEx=ATTR1_NO_THREAT,
                  AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS, AttributesEx4=ATTR4_NO_CAST_LOG)
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _field(spell_id: int, name: str, aura: AuraType, base: int, desc: str, aura_desc: str, notes: str, *, icon: int,
           misc: int = 0):
    """A field's aura on a unit inside it, cast (triggered) by the totem every 0.5 s and lasting 1.5 s, so it ends
    soon after the unit steps out. A buff on players, the king and his pet alike; never dispelled or purged."""
    effect = Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=base, die_sides=0, misc_value=misc,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=None if aura == AuraType.DUMMY else _FLAT_PCT)
    return spell(
        id=spell_id, name=name, school=School.NATURE, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=FIELD_AURA_MS, effects=[effect], spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, aura_desc, instant=True, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                              AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
    )


def _state(spell_id: int, name: str, visual: int, notes: str, *, icon: int, school: School = School.FIRE):
    """A look that lasts: a DUMMY state aura (no end by itself) a look stalker wears (the magma floor, the lava ring).
    Not purgeable; gone with the stalker."""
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


# --- GK1 Totem Fields ------------------------------------------------------------------------------------------------

plant_stoneskin_214990 = _bar(
    214990, 'Stoneskin Totem', PLANT_CAST_MS, 'Grimlok slams down a Stoneskin totem.',
    f'{_D7}, GK1: the plant\'s 1.5 s bar (from 6 s, every 20 s, heroic 18 s) with emote line 2; the totem 301240 stands'
    ' at his feet at its end: an 8 yd field of -50% damage taken (214994). Physical, InterruptFlags 0 (s7 #9 A).',
    icon=_ICON_STONESKIN)
plant_windfury_214991 = _bar(
    214991, 'Windfury Totem', PLANT_CAST_MS, 'Grimlok slams down a Windfury totem.',
    f'{_D7}, GK1: the plant\'s bar with emote line 3; the totem 301241: an 8 yd field of +30% attack and cast speed '
    '(214995); the bots\' ranged and healer Stack (BM-U). Physical, InterruptFlags 0.',
    icon=_ICON_WINDFURY)
plant_healing_214992 = _bar(
    214992, 'Healing Spring Totem', PLANT_CAST_MS, 'Grimlok slams down a Healing Spring totem.',
    f'{_D7}, GK1: the plant\'s bar with emote line 4; the totem 301242: an 8 yd field healing 1% of max health a '
    'second (214997). Physical, InterruptFlags 0.',
    icon=_ICON_HEALING_STREAM)
plant_magma_214993 = _bar(
    214993, 'Magma Totem', PLANT_CAST_MS, 'Grimlok slams down a Magma totem.',
    f'{_D7}, GK1 (normal): the plant\'s bar with emote line 5; the totem 301243: an 8 yd Magma field (214998). Heroic '
    'throws its Magma totems (215006) and never plants one. Physical, InterruptFlags 0.',
    icon=_ICON_MAGMA)

field_stoneskin_214994 = _field(
    214994, 'Stoneskin', AuraType.MOD_DAMAGE_PERCENT_TAKEN, STONESKIN_TAKEN_PCT,
    'Stoneskin Totem field: damage taken reduced.', 'Damage taken reduced by $s1%.',
    f'{_D7}, GK1: the Stoneskin field on everyone inside (players, Grimlok and his basilisk): -50% damage taken from '
    'every school, 1.5 s, refreshed every 0.5 s by the totem. Grimlok inside wastes the group\'s damage: the tank drags'
    ' him out; a player hit hard steps in.',
    icon=_ICON_STONESKIN, misc=_SCHOOL_MASK_ALL)
field_windfury_214995 = _field(
    214995, 'Windfury', AuraType.HASTE_ALL, WINDFURY_HASTE_PCT,
    'Windfury Totem field: attack and casting speed increased.', 'Attack and casting speed increased by $s1%.',
    f'{_D7}, GK1: the Windfury field on everyone inside: +30% attack and cast speed (aura 193), 1.5 s, refreshed '
    'every 0.5 s. The basilisk inside hits the tank much harder (drag it out); the ranged and the healer step in.',
    icon=_ICON_WINDFURY)
field_healing_214996 = _field(
    214996, 'Healing Spring', AuraType.DUMMY, 0,
    'Healing Spring Totem field: restores health every second.', 'Restoring health every second.',
    f'{_D7}, GK1: the Healing Spring\'s mark on everyone inside (the icon players read); the heal is 214997.',
    icon=_ICON_HEALING_STREAM)

healing_spring_214997 = spell(
    id=214997, name='Healing Spring', school=School.NATURE, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL, base_points=0, die_sides=0, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_SCRIPT_EXACT)],
    spell_icon_id=_ICON_HEALING_STREAM,
    notes=f'{_D7}, GK1: every second, 1% of each unit\'s own max health to everyone inside a Healing Spring field '
          '(players, Grimlok, his basilisk): the script\'s HealBySpell from the totem with this SpellInfo (the combat '
          'log line). Grimlok healed 1% a second is why the tank drags him out.',
    raw_overrides=kit_raw('Restores health.', instant=True, InterruptFlags=0, PreventionType=0,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

magma_tick_214998 = resolve_copy(
    214998, 'Magma', School.FIRE, 'The Magma totem\'s field scorches you.',
    f'{_D7}, GK1: the Magma field (8 yd at his feet; heroic\'s thrown totem 6 yd): 8% (heroic 12%) of the reference row'
    ' a second, the tank row on the tank, players only (troggs are not hurt), no Weakened (registry tag 93, '
    'persistent). A copy of the resolve spell (Fire).',
    icon=_ICON_MAGMA)

# --- GK2 Jade Spines -------------------------------------------------------------------------------------------------

jade_spines_214999 = spell(
    id=214999, name='Jade Spines', school=School.NATURE, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, base_points=SPINE_DAMAGE_PCT,
               die_sides=0, misc_value=_SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_TARGET_ANY,
               potency_excluded=_FLAT_PCT),
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_SCALE, base_points=SPINE_SCALE_PCT, die_sides=0,
               implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_FLAT_PCT),
    ],
    spell_icon_id=_ICON_CRYSTAL_SPIKES,
    notes=f'{_D7}, GK2: every 3 s the basilisk spends in a field but Magma (summed over the fight) grows a spine: +10% '
          'damage done and +3% size a stack (V: SV 90812, a jade tint), up to 5 (heroic 8), for the rest of the fight. '
          'The script sets and reasserts the count every second (rule 25). Not dispellable or purgeable (s7 #10 A), '
          'NO_IMMUNITIES; removed on his reset, evade or death.',
    raw_overrides=kit_raw('Jade spines grow from the basilisk.', 'Damage done increased by $s1%.', instant=True,
                          SpellVisualID_1=GK_SPINES, CumulativeAura=SPINE_STACK_LIMIT, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- GK3 Chain Bolt --------------------------------------------------------------------------------------------------

chain_bolt_215000 = spell(
    id=215000, name='Chain Bolt', school=School.NATURE, dispel=0, mechanic=0, cast_time_ms=CHAIN_CAST_MS,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_CHAIN_BOLT,
    notes=f'{_D7}, GK3: every 8 s (heroic 6 s) from 4 s, a 2.5 s cast at a random player (the tank included). Kickable '
          '(InterruptFlags 15, silence) and on the descriptor\'s interrupt list (priority 2): the reward (s7 #9 A); '
          'Nature, his only Nature cast, so the kick\'s lockout locks nothing else. DefenseType 0: haste never '
          'shortens it against the bots\' 10 yd Spread. Landed, the script strikes the target and up to 2 jumps '
          '(215001). Zul\'Farrak\'s Chain Bolt copy with the trogg pose (V: SV 90705). No effect of its own.',
    raw_overrides=kit_raw('Hurls a bolt of lightning that jumps to nearby enemies.',
                          InterruptFlags=_INTERRUPT_FLAGS_KICKABLE, PreventionType=_PREVENTION_SILENCE, DefenseType=0,
                          SpellVisualID_1=GK_CHAIN, **_RAW_TRIGGERED_ATTRS),
)

chain_bolt_hit_215001 = resolve_copy(
    215001, 'Chain Bolt', School.NATURE, 'Lightning leaps between you and your allies.',
    f'{_D7}, GK3: a landed Chain Bolt strikes its target (registry tag 96) and jumps to the nearest player within 10 yd'
    ' of the last one struck, up to 2 jumps (tag 97): 15% (heroic 25%) each, the tank row on the tank, no Weakened. A '
    'copy of the resolve spell (Nature).',
    icon=_ICON_CHAIN_BOLT)

# --- GK4 Earthen Spikes ----------------------------------------------------------------------------------------------

earthen_spikes_215002 = _bar(
    215002, 'Earthen Spikes', SPIKES_CAST_MS, 'Jade spikes erupt beneath your feet.',
    f'{_D7}, GK4: every 12 s (heroic 9 s) from 8 s, the 2 s bar with yell line 6; 5 yd circles under 2 (heroic 3) '
    'random players (the tank included) registered at its start (215003). Physical, InterruptFlags 0 (s7 #9 A).',
    icon=_ICON_CRYSTAL_SPIKES)

earthen_spikes_hit_215003 = resolve_copy(
    215003, 'Earthen Spikes', School.NATURE, 'Jade spikes erupt beneath you.',
    f'{_D7}, GK4: a 5 yd circle at a player\'s spot at the bar\'s end: 30% (heroic 45%), the tank row on the tank, and '
    'Weakened (registry tag 98). A copy of the resolve spell (Nature: jade, never Physical, rule 2).',
    icon=_ICON_CRYSTAL_SPIKES)

spikes_erupt_215004 = self_visual(
    215004, 'Earthen Spikes', GK_SPIKE_ERUPT,
    f'{_D7}, GK4: the eruption, cast by a Totem Field 301245 stalker on each circle as the bar ends. V: Ground '
    'Spike\'s SV 12718 (Crystal Spikes\' SV 10658 is an empty row: WRONG, never wired). Look only.',
    icon=_ICON_CRYSTAL_SPIKES, school=School.NATURE,
)

# --- GK5 Bloodlust ---------------------------------------------------------------------------------------------------

bloodlust_215005 = spell(
    id=215005, name='Bloodlust', school=School.NATURE, dispel=_DISPEL_MAGIC, mechanic=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=BLOODLUST_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_MELEE_HASTE, base_points=BLOODLUST_HASTE_PCT,
                    die_sides=0, implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_FLAT_PCT)],
    spell_icon_id=_ICON_BLOODLUST,
    notes=f'{_D7}, GK5: at 40% Grimlok and his basilisk each cast it on themselves (triggered) with yell line 7: Magic,'
          ' +30% melee haste, 30 s; the bots\' purge list on both (s7 #10 A: purges are rewards). A copy of the stock '
          '6742 (its numbers and look, SV 6682), cast on each unit by itself (the stock targets one ally), never an '
          'edit of it (rule 16).',
    raw_overrides=kit_raw('Increases melee attack speed by $s1%.', 'Melee attack speed increased by $s1%.',
                          instant=True, SpellVisualID_1=GK_BLOODLUST, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- GK6 Linked Totems (heroic) --------------------------------------------------------------------------------------

magma_lob_215006 = spell(
    id=215006, name='Magma Totem', school=School.FIRE, attributes=ATTR0_DO_NOT_DISPLAY, dispel=0, mechanic=0,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=0, effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_MAGMA,
    notes=f'{_D7}, GK6 heroic: the thrown Magma totem, cast by him (triggered) at a Totem Field 301245 stalker on the '
          'landing spot: a missile at 15 yd/s, launched so it lands with the 2 s circle; emote line 8 names the '
          'player. Dark Iron Bomb 19784\'s SV 3819 (V: GK_TOTEM_LANDING). Look only: the registry circle owns the hit.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=GK_TOTEM_LANDING, Speed=LOB_MISSILE_SPEED,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

magma_landing_215007 = resolve_copy(
    215007, 'Magma Totem', School.FIRE, 'A Magma totem crashes down on you.',
    f'{_D7}, GK6 heroic: the thrown totem\'s 6 yd landing at a random player\'s spot (the tank included) after 2 s: '
    '45%, the tank row on the tank, and Weakened (registry tag 92); then the totem 301243 stands there with a 6 yd '
    'Magma field. A copy of the resolve spell (Fire).',
    icon=_ICON_MAGMA)

arc_hit_215008 = resolve_copy(
    215008, 'Linked Totems', School.NATURE, 'Earth-lightning arcs between the totems.',
    f'{_D7}, GK6 heroic: a 2 yd arc between every pair of living totems (1, 3, 6 for 2, 3, 4 totems; ruling 36: no cap '
    'beyond a safety ceiling), drawn 1.5 s before it ticks: 15% a second, the tank row on the tank, no Weakened '
    '(registry tag 95, persistent); gone with either totem. A copy of the resolve spell (Nature).',
    icon=_ICON_TETHER)

arc_look_215009 = spell(
    id=215009, name='Linked Totems', school=School.NATURE, dispel=0, mechanic=0, attributes=ATTR0_DO_NOT_DISPLAY,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=ARC_LOOK_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_TETHER,
    notes=f'{_D7}, GK6 heroic: the arc\'s look, a channel (DUMMY aura on the far totem) a Totem Field 301245 stalker on'
          ' one totem casts (triggered) at the other, so the chain draws between them; the stalker goes with the arc. '
          'Lightning Tether 33628\'s SV 8371 (V: GK_ARC, a channel chain). Look only.',
    raw_overrides=kit_raw(CastingTimeIndex=1, InterruptFlags=0, ChannelInterruptFlags=0, PreventionType=0,
                          SpellVisualID_1=GK_ARC, AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

magma_look_215010 = _state(
    215010, 'Magma', GK_RING_MAGMA,
    f'{_D7}, GK1: the 8 yd Magma field\'s floor, worn by a Totem Field 301245 stalker at the totem. V: SHIPPED_LAVA_8 '
    '(the magmazone 8 yd), beside the BM red circle. Look only.',
    icon=_ICON_MAGMA)

magma_look_small_215011 = _state(
    215011, 'Magma', GK_TOTEM_LANDING_RING,
    f'{_D7}, GK6 heroic: the thrown totem\'s 6 yd Magma field, worn by a Totem Field 301245 stalker. V: SHIPPED_LAVA_6 '
    '(the Blackrock lava ring 6 yd). Look only.',
    icon=_ICON_MAGMA)
