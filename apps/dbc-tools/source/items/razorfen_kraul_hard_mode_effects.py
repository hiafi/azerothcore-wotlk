"""
The Razorfen Kraul hard mode item effects (the Razorfen Kraul gear stage, RKG-HM; HANDOFF section 4.3; designer text:
docs/dungeons/razorfen-kraul-rework.md ## Loot, "Hard mode: Charlga Razorflank, The Plagued Well", approved, ruling
36): Jawbone of the Risen Crone, Bulwark of the Boar God and Vial of Tainted Blood. The items are
razorfen_kraul_hard_mode.py; the list effects are razorfen_kraul_effects.py (RKG-FX).

Every damage number is potency (user rule: everything on potency), so nothing in the scripts sizes a hit. The Tainted
Well's tick grows with the item level, so the Jawbone is `scale="budget"` on its item: every tier above the hard mode
ladder's 71 carries its own copies (lib/item_spell_copies.py) of the Equip aura and of the well (its `pot_text()`
and `$<id>` tokens), and the script casts its tier's copy (ItemSpellCopies::Resolve). A percent, a radius, a duration
or a cooldown never grows (G9 A): Swollen's damage done and model scale, the Vial's damage done and its burn's share of
health are the same on every tier, so the Bulwark and the Vial carry no number that grows and are one spell family for
every tier (no copies; a player holding two tiers of the Vial shares one cooldown). The scripts are
modules/mod-dungeon-bosses src/RazorfenKraul/razorfen_kraul_hard_mode_items.cpp (ids mirrored in
RazorfenKraulHardModeItemsLogic.h). No creature: the well is a ground look (a dynobject with a stock look), so
creature 301365 stays spare.

Ids: the `razorfen_kraul_items` reservation 218660-218759 (source/ids.yaml); the hard mode items take 218690-218719,
this file 218690-218695.

  218690  Jawbone of the Risen Crone  Equip: a passive DUMMY proc aura. Landed harmful magic and none class spells
                                   (no periodic tick), damage type, hit phase (U12 A), 20%, 10 sec internal cooldown
                                   (longer than the 8 sec well: one well per wearer).
                                   spell_rfk_item_jawbone_of_the_risen_crone: one roll per cast, the target alive,
                                   attackable, in combat, not under a breakable crowd control, never player side, no
                                   well of this wearer still open; then the tier's 218691 at the target's position (the
                                   spot at the proc, it never follows). Scaled (budget).
  218691  Tainted Well             the well: 8 sec, 5 yd ground zone (PERSISTENT_AREA_AURA PERIODIC_DAMAGE, the
                                   dynobject enemy side), Shadow every 1 sec, spell power potency 30 a tick.
                                   spell_rfk_item_tainted_well keeps enemies alive, attackable, in combat, not under a
                                   breakable crowd control, never player side and in sight of the well.
                                   IGNORE_LINE_OF_SIGHT (the script checks the well's sight).
  218692  Bulwark of the Boar God  Equip: a passive PROC_TRIGGER_SPELL aura that casts 218693. Taken melee swings and
                                   abilities, hit mask BLOCK, no phase mask (Dire Maul R m1), 20%, 5 sec internal
                                   cooldown. Data only.
  218693  Swollen                  10 sec on the wearer: model scale +20% (MOD_SCALE) and damage done +5% in every
                                   school (MOD_DAMAGE_PERCENT_DONE); no stack, a new proc refreshes it.
  218694  Vial of Tainted Blood    Use (2 min, off the GCD): 20 sec on the wearer, damage done +15% in every school.
                                   A positive spell (bots press it). spell_rfk_item_vial_of_tainted_blood: when the
                                   buff has landed, the wearer's event queue casts 218695 on the wearer one update
                                   later (never inside the aura callback).
  218695  Tainted Blood            the burn: 20 sec on the wearer, 2% of maximum health every 2 sec
                                   (PERIODIC_DAMAGE_PERCENT; 20% in all). A debuff with no dispel type, NO_IMMUNITIES
                                   (Divine Shield, Ice Block and Cloak of Shadows neither refuse nor purge it),
                                   NO_AURA_CANCEL, its own aura: clicking the damage buff off leaves it running (G12 A).
                                   Physical school: no partial resist and no school ward shrinks it.
  218696-218719  spare

**Sizing** (the Zul'Gurub hard mode method, G-1 C, as Dire Maul's and Wailing Caverns'): an effect is worth
HARD_MODE_EFFECT_BUDGET (1.5) times the stat budget the 0.7 effect discount took off its item: 0.3 x the 71 Epic
item's full stat points (79.66 x the slot multiplier: 1.0 for the staff, 0.5625 for the shield and the trinket) x 0.1%
of output a point, at 1,160 spell power, level 60, damaging spells 2/3 a sec. So 3.6% of output on the staff and 2.0%
on the shield and the trinket.
- Jawbone of the Risen Crone: about 97 DPS (of 2,700). One well every 17.5 sec (10 sec cooldown, then 7.5 sec at 20%
  of 2/3 casts a sec), 8 ticks of about 218 on one target, about 1,740 a well, about 99 DPS on one target (more in a
  pack: every enemy in combat in the 5 yd circle takes it).
- Bulwark of the Boar God: Swollen's +5% at about 43% uptime (a tank blocking 0.3 hits a sec: one proc every 21.7 sec,
  a proc 5 to 10 sec after the last refreshes it), about +2.1% of the tank's damage on average.
- Vial of Tainted Blood: +15% for 20 sec every 2 min, +2.5% on average, about 1.25 times the budget: the burn (20% of
  maximum health over the 20 sec, a healer's 70 HPS at 7,000 health) is the price of the extra quarter. A strict
  budget is 12% (10% rounded): a designer question in the STAGE-RKG-HM report.
The numbers are in the STAGE-RKG-HM report; lib/test_razorfen_kraul_hard_mode_items.py recomputes them from the data.

Rules (HANDOFF section 4): damage reaches enemies already in combat only, never one under a crowd control damage
breaks, never a player side unit; a cast rolls once (the script's CastStamp guard); every payout carries
SUPPRESS_CASTER_PROCS (and the burn SUPPRESS_TARGET_PROCS: the wearer's own taken procs never feed on it), so none
feeds a proc; item auras get no Proc Chance. Nothing is cast inside an engine callback: the burn waits one update on
the wearer's own event queue, which rechecks the map. Damage done and damage over time: the Vial's +15% and
Swollen's +5% raise every direct hit landed while they last; a damage over time cast in the window keeps the bonus for
its whole duration (it snapshots at application, AuraEffect::CalculateAmount, as a heal over time does) and one cast
before the window does not gain; a ground zone's tick (the Tainted Well, any dynobject damage) takes the bonus when it
lands. None of the looks were checked in game.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import pot_text, procs_on, scripted_by, spell

_TEXT_MASKS = {
    'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '',
    'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712190,
}

# Implicit targets (SharedDefines.h Targets)
_TARGET_UNIT_CASTER = 1
_TARGET_DEST_DYNOBJ_ENEMY = 28
_TARGET_DEST_DEST = 87

_ATTR0_PASSIVE = 0x00000040
_ATTR0_AURA_IS_DEBUFF = 0x04000000
_ATTR0_NO_IMMUNITIES = 0x20000000
_ATTR0_NO_AURA_CANCEL = 0x80000000
_ATTR1_NO_REFLECTION = 0x00000080
_ATTR2_IGNORE_LINE_OF_SIGHT = 0x00000004
_ATTR2_CANT_CRIT = 0x20000000
_ATTR3_SUPPRESS_CASTER_PROCS = 0x00010000
_ATTR3_SUPPRESS_TARGET_PROCS = 0x00020000

_DMG_CLASS_MAGIC = 1
_SCHOOL_MASK_ALL = 127

# spell_proc (SpellMgr.h)
_PROC_FLAG_TAKEN_MELEE_AUTO_ATTACK = 0x00000008
_PROC_FLAG_TAKEN_SPELL_MELEE_DMG_CLASS = 0x00000020
_PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_NEG = 0x00001000
_PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x00010000
_PROC_SPELL_TYPE_DAMAGE = 0x1
_PROC_SPELL_PHASE_HIT = 0x2
_PROC_HIT_NORMAL_OR_CRITICAL = 0x1 | 0x2
_PROC_HIT_BLOCK = 0x40          # partial or full block

# Landed harmful magic and none class spells, no periodic tick (0x11000; the Eye of Immol'thar's and the Fragment of
# Nightmare's mask): "your damaging spells" (U12 A).
_HARMFUL_SPELLS = _PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG | _PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_NEG
# Taken melee swings and abilities (0x28).
_TAKEN_MELEE = _PROC_FLAG_TAKEN_MELEE_AUTO_ATTACK | _PROC_FLAG_TAKEN_SPELL_MELEE_DMG_CLASS

# Stock looks and icons, read from Spell.dbc by spell (none checked in game yet).
_SV_VOID_ZONE = 10401           # Void Zone 30533: a dark shadow pool on the ground (the well)
_ICON_VOID_ZONE = 1939          # Void Zone 30533
_SV_ENLARGE = 905               # Enlarge 24109: a growth (scale and damage done, Swollen's own shape)
_ICON_ENLARGE = 63              # Enlarge 24109
_SV_BLOOD_FURY = 47             # Blood Fury 20572: a red surge on the drinker
_ICON_BLOOD_FURY = 1662         # Blood Fury 20572
_SV_TAINTED_BLOOD = 5599        # Tainted Blood 20429: a stock tainted blood debuff (the burn)
_ICON_TAINTED_BLOOD = 153       # Tainted Blood 20429

# G-1 C (Zul'Gurub, user 2026-12-03): every hard mode effect is worth 1.5 times the stat budget its 0.7 discount
# removed (module docstring, Sizing).
HARD_MODE_EFFECT_BUDGET = 1.5

# Jawbone of the Risen Crone (G16 A)
_JAWBONE_CHANCE, _JAWBONE_ICD_MS = 20.0, 10000     # the cooldown outlasts the well: one well per wearer
_WELL_MS = 8000                 # the doc: "for 8 sec"
_WELL_RADIUS = 5.0              # G16 A: 5 yd (the doc gives none)
_WELL_TICK_MS = 1000            # G16 A: a tick every 1 sec
_WELL_POTENCY = 30.0            # a tick (time basis = the tick)
# Bulwark of the Boar God
_BULWARK_CHANCE, _BULWARK_ICD_MS = 20.0, 5000      # a cooldown under Swollen's 10 sec, so a block can refresh it
_SWOLLEN_MS = 10000             # the doc: "for 10 sec"
_SWOLLEN_DAMAGE_PCT = 5         # G9 A: a percent, every tier
_SWOLLEN_SCALE_PCT = 20         # "larger": +20% model scale
# Vial of Tainted Blood (G12 A)
_VIAL_COOLDOWN_MS = 120000      # the doc: "2 min cooldown"
_VIAL_MS = 20000                # the doc: "For 20 sec"
_VIAL_DAMAGE_PCT = 15           # G9 A: a percent, every tier (module docstring, Sizing)
_BURN_TICK_MS = 2000
_BURN_PCT = 2                   # of maximum health a tick: 20% over the 20 sec


def _raw(desc: str = '', aura_desc: str = '', spell_level: int = 0, **more) -> dict:
    return {'SpellClassSet': 0, 'EquippedItemClass': -1, 'SpellLevel': spell_level, 'CastingTimeIndex': 1,
            'Description_Lang_enUS': desc, 'AuraDescription_Lang_enUS': aura_desc, **_TEXT_MASKS, **more}


def _equip_aura(spell_id: int, name: str, school: int, effect: Effect, desc: str, icon: int, notes: str, *,
                proc_type_mask: int, proc_chance: int) -> object:
    """A passive Equip aura on the wearer (an item's equip spell) with one effect and its proc columns."""
    return spell(
        id=spell_id, name=name, school=school, attributes=_ATTR0_PASSIVE, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=[effect], spell_icon_id=icon, notes=notes,
        raw_overrides=_raw(desc, ProcTypeMask=proc_type_mask, ProcChance=proc_chance),
    )


# =====================================================================================================================
# Hard mode: Charlga Razorflank, The Plagued Well

# --- Jawbone of the Risen Crone (staff, Equip) -----------------------------------------------------------------------

tainted_well_218691 = spell(
    id=218691, name='Tainted Well', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=_WELL_MS,
    effects=[Effect(type=EffectType.PERSISTENT_AREA_AURA, apply_aura=AuraType.PERIODIC_DAMAGE,
                    amplitude=_WELL_TICK_MS, sp_potency=_WELL_POTENCY, potency_kind='periodic',
                    implicit_target_a=_TARGET_DEST_DEST, implicit_target_b=_TARGET_DEST_DYNOBJ_ENEMY,
                    radius_yards=_WELL_RADIUS)],
    spell_icon_id=_ICON_VOID_ZONE,
    notes='Razorfen Kraul hard mode, Jawbone of the Risen Crone: the Tainted Well, cast by the wearer (triggered) from '
          'spell_rfk_item_jawbone_of_the_risen_crone at the target\'s position at the proc (TARGET_DEST_DEST / '
          'TARGET_DEST_DYNOBJ_ENEMY: it stays where the target stood). A 5 yd ground zone for 8 s (G16 A), Shadow '
          'damage every 1 s to each enemy standing in it, uncapped. Spell power potency 30 a tick (time basis = the '
          'tick): about 218 a tick, 1,740 a well on one target at 1,160 spell power, level 60. A dynobject tick adds '
          'the wearer\'s spell power when it lands (AuraEffect::HandlePeriodicDamageAurasTick). DefenseType MAGIC '
          '(spell crit, no armor). spell_rfk_item_tainted_well (DoCheckAreaTarget) keeps only enemies alive, '
          'attackable, in combat, not under a crowd control damage breaks, never a player or a unit a player controls, '
          'and in sight of the well (IGNORE_LINE_OF_SIGHT: the cast at the spot never fails on the wearer\'s sight, so '
          'the script checks the dynobject\'s; Stockade m1); a unit that stops passing loses the aura at the next '
          'target update. NO_REFLECTION, SUPPRESS_CASTER_PROCS (its ticks feed no proc). Charlga\'s own tainted pools '
          '(the build) are another thing: nothing shared. Look: stock Void Zone 30533 (SV 10401, a dark shadow pool), '
          'icon 1939.',
    raw_overrides=_raw('Deals {pot1} Shadow damage every $t1 sec to enemies in combat standing in the well.',
                       'Taking Shadow damage every $t1 sec.', spell_level=1, DefenseType=_DMG_CLASS_MAGIC,
                       SpellVisualID_1=_SV_VOID_ZONE, AttributesEx=_ATTR1_NO_REFLECTION,
                       AttributesEx2=_ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)
scripted_by(tainted_well_218691, 'spell_rfk_item_tainted_well')

jawbone_of_the_risen_crone_218690 = _equip_aura(
    218690, 'Jawbone of the Risen Crone', School.SHADOW,
    Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, implicit_target_a=_TARGET_UNIT_CASTER),
    'Your damaging spells have a chance to open a Tainted Well under the target for $218691d, dealing '
    + pot_text(tainted_well_218691) + ' Shadow damage every $218691t1 sec to enemies in combat within $218691a1 yd '
    'of it.',
    _ICON_VOID_ZONE,
    'Razorfen Kraul hard mode, Jawbone of the Risen Crone (Charlga Razorflank, The Plagued Well, staff), the Equip: a '
    'passive aura with a proc (G16 A). Effect 1 DUMMY, no number. spell_proc: landed harmful magic and none class '
    'spells (0x11000, no periodic tick), damage type, hit phase (U12 A: a damage over time\'s application with no '
    'initial hit does not roll), normal or critical, 20%, 10 s internal cooldown (longer than the 8 s well, so at '
    'most one well per wearer is open): at 2/3 damaging casts a second, one well every 17.5 s. '
    'spell_rfk_item_jawbone_of_the_risen_crone: one roll per cast (a multi-target spell opens one well), the target '
    'alive, attackable, in combat, not under a crowd control damage breaks and never player side, and no well of '
    'this wearer still open; then the tier\'s 218691 at the target\'s position at the proc. Item auras get no Proc '
    'Chance. scale="budget": each tier above 71 carries its own aura and well.',
    proc_type_mask=_HARMFUL_SPELLS, proc_chance=int(_JAWBONE_CHANCE),
)
procs_on(jawbone_of_the_risen_crone_218690, proc_flags=_HARMFUL_SPELLS, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=_JAWBONE_CHANCE,
         cooldown_ms=_JAWBONE_ICD_MS)
scripted_by(jawbone_of_the_risen_crone_218690, 'spell_rfk_item_jawbone_of_the_risen_crone')

# --- Bulwark of the Boar God (shield, Equip) -------------------------------------------------------------------------

swollen_218693 = spell(
    id=218693, name='Swollen', school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_SWOLLEN_MS,
    effects=[
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE,
               base_points=_SWOLLEN_DAMAGE_PCT - 1, misc_value=_SCHOOL_MASK_ALL, implicit_target_a=_TARGET_UNIT_CASTER),
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_SCALE, base_points=_SWOLLEN_SCALE_PCT - 1,
               implicit_target_a=_TARGET_UNIT_CASTER),
    ],
    spell_icon_id=_ICON_ENLARGE,
    notes='Razorfen Kraul hard mode, Bulwark of the Boar God: Swollen, cast by the wearer (triggered by 218692) on '
          'itself. 10 s: damage done +5% in every school (MOD_DAMAGE_PERCENT_DONE, BasePoints 4 + DieSides 1, misc '
          '127) and model scale +20% (MOD_SCALE). No stack (CumulativeAura 0): a new proc by the same wearer refreshes '
          'the duration (Aura::Refresh). Charlga\'s heroic Swollen stacks without a cap; this one never stacks and is '
          'a different spell (nothing shared). Percents: the same on every tier (G9 A). Percent damage-done auras '
          'multiply with the wearer\'s others (Systems.md section 7: Unit::SpellDamagePctDone and the melee path '
          'multiply every MOD_DAMAGE_PERCENT_DONE aura), so Swollen is its own multiplier, not added to a talent\'s. A '
          'visible positive buff (cancelable). SUPPRESS_CASTER_PROCS. Look: stock Enlarge 24109 (SV 905, the same '
          'scale and damage done shape), icon 63.',
    raw_overrides=_raw('Increases damage done by $s1% and size by $s2% for $d.',
                       'Damage done increased by $s1%. Swollen.', spell_level=1, SpellVisualID_1=_SV_ENLARGE,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

bulwark_of_the_boar_god_218692 = _equip_aura(
    218692, 'Bulwark of the Boar God', School.NATURE,
    Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL, base_points=0,
           trigger_spell=swollen_218693.id, implicit_target_a=_TARGET_UNIT_CASTER),
    'Blocking an attack has a chance to make you Swollen, increasing your size and your damage done by '
    '$218693s1% for $218693d.',
    _ICON_ENLARGE,
    'Razorfen Kraul hard mode, Bulwark of the Boar God (Charlga Razorflank, The Plagued Well, Strength tank shield), '
    'the Equip: a passive PROC_TRIGGER_SPELL aura that casts 218693 (TARGET_UNIT_CASTER, so the attacker the taken '
    'proc names is never the target). spell_proc: taken melee auto attacks and melee-class spells (0x28), BLOCK '
    'outcomes only (0x40, partial or full), 20%, 5 s internal cooldown (under Swollen\'s 10 s, so a block may '
    'refresh it): at 0.3 blocks a second, one proc every 21.7 s and about 43% uptime. No SpellPhaseMask: taken '
    'flags sit outside REQ_SPELL_PHASE_PROC_FLAG_MASK, so a phase mask logs "won\'t be used" at boot (Dire Maul R '
    'm1). Item auras get no Proc Chance. Data only, no script; no number grows, so one spell for every tier.',
    proc_type_mask=_TAKEN_MELEE, proc_chance=int(_BULWARK_CHANCE),
)
procs_on(bulwark_of_the_boar_god_218692, proc_flags=_TAKEN_MELEE, hit_mask=_PROC_HIT_BLOCK, chance=_BULWARK_CHANCE,
         cooldown_ms=_BULWARK_ICD_MS)

