"""
Dire Maul build WP-D14: Captain Kromcrush (14325), "The Captain", normal and heroic, his squad and his Da Court move
(.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md s3.5 D14 digest, s3.6, s3.8, s7 #27 A, #28 A, #31 A (b) and
(g); build spec docs/dungeons/dire-maul-3-north.md "Captain Kromcrush", CK1-CK9, and Da Court HM14, HM15; hub rulings
85-91, 102-104). WP-D14 owns this file: its spells sit in kSpellsKromcrush 218200-218269 (modules/mod-dungeon-bosses
src/DireMaul/DireMaulRework.h); KromcrushLogic.h names the same ids at the same offsets (lib/test_dire_maul_kromcrush.py
pins both sides).

- 14325 Captain Kromcrush: boss_captain_kromcrush_rework (boss_columns: SmartAI off, this WP's rev drops his 23 SmartAI
  rows; HealthModifier for 140,000 on the level 61 elite base 3,144; heroic 225,000 is WP-H's; his stock immunity set
  -251 kept). DamageModifier stays the stock 5 (his melee; the Temper raises it).
- 301710-301713 the squad copies (s7 #27 A): Gordok Captain, Reaver, Mastiff and Mage-Lord with the stock looks, levels,
  damage, loot and gold of 11445, 11450, 13036 and 11444, bound to npc_kromcrush_squad_rework. The script sets their
  health (12,000 / 12,000 / 4,000 / 10,000; heroic 19,000 / 19,000 / 6,500 / 16,000); the template's HealthModifier
  gives the normal value at the top level. The stock entries elsewhere in the wing are untouched; this WP's rev hides
  the stock hall garrison the squad replaces (designer question 1).
- 301714 Gordok Reaver: Da Court's round 3 Reaver (the stock Reaver look, friendly, not attackable or selectable).
- 301715 Burning Patch: the Mage-Lord's heroic patch look (KIT_HELPER, the invisible stalker).

Spells. His orders are kickable Nature bars (a kick's lockout never touches the Physical Mortal Cleave); every shaped
hit is a resolve copy the registry fires; every single-target hit is a script hit with the exact amount (RefFlatOn) or
the kit's percent script (Rend). Every damage spell ignores caster modifiers (rule 2): the Temper reaches his scripted
hits through the script's TemperMult.

  218200  Shields Up!               CK3 the order, 2.5 s (Nature, kickable)
  218201  Shields Up!               CK3 heroic, 2 s
  218202  Get Da Little One!        CK4 the order, 2.5 s
  218203  Get Da Little One!        CK4 heroic, 2 s
  218204  Smash 'Em!                CK5 the order, 2.5 s
  218205  Smash 'Em!                CK5 heroic, 2 s
  218206  Mortal Cleave             CK6 the 2 s bar (Physical, must land)
  218207  Mortal Cleave             CK6 the cone's hit (resolve copy, Physical)
  218208  Mortal Wound              CK6 / CK9 H -50% healing taken, 5 s
  218209  The Captain's Temper      CK7 +5% damage and attack speed a stack, 12 stacks
  218210  Shields Up                CK3 a member: -50% damage taken (script-set), 8 s (heroic lasting)
  218211  Get Da Little One         CK4 a member: +50% run speed (script-set), 8 s (heroic lasting)
  218212  Little One                CK4 the marked player, 8 s (heroic lasting)
  218213  Smash 'Em                 CK5 a member's 2 s wind-up (Physical, must land)
  218214  Smash 'Em                 CK5 the circle's hit (script hit, Physical, once a player)
  218215  Kromcrush Was Talkin'     an order kicked: the ring on him (SV 4343)
  218216  Shields Up!               the order's sign over a hearer during the bar (blue)
  218217  Get Da Little One!        green
  218218  Smash 'Em!                red
  218219  Smash 'Em                 the stomp on a smashing member (SV 8083)
  218220  Dark Strike               CK9 Captain (script hit, Shadow)
  218221  Sunder Armor              CK9 Reaver (stock 16145's values)
  218222  Rend                      CK9 Mastiff, 3% / 4% a second for 10 s (spell_dungeon_refflat_periodic)
  218223  Frostbolt                 CK9 Mage-Lord, 2.5 s, 30% (kickable)
  218224  Frostbolt                 CK9 heroic, 50% and a 4 s slow
  218225  Flamestrike               CK5 / CK9 the circle's hit (resolve copy, Fire)
  218226  Get Da Little One         CK4 a chaser's blow, 30% / 40% (script hit, Physical)
  218227  Shadow Shock              CK9 H Captain, 2 s, 60% (kickable)
  218228  Demoralizing Shout        CK9 H Captain, the 2 s bar (must land)
  218229  Demoralizing Shout        CK9 H -25% damage done, 10 s
  218230  Flamestrike               CK9 H the patch's tick, 20% a second (resolve copy, Fire)
  218231  Cleave                    CK9 H Reaver, the 2 s bar (must land)
  218232  Cleave                    CK9 H the cone's hit (resolve copy, Physical)
  218233  Tendon Rip                CK9 H -50% movement speed, 6 s
  218234  Pack                      CK9 H a Mastiff: +10% damage a stack (script-set count)
  218235  Fire Blast                CK9 H Mage-Lord (script hit, Fire)
  218236  Flamestrike               CK9 H the burning patch on its stalker, 15 s (SV 90900)
  218237  Smash 'Em                 CK5 H Smash 'Em standing on a member (the red sign, lasting)
  218238-218239 spare
  218240  Stomp!                    HM14 Da Court: 10 yd round a Reaver (resolve copy, Physical)
  218241  Close In!                 HM14 the donut beyond 8 yd (resolve copy, Physical)
  218242  Split!                    HM14 the cones front and back (resolve copy, Physical)
  218243  Charge!                   HM14 the 8 yd lane (resolve copy, Physical)
  218244-218247                     HM14 the order's sign over its Reaver as it is shouted (red, blue, green, white)
  218248  Leap                      HM14 a Reaver's leap in (SV 12500)
  218249  Leap                      HM14 a Reaver's leap out (SV 867)
  218250  Stomp!                    HM14 a Reaver's stomp at its strike (SV 8083)
  218251  Split!                    HM14 a Reaver's swing at its strike (SV 39)
  218252-218269 spare.

Visual ids are WP-V's (._visuals; every look is unconfirmed until seen in game).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR0_DO_NOT_LOG,
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ATTR3_NOT_A_PROC,
    RESOLVE_RAW,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, scripted_by, spell
from lib.heroic_templates import health_modifier

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    DISPLAY_INVISIBLE_STALKER,
    FACTION_FRIENDLY,
    FACTION_OGRE,
    FLAGS_EXTRA_DONT_CALL_ASSISTANCE,
    FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    KIT_CREATURE,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_BEAST,
    TYPE_HUMANOID,
    boss_columns,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    CK_CHASE_STATE,
    CK_CLEAVE,
    CK_MARK,
    CK_SHIELD_STATE,
    CK_SIGN_CHASE,
    CK_SIGN_SHIELDS,
    CK_SIGN_SMASH,
    CK_STOP,
    CK_TEMPER,
    DISPLAY_CAPTAIN,
    DISPLAY_MAGELORD,
    DISPLAY_MASTIFF,
    DISPLAY_REAVER,
    HM_SIGN_BLUE,
    HM_SIGN_GREEN,
    HM_SIGN_RED,
    HM_SIGN_WHITE,
    KG_FLAME_PATCH,
    KG_LEAP,
    KG_STOMP,
)

_D14 = 'Dire Maul build WP-D14 (Captain Kromcrush)'

# --- ids (KromcrushLogic.h KromcrushSpells, KromcrushCreatures: the same names at the same offsets) -------------------

KROMCRUSH = 14325
SQUAD_CAPTAIN = 301710              # NPC_SQUAD_CAPTAIN
SQUAD_REAVER = 301711               # NPC_SQUAD_REAVER
SQUAD_MASTIFF = 301712              # NPC_SQUAD_MASTIFF
SQUAD_MAGE_LORD = 301713            # NPC_SQUAD_MAGE_LORD
COURT_REAVER = 301714               # NPC_COURT_REAVER
BURNING_PATCH = 301715              # NPC_BURNING_PATCH

SPELL_ORDER_SHIELDS = 218200
SPELL_ORDER_SHIELDS_H = 218201
SPELL_ORDER_CHASE = 218202
SPELL_ORDER_CHASE_H = 218203
SPELL_ORDER_SMASH = 218204
SPELL_ORDER_SMASH_H = 218205
SPELL_MORTAL_CLEAVE = 218206
SPELL_MORTAL_CLEAVE_HIT = 218207
SPELL_MORTAL_WOUND = 218208
SPELL_TEMPER = 218209
SPELL_SHIELDS = 218210
SPELL_CHASE = 218211
SPELL_MARK = 218212
SPELL_SMASH_BAR = 218213
SPELL_SMASH_HIT = 218214
SPELL_ORDER_STOPPED = 218215
SPELL_SIGN_SHIELDS = 218216
SPELL_SIGN_CHASE = 218217
SPELL_SIGN_SMASH = 218218
SPELL_SMASH_LOOK = 218219
SPELL_DARK_STRIKE = 218220
SPELL_SUNDER_ARMOR = 218221
SPELL_REND = 218222
SPELL_FROSTBOLT = 218223
SPELL_FROSTBOLT_H = 218224
SPELL_FLAMESTRIKE_HIT = 218225
SPELL_CHASE_BLOW = 218226
SPELL_SHADOW_SHOCK = 218227
SPELL_SHOUT_BAR = 218228
SPELL_DEMORALIZED = 218229
SPELL_FLAMESTRIKE_PATCH = 218230
SPELL_REAVER_CLEAVE_BAR = 218231
SPELL_REAVER_CLEAVE_HIT = 218232
SPELL_TENDON_RIP = 218233
SPELL_PACK = 218234
SPELL_FIRE_BLAST = 218235
SPELL_PATCH_LOOK = 218236
SPELL_SMASH_SIGN_STANDING = 218237
SPELL_COURT_STOMP_HIT = 218240
SPELL_COURT_CLOSE_IN_HIT = 218241
SPELL_COURT_SPLIT_HIT = 218242
SPELL_COURT_CHARGE_HIT = 218243
SPELL_COURT_SIGN_STOMP = 218244
SPELL_COURT_SIGN_CLOSE_IN = 218245
SPELL_COURT_SIGN_SPLIT = 218246
SPELL_COURT_SIGN_CHARGE = 218247
SPELL_COURT_JUMP_IN = 218248
SPELL_COURT_JUMP_OUT = 218249
SPELL_COURT_STOMP_LOOK = 218250
SPELL_COURT_SPLIT_LOOK = 218251
SPELLS_USED = 50

# --- numbers (KromcrushLogic.h Tune; the test pins them) --------------------------------------------------------------

BASE_HP_61_ELITE = 3144             # creature_classlevelstats level 61, class 1, basehp0 (his row)
BOSS_HEALTH = 140000
STOCK_IMMUNITY_SET = -251           # his live CreatureImmunitiesId, kept
ORDER_CAST_MS = 2500
ORDER_CAST_HEROIC_MS = 2000
CLEAVE_CAST_MS = 2000
WOUND_MS = 5000
WOUND_HEALING_PCT = 50
TEMPER_PCT = 5
TEMPER_MAX_STACKS = 12
SHIELDS_MS = 8000
SHIELDS_PCT = 50
CHASE_MS = 8000
CHASE_SPEED_PCT = 50
SMASH_WIND_UP_MS = 2000
REND_HUNDREDTHS = (300, 400)        # 3% / 4% a second (normal, heroic)
REND_MS = 10000
REND_TICK_MS = 1000
REND_STACK_CEILING = 20             # Tune::kRendStackCeiling (rule 48)
FROSTBOLT_CAST_MS = 2500
FROSTBOLT_SLOW_PCT = 50             # heroic, unruled (designer question)
FROSTBOLT_SLOW_MS = 4000
SHADOW_SHOCK_CAST_MS = 2000
SHOUT_CAST_MS = 2000
DEMORALIZED_PCT = 25
DEMORALIZED_MS = 10000
REAVER_CLEAVE_CAST_MS = 2000
TENDON_RIP_PCT = 50
TENDON_RIP_MS = 6000
PACK_PCT = 10
PACK_STACK_CEILING = 6              # the other six Mastiffs
PATCH_MS = 15000
SUNDER_ARMOR = 1440                 # stock 16145: -1,440 armor an application (FACTS-STOCK 3.5)
SUNDER_STACKS = 5                   # stock Sunder's cap (assumed: unverified, report)
SUNDER_MS = 30000
SIGN_MS = 2500                      # the order's bar (the script removes it at the end)
COURT_SIGN_MS = 1000                # Court::kCallMs
STANDING_MS = 600000                # Tune::kStandingMs: heroic standing orders (the script renews and removes them)

# Stock squad rows (live SELECT 2026-12-07): entry -> (name, minlevel, maxlevel, rank, class, type, family, damage
# modifier, mana modifier, attack time, run speed, detection, loot, pickpocket, skinning, min gold, max gold, base hp at
# the top level, normal health, display).
_SQUAD = {
    SQUAD_CAPTAIN: ('Gordok Captain', 59, 60, 1, 2, TYPE_HUMANOID, 0, 6.0, 2.0, 2000, 1.14286, 20.0, 11445, 11441, 0,
                    445, 3117, 2442, 12000, DISPLAY_CAPTAIN),
    SQUAD_REAVER: ('Gordok Reaver', 58, 59, 1, 1, TYPE_HUMANOID, 0, 5.0, 2.0, 2000, 1.14286, 20.0, 11450, 11441, 0,
                   411, 2877, 2961, 12000, DISPLAY_REAVER),
    SQUAD_MASTIFF: ('Gordok Mastiff', 57, 59, 0, 1, TYPE_BEAST, 25, 3.9, 1.0, 1500, 1.42857, 18.0, 13036, 0, 13036,
                    0, 0, 2961, 4000, DISPLAY_MASTIFF),
    SQUAD_MAGE_LORD: ('Gordok Mage-Lord', 57, 58, 1, 8, TYPE_HUMANOID, 0, 5.0, 2.0, 2000, 1.14286, 20.0, 11444, 11441,
                      0, 397, 2781, 2010, 10000, DISPLAY_MAGELORD),
}

# --- engine values (SharedDefines.h, SpellAuraDefines.h) --------------------------------------------------------------

_SCHOOL_MASK_ALL = 127
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # leaving Dire Maul drops it
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000
_INTERRUPT_KICK = 0x08                      # SPELL_INTERRUPT_FLAG_INTERRUPT (the bots' kick check reads it too)
_PREVENTION_SILENCE = 1
_DEFENSE_MAGIC = 1
_MECHANIC_SNARE = 11
_AURA_MOD_RESISTANCE = 22                   # SPELL_AURA_MOD_RESISTANCE (SpellAuraDefines.h): flat armor with misc 1
_ARMOR_MASK = 1                             # its misc value: armor
_REFFLAT_PERIODIC = 'spell_dungeon_refflat_periodic'
_SV_SMASH = KG_STOMP                        # 8083 (WP-V to name it CK_SMASH in _visuals.py)
_SV_JUMP_OUT = 867                          # the stock leap away (WP-V to name it HM_JUMP_OUT in _visuals.py)

_SCRIPT_PCT = f'{_D14}: a flat percent modifier, not a damage value'
_SCRIPT_EXACT = f'{_D14}: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn)'
_SCRIPT_REFFLAT = (f'{_D14}: a percent of reference health in hundredths, set per tick by the kit\'s '
                   'spell_dungeon_refflat_periodic (DungeonKit::RefFlatOn; the tank row on the tank)')
_SCRIPT_SET = f'{_D14}: an amount the script sets (reasserted every second, rule 25)'

# Icons (cosmetic; the stock SpellIconID of the spell each stands in for where known, else generic 1).
_ICON_GENERIC = 1
_ICON_CLEAVE = 277              # Cleave
_ICON_SHIELD = 1                # generic
_ICON_FIRE = 18                 # Fire Nova (generic fire)
_ICON_FROST = 188               # Frostbolt
_ICON_SHADOW = 234              # Shadow Word: Pain (generic shadow)
_ICON_STOMP = 103               # War Stomp


# --- helpers ----------------------------------------------------------------------------------------------------------

def _script_hit(*, spell_id: int, name: str, desc: str, notes: str, icon: int, school: School = School.NORMAL):
    """A hit whose amount the script sets (CastCustomSpell base point 0, DieSides 0: exact; RefFlatOn of the reference
    row, the tank row on the tank), single target, with the resolve attribute set: no threat, always hits, cannot crit,
    ignores the caster's modifiers and line of sight (the Hydrospawn D2 pattern)."""
    return spell(
        id=spell_id, name=name, school=school, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)],
        spell_icon_id=icon, notes=notes, raw_overrides=kit_raw(desc, **RESOLVE_RAW),
    )


