"""
Zul'Gurub build WP-D8: The Edge of Madness (15082 to 15085), The Four Madnesses (.agents/plans/zul-gurub-build/
zul-gurub-build.HANDOFF.md s3.7.8, s3.5 rules 1-40, s7 #17 A, Df-12, Df-16, Df-17, Df-32, Df-36; build spec
docs/dungeons/zul-gurub-rework.md "## The Edge of Madness (optional)", EM1-EM17). WP-D8 owns this file: its spells are
kSpellsEdge 216040-216119 of modules/mod-dungeon-bosses src/ZulGurub/ZulGurubRework.h (EdgeOfMadnessLogic.h names the
same ids at the same offsets and holds every number; lib/test_zul_gurub_edge.py pins both sides), its creatures
301473-301477 (301478-301480 spare). The four champions' lines and the brazier's ScriptName are the D8 rev
(data/sql/updates/pending_db_world/rev_edge_of_madness_zul_gurub.sql).

- 15082 Gri'lek: the encounter's body (the instance summons it: Df-16). Bound to boss_edge_of_madness_rework once
  BIND_WAVE_2 flips (wave 2); with it, Df-12: the immunity set -273, which is -274 without the taunt bits (the same
  mechanics; -274 adds NO_TAUNT, effect 114 and aura 11), so a taunt lands; his chase is the core's fixate, which a
  taunt does not break. On normal the body changes entry every 45 s (15083 to 15085 carry the same ScriptName and the
  same set; their health comes from the frame).
- 301473-301475 Hazza'rah, Renataki, Wushoolay: their own bodies on heroic (npc_zg_edge_champion; summoned by
  Gri'lek's body at their spots; separate entries so a death never writes the slot). The stock rows' level, rank,
  class, swing, damage, armor, type and display; health by the frame (89,000 a player); no loot, no bind (the kill
  is Gri'lek's body's).
- 301476 Nightmare Illusion: EM7, 5,000 flat by script; one of the four stock looks at random (the script); walks at a
  sleeper and never swings (npc_zg_edge_illusion).
- 301477 a Lightning Cloud's stalker: the look (216061) for 30 s.

Spells. His percent hits are custom values the script computes from the reference row (the tank row on a tank) times
the champion's Madness, Shared madness and enrage (the hits ignore caster modifiers, rule 2); registry hits are
copies of the mod-boss-mechanics resolve spell; every damage spell ignores the caster's modifiers and cannot be
redirected or reflected. Kept stock spells the spec rescales are copies here (rule 22, Df-13); Earth Shock 24685 is
used as it is.

  216040  The Edge of Madness   Df-17: the encounter's credit (a server-side DUMMY; the instance sends it at DONE)
  216041  Brazier's Flare       EM1 the flare on the body at each form (SV 7059, look only)
  216042  Avatar                EM2 Gri'lek's form: 40% larger (SV 7304); his pace is the script's
  216043  Hunted                EM2 the chase mark on the prey (SV 3239), 15 s
  216044  Avatar                EM2 what he reaches: 90% (heroic: ten times the row), a custom value
  216045  Entangling Roots      EM3 the prey rooted, Magic, until the chase ends (SV 38)
  216046  Ground Tremor         EM4 resolve copy, Nature (SV 858)
  216047  Ground Tremor         EM4 the 2 s stun rider
  216048  Sweeping Strikes      EM5 a 100% weapon swing on each of the two nearest (SV 3136)
  216049  Lucid                 EM6 awake through the dream (SV 4381)
  216050  Sleep                 EM6 asleep until a Lucid reaches you (SV 87): 10 s (heroic: until woken)
  216051  Woken                 EM6 the wake flare (SV 841, look only)
  216052  Nightmare             EM7 an Illusion reaches a sleeper: 60%, a custom value
  216053  Nightmare Illusion    EM7 an Illusion rises (SV 2639, look only)
  216054  Chain Burn            EM8 the 2.5 s Shadow cast; interruptible (SV 7309)
  216055  Chain Burn            EM8 the burn on each of the three (look; the mana by script)
  216056  Thousand Blades       EM9 resolve copy, Physical (SV 90376, the fan of knives; never 24649's wrench)
  216057  Vanish                EM10 Renataki vanishes (SV 255, look only)
  216058  Ambush                EM10 resolve copy, Physical (SV 155)
  216059  Gouge                 EM11 2 s on his tank (SV 256)
  216060  Lightning Cloud       EM12 resolve copy, Nature
  216061  Lightning Cloud       EM12 the 8 yd cloud on a stalker (effect 27, SV 986), 30 s
  216062  Forked Lightning      EM13 the 2 s bar at the target (not interruptible)
  216063  Forked Lightning      EM13 resolve copy, Nature (SV 944)
  216064  Chain Lightning       EM14 15% (heroic 20%), a custom value (SV 36)
  216065  Shared Madness        EM15 (heroic) +50% damage done
  216066  Madness               EM16 (heroic) +20% damage done a stack, 3 at most
  216067  Iron Blood            EM16 (heroic) Gri'lek's legacy: 25% less damage taken
  216068  The Madness Complete  EM17 the hard enrage: +300% damage done
  216069  Thousand Blades       EM9 the blade on its own target, a custom value (SV 90376)
  216070  Ambush                EM10 Ambush on the mark itself, a custom value (SV 155)
  216071-216119 spare.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR0_NO_ACTIVE_DEFENSE,
    ATTR2_CANT_CRIT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ATTR3_NOT_A_PROC,
    self_visual,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR3_ALWAYS_HIT,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    BIND_WAVE_2,
    KIT_CREATURE,
    KIT_HELPER,
    SPELL_EDGE_CREDIT,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    boss_columns,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    DISPLAY_HAZZARAH,
    DISPLAY_ILLUSION_FELGUARD,
    DISPLAY_INVISIBLE_STALKER,
    DISPLAY_RENATAKI,
    DISPLAY_WUSHOOLAY,
    EM_AMBUSH,
    EM_AVATAR,
    EM_BLADES,
    EM_CHAIN,
    EM_CHAIN_BURN,
    EM_CLOUD,
    EM_FIXATE,
    EM_FORKED,
    EM_FORM_FLASH,
    EM_GOUGE,
    EM_ILLUSION_SUMMON,
    EM_LUCID,
    EM_ROOTS,
    EM_SLEEP,
    EM_STRIKES,
    EM_TREMOR,
    EM_VANISH,
    EM_WAKE,
)

_D8 = "Zul'Gurub WP-D8 (the Edge of Madness)"

# --- ids (EdgeOfMadnessLogic.h Spells and Creatures: the same names at the same offsets; the test pins them) ---------

SPELL_CREDIT = 216040
SPELL_FORM_FLASH = 216041
SPELL_AVATAR = 216042
SPELL_PREY = 216043
SPELL_CATCH_HIT = 216044
SPELL_ROOTS = 216045
SPELL_TREMOR_HIT = 216046
SPELL_TREMOR_STUN = 216047
SPELL_SWEEP = 216048
SPELL_LUCID = 216049
SPELL_SLEEP = 216050
SPELL_WAKE = 216051
SPELL_ILLUSION_HIT = 216052
SPELL_ILLUSION_RISE = 216053
SPELL_CHAIN_BURN = 216054
SPELL_CHAIN_BURN_HIT = 216055
SPELL_BLADES_HIT = 216056
SPELL_VANISH = 216057
SPELL_AMBUSH_HIT = 216058
SPELL_GOUGE = 216059
SPELL_CLOUD_TICK = 216060
SPELL_CLOUD_LOOK = 216061
SPELL_FORKED_BAR = 216062
SPELL_FORKED_HIT = 216063
SPELL_CHAIN_HIT = 216064
SPELL_SHARED_MADNESS = 216065
SPELL_MADNESS = 216066
SPELL_IRON_BLOOD = 216067
SPELL_HARD_ENRAGE = 216068
SPELL_BLADES_STRIKE = 216069
SPELL_AMBUSH_STRIKE = 216070

GRILEK, HAZZARAH, RENATAKI, WUSHOOLAY = 15082, 15083, 15084, 15085
NPC_HAZZARAH_H = 301473
NPC_RENATAKI_H = 301474
NPC_WUSHOOLAY_H = 301475
NPC_ILLUSION = 301476
NPC_CLOUD = 301477
SCRIPT_BOSS = 'boss_edge_of_madness_rework'
SCRIPT_CHAMPION = 'npc_zg_edge_champion'
SCRIPT_ILLUSION = 'npc_zg_edge_illusion'
SCRIPT_CHAIN_BURN = 'spell_zg_edge_chain_burn'
SCRIPT_BRAZIER = 'go_zg_edge_brazier'

# --- numbers (EdgeOfMadnessLogic.h Tune: the test pins each pair) -----------------------------------------------------

AVATAR_SCALE_PCT = 40               # look only (his pace is the script's: half a player's run)
CHASE_MS = 15000
ROOTS_MS = 15000                    # until the chase ends (the chase is at most 15 s)
TREMOR_STUN_MS = 2000
SLEEP_MS = 10000                    # heroic: the script makes it last until woken
LUCID_MS = 13000                    # the 3 s warning and the 10 s Sleep (heroic: the script, 45 s)
CHAIN_BURN_CAST_MS = 2500
FORKED_CAST_MS = 2000
GOUGE_MS = 2000
CLOUD_LIFE_MS = 30000
CLOUD_RADIUS_YD = 8.0
SHARED_PCT = 50
MADNESS_PCT = 20
MADNESS_MAX_STACKS = 3
IRON_BLOOD_PCT = 25
ENRAGE_PCT = 300
SWEEP_WEAPON_PCT = 100
IMMUNITY_TAUNTABLE = -273           # Df-12: -274 without NO_TAUNT, effect 114 and aura 11 (live SELECT 2026-12-03)

# --- engine values (SharedDefines.h, SpellAuraDefines.h) --------------------------------------------------------------

_DISPEL_MAGIC = 1
_MECHANIC_ROOT = 7
_MECHANIC_SLEEP = 10
_MECHANIC_STUN = 12
_MECHANIC_KNOCKOUT = 14
_TARGET_UNIT_TARGET_ENEMY = 6
_TARGET_DEST_CASTER = 18
_TARGET_DEST_DYNOBJ_ALLY = 29
_DEFENSE_MAGIC = 1
_DEFENSE_MELEE = 2
_SCHOOL_MASK_ALL = 127
_INTERRUPT_KICK = 15                # SpellInterruptFlags: movement, pushback, interrupt, auto attack
_PREVENTION_SILENCE = 1
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # leaving Zul'Gurub drops it
_TYPE_UNDEAD = 6
_TYPE_FLAGS_STOCK = 76              # the stock champions' type_flags (boss, plus 0x8 and 0x40)
_FLAGS_EXTRA_NO_XP = 0x40
_UNIT_CLASS_WARRIOR = 1
_UNIT_CLASS_PALADIN = 2

_ICON_AVATAR = 1739                 # stock Avatar 24646 (stock Spell.dbc, 2026-12-03)
_ICON_ROOTS = 20                    # Entangling Roots 24648
_ICON_TREMOR = 66                   # Ground Tremor 6524
_ICON_SWEEP = 515                   # Sweeping Strikes 18765
_ICON_SLEEP = 44                    # Sleep 24664
_ICON_CHAIN_BURN = 212              # Chain Burn 24684
_ICON_BLADES = 1740                 # Thousand Blades 24649
_ICON_AMBUSH = 856                  # Ambush 24337
_ICON_VANISH = 252                  # Vanish 24699
_ICON_GOUGE = 245                   # Gouge 24698
_ICON_CLOUD = 141                   # Lightning Cloud 24683
_ICON_LIGHTNING = 165               # Chain Lightning 24680, Forked Lightning 24682
_ICON_FRENZY = 95                   # Frenzy 8269
_ICON_GENERIC = 1

_CUSTOM_EXCLUDED = ('Zul\'Gurub WP-D8: a custom value the boss script computes (a percent of the reference row, the '
                    'tank row on a tank, times the champion\'s Madness, Shared madness and enrage)')
_DONE_EXCLUDED = 'Zul\'Gurub WP-D8: a flat percent on damage done or taken, not a damage value'
_WEAPON_EXCLUDED = 'Zul\'Gurub WP-D8: a boss\'s weapon swing (its own weapon damage), not a player ability'

# --- the creatures ----------------------------------------------------------------------------------------------------

if BIND_WAVE_2:
    grilek_15082 = creature_template_columns(GRILEK, **boss_columns(SCRIPT_BOSS,
                                                                    CreatureImmunitiesId=IMMUNITY_TAUNTABLE))
    hazzarah_15083 = creature_template_columns(HAZZARAH, **boss_columns(SCRIPT_BOSS))
    renataki_15084 = creature_template_columns(RENATAKI, **boss_columns(SCRIPT_BOSS))
    wushoolay_15085 = creature_template_columns(WUSHOOLAY, **boss_columns(SCRIPT_BOSS))

_CHAMPION = dict(KIT_CREATURE, faction=37, type=_TYPE_UNDEAD, type_flags=_TYPE_FLAGS_STOCK, minlevel=63, maxlevel=63,
                 rank=3, HealthModifier=1.0, ArmorModifier=1.3, CreatureImmunitiesId=IMMUNITY_TAUNTABLE,
                 flags_extra=_FLAGS_EXTRA_NO_XP, lootid=0, ScriptName=SCRIPT_CHAMPION)

hazzarah_301473 = creature_template(
    NPC_HAZZARAH_H, "Hazza'rah",
    **{**_CHAMPION, 'unit_class': _UNIT_CLASS_PALADIN, 'BaseAttackTime': 1300, 'DamageModifier': 22.5,
       'ManaModifier': 2.0, 'speed_walk': 1.82},
)
creature_model(NPC_HAZZARAH_H, display_id=DISPLAY_HAZZARAH)

renataki_301474 = creature_template(
    NPC_RENATAKI_H, 'Renataki',
    **{**_CHAMPION, 'unit_class': _UNIT_CLASS_WARRIOR, 'BaseAttackTime': 1500, 'DamageModifier': 15.05,
       'speed_run': 1.57143},
)
creature_model(NPC_RENATAKI_H, display_id=DISPLAY_RENATAKI)

wushoolay_301475 = creature_template(
    NPC_WUSHOOLAY_H, 'Wushoolay',
    **{**_CHAMPION, 'unit_class': _UNIT_CLASS_PALADIN, 'BaseAttackTime': 2000, 'DamageModifier': 22.5,
       'ManaModifier': 12.0},
)
creature_model(NPC_WUSHOOLAY_H, display_id=DISPLAY_WUSHOOLAY)

illusion_301476 = creature_template(
    NPC_ILLUSION, 'Nightmare Illusion',
    **{**KIT_CREATURE, 'faction': 37, 'type': _TYPE_UNDEAD, 'minlevel': 60, 'maxlevel': 60, 'rank': 0,
       'unit_class': _UNIT_CLASS_WARRIOR, 'HealthModifier': 1.0, 'DamageModifier': 0.0, 'detection_range': 0.0,
       'CreatureImmunitiesId': -95, 'flags_extra': _FLAGS_EXTRA_NO_XP, 'lootid': 0, 'ScriptName': SCRIPT_ILLUSION},
)
creature_model(NPC_ILLUSION, display_id=DISPLAY_ILLUSION_FELGUARD)

cloud_301477 = creature_template(
    NPC_CLOUD, 'Lightning Cloud',
    **{**KIT_HELPER, 'type': 10, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1},
)
creature_model(NPC_CLOUD, display_id=DISPLAY_INVISIBLE_STALKER)

# --- builders ---------------------------------------------------------------------------------------------------------


def _raw(desc: str, aura_desc: str = '', **more) -> dict:
    """The common columns of his hits (rule 2): ignores caster modifiers, not redirected or reflected, no threat,
    cannot crit, ignores line of sight, always hits, instant, no cast log."""
    columns = dict(AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION | ATTR1_NO_THREAT,
                   AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT,
                   AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
                   AttributesEx4=ATTR4_NO_CAST_LOG, DefenseType=_DEFENSE_MAGIC)
    columns.update(more)
    return kit_raw(desc, aura_desc, instant=True, **columns)


def _custom(spell_id: int, name: str, school: School, desc: str, notes: str, *, icon: int, visual: int = 0):
    """A hit of his on one enemy whose value the script sets (CastCustomSpell: the percent of the reference row times
    the champion's multiplier)."""
    more = {'SpellVisualID_1': visual} if visual else {}
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, attributes=ATTR0_NO_ACTIVE_DEFENSE,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=1,
                        implicit_target_a=_TARGET_UNIT_TARGET_ENEMY, potency_excluded=_CUSTOM_EXCLUDED)],
        spell_icon_id=icon, notes=notes, raw_overrides=_raw(desc, **more),
    )


