"""
Zul'Gurub build WP-D6: Bloodlord Mandokir (11382), "Ding!", the boss who levels (.agents/plans/zul-gurub-build/
zul-gurub-build.HANDOFF.md s3.7.6, s3.5 rules 1-40, s7 #19 A, #25 A as amended by KT-R, Df-13, Df-18; build spec
docs/dungeons/zul-gurub-rework.md "## Bloodlord Mandokir", MK1-MK14). WP-D6 owns this file: its spells are
kSpellsMandokir 215900-215969 of modules/mod-dungeon-bosses src/ZulGurub/ZulGurubRework.h (MandokirLogic.h names the
same ids at the same offsets and holds every number; lib/test_zul_gurub_mandokir.py pins both sides), its creatures
301457-301458. His texts are the D6 rev (data/sql/updates/pending_db_world/rev_mandokir_zul_gurub.sql).

Wave 2 (s3.2.5): the stock rows are rebound only once BIND_WAVE_2 flips (W2-SETUP, with kWave2Bound): Mandokir 11382
to boss_mandokir_rework (S0's boss_columns) and Ohgan 14988 to npc_zg_mandokir_ohgan. Until then the stock scripts
run. The Vilebranch Speaker 11391 and the Chained Spirit 15117 keep their stock scripts (npc_vilebranch_speaker sets
the slot SPECIAL; npc_chained_spirit stands still unless the stock boss sends it, so the rework moves it itself).
The new spells and creatures below are declared on both sides of the switch (new ids nobody else uses).

- 11382 Bloodlord Mandokir: health from the raid frame (per player x the held count); immunities stock (Df-12).
- 14988 Ohgan: stock template (level 60 boss rank, DamageModifier 13.6); health set by the boss (30,000 a player);
  no heroic template (the script sets health; his damage grows with the level aura, s7 STAGE-DT-RH Q2: the D4
  precedent closed it).
- 301457 Evil Spirit (H): a helper the players never target, wandering the spirit run's corridor.
- 301458 Vilebranch Tribute (H): 25,000 flat (set by script), runs to him; never attacks.

Spells. His percent hits are spell_zg_mandokir_hit (the boss's level-grown percent of the reference row, the tank row
on his tank); registry hits are copies of the mod-boss-mechanics resolve spell; the bleed is the kit's
spell_dungeon_refflat_periodic. Every damage spell ignores the caster's modifiers and cannot be redirected or
reflected (rule 2); the Physical ones ignore armor. Kept stock spells (rule 22): Mortal Strike 16856, Sunder Armor
24317, Thrash 3391, Summon Player 25104; Frenzy 24318 is copied (20 s, not 90). The ghost state is an aura of its own:
pacified, silenced, unattackable; its look is KT-R SpiritForm's SetDisplayId(16031), never shapeshift form 32 (whose
auto-cast 27795 carries aura 176 and kills when removed: STAGE-KT-R section 6).

  215900  Level Up              MK1 +10% damage done a stack (normal; his and Ohgan's levels gained)
  215901  Level Up              MK1 +15% a stack (heroic)
  215902  Level Up              MK1 +10% size a stack, at most 10 (hidden)
  215903  Ding!                 MK2 the level-up burst on him (SV 7265)
  215904  Ding!                 MK2 20% (grown) to everyone fighting
  215905  Warlord's Shout       MK9 the shout on him (SV 246)
  215906  Warlord's Shout       MK9 15% (H 20%), grown, to everyone fighting
  215907  Threatening Gaze      MK5 the 2 s bar
  215908  Threatening Gaze      MK5 the watched player's eyes (SV 7266), 9 s
  215909  Guillotine            MK5 80% (grown) on a watched player who acted (heroic: a kill by script)
  215910  Whirlwind             MK6 the 1.5 s bar
  215911  Whirlwind             MK6 the spin on him (SV 8377) and his root, 4 s
  215912  Whirlwind             MK6 the circle's tick: resolve copy, Physical
  215913  Charge                MK7 the lane: resolve copy, Physical
  215914  Charge                MK7 the charge on him (SV 3783)
  215915  Knocked Down          MK7 the lane's 2 s stun (rider)
  215916  Execute               MK8 the mark (SV 3239)
  215917  Execute               MK8 the killing leap's look (SV 250); the kill is the script's
  215918  Full Strength         MK3 level 8 (normal): +300% damage done (SV 870)
  215919  Frenzy                MK11 Ohgan died: a 20 s copy of Frenzy 24318
  215920  Raptor's Leap         MK12 resolve copy, Physical
  215921  Bloodseeker           MK12 (H) the bleed: 3% a second for 6 s
  215922  Raptor's Leap         MK12 Ohgan's leap look (SV 29)
  215923  Spirit of the Fallen  MK14 (H) the ghost state
  215924  Chilled by the Dead   MK14 (H) an evil spirit's touch: a 3 s stun
  215925  Revive                MK4 the spirit's look on the raised (SV 41)
  215926  Chained Spirit        MK4 the spent spirit's puff (SV 4490)
  215927  Beheaded              MK13 (H) a Tribute beheaded (SV 250)
  215928  Evil Spirit           MK14 (H) the evil spirits' red ghost aura (SV 90901)
  215929-215969 spare.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR0_DO_NOT_DISPLAY, ATTR0_NO_ACTIVE_DEFENSE, ATTR2_CANT_CRIT, \
    ATTR2_IGNORE_LINE_OF_SIGHT, ATTR3_NOT_A_PROC, self_visual
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, custom_attr, scripted_by, \
    spell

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
    FACTION_GURUBASHI,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    boss_columns,
    cast_bar,
    kit_creature,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    DISPLAY_EVIL_SPIRIT,
    DISPLAY_GHOST_FORM,
    DISPLAY_TRIBUTE,
    MK_BLEED,
    MK_CHARGE,
    MK_ENRAGE,
    MK_EXECUTE_MARK,
    MK_GAZE,
    MK_GHOST_AURA,
    MK_GUILLOTINE,
    MK_LEAP,
    MK_LEVEL_UP,
    MK_REVIVE,
    MK_SHOUT,
    MK_SPIRIT_SPENT,
    MK_WHIRLWIND,
)

_D6 = "Zul'Gurub WP-D6 (Mandokir)"

# --- ids (MandokirLogic.h Spells and Creatures: the same names at the same offsets; the test pins them) ---------------

SPELL_LEVEL = 215900
SPELL_LEVEL_HEROIC = 215901
SPELL_LEVEL_SIZE = 215902
SPELL_DING = 215903
SPELL_DING_HIT = 215904
SPELL_SHOUT = 215905
SPELL_SHOUT_HIT = 215906
SPELL_GAZE_CAST = 215907
SPELL_GAZE = 215908
SPELL_GUILLOTINE = 215909
SPELL_WHIRLWIND_WINDUP = 215910
SPELL_WHIRLWIND_SPIN = 215911
SPELL_WHIRLWIND_HIT = 215912
SPELL_CHARGE_HIT = 215913
SPELL_CHARGE_LOOK = 215914
SPELL_KNOCKDOWN = 215915
SPELL_EXECUTE_MARK = 215916
SPELL_EXECUTE = 215917
SPELL_ENRAGE = 215918
SPELL_FRENZY = 215919
SPELL_LEAP_HIT = 215920
SPELL_LEAP_BLEED = 215921
SPELL_LEAP_LOOK = 215922
SPELL_GHOST = 215923
SPELL_GHOST_STUN = 215924
SPELL_REVIVE_LOOK = 215925
SPELL_SPIRIT_SPENT = 215926
SPELL_BEHEAD = 215927
SPELL_EVIL_SPIRIT_LOOK = 215928

MANDOKIR = 11382
OHGAN = 14988
NPC_EVIL_SPIRIT = 301457
NPC_TRIBUTE = 301458
SCRIPT_BOSS = 'boss_mandokir_rework'
SCRIPT_OHGAN = 'npc_zg_mandokir_ohgan'
SCRIPT_TRIBUTE = 'npc_zg_mandokir_tribute'
SCRIPT_HIT = 'spell_zg_mandokir_hit'

# The ghost's look (KT-R SpiritForm::displayId; MandokirLogic.h kGhostDisplay): the Spirit of Redemption model.
GHOST_DISPLAY = DISPLAY_GHOST_FORM

# --- numbers (MandokirLogic.h Tune: the test pins each pair) ----------------------------------------------------------

LEVEL_DAMAGE_PCT = 10               # a stack, normal
LEVEL_DAMAGE_PCT_HEROIC = 15        # a stack, heroic
LEVEL_SIZE_PCT = 10                 # a stack
LEVEL_MAX_STACKS = 255              # rule 31: the client's stack counter
SIZE_MAX_STACKS = 10                # +100% (rule 26)
GAZE_CAST_MS = 2000
GAZE_AURA_MS = 9000                 # the 2 s cast, 1 s grace and the 6 s watch
WHIRLWIND_WINDUP_MS = 1500
WHIRLWIND_SPIN_MS = 4000
KNOCKDOWN_MS = 2000
EXECUTE_MARK_MS = 5000              # the 4 s mark + 1 (rule 31: the script takes it off at the check)
ENRAGE_PCT = 300
FRENZY_MS = 20000
FRENZY_DAMAGE_PCT = 50              # stock 24318's
FRENZY_HASTE_PCT = 65
FRENZY_SCALE_PCT = 15
BLEED_TICK_HUNDREDTHS = 300         # 3% a second
BLEED_TICK_MS = 1000
BLEED_MS = 6000
GHOST_STUN_MS = 3000
TRIBUTE_HEALTH = 25000              # set by script; the template's modifier only seeds it

# --- engine values (SharedDefines.h, SpellAuraDefines.h, SpellInfo.h) -------------------------------------------------

_TARGET_UNIT_TARGET_ENEMY = 6
_DEFENSE_MAGIC = 1
_SCHOOL_MASK_ALL = 127
_MECHANIC_STUN = 12
_MECHANIC_BLEED = 15
_AURA_MOD_PACIFY_SILENCE = 60       # SPELL_AURA_MOD_PACIFY_SILENCE (not in lib.dsl's AuraType)
_AURA_MOD_UNATTACKABLE = 93         # SPELL_AURA_MOD_UNATTACKABLE: UNIT_FLAG_NON_ATTACKABLE while it lasts
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # leaving Zul'Gurub drops it
_CU_IGNORE_ARMOR = 0x00008000               # SPELL_ATTR0_CU_IGNORE_ARMOR
_CU_AURA_CANNOT_BE_SAVED = 0x01000000       # SPELL_ATTR0_CU_AURA_CANNOT_BE_SAVED: a ghost never relogs as one
_FLAGS_EXTRA_NO_XP = 0x40
_TYPE_UNDEAD = 6
_TYPE_HUMANOID = 7

# Stock icons (client Spell.dbc, read 2026-12-03).
_ICON_LEVEL_UP = 51                 # Level Up 24312
_ICON_GAZE = 71                     # Threatening Gaze 24314
_ICON_WHIRLWIND = 83                # Whirlwind 13736
_ICON_CHARGE = 457                  # Charge 24408
_ICON_EXECUTE = 243                 # Execute 7160
_ICON_FRENZY = 95                   # Frenzy 24318
_ICON_REVIVE = 121                  # Revive 24341
_ICON_GUILLOTINE = 1477             # Guillotine 24316
_ICON_SHOUT = 456                   # Battle Shout 6673
_ICON_KNOCKDOWN = 314               # Backhand 6253 (a stun)
_ICON_GHOST = 241                   # Spirit of Redemption 27827
_ICON_GHOST_STUN = 252              # Ghost 8326
_ICON_LEAP = 3149                   # Heroic Leap 6544

_SCRIPT_EXCLUDED = (f'{_D6}: the script sets the number from the reference row and his level (each level gained adds '
                    '10% of the level-1 percent, heroic 15%; x4 at normal\'s level 8), not a potency value')
_REFFLAT_EXCLUDED = f'{_D6}: a percent of the reference row (hundredths in the value) through the kit\'s refflat script'
_REFFLAT_PERIODIC = 'spell_dungeon_refflat_periodic'
_MODIFIER_EXCLUDED = f'{_D6}: a flat modifier of his own (a percent of damage, speed or size), not a damage value'

# --- the creatures ----------------------------------------------------------------------------------------------------

if BIND_WAVE_2:
    # S0's binding (s3.2.5): the C++ script, SmartAI off; INSTANCE_BIND and the template health stay stock.
    creature_template_columns(MANDOKIR, **boss_columns(SCRIPT_BOSS))
    # Ohgan's AI (rule 17: the assist tank first; Sunder Armor and Thrash on the stock clocks; his death tells the
    # boss). Only the ScriptName: his template stays stock.
    creature_template_columns(OHGAN, ScriptName=SCRIPT_OHGAN)

evil_spirit_301457 = creature_template(
    NPC_EVIL_SPIRIT, 'Evil Spirit',
    **{**KIT_HELPER, 'type': _TYPE_UNDEAD, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1,
       'speed_walk': 1.0, 'speed_run': 1.14286},
)
creature_model(NPC_EVIL_SPIRIT, display_id=DISPLAY_EVIL_SPIRIT)

tribute_301458 = creature_template(
    NPC_TRIBUTE, 'Vilebranch Tribute',
    **kit_creature(faction=FACTION_GURUBASHI, type=_TYPE_HUMANOID, minlevel=60, maxlevel=60, rank=0, unit_class=1,
                   HealthModifier=1.0, DamageModifier=0.0, speed_walk=1.0, speed_run=1.0,
                   flags_extra=_FLAGS_EXTRA_NO_XP, lootid=0, ScriptName=SCRIPT_TRIBUTE),
)
creature_model(NPC_TRIBUTE, display_id=DISPLAY_TRIBUTE)


# --- builders ---------------------------------------------------------------------------------------------------------

def _hit_raw(desc: str, **more) -> dict:
    """His hits' attribute set (rule 2): no active defense, never redirected or reflected, no threat, ignores LoS,
    cannot crit, always hits, ignores caster modifiers, instant, not interruptible."""
    return kit_raw(
        desc, instant=True, Attributes=ATTR0_NO_ACTIVE_DEFENSE,
        AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION | ATTR1_NO_THREAT,
        AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT,
        AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
        AttributesEx4=ATTR4_NO_CAST_LOG, DefenseType=_DEFENSE_MAGIC, InterruptFlags=0, PreventionType=0, **more,
    )


def _percent_hit(spell_id: int, name: str, desc: str, notes: str, *, icon: int, visual: int = 0):
    """A Physical hit of his on one unit (SCHOOL_DAMAGE), the damage set at launch by spell_zg_mandokir_hit; ignores
    armor."""
    raw = _hit_raw(desc)
    if visual:
        raw['SpellVisualID_1'] = visual
    s = spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=200.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY,
                        potency_excluded=_SCRIPT_EXCLUDED)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )
    scripted_by(s, SCRIPT_HIT)
    custom_attr(s, _CU_IGNORE_ARMOR)
    return s


def _resolve(spell_id: int, name: str, desc: str, notes: str, *, icon: int):
    """A registry hit of his (a copy of the mod-boss-mechanics resolve spell, Physical): the registry sets the grown
    percent per target; ignores armor."""
    s = resolve_copy(spell_id, name, School.NORMAL, desc, notes, icon=icon)
    custom_attr(s, _CU_IGNORE_ARMOR)
    return s


def _on_target(spell_id: int, name: str, visual: int, notes: str, *, icon: int):
    """A look he (or a spirit) casts on one unit: an instant DUMMY (no handler) with a visual. Positive, no threat."""
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0,
        attributes=ATTR0_NO_IMMUNITIES | ATTR0_DO_NOT_DISPLAY, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=200.0, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _debuff(spell_id: int, name: str, desc: str, aura_desc: str, notes: str, *, icon: int, duration_ms: int,
            effects: list, visual: int = 0, mechanic: int = 0, school: School = School.NORMAL):
    """A debuff he puts on a player (AddAura or a rider): TARGET_UNIT_TARGET_ANY effects, no dispel, NO_IMMUNITIES
    (a mark must land through Divine Shield), leaving Zul'Gurub drops it."""
    raw = {'AttributesEx': ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
           'AttributesEx2': ATTR2_IGNORE_LINE_OF_SIGHT, 'AttributesEx3': ATTR3_IGNORE_CASTER_MODIFIERS,
           'AttributesEx4': ATTR4_NO_CAST_LOG, 'AuraInterruptFlags': _AURA_INTERRUPT_CHANGE_MAP}
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=mechanic,
        attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=200.0, duration_ms=duration_ms,
        effects=effects, spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, aura_desc, instant=True, **raw),
    )