def _kick_cast(*, spell_id: int, name: str, cast_ms: int, school: School, desc: str, notes: str, icon: int,
               visual: int = 0, slow: bool = False):
    """A kickable damage cast at a player (InterruptFlags 0x08, PreventionType 1): the amount is the script's
    (CastCustomSpell base point 0, RefFlatOn at the cast's start), always hits, cannot crit, ignores the caster's
    modifiers. `slow`: a 4 s 50% snare rides along (heroic Frostbolt)."""
    effects = [Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                      implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)]
    aura_desc = ''
    if slow:
        effects.append(Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DECREASE_SPEED,
                              base_points=-(FROSTBOLT_SLOW_PCT + 1), die_sides=1, mechanic=_MECHANIC_SNARE,
                              implicit_target_a=TARGET_UNIT_TARGET_ENEMY))
        aura_desc = 'Movement slowed by $s2%.'
    raw = kit_raw(desc, aura_desc, DefenseType=_DEFENSE_MAGIC, InterruptFlags=_INTERRUPT_KICK,
                  PreventionType=_PREVENTION_SILENCE, AttributesEx=ATTR1_NO_THREAT,
                  AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT,
                  AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_IGNORE_CASTER_MODIFIERS,
                  AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0,
        attributes=ATTR0_AURA_IS_DEBUFF if slow else 0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=FROSTBOLT_SLOW_MS if slow else 0, effects=effects, spell_icon_id=icon, notes=notes,
        raw_overrides=raw,
    )