def _self_aura(spell_id: int, name: str, aura: AuraType, amount: int, desc: str, aura_desc: str, notes: str, *,
               icon: int, stacks: int = 0, visual: int = 0, misc: int = _SCHOOL_MASK_ALL):
    """A lasting aura a champion puts on itself (the damage percents, Iron Blood, the enrage): no dispel, never
    fades on its own."""
    more = {'SpellVisualID_1': visual} if visual else {}
    if stacks:
        more['CumulativeAura'] = stacks
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=amount - 1, die_sides=1,
                        misc_value=misc, implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_DONE_EXCLUDED)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, aura_desc, instant=True, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG, **more),
    )


def _debuff(spell_id: int, name: str, aura: AuraType, duration_ms: int, desc: str, aura_desc: str, notes: str, *,
            icon: int, mechanic: int = 0, dispel: int = 0, visual: int = 0):
    """A control effect on a player (Roots, the stun, Sleep, Gouge): a debuff that always lands."""
    more = {'SpellVisualID_1': visual} if visual else {}
    return spell(
        id=spell_id, name=name, school=School.NATURE, dispel=dispel, mechanic=mechanic,
        attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=0, range_yards=100.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=0, mechanic=mechanic,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=_raw(desc, aura_desc, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP, **more),
    )


