"""
The Stratholme list item effects that are not stock spells (dps trinket effects stage 1, 2026-12-10,
.agents/plans/dps-trinket-effects/, user pick A; dps_trinket_kit.py has the shared rules): the Uses of Ramstein's
Lightning Bolts and of Cannonball Runner, which replace their kept stock Uses (17668, a 200 Nature burst; 6251, Summon
Crimson Cannon, a stock guardian that only fires at enemies attacking it). The hard mode items are
stratholme_hard_mode_effects.py.

Ids: the `stratholme_items` reservation 205660-205699 (source/ids.yaml); 205660-205672 are
stratholme_hard_mode_effects.py, this file takes 205673-205677, 205678-205699 spare. The cannon's look is creature
300470 (source/npcs/stratholme/items.py), the first of the reservation's creature slice 300470-300474.

  205673  Ramstein's Lightning Bolts  Use (2 min, off the GCD): a 1 sec aura on the wearer, a PERIODIC_TRIGGER_SPELL
                                  every 1 sec that casts 205674 once (the stock 17668's shape).
  205674  Ramstein's Lightning Bolts  the pulse: Nature, up to 5 enemies within 10 yd of the wearer (MaxTargets 5),
                                  base potency 333 only (rebase exempt: about 890 a target at level 60 on the Heroic
                                  tier). spell_strat_item_ramsteins_lightning_bolts: the area keeps only enemies a
                                  payout may reach (in combat, no breakable crowd control, not on a player's side);
                                  the engine then keeps 5 of them at random (Spell::SelectImplicitAreaTargets trims to
                                  MaxAffectedTargets after the script's filter).
  205675  Cannonball Runner       Use (2 min, off the GCD): 10 sec on the wearer, a PERIODIC_DUMMY every 2 sec.
                                  spell_strat_item_cannonball_runner: on apply it sets the look-only Crimson Cannon
                                  (300470) beside the wearer; each tick the cannon fires at the wearer's target (its
                                  selection, else its victim) when a payout may reach it within 40 yd and in the
                                  cannon's line of sight: the look 205676 from the cannon, the damage 205677 (the
                                  tier's) from the wearer. On removal the cannon goes.
  205676  Cannon Fire             the look: a DUMMY from the cannon at the target, no effect (SV 612, the stock
                                  cannon's shot). One spell for every tier.
  205677  Cannonball              Fire, the target, base potency 200 only (rebase exempt: about 535 at level 60 on
                                  the Heroic tier); 5 shots, about 2,675 every 2 min.

**Sizing**: the 0.7 discount takes about 22 damage a second (dps_trinket_kit.py "Sizing"), about 2,640 every 2 min.
User ruling M2 = A (2026-12-10): Ramstein's is an AoE button sized for 3 targets, about 890 a target (3 x 890 = about
2,670 a Use), at most 5 enemies (about 4,450 a Use); one enemy takes about 890. The Cannonball is Fire, not Physical, so
armor never cuts the flat number (a design call).

Both Uses are positive self auras: the bots' "use trinket" presses them. The scripts are modules/mod-dungeon-bosses
src/DpsTrinkets/dps_trinkets.cpp (ids mirrored in DpsTrinketsLogic.h). The looks were not checked in game.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import pot_text, scripted_by, spell

from source.items import dps_trinket_kit as kit

_SV_RAMSTEIN_USE = 4679         # 17668
_SV_RAMSTEIN_PULSE = 4680       # 17669
_ICON_RAMSTEIN = 320            # 17668
_ICON_CANNON = 132              # Summon Crimson Cannon 6251
_SV_CANNON_SHOT = 612           # the plan's pick
_CANNON_SHOT_SPEED = 25.0

_RAMSTEIN_MS = 1000             # SpellDuration 36 (17668): one pulse
_RAMSTEIN_RADIUS = 10.0         # radius index 13 (17669)
_RAMSTEIN_POTENCY = 333.0       # user ruling M2 = A: sized for 3 targets, about 890 each
_RAMSTEIN_MAX_TARGETS = 5
_CANNON_MS = 10000
_CANNON_TICK_MS = 2000
_CANNONBALL_POTENCY = 200.0

# --- Ramstein's Lightning Bolts 13515 (Ramstein the Gorger, trinket, Use) --------------------------------------------

ramsteins_pulse_205674 = spell(
    id=205674, name="Ramstein's Lightning Bolts", school=School.NATURE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=_RAMSTEIN_POTENCY, potency_kind='direct',
                    rebase_exempt=True,  # a flat amount per item level (user rule 2026-12-10)
                    time_basis_ms=kit.PAYOUT_MS, implicit_target_a=kit.TARGET_SRC_CASTER,
                    implicit_target_b=kit.TARGET_UNIT_SRC_AREA_ENEMY, radius_yards=_RAMSTEIN_RADIUS)],
    spell_icon_id=_ICON_RAMSTEIN,
    notes="Stratholme list, Ramstein's Lightning Bolts: the pulse, cast by the wearer (triggered by 205673's "
          'periodic) on up to 5 enemies within 10 yd (MaxTargets 5; user ruling M2 = A, 2026-12-10). Nature, base '
          'potency 333 only, rebase exempt, T 1.5 s: about 890 a target at level 60 on the Heroic tier (sized for 3 '
          'targets: about 2,670 a Use); the tier copies scale it. spell_strat_item_ramsteins_lightning_bolts filters '
          'the area to enemies a payout may reach; the engine then keeps 5 at random. DefenseType '
          'MAGIC, ALWAYS_HIT, NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: stock 17669 (SV 4680, icon 320).',
    raw_overrides=kit.payout_raw('Strikes up to $i enemies in combat within $a1 yd for {pot1} Nature damage.',
                                 SpellVisualID_1=_SV_RAMSTEIN_PULSE, MaxTargets=_RAMSTEIN_MAX_TARGETS),
)
scripted_by(ramsteins_pulse_205674, 'spell_strat_item_ramsteins_lightning_bolts')

ramsteins_lightning_bolts_205673 = spell(
    id=205673, name="Ramstein's Lightning Bolts", school=School.NATURE, cast_time_ms=0,
    cooldown_ms=kit.ITEM_USE_COOLDOWN_MS, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
    range_yards=RANGE_SELF, duration_ms=_RAMSTEIN_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_TRIGGER_SPELL,
                    trigger_spell=ramsteins_pulse_205674.id, amplitude=_RAMSTEIN_MS,
                    implicit_target_a=kit.TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_RAMSTEIN,
    notes="Stratholme list, Ramstein's Lightning Bolts 13515 (Ramstein the Gorger, trinket), the Use (dps trinket "
          'effects, user pick A; replaces the kept stock 17668 and its 200 Nature burst): 2 min cooldown, off the '
          'GCD, a 1 s aura on the wearer whose periodic casts 205674 once (the stock shape). A positive self aura '
          '(the periodic\'s triggered spell targets enemies): the bots\' "use trinket" presses it. scale="budget": '
          'the copy carries its own pulse. Look: stock 17668 (SV 4679, icon 320).',
    raw_overrides=kit.use_raw(f'Harness the power of lightning to strike up to {_RAMSTEIN_MAX_TARGETS} enemies in '
                              'combat within $205674a1 yd for '
                              + pot_text(ramsteins_pulse_205674) + ' Nature damage.',
                              'Harnessing the power of lightning.', SpellVisualID_1=_SV_RAMSTEIN_USE),
)

# --- Cannonball Runner 13382 (Cannon Master Willey, trinket, Use) ----------------------------------------------------

cannonball_205677 = spell(
    id=205677, name='Cannonball', school=School.FIRE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=_CANNONBALL_POTENCY, potency_kind='direct',
                    rebase_exempt=True,  # a flat amount per item level (user rule 2026-12-10)
                    time_basis_ms=kit.PAYOUT_MS, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_CANNON,
    notes='Stratholme list, Cannonball Runner: one shot, cast by the wearer (triggered) at the target from '
          'spell_strat_item_cannonball_runner each time the cannon fires. Fire (a design call: armor never cuts the '
          'flat number), base potency 200 only, rebase exempt, T 1.5 s: about 535 at level 60 on the Heroic tier; '
          'the tier copies scale it. IGNORE_LINE_OF_SIGHT (the script checks the cannon\'s line of sight instead of '
          'the wearer\'s). DefenseType MAGIC, ALWAYS_HIT, NO_REFLECTION, SUPPRESS_CASTER_PROCS. No look of its own: '
          'the cannon\'s 205676 is the shot.',
    raw_overrides=kit.payout_raw('Fires a cannonball at the enemy for {pot1} Fire damage.',
                                 attributes_ex2=kit.ATTR2_IGNORE_LINE_OF_SIGHT),
)

cannon_fire_205676 = spell(
    id=205676, name='Cannon Fire', school=School.FIRE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=kit.TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_CANNON,
    notes='Stratholme list, Cannonball Runner: the shot\'s look, cast by the Crimson Cannon (300470, triggered) at '
          'the target from spell_strat_item_cannonball_runner. A DUMMY with no handler: nothing but the missile (SV '
          '612, speed 25). One spell for every tier (no text names its id; it carries no number). '
          'SUPPRESS_CASTER_PROCS, NO_CAST_LOG.',
    raw_overrides=kit.raw('', spell_level=1, SpellVisualID_1=_SV_CANNON_SHOT, Speed=_CANNON_SHOT_SPEED,
                          AttributesEx2=kit.ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS | kit.ATTR3_ALWAYS_HIT,
                          AttributesEx4=kit.ATTR4_NO_CAST_LOG),
)

cannonball_runner_205675 = spell(
    id=205675, name='Cannonball Runner', school=School.FIRE, cast_time_ms=0, cooldown_ms=kit.ITEM_USE_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_CANNON_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DUMMY, amplitude=_CANNON_TICK_MS,
                    implicit_target_a=kit.TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_CANNON,
    notes='Stratholme list, Cannonball Runner 13382 (Cannon Master Willey, trinket), the Use (dps trinket effects, '
          'user pick A; replaces the kept stock 6251, Summon Crimson Cannon): 2 min cooldown, off the GCD, a visible '
          '10 s buff on the wearer, a PERIODIC_DUMMY every 2 s (5 shots). spell_strat_item_cannonball_runner: on '
          'apply the look-only Crimson Cannon (300470) beside the wearer; each tick the wearer\'s target (its '
          'selection, else its victim), when a payout may reach it, within 40 yd of the cannon and in its line of '
          'sight: the cannon casts 205676 (the look), the wearer the tier\'s 205677. On removal the cannon despawns. '
          'A positive self aura: the bots\' "use trinket" presses it. scale="budget": the copy carries its own '
          'Cannonball.',
    raw_overrides=kit.use_raw('Call a Crimson Cannon to your side for $d. Every $t1 sec it fires at your target '
                              'for ' + pot_text(cannonball_205677) + ' Fire damage.',
                              'A Crimson Cannon fires at your target.'),
)
scripted_by(cannonball_runner_205675, 'spell_strat_item_cannonball_runner')
