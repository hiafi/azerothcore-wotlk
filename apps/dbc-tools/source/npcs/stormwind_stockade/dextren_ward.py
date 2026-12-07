"""
Stormwind Stockade build WP-D3: Dextren Ward (1663), "the Dead Inmates", normal and heroic
(.agents/plans/stormwind-stockade-build/stormwind-stockade-build.HANDOFF.md s3.5 D3 digest, s3.6; build spec
docs/dungeons/stormwind-stockade-rework.md "Dextren Ward", DW1-DW7). WP-D3 owns this file: its spells sit in
kSpellsDextren 216690-216749 (modules/mod-dungeon-bosses src/Stockade/StockadeRework.h); DextrenLogic.h names the same
ids. The Gnaw hostage trick's spells (HostageTrickGnaw.cpp: the rise, the Gnaw) are among them; D6H's Bottle Man and his
Raised Rioter reuse them.

- 1663 Dextren Ward: the binding (boss_columns, _common.py; S0's): boss_dextren_ward_rework, SmartAI off (the S0 rev
  drops rows 0-2), the s3.6 normal health (36,000 = HealthModifier 51.50 on the level 25 warrior base 699), the stun
  immunity set 1972 (the stock -93 replaced, s7 #9 A), INSTANCE_BIND with both assist flags, detection 12. The stock
  DamageModifier and attack time stay (DW7). Heroic 250,000 is WP-H's override. Strike 11976 and Battle Stance 7165 are
  cast as stock; Frightening Shout 19134 (shared by BRS and BRD) is never cast or edited: Grave Dust replaces it (rule
  16).
- 301521 Risen Inmate: the raised dead (normal level 24, 900 health; the heroic body, level 60 and 11,875, is WP-H's
  `extra=` row; the template names it in difficulty_entry_1, s3.2). The script sets the health explicitly as well (the
  trick's raisedHealth). Undead, faction 17 (Defias: the fight starts, s7 #10 A), 3 yd/s (speed_run 3/7), no swing (the
  bites are scripted), no loot, no XP, not immune to slows, roots or stuns. npc_stockade_risen_rework (a passive
  puppet: the Gnaw trick walks it to a guard; DW5 fixes it on a player).
- 301522 Risen Stockade Guard (heroic only; "Risen Guard" is taken by 10489 and 310086): a dead hostage raised, level
  60, 35,625 (three times the Risen Inmate's heroic health), CDI 987 at 1.3 (never 7848). Same script.

Spells (every damage spell ignores caster modifiers, rule 2; the percents are hundredths of the reference row, heroic in
EffectMiscValueB, through the kit's refflat scripts, or the registry's resolve copies):

  216690  Morbent's Draught      DW1 the 1.5 s bar (not interruptible)
  216691  Morbent's Draught      DW1 the flask missile at a body (a destination; Flask of Blight's SV 10712)
  216692  Risen                  DW1 the rise look on the raised unit (SV 14312)
  216693  Gnaw                   DW2 the Risen's 8 s Physical channel on a guard (kickable; the script kills at its end)
  216694  Morbent's Fumes        DW3 8% / 15% Shadow on every player (no Weakened)
  216695  Devouring Plague       DW3 a Disease: 12% / 30% over 12 s (a tick every 3 s); the cure is a reward
  216696  Devouring Plague       DW3 the apply flash (SV 346)
  216697  Grave Dust             DW4 the 2 s bar (not interruptible; Scouring Sands' breath SV 7431)
  216698  Grave Dust             DW4 the cone's hit: 25% / 50% Shadow and Weakened (resolve copy)
  216699  Grave Dust             DW4 / DW6 the 2 s fear (Magic: a dispel is a reward)
  216700  Hungry for the Living  DW5 the fixate mark on the chosen player (not dispellable)
  216701  Gnash                  DW5 the bite: 10% / 15% Physical every 2 s (the script's base point)
  216702  Dust to Dust            DW6 the cloud's look on its stalker (SV 14902, 20 s)
  216703  Dust to Dust            DW6 the cloud's tick: 20% Shadow every 2 s (resolve copy; heroic only)
  216704-216749 spare.

Visual ids are WP-V's (._visuals); every look is unconfirmed until seen in game.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR0_DO_NOT_LOG,
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    RESOLVE_RAW,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    FACTION_DEFIAS,
    FLAGS_EXTRA_NO_XP,
    HEALTH_MODIFIER,
    KIT_CREATURE,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_UNDEAD,
    boss_columns,
    cast_bar,
    heroic_entry,
    kit_raw,
    resolve_copy,
    self_visual,
)
from ._visuals import (
    DISPLAY_RISEN,
    DW_CONE,
    DW_DUST_CLOUD,
    DW_FEAR,
    DW_FIXATE,
    DW_FUMES,
    DW_GNAW,
    DW_PLAGUE_APPLY,
    DW_PLAGUE_STATE,
    DW_RISE,
    DW_RISEN_GUARD_SCALE,
    DW_VIAL,
)

DEXTREN = 1663
RISEN_INMATE = 301521
RISEN_STOCKADE_GUARD = 301522

(DRAUGHT_CAST, VIAL, RISE, GNAW, FUMES, PLAGUE, PLAGUE_FLASH, GRAVE_DUST_CAST, GRAVE_DUST, GRAVE_DUST_FEAR, HUNGRY,
 BITE, DUST_CLOUD, DUST_TO_DUST) = range(216690, 216704)

_D3 = 'Stormwind Stockade build WP-D3 (Dextren Ward)'
_REFFLAT_DAMAGE = 'spell_dungeon_refflat_damage'
_REFFLAT_PERIODIC = 'spell_dungeon_refflat_periodic'
_SCRIPT_PCT = ('Stormwind Stockade D3: a percent of reference health (hundredths in the value, heroic in '
               'EffectMiscValueB), set by the kit\'s spell_dungeon_refflat_damage / _periodic (DungeonKit::RefFlatOn)')
_SCRIPT_EXACT = 'Stormwind Stockade D3: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn)'

_TARGET_DEST_DEST = 87
_TARGET_FLAG_DEST_LOCATION = 0x40
_ATTR1_IS_CHANNELED = 0x00000004
_ATTR3_ALWAYS_HIT = 0x00040000
_CHANNEL_INTERRUPT_KICK = 0x08          # CHANNEL_INTERRUPT_FLAG_INTERRUPT: a kick stops the channel
_PREVENTION_SILENCE = 1
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000  # AURA_INTERRUPT_FLAG_CHANGE_MAP: gone on a map change
_DEFENSE_MAGIC = 1
_DISPEL_MAGIC = 1
_DISPEL_DISEASE = 3
_MECHANIC_FEAR = 5

# Icons of the stock spells each one stands in for (stock Spell.dbc SpellIconID, read 2026-12-06).
_ICON_PLAGUE_VIAL = 226         # Flask of Blight 48188 (the green flask)
_ICON_RAISE_DEAD = 61           # Raise Dead 17475
_ICON_PLAGUE_CLOUD = 1614       # Plague Cloud 3256
_ICON_DEVOURING_PLAGUE = 3789   # Devouring Plague 2944
_ICON_FRIGHTENING_SHOUT = 148   # Frightening Shout 19134
_ICON_HUNTERS_MARK = 538        # Hunter's Mark 1130
_ICON_GNAW = 3010               # Gnaw 47481

# DextrenLogic.h Tune: kDraughtCastMs, kGnawMs, kFumesPct, kPlagueTotalPct / kPlagueTicks, kPlagueMs, kPlagueTickMs,
# kDustCastMs, kFearMs, kCloudMs. The percents are hundredths (normal, heroic).
DRAUGHT_CAST_MS = 1500
GNAW_MS = 8000
FUMES_PCT = (800, 1500)
PLAGUE_MS = 12000
PLAGUE_TICK_MS = 3000
PLAGUE_TICK = (300, 750)        # 12% / 30% over four ticks
DUST_CAST_MS = 2000
FEAR_MS = 2000
CLOUD_MS = 20000
VIAL_SPEED = 20.0               # kVialSpeedYdPerS

# --- creatures -------------------------------------------------------------------------------------------------------

creature_template_columns(DEXTREN, **boss_columns('boss_dextren_ward_rework', HEALTH_MODIFIER[DEXTREN]))

# The raised dead: a passive puppet the script moves (MovementType 0), undead, Defias 17 so the group fights them, no
# swing (DamageModifier 0: the DW5 bites are scripted), 3 yd/s (speed_run 3/7 of a player's 7 yd/s; the trick sets the
# same), no loot, no XP, no immunities (slows, roots and stuns are the class tools, SP DW1).
_RISEN = {
    **KIT_CREATURE, 'faction': FACTION_DEFIAS, 'type': TYPE_UNDEAD, 'rank': 0, 'unit_class': 1,
    'speed_walk': 1.2, 'speed_run': 3.0 / 7.0, 'DamageModifier': 0.0, 'lootid': 0, 'pickpocketloot': 0,
    'skinloot': 0, 'mingold': 0, 'maxgold': 0, 'flags_extra': FLAGS_EXTRA_NO_XP, 'unit_flags': 0,
    'gossip_menu_id': 0, 'ScriptName': 'npc_stockade_risen_rework',
}

risen_inmate_301521 = creature_template(
    RISEN_INMATE, 'Risen Inmate', **{
        **_RISEN, 'minlevel': 24, 'maxlevel': 24,
        # 900 on the level 24 warrior base 651 (ceil(651 x 1.3824) = 900; s3.6 kit adds at the spec's number).
        'HealthModifier': 1.3824,
        # The heroic body (11,875, WP-H's `extra=` row and `_KIT_ADD_HEROIC`): the template names it (INT reconcile).
        'difficulty_entry_1': heroic_entry(RISEN_INMATE),
    },
)
creature_model(RISEN_INMATE, display_id=DISPLAY_RISEN)

risen_stockade_guard_301522 = creature_template(
    RISEN_STOCKADE_GUARD, 'Risen Stockade Guard', **{
        **_RISEN, 'minlevel': 60, 'maxlevel': 60,
        # 35,625 on the level 60 warrior base 3,052 (ceil(3,052 x 11.67267) = 35,625).
        'HealthModifier': 11.67267,
    },
)
creature_model(RISEN_STOCKADE_GUARD, display_id=DISPLAY_RISEN, scale=DW_RISEN_GUARD_SCALE)

# --- DW1 Morbent's Draught -------------------------------------------------------------------------------------------

draught_cast_216690 = cast_bar(
    DRAUGHT_CAST, "Morbent's Draught", DRAUGHT_CAST_MS, 'Uncorks a necromantic draught.',
    f'{_D3}, DW1: the 1.5 s bar at 10 s, then every 20 s, with yell line 1. Not interruptible (InterruptFlags 0, '
    'PreventionType 0: s3.5 kick table, his casts are bars that must land). At its end the script throws a flask '
    '(216691) at each chosen body, casts the fumes (216694) and the plague (216695) on every player, and the bodies '
    'rise as the flasks land (the Gnaw trick).',
    icon=_ICON_PLAGUE_VIAL, school=School.SHADOW,
)

vial_216691 = spell(
    id=VIAL, name="Morbent's Draught", school=School.SHADOW, attributes=ATTR0_DO_NOT_LOG, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=_TARGET_DEST_DEST)],
    spell_icon_id=_ICON_PLAGUE_VIAL,
    notes=f'{_D3}, DW1: the flask he throws at a body, a no-effect missile at a destination (triggered). Flask of '
          'Blight 48188\'s SV 10712 (V DW_VIAL: the alchemy bottle missile, a green burst; Acid Splash\'s SV 712 has '
          'no missile, WRONG). Speed 20 yd/s = DextrenLogic.h kVialSpeedYdPerS: the body rises as it lands.',
    raw_overrides=kit_raw('Hurls a necromantic draught at the dead.', SpellVisualID_1=DW_VIAL, Speed=VIAL_SPEED,
                          Targets=_TARGET_FLAG_DEST_LOCATION, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          CastingTimeIndex=1),
)

rise_216692 = self_visual(
    RISE, 'Risen', DW_RISE,
    f'{_D3}, DW1: the raised body\'s look as it stands (2 s; the trick casts it on the raised unit at its summon). '
    'Raise Dead\'s Shadowfang rise SV 14312 (V DW_RISE). Visual only. D6H\'s Raised Rioter uses it too.',
    icon=_ICON_RAISE_DEAD, school=School.SHADOW,
)

# --- DW2 Gnaw --------------------------------------------------------------------------------------------------------

gnaw_216693 = spell(
    id=GNAW, name='Gnaw', school=School.NORMAL, dispel=0, mechanic=0, attributes=0, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=5.0, duration_ms=GNAW_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_GNAW,
    notes=f'{_D3}, DW2: the Risen\'s 8 s channel on a bound guard (the hostage trick; D6H\'s Raised Rioter on a '
          'rescued '
          'guard). Physical, the Risen\'s only school (rule 26: a kick locks nothing else). Kickable (ChannelInterrupt'
          'Flags interrupt, PreventionType silence; the bots\' interrupt list, priority 2); a stun ends it too (the '
          'engine stops casts under a stun). Either way the trick starts it again from 0 (SP "an interrupt or a stun '
          'resets its 8 sec"). At its end the trick kills the guard (DealDamage skipCombat, rule 30): no damage here. '
          'TARGET_UNIT_TARGET_ANY (the guard is friendly). Cannibalize 20578\'s SV 5724 (anim 203, eat; V DW_GNAW). '
          'DextrenLogic.h kGnawMs.',
    raw_overrides=kit_raw('Gnaws on a helpless guard.', 'Being gnawed.', CastingTimeIndex=1, InterruptFlags=0,
                          ChannelInterruptFlags=_CHANNEL_INTERRUPT_KICK, PreventionType=_PREVENTION_SILENCE,
                          SpellVisualID_1=DW_GNAW, AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

# --- DW3 the fumes and Devouring Plague ------------------------------------------------------------------------------

fumes_216694 = spell(
    id=FUMES, name="Morbent's Fumes", school=School.SHADOW, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=FUMES_PCT[0], die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_PCT)],
    spell_icon_id=_ICON_PLAGUE_CLOUD,
    notes=f'{_D3}, DW3: the draught\'s fumes at the bar\'s end, cast by him (triggered) on every player on his threat '
          'list (never a pet or a hostage): 8% (heroic 15%) of the reference row as Shadow (800 / 1,500 hundredths), '
          'the tank row on the tank, unavoidable. No Weakened (SP). Plague Cloud 3256\'s SV 761 (V DW_FUMES).',
    raw_overrides=kit_raw('Necromantic fumes.', CastingTimeIndex=1, DefenseType=_DEFENSE_MAGIC,
                          EffectMiscValueB_1=FUMES_PCT[1], AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS | _ATTR3_ALWAYS_HIT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, SpellVisualID_1=DW_FUMES),
)
scripted_by(fumes_216694, _REFFLAT_DAMAGE)

plague_216695 = spell(
    id=PLAGUE, name='Devouring Plague', school=School.SHADOW, dispel=_DISPEL_DISEASE, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=PLAGUE_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_points=PLAGUE_TICK[0],
                    die_sides=0, amplitude=PLAGUE_TICK_MS, implicit_target_a=TARGET_UNIT_TARGET_ENEMY,
                    potency_excluded=_SCRIPT_PCT)],
    spell_icon_id=_ICON_DEVOURING_PLAGUE,
    notes=f'{_D3}, DW3 (ruling 19): the fumes leave it on every player (triggered, with 216694): a Disease, 12% '
          '(heroic '
          '30%) of the reference row as Shadow over 12 s, a tick every 3 s (300 / 750 hundredths), the tank row on the '
          'tank; it has run out before the next raise. A boss copy of Devouring Plague 2944\'s look that does not heal '
          'him. Curing it is a reward, never needed (s7 #9 A: only paladin bots cure Disease at 24). The lasting '
          'purple State (V DW_PLAGUE_STATE, the shipped SV 90854); SV 346 flashes once at the apply (216696). Leaving '
          'the map drops it.',
    raw_overrides=kit_raw('A plague that devours the living.', 'Taking Shadow damage every $t1 sec.',
                          CastingTimeIndex=1, DefenseType=_DEFENSE_MAGIC, EffectMiscValueB_1=PLAGUE_TICK[1],
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP, SpellVisualID_1=DW_PLAGUE_STATE),
)
scripted_by(plague_216695, _REFFLAT_PERIODIC)

plague_flash_216696 = spell(
    id=PLAGUE_FLASH, name='Devouring Plague', school=School.SHADOW,
    attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_DEVOURING_PLAGUE,
    notes=f'{_D3}, DW3: the plague\'s apply flash on each player (SV 346 has no State of its own, VR RISKY: the '
          '12 s look is 216695\'s). Visual only, cast by him (triggered) with the plague.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=DW_PLAGUE_APPLY, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- DW4 Grave Dust --------------------------------------------------------------------------------------------------

grave_dust_cast_216697 = cast_bar(
    GRAVE_DUST_CAST, 'Grave Dust', DUST_CAST_MS, 'Draws a breath of grave dust.',
    f'{_D3}, DW4: the 2 s bar at 6 s, then every 12 s, with boss emote line 2 naming the player he turns to (a random '
    'player, the tank included). Not interruptible. The registry\'s 15 yd 60 degree cone (marker and hit, 216698) is '
    'fixed toward that player\'s spot at the bar\'s start. Scouring Sands\' breath SV 7431 (V DW_CONE, about 34 '
    'degrees and 12.5 yd: narrower than the marker; Dust Cloud\'s SV 804 is two one-shot puffs). Replaces the stock '
    'Frightening Shout 19134 (never cast or edited: BRS and BRD use it, rule 16).',
    icon=_ICON_FRIGHTENING_SHOUT, visual=DW_CONE, school=School.SHADOW,
)

grave_dust_216698 = resolve_copy(
    GRAVE_DUST, 'Grave Dust', School.SHADOW, 'Choked by grave dust.',
    f'{_D3}, DW4: the cone\'s hit on every player in it, the tank included (its own row): 25% (heroic 50%) of the '
    'reference row plus Weakened, and the fear (216699) as the registry\'s rider. Copy of the resolve spell 205006 '
    '(Shadow). The guards and the Risen are never hit (the registry hits players).',
    icon=_ICON_FRIGHTENING_SHOUT,
)

grave_dust_fear_216699 = spell(
    id=GRAVE_DUST_FEAR, name='Grave Dust', school=School.SHADOW, dispel=_DISPEL_MAGIC, mechanic=_MECHANIC_FEAR,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=FEAR_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_FEAR, base_points=0, mechanic=_MECHANIC_FEAR,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_FRIGHTENING_SHOUT,
    notes=f'{_D3}, DW4 / DW6: the 2 s fear (ruling 18: "a strange dust that fears for 2 sec"). DW4: the cone\'s rider '
          '(the registry casts it with him as original caster on every player hit). DW6 (heroic): cast by him on a '
          'player a cloud tick hit, never twice on one player within 6 s (the script). Magic: a dispel is a reward '
          '(the bots\' dispel list); a fear immunity (Fear Ward, Berserker Rage) answers it. The fear State SV 247 (V '
          'DW_FEAR, plays only with the aura). TARGET_UNIT_TARGET_ANY (the registry\'s riders).',
    raw_overrides=kit_raw('Frightened by grave dust.', 'Feared.', CastingTimeIndex=1, DefenseType=_DEFENSE_MAGIC,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP,
                          SpellVisualID_1=DW_FEAR),
)

# --- DW5 The Risen turn ----------------------------------------------------------------------------------------------

hungry_216700 = spell(
    id=HUNGRY, name='Hungry for the Living', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_HUNTERS_MARK,
    notes=f'{_D3}, DW5: once no guard lives every Risen fixes on a random player (the tank included) and ignores '
          'taunts; this marks the chosen player (the Risen AddAuras it, one per Risen) until it dies or picks another. '
          'Not dispellable, NO_IMMUNITIES (s3.5 rule 27: a later beat reads it). Hunter\'s Mark\'s red arrow SV 3239 '
          '(V DW_FIXATE). No handler; gone on a map change.',
    raw_overrides=kit_raw('', 'The dead are coming for you.', CastingTimeIndex=1, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP, SpellVisualID_1=DW_FIXATE),
)

bite_216701 = spell(
    id=BITE, name='Gnash', school=School.NORMAL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=5.0, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)],
    spell_icon_id=_ICON_GNAW,
    notes=f'{_D3}, DW5: a fixed Risen\'s bite on its player every 2 s in melee reach: 10% (heroic 15%) of the '
          'reference '
          'row (Dextren the owner, the tank row on the tank: DungeonKit::RefFlatOn), Physical as the spec writes it '
          '(armor reduces it: a playtest watch item). The script\'s base point (DieSides 0: exact); the resolve '
          'attribute set (no threat, always hits, cannot crit, ignores his modifiers). No Weakened.',
    raw_overrides=kit_raw('Gnashes at the living.', **RESOLVE_RAW),
)

# --- DW6 Dust to Dust (heroic) ---------------------------------------------------------------------------------------

dust_cloud_216702 = spell(
    id=DUST_CLOUD, name='Dust to Dust', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=CLOUD_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_PLAGUE_CLOUD,
    notes=f'{_D3}, DW6 (heroic): the cloud\'s look, a 20 s aura a Cloud Stalker 301537 casts on itself where a Risen '
          'fell (the registry\'s persistent 5 yd circle on the same stalker owns the hits, 216703). The white fog '
          'State SV 14902 (V DW_DUST_CLOUD, about 9.4 yd across; SV 804 is WRONG). Gone with the stalker when the body '
          'rises.',
    raw_overrides=kit_raw('', 'A cloud of grave dust.', instant=True, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, SpellVisualID_1=DW_DUST_CLOUD),
)

dust_to_dust_216703 = resolve_copy(
    DUST_TO_DUST, 'Dust to Dust', School.SHADOW, 'Choking on the grave dust of the slain.',
    f'{_D3}, DW6 (heroic): the cloud\'s tick on every player inside, the tank included: 20% of the reference row every '
    '2 s for 20 s (a lingering patch, so no Weakened; SP "entering it is 20% ... staying in is 20% every 2 sec"), plus '
    'the fear (216699, the script, at most once a player in 6 s). Copy of the resolve spell 205006 (Shadow).',
    icon=_ICON_PLAGUE_CLOUD,
)
