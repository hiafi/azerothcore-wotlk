"""
Zul'Gurub build WP-D10H: Hakkar's hard mode, Aspects (heroic only; .agents/plans/zul-gurub-build/
zul-gurub-build.HANDOFF.md s3.7.10, s3.5 rules 2, 32 and 33, s7 #4 A, #7 A, #22 A, Df-21 to Df-23; build spec
docs/dungeons/zul-gurub-rework.md "## Hakkar", "### Hard mode", HK9-HK18, rulings 9, 12, 13, 139-143). WP-D10H owns this
file: its spells are kSpellsHakkarHardMode 216260-216329 of modules/mod-dungeon-bosses src/ZulGurub/ZulGurubRework.h
(HakkarHardModeLogic.h names the same ids at the same offsets and holds every number;
lib/test_zul_gurub_hakkar_hard_mode.py pins both sides), its creatures 301493-301497 (the top of Hakkar's range,
ZgHakkar::kHardModeCreatureFirst). Its texts (creature_text 14834 groups 14-27) and the ladder chest's template 301426
are the D10H rev (data/sql/updates/pending_db_world/rev_hakkar_hard_mode_zul_gurub.sql). The trigger, the kill slot
and the GM arming are S0's (the instance, `.dbtest zg aspects` and `hardmode hakkar`); the fight is D10's (hakkar.py,
boss_hakkar_rework).

Creatures (health by script, flat, at the pull's test scale; no loot, no XP; the hard mode moves them and casts their
bites, so none swings: DamageModifier 0, bound to npc_zg_hakkar_hm_add):
- 301493 Spawn of Shadra (HK13): Mar'li's Spawn (CDI 15136 at object scale 1, run 8.3 yd/s), latches onto a player.
- 301494 Cocoon of Shadra (HK14): Mar'li's cocoon (CDI 16213 at 0.8 on Vehicle 531, the boss stun immunity set),
  dragged at a walk of 2.5 yd/s; npc_zg_hakkar_cocoon.
- 301495 Dragging Spider (HK14): the Spawn's model at object scale 2, walks before its cocoon.
- 301496 Prowler of Bethekk (HK17): Arlokk's prowler look (CDI 613), comes for the Marks.
- 301497 Hir'eek's Shade (HK10): an unattackable flyer for the second lane (Jeklik's shade look, CDI 90928).

Spells. Percent hits and ticks are the kit's generic spells (spell_dungeon_refflat_damage / _periodic: the percent in
hundredths in the effect's value, the tank row on a tank); the lanes and the burst are copies of the registry's resolve
spell; every damage spell ignores the caster's modifiers and cannot be redirected or reflected (rule 2). Nothing of his
is kickable.

  216260  Deafening Shriek      HK9 the 2 s bar (look; the Quiet window, tag 408, is the bots')
  216261  Deafened              HK9 silenced 6 s: casting when the bar ended
  216262  Wings of the Blood God HK10 a dive lane: 90% (resolve copy, Physical), the tank row on a tank
  216263  Wings of the Blood God HK10 the lane's rider: knocked down 2 s
  216264  Wings of the Blood God HK10 the Charge kit on him and the shade (SV 3783, look)
  216265  Burning Wake          HK10 a lane burns 15 s: 20% a second (resolve copy, Fire)
  216266  Noxious Fumes         HK10 a stack on every player per pool boiled away (a black one three): 1% a second, 10 s
  216267  Venom                 HK11 every 3 s in a pool a stack: 1% every 3 s each, until the drink
  216268  Feeding Spider        HK13 a latched Spawn of Shadra: 20% a second
  216269  Over the Edge         HK14 dragged over the deck's edge: an outright kill (lethal strike)
  216270  Lacerate              HK15 his melee: a stack on his tank, 2% every 3 s each, the whole fight
  216271  Shirvallah's Oath     HK16 an oathbound Son rises at full health (SV 7220, look)
  216272  Mark of Bethekk       HK17 the Hunt's one Mark (red CatMark)
  216273  Mark of Bethekk       HK18 the Gaze's three Marks (blue CatMark): the pool ledger's holders
  216274  Bite                  HK17 a prowler's bite on its Mark: 10%
  216275  Prowler Burst         HK17 a dead prowler bursts 2 s later: 6 yd, 50% (resolve copy, Shadow, SV 7951)
  216276  Bethekk's Gaze        HK18 the Gaze (0-100) as a stack count on him (the meter's mirror)
  216277  Bethekk's Feast       HK18 the Gaze at 100: a Mark dies (an outright kill)
  216278  Fed                   HK18 his +25% damage done a stack, the rest of the fight (10 stacks)
  216279-216329 spare.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_NO_ACTIVE_DEFENSE,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ATTR3_NOT_A_PROC,
    IMMUNITY_BOSS_STUN,
    TARGET_UNIT_TARGET_ENEMY,
    self_visual,
)
from lib.dsl.registry import creature_model, creature_template, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
    ATTR3_ALWAYS_HIT,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    KIT_CREATURE,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    cast_bar,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    COCOON_SCALE,
    DISPLAY_HAKKAR_COCOON,
    DISPLAY_HIREEK_SHADE,
    DISPLAY_PROWLER,
    DISPLAY_SPAWN,
    HK_BURST,
    HK_DIVE,
    HK_FUMES,
    HK_LACERATE,
    HK_OATH,
    HK_SHRIEK,
    HK_VENOM,
    SV_CAT_MARK_BLUE,
    SV_CAT_MARK_RED,
    VEHICLE_COCOON,
)

_D10H = "Zul'Gurub WP-D10H (Hakkar's hard mode, Aspects)"

# --- ids (HakkarHardModeLogic.h Spells and Creatures: the same names at the same offsets; the test pins them) -------

SPELL_SHRIEK_BAR = 216260
SPELL_DEAFENED = 216261
SPELL_DIVE_HIT = 216262
SPELL_DIVE_KNOCKDOWN = 216263
SPELL_DIVE_LOOK = 216264
SPELL_WAKE_BURN = 216265
SPELL_NOXIOUS_FUMES = 216266
SPELL_VENOM = 216267
SPELL_BROOD_BITE = 216268
SPELL_OVER_THE_EDGE = 216269
SPELL_LACERATE = 216270
SPELL_OATH_RISE = 216271
SPELL_MARK_HUNT = 216272
SPELL_MARK_GAZE = 216273
SPELL_PROWLER_BITE = 216274
SPELL_PROWLER_BURST = 216275
SPELL_GAZE_MIRROR = 216276
SPELL_FEAST = 216277
SPELL_FED = 216278

NPC_SPAWN_OF_SHADRA = 301493
NPC_COCOON = 301494
NPC_DRAGGER = 301495
NPC_PROWLER = 301496
NPC_HIREEK_SHADE = 301497
SCRIPT_ADD = 'npc_zg_hakkar_hm_add'
SCRIPT_COCOON = 'npc_zg_hakkar_cocoon'

# The ladder chest (ZulGurubRework.h GO_HAKKAR_LADDER_CHEST; its template is the D10H rev: KT-R's chest contract,
# data1 lootId 0, data3 consumable 1, data15 groupLootRules 1). L-2 fills the two lists the script draws from.
GO_LADDER_CHEST = 301426
LADDER_HEROIC_LIST_REF = 1700958
LADDER_HARD_MODE_LIST_REF = 1700959

# --- numbers (HakkarHardModeLogic.h Tune: the test pins each pair) ----------------------------------------------------

SHRIEK_CAST_MS = 2000
DEAFENED_MS = 6000
KNOCKDOWN_MS = 2000
FUMES_HUNDREDTHS = 100
FUMES_MS = 10000
FUMES_TICK_MS = 1000
FUMES_MAX_STACKS = 20
VENOM_HUNDREDTHS = 100
VENOM_TICK_MS = 3000
VENOM_MAX_STACKS = 20
BROOD_BITE_HUNDREDTHS = 2000
LACERATE_HUNDREDTHS = 200
LACERATE_TICK_MS = 3000
LACERATE_MAX_STACKS = 20
PROWLER_BITE_HUNDREDTHS = 1000
GAZE_MAX = 100
FED_PCT = 25
FED_MAX_STACKS = 10

# Run and walk rates (speed x 7 / 2.5 yd/s): Mar'li's brood and drag (marli.py BROOD_RUN_RATE, DRAG_WALK_RATE).
SPAWN_RUN_RATE = 1.19
DRAG_WALK_RATE = 1.0
SPAWN_SCALE = 1.0                   # MarliLogic.h kSpawnScale (CDI 15136 is x0.2)
DRAGGER_SCALE = 2.0                 # the spider that drags: twice the Spawn

# --- engine values (SharedDefines.h, SpellAuraDefines.h) --------------------------------------------------------------

_EFFECT_INSTAKILL = 1               # SPELL_EFFECT_INSTAKILL (not in lib/dsl's EffectType subset)
_MECHANIC_SILENCE = 9
_MECHANIC_STUN = 12
_MECHANIC_BLEED = 15
_DEFENSE_MAGIC = 1
_SCHOOL_MASK_ALL = 127
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # leaving Zul'Gurub drops it
_FLAGS_EXTRA_NO_XP = 0x40
_TYPE_BEAST = 1
_TYPE_NOT_SPECIFIED = 10

# Stock icons (client Spell.dbc, as the priests' files).
_ICON_SONIC_BURST = 87              # Sonic Burst 23918
_ICON_CHARGE = 457                  # Charge 22911
_ICON_LIQUID_FIRE = 45              # Throw Liquid Fire 23970
_ICON_POISON_CLOUD = 40             # Poison Cloud 23861
_ICON_VENOM_SPIT = 68               # Venom Spit 23862
_ICON_WEB = 272                     # Web Spray 29484, Web Wrap 28622
_ICON_RAVAGE = 108                  # Ravage 24213
_ICON_FRENZY = 95                   # Frenzy 8269
_ICON_MARK = 538                    # Mark of Arlokk 24210
_ICON_SHADOW = 234                  # Shadow Word: Pain 24212

_REFFLAT_DAMAGE = 'spell_dungeon_refflat_damage'
_REFFLAT_PERIODIC = 'spell_dungeon_refflat_periodic'
_LETHAL_STRIKE = 'spell_dungeon_lethal_strike'
_SCRIPT_EXCLUDED = (f'{_D10H}: a percent of the reference row (hundredths in the value) through the kit\'s '
                    'spell_dungeon_refflat_damage / _periodic')
_DONE_EXCLUDED = f'{_D10H}: Fed is a flat +25% damage done a stack, not a damage value'

_RAW_HIT = dict(
    AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION | ATTR1_NO_THREAT,
    AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT,
    AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
    DefenseType=_DEFENSE_MAGIC,
)


# --- the creatures ----------------------------------------------------------------------------------------------------

def _add(entry: int, name: str, display: int, script: str, *, scale: float = 1.0, creature_type: int = _TYPE_BEAST,
         **more) -> dict:
    """A hard mode add: level 60, the Gurubashi faction, health set by the script (flat, at the pull's test scale),
    no swing of its own, no loot, no XP."""
    row = creature_template(
        entry, name, **{**KIT_CREATURE, 'type': creature_type, 'minlevel': 60, 'maxlevel': 60, 'rank': 1,
                        'unit_class': 1, 'HealthModifier': 1.0, 'DamageModifier': 0.0, 'lootid': 0,
                        'detection_range': 0.0, 'flags_extra': _FLAGS_EXTRA_NO_XP, 'ScriptName': script, **more},
    )
    creature_model(entry, display_id=display, scale=scale)
    return row


spawn_of_shadra_301493 = _add(NPC_SPAWN_OF_SHADRA, 'Spawn of Shadra', DISPLAY_SPAWN, SCRIPT_ADD, scale=SPAWN_SCALE,
                              speed_run=SPAWN_RUN_RATE)
cocoon_301494 = _add(NPC_COCOON, 'Cocoon of Shadra', DISPLAY_HAKKAR_COCOON, SCRIPT_COCOON, scale=COCOON_SCALE,
                     creature_type=_TYPE_NOT_SPECIFIED, VehicleId=VEHICLE_COCOON, speed_walk=DRAG_WALK_RATE,
                     CreatureImmunitiesId=IMMUNITY_BOSS_STUN)
dragger_301495 = _add(NPC_DRAGGER, 'Dragging Spider', DISPLAY_SPAWN, SCRIPT_ADD, scale=DRAGGER_SCALE,
                      speed_walk=DRAG_WALK_RATE, speed_run=SPAWN_RUN_RATE)
prowler_301496 = _add(NPC_PROWLER, 'Prowler of Bethekk', DISPLAY_PROWLER, SCRIPT_ADD)

hireek_shade_301497 = creature_template(
    NPC_HIREEK_SHADE, "Hir'eek's Shade",
    **{**KIT_HELPER, 'minlevel': 63, 'maxlevel': 63, 'rank': 0, 'unit_class': 1, 'speed_flight': 2.0,
       'ScriptName': SCRIPT_ADD},
)
creature_model(NPC_HIREEK_SHADE, display_id=DISPLAY_HIREEK_SHADE)


# --- builders ---------------------------------------------------------------------------------------------------------

def _hit(spell_id: int, name: str, school: School, hundredths: int, desc: str, notes: str, *, icon: int,
         visual: int = 0):
    """A percent hit on one player (SCHOOL_DAMAGE), set at launch by spell_dungeon_refflat_damage (the tank row on the
    tank)."""
    raw = kit_raw(desc, instant=True, **_RAW_HIT)
    if visual:
        raw['SpellVisualID_1'] = visual
    s = spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, attributes=ATTR0_NO_ACTIVE_DEFENSE,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=hundredths - 1, die_sides=1,
                        implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXCLUDED)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )
    scripted_by(s, _REFFLAT_DAMAGE)
    return s


def _stacking_tick(spell_id: int, name: str, school: School, hundredths: int, tick_ms: int, duration_ms: int,
                   stacks: int, desc: str, aura_desc: str, notes: str, *, icon: int, visual: int,
                   mechanic: int = 0):
    """A stacking tick he puts on a player (AddAura): each tick `hundredths` of the reference row a stack (the tank
    row on a tank) through spell_dungeon_refflat_periodic; the engine multiplies by the stacks. No dispel."""
    s = spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=mechanic,
        attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_points=hundredths - 1,
                        die_sides=1, amplitude=tick_ms, mechanic=mechanic, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                        potency_excluded=_SCRIPT_EXCLUDED)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, aura_desc, instant=True, SpellVisualID_1=visual, CumulativeAura=stacks,
                              AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP, **_RAW_HIT),
    )
    scripted_by(s, _REFFLAT_PERIODIC)
    return s


def _control(spell_id: int, name: str, aura: AuraType, mechanic: int, duration_ms: int, desc: str, aura_desc: str,
             notes: str, *, icon: int):
    """A loss of control he puts on a player (a silence, a knockdown): not dispellable."""
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=mechanic, attributes=ATTR0_AURA_IS_DEBUFF,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=200.0,
        duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=0, mechanic=mechanic,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, aura_desc, instant=True,
                              AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                              AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _mark(spell_id: int, visual: int, notes: str):
    """A Mark of Bethekk (a lasting DUMMY the script gives and takes; no dispel; leaving Zul'Gurub drops it)."""
    return spell(
        id=spell_id, name='Mark of Bethekk', school=School.SHADOW, dispel=0, mechanic=0,
        attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=_ICON_MARK, notes=notes,
        raw_overrides=kit_raw('Bethekk hunts you.', 'Bethekk hunts you.', instant=True, SpellVisualID_1=visual,
                              AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                              AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
    )


def _outright_kill(spell_id: int, name: str, desc: str, notes: str, *, icon: int):
    """An outright kill (SPELL_EFFECT_INSTAKILL, no absorb or reduction; spell_dungeon_lethal_strike kills a survivor
    after the hit; NO_IMMUNITIES, ALWAYS_HIT)."""
    s = spell(
        id=spell_id, name=name, school=School.SHADOW, dispel=0, mechanic=0,
        attributes=ATTR0_NO_ACTIVE_DEFENSE | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=200.0, duration_ms=0,
        effects=[Effect(type=_EFFECT_INSTAKILL, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
        spell_icon_id=icon, notes=notes, raw_overrides=kit_raw(desc, instant=True, **_RAW_HIT),
    )
    scripted_by(s, _LETHAL_STRIKE)
    return s


def _self_stacks(spell_id: int, name: str, aura: AuraType, amount: int, stacks: int, desc: str, aura_desc: str,
                 notes: str, *, icon: int, excluded: str | None = None):
    """A lasting stacking aura he wears (Fed, the Gaze's mirror): no dispel, never fades on its own."""
    return spell(
        id=spell_id, name=name, school=School.SHADOW, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=amount - 1 if amount else 0,
                        die_sides=1 if amount else 0, misc_value=_SCHOOL_MASK_ALL if amount else 0,
                        implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=excluded)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, aura_desc, instant=True, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG, CumulativeAura=stacks),
    )


# --- HK9 Hir'eek: Deafening Shriek (the mark) -------------------------------------------------------------------------

shriek_bar_216260 = cast_bar(
    SPELL_SHRIEK_BAR, 'Deafening Shriek', SHRIEK_CAST_MS, 'Hakkar shrieks with the voice of Hir\'eek.',
    f'{_D10H}, HK9 (Hir\'eek\'s mark, from the pull): at 5 s every cycle, the 2 s bar with the raid emote (group 19); '
    'the BM Quiet window (tag 408) tells the bots to stop casting. Not interruptible; cast with TRIGGERED_IGNORE_GCD. '
    'Sonic Burst 23918\'s SV 875 (HK_SHRIEK).',
    icon=_ICON_SONIC_BURST, visual=HK_SHRIEK, school=School.NATURE,
)

deafened_216261 = _control(
    SPELL_DEAFENED, 'Deafened', AuraType.MOD_SILENCE, _MECHANIC_SILENCE, DEAFENED_MS, 'Silenced. Lasts $d.',
    'Silenced.',
    f'{_D10H}, HK9: whoever on the deck was casting or channeling when the Shriek ended (instants are safe, ruling '
    '15): silenced 6 s. Not dispellable.',
    icon=_ICON_SONIC_BURST,
)

# --- HK10 Hir'eek: Wings of the Blood God and the Burning Wake (the course) -------------------------------------------

dive_hit_216262 = resolve_copy(
    SPELL_DIVE_HIT, 'Wings of the Blood God', School.NORMAL, 'Hakkar dives on Hir\'eek\'s wings.',
    f'{_D10H}, HK10 (Hir\'eek\'s course): at 15 and 35 s two lanes 8 by 60 yd from him through two players (BM-Z3 '
    'lane aims; registry Lines, 2 s warning, red, tag 410): 90% (the tank row on a tank), Weakened, with the '
    'knockdown 216263. A copy of the resolve spell (Physical).',
    icon=_ICON_CHARGE,
)

dive_knockdown_216263 = _control(
    SPELL_DIVE_KNOCKDOWN, 'Wings of the Blood God', AuraType.MOD_STUN, _MECHANIC_STUN, KNOCKDOWN_MS,
    'Knocked down. Lasts $d.', 'Knocked down.',
    f'{_D10H}, HK10: the lane\'s rider on everyone in it: stunned 2 s (Jeklik\'s knockdown; stun immunities apply). '
    'Not dispellable.',
    icon=_ICON_CHARGE,
)

dive_look_216264 = self_visual(
    SPELL_DIVE_LOOK, 'Wings of the Blood God', HK_DIVE,
    f'{_D10H}, HK10: the dive\'s Charge kit (SV 3783) on him as he charges the first lane and on Hir\'eek\'s shade as '
    'it flies the second (VR: Hakkar has no dive animation; the dive is a spline). Look only.',
    icon=_ICON_CHARGE, school=School.NORMAL,
)

wake_burn_216265 = resolve_copy(
    SPELL_WAKE_BURN, 'Burning Wake', School.FIRE, 'The dive\'s path burns.',
    f'{_D10H}, HK10: each lane burns for 15 s from the strike (a persistent registry Line, a tick every 1 s, orange, '
    'tag 411): 20% a second (Jeklik\'s heroic wake; the spec gives no number), the tank row on a tank. A copy of the '
    'resolve spell (Fire).',
    icon=_ICON_LIQUID_FIRE,
)

noxious_fumes_216266 = _stacking_tick(
    SPELL_NOXIOUS_FUMES, 'Noxious Fumes', School.NATURE, FUMES_HUNDREDTHS, FUMES_TICK_MS, FUMES_MS, FUMES_MAX_STACKS,
    'Boiled blood.', 'Taking Nature damage every second.',
    f'{_D10H}, HK10 (rulings 141, 142): every pool a lane boils away puts a stack on every player on the deck (a black '
    'pool three; BM-Z3 FumesStacks), 1% of the reference row a second a stack for 10 s, stacking and refreshed, 20 '
    'at most (rule 26). No dispel. GreenGhost_state SV 1712 (HK_FUMES).',
    icon=_ICON_POISON_CLOUD, visual=HK_FUMES,
)

# --- HK11 Hethiss: Venom (the mark) -----------------------------------------------------------------------------------

venom_216267 = _stacking_tick(
    SPELL_VENOM, 'Venom', School.NATURE, VENOM_HUNDREDTHS, VENOM_TICK_MS, -1, VENOM_MAX_STACKS,
    'Hethiss\'s venom.', 'Taking Nature damage every 3 sec.',
    f'{_D10H}, HK11 (Hethiss\'s mark, from the pull): every 3 s spent in a pool leaves a stack, 1% of the reference '
    'row every 3 s each, 20 at most (rule 26: a whole cycle in a pool). Only the drink takes them off (the script, '
    'at each drink\'s start). No dispel (the bots never cure it). Venom stacks\' SV 809 (HK_VENOM).',
    icon=_ICON_VENOM_SPIT, visual=HK_VENOM,
)

# --- HK13 Shadra: the Brood (the mark) --------------------------------------------------------------------------------

brood_bite_216268 = _hit(
    SPELL_BROOD_BITE, 'Feeding Spider', School.NATURE, BROOD_BITE_HUNDREDTHS, 'The Spawn of Shadra feeds.',
    f'{_D10H}, HK13 (Shadra\'s mark): with every wave of Sons 1 Spawn of Shadra per 5 players latches onto a random '
    'player and bites each second it is within 5 yd: 20% of the reference row (the tank row on a tank), until it is '
    'killed. A freed dragging spider feeds the same way.',
    icon=_ICON_WEB,
)

# --- HK14 Shadra: Wrapped for the Feast (the course) ------------------------------------------------------------------

over_the_edge_216269 = _outright_kill(
    SPELL_OVER_THE_EDGE, 'Over the Edge', 'Dragged over the edge.',
    f'{_D10H}, HK14 (Shadra\'s course; section 7 #22 A): a cocoon its spider drags to the deck\'s nearest edge opens '
    'there and the player dies (group 22): a scripted death, never physics.',
    icon=_ICON_WEB,
)

# --- HK15 Shirvallah: Lacerate (the mark) -----------------------------------------------------------------------------

lacerate_216270 = _stacking_tick(
    SPELL_LACERATE, 'Lacerate', School.NORMAL, LACERATE_HUNDREDTHS, LACERATE_TICK_MS, -1, LACERATE_MAX_STACKS,
    'Shirvallah\'s claws.', 'Bleeding every 3 sec.',
    f'{_D10H}, HK15 (Shirvallah\'s mark, from the pull): his melee leaves a stack on his tank, at most one a tank '
    'every 10 s, 2% of the tank row every 3 s a stack, for the rest of the fight, 20 at most (rule 26; on top of Soul '
    'Flay; the tanks split it at each drink\'s swap). A bleed, no dispel. SV 802 (HK_LACERATE).',
    icon=_ICON_RAVAGE, visual=HK_LACERATE, mechanic=_MECHANIC_BLEED,
)

# --- HK16 Shirvallah: the Oath (the course) ---------------------------------------------------------------------------

oath_rise_216271 = self_visual(
    SPELL_OATH_RISE, 'Shirvallah\'s Oath', HK_OATH,
    f'{_D10H}, HK16 (Shirvallah\'s course): a wave\'s three Sons die within 10 s of each other or a fallen one rises '
    'at full health (group 24) with this look (SV 7220). Look only.',
    icon=_ICON_FRENZY, school=School.NORMAL,
)

# --- HK17, HK18 Bethekk: the Hunt (the mark) and the Gaze (the course) ------------------------------------------------

mark_hunt_216272 = _mark(
    SPELL_MARK_HUNT, SV_CAT_MARK_RED,
    f'{_D10H}, HK17 (Bethekk\'s mark): one player (flat) carries it from 10 s, passed every 30 s to new players '
    'first (never his tank, never a wrapped player); the prowlers come for it. The red CatMark (SV 90903).',
)

mark_gaze_216273 = _mark(
    SPELL_MARK_GAZE, SV_CAT_MARK_BLUE,
    f'{_D10H}, HK18 (Bethekk\'s course): three Marks in place of one from the drink that drinks Bethekk, passed every '
    '30 s. A Mark is hidden only inside a pool (a black one too, which corrupts them); the Gaze rises 1 a second for '
    'each Mark in the open. The pool ledger\'s HolderAura (each Mark holds a poisoned pool; out for a drink only once '
    'the Serpent\'s Blood runs). The blue CatMark (SV 90904).',
)

prowler_bite_216274 = _hit(
    SPELL_PROWLER_BITE, 'Bite', School.NORMAL, PROWLER_BITE_HUNDREDTHS, 'A prowler bites its prey.',
    f'{_D10H}, HK17: a Prowler of Bethekk within 5 yd of its Mark bites every 2 s: 10% of the reference row (the tank '
    'row on a tank), as Arlokk\'s prowler.',
    icon=_ICON_RAVAGE,
)

prowler_burst_216275 = resolve_copy(
    SPELL_PROWLER_BURST, 'Prowler Burst', School.SHADOW, 'A dead prowler bursts.',
    f'{_D10H}, HK17: a dead prowler bursts 2 s later where it fell (a registry Circle 6 yd, red, tag 424): 50% (the '
    'tank row on a tank), Weakened. A copy of the resolve spell (Shadow), SV 7951 (HK_BURST).',
    icon=_ICON_SHADOW, visual=HK_BURST,
)

gaze_mirror_216276 = _self_stacks(
    SPELL_GAZE_MIRROR, 'Bethekk\'s Gaze', AuraType.DUMMY, 0, GAZE_MAX, '', 'Bethekk sees the marked. At 100 she feeds.',
    f'{_D10H}, HK18: the Gaze (0-100) is his power bar (KT-R PowerMeter, energy); its stack count mirrors the value '
    '(the fallback if the client draws no non-mana bar on a boss frame: the playtest checks it). +1 a second for each '
    'Mark in the open, -1 a second while every Mark is hidden; the emote at 75 (group 26); the Feast at 100, then 0.',
    icon=_ICON_MARK,
)

feast_216277 = _outright_kill(
    SPELL_FEAST, 'Bethekk\'s Feast', 'Bethekk feeds.',
    f'{_D10H}, HK18: the Gaze at 100: one Mark dies, a Mark in the open if there is one ("Bethekk feasts on $n!", '
    'group 27), and the Mark passes at once.',
    icon=_ICON_RAVAGE,
)

fed_216278 = _self_stacks(
    SPELL_FED, 'Fed', AuraType.MOD_DAMAGE_PERCENT_DONE, FED_PCT, FED_MAX_STACKS, 'Bethekk has fed.',
    'Damage done increased by $s1%.',
    f'{_D10H}, HK18: every Feast leaves him a stack, +25% damage done each, for the rest of the fight, 10 at most '
    '(rule 26). His percent hits ignore caster modifiers (rule 2), so it raises his melee. Reasserted each beat.',
    icon=_ICON_FRENZY, excluded=_DONE_EXCLUDED,
)