def _mark(spell_id: int, name: str, duration_ms: int, desc: str, aura_desc: str, notes: str, *, icon: int,
          visual: int, debuff: bool):
    """A marker aura on a player (Hunted, Lucid): DUMMY, no dispel; it lands through immunities."""
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0,
        attributes=(ATTR0_AURA_IS_DEBUFF if debuff else 0) | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, aura_desc, instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
    )


def _bar(spell_id: int, name: str, cast_ms: int, school: School, desc: str, notes: str, *, icon: int, visual: int,
         interruptible: bool):
    """A named cast at a player (the caster faces its target while it runs): DUMMY on the target, no handler unless a
    script binds one."""
    raw = kit_raw(desc, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                  AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                  InterruptFlags=_INTERRUPT_KICK if interruptible else 0,
                  PreventionType=_PREVENTION_SILENCE if interruptible else 0)
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


# --- Df-17 the credit -------------------------------------------------------------------------------------------------

assert SPELL_CREDIT == SPELL_EDGE_CREDIT
credit_216040 = spell(
    id=SPELL_CREDIT, name='The Edge of Madness', school=School.NORMAL, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_GENERIC,
    notes=f'{_D8}, Df-17: the encounter\'s credit. Never cast by a boss: when the Edge\'s slot goes DONE the instance '
          'credits it (DungeonKit::CreditEncounterBySpell, ZulGurubRework.h SPELL_EDGE_CREDIT), and DT-RH\'s '
          'DungeonEncounter 788 and its heroic copy 1129 name it (creditType 1). ObjectMgr::LoadInstanceEncounters '
          'only needs the spell to exist. No effect.',
    raw_overrides=kit_raw('', instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- EM1 the forms ----------------------------------------------------------------------------------------------------

form_flash_216041 = self_visual(
    SPELL_FORM_FLASH, "Brazier's Flare", EM_FORM_FLASH,
    f'{_D8}, EM1: the flare on the body each time the next champion takes it (normal, every 45 s; DruidMorph_Impact, '
    'SV 7059, the flash every Zul\'Gurub transform uses). Look only.',
    icon=_ICON_GENERIC,
)

# --- EM2 / EM3 / EM4 / EM5 Gri'lek ------------------------------------------------------------------------------------

avatar_216042 = spell(
    id=SPELL_AVATAR, name='Avatar', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_SCALE, base_points=AVATAR_SCALE_PCT - 1,
                    die_sides=1, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_AVATAR,
    notes=f'{_D8}, EM2: Gri\'lek\'s form: 40% larger with stock Avatar 24646\'s SV 7304; no damage bonus and no '
          'threat reset (ruling 16): his catch is the script\'s, his pace half a player\'s run (the script). Taken '
          'off when the form ends.',
    raw_overrides=kit_raw('Gri\'lek grows huge.', 'Huge.', instant=True, SpellVisualID_1=EM_AVATAR,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

prey_216043 = _mark(
    SPELL_PREY, 'Hunted', CHASE_MS, 'Gri\'lek walks at you.', 'Gri\'lek walks at you. Run, away from the raid.',
    f'{_D8}, EM2: the chase mark on the prey for the chase (15 s; three a form, heroic without a break), with the '
    'emote (group 2): SV 3239 (the reticle over the head) and a registry ring on him (tag 351) only the prey keeps '
    'out of, and a RunOut on the prey (tag 367).',
    icon=_ICON_AVATAR, visual=EM_FIXATE, debuff=True,
)

catch_216044 = _custom(
    SPELL_CATCH_HIT, 'Avatar', School.NORMAL, 'Gri\'lek crushes what he reaches.',
    f'{_D8}, EM2: what he reaches takes 90% of the reference row (heroic: ten times the row: "he kills what he '
    'reaches"; Divine Shield still saves), then is thrown 20 yd toward the brazier (Unit::KnockbackFrom, script).',
    icon=_ICON_AVATAR,
)

roots_216045 = _debuff(
    SPELL_ROOTS, 'Entangling Roots', AuraType.MOD_ROOT, ROOTS_MS, 'Roots the target in place.',
    'Rooted. Dispel me.',
    f'{_D8}, EM3: 5 s into each chase on the prey, Magic (the bots\' urgent dispel), root mechanic, until dispelled or '
    'the chase ends (the script takes it off). Stock Entangling Roots 24648\'s SV 38, 15 s at most.',
    icon=_ICON_ROOTS, mechanic=_MECHANIC_ROOT, dispel=_DISPEL_MAGIC, visual=EM_ROOTS,
)

tremor_216046 = resolve_copy(
    SPELL_TREMOR_HIT, 'Ground Tremor', School.NATURE, 'The ground heaves under the champion.',
    f'{_D8}, EM4: every 12 s, a 2 s warning, a 15 yd registry Circle on the caster (tag 353): 40% of the reference '
    'row (the tank row on the tank) times the caster\'s multiplier, and a 2 s stun (216047). On heroic once Gri\'lek '
    'is down every survivor casts it. Stock Ground Tremor 6524\'s SV 858.',
    icon=_ICON_TREMOR, visual=EM_TREMOR,
)

tremor_stun_216047 = _debuff(
    SPELL_TREMOR_STUN, 'Ground Tremor', AuraType.MOD_STUN, TREMOR_STUN_MS, 'Stunned by the tremor.', 'Stunned.',
    f'{_D8}, EM4: the Tremor\'s rider, 2 s (rule 15: 2 s at most when nobody can answer it). Stun mechanic, no dispel.',
    icon=_ICON_TREMOR, mechanic=_MECHANIC_STUN,
)

sweep_216048 = spell(
    id=SPELL_SWEEP, name='Sweeping Strikes', school=School.NORMAL, dispel=0, mechanic=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=10.0, duration_ms=0,
    effects=[Effect(type=EffectType.WEAPON_PERCENT_DAMAGE, base_points=SWEEP_WEAPON_PCT - 1, die_sides=1,
                    implicit_target_a=_TARGET_UNIT_TARGET_ENEMY, potency_excluded=_WEAPON_EXCLUDED)],
    spell_icon_id=_ICON_SWEEP,
    notes=f'{_D8}, EM5: Gri\'lek\'s swings, every 2 s a 100% weapon swing on each of the two players nearest him (8 '
          'yd; the prey is the chase\'s): the tanks walk with him to take them. A melee attack (it can miss, be '
          'dodged or parried); Madness, Shared madness and the enrage raise it. Stock Sweeping Strikes 18765\'s SV '
          '3136.',
    raw_overrides=kit_raw('Strikes the two nearest enemies.', instant=True, SpellVisualID_1=EM_STRIKES,
                          DefenseType=_DEFENSE_MELEE, AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- EM6 / EM7 / EM8 Hazza'rah ----------------------------------------------------------------------------------------

lucid_216049 = _mark(
    SPELL_LUCID, 'Lucid', LUCID_MS, 'You stay awake through the dream.',
    'Awake through the dream. Reach a sleeper (3 yd) to wake them.',
    f'{_D8}, EM6: 1 player per 5, 3 s before the Sleep (normal 13 s: the warning and the 10 s Sleep; heroic until the '
    'next Sleep, 45 s, the script). A Lucid player within 3 yd of a sleeper wakes them; bots: a registry Stack on each '
    'sleeper for the Lucid (tag 355). Hazza\'rah\'s white chest glow, SV 4381.',
    icon=_ICON_SLEEP, visual=EM_LUCID, debuff=False,
)

sleep_216050 = _debuff(
    SPELL_SLEEP, 'Sleep', AuraType.MOD_STUN, SLEEP_MS, 'Puts the target to sleep.',
    'Asleep. Only a Lucid player can wake you.',
    f'{_D8}, EM6: everyone fighting but the Lucid, 3 s after they are marked: asleep for 10 s (heroic: until a Lucid '
    'reaches them; the script removes the timer). Damage does not wake it (no interrupt flag): only the Lucid '
    '(ruling 118; answerable, so past the 2 s rule by ruling 15). Sleep mechanic, no dispel. Stock Sleep 24664\'s '
    'SV 87.',
    icon=_ICON_SLEEP, mechanic=_MECHANIC_SLEEP, visual=EM_SLEEP,
)

wake_216051 = self_visual(
    SPELL_WAKE, 'Woken', EM_WAKE,
    f'{_D8}, EM6: the flare on a sleeper a Lucid player wakes (SV 841). Look only.',
    icon=_ICON_SLEEP,
)

illusion_hit_216052 = _custom(
    SPELL_ILLUSION_HIT, 'Nightmare', School.SHADOW, 'A nightmare takes the sleeper.',
    f'{_D8}, EM7: a Nightmare Illusion reaches a sleeper (2.5 yd): 60% of the reference row times Hazza\'rah\'s '
    'multiplier, then it fades.',
    icon=_ICON_SLEEP,
)

illusion_rise_216053 = self_visual(
    SPELL_ILLUSION_RISE, 'Nightmare Illusion', EM_ILLUSION_SUMMON,
    f'{_D8}, EM7: an Illusion rises on the ring 35-40 yd out from the brazier (section 7 #17 A; SV 2639). Look only.',
    icon=_ICON_SLEEP,
)

chain_burn_216054 = _bar(
    SPELL_CHAIN_BURN, 'Chain Burn', CHAIN_BURN_CAST_MS, School.SHADOW, 'Burns the mana of three enemies.',
    f'{_D8}, EM8: every 15 s a 2.5 s cast at his tank; interrupt it (InterruptFlags 15, PreventionType silence: the '
    'bots\' kick list). Shadow, a school none of the must-land casts uses (rule 20: the cone\'s bar is Nature and not '
    'interruptible). When it finishes, spell_zg_edge_chain_burn burns 10% of the maximum mana of three mana users '
    '(the spec gives no number: STAGE-D8 designer question 3). Stock Chain Burn 24684\'s SV 7309.',
    icon=_ICON_CHAIN_BURN, visual=EM_CHAIN_BURN, interruptible=True,
)
scripted_by(chain_burn_216054, SCRIPT_CHAIN_BURN)

chain_burn_hit_216055 = spell(
    id=SPELL_CHAIN_BURN_HIT, name='Chain Burn', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_DO_NOT_DISPLAY, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_CHAIN_BURN,
    notes=f'{_D8}, EM8: the burn\'s look on each of the three (SV 7309); the mana is taken by the script. Look only.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=EM_CHAIN_BURN, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- EM9 / EM10 / EM11 Renataki ---------------------------------------------------------------------------------------

blades_216056 = resolve_copy(
    SPELL_BLADES_HIT, 'Thousand Blades', School.NORMAL, 'Blades fan out around the target.',
    f'{_D8}, EM9: every 15 s on 1 per 3 players, a 2 s warning, a registry Spread of 5 yd (tag 358): 30% (heroic 40%) '
    'of the reference row times Renataki\'s multiplier to everyone else within 5 yd of a target (the target\'s own '
    'blade is 216069). The look is the fan of knives, SV 90376: never Thousand Blades 24649\'s SV 7305 (a thrown '
    'wrench, VR flag 5).',
    icon=_ICON_BLADES, visual=EM_BLADES,
)

vanish_216057 = self_visual(
    SPELL_VANISH, 'Vanish', EM_VANISH,
    f'{_D8}, EM10: Renataki vanishes for 3 s before his Ambush (SV 255); the script hides him (not selectable, no '
    'swing). Look only.',
    icon=_ICON_VANISH,
)

ambush_216058 = resolve_copy(
    SPELL_AMBUSH_HIT, 'Ambush', School.NORMAL, 'Renataki strikes from the shadows.',
    f'{_D8}, EM10: every 20 s he vanishes and a random player (not his tank) is marked: a registry RunOut of 8 yd '
    '(tag 359): 3 s later he lands on them, 50% (heroic 70%) times his multiplier to everyone else within 8 yd (the '
    'mark\'s own is 216070). Stock Ambush 24337\'s SV 155.',
    icon=_ICON_AMBUSH, visual=EM_AMBUSH,
)

gouge_216059 = _debuff(
    SPELL_GOUGE, 'Gouge', AuraType.MOD_STUN, GOUGE_MS, 'Incapacitates the target.', 'Incapacitated.',
    f'{_D8}, EM11: as he lands, 2 s on the tank he had (rule 15: 2 s at most); the other tank takes him (the event '
    'taunt swap; heroic: the two tanks trade champions). Knockout mechanic, no dispel. Stock Gouge 24698\'s SV 256 '
    '(its 4 s and 8 yd cut).',
    icon=_ICON_GOUGE, mechanic=_MECHANIC_KNOCKOUT, visual=EM_GOUGE,
)

# --- EM12 / EM13 / EM14 Wushoolay -------------------------------------------------------------------------------------

cloud_tick_216060 = resolve_copy(
    SPELL_CLOUD_TICK, 'Lightning Cloud', School.NATURE, 'Lightning lashes everyone under the cloud.',
    f'{_D8}, EM12: one registry ZoneSet holds every cloud (tag 361): every 15 s 1 per 5 players\' spots, a 2 s '
    'warning, 8 yd for 30 s: each second 20% (heroic 30%) of the reference row, the tank row on the tank. Its percent '
    'is fixed for the fight (Madness does not reach it: STAGE-D8 designer question 6).',
    icon=_ICON_CLOUD,
)

cloud_look_216061 = spell(
    id=SPELL_CLOUD_LOOK, name='Lightning Cloud', school=School.NATURE,
    attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=CLOUD_LIFE_MS,
    effects=[Effect(type=EffectType.PERSISTENT_AREA_AURA, base_points=0, implicit_target_a=_TARGET_DEST_CASTER,
                    implicit_target_b=_TARGET_DEST_DYNOBJ_ALLY, apply_aura=AuraType.DUMMY,
                    radius_yards=CLOUD_RADIUS_YD)],
    spell_icon_id=_ICON_CLOUD,
    notes=f'{_D8}, EM12: the cloud\'s look, cast by its stalker (301477) as the cloud lands: effect 27 at its own 8 yd '
          'radius with stock Lightning Cloud 24683\'s SV 986 (LightningStorm_Cloud_State and its ground procedure, '
          'which draw for a dynamic object only, VR "EM12"), 30 s. A DUMMY aura that reaches nobody (the Baron\'s rot '
          'look\'s shape); the damage is the registry\'s.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=EM_CLOUD, AttributesEx4=ATTR4_NO_CAST_LOG),
)

forked_bar_216062 = _bar(
    SPELL_FORKED_BAR, 'Forked Lightning', FORKED_CAST_MS, School.NATURE, 'Gathers forked lightning.',
    f'{_D8}, EM13: every 12 s the 2 s bar at a random player (she faces them while it runs); not interruptible '
    '(the cone is the registry\'s and lands whatever happens to the bar). Stock Forked Lightning 24682\'s SV 944.',
    icon=_ICON_LIGHTNING, visual=EM_FORKED, interruptible=False,
)

forked_hit_216063 = resolve_copy(
    SPELL_FORKED_HIT, 'Forked Lightning', School.NATURE, 'Lightning forks out in a cone.',
    f'{_D8}, EM13: the registry cone (tag 362), 40 yd, 60 degrees (the width is not in the spec: STAGE-D8 designer '
    'question 4): 50% (heroic 70%) times her multiplier. SV 944.',
    icon=_ICON_LIGHTNING, visual=EM_FORKED,
)

chain_hit_216064 = _custom(
    SPELL_CHAIN_HIT, 'Chain Lightning', School.NATURE, 'Lightning leaps through the raid.',
    f'{_D8}, EM14: every 10 s everyone fighting takes 15% (heroic 20%) of the reference row times her multiplier: her '
    'steady raid damage. Stock Chain Lightning 24680\'s SV 36.',
    icon=_ICON_LIGHTNING, visual=EM_CHAIN,
)

# --- EM15 / EM16 / EM17 -----------------------------------------------------------------------------------------------

shared_216065 = _self_aura(
    SPELL_SHARED_MADNESS, 'Shared Madness', AuraType.MOD_DAMAGE_PERCENT_DONE, SHARED_PCT,
    'Two champions near each other deal more damage.', 'Damage done increased by $s1%.',
    f'{_D8}, EM15 (heroic): on a champion while another stands within 15 yd (the script, each second): +50% damage '
    'done. The script applies the same factor to its percent hits (they ignore caster modifiers). No look yet: VR\'s '
    'pick SV 870 has no _visuals.py constant (STAGE-D8 shared-file request).',
    icon=_ICON_FRENZY,
)

madness_216066 = _self_aura(
    SPELL_MADNESS, 'Madness', AuraType.MOD_DAMAGE_PERCENT_DONE, MADNESS_PCT,
    'Each fallen champion maddens the rest.', 'Damage done increased by $s1%.',
    f'{_D8}, EM16 (heroic): each death gives every survivor a stack: +20% damage done a stack, no cap in the spec; '
    'four bodies make 3 the ceiling (rule 26). The script applies the same factor to its percent hits.',
    icon=_ICON_FRENZY, stacks=MADNESS_MAX_STACKS,
)

iron_blood_216067 = _self_aura(
    SPELL_IRON_BLOOD, 'Iron Blood', AuraType.MOD_DAMAGE_PERCENT_TAKEN, -IRON_BLOOD_PCT,
    'Gri\'lek\'s iron blood hardens the survivors.', 'Damage taken reduced by 25%.',
    f'{_D8}, EM16 (heroic): Gri\'lek\'s legacy: once he falls every survivor takes 25% less damage (and casts Ground '
    'Tremor, the script).',
    icon=_ICON_AVATAR,
)

hard_enrage_216068 = _self_aura(
    SPELL_HARD_ENRAGE, 'The Madness Complete', AuraType.MOD_DAMAGE_PERCENT_DONE, ENRAGE_PCT,
    'The madness is complete.', 'Damage done increased by $s1%.',
    f'{_D8}, EM17: the hard enrage at 6:45 (the end of the ninth form), on every living champion, with the emote '
    '(group 4): +300% damage done; the script raises its percent hits by the same factor.',
    icon=_ICON_FRENZY,
)

# --- the targets' own hits (a Spread and a RunOut hit only the others inside) -----------------------------------------

blades_strike_216069 = _custom(
    SPELL_BLADES_STRIKE, 'Thousand Blades', School.NORMAL, 'A blade finds its mark.',
    f'{_D8}, EM9: the blade on its own target as the Spread lands (the registry hits the others within 5 yd): 30% '
    '(heroic 40%) times Renataki\'s multiplier. SV 90376 (the fan of knives).',
    icon=_ICON_BLADES, visual=EM_BLADES,
)

ambush_strike_216070 = _custom(
    SPELL_AMBUSH_STRIKE, 'Ambush', School.NORMAL, 'Renataki lands on the mark.',
    f'{_D8}, EM10: the mark itself as he lands (the registry RunOut hits the others within 8 yd): 50% (heroic 70%) '
    'times his multiplier. SV 155.',
    icon=_ICON_AMBUSH, visual=EM_AMBUSH,
)
