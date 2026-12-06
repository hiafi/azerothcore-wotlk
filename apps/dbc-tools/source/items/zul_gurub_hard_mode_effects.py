"""
The Zul'Gurub hard mode item effects (designer text: docs/dungeons/zul-gurub-rework.md ## Loot, the six "Hard mode"
tables; the gear HANDOFF section 5.2). ZGG-FX1 declares the Jeklik, Venoxis and Mar'li items' effects; ZGG-FX2 appends
Thekal, Arlokk and Hakkar below the last section (ids 216450-216499).

Every hard mode item sits on the one-tier `raid_t1_hard_mode` ladder (81 Epic), so its effects are declared flat at 81:
no `scale=`, no per-tier copies, and a script casts the base ids. Every damage and healing number comes from potency
(user rule: everything on potency). The scripts are modules/mod-dungeon-bosses src/ZulGurub/hard_mode_items.cpp (ids
mirrored in ZulGurubHardModeItemsLogic.h, script names `spell_zg_item_<name>`); the look-only spiderling is
source/npcs/zul_gurub/hard_mode_items.py (creature 301340).

Ids: the `zul_gurub_items` reservation 216400-216499 (source/ids.yaml); FX-1's hard mode slice is 216420-216449.

  Jeklik
  216420  Hir'eek's Screech        Use (2 min, off the GCD): 10 sec on the wearer, immune to interrupt effects
                                   (MECHANIC_IMMUNITY, MECHANIC_INTERRUPT 26) and to spell pushback (REDUCE_PUSHBACK
                                   100). The stock Aura Mastery 64364 shape. Pure data.
  216421  Wings of Vengeance       Equip: a passive proc aura. Landed melee and ranged swings and abilities, 10%, 5 sec
                                   internal cooldown. spell_zg_item_wings_of_vengeance rolls once per cast and sends
                                   216422 at the target when it is an enemy in combat.
  216422  Vengeful Dive            Physical, attack power potency 50, no dodge, parry or block, split evenly among the
                                   target and the enemies in combat in an 8 yd line behind it, at most 5 in all
                                   (spell_zg_item_vengeful_dive picks the line and splits the damage; G-9 B).
  Venoxis
  216423  Hethiss's Shed Fang      Equip: a passive PROC_TRIGGER_SPELL aura, landed melee swings and abilities, 20%:
                                   216424 on the target. spell_zg_item_wound_on_hit rolls once per cast (a cleave
                                   poisons one enemy, ZGG-R m3), enemies in combat only (G-11 B).
  216424  Hethiss's Venom          Nature damage over time on the target, a tick every 4 sec for 16 sec, attack power
                                   potency 3 a tick a stack, up to 2 stacks, each proc refreshes (G-1 C).
  216425  Censer of Serenity       Equip: a passive proc aura. Landed direct heals, 20%, 10 sec internal cooldown.
                                   spell_zg_item_censer_of_serenity rolls once per cast: 216426 on the healed ally,
                                   216427 at its feet and 216432 on the wearer.
  216426  Serene Cleanse           removes one Poison effect from the healed ally. Pure data.
  216427  Blessed Ground           7 sec: an 8 yd ground circle at the healed ally (PERSISTENT_AREA_AURA, a look);
                                   a new circle replaces the old one. It outlasts the 6 sec pulse 216432 by a second, so
                                   the last pulse never finds the circle gone (ZGG-R2 m1).
  216428  Blessed Ground           the heal: spell power potency 5 (heal), T 2 sec (G-1 C: 2 pulses, not 3).
  Mar'li
  216429  Shadra's Spinneret       Use (2 min, off the GCD): 6 sec on the wearer, 40% less damage taken
                                   (MOD_DAMAGE_PERCENT_TAKEN -40, every school). Pure data.
  216430  Broodmother's Silk       Equip: a passive proc aura. Landed damaging spells (not periodic ticks), 15%, 11 sec
          Leggings                 internal cooldown. spell_zg_item_broodmothers_silk_leggings rolls once per cast and
                                   casts 216431 on the target.
  216431  Spiderling Bite          Nature damage over time on the target, a tick every 2 sec for 10 sec, spell power
                                   potency 30. spell_zg_item_spiderling_bite hatches the look-only spiderling (301340)
                                   beside the target, makes it bite on each tick and sends it away when the bite ends,
                                   the target dies or the wearer dies or leaves combat.
  216432  Blessed Ground           the pulse: a PERIODIC_DUMMY on the wearer every 3 sec for 6 sec, its own id so the
                                   circle's area aura reaching the wearer cannot replace it (ZGG-R M1).
                                   spell_zg_item_blessed_ground heals the 5 most injured group members in the circle
                                   with 216428 on each tick.
  216433-216449  spare (FX-1)
  Thekal (ZGG-FX2 from here)
  216450  Shirvallah's Oath        Equip: a passive PROC_TRIGGER_SPELL aura. Critical strikes (melee, ranged, spells,
                                   heals; no periodic tick), 100%, no internal cooldown: 216451 on the wearer.
                                   spell_zg_item_one_roll_per_cast lets one cast add one stack only.
  216451  Tiger's Blessing         +10 Haste rating a stack, 10 sec, up to 3 stacks, each crit adds one and refreshes.
  216452  Tiger's Rend             Equip: a passive proc aura. Landed melee swings and abilities, 20%, no internal
                                   cooldown. spell_zg_item_tigers_rend rolls once per cast: a stack of 216479 on the
                                   wearer; the third stack is spent at once on 216453 on the enemy hit (G-12 B).
  216453  Savage Rend              a Physical bleed (ignores armor), a tick every 3 sec for 18 sec, attack power
                                   potency 7; a new Rend replaces the old (no stacks on the target).
  Arlokk
  216454  Bethekk's Shroud         Equip: a passive aura with a proc (landed attacks) and a 1 sec clock.
                                   spell_zg_item_bethekks_shroud gives 216455 in combat once 20 sec have passed since
                                   the last ambush (G-13 B); the next landed attack spends it on 216456 or 216480,
                                   whichever attack power is higher (G-13 C).
  216455  Bethekk's Stalk          the ready buff (visible, in combat only, until spent or the Shroud comes off).
  216456  Bethekk's Ambush         Shadow, one enemy, attack power potency 145 (melee attack power).
  216457  Mark of Arlokk           Equip: a passive proc aura. Landed attacks and damaging spells, 15%, 25 sec internal
                                   cooldown. spell_zg_item_mark_of_arlokk rolls once per cast and marks the enemy hit
                                   with 216458 (the wearer's last mark ends first).
  216458  Mark of Arlokk           the mark: Shadow damage over time, a bite every 2 sec for 10 sec, hybrid potency 15
                                   attack power + 15 spell power. spell_zg_item_shadow_panther brings the look-only
                                   panther (301341) and ends the mark with the target's death or the wearer's death or
                                   combat.
  Hakkar
  216459  retired (G-18 B: Zin'rokh is a Chance on hit, 3 procs per minute, carrying 216460 itself)
  216460  Blood Drink              Shadow, one enemy, attack power potency 140; effect 2 triggers 216461.
  216461  Blood Drink              the heal on the wearer, attack power potency 110 (about the damage).
  216462  Heartspike of the Blood  Equip: a passive proc aura. Landed damaging spells (no tick), 15%, 10 sec internal
          God                      cooldown. spell_zg_item_heartspike rolls once per cast: 216463 on the enemy hit.
  216463  Corrupted Blood          the first infection: Shadow damage over time, every 2 sec for 10 sec, spell power
                                   potency 16; effect 2 DUMMY amount 3 = the jump cap. spell_zg_item_corrupted_blood
                                   passes 216464 to one more enemy within 8 yd on each tick, up to 3.
  216464  Corrupted Blood          a spread copy: the same damage, no jump (linear, Systems.md section 6).
  216465  Bloodletter's Longbow    Equip: a passive PROC_TRIGGER_SPELL aura. Landed ranged shots, 20%, no internal
                                   cooldown: 216466 on the enemy hit (spell_zg_item_wound_on_hit).
  216466  Bloodletter's Wound      a Physical bleed (ignores armor), a tick every 2 sec for 12 sec, ranged attack power
                                   potency 6; a new wound refreshes it.
  216467  Staff of the Blood       Equip: a passive proc aura. Landed spells and heals (no tick), 20%, 10 sec internal
          Pledge                   cooldown. spell_zg_item_staff_of_the_blood_pledge rolls once per cast: a damaging
                                   spell sends 216468 at the enemy hit, a heal sends 216481 to the healed ally (G-19 B).
  216468  Hakkar's Favor           Shadow, one enemy, spell power potency 165.
  216469  Bulwark of the Five Loa  Equip: a passive proc aura. Blocked melee and ranged hits, 20%, 30 sec internal
                                   cooldown. spell_zg_item_bulwark_of_the_five_loa calls one loa at random.
  216470  Shirvallah's Aid         10 sec: the tiger (301342) pounces the wearer's target every 2 sec (216475).
  216471  Bethekk's Aid            10 sec: +120 Dodge rating; the panther (301343).
  216472  Hethiss's Aid            10 sec: heals the wearer every 2 sec, attack power potency 30; the serpent (301344).
  216473  Hir'eek's Aid            10 sec: +120 Haste rating; the bat (301345).
  216474  Shadra's Aid             10 sec: 15% less damage taken; the spider (301346).
                                   Every loa aura pulses every 2 sec (spell_zg_item_loa_aid): it sends the loa away
                                   when the wearer dies or leaves combat.
  216475  Tiger's Pounce           Physical, one enemy, attack power potency 30, no dodge, parry or block.
  216476  Scepter of the           Equip: a passive proc aura. Landed direct heals, 20%, 15 sec internal cooldown.
          Soulflayer               spell_zg_item_scepter_of_the_soulflayer rolls once per cast: 216477 on the nearest
                                   enemy within 30 yd fighting the wearer or the group; when it lands,
                                   spell_zg_item_soul_siphon casts 216478 on the five most injured group members
                                   within 30 yd.
  216477  Soul Siphon              Shadow, one enemy, spell power potency 15.
  216478  Soul Siphon              the heal, spell power potency 18 on each ally.
  ZGG-FX3 (the designer rulings)
  216479  Gathering Fury           Tiger's Rend's visible stack on the wearer, 20 sec, up to 3 (data).
  216480  Bethekk's Ambush         the ranged copy of 216456: the same potency on ranged attack power (DefenseType
                                   RANGED and the ranged weapon subclass mask, the Bloodletter's Wound precedent).
  216481  Hakkar's Favor           the heal: spell power potency 75 on the healed ally.
  216482-216499  spare

**Sizing** (STAGE-ZGG-FX1 report, scaled by the user's G-1 C ruling): an effect is worth HARD_MODE_EFFECT_BUDGET (1.5)
times the stat budget the 0.7 effect discount took off its item: 0.3 x the item's full stat points (81 Epic: about 84
x the slot multiplier) x 0.1% of output per point, of 2,700 DPS (a damage effect) or 4,000 HPS (a heal), at 2,500
attack power or 1,160 spell power. So about 57 DPS on the cloak, the one-handers, the neck and the bow (slot 0.5625),
102 on the legs, the head and the two-handers (1.0), 85 HPS on the off-hand and the main-hand healer weapon. Each
payout is that times its average seconds between procs, divided by its ticks and targets; a damage over time that
can lapse counts its uptime (ZGG-R2 m2: a refresh restarts the duration, a lapse is lost time). The `SIZING` table of
lib/test_zul_gurub_hard_mode_items.py recomputes every one from the data and holds it within 10% of the budget.
G-1 C re-cut the stacking and pulsing effects (Venom, Tiger's Rend, Tiger's Blessing, Blessed Ground) into fewer,
bigger hits: no potency below 3 and no rating below +10 a stack. Every number stays a playtest proposal.

Rules (HANDOFF section 5.2): damage reaches enemies already in combat only (each payout lands on the enemy the wearer
just hit); a cast rolls once (the scripts' CastStamp guard, Systems.md section 5); every payout carries
SUPPRESS_CASTER_PROCS and NO_REFLECTION, so none feeds a proc; the Uses keep the spec's 2 min, off the GCD. Item auras
get no Proc Chance. None of the looks were checked in game.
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
_TARGET_UNIT_TARGET_ALLY = 21
_TARGET_UNIT_DEST_AREA_ENEMY = 16
_TARGET_DEST_TARGET_ENEMY = 53
_TARGET_DEST_DYNOBJ_ALLY = 29  # the Healing Rain 202283 shape: an ally-side ground aura that cannot pull
_TARGETS_DEST_LOCATION = 0x40  # spell_dbc Targets: a cast at a spot (the script passes the healed ally's)

_ATTR0_PASSIVE = 0x00000040
_ATTR0_NO_ACTIVE_DEFENSE = 0x00200000
_ATTR1_NO_REFLECTION = 0x00000080
_ATTR2_IGNORE_LINE_OF_SIGHT = 0x00000004
_ATTR3_SUPPRESS_CASTER_PROCS = 0x00010000
_ATTR5_NO_CASTER_AURA_ICON = 0x08000000
_ATTR6_DO_NOT_CONSUME_RESOURCES = 0x00000020   # no ammo for a ranged weapon spell (Spell::TakeAmmo)

_DMG_CLASS_MAGIC = 1
_DMG_CLASS_MELEE = 2

_MECHANIC_INTERRUPT = 26
_DISPEL_POISON = 4
_SCHOOL_MASK_ALL = 127

# spell_proc (SpellMgr.h)
_PROC_FLAG_DONE_MELEE_AUTO_ATTACK = 0x00000004
_PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS = 0x00000010
_PROC_FLAG_DONE_RANGED_AUTO_ATTACK = 0x00000040
_PROC_FLAG_DONE_SPELL_RANGED_DMG_CLASS = 0x00000100
_PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS = 0x00000400
_PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_NEG = 0x00001000
_PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS = 0x00004000
_PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x00010000
_PROC_SPELL_TYPE_DAMAGE = 0x1
_PROC_SPELL_TYPE_HEAL = 0x2
_PROC_SPELL_PHASE_HIT = 0x2
_PROC_HIT_NORMAL_OR_CRITICAL = 0x1 | 0x2

_MELEE_HITS = _PROC_FLAG_DONE_MELEE_AUTO_ATTACK | _PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS
_WEAPON_HITS = _MELEE_HITS | _PROC_FLAG_DONE_RANGED_AUTO_ATTACK | _PROC_FLAG_DONE_SPELL_RANGED_DMG_CLASS
_HARMFUL_SPELLS = _PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG | _PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_NEG
_DIRECT_HEALS = _PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS | _PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS

# Stock looks and icons, read from Spell.dbc by name (none checked in game yet).
_SV_SONIC_BURST = 875           # Sonic Burst 8281 / Jeklik's 23918
_ICON_SONIC_BURST = 87
_SV_SWOOP = 1104                # Swoop 5708 / Jeklik's 23919
_ICON_SWOOP = 277
_SV_CORROSIVE_POISON = 835      # Corrosive Poison 3396
_ICON_POISON = 68               # the stock poison icon (Venom Spit, Corrosive Poison)
_SV_CURE_POISON = 187           # Cure Poison 8946
_SV_CONSECRATION = 5600         # Consecration 20116: a golden ground circle
_ICON_CONSECRATION = 51
_SV_RENEW = 280                 # Renew 139 (Venoxis's heal)
_ICON_RENEW = 321
_SV_WEB = 684                   # Web 745 / Enveloping Webs 24110
_ICON_WEB_WRAP = 272            # Web Wrap 28622
_ICON_SPIDER = 174              # Enveloping Webs 24110

_PROC_PAYOUT_MS = 1500          # an off-GCD payout's time basis (the Deadmines items' precedent)
_USE_COOLDOWN_MS = 120000       # the spec's 2 min

# G-1 C (user 2026-12-03): every hard mode effect is worth 1.5 times the stat budget its 0.7 discount removed (the
# FX-1 sizing method's one constant; the list effects in zul_gurub_effects.py stay at 1.0).
HARD_MODE_EFFECT_BUDGET = 1.5

_WINGS_CHANCE, _WINGS_ICD_MS = 10.0, 5000
_DIVE_LINE_YARDS, _DIVE_MAX_TARGETS = 8.0, 5
_CENSER_CHANCE, _CENSER_ICD_MS = 20.0, 10000
_SILK_CHANCE, _SILK_ICD_MS = 15.0, 11000
_FANG_CHANCE = 20.0
_VENOM_STACKS, _VENOM_TICK_MS = 2, 4000
_GROUND_RADIUS = 8.0
_GROUND_TARGETS = 5
_GROUND_MS, _GROUND_PULSE_MS = 6000, 3000     # the pulse: 2 heals
_GROUND_CIRCLE_MS = 7000        # ZGG-R2 m1: the circle outlives the pulse by more than one map update window


def _raw(desc: str = '', aura_desc: str = '', spell_level: int = 0, **more) -> dict:
    return {'SpellClassSet': 0, 'EquippedItemClass': -1, 'SpellLevel': spell_level, 'CastingTimeIndex': 1,
            'Description_Lang_enUS': desc, 'AuraDescription_Lang_enUS': aura_desc, **_TEXT_MASKS, **more}


def _dummy(amount: int, **more) -> Effect:
    """A DUMMY aura on the caster whose amount is `amount` (BasePoints + the 1 of the die)."""
    return Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=amount - 1,
                  implicit_target_a=_TARGET_UNIT_CASTER, **more)


def _equip_aura(spell_id: int, name: str, school: int, effects: list, desc: str, icon: int, notes: str, *,
                proc_type_mask: int, proc_chance: int) -> object:
    """A passive Equip aura on the wearer (an item's equip spell)."""
    return spell(
        id=spell_id, name=name, school=school, attributes=_ATTR0_PASSIVE, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=effects, spell_icon_id=icon, notes=notes,
        raw_overrides=_raw(desc, ProcTypeMask=proc_type_mask, ProcChance=proc_chance),
    )


def _use_buff(spell_id: int, name: str, school: int, duration_ms: int, effects: list, icon: int, visual: int,
              desc: str, aura_desc: str, notes: str) -> object:
    """An item Use: a visible buff on the wearer, 2 min, off the GCD."""
    return spell(
        id=spell_id, name=name, school=school, cast_time_ms=0, cooldown_ms=_USE_COOLDOWN_MS, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=duration_ms, effects=effects,
        spell_icon_id=icon, notes=notes,
        raw_overrides=_raw(desc, aura_desc, SpellVisualID_1=visual, StartRecoveryCategory=0, StartRecoveryTime=0,
                           AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
    )


# =====================================================================================================================
# Hard mode: High Priestess Jeklik

# --- Hir'eek's Screech (trinket, Use) --------------------------------------------------------------------------------

hireeks_screech_216420 = _use_buff(
    216420, "Hir'eek's Screech", School.NORMAL, 10000,
    [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MECHANIC_IMMUNITY, base_points=0,
            misc_value=_MECHANIC_INTERRUPT, implicit_target_a=_TARGET_UNIT_CASTER),
     Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.REDUCE_PUSHBACK, base_points=99,
            implicit_target_a=_TARGET_UNIT_CASTER)],
    _ICON_SONIC_BURST, _SV_SONIC_BURST,
    'For $d your casts cannot be interrupted or pushed back.',
    'Your casts cannot be interrupted or pushed back.',
    'Zul\'Gurub hard mode, Hir\'eek\'s Screech (Jeklik, trinket), the Use: 2 min cooldown (the spec\'s), off the GCD, '
    '10 s on the wearer. Effect 1 MECHANIC_IMMUNITY to MECHANIC_INTERRUPT 26 (kicks: Kick, Pummel, Counterspell; a '
    'boss script that calls InterruptNonMeleeSpells directly is not an interrupt effect and still stops the cast); '
    'effect 2 REDUCE_PUSHBACK 100 (BasePoints 99 + DieSides 1: Spell::Delayed and DelayedChannel return at 100). The '
    'stock Aura Mastery 64364 shape. Silences still prevent casting. No number grows with the tier (one tier anyway). '
    'Look: Jeklik\'s Sonic Burst (SV 875, icon 87).',
)