def _self_buff(spell_id: int, name: str, desc: str, aura_desc: str, notes: str, *, icon: int, duration_ms: int,
               effects: list, visual: int = 0, stacks: int = 0, hidden: bool = False):
    """An aura he (or Ohgan) wears, put on by the script (AddAura / a triggered self cast): no dispel type, so Purge
    and Tranquilizing Shot cannot take it; NO_IMMUNITIES."""
    raw = {'AttributesEx': ATTR1_NO_THREAT, 'AttributesEx4': ATTR4_NO_CAST_LOG}
    if visual:
        raw['SpellVisualID_1'] = visual
    if stacks:
        raw['CumulativeAura'] = stacks
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0,
        attributes=ATTR0_NO_IMMUNITIES | (ATTR0_DO_NOT_DISPLAY if hidden else 0), cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=duration_ms,
        effects=effects, spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, aura_desc, instant=True, **raw),
    )


def _self_aura(aura: int, value: int, misc_value: int = 0) -> Effect:
    """An aura effect on the caster showing exactly `value` (BasePoints value - 1 + DieSides 1; 0: no value)."""
    if not value:
        return Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=0, die_sides=0,
                      misc_value=misc_value, implicit_target_a=TARGET_UNIT_CASTER)
    return Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=value - 1, die_sides=1,
                  misc_value=misc_value, implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_MODIFIER_EXCLUDED)


