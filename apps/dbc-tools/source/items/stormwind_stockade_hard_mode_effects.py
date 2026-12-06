"""
The three Stormwind Stockade hard mode item effects (the Stormwind Stockade gear stage, SG-HM; HANDOFF section 3.2;
designer text: docs/dungeons/stormwind-stockade-rework.md ## Loot, "Hard mode: Bazil Thredd, Storm the Room", approved
2026-11-30, rulings 41 and 47): Stockade Guard's Lantern, Riot Leader's Whistle and Blade Left in the Dark. The items
are stormwind_stockade_hard_mode.py; the list effects are stormwind_stockade_effects.py.

The Blade's strike comes from potency (user rule: everything on potency) and grows with the tier: the Blade is
`scale="budget"` (every tier above the hard mode ladder's 71 carries copies of its aura, mark and strike, and the
script casts its tier's copy, ItemSpellCopies::Resolve). The Whistle is `scale="budget"` too since the user's G3 B + C
ruling (2026-12-05): its guards' Riot Strike is potency and grows with the tier. The Lantern (10% on every tier, G5 A)
carries no number that grows, so it is one spell for every tier (not scaled): a player holding two tiers shares one
cooldown. The scripts are modules/mod-dungeon-bosses src/Stockade/stockade_items.cpp
(ids mirrored in StockadeItemsLogic.h); the Whistle's guard is source/npcs/stormwind_stockade/hard_mode_items.py
(creature 301350).

Ids: the `stormwind_stockade_items` reservation 216500-216539 (source/ids.yaml); the hard mode effects take
216520-216539, this file 216520-216529.

  216520  Stockade Guard's Lantern  Use (3 min, off the GCD): 10 sec on the wearer, a PERIODIC_DUMMY every 1 sec, radius
                                  8 yd. spell_stockade_item_guards_lantern hangs the lantern at the wearer's feet
                                  (216523, the look) and at once and every second lights each group member (party or
                                  raid) and their pets, the wearer included (G4 A), alive within 8 yd of the lantern
                                  and in its sight, with 216521; a unit carrying Night Blind 216522 is lit only by the
                                  lantern that gave it. A unit lit for the first time gets 216522.
  216521  Lantern Light           10% less damage taken (MOD_DAMAGE_PERCENT_TAKEN -10, every school), 2 sec, refreshed
                                  every second near the lantern. 10% on every tier (G5 A).
  216522  Night Blind             the 3 min lockout: "Cannot be lit by another lantern." One spell for every tier,
                                  kept through death and immunities (the Recently Rallied 212002 attributes).
  216523  Stockade Guard's Lantern  the hanging lantern's look: a 10 sec ally-side ground aura at the spot (no effect).
  216524  Riot Leader's Whistle   Use (3 min, off the GCD): 15 sec on the wearer, a PERIODIC_DUMMY every 1 sec, effect 2
                                  DUMMY amount 2 = the guards, effect 3 DUMMY amount 50 = each guard's health in percent
                                  of the wearer's maximum health. spell_stockade_item_riot_leaders_whistle refuses the
                                  cast with no non-boss enemy in combat with the wearer (G11 A); otherwise two Stockade
                                  Guards (301350) appear beside the wearer, and every second each one holds a
                                  different enemy: a creature alive, in combat with the wearer, attackable, not a boss,
                                  not under a breakable crowd control, not player controlled (no pet: nothing in duels
                                  or battlegrounds), not immune to NPCs or to taunt, with a threat list, not held by
                                  another wearer's guard, nearest the wearer first, re-taunting it (216525) until it
                                  dies or no longer qualifies, then the next. Every 2 sec each guard in melee reach of
                                  its enemy strikes it (the tier's 216529, G3 B). The guards can be killed (G3 C); a
                                  dead guard holds nothing, so the living one can take its enemy. They leave with the
                                  aura.
  216525  Riot Taunt              the guard's taunt on its enemy: ATTACK_ME and a 2 sec MOD_TAUNT (re-cast every
                                  second).
  216526  Blade Left in the Dark  Equip: a passive DUMMY proc aura. Landed melee swings and abilities, 15%, 10 sec
                                  internal cooldown. spell_stockade_item_blade_left_in_the_dark: one roll per cast, the
                                  enemy alive, attackable, in combat, not under a breakable crowd control and carrying
                                  no mark of any tier; casts the tier's 216527 on it.
  216527  Left in the Dark        the mark: a 2 sec DUMMY debuff. spell_stockade_item_left_in_the_dark: when it runs
                                  out, the wearer (alive, same map) strikes the target with the tier's 216528 on its
                                  next update.
  216528  Strike from the Shadows  Physical, melee class, attack power potency 120 (T 1.5 sec), cannot be dodged,
                                  parried or blocked (G12 A). Triggered and SUPPRESS_CASTER_PROCS: it rolls no procs.
  216529  Riot Strike             a guard's blow (G3 B): Physical, melee class, attack power potency 40 (T 1.5 sec),
                                  cast by the wearer on the guard's held enemy every 2 sec (the wearer's attack power,
                                  scaled per tier). No dodge, parry or block; rolls no procs.
  216530-216539  spare

"A boss" (the Uldaman rule, HANDOFF section 3.2): a creature the engine calls a boss (world boss, dungeon boss), one
whose template binds the instance, or one running a BossAI script. Bruegal Ironknuckle is none of these until the build
registers him, so the guards hold him today (STAGE-SG-HM report).

Every number is a proposal waiting for the designer (STAGE-SG-HM report). None of the looks were checked in game.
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
_TARGET_DEST_DYNOBJ_ALLY = 29
_TARGET_DEST_DEST = 87

_ATTR0_PASSIVE = 0x00000040
_ATTR0_NO_ACTIVE_DEFENSE = 0x00200000
_ATTR0_AURA_IS_DEBUFF = 0x04000000
_ATTR0_NO_IMMUNITIES = 0x20000000
_ATTR1_NO_REFLECTION = 0x00000080
_ATTR2_IGNORE_LINE_OF_SIGHT = 0x00000004
_ATTR3_SUPPRESS_CASTER_PROCS = 0x00010000
_ATTR3_ALLOW_AURA_WHILE_DEAD = 0x00100000
_ATTR4_NO_CAST_LOG = 0x00000001
_ATTR5_NO_CASTER_AURA_ICON = 0x08000000

_DMG_CLASS_MELEE = 2
_SCHOOL_MASK_ALL = 127
_EFFECT_ATTACK_ME = 114         # SPELL_EFFECT_ATTACK_ME (Taunt 355's effect 1)

# spell_proc (SpellMgr.h)
_PROC_FLAG_DONE_MELEE_AUTO_ATTACK = 0x00000004
_PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS = 0x00000010
_PROC_SPELL_TYPE_DAMAGE = 0x1
_PROC_SPELL_PHASE_HIT = 0x2
_PROC_HIT_NORMAL_OR_CRITICAL = 0x1 | 0x2

_MELEE_HITS = _PROC_FLAG_DONE_MELEE_AUTO_ATTACK | _PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS  # 0x14

# Stock looks and icons, read from Spell.dbc by spell (none checked in game yet).
_SV_FLARE = 10387               # Flare 1543: a light on the ground (the hanging lantern's glow)
_ICON_FLARE = 136               # Flare 1543
_ICON_FORBEARANCE = 236         # Forbearance 25771 (a lockout)
_ICON_LIGHTS_GRACE = 2141       # Light's Grace 31834
_SV_DIVINE_FAVOR = 7424         # Divine Favor 20216
_SV_TAUNT = 34                  # Taunt 355
_ICON_TAUNT = 24                # Taunt 355
_ICON_MOCKING_BLOW = 1477       # Mocking Blow 694 (a guard's call)
_SV_AMBUSH = 155                # Ambush 8676
_ICON_AMBUSH = 856              # Ambush 8676
_ICON_BLIND = 48                # Blind 2094 (the dark)

_PROC_PAYOUT_MS = 1500          # an off-GCD payout's time basis (the Deadmines items' precedent)

_LANTERN_MS = 10000
_LANTERN_COOLDOWN_MS = 180000
_LANTERN_PULSE_MS = 1000
_LANTERN_RADIUS = 8.0
_LIGHT_MS = 2000                # refreshed every second near the lantern
_LIGHT_PCT = 10
_NIGHT_BLIND_MS = 180000
_WHISTLE_MS = 15000
_WHISTLE_COOLDOWN_MS = 180000
_WHISTLE_PULSE_MS = 1000
_WHISTLE_GUARDS = 2
_GUARD_HEALTH_PCT = 50       # of the wearer's maximum health (G3 C)
_RIOT_STRIKE_POTENCY = 40.0  # a blow every 2 sec per guard (G3 B)
_TAUNT_HOLD_MS = 2000           # re-cast every second
_BLADE_CHANCE = 15.0
_BLADE_ICD_MS = 10000
_MARK_MS = 2000
_STRIKE_POTENCY = 120.0


def _raw(desc: str = '', aura_desc: str = '', spell_level: int = 0, **more) -> dict:
    return {'SpellClassSet': 0, 'EquippedItemClass': -1, 'SpellLevel': spell_level, 'CastingTimeIndex': 1,
            'Description_Lang_enUS': desc, 'AuraDescription_Lang_enUS': aura_desc, **_TEXT_MASKS, **more}


def _dummy(amount: int, **more) -> Effect:
    """A DUMMY aura on the caster whose amount is `amount` (BasePoints + the 1 of the die)."""
    return Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=amount - 1,
                  implicit_target_a=_TARGET_UNIT_CASTER, **more)


def _pulse(amplitude: int, **more) -> Effect:
    """A PERIODIC_DUMMY on the caster (the script's clock)."""
    return Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DUMMY, base_points=0, amplitude=amplitude,
                  implicit_target_a=_TARGET_UNIT_CASTER, **more)