# --- Wings of Vengeance (cloak, Equip) -------------------------------------------------------------------------------

vengeful_dive_216422 = spell(
    id=216422, name='Vengeful Dive', school=School.NORMAL, attributes=_ATTR0_NO_ACTIVE_DEFENSE, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=50.0, potency_kind='direct',
                    time_basis_ms=_PROC_PAYOUT_MS, implicit_target_a=_TARGET_DEST_TARGET_ENEMY,
                    implicit_target_b=_TARGET_UNIT_DEST_AREA_ENEMY, radius_yards=_DIVE_LINE_YARDS)],
    spell_icon_id=_ICON_SWOOP,
    notes='Zul\'Gurub hard mode, Wings of Vengeance: the bat\'s dive, cast by the wearer (triggered) from '
          'spell_zg_item_wings_of_vengeance on the enemy just hit. Physical, attack power potency 50, T 1.5 s (about '
          '715, one dive every 13 s on one target: about 56 DPS, 1.5 x the removed budget), DefenseType MELEE (armor, '
          'melee crit) with NO_ACTIVE_DEFENSE. G-9 B: a line through the target. Targets 53 / 16 (the target\'s spot, '
          'then the enemies within 8 yd of it); spell_zg_item_vengeful_dive keeps the target and the enemies behind it '
          'in a line from the wearer (8 yd long, Logic.h kDiveHalfWidth each side) that are fighting the wearer or the '
          'group (item AoEs only reach enemies in combat), in sight, not under a crowd control damage breaks and never '
          'a player side unit; at most MaxTargets 5 in all, the nearest behind first. The damage is split evenly among '
          'them, so the total stays on the budget whatever the pack (a single target takes all of it). Range 100 (a '
          'triggered cast must have one). NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: Jeklik\'s Swoop (SV 1104, icon '
          '277).',
    raw_overrides=_raw('Deals {pot1} Physical damage, split evenly among up to $i enemies: the target and those in a '
                       'line behind it.', spell_level=1, DefenseType=_DMG_CLASS_MELEE, MaxTargets=_DIVE_MAX_TARGETS,
                       SpellVisualID_1=_SV_SWOOP, AttributesEx=_ATTR1_NO_REFLECTION,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)