# --- Vial of Tainted Blood (trinket, Use) ----------------------------------------------------------------------------

tainted_blood_218695 = spell(
    id=218695, name='Tainted Blood', school=School.NORMAL,
    attributes=_ATTR0_AURA_IS_DEBUFF | _ATTR0_NO_IMMUNITIES | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_VIAL_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE_PERCENT, amplitude=_BURN_TICK_MS,
                    base_points=_BURN_PCT - 1, implicit_target_a=_TARGET_UNIT_CASTER,
                    potency_excluded='a share of maximum health (the burn of a self Use), not a level curve')],
    spell_icon_id=_ICON_TAINTED_BLOOD,
    notes='Razorfen Kraul hard mode, Vial of Tainted Blood: the burn, cast by the wearer on itself '
          '(spell_rfk_item_vial_of_tainted_blood, from the wearer\'s event queue one update after the damage buff '
          'landed). 20 s, 2% of maximum health every 2 s (PERIODIC_DAMAGE_PERCENT, BasePoints 1 + DieSides 1; rounded '
          'up, AuraEffect::HandlePeriodicDamageAurasTick), 20% in all. G12 A: it cannot be dodged. No dispel type (no '
          'dispel or Mass Dispel removes it); AURA_IS_DEBUFF and NO_AURA_CANCEL (no right-click); NO_IMMUNITIES: an '
          'immune wearer still takes it and an immunity never purges it (Unit::IsImmunedToSpell, '
          'Unit::IsImmunedToDamage and SpellInfo::CanDispelAura honor it; the healer trinket REVIEW finding 3); its '
          'own aura, so clicking the damage buff off leaves it running; it can kill a wearer nobody heals. Physical '
          'school (RKG-R M1): no partial resist roll and no school ward (Shadow Ward) shrinks it '
          '(Unit::CalcAbsorbResist rolls resists for magic schools only); armor never applies (the percent branch of '
          'AuraEffect::HandlePeriodicDamageAurasTick runs no armor step); an all-school absorb (Power Word: Shield) '
          'still takes it, at the healer\'s cost. CANT_CRIT. '
          'A share of health is no level curve (potency_excluded) and no number grows (G9 A): one spell for every '
          'tier. SUPPRESS_CASTER_PROCS and SUPPRESS_TARGET_PROCS: the wearer\'s own procs never feed on it. Look: '
          'stock Tainted Blood 20429 (SV 5599), icon 153.',
    raw_overrides=_raw('Burns you for $s1% of your maximum health every $t1 sec for $d.',
                       'Losing $s1% of maximum health every $t1 sec.', spell_level=1,
                       SpellVisualID_1=_SV_TAINTED_BLOOD, AttributesEx2=_ATTR2_CANT_CRIT,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS | _ATTR3_SUPPRESS_TARGET_PROCS),
)