def _bar(*, spell_id: int, name: str, cast_ms: int, desc: str, notes: str, icon: int, school: School,
         kickable: bool = False, visual: int = 0):
    """A named DUMMY bar on the caster with no effect of its own (the script or the registry shape beside it owns the
    result). `kickable`: InterruptFlags 0x08 and PreventionType 1 (his orders); otherwise it must land (InterruptFlags
    0, PreventionType 0). The swing timer is left alone."""
    raw = kit_raw(desc, InterruptFlags=_INTERRUPT_KICK if kickable else 0,
                  PreventionType=_PREVENTION_SILENCE if kickable else 0,
                  AttributesEx=ATTR1_NO_THREAT, AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
                  AttributesEx4=ATTR4_NO_CAST_LOG)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _look(*, spell_id: int, name: str, visual: int, notes: str, icon: int = _ICON_GENERIC, aura_ms: int = 0,
          school: School = School.NORMAL):
    """Look only, cast triggered by its owner on itself: DO_NOT_DISPLAY | DO_NOT_LOG. `aura_ms` > 0 (or -1) makes it
    a lasting DUMMY aura, else an instant DUMMY. Range self."""
    if aura_ms:
        eff = Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                     implicit_target_a=TARGET_UNIT_CASTER)
    else:
        eff = Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)
    return spell(
        id=spell_id, name=name, school=school, attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=aura_ms, effects=[eff], spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _pct_effect(aura: int, pct: int, target: int, misc: int = 0):
    return Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=pct - 1, die_sides=1, misc_value=misc,
                  implicit_target_a=target, potency_excluded=_SCRIPT_PCT)