scripted_by(vengeful_dive_216422, 'spell_zg_item_vengeful_dive')

wings_of_vengeance_216421 = _equip_aura(
    216421, 'Wings of Vengeance', School.NORMAL, [_dummy(1)],
    'Your melee and ranged attacks have a chance to send a bat diving through your target, dealing '
    + pot_text(vengeful_dive_216422) + ' Physical damage split evenly among up to $216422i enemies in combat: the '
    'target and those in a line behind it.',
    _ICON_SWOOP,
    'Zul\'Gurub hard mode, Wings of Vengeance (Jeklik, cloak), the Equip: a passive aura with a proc. spell_proc: '
    'landed melee and ranged swings and abilities (0x154), damage type, hit phase, normal or critical, 10%, 5 s '
    'internal cooldown (attempts grow with haste and targets, Systems.md section 5), about one dive every 13 s (G-8 B: '
    'the rate kept, the payout raised to 1.5 x the budget). spell_zg_item_wings_of_vengeance: one roll per cast (an '
    'area ability rolls for its first target only), the target alive, attackable and in combat, then 216422 on it '
    '(spell_zg_item_vengeful_dive draws the line). Item auras get no Proc Chance.',
    proc_type_mask=_WEAPON_HITS, proc_chance=int(_WINGS_CHANCE),
)
procs_on(wings_of_vengeance_216421, proc_flags=_WEAPON_HITS, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=_WINGS_CHANCE,
         cooldown_ms=_WINGS_ICD_MS)
scripted_by(wings_of_vengeance_216421, 'spell_zg_item_wings_of_vengeance')

# =====================================================================================================================
# Hard mode: High Priest Venoxis

# --- Hethiss's Shed Fang (dagger, Equip) -----------------------------------------------------------------------------

hethiss_venom_216424 = spell(
    id=216424, name="Hethiss's Venom", school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=16000,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, ap_potency=3.0,
                    potency_kind='periodic', amplitude=_VENOM_TICK_MS, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_POISON,
    notes='Zul\'Gurub hard mode, Hethiss\'s Shed Fang: the Venom, cast by the wearer (triggered) on the enemy a melee '
          'hit proc\'d on (216423). Nature damage over time, attack power potency 3 a tick (periodic, T 4 s, about 115 '
          'a tick a stack), a tick every 4 s for 16 s, up to 2 stacks (CumulativeAura; the engine multiplies each tick '
          'by the stacks), each proc adds one and refreshes. G-1 C and G-11 B: fewer, bigger stacks (was potency 1, 5 '
          'stacks, 3 s); at a proc about every 4 s, about 1.9 stacks on average over the ramp and the lapses (ZGG-R2 '
          'm2: 16 s, was 12 s), about 55 DPS on the target (1.5 x the removed budget). Two wearers keep their own '
          'stacks. DefenseType MAGIC. NO_REFLECTION, SUPPRESS_CASTER_PROCS: its '
          'ticks feed no proc. Look: stock Corrosive Poison (SV 835, icon 68).',
    raw_overrides=_raw('Deals {pot1} Nature damage every $t1 sec for $d. Stacks up to $u times.',
                       'Taking Nature damage every $t1 sec.', spell_level=1, DefenseType=_DMG_CLASS_MAGIC,
                       CumulativeAura=_VENOM_STACKS, SpellVisualID_1=_SV_CORROSIVE_POISON,
                       AttributesEx=_ATTR1_NO_REFLECTION, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

hethiss_shed_fang_216423 = _equip_aura(
    216423, "Hethiss's Shed Fang", School.NATURE,
    [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=hethiss_venom_216424.id,
            implicit_target_a=_TARGET_UNIT_CASTER)],
    'Your melee hits have a chance to leave a stacking Venom on the target, dealing ' + pot_text(hethiss_venom_216424)
    + ' Nature damage every $216424t1 sec for $216424d. Stacks up to $216424u times.',
    _ICON_POISON,
    'Zul\'Gurub hard mode, Hethiss\'s Shed Fang (Venoxis, one-hand dagger), the Equip: a passive PROC_TRIGGER_SPELL '
    'aura that casts 216424 on the enemy hit. spell_proc: landed melee swings and abilities (0x14, either hand), '
    'damage type, hit phase, normal or critical, 20% (G-11 B), no internal cooldown (the 2 stack cap is the '
    'throttle). spell_zg_item_wound_on_hit: one roll per cast, so a cleave or a Whirlwind poisons one enemy, not '
    'each one it hits (ZGG-R m3, Systems.md section 5), and only an enemy alive, attackable, in combat and not under '
    'a crowd control damage breaks.',
    proc_type_mask=_MELEE_HITS, proc_chance=int(_FANG_CHANCE),
)
procs_on(hethiss_shed_fang_216423, proc_flags=_MELEE_HITS, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=_FANG_CHANCE)
scripted_by(hethiss_shed_fang_216423, 'spell_zg_item_wound_on_hit')

# --- Censer of Serenity (held in off-hand, Equip) --------------------------------------------------------------------

blessed_ground_heal_216428 = spell(
    id=216428, name='Blessed Ground', school=School.HOLY, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL, sp_potency=5.0, potency_kind='heal', time_basis_ms=2000,
                    implicit_target_a=_TARGET_UNIT_TARGET_ALLY)],
    spell_icon_id=_ICON_CONSECRATION,
    notes='Zul\'Gurub hard mode, Censer of Serenity: the ground\'s heal, cast by the wearer (triggered) from '
          'spell_zg_item_blessed_ground on each of the 5 most injured group members in the circle, every 3 s. Spell '
          'power potency 5 (heal), T 2 s, about 240 (G-1 C: 2 pulses of about 240, was 3 of about 120; about 3 allies '
          'a pulse and a circle every 17.5 s: about 83 HPS, 1.5 x the removed budget). DefenseType MAGIC (a DmgClass '
          'NONE heal gets no spell power). IGNORE_LINE_OF_SIGHT: the script checks the line from the circle instead. '
          'SUPPRESS_CASTER_PROCS: it never procs the Censer again. Look: stock Renew SV 280.',
    raw_overrides=_raw('Heals the target for {pot1}.', spell_level=1, DefenseType=_DMG_CLASS_MAGIC,
                       SpellVisualID_1=_SV_RENEW, AttributesEx2=_ATTR2_IGNORE_LINE_OF_SIGHT,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

blessed_ground_216427 = spell(
    id=216427, name='Blessed Ground', school=School.HOLY, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=_GROUND_CIRCLE_MS,
    effects=[
        Effect(type=EffectType.PERSISTENT_AREA_AURA, apply_aura=AuraType.DUMMY,
               implicit_target_a=_TARGET_DEST_DYNOBJ_ALLY, implicit_target_b=_TARGET_DEST_DYNOBJ_ALLY,
               radius_yards=_GROUND_RADIUS),
    ],
    spell_icon_id=_ICON_CONSECRATION,
    notes='Zul\'Gurub hard mode, Censer of Serenity: the blessed ground, cast by the wearer (triggered) from '
          'spell_zg_item_censer_of_serenity at the healed ally\'s feet (a cast at a spot, Targets 0x40). 7 s, a '
          'second past the 6 s pulse 216432 (ZGG-R2 m1: a dynobject ages on the map\'s update step, the wearer\'s aura '
          'every world tick, so a circle as long as the pulse can vanish before the last heal). One '
          'effect, PERSISTENT_AREA_AURA DUMMY, targets 29 / 29, radius 8 yd: the circle and its look only (an '
          'ally-side ground aura cannot pull). The heal pulse is 216432 on the wearer: on this spell, the circle\'s '
          'area aura reaching the wearer would replace the wearer\'s unit aura and stop the heals (ZGG-R M1). One '
          'circle per wearer: a new one replaces the old (the 10 s internal cooldown already keeps them apart). The '
          'caster aura icon is hidden. Look: stock Consecration SV 5600 (a golden ground circle).',
    raw_overrides=_raw('Blesses the ground for $216432d, healing up to $216432s1 injured allies within $a1 yd every '
                       '$216432t1 sec.',
                       spell_level=1, SpellVisualID_1=_SV_CONSECRATION, Targets=_TARGETS_DEST_LOCATION,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS, AttributesEx5=_ATTR5_NO_CASTER_AURA_ICON),
)

blessed_ground_pulse_216432 = spell(
    id=216432, name='Blessed Ground', school=School.HOLY, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=_GROUND_MS,
    effects=[
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DUMMY, base_points=_GROUND_TARGETS - 1,
               amplitude=_GROUND_PULSE_MS, implicit_target_a=_TARGET_UNIT_CASTER),
    ],
    spell_icon_id=_ICON_CONSECRATION,
    notes='Zul\'Gurub hard mode, Censer of Serenity: the blessed ground\'s pulse, cast by the wearer (triggered) on '
          'itself from spell_zg_item_censer_of_serenity right after the circle 216427. 6 s, PERIODIC_DUMMY every 3 s '
          '(2 pulses, G-1 C), amount 5 = the most allies a pulse heals. Its own id (ZGG-R M1): the circle\'s area aura '
          'is a different spell, so the wearer walking into the circle never removes it. spell_zg_item_blessed_ground '
          'heals the injured group members (players only, never a pet) in the wearer\'s 216427 circle and its sight, '
          'most injured first, with 216428; no circle, no heal. The caster aura icon is hidden.',
    raw_overrides=_raw('Blesses the ground for $d, healing up to $s1 injured allies within it every $t1 sec.',
                       spell_level=1, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS,
                       AttributesEx5=_ATTR5_NO_CASTER_AURA_ICON),
)
scripted_by(blessed_ground_pulse_216432, 'spell_zg_item_blessed_ground')