def _target_aura(aura: int, mechanic: int = 0) -> Effect:
    """A valueless aura effect on the target (a mark, a stun)."""
    return Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=0, die_sides=0, mechanic=mechanic,
                  implicit_target_a=TARGET_UNIT_TARGET_ANY)


# --- MK1 the levels ---------------------------------------------------------------------------------------------------

level_215900 = _self_buff(
    SPELL_LEVEL, 'Level Up', 'Mandokir grows stronger.', 'Damage done increased by $s1%.',
    f'{_D6}, MK1: one stack a level gained (normal), on him and on Ohgan (MK11): +10% damage done a stack (his melee '
    'and '
    'the stock weapon hits; his percent spells ignore caster modifiers and grow by script). Stacks set by the script '
    'and reasserted each second (rule 31), up to 255. A copy of Level Up 24312 without its size (the size is 215902).',
    icon=_ICON_LEVEL_UP, duration_ms=-1, stacks=LEVEL_MAX_STACKS,
    effects=[_self_aura(AuraType.MOD_DAMAGE_PERCENT_DONE, LEVEL_DAMAGE_PCT, _SCHOOL_MASK_ALL)],
)

level_heroic_215901 = _self_buff(
    SPELL_LEVEL_HEROIC, 'Level Up', 'Mandokir grows stronger.', 'Damage done increased by $s1%.',
    f'{_D6}, MK1 (heroic): as 215900 with +15% damage done a stack (Heroic: "15% damage a level"). No top level on '
    'heroic.',
    icon=_ICON_LEVEL_UP, duration_ms=-1, stacks=LEVEL_MAX_STACKS,
    effects=[_self_aura(AuraType.MOD_DAMAGE_PERCENT_DONE, LEVEL_DAMAGE_PCT_HEROIC, _SCHOOL_MASK_ALL)],
)