def _aura(*, spell_id: int, name: str, duration_ms: int, desc: str, aura_desc: str, notes: str, icon: int,
          effects: list, visual: int = 0, school: School = School.NORMAL, stacks: int = 0, debuff: bool = False):
    """An aura the script puts on a unit (AddAura or a triggered cast): not dispellable, no immunity strips it, dropped
    on leaving the instance. `stacks` sets CumulativeAura."""
    raw = kit_raw(desc, aura_desc, instant=True, AttributesEx=ATTR1_NO_THREAT,
                  AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                  AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP)
    if visual:
        raw['SpellVisualID_1'] = visual
    if stacks:
        raw['CumulativeAura'] = stacks
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0,
        attributes=(ATTR0_AURA_IS_DEBUFF if debuff else 0) | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=duration_ms,
        effects=effects, spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _squad(entry: int) -> dict:
    """A squad copy's creature_template row: the stock entry's columns (_SQUAD) on the kit creature, the Gordok
    faction 45, bound to npc_kromcrush_squad_rework, neither making nor answering assist calls (rule 29)."""
    (name, lo, hi, rank, unit_class, kind, family, dmg, mana, attack, run, detection, loot, pick, skin, gold_lo,
     gold_hi, base_hp, health, _display) = _SQUAD[entry]
    return creature_template(entry, name, **{
        **KIT_CREATURE, 'faction': FACTION_OGRE, 'type': kind, 'family': family, 'minlevel': lo, 'maxlevel': hi,
        'rank': rank, 'unit_class': unit_class, 'HealthModifier': health_modifier(base_hp, health),
        'DamageModifier': dmg, 'ManaModifier': mana, 'BaseAttackTime': attack, 'speed_run': run,
        'detection_range': detection, 'unit_flags': 0, 'lootid': loot, 'pickpocketloot': pick, 'skinloot': skin,
        'mingold': gold_lo, 'maxgold': gold_hi,
        'flags_extra': FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
        'ScriptName': 'npc_kromcrush_squad_rework',
    })


# --- the creatures ----------------------------------------------------------------------------------------------------

captain_kromcrush_14325 = creature_template_columns(KROMCRUSH, **boss_columns(
    'boss_captain_kromcrush_rework', health_modifier(BASE_HP_61_ELITE, BOSS_HEALTH),
    CreatureImmunitiesId=STOCK_IMMUNITY_SET))

squad_captain_301710 = _squad(SQUAD_CAPTAIN)
creature_model(SQUAD_CAPTAIN, display_id=_SQUAD[SQUAD_CAPTAIN][-1])
squad_reaver_301711 = _squad(SQUAD_REAVER)
creature_model(SQUAD_REAVER, display_id=_SQUAD[SQUAD_REAVER][-1])
squad_mastiff_301712 = _squad(SQUAD_MASTIFF)
creature_model(SQUAD_MASTIFF, display_id=_SQUAD[SQUAD_MASTIFF][-1])
squad_mage_lord_301713 = _squad(SQUAD_MAGE_LORD)
creature_model(SQUAD_MAGE_LORD, display_id=_SQUAD[SQUAD_MAGE_LORD][-1])

court_reaver_301714 = creature_template(
    COURT_REAVER, 'Gordok Reaver',
    **{**KIT_HELPER, 'faction': FACTION_FRIENDLY, 'minlevel': 60, 'maxlevel': 60, 'rank': 1, 'unit_class': 1,
       'speed_run': 2.0},
)
creature_model(COURT_REAVER, display_id=DISPLAY_REAVER)

burning_patch_301715 = creature_template(
    BURNING_PATCH, 'Burning Patch',
    **{**KIT_HELPER, 'minlevel': 58, 'maxlevel': 58, 'rank': 0, 'unit_class': 1},
)
creature_model(BURNING_PATCH, display_id=DISPLAY_INVISIBLE_STALKER)

# --- CK3-CK5 the orders -----------------------------------------------------------------------------------------------

_ORDER_NOTES = (f'{_D14}, CK3-CK5: his order, in turn every 15 s (heroic 10 s) from 14 s, at the squad members in the '
                'fight (none: "...Where everybody go?" and no cast). Nature and kickable: a kick stops it ("Hey! '
                'Kromcrush was talkin\'!", 218215) and the cycle moves on; the lockout never touches his Physical '
                'Mortal Cleave. First on the bots\' interrupt list.')