serene_cleanse_216426 = spell(
    id=216426, name='Serene Cleanse', school=School.HOLY, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.DISPEL, base_points=0, misc_value=_DISPEL_POISON,
                    implicit_target_a=_TARGET_UNIT_TARGET_ALLY)],
    spell_icon_id=_ICON_RENEW,
    notes='Zul\'Gurub hard mode, Censer of Serenity: the cleanse, cast by the wearer (triggered) from '
          'spell_zg_item_censer_of_serenity on the healed ally. DISPEL, DISPEL_POISON 4, one effect (BasePoints 0 + '
          'DieSides 1). Nothing to remove: nothing happens. SUPPRESS_CASTER_PROCS. Look: stock Cure Poison SV 187.',
    raw_overrides=_raw('Removes 1 poison effect.', spell_level=1, SpellVisualID_1=_SV_CURE_POISON,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

censer_of_serenity_216425 = _equip_aura(
    216425, 'Censer of Serenity', School.HOLY, [_dummy(1)],
    'Your heals have a chance to remove a poison from the target and bless the ground under it for $216432d, healing '
    'up to $216432s1 injured allies within $216427a1 yd for ' + pot_text(blessed_ground_heal_216428)
    + ' every $216432t1 sec.',
    _ICON_RENEW,
    'Zul\'Gurub hard mode, Censer of Serenity (Venoxis, held in off-hand), the Equip: a passive aura with a proc. '
    'spell_proc: landed direct heals (magic and none positive, 0x4400; no heal over time tick), heal type, hit phase, '
    'normal or critical, 20%, 10 s internal cooldown (longer than the 7 s circle, so one circle at a time). '
    'spell_zg_item_censer_of_serenity: one roll per cast (a chain or area heal rolls for its first target that '
    'restored health only: a full overheal never rolls), not an item\'s heal and not its own; then 216426 on the '
    'healed ally, 216427 at its feet and the pulse 216432 on the wearer.',
    proc_type_mask=_DIRECT_HEALS, proc_chance=int(_CENSER_CHANCE),
)
procs_on(censer_of_serenity_216425, proc_flags=_DIRECT_HEALS, spell_type_mask=_PROC_SPELL_TYPE_HEAL,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=_CENSER_CHANCE,
         cooldown_ms=_CENSER_ICD_MS)
scripted_by(censer_of_serenity_216425, 'spell_zg_item_censer_of_serenity')

# =====================================================================================================================
# Hard mode: High Priestess Mar'li

# --- Shadra's Spinneret (trinket, Use) -------------------------------------------------------------------------------

shadras_spinneret_216429 = _use_buff(
    216429, "Shadra's Spinneret", School.NATURE, 6000,
    [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN, base_points=-41,
            misc_value=_SCHOOL_MASK_ALL, implicit_target_a=_TARGET_UNIT_CASTER)],
    _ICON_WEB_WRAP, _SV_WEB,
    'Wrap yourself in silk, taking $s1% less damage for $d.',
    'Wrapped in silk. Damage taken reduced by $s1%.',
    'Zul\'Gurub hard mode, Shadra\'s Spinneret (Mar\'li, trinket), the Use: 2 min cooldown (the spec\'s), off the GCD, '
    '6 s on the wearer: damage taken -40% (MOD_DAMAGE_PERCENT_TAKEN, every school 127; BasePoints -41 + DieSides 1). '
    'The client prints $s1 unsigned (the stock Pain Suppression 33206 shape, BasePoints -41). Look: stock Web SV 684, '
    'Web Wrap icon 272.',
)

# --- Broodmother's Silk Leggings (cloth legs, Equip) -----------------------------------------------------------------

spiderling_bite_216431 = spell(
    id=216431, name='Spiderling Bite', school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=10000,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, sp_potency=30.0,
                    potency_kind='periodic', amplitude=2000, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_SPIDER,
    notes='Zul\'Gurub hard mode, Broodmother\'s Silk Leggings: the spiderling\'s bites, cast by the wearer (triggered) '
          'from spell_zg_item_broodmothers_silk_leggings on the enemy the damaging spell hit. Nature damage over time, '
          'spell power potency 30 (periodic, T 2 s, about 435), a tick every 2 s for 10 s (5 bites); one bite every '
          '21 s, about 104 DPS (1.5 x the removed budget on legs). Its aura script '
          'spell_zg_item_spiderling_bite hatches the look-only spiderling 301340 beside the target, makes it bite on '
          'each tick and sends it away when the aura ends; the aura ends early when the target dies or the wearer dies '
          'or leaves combat. DefenseType MAGIC. NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: Enveloping Webs icon 174; '
          'the spiderling is the look.',
    raw_overrides=_raw('A spiderling bites the target for {pot1} Nature damage every $t1 sec for $d.',
                       'A spiderling is biting you.', spell_level=1, DefenseType=_DMG_CLASS_MAGIC,
                       AttributesEx=_ATTR1_NO_REFLECTION, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)
scripted_by(spiderling_bite_216431, 'spell_zg_item_spiderling_bite')

broodmothers_silk_leggings_216430 = _equip_aura(
    216430, "Broodmother's Silk Leggings", School.NATURE, [_dummy(1)],
    'Your damaging spells have a chance to hatch a spiderling that bites your target for '
    + pot_text(spiderling_bite_216431) + ' Nature damage every $216431t1 sec for $216431d.',
    _ICON_SPIDER,
    'Zul\'Gurub hard mode, Broodmother\'s Silk Leggings (Mar\'li, cloth legs), the Equip: a passive aura with a proc. '
    'spell_proc: landed harmful magic and none class spells (0x11000, no periodic tick), damage type, hit phase, '
    'normal or critical, 15%, 11 s internal cooldown (longer than a spiderling lives, so one at a time), about one '
    'every 21 s (G-8 B). spell_zg_item_broodmothers_silk_leggings: one roll per cast, the target alive, attackable, in '
    'combat and not under a crowd control damage breaks; then 216431 on it (any spiderling of the wearer still out is '
    'sent away first).',
    proc_type_mask=_HARMFUL_SPELLS, proc_chance=int(_SILK_CHANCE),
)
procs_on(broodmothers_silk_leggings_216430, proc_flags=_HARMFUL_SPELLS, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=_SILK_CHANCE,
         cooldown_ms=_SILK_ICD_MS)
scripted_by(broodmothers_silk_leggings_216430, 'spell_zg_item_broodmothers_silk_leggings')

# =====================================================================================================================
# Hard mode: Thekal, Arlokk and Hakkar (ZGG-FX2, 216450-216499; creatures 301341-301346 in
# source/npcs/zul_gurub/hard_mode_items.py). Sizing: the FX-1 method above (every number a proposal, the STAGE-ZGG-FX2
# report has the table).

_MECHANIC_BLEED = 15            # a bleed: no armor on its ticks (Unit::IsDamageReducedByArmor)
_DMG_CLASS_RANGED = 3
_RANGED_WEAPON_SUBCLASS_MASK = (1 << 2) | (1 << 3) | (1 << 18) | (1 << 16)  # bow, gun, crossbow, thrown: reads RAP
_CR_DODGE_MASK = 1 << 2         # CR_DODGE
_CR_HASTE_MASK = 917504         # CR_HASTE_MELEE | CR_HASTE_RANGED | CR_HASTE_SPELL (the stock Haste 13494 mask)

_PROC_FLAG_TAKEN_MELEE_AUTO_ATTACK = 0x00000008
_PROC_FLAG_TAKEN_SPELL_MELEE_DMG_CLASS = 0x00000020
_PROC_FLAG_TAKEN_RANGED_AUTO_ATTACK = 0x00000080
_PROC_FLAG_TAKEN_SPELL_RANGED_DMG_CLASS = 0x00000200
_PROC_HIT_CRITICAL = 0x2
_PROC_HIT_BLOCK = 0x40          # partial or full block

_RANGED_HITS = _PROC_FLAG_DONE_RANGED_AUTO_ATTACK | _PROC_FLAG_DONE_SPELL_RANGED_DMG_CLASS
_ATTACKS_AND_SPELLS = _WEAPON_HITS | _HARMFUL_SPELLS
_EVERY_CAST = _ATTACKS_AND_SPELLS | _DIRECT_HEALS
_SPELLS_AND_HEALS = _HARMFUL_SPELLS | _DIRECT_HEALS
_TAKEN_HITS = (_PROC_FLAG_TAKEN_MELEE_AUTO_ATTACK | _PROC_FLAG_TAKEN_SPELL_MELEE_DMG_CLASS
               | _PROC_FLAG_TAKEN_RANGED_AUTO_ATTACK | _PROC_FLAG_TAKEN_SPELL_RANGED_DMG_CLASS)

# Stock looks and icons, read from Spell.dbc by name (none checked in game yet).
_SV_ASPECT_OF_THEKAL = 5301     # Aspect of Thekal 24689 (Thekal's haste)
_ICON_ENRAGE = 957
_SV_LACERATE = 8146             # Lacerate 33745
_ICON_LACERATE = 2246
_ICON_PROWL = 103               # Prowl 5215 / Shadowmeld
_SV_RAVAGE = 7244               # Arlokk's Ravage 24213
_ICON_RAVAGE = 108
_SV_MARK_OF_ARLOKK = 7262       # Mark of Arlokk 24210
_ICON_MARK_OF_ARLOKK = 538
_SV_BLOOD_SIPHON = 7271         # Hakkar's Blood Siphon 24324
_SV_BLOOD_SIPHON_HIT = 7270     # Blood Siphon 24322
_ICON_BLOOD_SIPHON = 153
_SV_CORRUPTED_BLOOD = 7273      # Hakkar's Corrupted Blood 24328
_ICON_CORRUPTED_BLOOD = 160
_SV_REND = 372                  # Rend 772
_ICON_REND = 245
_ICON_WILL_OF_HAKKAR = 235      # Will of Hakkar 24178
_ICON_SHIELD_BLOCK = 28         # Shield Block 2565
_SV_POUNCE = 3942               # Pounce 9005
_ICON_POUNCE = 495
_ICON_BAT = 87                  # Sonic Burst (Hir'eek)

_OATH_STACKS, _OATH_HASTE, _OATH_MS = 3, 10, 10000
_REND_CHANCE, _FURY_STACKS, _FURY_MS = 20.0, 3, 20000
_SHROUD_REARM_SEC = 20
_MARK_CHANCE, _MARK_ICD_MS = 15.0, 25000
_HEARTSPIKE_CHANCE, _HEARTSPIKE_ICD_MS = 15.0, 10000
_BLOOD_JUMPS, _BLOOD_RADIUS = 3, 8.0
_LONGBOW_CHANCE = 20.0
_PLEDGE_CHANCE, _PLEDGE_ICD_MS = 20.0, 10000
_BULWARK_CHANCE, _BULWARK_ICD_MS = 20.0, 30000
_LOA_MS, _LOA_RATING, _SHADRA_PCT = 10000, 120, 15
_SCEPTER_CHANCE, _SCEPTER_ICD_MS = 20.0, 15000
_SIPHON_RADIUS, _SIPHON_ALLIES = 30.0, 5


def _trigger(spell_id: int) -> list:
    """A PROC_TRIGGER_SPELL effect on the wearer's Equip aura (the engine casts `spell_id` at the proc target)."""
    return [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=spell_id,
                   implicit_target_a=_TARGET_UNIT_CASTER)]


