"""
The Razorfen Kraul list item effects (the Razorfen Kraul gear stage, RKG-FX; HANDOFF section 4.1; designer text:
docs/dungeons/razorfen-kraul-rework.md ## Loot, ruling 36): Volatile Flask (Roogug), Ramtusk's Broken Tusk (Overlord
Ramtusk) and Draught of the Boar God (Charlga Razorflank). The items that carry them are the two LIST files
(razorfen_kraul_trunk.py: the Flask and the Tusk; razorfen_kraul_warrens.py: the Draught); the hard mode effects are
razorfen_kraul_hard_mode_effects.py. No stock row on the list has a spell slot (HANDOFF 1.6): every effect is new.

The Flask and the Tusk are `scale="budget"` on the `vanilla_dungeon` ladder: the declared numbers are the Heroic tier's
(66 Epic, the ladder's effect reference); the Normal tier (the item's own level, 33 for the Flask, 34 for the Tusk,
Rare) and the three empowered tiers (76 / 86 / 96 Epic) carry copies (lib/item_spell_copies.py). The Flask's damage
grows through potency (the primary ratio), the Tusk's Haste rating on the secondary curve's ratio (Uldaman M1). The
Draught carries only percents (healing done, the burn's share of health; G9 A), so it is one spell family for every
tier (no copies; two tiers of the Draught share one cooldown). The scripts are modules/mod-dungeon-bosses
src/RazorfenKraul/razorfen_kraul_items.cpp (ids mirrored in RazorfenKraulItemsLogic.h); a script never casts a family
spell by its base id when a copy exists (the Flask and the Tusk are pure data on the payout side, so none does).

Ids: the `razorfen_kraul_items` reservation 218660-218759 (source/ids.yaml); the list effects take 218660-218689, this
file 218660-218665.

  218660  Volatile Flask           Equip: PROC_TRIGGER_SPELL -> 218661. Landed harmful magic and none class spells (no
                                   periodic tick), damage type, hit phase (U12 A: a damage over time's application
                                   with no initial hit does not roll), 20%, 15 sec internal cooldown (G4 A, the
                                   Lightning Rod's). spell_rfk_item_volatile_flask: one roll per cast, the wearer's own
                                   spell (not an item's), the enemy hit alive, attackable, in combat, not under a
                                   breakable crowd control, never player side.
  218661  Volatile Ignition        the payout: Fire, spell power potency 20 a tick, a tick every 2 sec for 6 sec, on
                                   the enemy hit; one per target per wearer, a new proc refreshes it; dispel type Magic.
  218662  Ramtusk's Broken Tusk    Equip: PROC_TRIGGER_SPELL -> 218663. Landed melee swings and melee abilities (G5 A:
                                   auto attacks included, ranged excluded), damage type, hit phase, 15%, 35 sec internal
                                   cooldown. spell_rfk_item_ramtusks_broken_tusk: one roll per cast (a cleave or a
                                   Whirlwind rolls once), the wearer's own hit.
  218663  Ramtusk's Fury           the payout: 10 sec on the wearer, Haste rating +50 (MOD_RATING, G10 A); a new proc
                                   refreshes it (no stack). Visible buff.
  218664  Blood of the Boar God    Draught of the Boar God's Use (2 min, off the GCD, G11 A): 15 sec on the wearer,
                                   healing done +10% (MOD_HEALING_DONE_PERCENT). A positive spell (bots press it).
                                   spell_rfk_item_draught_of_the_boar_god: when the buff has landed, the wearer's event
                                   queue casts 218665 on the wearer one update later (never inside the aura callback).
  218665  Boar God's Burn          the burn (G12 A): 15 sec on the wearer, 2% of maximum health every 3 sec
                                   (PERIODIC_DAMAGE_PERCENT; 10% in all). A debuff with no dispel type, NO_IMMUNITIES,
                                   NO_AURA_CANCEL, its own aura: clicking the healing buff off leaves it running.
                                   Physical school: no partial resist and no school ward shrinks it.
  218666-218689  spare

**Why flat chances, not procs per minute** (G4 A): docs/Systems.md section 5 makes every new proc a flat percent with
an internal cooldown; the internal cooldowns are the throttle against haste and cleaves.

**Sizing** (proposals, STAGE-RKG-FX report; the Zul'Gurub FX-1 method at the Heroic tier, the Wailing Caverns list
numbers on the same ladder and slot): an effect is worth about the stat budget the 0.7 effect discount took off its
item. On a 66 Epic trinket that is about 12.5 stat points (the Thunder Lizard's Horn's 100 Haste rating for 15 sec
every 2 min averages 12.5), at 0.1% of output a point about 1.25% of output, about 22-25 a second of a 2,000 output.
Potency at level 60 and about 600 spell power (lib/potency.py).
- Volatile Flask: one ignition every 22.5 sec (15 sec internal cooldown, then 7.5 sec at 20% of 2/3 damaging casts a
  second), 3 ticks of about 167, about 500 an ignition: about 22 damage a second.
- Ramtusk's Broken Tusk: one proc every 40.1 sec (35 sec internal cooldown, then 5.1 sec at 15% of 1.3 landed melee
  hits a second), 10 sec of +50 Haste rating: about 25% uptime, 12.5 rating on average (the Horn's).
- Draught of the Boar God: +10% healing done for 15 sec every 2 min, +1.25% on average (the budget). The burn (10% of
  maximum health over the 15 sec, about 47 health a second at 7,000 health) is half the Vial of Tainted Blood's 20%
  (razorfen_kraul_hard_mode_effects.py, the same 2% tick every 3 sec instead of 2): "burns you a little", against the
  hard mode Vial's +15% damage and bigger burn.
The numbers are in the STAGE-RKG-FX report; lib/test_razorfen_kraul_effects.py recomputes them from the data.

**Leveling caveat** (HANDOFF 4): a Normal copy scales by the tier ratio, budget(own level) / budget(66). The Flask's
Normal tick is potency 20 x 0.2942 = 5.9 (about 13 a tick at level 30 and 150 spell power, about 38 an ignition); the
Tusk's Normal Haste rating is 50 x 0.2885 = 14 (a level 30 player's rating buys more haste per point than a level 60
player's). The Draught's percents are the same at every level.

Rules (HANDOFF section 4): damage reaches enemies already in combat only, never one under a crowd control damage
breaks, never a player side unit; a cast rolls once (the scripts' CastStamp guard); every payout carries
SUPPRESS_CASTER_PROCS (and the burn SUPPRESS_TARGET_PROCS), so none feeds a proc; item auras get no Proc Chance. Haste
rating is spell haste too (docs/Systems.md section 3: it speeds casts and GCDs); a rating, not a percent buff, so it
joins no haste group. Healing done: MOD_HEALING_DONE_PERCENT is read when a heal is computed. A direct heal gains while
the buff lasts; a heal over time snapshots its tick at application (AuraEffect::CalculateAmount; the healer trinket
REVIEW's finding 2), so one cast in the window keeps +10% on every tick for its whole duration, even after the buff
ends, and one cast before the window gains nothing. Percent healing auras multiply with the wearer's others
(docs/Systems.md section 7: Unit::SpellHealingBonusDone multiplies every MOD_HEALING_DONE_PERCENT aura). None of the
looks were checked in game.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import pot_text, procs_on, scripted_by, spell

_TEXT_MASKS = {
    'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '',
    'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712190,
}

# Implicit targets (SharedDefines.h Targets)
_TARGET_UNIT_CASTER = 1
_TARGET_UNIT_TARGET_ENEMY = 6

_ATTR0_PASSIVE = 0x00000040
_ATTR0_AURA_IS_DEBUFF = 0x04000000
_ATTR0_NO_IMMUNITIES = 0x20000000
_ATTR0_NO_AURA_CANCEL = 0x80000000
_ATTR1_NO_REFLECTION = 0x00000080
_ATTR2_CANT_CRIT = 0x20000000
_ATTR3_SUPPRESS_CASTER_PROCS = 0x00010000
_ATTR3_SUPPRESS_TARGET_PROCS = 0x00020000

_DMG_CLASS_MAGIC = 1
_DISPEL_MAGIC = 1

# MOD_RATING mask CR_HASTE_MELEE | CR_HASTE_RANGED | CR_HASTE_SPELL (the stock haste rating auras' value, the Thunder
# Lizard's Horn's): on the secondary curve, so each tier's copy takes the secondary-curve ratio.
_HASTE_RATING_MASK = (1 << 17) | (1 << 18) | (1 << 19)

# spell_proc (SpellMgr.h)
_PROC_FLAG_DONE_MELEE_AUTO_ATTACK = 0x00000004
_PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS = 0x00000010
_PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_NEG = 0x00001000
_PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x00010000
_PROC_SPELL_TYPE_DAMAGE = 0x1
_PROC_SPELL_PHASE_HIT = 0x2
_PROC_HIT_NORMAL_OR_CRITICAL = 0x1 | 0x2

# Landed harmful magic and none class spells, no periodic tick (0x11000; the Lightning Rod's and the Jawbone's mask):
# "your damaging spells" (U12 A).
_HARMFUL_SPELLS = _PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG | _PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_NEG
# Landed melee swings and melee abilities, either hand (0x14; G5 A: ranged excluded).
_MELEE_HITS = _PROC_FLAG_DONE_MELEE_AUTO_ATTACK | _PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS

# Stock looks and icons, read from the client Spell.dbc by spell 2026-12-10 (none checked in game yet).
_SV_IMMOLATE = 46               # Immolate 348: a fire splash on the target and its burn
_ICON_IMMOLATE = 31             # Immolate 348
_ICON_ALCHEMISTS_STONE = 1595   # Alchemist's Stone 17619: an alchemist's trinket (the Flask's Equip)
_SV_HASTE = 1508                # Haste 13494: a stock haste rating buff's look
_ICON_GORE = 147                # Gore 4102 / Boar Charge 3385: a boar's tusk
_SV_DRINK_POTION = 147          # Drink Potion 3359: the drink
_ICON_BLOOD_PACT = 541          # Blood Pact 6307: blood
_SV_CORRUPTED_BLOOD = 7273      # Corrupted Blood 24328: a burning blood debuff
_ICON_CORRUPTED_BLOOD = 160     # Corrupted Blood 24328

# A triggered payout's range: far enough that the wearer's own target is always in it.
_PAYOUT_RANGE = 100.0

# Volatile Flask (G4 A)
_FLASK_CHANCE, _FLASK_ICD_MS = 20.0, 15000      # the Lightning Rod's
_IGNITION_MS = 6000                             # the doc: "over 6 sec"
_IGNITION_TICK_MS = 2000
_IGNITION_POTENCY = 20.0                        # a tick (time basis = the tick)
# Ramtusk's Broken Tusk (G5 A, G10 A)
_TUSK_CHANCE, _TUSK_ICD_MS = 15.0, 35000        # about 25% uptime at 1.3 landed melee hits a second
_FURY_MS = 10000                                # the doc: "for 10 sec"
_FURY_HASTE_RATING = 50
# Draught of the Boar God (G11 A, G12 A)
_DRAUGHT_COOLDOWN_MS = 120000                   # the doc: "2 min cooldown"
_DRAUGHT_MS = 15000                             # the doc: "for 15 sec"
_DRAUGHT_HEALING_PCT = 10                       # G9 A: a percent, every tier (module docstring, Sizing)
_BURN_TICK_MS = 3000
_BURN_PCT = 2                                   # of maximum health a tick: 10% over the 15 sec


def _raw(desc: str = '', aura_desc: str = '', spell_level: int = 0, **more) -> dict:
    return {'SpellClassSet': 0, 'EquippedItemClass': -1, 'SpellLevel': spell_level, 'CastingTimeIndex': 1,
            'Description_Lang_enUS': desc, 'AuraDescription_Lang_enUS': aura_desc, **_TEXT_MASKS, **more}


def _proc_trigger(trigger_spell: int) -> Effect:
    """A PROC_TRIGGER_SPELL aura on the wearer: the engine casts `trigger_spell` (the tier's copy) at the proc."""
    return Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=trigger_spell,
                  implicit_target_a=_TARGET_UNIT_CASTER)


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
# Roogug