vial_of_tainted_blood_218694 = spell(
    id=218694, name='Vial of Tainted Blood', school=School.SHADOW, cast_time_ms=0, cooldown_ms=_VIAL_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_VIAL_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE,
                    base_points=_VIAL_DAMAGE_PCT - 1, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_BLOOD_FURY,
    notes='Razorfen Kraul hard mode, Vial of Tainted Blood (Charlga Razorflank, The Plagued Well, trinket), the Use: 2 '
          'min cooldown, off the GCD (StartRecoveryCategory and Time 0; Cooldown Haste never touches an item Use). 20 '
          's on the wearer: damage done +15% in every school (MOD_DAMAGE_PERCENT_DONE, BasePoints 14 + DieSides 1, '
          'misc 127; G9 A: the same on every tier, so one spell for every tier and two tiers share one cooldown). A '
          'positive spell with an APPLY_AURA effect (SpellInfo::IsPositive true: no effect here names the burn), so '
          'bots press it on boss and hard pulls (UseTrinketAction::UseTrinket), bot tanks too (the burn is no damage '
          'taken increase; G13 A). spell_rfk_item_vial_of_tainted_blood: once the buff has landed, the wearer\'s event '
          'queue casts the burn 218695 on the wearer one update later (never inside the aura callback), if the wearer '
          'is alive and in the world on the same map instance. A visible positive buff (cancelable: the burn stays). '
          'SUPPRESS_CASTER_PROCS. The build\'s heroic trigger item of the same name is another item (not equippable) '
          'with another spell. Look: stock Blood Fury 20572 (SV 47), icon 1662.',
    raw_overrides=_raw('Drink the tainted blood, increasing your damage done by $s1% for $d. The blood burns you for '
                       '$218695s1% of your maximum health every $218695t1 sec while it lasts.',
                       'Damage done increased by $s1%.', spell_level=1, SpellVisualID_1=_SV_BLOOD_FURY,
                       StartRecoveryCategory=0, StartRecoveryTime=0, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)
scripted_by(vial_of_tainted_blood_218694, 'spell_rfk_item_vial_of_tainted_blood')