def _self_buff(spell_id: int, name: str, school: int, duration_ms: int, effects: list, icon: int, desc: str,
               aura_desc: str, notes: str, **more) -> object:
    """A visible buff on the wearer, triggered (no cooldown of its own); never procs anything."""
    return spell(
        id=spell_id, name=name, school=school, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=duration_ms, effects=effects, spell_icon_id=icon,
        notes=notes, raw_overrides=_raw(desc, aura_desc, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS, **more),
    )


def _rating(mask: int, amount: int) -> Effect:
    return Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_RATING, base_points=amount - 1, misc_value=mask,
                  implicit_target_a=_TARGET_UNIT_CASTER)


def _loa_pulse() -> Effect:
    """The loa aura's 2 sec pulse on the wearer (spell_zg_item_loa_aid): the stay check, and the tiger's pounce."""
    return Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DUMMY, base_points=0, amplitude=2000,
                  implicit_target_a=_TARGET_UNIT_CASTER)


# =====================================================================================================================
# Hard mode: High Priest Thekal

# --- Shirvallah's Oath (ring, Equip) ---------------------------------------------------------------------------------

tigers_blessing_216451 = _self_buff(
    216451, "Tiger's Blessing", School.NORMAL, _OATH_MS, [_rating(_CR_HASTE_MASK, _OATH_HASTE)], _ICON_ENRAGE,
    'Haste rating increased by $s1.', 'Haste rating increased by $s1.',
    'Zul\'Gurub hard mode, Shirvallah\'s Oath: the buff, triggered by 216450 on the wearer (TARGET_UNIT_CASTER, '
    'whatever the proc target). +10 Haste rating a stack (MOD_RATING, the stock Haste 13494 mask 917504: melee, '
    'ranged and spell), 10 s, up to 3 stacks (CumulativeAura; the engine multiplies the amount by the stacks), each '
    'crit adds one and refreshes. G-1 C: fewer, bigger stacks (was +5 x 5). The 3 stacks hold in a fight at 20% crit '
    'or more, about 29 rating on average against 1.5 x the removed budget (about 32). Look: Aspect of Thekal (SV '
    '5301, icon 957).',
    CumulativeAura=_OATH_STACKS, SpellVisualID_1=_SV_ASPECT_OF_THEKAL,
)

shirvallahs_oath_216450 = _equip_aura(
    216450, "Shirvallah's Oath", School.NORMAL, _trigger(tigers_blessing_216451.id),
    'Your critical strikes grant a stack of the Tiger\'s Blessing, raising your Haste rating by $216451s1 for '
    '$216451d. Stacks up to $216451u times.',
    _ICON_ENRAGE,
    'Zul\'Gurub hard mode, Shirvallah\'s Oath (Thekal, ring), the Equip: a passive PROC_TRIGGER_SPELL aura that casts '
    '216451. spell_proc: done melee and ranged swings and abilities, harmful and helpful spells of the magic and none '
    'class (0x15554; no periodic tick), damage or heal type, hit phase, CRITICAL only, 100%, no internal cooldown (the '
    'stack cap and the 10 s buff are the throttle). spell_zg_item_one_roll_per_cast: a cast that crits several targets '
    'adds one stack.',
    proc_type_mask=_EVERY_CAST, proc_chance=100,
)
procs_on(shirvallahs_oath_216450, proc_flags=_EVERY_CAST,
         spell_type_mask=_PROC_SPELL_TYPE_DAMAGE | _PROC_SPELL_TYPE_HEAL, spell_phase_mask=_PROC_SPELL_PHASE_HIT,
         hit_mask=_PROC_HIT_CRITICAL, chance=100.0)
scripted_by(shirvallahs_oath_216450, 'spell_zg_item_one_roll_per_cast')

# --- Tiger's Rend (fist weapon, main hand, Equip) --------------------------------------------------------------------