# =====================================================================================================================
# Hard mode: Bazil Thredd, Storm the Room

# --- Stockade Guard's Lantern (held in off-hand, Use) ----------------------------------------------------------------

lantern_light_216521 = spell(
    id=216521, name='Lantern Light', school=School.HOLY, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=_LIGHT_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                    base_points=-_LIGHT_PCT - 1, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=_TARGET_UNIT_TARGET_ALLY)],
    spell_icon_id=_ICON_LIGHTS_GRACE,
    notes='Stormwind Stockade hard mode, Stockade Guard\'s Lantern: the light, cast by the wearer (triggered) from '
          'spell_stockade_item_guards_lantern on each lit unit within the lantern\'s 8 yd, every second. Damage taken '
          '-10% (MOD_DAMAGE_PERCENT_TAKEN, BasePoints -11 + DieSides 1, every school 127; the Deadmines Roaring Flame '
          '205407 number), 2 s, so it fades a second after the unit steps out or the lantern goes. 10% on every tier '
          '(G5 A: the item\'s stats grow, the effect does not). IGNORE_LINE_OF_SIGHT: the script checks the sight '
          'from the lantern\'s spot, never the wearer\'s. Look: stock Divine Favor SV 7424 on the lit unit.',
    raw_overrides=_raw('Damage taken reduced by $s1%.', 'Lit by a Stockade Guard\'s Lantern: damage taken reduced by '
                       '$s1%.', spell_level=1, SpellVisualID_1=_SV_DIVINE_FAVOR,
                       AttributesEx2=_ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS,
                       AttributesEx4=_ATTR4_NO_CAST_LOG),
)