level_size_215902 = _self_buff(
    SPELL_LEVEL_SIZE, 'Level Up', '', '',
    f'{_D6}, MK1: "each level is 10% more damage and size": +10% scale a stack, the stacks capped at 10 (+100%, rule '
    '26; '
    'the spec sets no cap: STAGE-D6 designer question). Hidden; him only.',
    icon=_ICON_LEVEL_UP, duration_ms=-1, stacks=SIZE_MAX_STACKS, hidden=True,
    effects=[_self_aura(AuraType.MOD_SCALE, LEVEL_SIZE_PCT)],
)

ding_215903 = self_visual(
    SPELL_DING, 'Ding!', MK_LEVEL_UP,
    f'{_D6}, MK2: the level-up burst on him at every level (Level Up 24312\'s SV 7265, the client\'s own level-up '
    'model). Look only.',
    icon=_ICON_LEVEL_UP,
)

ding_hit_215904 = _percent_hit(
    SPELL_DING_HIT, 'Ding!', 'Mandokir levels up.',
    f'{_D6}, MK2: every level up, to everyone fighting (alive, on the plaza, not a ghost): 20% of the reference row, '
    'grown by his levels (10% of it a level gained, heroic 15%; x4 at normal\'s level 8).',
    icon=_ICON_LEVEL_UP,
)

