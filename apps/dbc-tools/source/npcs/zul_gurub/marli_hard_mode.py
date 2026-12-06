"""
Zul'Gurub build WP-D3H: High Priestess Mar'li's hard mode, Two bodies and Into the nest (heroic only;
.agents/plans/zul-gurub-build/zul-gurub-build.HANDOFF.md s3.7.3, s3.5 rule 32, s7 #20 A, Df-31; build spec
docs/dungeons/zul-gurub-rework.md "High Priestess Mar'li", "Hard mode", ML15-ML20; rulings 63, 70, 72, 73, 78-80).
WP-D3H owns this file: spells 215670-215673 of the slice 215670-215699 (215674-215699 spare) and creatures 301427-301428
of the top of Mar'li's range (301429-301434 spare). modules/mod-dungeon-bosses src/ZulGurub/MarliHardModeLogic.h names
the same ids and holds every number; lib/test_zul_gurub_marli_hard_mode.py pins both sides. The texts (her groups 10
and 11, the Avatar's group 0) are the D3H rev (data/sql/updates/pending_db_world/rev_1796347422317126682.sql). The
trigger, the kill slot and the loot bit are S0's and the frame's; D3's spells are used as they are (Corrosive Poison,
Poison Shock, the mother's Feed and its heal, Hatch, The Brood Wakes).

- 301427 Avatar of Shadra (ML15): the second body; shares her bar by script (DungeonKit::SharedHealthPool: the frame's
  335,000 a player, the Avatar's max health set to hers at the pull), so its HealthModifier is a GM spawn's only. Level
  63 boss rank, her melee (DamageModifier 14.05, 2.0 s), her immunities (-273), the Dryder look (CDI 15226, model info
  in V's rev) at object scale 1.5 (x3 in all: V AVATAR_OBJECT_SCALE). No loot, no XP, no instance bind (her kill binds).
- 301428 Nest Egg (ML18, Df-31): an invisible stalker (KIT_HELPER) at each egg of the nest; the script puts the stock
  egg object (179985, unclickable since D3's rev) on it and one registry ZoneSet circle (3 yd) per egg.

  215670  Kinship         ML16 on each body while the two stand within 20 yd: +50% damage done (their melee; their
                          spells ignore caster modifiers, rule 2)
  215671  Mend            ML17 the priestess's 3 s cast: the bar +3% (spell_zg_marli_mend). Kick: Shadow, as Drain Life
  215672  Into the Nest   ML18 the Avatar's web on each player it hauls into the nest (the look; the hop is the script)
  215673  Nesting         ML18 on both bodies while rooted in the nest (a marker: the root is the script's)
  215674-215699 spare.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR0_DO_NOT_DISPLAY
from lib.dsl.registry import creature_model, creature_template, scripted_by, spell

from ._common import (
    ATTR0_NO_IMMUNITIES,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR4_NO_CAST_LOG,
    KIT_CREATURE,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    kit_raw,
)
from ._visuals import (
    AVATAR_OBJECT_SCALE,
    DISPLAY_AVATAR,
    DISPLAY_INVISIBLE_STALKER,
    ML_WEB_PULL,
    VX_RENEW,
)

_D3H = "Zul'Gurub WP-D3H (Mar'li's hard mode, Two bodies)"

# --- constants (MarliHardModeLogic.h; lib/test_zul_gurub_marli_hard_mode.py pins each against the header) -------------

AVATAR_OF_SHADRA = 301427           # NPC_AVATAR_OF_SHADRA
NEST_EGG = 301428                   # NPC_NEST_EGG

KINSHIP_DAMAGE_PCT = 50             # Tune::kKinshipDamagePct
MEND_CAST_MS = 3000                 # Tune::kMendCastMs

# The Avatar fights as she does (read-only SELECT 2026-12-03 of creature_template 14510): level 63, boss rank, her
# melee and immunities; a spider (beast), no mana.
AVATAR_LEVEL = 63
AVATAR_DAMAGE_MODIFIER = 14.05
AVATAR_IMMUNITIES = -273
AVATAR_RUN_RATE = 2.14286
AVATAR_HEALTH_MODIFIER = 125.0      # a GM spawn's only: every fight sets its max health to hers (the shared bar)
AVATAR_ARMOR_MODIFIER = 1.3

_SCHOOL_MASK_ALL = 127
_INTERRUPT_FLAGS_STANDARD = 15      # movement, pushback, interrupt, auto-attack: a kickable cast
_PREVENTION_SILENCE = 1
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_FLAGS_EXTRA_NO_XP = 0x40
_TYPE_BEAST = 1
_TYPE_NOT_SPECIFIED = 10

# Stock icons (var/spell_icon_names.csv).
_ICON_SPIDER = 1586                 # Ability_Hunter_Pet_Spider
_ICON_REJUVENATION = 64             # Spell_Nature_Rejuvenation
_ICON_WEB = 272                     # Spell_Nature_Web
_ICON_WEB_ITEM = 3342               # INV_Misc_Web_01

_EXCLUDED_MODIFIER = "Zul'Gurub D3H: a flat modifier percent, not a damage or heal value"

# --- the creatures ---------------------------------------------------------------------------------------------------

avatar_of_shadra_301427 = creature_template(
    AVATAR_OF_SHADRA, 'Avatar of Shadra',
    **{**KIT_CREATURE, 'type': _TYPE_BEAST, 'minlevel': AVATAR_LEVEL, 'maxlevel': AVATAR_LEVEL, 'rank': 3,
       'unit_class': 1, 'HealthModifier': AVATAR_HEALTH_MODIFIER, 'DamageModifier': AVATAR_DAMAGE_MODIFIER,
       'ArmorModifier': AVATAR_ARMOR_MODIFIER, 'BaseAttackTime': 2000, 'speed_run': AVATAR_RUN_RATE,
       'CreatureImmunitiesId': AVATAR_IMMUNITIES, 'lootid': 0, 'flags_extra': _FLAGS_EXTRA_NO_XP,
       'ScriptName': 'npc_marli_avatar_rework'},
)
creature_model(AVATAR_OF_SHADRA, display_id=DISPLAY_AVATAR, scale=AVATAR_OBJECT_SCALE)

nest_egg_301428 = creature_template(
    NEST_EGG, 'Nest Egg',
    **{**KIT_HELPER, 'type': _TYPE_NOT_SPECIFIED, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1,
       'ScriptName': 'npc_marli_nest_egg_rework'},
)
creature_model(NEST_EGG, display_id=DISPLAY_INVISIBLE_STALKER)

# --- the spells ------------------------------------------------------------------------------------------------------

kinship_215670 = spell(
    id=215670, name='Kinship', school=School.NATURE, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE,
                    base_points=KINSHIP_DAMAGE_PCT - 1, die_sides=1, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_EXCLUDED_MODIFIER)],
    spell_icon_id=_ICON_SPIDER,
    notes=f'{_D3H}, ML16 (ruling 72): on the priestess and on the Avatar while they stand within 20 yd of each other '
          '(the script checks each second and puts it on or takes it off both): +50% damage done. Their spells ignore '
          'caster modifiers (rule 2), so it is their melee: the tanks hold them apart. Not purgeable (Dispel none, '
          'NO_IMMUNITIES).',
    raw_overrides=kit_raw('The priestess and her avatar fight as one.', 'Damage done increased by $s1%.',
                          CastingTimeIndex=1, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

mend_215671 = spell(
    id=215671, name='Mend', school=School.SHADOW, dispel=0, mechanic=0, cast_time_ms=MEND_CAST_MS, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_REJUVENATION,
    notes=f'{_D3H}, ML17: the priestess\'s 3 s cast at cycle offsets 5 s and 27 s (the troll kit\'s free windows): '
          'finished, spell_zg_marli_mend heals the shared bar 3% (SharedHealthPool::RestorePct, rounded down). '
          'Kickable (InterruptFlags 15, PreventionType silence): the bots\' interrupt list, priority 4. Shadow, as her '
          'Drain Life: no must-land cast of hers is Shadow (rule 20); a kicked Mend locks her Drain Life out too. '
          'Renew\'s SV 280 (V VX_RENEW).',
    raw_overrides=kit_raw('Mends the bond of priestess and avatar, healing them both.', SpellVisualID_1=VX_RENEW,
                          InterruptFlags=_INTERRUPT_FLAGS_STANDARD, PreventionType=_PREVENTION_SILENCE,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)
scripted_by(mend_215671, 'spell_zg_marli_mend')

into_the_nest_215672 = spell(
    id=215672, name='Into the Nest', school=School.NATURE, dispel=0, mechanic=0, attributes=ATTR0_DO_NOT_DISPLAY,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=0, effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_WEB,
    notes=f'{_D3H}, ML18: at 40% the Avatar webs every player of the fight and hauls them into the nest in one hop '
          '(DungeonKit::JumpTo to a spot inside the ring); this is the web on each (the Web Pull chain, SV 11417, V '
          'ML_WEB_PULL), cast by the Avatar, triggered. No handler.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=ML_WEB_PULL,
                          AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

nesting_215673 = spell(
    id=215673, name='Nesting', school=School.NATURE, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_WEB_ITEM,
    notes=f'{_D3H}, ML18: on both bodies while they stand rooted in the nest (from the haul to the fight\'s end). A '
          'marker players read; the root itself is the script\'s (SetControlled), past her root immunity.',
    raw_overrides=kit_raw('Rooted in the nest.', 'Rooted in the nest.', CastingTimeIndex=1,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