night_blind_216522 = spell(
    id=216522, name='Night Blind', school=School.HOLY, attributes=_ATTR0_AURA_IS_DEBUFF | _ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=_NIGHT_BLIND_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=_TARGET_UNIT_TARGET_ALLY)],
    spell_icon_id=_ICON_FORBEARANCE,
    notes='Stormwind Stockade hard mode, Stockade Guard\'s Lantern: the lockout (an ally lit by one lantern cannot be '
          'lit by another for 3 min). A 3 min DUMMY debuff (AURA_IS_DEBUFF, so it cannot be clicked off), put on a '
          'unit by the lantern\'s wearer the first time that lantern lights it; a lantern lights a unit carrying it '
          'only when that lantern gave it (the script\'s set of lit units). The Recently Rallied 212002 attributes: '
          'NO_IMMUNITIES (a school immunity cannot purge it) and ALLOW_AURA_WHILE_DEAD (death keeps it). '
          'IGNORE_LINE_OF_SIGHT (the lantern\'s spot is the sight check; a unit whose Night Blind fails is neither lit '
          'nor remembered). One spell for every tier: 216520\'s text names the 3 min as a literal, never $216522d.',
    raw_overrides=_raw(aura_desc='Cannot be lit by another Stockade Guard\'s Lantern.', spell_level=1,
                       AttributesEx2=_ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=_ATTR3_ALLOW_AURA_WHILE_DEAD,
                       AttributesEx4=_ATTR4_NO_CAST_LOG),
)