shout_215905 = self_visual(
    SPELL_SHOUT, "Warlord's Shout", MK_SHOUT,
    f'{_D6}, MK9: the shout on him every 20 s (Battle Shout\'s SV 246). Look only.',
    icon=_ICON_SHOUT,
)

shout_hit_215906 = _percent_hit(
    SPELL_SHOUT_HIT, "Warlord's Shout", "Mandokir's shout batters the raid.",
    f'{_D6}, MK9: every 20 s (offset 12: 3 s after each watch ends), to everyone fighting: 15% (heroic 20%) of the '
    'reference row, grown by his levels (16.5% at level 2, 21% at level 5; heroic 32% at level 5, 35% at level 6).',
    icon=_ICON_SHOUT,
)

# --- MK5 Threatening Gaze ---------------------------------------------------------------------------------------------

gaze_cast_215907 = cast_bar(
    SPELL_GAZE_CAST, 'Threatening Gaze', GAZE_CAST_MS, 'Mandokir fixes his eye on someone.',
    f'{_D6}, MK5: the 2 s bar every 20 s while the watched carry 215908 (stock yell group 2\'s line as group 8, the '
    'unused group 3 line whispered to each as group 9). Not interruptible (InterruptFlags 0, cast with the flag that '
    'skips the school lockout).',
    icon=_ICON_GAZE,
)