order_shields_218200 = _bar(
    spell_id=SPELL_ORDER_SHIELDS, name='Shields Up!', cast_ms=ORDER_CAST_MS, school=School.NATURE, kickable=True,
    icon=_ICON_SHIELD, desc='Kromcrush orders his squad to raise their shields.',
    notes=f'{_ORDER_NOTES} Landed: every hearer but the Mastiffs takes 50% less damage for 8 s (218210).',
)
order_shields_h_218201 = _bar(
    spell_id=SPELL_ORDER_SHIELDS_H, name='Shields Up!', cast_ms=ORDER_CAST_HEROIC_MS, school=School.NATURE,
    kickable=True, icon=_ICON_SHIELD, desc='Kromcrush orders his squad to raise their shields.',
    notes=f'{_ORDER_NOTES} Heroic, 2 s: the shield stands until the member dies, 50%, then 60% and 70% a further '
          'landing.',
)
order_chase_218202 = _bar(
    spell_id=SPELL_ORDER_CHASE, name='Get Da Little One!', cast_ms=ORDER_CAST_MS, school=School.NATURE, kickable=True,
    icon=_ICON_GENERIC, desc='Kromcrush points out a target for his squad.',
    notes=f'{_ORDER_NOTES} Landed: a random player is marked (218212) and every member in the fight chases them for '
          '8 s, 50% faster (218211), blows of 30% instead of swings (218226); taunts do nothing.',
)
order_chase_h_218203 = _bar(
    spell_id=SPELL_ORDER_CHASE_H, name='Get Da Little One!', cast_ms=ORDER_CAST_HEROIC_MS, school=School.NATURE,
    kickable=True, icon=_ICON_GENERIC, desc='Kromcrush points out a target for his squad.',
    notes=f'{_ORDER_NOTES} Heroic, 2 s: they chase until they die; a further landing marks a new player and adds 25% '
          'speed (technical ceiling 300%, logged); blows of 40%.',
)
order_smash_218204 = _bar(
    spell_id=SPELL_ORDER_SMASH, name='Smash \'Em!', cast_ms=ORDER_CAST_MS, school=School.NATURE, kickable=True,
    icon=_ICON_STOMP, desc='Kromcrush orders his squad to smash.',
    notes=f'{_ORDER_NOTES} Landed: each Captain and Reaver winds up 2 s (218213), then 50% to every player within 8 yd '
          '(218214, once a player); the Mage-Lord a 6 yd Flamestrike under a random player (218225).',
)
order_smash_h_218205 = _bar(
    spell_id=SPELL_ORDER_SMASH_H, name='Smash \'Em!', cast_ms=ORDER_CAST_HEROIC_MS, school=School.NATURE,
    kickable=True, icon=_ICON_STOMP, desc='Kromcrush orders his squad to smash.',
    notes=f'{_ORDER_NOTES} Heroic, 2 s: 70%, and each smasher smashes again every 12 s, 3 s sooner a further landing '
          '(technical floor 3 s).',
)

shields_218210 = _aura(
    spell_id=SPELL_SHIELDS, name='Shields Up', duration_ms=SHIELDS_MS, icon=_ICON_SHIELD, visual=CK_SHIELD_STATE,
    desc='Shields up.', aura_desc='Damage taken reduced.',
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                    base_points=-(SHIELDS_PCT + 1), die_sides=1, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_SCRIPT_SET)],
    notes=f'{_D14}, CK3: on a squad member that heard Shields Up!: 50% less damage taken for 8 s; heroic for good '
          '(the script sets the duration), 60% and 70% after further landings (the script sets the amount, rule 25). '
          'Not dispellable or purgeable. V CK_SHIELD_STATE (SV 8024).',
)

chase_218211 = _aura(
    spell_id=SPELL_CHASE, name='Get Da Little One', duration_ms=CHASE_MS, icon=_ICON_GENERIC, visual=CK_CHASE_STATE,
    desc='After the little one.', aura_desc='Running faster.',
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_INCREASE_SPEED,
                    base_points=CHASE_SPEED_PCT - 1, die_sides=1, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_SCRIPT_SET)],
    notes=f'{_D14}, CK4: on a chasing squad member: 50% faster for 8 s; heroic until it dies, 25% more a further '
          'landing (the script sets both). While it is up the member attacks only the mark and taunts do nothing '
          '(script immunity); the bots\' controls read it (ControlEntry WhileAura). V CK_CHASE_STATE (SV 6682).',
)

mark_218212 = _aura(
    spell_id=SPELL_MARK, name='Little One', duration_ms=CHASE_MS, icon=_ICON_GENERIC, visual=CK_MARK, debuff=True,
    desc='The squad is after you.', aura_desc='The squad chases you. Run toward the casters.',
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    notes=f'{_D14}, CK4: the marked player, 8 s (heroic until the chase ends: the script sets it). The bots\' flee '
          'rule (tag 591) and their controls\' Protect read it. Not dispellable. V CK_MARK (SV 3239).',
)

smash_bar_218213 = _bar(
    spell_id=SPELL_SMASH_BAR, name='Smash \'Em', cast_ms=SMASH_WIND_UP_MS, school=School.NORMAL, icon=_ICON_STOMP,
    desc='Winding up to smash.',
    notes=f'{_D14}, CK5: a Captain\'s or Reaver\'s 2 s wind-up under the 8 yd red circle (registry, tag 588). Must '
          'land (a stun stops it and its circle goes, rule 15).',
)

smash_hit_218214 = _script_hit(
    spell_id=SPELL_SMASH_HIT, name='Smash \'Em', icon=_ICON_STOMP, desc='Smashed by a Gordok.',
    notes=f'{_D14}, CK5: every player within 8 yd of a smasher at its strike: 50% (heroic 70%) of the reference row, '
          'the tank row on the tank, once a player a Smash however many circles they stand in.',
)

order_stopped_218215 = _look(
    spell_id=SPELL_ORDER_STOPPED, name='Kromcrush Was Talkin\'', visual=CK_STOP,
    notes=f'{_D14}: a kicked order, the ring on him (SV 4343) with "Hey! Kromcrush was talkin\'!". Look only.',
)