# --- Volatile Flask (new trinket, Intellect, Equip) ------------------------------------------------------------------

volatile_ignition_218661 = spell(
    id=218661, name='Volatile Ignition', school=School.FIRE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=_PAYOUT_RANGE, duration_ms=_IGNITION_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, sp_potency=_IGNITION_POTENCY,
                    potency_kind='periodic', amplitude=_IGNITION_TICK_MS,
                    implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_IMMOLATE,
    notes='Razorfen Kraul list, Volatile Flask: the ignition, cast by the wearer (triggered by 218660) on the enemy '
          'its damaging spell hit. Fire, spell power potency 20 a tick (periodic, T 2 s: about 167 a tick at 66 and '
          '600 spell power), a tick every 2 s for 6 s (3 ticks, about 500 an ignition). One per target per wearer: a '
          'new proc by the same wearer refreshes it (no stack, CumulativeAura 0; the 15 s internal cooldown outlasts '
          'it anyway). Dispel type Magic. DefenseType MAGIC (spell crit, Fire resistance, no armor). 100 yd (a '
          'triggered cast still checks range). Visible on the enemy, not passive. NO_REFLECTION, SUPPRESS_CASTER_PROCS '
          '(its ticks feed no proc). scale="budget" on the Flask: each tier carries its own ignition. Roogug\'s own '
          'Vial of Phlogiston (his quest vial and his Pour) is another thing: nothing shared. Look: stock Immolate 348 '
          '(SV 46, a fire splash and burn), icon 31.',
    raw_overrides=_raw('Deals {pot1} Fire damage every $t1 sec for $d.', 'Burning: {pot1} Fire damage every $t1 sec.',
                       spell_level=1, DefenseType=_DMG_CLASS_MAGIC, DispelType=_DISPEL_MAGIC,
                       SpellVisualID_1=_SV_IMMOLATE, AttributesEx=_ATTR1_NO_REFLECTION,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

volatile_flask_218660 = _equip_aura(
    218660, 'Volatile Flask', School.FIRE, _proc_trigger(volatile_ignition_218661.id),
    'Your damaging spells have a chance to douse the target and ignite it, dealing '
    + pot_text(volatile_ignition_218661) + ' Fire damage every $218661t1 sec for $218661d.',
    _ICON_ALCHEMISTS_STONE,
    'Razorfen Kraul list, Volatile Flask (Roogug, new trinket, Intellect), the Equip (G4 A): a passive '
    'PROC_TRIGGER_SPELL aura that casts 218661 on the enemy hit. spell_proc: landed harmful magic and none class '
    'spells (0x11000; periodic ticks are not in the flags), damage type only, hit phase (U12 A: a damage over time\'s '
    'application with no initial hit does not roll), normal or critical, 20%, 15 s internal cooldown (the Lightning '
    'Rod\'s: one ignition every 22.5 s at 2/3 damaging casts a second). spell_rfk_item_volatile_flask: the wearer\'s '
    'own spell (not an item\'s), the enemy hit alive, attackable, in combat, not under a crowd control damage breaks '
    'and never a player or a unit a player controls; one roll per cast (an area spell rolls for its first such '
    'target). Item auras get no Proc Chance. scale="budget": the copy carries its own ignition and proc row.',
    proc_type_mask=_HARMFUL_SPELLS, proc_chance=int(_FLASK_CHANCE),
)
procs_on(volatile_flask_218660, proc_flags=_HARMFUL_SPELLS, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=_FLASK_CHANCE,
         cooldown_ms=_FLASK_ICD_MS)
scripted_by(volatile_flask_218660, 'spell_rfk_item_volatile_flask')

# =====================================================================================================================
# Overlord Ramtusk

# --- Ramtusk's Broken Tusk (new trinket, Strength, Equip) ------------------------------------------------------------

ramtusks_fury_218663 = spell(
    id=218663, name="Ramtusk's Fury", school=School.NORMAL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_FURY_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_RATING, base_points=_FURY_HASTE_RATING - 1,
                    misc_value=_HASTE_RATING_MASK, implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_GORE,
    notes='Razorfen Kraul list, Ramtusk\'s Broken Tusk: the buff, cast by the wearer (triggered by 218662) on itself '
          '(TARGET_UNIT_CASTER, so the enemy the proc names is never the target). 10 s: Haste rating +50 (MOD_RATING, '
          'the stock melee + ranged + spell haste mask 917504; BasePoints 49 + DieSides 1; G10 A, the Thunder '
          'Lizard\'s Horn way: about 5% at level 60). Spell haste: it shortens casts and every GCD (Systems.md section '
          '3). MOD_RATING on haste rides the secondary curve, so each tier\'s copy takes the secondary-curve ratio '
          '(the report and the test give the per-tier values). A rating, not a percent buff, so it joins no haste '
          'group. No stack (CumulativeAura 0): a new proc refreshes it (the 35 s internal cooldown outlasts it '
          'anyway). A visible positive buff, not passive. SUPPRESS_CASTER_PROCS. Look: stock Haste 13494 (SV 1508), '
          'Gore icon 147 (a boar\'s tusk).',
    raw_overrides=_raw('Increases haste rating by $s1 for $d.', 'Haste rating increased by $s1.', spell_level=1,
                       SpellVisualID_1=_SV_HASTE, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

ramtusks_broken_tusk_218662 = _equip_aura(
    218662, "Ramtusk's Broken Tusk", School.NORMAL, _proc_trigger(ramtusks_fury_218663.id),
    'Your melee hits have a chance to fill you with Ramtusk\'s Fury, increasing your haste rating by $218663s1 for '
    '$218663d.',
    _ICON_GORE,
    'Razorfen Kraul list, Ramtusk\'s Broken Tusk (Overlord Ramtusk, new trinket, Strength), the Equip (G5 A): a '
    'passive PROC_TRIGGER_SPELL aura that casts 218663 on the wearer. spell_proc: landed melee swings and melee '
    'abilities (0x14, either hand; ranged excluded), damage type, hit phase, normal or critical, 15%, 35 s internal '
    'cooldown (the throttle: attempts grow with haste and targets, Systems.md section 5): at 1.3 landed melee hits a '
    'second one proc every 40.1 s, about 25% uptime. spell_rfk_item_ramtusks_broken_tusk: the wearer\'s own hit (not '
    'an item\'s spell), the wearer alive; one roll per cast (a cleave or a Whirlwind rolls for its first target only; '
    'an auto attack is its own attempt). Item auras get no Proc Chance. scale="budget": the copy carries its own buff '
    'and proc row.',
    proc_type_mask=_MELEE_HITS, proc_chance=int(_TUSK_CHANCE),
)
procs_on(ramtusks_broken_tusk_218662, proc_flags=_MELEE_HITS, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=_TUSK_CHANCE,
         cooldown_ms=_TUSK_ICD_MS)
scripted_by(ramtusks_broken_tusk_218662, 'spell_rfk_item_ramtusks_broken_tusk')

# =====================================================================================================================
# Charlga Razorflank

# --- Draught of the Boar God (new trinket, Intellect (G3 A), Use) ----------------------------------------------------

boar_gods_burn_218665 = spell(
    id=218665, name="Boar God's Burn", school=School.NORMAL,
    attributes=_ATTR0_AURA_IS_DEBUFF | _ATTR0_NO_IMMUNITIES | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_DRAUGHT_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE_PERCENT, amplitude=_BURN_TICK_MS,
                    base_points=_BURN_PCT - 1, implicit_target_a=_TARGET_UNIT_CASTER,
                    potency_excluded='a share of maximum health (the burn of a self Use), not a level curve')],
    spell_icon_id=_ICON_CORRUPTED_BLOOD,
    notes='Razorfen Kraul list, Draught of the Boar God: the burn, cast by the wearer on itself '
          '(spell_rfk_item_draught_of_the_boar_god, from the wearer\'s event queue one update after the healing buff '
          'landed). 15 s, 2% of maximum health every 3 s (PERIODIC_DAMAGE_PERCENT, BasePoints 1 + DieSides 1; rounded '
          'up, AuraEffect::HandlePeriodicDamageAurasTick), 10% in all: half the hard mode Vial of Tainted Blood\'s 20% '
          '(the same 2% tick every 3 s instead of 2: "burns you a little"). G12 A: it cannot be dodged. No dispel type '
          '(no dispel or Mass Dispel removes it); AURA_IS_DEBUFF and NO_AURA_CANCEL (no right-click); NO_IMMUNITIES: '
          'an immune wearer still takes it and an immunity never purges it (Divine Shield, Ice Block, Cloak of '
          'Shadows; the healer trinket REVIEW finding 3); its own aura, so clicking the healing buff off leaves it '
          'running; it can kill a wearer nobody heals. Physical school (RKG-R M1): no partial resist roll and no '
          'school ward (Shadow Ward, Fire Ward) shrinks it (Unit::CalcAbsorbResist rolls resists for magic schools '
          'only); armor never applies (the percent branch of AuraEffect::HandlePeriodicDamageAurasTick runs no armor '
          'step); an all-school absorb (Power Word: Shield) still takes it, at the healer\'s cost. Its ticks are '
          'hasted like the Vial\'s burn (the wearer\'s spell haste shortens the tick; Q-HM1). CANT_CRIT. A share of '
          'health is no level curve (potency_excluded) and no number grows (G9 A): one spell for every tier. '
          'SUPPRESS_CASTER_PROCS and SUPPRESS_TARGET_PROCS: the wearer\'s own procs never feed on it. The Vial\'s '
          'burn 218695 is another spell: nothing shared. Look: stock Corrupted Blood 24328 (SV 7273), icon 160.',
    raw_overrides=_raw('Burns you for $s1% of your maximum health every $t1 sec for $d.',
                       'Losing $s1% of maximum health every $t1 sec.', spell_level=1,
                       SpellVisualID_1=_SV_CORRUPTED_BLOOD, AttributesEx2=_ATTR2_CANT_CRIT,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS | _ATTR3_SUPPRESS_TARGET_PROCS),
)

blood_of_the_boar_god_218664 = spell(
    id=218664, name='Blood of the Boar God', school=School.NATURE, cast_time_ms=0, cooldown_ms=_DRAUGHT_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_DRAUGHT_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_HEALING_DONE_PERCENT,
                    base_points=_DRAUGHT_HEALING_PCT - 1, implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_BLOOD_PACT,
    notes='Razorfen Kraul list, Draught of the Boar God (Charlga Razorflank, new trinket, Intellect under G3 A), the '
          'Use (G11 A): 2 min cooldown, off the GCD (StartRecoveryCategory and Time 0; Cooldown Haste never touches an '
          'item Use). 15 s on the wearer: healing done +10% (MOD_HEALING_DONE_PERCENT, BasePoints 9 + DieSides 1; G9 '
          'A: the same on every tier, so one spell for every tier and two tiers share one cooldown). A heal over time '
          'cast in the window keeps the bonus for its whole duration (it snapshots at application) and one cast before '
          'the window does not gain (module docstring). A positive spell with an APPLY_AURA effect '
          '(SpellInfo::IsPositive true: no effect here names the burn, no debuff attribute), so bots press it on boss '
          'and hard pulls (UseTrinketAction::UseTrinket); it carries no damage taken increase. '
          'spell_rfk_item_draught_of_the_boar_god: once the buff has landed, the wearer\'s event queue casts the burn '
          '218665 on the wearer one update later (never inside the aura callback), if the wearer is alive and in the '
          'world on the same map instance. A visible positive buff (cancelable: the burn stays). '
          'SUPPRESS_CASTER_PROCS. Look: stock Drink Potion 3359 (SV 147, the drink), Blood Pact icon 541.',
    raw_overrides=_raw('Drink the blood of the Boar God, increasing your healing done by $s1% for $d. The blood burns '
                       'you for $218665s1% of your maximum health every $218665t1 sec while it lasts.',
                       'Healing done increased by $s1%.', spell_level=1, SpellVisualID_1=_SV_DRINK_POTION,
                       StartRecoveryCategory=0, StartRecoveryTime=0, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)
scripted_by(blood_of_the_boar_god_218664, 'spell_rfk_item_draught_of_the_boar_god')