gaze_215908 = _debuff(
    SPELL_GAZE, 'Threatening Gaze', 'Mandokir is watching you.',
    'Mandokir is watching you. Do not attack, cast or taunt: move only.',
    f'{_D6}, MK5: on 1 per 10 players (heroic 1 per 5 from level 6), tanks included, for the 2 s cast, the 1 s grace '
    'and the 6 s watch. A cast, a swing or a taunt in the 6 s takes the Guillotine (215909; heroic: a kill) and pays '
    'him 5 experience (heroic 25). Bots: BM\'s Quiet (NoAttack, AllowMove, tag 314) and the event taunt swap when a '
    'tank is watched. Stock 24314\'s eyes (SV 7266). No dispel.',
    icon=_ICON_GAZE, duration_ms=GAZE_AURA_MS, visual=MK_GAZE, effects=[_target_aura(AuraType.DUMMY)],
)

guillotine_215909 = _percent_hit(
    SPELL_GUILLOTINE, 'Guillotine', 'Mandokir leaps on the one who moved against him.',
    f'{_D6}, MK5 (normal): he leaps to a watched player who acted and hits for 80% of the reference row, grown by his '
    'levels. Heroic: the leap kills (Unit::DealDamage of the player\'s health with 215917\'s look, so the spirit run '
    'catches it). Stock Guillotine 24316\'s SV 250.',
    icon=_ICON_GUILLOTINE, visual=MK_GUILLOTINE,
)

# --- MK6 Whirlwind ----------------------------------------------------------------------------------------------------

whirlwind_windup_215910 = cast_bar(
    SPELL_WHIRLWIND_WINDUP, 'Whirlwind', WHIRLWIND_WINDUP_MS, 'Mandokir readies a whirlwind.',
    f'{_D6}, MK6 (level 2): the 1.5 s bar every 25 s (and where a Charge lands from level 5); the registry\'s 8 yd '
    'circle on him (tag 315, landing 325) shows meanwhile. Not interruptible.',
    icon=_ICON_WHIRLWIND,
)

whirlwind_spin_215911 = _self_buff(
    SPELL_WHIRLWIND_SPIN, 'Whirlwind', 'Mandokir spins.', 'Spinning. Cannot move.',
    f'{_D6}, MK6: the 4 s spin on him (stock Whirlwind 13736\'s SV 8377) and a root so he spins in place (melee step '
    'out; the registry circle deals the 30% a second). NO_IMMUNITIES (his root immunity must not refuse his own '
    'spin, RB-5).',
    icon=_ICON_WHIRLWIND, duration_ms=WHIRLWIND_SPIN_MS, visual=MK_WHIRLWIND,
    effects=[_self_aura(AuraType.DUMMY, 0), _self_aura(AuraType.MOD_ROOT, 0)],
)

whirlwind_hit_215912 = _resolve(
    SPELL_WHIRLWIND_HIT, 'Whirlwind', 'Mandokir\'s whirlwind cuts everyone near him.',
    f'{_D6}, MK6: the 8 yd circle on him, 4 ticks a second apart after the 1.5 s windup: 30% of the reference row a '
    'tick (the tank row on the tank), grown by his levels; each player hit pays him once per Whirlwind. A copy of the '
    'resolve spell (Physical), ignores armor.',
    icon=_ICON_WHIRLWIND,
)

# --- MK7 Charge -------------------------------------------------------------------------------------------------------

charge_hit_215913 = _resolve(
    SPELL_CHARGE_HIT, 'Charge', 'Mandokir charges through everyone in his path.',
    f'{_D6}, MK7 (level 3): the 6 yd lane from him to the farthest player (heroic: the two farthest from level 7, the '
    'second from where the first landed), 1.5 s, then 50% of the reference row, grown, and the knockdown (215915); the '
    'farthest bot aims it off the raid (BM AimOff, tag 316). A copy of the resolve spell (Physical), ignores armor.',
    icon=_ICON_CHARGE,
)

charge_look_215914 = self_visual(
    SPELL_CHARGE_LOOK, 'Charge', MK_CHARGE,
    f'{_D6}, MK7: the charge on him as he runs the lane (stock Charge 24408\'s SV 3783). Look only.',
    icon=_ICON_CHARGE,
)

knockdown_215915 = _debuff(
    SPELL_KNOCKDOWN, 'Knocked Down', 'Knocked down by the charge.', 'Knocked down.',
    f'{_D6}, MK7: the lane\'s rider: a 2 s stun on everyone the Charge hits (no fear, no threat wipe: rulings 15 '
    'and 16).',
    icon=_ICON_KNOCKDOWN, duration_ms=KNOCKDOWN_MS, mechanic=_MECHANIC_STUN,
    effects=[_target_aura(AuraType.MOD_STUN, _MECHANIC_STUN)],
)

# --- MK8 Execute ------------------------------------------------------------------------------------------------------