savage_rend_216453 = spell(
    id=216453, name='Savage Rend', school=School.NORMAL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=18000,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, ap_potency=7.0,
                    potency_kind='periodic', amplitude=3000, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_LACERATE,
    notes='Zul\'Gurub hard mode, Tiger\'s Rend: the rend, cast by the wearer (triggered) from '
          'spell_zg_item_tigers_rend on the enemy the hit that brought Gathering Fury 216479 to its third stack landed '
          'on. A Physical bleed (Mechanic BLEED 15: no armor on the ticks), attack power potency 7 a tick (periodic, T '
          '3 s, about 200), a tick every 3 s for 18 s, no stacks: a new Rend replaces the old. G-12 B: the Rend builds '
          'on the wearer and lands as one big bleed, where Hethiss\'s Venom stacks on the target. At about one Rend '
          'every 12.5 s (three procs at 20%), up about 91% of the time (ZGG-R2 m2: 18 s and potency 7, was 12 s and 6, '
          'up about 76%), about 60 DPS (1.5 x the removed budget). DefenseType MELEE (the stock '
          'Rend\'s). NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: stock Lacerate 33745 (SV 8146, icon 2246).',
    raw_overrides=_raw('Deals {pot1} Physical damage every $t1 sec for $d.', 'Bleeding.', spell_level=1,
                       DefenseType=_DMG_CLASS_MELEE, Mechanic=_MECHANIC_BLEED, SpellVisualID_1=_SV_LACERATE,
                       AttributesEx=_ATTR1_NO_REFLECTION, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

gathering_fury_216479 = _self_buff(
    216479, 'Gathering Fury', School.NORMAL, _FURY_MS, [_dummy(1)], _ICON_ENRAGE,
    'The tiger gathers its fury. At $u stacks your hit Rends the target.',
    'The tiger gathers its fury.',
    'Zul\'Gurub hard mode, Tiger\'s Rend: the build-up, cast on the wearer by spell_zg_item_tigers_rend on each proc. '
    'A visible DUMMY aura (not passive), 20 s, up to 3 stacks (CumulativeAura), each proc adds one and refreshes; the '
    'script spends the third at once on 216453. Look: Enrage icon 957, no visual.',
    CumulativeAura=_FURY_STACKS,
)

tigers_rend_216452 = _equip_aura(
    216452, "Tiger's Rend", School.NORMAL, [_dummy(1)],
    'Your melee hits have a chance to gather the tiger\'s fury. At $216479u stacks the hit Rends the target, dealing '
    + pot_text(savage_rend_216453) + ' Physical damage every $216453t1 sec for $216453d.',
    _ICON_LACERATE,
    'Zul\'Gurub hard mode, Tiger\'s Rend (Thekal, fist weapon, main hand), the Equip: a passive aura with a proc '
    '(G-12 B: its own mechanic, apart from the Fang). spell_proc: landed melee swings and abilities (0x14, either '
    'hand), damage type, hit phase, normal or critical, 20%, no internal cooldown (three procs make a Rend). '
    'spell_zg_item_tigers_rend: one roll per cast, the enemy alive, attackable, in combat and not under a crowd '
    'control damage breaks; a stack of Gathering Fury 216479 on the wearer, and the third stack is spent at once on '
    'Savage Rend 216453 on the enemy hit.',
    proc_type_mask=_MELEE_HITS, proc_chance=int(_REND_CHANCE),
)
procs_on(tigers_rend_216452, proc_flags=_MELEE_HITS, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=_REND_CHANCE)
scripted_by(tigers_rend_216452, 'spell_zg_item_tigers_rend')

# =====================================================================================================================
# Hard mode: High Priestess Arlokk

# --- Bethekk's Shroud (leather head, Equip) --------------------------------------------------------------------------

def _ambush(spell_id: int, defense: int, notes: str, **more) -> object:
    return spell(
        id=spell_id, name="Bethekk's Ambush", school=School.SHADOW, attributes=_ATTR0_NO_ACTIVE_DEFENSE,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=145.0, potency_kind='direct',
                        time_basis_ms=_PROC_PAYOUT_MS, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
        spell_icon_id=_ICON_RAVAGE, notes=notes,
        raw_overrides=_raw('Deals {pot1} Shadow damage.', spell_level=1, DefenseType=defense,
                           SpellVisualID_1=_SV_RAVAGE, AttributesEx=_ATTR1_NO_REFLECTION,
                           AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS, **more),
    )


_AMBUSH_COMMON = ('Shadow, attack power potency 145, T 1.5 s (about 2,075; one ambush every 20 s: about 101 DPS, 1.5 x '
                  'the removed budget on a head). NO_ACTIVE_DEFENSE (no dodge, parry or block). NO_REFLECTION, '
                  'SUPPRESS_CASTER_PROCS. Look: Arlokk\'s Ravage 24213 (SV 7244, icon 108).')

bethekks_ambush_216456 = _ambush(
    216456, _DMG_CLASS_MELEE,
    'Zul\'Gurub hard mode, Bethekk\'s Shroud: the ambush on melee attack power, cast by the wearer (triggered) from '
    'spell_zg_item_bethekks_shroud on the enemy the first landed attack after the stalk hit, when the wearer\'s melee '
    'attack power is at least its ranged attack power (G-13 C). DefenseType MELEE: melee attack power and melee crit. '
    + _AMBUSH_COMMON,
)

bethekks_ambush_ranged_216480 = _ambush(
    216480, _DMG_CLASS_RANGED,
    'Zul\'Gurub hard mode, Bethekk\'s Shroud: the ambush on ranged attack power, cast instead of 216456 when the '
    'wearer\'s ranged attack power is the higher (G-13 C: a hunter wearing the Shroud). DefenseType RANGED and the '
    'ranged weapon subclass mask make SpellInfo::IsRangedWeaponSpell true, so the server adds ranged attack power (the '
    'Bloodletter\'s Wound 216466 precedent); EquippedItemClass -1 keeps the cast free of any weapon requirement. '
    'DO_NOT_CONSUME_RESOURCES (ZGG-R2 n4): a ranged attack SCHOOL_DAMAGE spell would otherwise take an arrow. '
    + _AMBUSH_COMMON,
    EquippedItemSubclass=_RANGED_WEAPON_SUBCLASS_MASK, AttributesEx6=_ATTR6_DO_NOT_CONSUME_RESOURCES,
)

bethekks_stalk_216455 = _self_buff(
    216455, "Bethekk's Stalk", School.SHADOW, -1, [_dummy(1)], _ICON_PROWL,
    'Your next attack ambushes the target.', 'Your next attack ambushes the target for extra Shadow damage.',
    'Zul\'Gurub hard mode, Bethekk\'s Shroud: the ready buff, put on the wearer by spell_zg_item_bethekks_shroud in '
    'combat once 20 s have passed since the last ambush (G-13 B). A visible DUMMY aura (not passive), no time limit: '
    'the next landed attack spends it on 216456 or 216480; leaving combat or taking the Shroud off removes it. Look: '
    'Prowl icon 103, no visual.',
)

bethekks_shroud_216454 = _equip_aura(
    216454, "Bethekk's Shroud", School.SHADOW,
    [_dummy(1),
     Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DUMMY, base_points=_SHROUD_REARM_SEC - 1,
            amplitude=1000, implicit_target_a=_TARGET_UNIT_CASTER)],
    'Every $s2 sec in combat, your next attack ambushes the target for ' + pot_text(bethekks_ambush_216456)
    + ' extra Shadow damage, using your melee or ranged attack power, whichever is higher.',
    _ICON_PROWL,
    'Zul\'Gurub hard mode, Bethekk\'s Shroud (Arlokk, leather head), the Equip: a passive aura. Effect 1 DUMMY carries '
    'the proc. spell_proc: landed melee and ranged swings and abilities and harmful spells (0x11154), damage type, hit '
    'phase, normal or critical, 100%, no internal cooldown (the stalk is the throttle). Effect 2 PERIODIC_DUMMY every '
    '1 s, amount 20 = the seconds between ambushes. spell_zg_item_bethekks_shroud (G-13 B: a fixed clock, no pause '
    'needed): a pulse in combat that finds 20 s passed since the last ambush (or none yet) gives 216455; out of combat '
    'the stalk goes. The next landed attack on an enemy in combat with no crowd control damage breaks spends it (a '
    'Blind or a Gouge keeps the stalk, ZGG-R m1) on 216456, or 216480 when the ranged attack power is the higher '
    '(G-13 C), and restarts the clock.',
    proc_type_mask=_ATTACKS_AND_SPELLS, proc_chance=100,
)
procs_on(bethekks_shroud_216454, proc_flags=_ATTACKS_AND_SPELLS, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=100.0)
scripted_by(bethekks_shroud_216454, 'spell_zg_item_bethekks_shroud')

# --- Mark of Arlokk (neck, Equip) ------------------------------------------------------------------------------------

mark_of_arlokk_216458 = spell(
    id=216458, name='Mark of Arlokk', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=10000,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, sp_potency=15.0, ap_potency=15.0,
                    potency_kind='periodic', amplitude=2000, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_MARK_OF_ARLOKK,
    notes='Zul\'Gurub hard mode, Mark of Arlokk: the mark, cast by the wearer (triggered) from '
          'spell_zg_item_mark_of_arlokk on the enemy hit. Shadow damage over time, a bite every 2 s for 10 s (5 '
          'bites), hybrid potency 15 spell power + 15 attack power (periodic, T 2 s): a Crit and Mastery neck that '
          'casters and melee both wear (the Deadmines Powder Keg precedent), about 310 a bite at 2,500 attack power, '
          'about 255 at 1,160 spell power; one mark every 27 s, about 58 DPS for melee (1.5 x the removed budget; G-14 '
          'A keeps the shape, casters about a fifth less as before). Its aura '
          'script spell_zg_item_shadow_panther brings the look-only shadow panther 301341 beside the target, makes it '
          'bite on each tick and sends it away when the mark ends; the mark ends early when the target dies or the '
          'wearer dies or leaves combat. DefenseType MAGIC. NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: stock Mark of '
          'Arlokk 24210 (SV 7262, icon 538); the panther is the bite.',
    raw_overrides=_raw('A shadow panther bites the marked target for {pot1} Shadow damage every $t1 sec for $d.',
                       'Marked. A shadow panther is biting you.', spell_level=1, DefenseType=_DMG_CLASS_MAGIC,
                       SpellVisualID_1=_SV_MARK_OF_ARLOKK, AttributesEx=_ATTR1_NO_REFLECTION,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)
scripted_by(mark_of_arlokk_216458, 'spell_zg_item_shadow_panther')

mark_of_arlokk_equip_216457 = _equip_aura(
    216457, 'Mark of Arlokk', School.SHADOW, [_dummy(1)],
    'Your attacks and damaging spells have a chance to mark the target for $216458d. A shadow panther bites the '
    'marked target for ' + pot_text(mark_of_arlokk_216458) + ' Shadow damage every $216458t1 sec.',
    _ICON_MARK_OF_ARLOKK,
    'Zul\'Gurub hard mode, Mark of Arlokk (Arlokk, neck), the Equip: a passive aura with a proc. spell_proc: landed '
    'melee and ranged swings and abilities and harmful spells (0x11154, no periodic tick), damage type, hit phase, '
    'normal or critical, 15%, 25 s internal cooldown (more than twice the mark, so one panther at a time), about one '
    'mark every 27 s (G-8 B). spell_zg_item_mark_of_arlokk: one roll per cast, the target alive, attackable, in combat '
    'and not under a crowd control damage breaks; then 216458 on it (the wearer\'s last mark ends first). Mark '
    'duration: 10 s (G-14 A).',
    proc_type_mask=_ATTACKS_AND_SPELLS, proc_chance=int(_MARK_CHANCE),
)
procs_on(mark_of_arlokk_equip_216457, proc_flags=_ATTACKS_AND_SPELLS, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=_MARK_CHANCE,
         cooldown_ms=_MARK_ICD_MS)
scripted_by(mark_of_arlokk_equip_216457, 'spell_zg_item_mark_of_arlokk')

# =====================================================================================================================
# Hard mode: Hakkar

# --- Zin'rokh, Devourer of Worlds (two-hand sword, Chance on hit 3 ppm; G-18 B) -------------------------------------

blood_drink_heal_216461 = spell(
    id=216461, name='Blood Drink', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL, ap_potency=110.0, potency_kind='heal', time_basis_ms=_PROC_PAYOUT_MS,
                    implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_BLOOD_SIPHON,
    notes='Zul\'Gurub hard mode, Zin\'rokh, Devourer of Worlds: the heal half of the drink, triggered by 216460\'s '
          'effect 2 on the wearer (TARGET_UNIT_CASTER). Attack power potency 110 (heal), about the damage 216460 deals '
          '(the list Drain Life 216410 ratio). DefenseType MAGIC. SUPPRESS_CASTER_PROCS. No visual of its own.',
    raw_overrides=_raw('Heals you for {pot1}.', spell_level=1, DefenseType=_DMG_CLASS_MAGIC,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

blood_drink_216460 = spell(
    id=216460, name='Blood Drink', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=140.0, potency_kind='direct', time_basis_ms=_PROC_PAYOUT_MS,
               implicit_target_a=_TARGET_UNIT_TARGET_ENEMY),
        Effect(type=EffectType.TRIGGER_SPELL, trigger_spell=blood_drink_heal_216461.id,
               implicit_target_a=_TARGET_UNIT_TARGET_ENEMY),
    ],
    spell_icon_id=_ICON_BLOOD_SIPHON,
    notes='Zul\'Gurub hard mode, Zin\'rokh, Devourer of Worlds: the drink, the item\'s own Chance on hit at 3 procs '
          'per minute (G-18 B: the stock list weapons\' family, the Jeklik\'s Crusher two-hander rate; the user '
          'overrode the no-new-PPM default for this item). Effect 1 Shadow damage, attack power potency 140, T 1.5 s '
          '(about 2,000; one drink every 20 s, about 100 DPS, 1.5 x the removed budget on a two-hander); effect 2 '
          'triggers 216461, the heal on the wearer. DefenseType MAGIC. NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: '
          'Hakkar\'s Blood Siphon 24324 (SV 7271, icon 153).',
    raw_overrides=_raw('Drinks the target\'s blood for {pot1} Shadow damage and heals you for '
                       + pot_text(blood_drink_heal_216461) + '.', spell_level=1,
                       DefenseType=_DMG_CLASS_MAGIC, SpellVisualID_1=_SV_BLOOD_SIPHON,
                       AttributesEx=_ATTR1_NO_REFLECTION, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

# --- Heartspike of the Blood God (dagger, main hand, Equip) ----------------------------------------------------------


def _corrupted_blood(spell_id: int, jumps: bool, notes: str) -> object:
    effects = [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, sp_potency=16.0,
                      potency_kind='periodic', amplitude=2000, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)]
    if jumps:
        effects.append(Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=_BLOOD_JUMPS - 1,
                              implicit_target_a=_TARGET_UNIT_TARGET_ENEMY, radius_yards=_BLOOD_RADIUS))
    return spell(
        id=spell_id, name='Corrupted Blood', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=10000, effects=effects,
        spell_icon_id=_ICON_CORRUPTED_BLOOD, notes=notes,
        raw_overrides=_raw('Deals {pot1} Shadow damage every $t1 sec for $d.', 'Corrupted Blood.', spell_level=1,
                           DefenseType=_DMG_CLASS_MAGIC, SpellVisualID_1=_SV_CORRUPTED_BLOOD,
                           AttributesEx=_ATTR1_NO_REFLECTION, AttributesEx2=_ATTR2_IGNORE_LINE_OF_SIGHT,
                           AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
    )


_BLOOD_COMMON = ('Shadow damage over time, spell power potency 16 (periodic, T 2 s), a tick every 2 s for 10 s (about '
                 '230 a tick; one infection every 20 s, about 58 DPS on one target, 1.5 x the removed budget; the '
                 'spread is the pack bonus). Every tick checks the wearer (alive, in combat) and the target (alive, in '
                 'combat): otherwise the blood ends at once, so it never outlives the fight. DefenseType MAGIC. '
                 'IGNORE_LINE_OF_SIGHT (the script checks the line from the carrier, Custom spells doc). '
                 'NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: Hakkar\'s Corrupted Blood 24328 (SV 7273, icon 160).')

corrupted_blood_spread_216464 = _corrupted_blood(
    216464, False,
    'Zul\'Gurub hard mode, Heartspike of the Blood God: a spread copy of Corrupted Blood, cast by the wearer '
    '(triggered) from spell_zg_item_corrupted_blood on an enemy near the first carrier. A fresh application that never '
    'spreads further (linear, Systems.md section 6 "DoT spreading"; it has no jump effect). ' + _BLOOD_COMMON,
)
scripted_by(corrupted_blood_spread_216464, 'spell_zg_item_corrupted_blood')

corrupted_blood_216463 = _corrupted_blood(
    216463, True,
    'Zul\'Gurub hard mode, Heartspike of the Blood God: the first infection, cast by the wearer (triggered) from '
    'spell_zg_item_heartspike on the enemy the damaging spell hit. Effect 2 DUMMY on the target, amount 3 = the jump '
    'cap, radius 8 yd. spell_zg_item_corrupted_blood: on each tick, while jumps are left, one enemy within 8 yd of the '
    'carrier and in its sight gets 216464, the nearest that is alive, attackable, fighting the wearer or the group '
    '(Engagement::IsEngagedWithOwnerOrGroup), not under a crowd control damage breaks and not already carrying the '
    'wearer\'s blood; never a player, a pet or any unit a player controls. ' + _BLOOD_COMMON,
)
scripted_by(corrupted_blood_216463, 'spell_zg_item_corrupted_blood')

heartspike_of_the_blood_god_216462 = _equip_aura(
    216462, 'Heartspike of the Blood God', School.SHADOW, [_dummy(1)],
    'Your damaging spells have a chance to give the target Corrupted Blood, dealing ' + pot_text(corrupted_blood_216463)
    + ' Shadow damage every $216463t1 sec for $216463d. Every $216463t1 sec it jumps to one more enemy within '
    '$216463a2 yd that is fighting you or your group, up to $216463s2 times. It never reaches a player and ends when '
    'you leave combat.',
    _ICON_CORRUPTED_BLOOD,
    'Zul\'Gurub hard mode, Heartspike of the Blood God (Hakkar, main-hand dagger), the Equip: a passive aura with a '
    'proc. spell_proc: landed harmful spells of the magic and none class (0x11000, no periodic tick), damage type, hit '
    'phase, normal or critical, 15%, 10 s internal cooldown, about one infection every 20 s. '
    'spell_zg_item_heartspike: one roll per cast, the target alive, attackable, in combat, not under a crowd control '
    'damage breaks and never a player or a unit a player controls; then 216463 on it.',
    proc_type_mask=_HARMFUL_SPELLS, proc_chance=int(_HEARTSPIKE_CHANCE),
)
procs_on(heartspike_of_the_blood_god_216462, proc_flags=_HARMFUL_SPELLS, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=_HEARTSPIKE_CHANCE,
         cooldown_ms=_HEARTSPIKE_ICD_MS)
scripted_by(heartspike_of_the_blood_god_216462, 'spell_zg_item_heartspike')

# --- Bloodletter's Longbow (bow, Equip) ------------------------------------------------------------------------------

bloodletters_wound_216466 = spell(
    id=216466, name="Bloodletter's Wound", school=School.NORMAL, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=12000,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, ap_potency=6.0,
                    potency_kind='periodic', amplitude=2000, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_REND,
    notes='Zul\'Gurub hard mode, Bloodletter\'s Longbow: the wound, cast by the wearer (triggered) on the enemy a shot '
          'landed on (216465). A Physical bleed (Mechanic BLEED 15: no armor on the ticks), ranged attack power '
          'potency 6 (periodic, T 2 s, about 115), a tick every 2 s for 12 s; a new wound refreshes it (no stacks). At '
          'about 1.3 shots a second and 20% it is up about 96% of the time (ZGG-R2 m2: 12 s, was 8 s, up about 87%), '
          'about 55 DPS (1.5 x the removed budget). DefenseType RANGED '
          'and the ranged weapon subclass mask make SpellInfo::IsRangedWeaponSpell true, so the server adds ranged '
          'attack power and the tooltip reads $RAP (the Scarlet Garrison Rifle precedent); EquippedItemClass -1 keeps '
          'the cast free of any weapon requirement. NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: stock Rend 772 (SV '
          '372, icon 245).',
    raw_overrides=_raw('Deals {pot1} Physical damage every $t1 sec for $d.', 'Bleeding.', spell_level=1,
                       DefenseType=_DMG_CLASS_RANGED, EquippedItemSubclass=_RANGED_WEAPON_SUBCLASS_MASK,
                       Mechanic=_MECHANIC_BLEED, SpellVisualID_1=_SV_REND, AttributesEx=_ATTR1_NO_REFLECTION,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

bloodletters_longbow_216465 = _equip_aura(
    216465, "Bloodletter's Longbow", School.NORMAL, _trigger(bloodletters_wound_216466.id),
    'Your shots have a chance to open a wound that bleeds for ' + pot_text(bloodletters_wound_216466)
    + ' Physical damage every $216466t1 sec for $216466d.',
    _ICON_REND,
    'Zul\'Gurub hard mode, Bloodletter\'s Longbow (Hakkar, bow), the Equip: a passive PROC_TRIGGER_SPELL aura that '
    'casts 216466 on the enemy hit. spell_proc: landed ranged auto shots and ranged abilities (0x140), damage type, '
    'hit phase, normal or critical, 20%, no internal cooldown (the wound refreshes, never stacks). '
    'spell_zg_item_wound_on_hit: one roll per cast (Multi-Shot rolls for its first target), the enemy alive, '
    'attackable, in combat and not under a crowd control damage breaks.',
    proc_type_mask=_RANGED_HITS, proc_chance=int(_LONGBOW_CHANCE),
)
procs_on(bloodletters_longbow_216465, proc_flags=_RANGED_HITS, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=_LONGBOW_CHANCE)
scripted_by(bloodletters_longbow_216465, 'spell_zg_item_wound_on_hit')

# --- Staff of the Blood Pledge (staff, Equip) ------------------------------------------------------------------------

_FAVOR_COMMON = ('G-19 B (user: "scale with item level and eventually be replaceable with the next tier"): a potency '
                 'burst sized from this item level\'s budget (1.5 x the removed budget on a staff, about one Favor '
                 'every 17.5 s), so it grows with the wearer\'s spell power like any spell and a later tier\'s item, '
                 'sized from its higher level, outvalues it; the old +10% buff scaled with everything and never would. '
                 'DefenseType MAGIC. SUPPRESS_CASTER_PROCS: it never procs the Staff again. Look: Will of Hakkar icon '
                 '235.')

hakkars_favor_216468 = spell(
    id=216468, name="Hakkar's Favor", school=School.SHADOW, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=165.0, potency_kind='direct',
                    time_basis_ms=_PROC_PAYOUT_MS, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_WILL_OF_HAKKAR,
    notes='Zul\'Gurub hard mode, Staff of the Blood Pledge: the damage half, cast by the wearer (triggered) from '
          'spell_zg_item_staff_of_the_blood_pledge on the enemy a damaging spell hit. Shadow, spell power potency '
          '165, T 1.5 s (about 1,800: about 102 DPS). NO_REFLECTION. ' + _FAVOR_COMMON,
    raw_overrides=_raw('Deals {pot1} Shadow damage.', spell_level=1, DefenseType=_DMG_CLASS_MAGIC,
                       SpellVisualID_1=_SV_BLOOD_SIPHON_HIT, AttributesEx=_ATTR1_NO_REFLECTION,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

hakkars_favor_heal_216481 = spell(
    id=216481, name="Hakkar's Favor", school=School.SHADOW, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL, sp_potency=75.0, potency_kind='heal', time_basis_ms=_PROC_PAYOUT_MS,
                    implicit_target_a=_TARGET_UNIT_TARGET_ALLY)],
    spell_icon_id=_ICON_WILL_OF_HAKKAR,
    notes='Zul\'Gurub hard mode, Staff of the Blood Pledge: the heal half, cast by the wearer (triggered) from '
          'spell_zg_item_staff_of_the_blood_pledge on the ally a heal restored health to. Spell power potency 75 '
          '(heal), T 1.5 s (about 2,700: about 155 HPS). ' + _FAVOR_COMMON,
    raw_overrides=_raw('Heals the target for {pot1}.', spell_level=1, DefenseType=_DMG_CLASS_MAGIC,
                       SpellVisualID_1=_SV_RENEW, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

staff_of_the_blood_pledge_216467 = _equip_aura(
    216467, 'Staff of the Blood Pledge', School.SHADOW, [_dummy(1)],
    'Your spells have a chance to call Hakkar\'s Favor: a damaging spell also deals ' + pot_text(hakkars_favor_216468)
    + ' Shadow damage to its target, a heal also heals its target for ' + pot_text(hakkars_favor_heal_216481) + '.',
    _ICON_WILL_OF_HAKKAR,
    'Zul\'Gurub hard mode, Staff of the Blood Pledge (Hakkar, staff), the Equip: a passive aura with a proc. '
    'spell_proc: landed harmful and helpful spells of the magic and none class (0x15400, no periodic tick), damage or '
    'heal type, hit phase, normal or critical, 20%, 10 s internal cooldown, about one Favor every 17.5 s (G-8 B). '
    'spell_zg_item_staff_of_the_blood_pledge: one roll per cast (an area spell or a chain heal rolls once); the '
    'payout follows the cast that procs it (G-19 B): a damaging spell sends 216468 at the enemy hit (alive, '
    'attackable, in combat, no crowd control damage breaks, never a player side unit), a heal that restored health '
    '(not an item\'s, not a heal sized from another, not its own) sends 216481 to the healed ally. The cast decides, '
    'not a spec check: a staff for casters and healers both, and on a Classless character the spec is no guide.',
    proc_type_mask=_SPELLS_AND_HEALS, proc_chance=int(_PLEDGE_CHANCE),
)
procs_on(staff_of_the_blood_pledge_216467, proc_flags=_SPELLS_AND_HEALS,
         spell_type_mask=_PROC_SPELL_TYPE_DAMAGE | _PROC_SPELL_TYPE_HEAL, spell_phase_mask=_PROC_SPELL_PHASE_HIT,
         hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=_PLEDGE_CHANCE, cooldown_ms=_PLEDGE_ICD_MS)
scripted_by(staff_of_the_blood_pledge_216467, 'spell_zg_item_staff_of_the_blood_pledge')

# --- Bulwark of the Five Loa (shield, Equip) -------------------------------------------------------------------------

tigers_pounce_216475 = spell(
    id=216475, name="Tiger's Pounce", school=School.NORMAL, attributes=_ATTR0_NO_ACTIVE_DEFENSE, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=30.0, potency_kind='direct',
                    time_basis_ms=_PROC_PAYOUT_MS, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_POUNCE,
    notes='Zul\'Gurub hard mode, Bulwark of the Five Loa: Shirvallah\'s pounce, cast by the wearer (triggered) from '
          'spell_zg_item_loa_aid on the wearer\'s current target every 2 s while Shirvallah\'s Aid lasts (5 pounces). '
          'Physical, attack power potency 30, T 1.5 s (about 430; about 54 DPS averaged over the Bulwark\'s quarter '
          'uptime, 1.5 x the removed budget). DefenseType MELEE with NO_ACTIVE_DEFENSE. NO_REFLECTION, '
          'SUPPRESS_CASTER_PROCS. Look: Pounce 9005 (SV 3942, icon 495).',
    raw_overrides=_raw('Deals {pot1} Physical damage.', spell_level=1, DefenseType=_DMG_CLASS_MELEE,
                       SpellVisualID_1=_SV_POUNCE, AttributesEx=_ATTR1_NO_REFLECTION,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)


def _loa_aid(spell_id: int, name: str, first: Effect, icon: int, desc: str, aura_desc: str, what: str,
             **more) -> object:
    aid = _self_buff(
        spell_id, name, School.NATURE, _LOA_MS, [first, _loa_pulse()], icon, desc, aura_desc,
        'Zul\'Gurub hard mode, Bulwark of the Five Loa: ' + what + ' Cast on the wearer by '
        'spell_zg_item_bulwark_of_the_five_loa (one of five at random), 10 s. Effect 2 PERIODIC_DUMMY every 2 s: '
        'spell_zg_item_loa_aid summons the look-only loa beside the wearer on apply, checks each pulse that the wearer '
        'is alive and in combat (else the aid ends) and sends the loa away when the aid ends.',
        **more,
    )
    scripted_by(aid, 'spell_zg_item_loa_aid')
    return aid


shirvallahs_aid_216470 = _loa_aid(
    216470, "Shirvallah's Aid", _dummy(1), _ICON_ENRAGE,
    'Shirvallah pounces your target for ' + pot_text(tigers_pounce_216475) + ' Physical damage every $t2 sec for $d.',
    'Shirvallah fights beside you.',
    'the tiger (301342): every pulse 216475 on the wearer\'s current target, when it is alive, attackable, in combat '
    'and not under a crowd control damage breaks. Effect 1 DUMMY (nothing).',
)
bethekks_aid_216471 = _loa_aid(
    216471, "Bethekk's Aid", _rating(_CR_DODGE_MASK, _LOA_RATING), _ICON_PROWL,
    'Bethekk guards you, raising your Dodge rating by $s1 for $d.', 'Dodge rating increased by $s1.',
    'the panther (301343): +120 Dodge rating (MOD_RATING, CR_DODGE; G-1 C: 1.5 x the old 80).',
)
hethiss_aid_216472 = _loa_aid(
    216472, "Hethiss's Aid",
    Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_HEAL, ap_potency=30.0, potency_kind='heal_periodic',
           amplitude=2000, implicit_target_a=_TARGET_UNIT_CASTER),
    _ICON_POISON,
    'Hethiss mends you for {pot1} every $t1 sec for $d.', 'Healing every $t1 sec.',
    'the serpent (301344): a heal over time on the wearer, attack power potency 30 (heal, periodic, T 2 s), about 710 '
    'a tick (a Strength shield; 1.5 x the removed budget over the quarter uptime). DefenseType MAGIC (a DmgClass NONE '
    'heal gets no attack power).',
    spell_level=1, DefenseType=_DMG_CLASS_MAGIC,
)
hireeks_aid_216473 = _loa_aid(
    216473, "Hir'eek's Aid", _rating(_CR_HASTE_MASK, _LOA_RATING), _ICON_BAT,
    'Hir\'eek screeches beside you, raising your Haste rating by $s1 for $d.', 'Haste rating increased by $s1.',
    'the bat (301345): +120 Haste rating (MOD_RATING, the stock Haste 13494 mask; G-1 C: 1.5 x the old 80).',
)
shadras_aid_216474 = _loa_aid(
    216474, "Shadra's Aid",
    Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN, base_points=-_SHADRA_PCT - 1,
           misc_value=_SCHOOL_MASK_ALL, implicit_target_a=_TARGET_UNIT_CASTER),
    _ICON_WEB_WRAP,
    'Shadra wraps you in silk, reducing damage taken by $s1% for $d.', 'Damage taken reduced by $s1%.',
    'the spider (301346): damage taken -15% (MOD_DAMAGE_PERCENT_TAKEN, every school; BasePoints -16 + DieSides 1; G-1 '
    'C: 1.5 x the old 10%).',
)

bulwark_of_the_five_loa_216469 = _equip_aura(
    216469, 'Bulwark of the Five Loa', School.NATURE, [_dummy(1)],
    'Blocking an attack has a chance to call one of the five loa to your aid for $216470d: Shirvallah pounces your '
    'target, Bethekk raises your Dodge rating by $216471s1, Hethiss heals you, Hir\'eek raises your Haste rating by '
    '$216473s1 or Shadra reduces your damage taken by $216474s1%.',
    _ICON_SHIELD_BLOCK,
    'Zul\'Gurub hard mode, Bulwark of the Five Loa (Hakkar, shield), the Equip: a passive aura with a proc. '
    'spell_proc: taken melee and ranged swings and abilities (0x2A8), any phase, BLOCK outcomes only (0x40, partial '
    'or full), 20%, 30 s internal cooldown (three times the aid: one loa at a time), about one loa every 40 s for a '
    'tank blocking every few seconds (about a quarter uptime). spell_zg_item_bulwark_of_the_five_loa: the wearer '
    'alive and in combat; one of 216470-216474 at random (G-15 A).',
    proc_type_mask=_TAKEN_HITS, proc_chance=int(_BULWARK_CHANCE),
)
# No SpellPhaseMask: taken-hit flags are outside REQ_SPELL_PHASE_PROC_FLAG_MASK, so a phase mask is ignored and
# LoadSpellProcs logs "won't be used" at every boot (R-LOOT m2).
procs_on(bulwark_of_the_five_loa_216469, proc_flags=_TAKEN_HITS, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         hit_mask=_PROC_HIT_BLOCK, chance=_BULWARK_CHANCE, cooldown_ms=_BULWARK_ICD_MS)
scripted_by(bulwark_of_the_five_loa_216469, 'spell_zg_item_bulwark_of_the_five_loa')

# --- Scepter of the Soulflayer (mace, main hand, Equip) --------------------------------------------------------------

soul_siphon_heal_216478 = spell(
    id=216478, name='Soul Siphon', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL, sp_potency=18.0, potency_kind='heal', time_basis_ms=_PROC_PAYOUT_MS,
                    implicit_target_a=_TARGET_UNIT_TARGET_ALLY)],
    spell_icon_id=_ICON_BLOOD_SIPHON,
    notes='Zul\'Gurub hard mode, Scepter of the Soulflayer: the heal, cast by the wearer (triggered) from '
          'spell_zg_item_scepter_of_the_soulflayer on each of the five most injured group members within 30 yd. Spell '
          'power potency 18 (heal), T 1.5 s, about 650 each (sized for about one siphon every 22.5 s and 3 injured '
          'allies, the Blessed Ground count; the siphon\'s own damage is a small extra: about 87 HPS, 1.5 x the '
          'removed budget at 4,000 HPS; ZGG-R2 n3, was potency 9 over five allies and the siphon). DefenseType MAGIC. '
          'SUPPRESS_CASTER_PROCS: it never procs the Scepter or the Censer. Look: stock Renew SV 280.',
    raw_overrides=_raw('Heals the target for {pot1}.', spell_level=1, DefenseType=_DMG_CLASS_MAGIC,
                       SpellVisualID_1=_SV_RENEW, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

soul_siphon_216477 = spell(
    id=216477, name='Soul Siphon', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=15.0, potency_kind='direct',
                    time_basis_ms=_PROC_PAYOUT_MS, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_BLOOD_SIPHON,
    notes='Zul\'Gurub hard mode, Scepter of the Soulflayer: the siphon, cast by the wearer (triggered) from '
          'spell_zg_item_scepter_of_the_soulflayer on the nearest enemy within 30 yd that is fighting the wearer or '
          'the group (in sight, not under a crowd control damage breaks, never a player or a unit a player controls). '
          'Shadow, spell power potency 15, T 1.5 s (about 165). DefenseType MAGIC. NO_REFLECTION, '
          'SUPPRESS_CASTER_PROCS. spell_zg_item_soul_siphon: when it lands on the enemy (not on a miss, a resist or '
          'an immunity), 216478 on the most injured group members around the wearer (the Scepter aura\'s count and '
          'radius). Look: Blood Siphon 24322 (SV 7270, icon 153).',
    raw_overrides=_raw('Siphons {pot1} Shadow damage from the target.', spell_level=1, DefenseType=_DMG_CLASS_MAGIC,
                       SpellVisualID_1=_SV_BLOOD_SIPHON_HIT, AttributesEx=_ATTR1_NO_REFLECTION,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

scepter_of_the_soulflayer_216476 = _equip_aura(
    216476, 'Scepter of the Soulflayer', School.SHADOW, [_dummy(_SIPHON_ALLIES, radius_yards=_SIPHON_RADIUS)],
    'Your heals have a chance to siphon ' + pot_text(soul_siphon_216477) + ' Shadow damage from a nearby enemy, '
    'healing the $s1 most injured allies within $a1 yd for ' + pot_text(soul_siphon_heal_216478) + ' each.',
    _ICON_BLOOD_SIPHON,
    'Zul\'Gurub hard mode, Scepter of the Soulflayer (Hakkar, main-hand mace), the Equip: a passive aura with a proc. '
    'Effect 1 DUMMY, amount 5 = the allies a siphon heals, radius 30 yd = the reach for the enemy and the allies. '
    'spell_proc: landed direct heals (0x4400, no heal over time '
    'tick), heal type, hit phase, normal or critical, 20%, 15 s internal cooldown, about one siphon every 23 s. '
    'spell_zg_item_scepter_of_the_soulflayer: one roll per cast, a heal of the wearer\'s own (not an item\'s, not a '
    'heal sized from another, not a full overheal), the wearer in combat; then 216477 on the nearest enemy within 30 '
    'yd fighting the wearer or the group and, when it lands (spell_zg_item_soul_siphon), 216478 on the most injured '
    'group members (players, the wearer included) within 30 yd and in sight, at most 5. No enemy in reach: nothing '
    'happens. Each ally gets the full heal (G-17 A).',
    proc_type_mask=_DIRECT_HEALS, proc_chance=int(_SCEPTER_CHANCE),
)
procs_on(scepter_of_the_soulflayer_216476, proc_flags=_DIRECT_HEALS, spell_type_mask=_PROC_SPELL_TYPE_HEAL,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=_SCEPTER_CHANCE,
         cooldown_ms=_SCEPTER_ICD_MS)
scripted_by(scepter_of_the_soulflayer_216476, 'spell_zg_item_scepter_of_the_soulflayer')
scripted_by(soul_siphon_216477, 'spell_zg_item_soul_siphon')
