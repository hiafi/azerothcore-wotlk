"""
The Razorfen Downs list item effects (the Razorfen Downs gear stage, RFDG-FX; HANDOFF section 4.1; designer text:
docs/dungeons/razorfen-downs-rework.md ## Loot, ruling 29): the three new trinkets' effects (Cinder of the Quenched
Idol, Second Helping, Hand of the Coldbringer) and the two stock weapon procs rebuilt on potency (Glutton's Cleaver's
Rend, Coldrage Dagger's Frostbolt; G5 A). The items that carry them are the two LIST files (razorfen_downs_south.py:
Cinder of the Quenched Idol; razorfen_downs_west.py: Second Helping, Hand of the Coldbringer, Glutton's Cleaver,
Coldrage Dagger); the hard mode effects are razorfen_downs_hard_mode_effects.py. No stock effect spell survives on a
list item (HANDOFF 1.5): Glutton's Cleaver's Rend 18075 and Coldrage Dagger's Frostbolt 13439 (also on Hammer of the
Northern Wind 810, Frost Tiger Blade 3854 and Winter's Bite 10623) are simply dropped from their slots, never edited
here.

Every effect is `scale="budget"` on the `vanilla_dungeon` ladder: the declared numbers are the Heroic tier's (66 Epic,
the ladder's effect reference); the Normal tier (each item's own level, 40-44 Rare) and the three empowered tiers
(76 / 86 / 96 Epic) carry copies (lib/item_spell_copies.py). Damage is a flat number per item level (G8 A, the
2026-12-10 trinket rule and "a proc that strikes again is a flat potency": base potency only, rebase exempt, no spell
power or attack power coefficient); Second Helping's heal is base potency too (G9 A: a tank self-heal, the tank
trinket shape); the Frostbolt's slow is a percent, the same on every tier (G16 A). A script casts its tier's copy
(ItemSpellCopies::Resolve). The scripts are modules/mod-dungeon-bosses src/RazorfenDowns/razorfen_downs_items.cpp
(ids mirrored in RazorfenDownsItemsLogic.h; the shared rules in RazorfenDownsItemsCommon.h, the engine glue in
RazorfenDownsItemsEngine.h). No creature: every payout is a missile or an impact on the target (301375 stays spare).

Ids: the `razorfen_downs_items` reservation (source/ids.yaml), list effect slice 218860-218889; this file
218860-218870, 218871-218889 spare.

  218860  Cinder of the Quenched Idol  Equip: PROC_TRIGGER_SPELL -> 218861 (G10 A). Landed melee and ranged swings and
                                   abilities (Auto Shot, Shoot and Throw included), damage type, hit phase, 20%, 5 sec
                                   internal cooldown. spell_rfd_item_cinder_of_the_quenched_idol: one roll per cast,
                                   the enemy hit by the payout rule.
  218861  Gout of Flame            Fire, base potency 75 only (rebase exempt, T 1.5 sec), a missile (speed 24).
  218862  Second Helping           Equip (G9 A): a passive DUMMY aura, effect 1 amount 50 = the health threshold in
                                   percent. spell_proc: any damage taken (TRIGGERED_CAN_PROC), 100%, no phase mask.
                                   spell_rfd_item_second_helping: the wearer alive and below 50% after the hit, no
                                   Full (218864); then the wearer gets 218864 and casts the tier's 218863 on itself.
  218863  Second Helping           the meal: 8 sec on the wearer, a heal every 2 sec, base potency 32 a tick
                                   (heal_periodic, rebase exempt); a stock food look; no sitting, nothing interrupts.
  218864  Full                     120 sec on the wearer (the "once every 2 min"): a visible lockout debuff; no dispel,
                                   NO_IMMUNITIES, not clickable off. One spell for every tier.
  218865  Hand of the Coldbringer  Use (90 sec, off the GCD, G11 A): 20 sec on the wearer, a visible PROC_TRIGGER_SPELL
                                   buff with 3 charges -> 218866. Landed damaging spells (U12 A: a hit that deals
                                   damage) and melee and ranged swings and abilities, damage type, hit phase, 100%.
                                   spell_rfd_item_hand_of_the_coldbringer: one charge per cast (a direct-hit area
                                   spell such as Arcane Explosion spends one, on its first enemy that passes the payout
                                   rule; Blizzard's triggered ticks spend none), the wearer's own, never an item's.
  218866  Shatter                  Frost, base potency 245 only (rebase exempt, T 1.5 sec), on the enemy hit.
  218867  Glutton's Cleaver        Equip: PROC_TRIGGER_SPELL -> 218868 (G5 A). Landed melee swings and melee abilities,
                                   20%, 20 sec internal cooldown. spell_rfd_item_gluttons_cleaver.
  218868  Rend                     Physical bleed (mechanic bleed: no armor on the ticks), base potency 10 a tick only
                                   (rebase exempt), a tick every 6 sec for 30 sec (18075's shape), no dispel type; a new
                                   one refreshes it. Normal floor 3 (G3 A).
  218869  Coldrage Dagger          Equip: PROC_TRIGGER_SPELL -> 218870 (G5 A, G6 A). Landed melee swings and melee
                                   abilities, 15%, 10 sec internal cooldown. spell_rfd_item_coldrage_dagger.
  218870  Frostbolt                Frost, base potency 95 only (rebase exempt, T 1.5 sec), and a 50% movement slow for
                                   5 sec (13439's: snare mechanic, dispel type Magic), a bolt (speed 28). Normal floor
                                   19.5 (G3 A).

The three weapon-hit procs (the Cinder, the Cleaver, the Dagger) and the Hand's buff share one script class
(spell_rfd_item_hit_proc in the C++, registered four times, under each item's name): one roll per cast, the wearer's
own hit, the enemy hit by the payout rule. What may proc is the proc row's flags (0x14 melee only, 0x154 melee and
ranged, the Hand's 0x11154 spells too); the data rolls the chance and the internal cooldown and triggers the tier's
payout.

**Why flat chances, not procs per minute** (G5 A): docs/Systems.md section 5 makes every new proc a flat percent with
an internal cooldown; the stock procs per minute (18075 PPM 1.7, 13439 PPM 3.3) go with their spells. The internal
cooldowns are the throttle against haste and cleaves.

**Sizing** (proposals, STAGE-RFDG-FX report; the wailing_caverns_effects.py "Sizing" method at the Heroic tier, the
dps_trinket_kit.py flat damage numbers): the 0.7 effect discount removes 0.3 x the item's stat points, at 0.1% of a
2,000 output a point: about 22 a second on a trinket and about 17 on a one-hand weapon; a tank's share is 1.1% of the
tank sim boss's 1,250 a second before armor, about 14 a second (the Ringside Bell's line). A rebase exempt base potency
point is about 2.68 a direct hit at level 60 (T 1.5 sec), about 10.7 a 6 sec periodic tick and about 14.1 a 2 sec
heal over time tick. Attempts: 1.3 landed melee (or ranged) hits a second.
- Cinder of the Quenched Idol: one gout every 5 + 1 / (0.2 x 1.3) = 8.8 sec, about 201 (potency 75): about 23 a second.
- Second Helping: one meal every 2 min at most, 4 ticks of about 452 (potency 32), about 1,810: about 15 a second over
  the lockout, a little over the line on purpose (it pays only in danger, the Ringside Bell's reasoning).
- Hand of the Coldbringer: 3 Shatters of about 656 (potency 245) a Use, about 1,970 every 90 sec: about 22 a second.
- Glutton's Cleaver: a proc every 20 + 1 / (0.2 x 1.3) = 23.8 sec against a 30 sec bleed, up about 99% of the time;
  about 107 a tick every 6 sec (potency 10): about 17.6 a second.
- Coldrage Dagger: one bolt every 10 + 1 / (0.15 x 1.3) = 15.1 sec, about 254 (potency 95): about 17 a second; the slow
  is on top (stock's utility, worth nothing on a boss).

**Leveling caveat** (HANDOFF 4 and 8.1): a Normal copy scales by the tier ratio, budget(own level) / budget(66):
0.3635 at 40 (Cinder), 0.3808 at 41 and 42 (Glutton's Cleaver, Second Helping), 0.4673 at 44 (Hand of the Coldbringer,
Coldrage Dagger). At the required level the Normal copies read: the gout 30-33 at 35, the meal 83 a tick (332 in
all) at 37, a Shatter 155-170 at 39, the Rend 19 a tick at 36 (stock 18075: 15), the Frostbolt 55-60 at 37 (stock
13439: 20-30) (STAGE-RFDG-FX report; lib/test_razorfen_downs_effects.py pins
them).

**Normal floors** (G3 A, user 2026-12-12: the Blackfathom Deeps rule): the two rebuilt procs carry
`Effect(copy_floor={'normal': p})` so their Normal copies never read below the stock spell at the item's required level:
the Rend's base potency 3 (15 a tick at level 36, 18075's 15) and the Frostbolt's 19.5 (25 to 27.5 at level 37, about 26
on average; 13439's 20 to 30, 25 on average). Both sit below the plain ratio today (3.81 and 44.4), so the floors bind
only if a later retune lowers the Heroic numbers. The three trinkets read sensibly at their levels and carry none (G3 A:
a floor only for one that reads as nothing).

Rules (HANDOFF section 4): damage reaches enemies already in combat only, never one under a crowd control damage
breaks, never a player side unit; a cast rolls once (the scripts' CastStamp, filters first, then the roll); every
payout carries SUPPRESS_CASTER_PROCS (none feeds a proc); item auras get no Proc Chance; the wearer's own spells only,
never an item's. Name twins (allowed; nothing shared with the build): Shatter (Amnennar's Ice Lance follow-up),
Frostbolt (the stock 13439). None of the looks were checked in game; none is the build's (the Idol's Flame Spit pool,
the Fireball SV 516, Ice Lance SV 7906, Frost Armor SV 124, Chilled SV 675).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import pot_text, procs_on, scripted_by, spell

from source.items import dps_trinket_kit as kit

_ATTR0_NO_IMMUNITIES = 0x20000000
_ATTR0_NO_AURA_CANCEL = 0x80000000
_MECHANIC_SNARE = 11
_MECHANIC_BLEED = 15
_DISPEL_MAGIC = 1

# spell_proc (SpellMgr.h) the kit does not name
_PROC_FLAG_TAKEN_DAMAGE = 0x00100000
# "Your damaging spells or attacks" (the Hand, G11 A): landed harmful magic and none class spells and melee and ranged
# swings and abilities (0x11154); the damage type keeps hits that deal damage (U12 A).
_DAMAGING_SPELLS_OR_ATTACKS = kit.HARMFUL_SPELLS | kit.WEAPON_HITS

# Stock looks and icons, read from the client Spell.dbc by spell 2026-12-12 (none checked in game yet).
_SV_FLAMESPIT = 725             # Flamespit 11021: a fire missile (not the build's Flame Spit pool, not SV 516)
_ICON_FIREBALL = 185            # Flamespit 11021 / Fireball 133
_FLAMESPIT_SPEED = 24.0         # 11021's missile speed
_SV_FOOD = 51                   # Food 433: the eating look (a look only: no sitting, nothing interrupts)
_ICON_FOOD = 358                # Food 433
_ICON_WELL_FED = 59             # Well Fed 19705 (the lockout: full)
_SV_ICY_VEINS = 10148           # Icy Veins 12472: a frost glow on the hands
_ICON_ICY_VEINS = 2162          # Icy Veins 12472
_SV_FROST_SHOCK = 144           # Frost Shock 8056: an instant frost impact on the target
_ICON_SHATTER = 976             # Shatter 11170 / Frost Shock 8056
_SV_REND = 372                  # Rend 18075 (the stock Glutton's Cleaver proc's look, HANDOFF 4.1)
_ICON_REND = 245                # Rend 18075
_SV_FROSTBOLT = 13              # Frostbolt 13439 (the stock Coldrage Dagger proc's look, HANDOFF 4.1)
_ICON_FROSTBOLT = 188           # Frostbolt 13439
_FROSTBOLT_SPEED = 28.0         # 13439's missile speed

# Cinder of the Quenched Idol (G10 A)
_CINDER_CHANCE, _CINDER_ICD_MS = 20.0, 5000
_GOUT_POTENCY = 75.0                                  # direct, flat: about 201 at level 60
# Second Helping (G9 A)
_HELPING_THRESHOLD_PCT = 50                           # the doc: "falling below half health"
_MEAL_MS, _MEAL_TICK_MS = 8000, 2000                  # the doc: "healing you over 8 sec"
_MEAL_POTENCY = 32.0                                  # a tick, heal_periodic, flat: about 452
_FULL_MS = 120000                                     # the doc: "at most once every 2 min"
# Hand of the Coldbringer (G11 A)
_HAND_COOLDOWN_MS = 90000                             # the doc: "90 sec cooldown"
_HAND_MS = 20000                                      # G11 A: the charges last 20 sec
_HAND_CHARGES = 3                                     # the doc: "your next 3 damaging spells or attacks"
_SHATTER_POTENCY = 245.0                              # direct, flat: about 656 at level 60
# Glutton's Cleaver (G5 A, the stock 18075's shape)
_CLEAVER_CHANCE, _CLEAVER_ICD_MS = 20.0, 20000
_REND_MS, _REND_TICK_MS = 30000, 6000
_REND_POTENCY = 10.0                                  # a tick, flat: about 107
_REND_NORMAL_FLOOR = 3.0                              # G3 A: 15 a tick at level 36 (the stock 18075's 15)
# Coldrage Dagger (G5 A, G6 A, the stock 13439's shape)
_DAGGER_CHANCE, _DAGGER_ICD_MS = 15.0, 10000
_FROSTBOLT_POTENCY = 95.0                             # direct, flat: about 254 at level 60
_FROSTBOLT_NORMAL_FLOOR = 19.5                        # G3 A: 25-27.5 at level 37 (the stock 13439's 20-30)
_FROSTBOLT_SLOW_PCT = 50                              # G6 A: 13439's, every tier (G16 A)
_FROSTBOLT_SLOW_MS = 5000                             # 13439's


def _proc_trigger(trigger_spell: int) -> Effect:
    """A PROC_TRIGGER_SPELL aura on the wearer: the engine casts `trigger_spell` (the tier's copy) at the proc's
    target."""
    return Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=trigger_spell,
                  implicit_target_a=kit.TARGET_UNIT_CASTER)


def _weapon_proc(equip, flags: int, chance: float, cooldown_ms: int) -> None:
    """The weapon-hit proc row the Cinder, the Cleaver and the Dagger share: landed swings and abilities (`flags`:
    melee 0x14, or melee and ranged 0x154), damage type, hit phase, normal or critical, a flat chance, an internal
    cooldown."""
    procs_on(equip, proc_flags=flags, spell_type_mask=kit.PROC_SPELL_TYPE_DAMAGE,
             spell_phase_mask=kit.PROC_SPELL_PHASE_HIT, hit_mask=kit.PROC_HIT_NORMAL_OR_CRITICAL, chance=chance,
             cooldown_ms=cooldown_ms)


# =====================================================================================================================
# The Idol (Plaguemaw the Rotting)

# --- Cinder of the Quenched Idol (new trinket, Agility, Equip) -------------------------------------------------------

gout_of_flame_218861 = spell(
    id=218861, name='Gout of Flame', school=School.FIRE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=_GOUT_POTENCY, potency_kind='direct',
                    rebase_exempt=True,  # a flat amount per item level (G8 A)
                    time_basis_ms=kit.PAYOUT_MS, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_FIREBALL,
    notes='Razorfen Downs list, Cinder of the Quenched Idol: the gout, cast by the wearer (triggered by 218860) on the '
          'enemy hit. Fire, base potency 75 only (rebase exempt, T 1.5 s: about 201 at level 60 on the Heroic tier; '
          'G8 A); the tier copies scale it. A missile (Speed 24, Flamespit 11021\'s). DefenseType MAGIC, ALWAYS_HIT, '
          'NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: stock Flamespit 11021 (SV 725, a fire missile; icon 185), not '
          'the build\'s Flame Spit (a ground pool) nor its Fireball SV 516.',
    raw_overrides=kit.payout_raw('Spits a gout of flame at the enemy for {pot1} Fire damage.',
                                 SpellVisualID_1=_SV_FLAMESPIT, Speed=_FLAMESPIT_SPEED),
)

cinder_of_the_quenched_idol_218860 = kit.equip_aura(
    218860, 'Cinder of the Quenched Idol', School.FIRE, [_proc_trigger(gout_of_flame_218861.id)],
    'Your melee and ranged hits have a chance to spit a gout of flame at the target, dealing '
    + pot_text(gout_of_flame_218861) + ' Fire damage.',
    _ICON_FIREBALL,
    'Razorfen Downs list, Cinder of the Quenched Idol (The Idol, new trinket, Agility), the Equip (G10 A: "melee and '
    'ranged hits"): a passive PROC_TRIGGER_SPELL aura that casts 218861 on the enemy hit. spell_proc: landed melee '
    'and ranged swings and abilities (0x154: auto attacks of either hand, Auto Shot, Shoot and Throw, and melee and '
    'ranged abilities), damage type, hit phase, normal or critical, 20%, 5 s internal cooldown (the Fang of '
    'Aku\'mai\'s '
    '30% / 2 s was the starting point; a direct payout reads better rarer and bigger: one gout every 8.8 s at 1.3 '
    'landed hits a second, about 23 damage a second). spell_rfd_item_cinder_of_the_quenched_idol (the shared weapon '
    'proc script): the wearer\'s own hit (not an item\'s spell), the enemy hit alive, attackable, in combat, not under '
    'a crowd control damage breaks and never player side; one roll per cast (a Multi-Shot or a cleave rolls for its '
    'first such enemy). Item auras get no Proc Chance. scale="budget": the copy carries its own gout and proc row.',
    proc_type_mask=kit.WEAPON_HITS, proc_chance=int(_CINDER_CHANCE),
)
_weapon_proc(cinder_of_the_quenched_idol_218860, kit.WEAPON_HITS, _CINDER_CHANCE, _CINDER_ICD_MS)
scripted_by(cinder_of_the_quenched_idol_218860, 'spell_rfd_item_cinder_of_the_quenched_idol')

# =====================================================================================================================
# Glutton

# --- Second Helping (new trinket, Strength, Dodge, Equip; tank) ------------------------------------------------------

full_218864 = spell(
    id=218864, name='Full', school=School.NORMAL,
    attributes=kit.ATTR0_AURA_IS_DEBUFF | _ATTR0_NO_IMMUNITIES | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_FULL_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, implicit_target_a=kit.TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_WELL_FED,
    notes='Razorfen Downs list, Second Helping: the lockout ("at most once every 2 min"), cast by the wearer on itself '
          '(triggered) from spell_rfd_item_second_helping when the wearer eats. 120 s, a visible DUMMY marker: while '
          'it lasts the trinket cannot feed the wearer (G9 A, the tank trinket lockout: the Ringside Bell\'s Ringing '
          'Ears, the Cloak of Dark Protection\'s Darkness Spent). AURA_IS_DEBUFF and NO_AURA_CANCEL (no right-click); '
          'no dispel type (nothing dispels it); NO_IMMUNITIES (an immune wearer still gets it, and an immunity that '
          'purges harmful effects cannot strip it). One spell for every tier (no text names its id, so no tier copies '
          'it). SUPPRESS_CASTER_PROCS. Look: stock Well Fed icon 59.',
    raw_overrides=kit.raw('Your Second Helping cannot feed you.', 'Your Second Helping cannot feed you.',
                          spell_level=1, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)

second_helping_meal_218863 = spell(
    id=218863, name='Second Helping', school=School.NORMAL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_MEAL_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_HEAL, base_potency=_MEAL_POTENCY,
                    potency_kind='heal_periodic', rebase_exempt=True,  # a flat amount per item level (G9 A)
                    amplitude=_MEAL_TICK_MS, implicit_target_a=kit.TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_FOOD,
    notes='Razorfen Downs list, Second Helping: the meal, cast by the wearer on itself (triggered) from '
          'spell_rfd_item_second_helping. 8 s, a heal every 2 s, base potency 32 a tick only (heal_periodic, rebase '
          'exempt: about 452 a tick, about 1,810 in all at level 60 on the Heroic tier; G9 A, a tank self-heal: tanks '
          'carry little spell power); the tier copies scale it. The healer trinket REVIEW\'s snapshot finding: a heal '
          'over time fixes its tick at application (the wearer\'s healing done modifiers then); each tick still reads '
          'the wearer\'s healing taken modifiers live. A visible buff, not passive, no dispel type (an enemy cannot '
          'purge a meal). "Eat" is a look only (the stock Food look on the buff): no sitting, no channel, no aura '
          'interrupt flags, so nothing the wearer does ends it. DefenseType MAGIC (healing done modifiers and '
          'Versatility apply). SUPPRESS_CASTER_PROCS. Look: stock Food 433 (SV 51, icon 358).',
    raw_overrides=kit.raw('Heals you for {pot1} every $t1 sec for $d.', 'Eating: healing {pot1} every $t1 sec.',
                          spell_level=1, DefenseType=kit.DMG_CLASS_MAGIC, SpellVisualID_1=_SV_FOOD,
                          AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)

second_helping_218862 = spell(
    id=218862, name='Second Helping', school=School.NORMAL, attributes=kit.ATTR0_PASSIVE, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=_HELPING_THRESHOLD_PCT - 1,
                    implicit_target_a=kit.TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_FOOD,
    notes='Razorfen Downs list, Second Helping (Glutton, new trinket, Strength, Dodge; tank), the Equip (G9 A, the '
          'Ringside Bell / Cloak of Dark Protection shape at 50%): a passive DUMMY aura, effect 1 amount 50 = the '
          'health threshold in percent (BasePoints 49 + DieSides 1; every tier: a percent). spell_proc: any damage '
          'taken (0x100000: melee, spells and periodic ticks), TRIGGERED_CAN_PROC (a boss\'s triggered spell counts), '
          '100%, no internal cooldown in spell_proc (the lockout carries it: Full 218864, 120 s) and no SpellPhaseMask '
          '(taken flags sit outside REQ_SPELL_PHASE_PROC_FLAG_MASK; Dire Maul R m1). spell_rfd_item_second_helping: '
          'the wearer alive and below 50% of its health after the hit (the proc runs after the damage; a killing blow '
          'never feeds it; a wearer already below 50% when Full ends eats on the next hit), and no Full; then the '
          'wearer gets 218864 and casts the tier\'s 218863 on itself. Item auras get no Proc Chance. scale="budget": '
          'each copied tier carries its own Equip and meal. Bots: passive.',
    raw_overrides=kit.raw('When a hit leaves you below $s1% health, you eat a Second Helping, healing '
                          + pot_text(second_helping_meal_218863, variant='total') + ' over $218863d. This cannot '
                          f'occur more than once every {_FULL_MS // 60000} min.',
                          ProcTypeMask=_PROC_FLAG_TAKEN_DAMAGE, ProcChance=100),
)
procs_on(second_helping_218862, proc_flags=_PROC_FLAG_TAKEN_DAMAGE, attributes_mask=kit.PROC_ATTR_TRIGGERED_CAN_PROC,
         chance=100.0)
scripted_by(second_helping_218862, 'spell_rfd_item_second_helping')

# --- Glutton's Cleaver 10772 (one-hand axe, Agility, Equip) ----------------------------------------------------------

rend_218868 = spell(
    id=218868, name='Rend', school=School.NORMAL, mechanic=_MECHANIC_BLEED, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=_REND_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_potency=_REND_POTENCY,
                    potency_kind='periodic', rebase_exempt=True,  # a flat amount per item level (G8 A)
                    amplitude=_REND_TICK_MS, mechanic=_MECHANIC_BLEED, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY,
                    copy_floor={'normal': _REND_NORMAL_FLOOR})],
    spell_icon_id=_ICON_REND,
    notes='Razorfen Downs list, Glutton\'s Cleaver 10772: the bleed (G5 A: the stock 18075 rebuilt on potency in the '
          'same shape), cast by the wearer (triggered by 218867) on the enemy hit. Physical, base potency 10 a tick '
          'only (rebase exempt, periodic, T 6 s: about 107 a tick at level 60 on the Heroic tier), a tick every 6 s '
          'for 30 s (18075\'s; kept: a 3 s tick would read half the number against the stock 15 for no gain), no '
          'stacks, no dispel type: a new one refreshes it. Mechanic BLEED 15 on the spell and the effect, so armor '
          'never reduces a tick (Unit::IsDamageReducedByArmor). DefenseType MELEE (18075\'s; the Prison Shank and '
          'Savage Rend precedent): its ticks never pass Unit::CalculateSpellDamageTaken, so the Haunted set\'s '
          'Haunting Mark (ModifySpellDamageTaken, melee and ranged classes) is never consumed by it and needs no skip. '
          'Up about 99% of the time (a proc every 23.8 s): about 17.6 damage a second. Normal floor base potency 3 '
          '(G3 A: 15 a tick at level 36, 18075\'s 15). ALWAYS_HIT (no dodge, parry or miss on the '
          'application), NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: stock Rend 18075 (SV 372, icon 245). The stock '
          '18075 is not touched.',
    raw_overrides=kit.payout_raw('Wounds the enemy for {pot1} Physical damage every $t1 sec for $d.',
                                 'Bleeding: {pot1} Physical damage every $t1 sec.', defense=kit.DMG_CLASS_MELEE,
                                 SpellVisualID_1=_SV_REND),
)

gluttons_cleaver_218867 = kit.equip_aura(
    218867, "Glutton's Cleaver", School.NORMAL, [_proc_trigger(rend_218868.id)],
    'Your melee hits have a chance to wound the target, causing it to bleed for ' + pot_text(rend_218868)
    + ' Physical damage every $218868t1 sec for $218868d.',
    _ICON_REND,
    'Razorfen Downs list, Glutton\'s Cleaver 10772 (Glutton, one-hand axe, Agility), the new Equip (G5 A: the stock '
    'Chance on hit 18075 rebuilt): a passive PROC_TRIGGER_SPELL aura that casts 218868 on the enemy hit. spell_proc: '
    'landed melee swings and melee abilities (0x14, either hand; ranged excluded), damage type, hit phase, normal or '
    'critical, 20%, 20 s internal cooldown (a flat chance, not the stock 1.7 procs a minute: module docstring). '
    'spell_rfd_item_gluttons_cleaver (the shared weapon proc script): one roll per cast, the payout rule. Item auras '
    'get no Proc Chance. The stock 18075 is not touched: the item simply drops its slot. scale="budget": the copy '
    'carries its own bleed and proc row.',
    proc_type_mask=kit.MELEE_HITS, proc_chance=int(_CLEAVER_CHANCE),
)
_weapon_proc(gluttons_cleaver_218867, kit.MELEE_HITS, _CLEAVER_CHANCE, _CLEAVER_ICD_MS)
scripted_by(gluttons_cleaver_218867, 'spell_rfd_item_gluttons_cleaver')

# =====================================================================================================================
# Amnennar the Coldbringer

# --- Hand of the Coldbringer (new trinket, Versatility, Cooldown Haste, Use) -----------------------------------------

shatter_218866 = spell(
    id=218866, name='Shatter', school=School.FROST, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=_SHATTER_POTENCY, potency_kind='direct',
                    rebase_exempt=True,  # a flat amount per item level (G8 A)
                    time_basis_ms=kit.PAYOUT_MS, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_SHATTER,
    notes='Razorfen Downs list, Hand of the Coldbringer: the Shatter, cast by the wearer (triggered by 218865, one '
          'charge) on the enemy its damaging spell or attack hit. Frost, base potency 245 only (rebase exempt, T 1.5 '
          's: about 656 at level 60 on the Heroic tier; G8 A); the tier copies scale it. Instant, an impact on the '
          'target. DefenseType MAGIC, ALWAYS_HIT, NO_REFLECTION, SUPPRESS_CASTER_PROCS (a triggered hit: it spends no '
          'charge and feeds no proc). Amnennar\'s Shatter (the build\'s Ice Lance follow-up) is another spell: nothing '
          'shared. Look: stock Frost Shock 8056 (SV 144, an instant frost impact; Shatter icon 976), not the build\'s '
          'Ice Lance SV 7906.',
    raw_overrides=kit.payout_raw('Shatters the enemy for {pot1} Frost damage.', SpellVisualID_1=_SV_FROST_SHOCK),
)

hand_of_the_coldbringer_218865 = spell(
    id=218865, name='Hand of the Coldbringer', school=School.FROST, cast_time_ms=0, cooldown_ms=_HAND_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_HAND_MS,
    effects=[_proc_trigger(shatter_218866.id)],
    spell_icon_id=_ICON_ICY_VEINS,
    notes='Razorfen Downs list, Hand of the Coldbringer (Amnennar the Coldbringer, new trinket, no primary, '
          'Versatility, Cooldown Haste), the Use (G11 A): 90 s cooldown, off the GCD (StartRecoveryCategory 0; '
          'Cooldown Haste never touches an item\'s cooldown), 20 s on the wearer: a visible PROC_TRIGGER_SPELL buff '
          'with 3 charges (ProcCharges and spell_proc Charges 3) that casts 218866 on the enemy hit. spell_proc: '
          'landed harmful magic and none class spells and melee and ranged swings and abilities (0x11154), damage '
          'type, hit phase (U12 A: a damage over time\'s application with no initial hit spends nothing), normal or '
          'critical, 100%. spell_rfd_item_hand_of_the_coldbringer: the wearer\'s own spell or swing (never an '
          'item\'s), '
          'the enemy hit alive, attackable, in combat, not under a crowd control damage breaks, never player side; '
          'then one charge per cast (CastStamp: an Arcane Explosion, a Multi-Shot or a cleave spends one, on its '
          'first enemy that passes). Triggered hits spend nothing (no TRIGGERED_CAN_PROC): channeled area spells '
          'whose ticks are triggered casts (Blizzard 42208) spend no charge. The engine drops a charge on each '
          'proc and removes the buff at 0. A positive self aura with an APPLY_AURA effect (PROC_TRIGGER_SPELL on the '
          'caster reads positive in SpellInfo::_IsPositiveEffect): the bots\' "use trinket" presses it on boss and '
          'hard pulls, every role (it raises no damage taken). Item auras get no Proc Chance. scale="budget": each '
          'tier its own Use, cooldown and Shatter (G17 A). SUPPRESS_CASTER_PROCS. Look: stock Icy Veins 12472 (SV '
          '10148, a frost glow on the hands; icon 2162).',
    raw_overrides=kit.use_raw('Your next $n damaging spells or attacks within $d Shatter the target for '
                              + pot_text(shatter_218866) + ' Frost damage.',
                              'Your damaging spells and attacks Shatter the target.',
                              ProcTypeMask=_DAMAGING_SPELLS_OR_ATTACKS, ProcChance=100, ProcCharges=_HAND_CHARGES,
                              SpellVisualID_1=_SV_ICY_VEINS),
)
procs_on(hand_of_the_coldbringer_218865, proc_flags=_DAMAGING_SPELLS_OR_ATTACKS,
         spell_type_mask=kit.PROC_SPELL_TYPE_DAMAGE, spell_phase_mask=kit.PROC_SPELL_PHASE_HIT,
         hit_mask=kit.PROC_HIT_NORMAL_OR_CRITICAL, chance=100.0, charges=_HAND_CHARGES)
scripted_by(hand_of_the_coldbringer_218865, 'spell_rfd_item_hand_of_the_coldbringer')

# --- Coldrage Dagger 10761 (one-hand dagger, Agility, Equip) ---------------------------------------------------------

frostbolt_218870 = spell(
    id=218870, name='Frostbolt', school=School.FROST, dispel=_DISPEL_MAGIC, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=_FROSTBOLT_SLOW_MS,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=_FROSTBOLT_POTENCY, potency_kind='direct',
                    rebase_exempt=True,  # a flat amount per item level (G8 A)
                    time_basis_ms=kit.PAYOUT_MS, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY,
                    copy_floor={'normal': _FROSTBOLT_NORMAL_FLOOR}),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DECREASE_SPEED,
                    base_points=-(_FROSTBOLT_SLOW_PCT + 1), mechanic=_MECHANIC_SNARE,
                    implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_FROSTBOLT,
    notes='Razorfen Downs list, Coldrage Dagger 10761: the bolt (G5 A: the stock 13439 rebuilt on potency in the same '
          'shape; G6 A: its slow stays), cast by the wearer (triggered by 218869) on the enemy hit. Effect 1: Frost, '
          'base potency 95 only (rebase exempt, T 1.5 s: about 254 at level 60 on the Heroic tier; G8 A); the tier '
          'copies scale it; Normal floor 19.5 (G3 A: 25-27.5 at level 37, 13439\'s 20-30). Effect 2: movement '
          '-50% for 5 s (MOD_DECREASE_SPEED, BasePoints -51 + DieSides 1, mechanic SNARE 11: a snare-immune boss '
          'ignores it), the same on every tier (a percent, G16 A: the copies keep it). Dispel type Magic (13439\'s). '
          'A bolt (Speed 28, 13439\'s). DefenseType MAGIC (13439\'s), ALWAYS_HIT, NO_REFLECTION, '
          'SUPPRESS_CASTER_PROCS. Look: stock Frostbolt 13439 (SV 13, icon 188). The stock 13439 (also on Hammer of '
          'the Northern Wind 810, Frost Tiger Blade 3854 and Winter\'s Bite 10623) is not touched.',
    raw_overrides=kit.payout_raw('Launches a bolt of frost at the enemy for {pot1} Frost damage, slowing its movement '
                                 'by $s2% for $d.', 'Movement slowed by $s2%.', SpellVisualID_1=_SV_FROSTBOLT,
                                 Speed=_FROSTBOLT_SPEED),
)

coldrage_dagger_218869 = kit.equip_aura(
    218869, 'Coldrage Dagger', School.FROST, [_proc_trigger(frostbolt_218870.id)],
    'Your melee hits have a chance to launch a bolt of frost at the target, dealing ' + pot_text(frostbolt_218870)
    + ' Frost damage and slowing its movement by $218870s2% for $218870d.',
    _ICON_FROSTBOLT,
    'Razorfen Downs list, Coldrage Dagger 10761 (Amnennar the Coldbringer, one-hand dagger, Agility), the new Equip '
    '(G5 A: the stock Chance on hit 13439 rebuilt): a passive PROC_TRIGGER_SPELL aura that casts 218870 on the enemy '
    'hit. spell_proc: landed melee swings and melee abilities (0x14, either hand; ranged excluded), damage type, hit '
    'phase, normal or critical, 15%, 10 s internal cooldown (a flat chance, not the stock 3.3 procs a minute: one bolt '
    'every 15.1 s at 1.3 landed melee hits a second, about 17 damage a second). spell_rfd_item_coldrage_dagger (the '
    'shared weapon proc script): one roll per cast, the payout rule. Item auras get no Proc Chance. The stock 13439 is '
    'not touched: the item simply drops its slot. scale="budget": the copy carries its own bolt and proc row.',
    proc_type_mask=kit.MELEE_HITS, proc_chance=int(_DAGGER_CHANCE),
)
_weapon_proc(coldrage_dagger_218869, kit.MELEE_HITS, _DAGGER_CHANCE, _DAGGER_ICD_MS)
scripted_by(coldrage_dagger_218869, 'spell_rfd_item_coldrage_dagger')