execute_mark_215916 = _debuff(
    SPELL_EXECUTE_MARK, 'Execute', 'Marked for execution.',
    'Marked. Above half health in 4 sec, or Mandokir executes you.',
    f'{_D6}, MK8 (level 4): every 30 s (offset 15) on the player with the least health (heroic: 1 per 10 from level '
    '8); 4 s later, below 50%, he leaps and kills them (215917). Bots: the healers\' priority (HealUntilEntry 95%). '
    'Lasts 5 s (rule 31: the script takes it off at the check). SV 3239. No dispel.',
    icon=_ICON_EXECUTE, duration_ms=EXECUTE_MARK_MS, visual=MK_EXECUTE_MARK, effects=[_target_aura(AuraType.DUMMY)],
)

execute_215917 = _on_target(
    SPELL_EXECUTE, 'Execute', MK_GUILLOTINE,
    f'{_D6}, MK8 and heroic MK5: the killing leap\'s look on the player (stock Execute 7160\'s SV 250). The kill is '
    'the '
    'script\'s Unit::DealDamage of the player\'s health (so heroic\'s spirit run catches it); a player immune to '
    'physical damage lives.',
    icon=_ICON_EXECUTE,
)

# --- MK3 and MK11 his enrages -----------------------------------------------------------------------------------------

enrage_215918 = _self_buff(
    SPELL_ENRAGE, 'Full Strength', 'Mandokir has reached his full strength.', 'Damage done increased by $s1%.',
    f'{_D6}, MK3 (normal): level 8, the hard enrage (7:00 by time alone), with the emote (group 15) and "Ding! ... '
    'Your '
    'deaths feed my strength!": +300% damage done (his melee; his percents x4 by script). SV 870.',
    icon=_ICON_FRENZY, duration_ms=-1, visual=MK_ENRAGE,
    effects=[_self_aura(AuraType.MOD_DAMAGE_PERCENT_DONE, ENRAGE_PCT, _SCHOOL_MASK_ALL)],
)

frenzy_215919 = _self_buff(
    SPELL_FRENZY, 'Frenzy', 'Mandokir is enraged by the loss of his raptor.',
    'Damage done increased by $s1%. Attack speed increased by $s2%.',
    f'{_D6}, MK11: when Ohgan dies (stock emote, group 10): a copy of Frenzy 24318 for 20 s (stock 90 s; ruling 113): '
    '+50% damage done, +65% attack speed, +15% size. SV 870.',
    icon=_ICON_FRENZY, duration_ms=FRENZY_MS, visual=MK_ENRAGE,
    effects=[_self_aura(AuraType.MOD_DAMAGE_PERCENT_DONE, FRENZY_DAMAGE_PCT, _SCHOOL_MASK_ALL),
             _self_aura(AuraType.MOD_MELEE_HASTE, FRENZY_HASTE_PCT),
             _self_aura(AuraType.MOD_SCALE, FRENZY_SCALE_PCT)],
)

# --- MK12 Raptor's Leap -----------------------------------------------------------------------------------------------

leap_hit_215920 = _resolve(
    SPELL_LEAP_HIT, "Raptor's Leap", 'Ohgan lands on everyone near the spot.',
    f'{_D6}, MK12: every 20 s (offset 10) Ohgan leaps at a random player\'s spot: a 6 yd circle, 1.5 s, then 40% of '
    'the '
    'reference row, grown by his master\'s levels (tag 321); each player hit pays Mandokir; heroic: the bleed '
    '(215921). A copy of the resolve spell (Physical), ignores armor.',
    icon=_ICON_LEAP,
)