lantern_look_216523 = spell(
    id=216523, name="Stockade Guard's Lantern", school=School.HOLY, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=_LANTERN_MS,
    effects=[Effect(type=EffectType.PERSISTENT_AREA_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=_TARGET_DEST_DEST, implicit_target_b=_TARGET_DEST_DYNOBJ_ALLY,
                    radius_yards=_LANTERN_RADIUS)],
    spell_icon_id=_ICON_FLARE,
    notes='Stormwind Stockade hard mode, Stockade Guard\'s Lantern: the hanging lantern\'s look, cast by the wearer '
          '(triggered) from spell_stockade_item_guards_lantern at its own feet when the Use lands. A 10 s ally-side '
          'ground aura (TARGET_DEST_DEST / TARGET_DEST_DYNOBJ_ALLY, the Deadmines Powder Keg Fuse 205401 shape; its '
          'DUMMY on allies does nothing and pulls nothing), radius 8 yd = the lit circle. The light itself is 216521 '
          'from the pulse, never this aura. The caster aura icon is hidden, and '
          'spell_stockade_item_guards_lantern_look admits no unit to the area (the ground look stays, no ally carries '
          'an empty icon). Look: stock Flare 1543 (SV 10387, a light on the ground).',
    raw_overrides=_raw(spell_level=1, SpellVisualID_1=_SV_FLARE, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS,
                       AttributesEx4=_ATTR4_NO_CAST_LOG, AttributesEx5=_ATTR5_NO_CASTER_AURA_ICON),
)

scripted_by(lantern_look_216523, 'spell_stockade_item_guards_lantern_look')

stockade_guards_lantern_216520 = spell(
    id=216520, name="Stockade Guard's Lantern", school=School.HOLY, cast_time_ms=0, cooldown_ms=_LANTERN_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_LANTERN_MS,
    effects=[_pulse(_LANTERN_PULSE_MS, radius_yards=_LANTERN_RADIUS)],
    spell_icon_id=_ICON_FLARE,
    notes='Stormwind Stockade hard mode, Stockade Guard\'s Lantern (Bazil Thredd, Storm the Room, held in off-hand), '
          'the Use: 3 min cooldown, off the GCD, a visible 10 s aura on the wearer, a PERIODIC_DUMMY every 1 s, '
          'radius 8 yd. spell_stockade_item_guards_lantern (the Pureblood\'s Rallying Standard shape) hangs the '
          'lantern at the wearer\'s feet on apply (216523 there, the spot kept by the script) and lights at once, '
          'then every second: each unit of the wearer\'s group (party or raid, the wearer alone without one) and each '
          'member\'s pet (G4 A), alive, on the map, within 8 yd of the spot and in its sight, gets 216521, unless it '
          'carries Night Blind 216522 and this lantern did not give it; one lit for the first time gets 216522 from '
          'the wearer. The lantern stays where it hangs. Not one the bots press (G6 A: the playerbots "use trinket" '
          'action reads the trinket slots only, the Uldaman G3 finding). One spell for every tier (no number grows).',
    raw_overrides=_raw(
        'Hang the lantern at your feet for $d. You, your group and your pets within $a1 yd of it take $216521s1% less '
        'damage. An ally it lights cannot be lit by another Stockade Guard\'s Lantern for 3 min.',
        'A Stockade Guard\'s Lantern hangs at your feet.', StartRecoveryCategory=0, StartRecoveryTime=0,
        AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS,
    ),
)
scripted_by(stockade_guards_lantern_216520, 'spell_stockade_item_guards_lantern')

# --- Riot Leader's Whistle (trinket, Use) ----------------------------------------------------------------------------