sign_shields_218216 = _look(
    spell_id=SPELL_SIGN_SHIELDS, name='Shields Up!', visual=CK_SIGN_SHIELDS, aura_ms=SIGN_MS,
    notes=f'{_D14}, CK3: the order\'s sign over each hearer during the bar (blue; the script removes it at the end). '
          'Look only.',
)
sign_chase_218217 = _look(
    spell_id=SPELL_SIGN_CHASE, name='Get Da Little One!', visual=CK_SIGN_CHASE, aura_ms=SIGN_MS,
    notes=f'{_D14}, CK4: the order\'s sign over each hearer during the bar (green). Look only.',
)
sign_smash_218218 = _look(
    spell_id=SPELL_SIGN_SMASH, name='Smash \'Em!', visual=CK_SIGN_SMASH, aura_ms=SIGN_MS,
    notes=f'{_D14}, CK5: the order\'s sign over each hearer during the bar (red). Look only.',
)

smash_look_218219 = _look(
    spell_id=SPELL_SMASH_LOOK, name='Smash \'Em', visual=_SV_SMASH, icon=_ICON_STOMP,
    notes=f'{_D14}, CK5: the stomp on a smasher at its strike (SV 8083). Look only.',
)

smash_standing_218237 = _look(
    spell_id=SPELL_SMASH_SIGN_STANDING, name='Smash \'Em', visual=CK_SIGN_SMASH, aura_ms=STANDING_MS,
    notes=f'{_D14}, CK5 heroic: Smash \'Em standing on a member (the red sign kept until it dies). Look only.',
)

# --- CK6 Mortal Cleave, CK7 the Temper --------------------------------------------------------------------------------

mortal_cleave_218206 = _bar(
    spell_id=SPELL_MORTAL_CLEAVE, name='Mortal Cleave', cast_ms=CLEAVE_CAST_MS, school=School.NORMAL,
    icon=_ICON_CLEAVE, visual=CK_CLEAVE, desc='Kromcrush raises his weapon.',
    notes=f'{_D14}, CK6: at 8 s, then every 12 s: a 2 s bar facing his target; the 8 yd 90 degree cone (218207) is '
          'the registry\'s (tag 590). Physical, must land. Stock Mortal Cleave 22859\'s look (V CK_CLEAVE, SV 39).',
)

mortal_cleave_hit_218207 = resolve_copy(
    SPELL_MORTAL_CLEAVE_HIT, 'Mortal Cleave', School.NORMAL, 'Cleaved by Kromcrush.',
    f'{_D14}, CK6: the 8 yd 90 degree cone in front of him: 50% (heroic 70%) of the reference row times the Temper '
    '(TemperMult), the tank row on the tank, and Mortal Wound (218208) to each player hit. Registry tag 590. Copy of '
    'the resolve spell (Physical).',
    icon=_ICON_CLEAVE,
)

mortal_wound_218208 = _aura(
    spell_id=SPELL_MORTAL_WOUND, name='Mortal Wound', duration_ms=WOUND_MS, icon=_ICON_CLEAVE, debuff=True,
    desc='A wound that will not close.', aura_desc='Healing taken reduced by $s1%.',
    effects=[_pct_effect(AuraType.MOD_HEALING_PCT, -WOUND_HEALING_PCT, TARGET_UNIT_TARGET_ANY)],
    notes=f'{_D14}, CK6 and CK9 heroic: 50% less healing taken for 5 s (the Cleave\'s rider; a heroic Reaver\'s Mortal '
          'Strike every 10 s on its target). Not dispellable.',
)

temper_218209 = _aura(
    spell_id=SPELL_TEMPER, name='The Captain\'s Temper', duration_ms=-1, icon=_ICON_GENERIC, visual=CK_TEMPER,
    stacks=TEMPER_MAX_STACKS, desc='Every ogre of his squad that falls makes him angrier.',
    aura_desc='Damage done and attack speed increased.',
    effects=[_pct_effect(AuraType.MOD_DAMAGE_PERCENT_DONE, TEMPER_PCT, TARGET_UNIT_TARGET_ANY, _SCHOOL_MASK_ALL),
             _pct_effect(AuraType.MOD_MELEE_HASTE, TEMPER_PCT, TARGET_UNIT_TARGET_ANY)],
    notes=f'{_D14}, CK7: a stack each squad ogre dead (a Mastiff gives nothing), 12 at most: +5% damage and +5% attack '
          'speed a stack for the fight (his melee by the aura; his Cleave by the script\'s TemperMult, rule 2). Not '
          'dispellable or purgeable. V CK_TEMPER.',
)

# --- CK4 the chase ----------------------------------------------------------------------------------------------------

chase_blow_218226 = _script_hit(
    spell_id=SPELL_CHASE_BLOW, name='Get Da Little One', icon=_ICON_GENERIC, desc='Run down by the squad.',
    notes=f'{_D14}, CK4: a chaser\'s blow on the mark in place of its swing (at its swing timer): 30% (heroic 40%) of '
          'the reference row, the tank row on the tank, times the heroic Pack on a Mastiff (s7 #31 A (b)).',
)

# --- CK9 the squad's moves --------------------------------------------------------------------------------------------

dark_strike_218220 = _script_hit(
    spell_id=SPELL_DARK_STRIKE, name='Dark Strike', icon=_ICON_SHADOW, school=School.SHADOW,
    desc='A shadowed blow.',
    notes=f'{_D14}, CK9: a Captain on its target at 3 s, then every 8 s: 25% (heroic 35%) of the reference row, the '
          'tank row on the tank (s7 #31 A (b)).',
)

sunder_armor_218221 = _aura(
    spell_id=SPELL_SUNDER_ARMOR, name='Sunder Armor', duration_ms=SUNDER_MS, icon=_ICON_GENERIC, debuff=True,
    stacks=SUNDER_STACKS, desc='Sunders the target\'s armor.', aura_desc='Armor decreased by $s1.',
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=_AURA_MOD_RESISTANCE, base_points=-(SUNDER_ARMOR + 1),
                    die_sides=1, misc_value=_ARMOR_MASK, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_SCRIPT_PCT)],
    notes=f'{_D14}, CK9: a Reaver on its target at 2 s, then every 6 s: stock Sunder Armor 16145\'s values (-1,440 '
          'armor an application, 30 s; the five-stack cap is assumed, unverified), s7 #31 A (b).',
)