leap_bleed_215921 = spell(
    id=SPELL_LEAP_BLEED, name='Bloodseeker', school=School.NORMAL, dispel=0, mechanic=_MECHANIC_BLEED,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=BLEED_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE,
                    base_points=BLEED_TICK_HUNDREDTHS - 1, die_sides=1, amplitude=BLEED_TICK_MS,
                    mechanic=_MECHANIC_BLEED, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_REFFLAT_EXCLUDED)],
    spell_icon_id=_ICON_LEAP,
    notes=f'{_D6}, MK12 (heroic): "Ohgan the Bloodseeker": the Leap\'s bleed on everyone it hits, 3% of the reference '
          'row a second for 6 s (the D5 Leap\'s bleed; the spec says only "a bleed") through '
          'spell_dungeon_refflat_periodic; a player who dies with it pays Mandokir twice. Not dispellable. SV 802.',
    raw_overrides=kit_raw('Torn by Ohgan.', 'Bleeding for $o1 over $d. Dying with it feeds Mandokir twice.',
                          instant=True, SpellVisualID_1=MK_BLEED, AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION
                          | ATTR1_NO_REFLECTION, AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_IGNORE_CASTER_MODIFIERS,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
scripted_by(leap_bleed_215921, _REFFLAT_PERIODIC)

leap_look_215922 = self_visual(
    SPELL_LEAP_LOOK, "Raptor's Leap", MK_LEAP,
    f'{_D6}, MK12: Ohgan\'s leap (Heroic Leap\'s SV 29) as he jumps at the spot. Look only.',
    icon=_ICON_LEAP,
)

# --- MK14 (H) the spirit run ------------------------------------------------------------------------------------------

ghost_215923 = spell(
    id=SPELL_GHOST, name='Spirit of the Fallen', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=_AURA_MOD_PACIFY_SILENCE, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER),
             Effect(type=EffectType.APPLY_AURA, apply_aura=_AURA_MOD_UNATTACKABLE, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_GHOST,
    notes=f'{_D6}, MK14 (heroic, ruling 112): the ghost state KT-R\'s SpiritForm puts on a player it catches at the '
          'killing blow (the player keeps 1 health, never dead): pacified and silenced (cannot act), unattackable '
          '(cannot be hit by the fight; the kit also zeroes any damage). Its look is the kit\'s SetDisplayId(16031), '
          'the Spirit of Redemption model (s7 #25 A as amended by KT-R): this aura carries neither shapeshift form 32 '
          'nor SPELL_AURA_SPIRIT_OF_REDEMPTION (176), whose removal kills. No duration (the kit removes it at the '
          'raise, the 60 s expiry or the fight\'s end); a debuff so it cannot be cancelled; never saved '
          '(SPELL_ATTR0_CU_AURA_CANNOT_BE_SAVED) and dropped on leaving Zul\'Gurub.',
    raw_overrides=kit_raw('Caught between life and death.',
                          'A ghost. Run to a chained spirit to be raised. You cannot act or be harmed.',
                          instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
custom_attr(ghost_215923, _CU_AURA_CANNOT_BE_SAVED)

ghost_stun_215924 = _debuff(
    SPELL_GHOST_STUN, 'Chilled by the Dead', 'An evil spirit holds you.', 'Stunned.',
    f'{_D6}, MK14 (heroic): a ghost that touches one of the 8 evil spirits (3 yd, the script\'s judge each 250 ms; '
    'once per touch) is stunned for 3 s (ruling 112, the exception to ruling 15). NO_IMMUNITIES.',
    icon=_ICON_GHOST_STUN, duration_ms=GHOST_STUN_MS, mechanic=_MECHANIC_STUN, school=School.SHADOW,
    effects=[_target_aura(AuraType.MOD_STUN, _MECHANIC_STUN)],
)

# --- MK4 the chained spirits ------------------------------------------------------------------------------------------

revive_look_215925 = _on_target(
    SPELL_REVIVE_LOOK, 'Revive', MK_REVIVE,
    f'{_D6}, MK4: the spirit\'s look on the player it raises (stock Revive 24341\'s SV 41). The raise is the '
    'script\'s (normal: ResurrectPlayer at full health 5 s after the death; heroic: the kit\'s raise at the spirit), '
    'not the stock resurrect request.',
    icon=_ICON_REVIVE,
)

spirit_spent_215926 = self_visual(
    SPELL_SPIRIT_SPENT, 'Chained Spirit', MK_SPIRIT_SPENT,
    f'{_D6}, MK4: a spent spirit\'s puff (Ghost_state SV 4490) as it fades, with the raid emote that counts the rest. '
    'Look only.',
    icon=_ICON_REVIVE,
)

# --- MK13 (H) the Tributes --------------------------------------------------------------------------------------------

behead_215927 = _on_target(
    SPELL_BEHEAD, 'Beheaded', MK_GUILLOTINE,
    f'{_D6}, MK13 (heroic): a Tribute that reaches him kneels and is beheaded 1.5 s later (SV 250, the script kills '
    'it) with the emote (group 17); it pays him 20 experience.',
    icon=_ICON_GUILLOTINE,
)

evil_spirit_look_215928 = spell(
    id=SPELL_EVIL_SPIRIT_LOOK, name='Evil Spirit', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES | ATTR0_DO_NOT_DISPLAY, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_GHOST_STUN,
    notes=f'{_D6}, MK14 (heroic): the evil spirits\' red ghost aura (SV 90901, RedGhost_state; VR\'s pick, patch-M) '
          'over their purple ghost model (CDI 11649). Look only, until they despawn.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=MK_GHOST_AURA, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)