riot_taunt_216525 = spell(
    id=216525, name='Riot Taunt', school=School.NORMAL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=_TAUNT_HOLD_MS,
    effects=[
        Effect(type=_EFFECT_ATTACK_ME, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY),
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_TAUNT, base_points=0,
               implicit_target_a=_TARGET_UNIT_TARGET_ENEMY),
    ],
    spell_icon_id=_ICON_TAUNT,
    notes='Stormwind Stockade hard mode, Riot Leader\'s Whistle: a guard\'s hold, cast by the guard 301350 (triggered) '
          'on its enemy from spell_stockade_item_riot_leaders_whistle every second. Effect 1 ATTACK_ME (the stock '
          'Taunt 355 effect: the guard to the top of the enemy\'s threat), effect 2 MOD_TAUNT for 2 s (the enemy '
          'attacks the guard while it lasts), so the hold fades a second after the guard lets go or leaves. Never cast '
          'on a boss or a crowd controlled enemy (the script\'s picker). No damage. NO_REFLECTION, '
          'SUPPRESS_CASTER_PROCS. Look: stock Taunt SV 34.',
    raw_overrides=_raw('Taunts the target.', 'Held by a Stockade Guard.', spell_level=1, SpellVisualID_1=_SV_TAUNT,
                       AttributesEx=_ATTR1_NO_REFLECTION, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

riot_strike_216529 = spell(
    id=216529, name='Riot Strike', school=School.NORMAL, attributes=_ATTR0_NO_ACTIVE_DEFENSE, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=_RIOT_STRIKE_POTENCY, potency_kind='direct',
                    time_basis_ms=_PROC_PAYOUT_MS, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_MOCKING_BLOW,
    notes='Stormwind Stockade hard mode, Riot Leader\'s Whistle: a guard\'s blow (user ruling G3 B, 2026-12-05: the '
          'guards deal real damage). Cast by the wearer (triggered) from spell_stockade_item_riot_leaders_whistle on '
          'the enemy a living guard holds, every 2 s, when the guard is in melee reach of it: 7 blows a guard, 14 a '
          'Use with both alive. Physical, DefenseType MELEE (armor, melee crit), attack power potency 40, T 1.5 s, '
          'the wearer\'s attack power: spell-driven so it scales per tier (the item is scale="budget", the Blade\'s '
          'way) and with the wearer\'s gear, not creature damage. NO_ACTIVE_DEFENSE (the guard swings, so no '
          'positional parry read on the wearer). IGNORE_LINE_OF_SIGHT (the guard\'s melee reach is the check, not the '
          'wearer\'s sight). NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: the guard\'s own swing (its melee deals '
          'nothing, DamageModifier 0).',
    raw_overrides=_raw('Strikes the target for {pot1} Physical damage.', spell_level=1,
                       DefenseType=_DMG_CLASS_MELEE, AttributesEx=_ATTR1_NO_REFLECTION,
                       AttributesEx2=_ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

riot_leaders_whistle_216524 = spell(
    id=216524, name="Riot Leader's Whistle", school=School.NORMAL, cast_time_ms=0, cooldown_ms=_WHISTLE_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_WHISTLE_MS,
    effects=[_pulse(_WHISTLE_PULSE_MS), _dummy(_WHISTLE_GUARDS), _dummy(_GUARD_HEALTH_PCT)],
    spell_icon_id=_ICON_MOCKING_BLOW,
    notes='Stormwind Stockade hard mode, Riot Leader\'s Whistle (Bazil Thredd, Storm the Room, trinket), the Use: 3 '
          'min cooldown, off the GCD, a visible 15 s aura on the wearer. Effect 1 PERIODIC_DUMMY every 1 s (the '
          'guards\' clock), effect 2 DUMMY amount 2 = the guards, effect 3 DUMMY amount 50 = each guard\'s health in '
          'percent of the wearer\'s maximum health (G3 C: killable; a percent, so it grows with the wearer\'s gear, '
          'not the copy). spell_stockade_item_riot_leaders_whistle: the cast is refused (no valid targets) unless an '
          'enemy within 40 yd qualifies: a creature alive, in combat with the wearer, attackable, not a boss, not '
          'under a crowd control damage breaks (G11 A), not player controlled (no pet, so nothing in duels or '
          'battlegrounds), not immune to NPCs or to taunt, with a threat list and not held by another wearer\'s '
          'guard. On apply two Stockade Guards (301350) appear beside the wearer for the 15 s; every second each '
          'living guard keeps its enemy while that enemy still qualifies, else takes the nearest qualifying enemy to '
          'the wearer that the other living guard does not hold, and casts 216525 on it; every 2 s a guard in melee '
          'reach of its enemy has the wearer strike it with the tier\'s 216529 (G3 B). A dead guard stays dead and '
          'holds nothing (the living one may take its enemy). The guards leave when the aura ends (expiry, death, '
          'cancel). A positive aura on the caster, so the bots\' "use trinket" action presses it on boss and hard '
          'pulls. scale="budget": each tier above 71 has '
          'its own aura and Riot Strike. "A boss": the engine\'s world or dungeon boss, an instance-binding template '
          'or a BossAI script.',
    raw_overrides=_raw(
        'Two Stockade Guards fight beside you for $d. Each taunts one enemy in combat with you, other than a boss, '
        'holds it and strikes it for ' + pot_text(riot_strike_216529) + ' Physical damage every 2 sec. Each guard '
        'has $s3% of your maximum health. Needs an enemy other than a boss in combat with you.',
        'Two Stockade Guards fight beside you.', StartRecoveryCategory=0, StartRecoveryTime=0,
        AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS,
    ),
)
scripted_by(riot_leaders_whistle_216524, 'spell_stockade_item_riot_leaders_whistle')

# --- Blade Left in the Dark (dagger, Equip) --------------------------------------------------------------------------

strike_from_the_shadows_216528 = spell(
    id=216528, name='Strike from the Shadows', school=School.NORMAL, attributes=_ATTR0_NO_ACTIVE_DEFENSE,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=_STRIKE_POTENCY, potency_kind='direct',
                    time_basis_ms=_PROC_PAYOUT_MS, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_AMBUSH,
    notes='Stormwind Stockade hard mode, Blade Left in the Dark: the strike, cast by the wearer (triggered) on the '
          'marked enemy from spell_stockade_item_left_in_the_dark when the mark 216527 runs out. Physical, DefenseType '
          'MELEE (melee hit and crit, armor applies), attack power potency 120, T 1.5 s (an off-GCD payout; the '
          'Deadmines Blackguard Strike 205404 number, at the same 15% / 10 s rate band). NO_ACTIVE_DEFENSE (G12 A: no '
          'dodge, parry or block, "from the shadows"). Triggered and SUPPRESS_CASTER_PROCS: it rolls no procs. '
          'NO_REFLECTION. Look: stock Ambush SV 155.',
    raw_overrides=_raw('Strikes the target from the shadows for {pot1} Physical damage.', spell_level=1,
                       DefenseType=_DMG_CLASS_MELEE, SpellVisualID_1=_SV_AMBUSH, AttributesEx=_ATTR1_NO_REFLECTION,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

left_in_the_dark_216527 = spell(
    id=216527, name='Left in the Dark', school=School.SHADOW, attributes=_ATTR0_AURA_IS_DEBUFF, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=_MARK_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_BLIND,
    notes='Stormwind Stockade hard mode, Blade Left in the Dark: the mark, cast by the wearer (triggered) on the enemy '
          'hit from spell_stockade_item_blade_left_in_the_dark. A 2 s DUMMY debuff whose duration IS the wait. '
          'spell_stockade_item_left_in_the_dark: when it expires the wearer, alive and on the target\'s map, strikes '
          'the target with the tier\'s 216528 on its next update (queued, never cast inside the aura removal: build '
          'LESSONS K1); the target dying, a dispel or an evade first means no strike. One mark per target: the Blade '
          'never marks an enemy carrying any tier\'s mark. SUPPRESS_CASTER_PROCS.',
    raw_overrides=_raw('Marked from the shadows.', 'Marked. A blade strikes from the shadows in $d.', spell_level=1,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)
scripted_by(left_in_the_dark_216527, 'spell_stockade_item_left_in_the_dark')

blade_left_in_the_dark_216526 = spell(
    id=216526, name='Blade Left in the Dark', school=School.NORMAL, attributes=_ATTR0_PASSIVE, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[_dummy(1)],
    spell_icon_id=_ICON_AMBUSH,
    notes='Stormwind Stockade hard mode, Blade Left in the Dark (Bazil Thredd, Storm the Room, dagger), the Equip: a '
          'passive aura with a proc. spell_proc: landed melee swings and abilities (0x14, either hand), damage type, '
          'hit phase, normal or critical, 15%, 10 s internal cooldown (the Blackguard\'s Signet 205403 shape, '
          'Systems.md section 5). spell_stockade_item_blade_left_in_the_dark: one roll per cast (a cleave marks one '
          'enemy), the enemy alive, attackable, in combat, not under a crowd control damage breaks and carrying no '
          'mark of any tier; then the tier\'s 216527 on it. Item auras get no Proc Chance. scale="budget": each tier '
          'above 71 carries its own aura, mark and strike.',
    raw_overrides=_raw(
        'Your melee hits have a chance to mark the target. $216527d later you strike it from the shadows for '
        + pot_text(strike_from_the_shadows_216528) + ' Physical damage that cannot be dodged, parried or blocked.',
        ProcTypeMask=_MELEE_HITS, ProcChance=int(_BLADE_CHANCE),
    ),
)
procs_on(blade_left_in_the_dark_216526, proc_flags=_MELEE_HITS, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=_BLADE_CHANCE,
         cooldown_ms=_BLADE_ICD_MS)
scripted_by(blade_left_in_the_dark_216526, 'spell_stockade_item_blade_left_in_the_dark')