rend_218222 = spell(
    id=SPELL_REND, name='Rend', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=REND_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE,
                    base_points=REND_HUNDREDTHS[0] - 1, die_sides=1, amplitude=REND_TICK_MS,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_REFFLAT)],
    spell_icon_id=_ICON_GENERIC,
    notes=f'{_D14}, CK9: a Mastiff on its target at 2 s, then every 8 s: 3% (heroic 4%) of the reference row a second '
          'for 10 s (spell_dungeon_refflat_periodic: hundredths, heroic in MiscValueB), the tank row on the tank. '
          'Normal: one bleed, refreshed (the script resets the stack); heroic stacking (technical ceiling 20). Not '
          'dispellable.',
    raw_overrides=kit_raw('Tears the flesh.', '$s1 Physical damage every $t1 sec.', instant=True,
                          EffectMiscValueB_1=REND_HUNDREDTHS[1], CumulativeAura=REND_STACK_CEILING,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS | ATTR3_NOT_A_PROC,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
scripted_by(rend_218222, _REFFLAT_PERIODIC)

frostbolt_218223 = _kick_cast(
    spell_id=SPELL_FROSTBOLT, name='Frostbolt', cast_ms=FROSTBOLT_CAST_MS, school=School.FROST, icon=_ICON_FROST,
    desc='Launches a bolt of frost at the enemy.',
    notes=f'{_D14}, CK9: the Mage-Lord at a random player at 3 s, then every 8 s: a 2.5 s cast, 30% of the reference '
          'row (the tank row on the tank). Kickable; second on the bots\' interrupt list.',
)

frostbolt_h_218224 = _kick_cast(
    spell_id=SPELL_FROSTBOLT_H, name='Frostbolt', cast_ms=FROSTBOLT_CAST_MS, school=School.FROST, icon=_ICON_FROST,
    slow=True, desc='Launches a bolt of frost at the enemy.',
    notes=f'{_D14}, CK9 heroic: as 218223 at 50%, and 50% slower for 4 s (the slow\'s size is unruled: designer '
          'question).',
)

flamestrike_hit_218225 = resolve_copy(
    SPELL_FLAMESTRIKE_HIT, 'Flamestrike', School.FIRE, 'Engulfed in flames.',
    f'{_D14}, CK5 and CK9 heroic: the Mage-Lord\'s 6 yd circle under a random player after 2 s: 50% (heroic 70%) of '
    'the reference row, the tank row on the tank. Registry tag 589. Copy of the resolve spell (Fire).',
    icon=_ICON_FIRE,
)

shadow_shock_218227 = _kick_cast(
    spell_id=SPELL_SHADOW_SHOCK, name='Shadow Shock', cast_ms=SHADOW_SHOCK_CAST_MS, school=School.SHADOW,
    icon=_ICON_SHADOW, desc='Blasts the target with shadow.',
    notes=f'{_D14}, CK9 heroic: a Captain at a random player at 6 s, then every 12 s: a 2 s cast, 60% of the '
          'reference row (the tank row on the tank). Kickable; third on the bots\' interrupt list.',
)

shout_bar_218228 = _bar(
    spell_id=SPELL_SHOUT_BAR, name='Demoralizing Shout', cast_ms=SHOUT_CAST_MS, school=School.NORMAL,
    icon=_ICON_GENERIC, desc='A Gordok Captain bellows.',
    notes=f'{_D14}, CK9 heroic: a Captain at 8 s, then every 15 s: a 2 s bar under a 10 yd purple circle (registry, '
          'tag 593); at its end every player within 10 yd gets Demoralized (218229). Must land.',
)

demoralized_218229 = _aura(
    spell_id=SPELL_DEMORALIZED, name='Demoralizing Shout', duration_ms=DEMORALIZED_MS, icon=_ICON_GENERIC,
    debuff=True, desc='Demoralized.', aura_desc='Damage done reduced by $s1%.',
    effects=[_pct_effect(AuraType.MOD_DAMAGE_PERCENT_DONE, -DEMORALIZED_PCT, TARGET_UNIT_TARGET_ANY,
                         _SCHOOL_MASK_ALL)],
    notes=f'{_D14}, CK9 heroic: 25% less damage done for 10 s. Not dispellable.',
)

flamestrike_patch_218230 = resolve_copy(
    SPELL_FLAMESTRIKE_PATCH, 'Flamestrike', School.FIRE, 'The ground burns.',
    f'{_D14}, CK9 heroic: a Flamestrike leaves its 6 yd patch for 15 s, a tick a second: 20% of the reference row, the '
    'tank row on the tank. Registry tag 594. Copy of the resolve spell (Fire).',
    icon=_ICON_FIRE,
)

reaver_cleave_bar_218231 = _bar(
    spell_id=SPELL_REAVER_CLEAVE_BAR, name='Cleave', cast_ms=REAVER_CLEAVE_CAST_MS, school=School.NORMAL,
    icon=_ICON_CLEAVE, visual=CK_CLEAVE, desc='A Gordok Reaver raises its axe.',
    notes=f'{_D14}, CK9 heroic: a Reaver at 7 s, then every 12 s: a 2 s bar facing its target; the 8 yd 90 degree '
          'cone (218232) is the registry\'s (tag 592). Must land (a stun stops it and the cone goes).',
)

reaver_cleave_hit_218232 = resolve_copy(
    SPELL_REAVER_CLEAVE_HIT, 'Cleave', School.NORMAL, 'Cleaved by a Gordok Reaver.',
    f'{_D14}, CK9 heroic: the 8 yd 90 degree cone in front of a Reaver: 60% of the reference row, the tank row on the '
    'tank. Registry tag 592. Copy of the resolve spell (Physical).',
    icon=_ICON_CLEAVE,
)

tendon_rip_218233 = _aura(
    spell_id=SPELL_TENDON_RIP, name='Tendon Rip', duration_ms=TENDON_RIP_MS, icon=_ICON_GENERIC, debuff=True,
    desc='Hamstrung by a Mastiff.', aura_desc='Movement speed reduced by $s1%.',
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DECREASE_SPEED,
                    base_points=-(TENDON_RIP_PCT + 1), die_sides=1, mechanic=_MECHANIC_SNARE,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    notes=f'{_D14}, CK9 heroic: a Mastiff\'s bite (with each Rend): the player is 50% slower for 6 s. Not '
          'dispellable.',
)

pack_218234 = _aura(
    spell_id=SPELL_PACK, name='Pack', duration_ms=-1, icon=_ICON_GENERIC, stacks=PACK_STACK_CEILING,
    desc='Hunting as a pack.', aura_desc='Damage done increased by $s1%.',
    effects=[_pct_effect(AuraType.MOD_DAMAGE_PERCENT_DONE, PACK_PCT, TARGET_UNIT_TARGET_ANY, _SCHOOL_MASK_ALL)],
    notes=f'{_D14}, CK9 heroic: on a Mastiff, a stack for each other living Mastiff within 10 yd (the script recounts '
          'every second): +10% damage a stack (its swings by the aura; its chase blows by the script).',
)

fire_blast_218235 = _script_hit(
    spell_id=SPELL_FIRE_BLAST, name='Fire Blast', icon=_ICON_FIRE, school=School.FIRE, desc='Blasted with fire.',
    notes=f'{_D14}, CK9 heroic: the Mage-Lord at a random player at 5 s, then every 10 s: 30% of the reference row, '
          'the tank row on the tank.',
)

patch_look_218236 = _look(
    spell_id=SPELL_PATCH_LOOK, name='Flamestrike', visual=KG_FLAME_PATCH, icon=_ICON_FIRE, school=School.FIRE,
    aura_ms=PATCH_MS,
    notes=f'{_D14}, CK9 heroic: the burning patch on its Burning Patch 301715 for 15 s (V KG_FLAME_PATCH, SV 90900), '
          'under the registry\'s orange circle. Look only.',
)

# --- HM14 Da Court, round 3 and the final round -----------------------------------------------------------------------

_COURT = (f'{_D14}, Da Court HM14 (MOVE_KROMCRUSH_ORDERS): 90% of the reference row in the hard mode (70% otherwise), '
          'the tank row on the tank; no Weakened (s7 #30 A).')

court_stomp_hit_218240 = resolve_copy(
    SPELL_COURT_STOMP_HIT, 'Stomp!', School.NORMAL, 'Stomped by a Gordok Reaver.',
    f'{_COURT} "Stomp!": a 10 yd circle round the Reaver. Registry tag 633. Copy of the resolve spell (Physical).',
    icon=_ICON_STOMP,
)
court_close_in_hit_218241 = resolve_copy(
    SPELL_COURT_CLOSE_IN_HIT, 'Close In!', School.NORMAL, 'Caught too far from the Reaver.',
    f'{_COURT} "Close in!": everything in the circle beyond 8 yd of the Reaver. Registry tag 634. Copy of the resolve '
    'spell (Physical).',
    icon=_ICON_GENERIC,
)
court_split_hit_218242 = resolve_copy(
    SPELL_COURT_SPLIT_HIT, 'Split!', School.NORMAL, 'Split by a Gordok Reaver.',
    f'{_COURT} "Split!": two 60 degree, 15 yd cones, the Reaver\'s front and back (s7 #31 A (g)). Registry tag 635. '
    'Copy of the resolve spell (Physical).',
    icon=_ICON_CLEAVE,
)
court_charge_hit_218243 = resolve_copy(
    SPELL_COURT_CHARGE_HIT, 'Charge!', School.NORMAL, 'Run down by a charging Reaver.',
    f'{_COURT} "Charge!": an 8 yd lane from the Reaver on the edge through the middle to the far edge. Registry tag '
    '636. Copy of the resolve spell (Physical).',
    icon=_ICON_GENERIC,
)

court_sign_stomp_218244 = _look(
    spell_id=SPELL_COURT_SIGN_STOMP, name='Stomp!', visual=HM_SIGN_RED, aura_ms=COURT_SIGN_MS,
    notes=f'{_D14}, Da Court HM14: "Stomp!" over its Reaver as it is shouted (red, 1 s). Look only.',
)
court_sign_close_in_218245 = _look(
    spell_id=SPELL_COURT_SIGN_CLOSE_IN, name='Close In!', visual=HM_SIGN_BLUE, aura_ms=COURT_SIGN_MS,
    notes=f'{_D14}, Da Court HM14: "Close in!" over its Reaver as it is shouted (blue, 1 s). Look only.',
)
court_sign_split_218246 = _look(
    spell_id=SPELL_COURT_SIGN_SPLIT, name='Split!', visual=HM_SIGN_GREEN, aura_ms=COURT_SIGN_MS,
    notes=f'{_D14}, Da Court HM14: "Split!" over its Reaver as it is shouted (green, 1 s). Look only.',
)
court_sign_charge_218247 = _look(
    spell_id=SPELL_COURT_SIGN_CHARGE, name='Charge!', visual=HM_SIGN_WHITE, aura_ms=COURT_SIGN_MS,
    notes=f'{_D14}, Da Court HM14: "Charge!" over its Reaver as it is shouted (white, 1 s). Look only.',
)

court_jump_in_218248 = _look(
    spell_id=SPELL_COURT_JUMP_IN, name='Leap', visual=KG_LEAP,
    notes=f'{_D14}, Da Court HM14: a Reaver\'s leap from the owner to its spot (V KG_LEAP, SV 12500). Look only.',
)
court_jump_out_218249 = _look(
    spell_id=SPELL_COURT_JUMP_OUT, name='Leap', visual=_SV_JUMP_OUT,
    notes=f'{_D14}, Da Court HM14: a Reaver\'s leap back out (SV 867). Look only.',
)
court_stomp_look_218250 = _look(
    spell_id=SPELL_COURT_STOMP_LOOK, name='Stomp!', visual=_SV_SMASH, icon=_ICON_STOMP,
    notes=f'{_D14}, Da Court HM14: a Reaver\'s stomp at its strike (SV 8083). Look only.',
)
court_split_look_218251 = _look(
    spell_id=SPELL_COURT_SPLIT_LOOK, name='Split!', visual=CK_CLEAVE, icon=_ICON_CLEAVE,
    notes=f'{_D14}, Da Court HM14: a Reaver\'s swing at its strike (SV 39). Look only.',
)
