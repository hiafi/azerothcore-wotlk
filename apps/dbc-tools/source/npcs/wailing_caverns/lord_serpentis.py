"""
Wailing Caverns build D7, Lord Serpentis (3673) and the Stable (.agents/plans/wailing-caverns-build/
wailing-caverns-build.HANDOFF.md s3.5 D7 digest and the kick table, s3.6, s3.8, s3.9 row 7, s3.10 LS, s7 #8 A, #12 A,
#23 A, #28 A, #29 A, #30 (e) A; build spec docs/dungeons/wailing-caverns-rework.md "## Lord Serpentis", rulings 46-48).
WP-D7 owns this file: its spells (the slice 219730-219789, kSpellsSerpentis of modules/mod-dungeon-bosses
src/WailingCaverns/WailingCavernsRework.h; the C++ names are SerpentisLogic.h SerpentisSpells, pinned both sides by
tests/wailing_caverns_serpentis_test.cpp and lib/test_wailing_caverns_serpentis.py), the pets and twins 301790-301795
and the binding below. His texts, the pets' soothe emote and the twins' npc_spellclick_spells rows are the core SQL rev
rev_lord_serpentis_wailing_caverns.sql; S0's rev drops his stock SmartAI (rows 0-4).

- 3673 Lord Serpentis: WP-S0's binding (boss_columns: boss_lord_serpentis_rework, SmartAI off, HealthModifier 46.19 =
  20,001 on the level 20 paladin base 433, stun immunity 1972, INSTANCE_BIND with both assist flags, detection 12),
  unchanged: the DamageModifier stays stock (s3.6). Heroic 220,000 is WP-H's override (gap 10: a guess).
- 301790 Zephyra (wind serpent, CDI 2703), 301791 Ripclaw (raptor, CDI 2573; not the gear's look-only Ripclaw 301360),
  301792 Old Coil (great snake, CDI 25164): the Stable, summoned by him (the pull, 70%, 40%). Beasts of the Fang
  (faction 270), level 20, 2,004 health (HealthModifier 4.14 on the warrior base 484: the spec's 2,000), no melee
  (DamageModifier 0: they act only on Kill Command, through the registry), no loot, no XP, never assist; one AI,
  npc_wc_serpentis_pet. Heroic: a 40,000 level 60 copy is WP-H's (`extra=`, s3.6 gap 10); until it exists the script
  sets the heroic health itself and logs it.
- 301793-301795 their dream twins: the same displays under the ghost look (219746), friendly (faction 35: never a
  target, the click works), selectable, phase 2 (set by the script); no script, no heroic template. The click is
  KT-WC's Soothe the Beast 219446 (npc_spellclick_spells in the rev: the twin, 219446, cast_flags 1, user_type 0).
  301796-301804 spare.

Spells. Registry hits are dungeon copies of the mod-boss-mechanics resolve spell (Nature: they grow per Kingsblood
stack, rule 2). The kick table (s7 #28 A): Healing Touch is his one kickable cast (Nature, InterruptFlags 15, silence);
Lightning Bolt (Nature) and Druid's Slumber (Shadow, the stock school) are InterruptFlags 0 and PreventionType 0; Kill
Command is a triggered mark (it always lands). Soothed is not dispellable (no Dispel type). Effect amounts are
BasePoints + DieSides 1 (the stock form): +50% is BasePoints 49, -25% is -26.

  219730  Kill Command        LS2 the mark on the named player, 2 s (SV 3239, LS_NAME); his point is the emote
  219731  Lightning Breath    LS2 Zephyra's 60 degree 20 yd cone: resolve copy
  219732  Pounce              LS2 Ripclaw's 6 yd circle: resolve copy
  219733  Lunge               LS2 Old Coil's 6 by 25 yd lane: resolve copy
  219734  Druid's Slumber     LS3 the 2.5 s portal bar (Shadow, never kickable; DW_CAST SV 87, cast hands only)
  219735  Healing Touch       LS4 the 2.5 s kickable heal on a pet or himself (a copy of 6778: SV 58)
  219736  Lightning Bolt      LS5 the 3 s bar at his victim (a copy of 9532: SV 173); not kickable
  219737  Lightning Bolt      LS5 its hit: resolve copy
  219738  Soothed             LS3 the pet's 20 s sleep: +50% damage taken (the Zzz, SV 3379)
  219739  Feral               LS3 the stake's look on the pets (SV 870), stacks = the feral Kill Commands left
  219740  King's Guard        heroic: -25% damage taken a stack (SV 8024), a stack per awake pet
  219741  Kingsblood          heroic: a raised pet's stacks (SV 6682); +20% to its hit a stack (by script)
  219742  I Can Do Anything   heroic: the raise's look on the pet (SV 344)
  219743  Lightning Breath    look: Zephyra breathes (SV 4200)
  219744  Pounce              look: Ripclaw lands (SV 12500; never Pounce 9005's SV 3942)
  219745  Lunge               look: Old Coil lunges (SV 867)
  219746  Dream-Self          a twin's ghost look (SV 14991, DW_GHOST), the whole fight
  219747-219789 spare.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    self_visual,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    FACTION_FANG,
    FACTION_FRIENDLY,
    FLAGS_EXTRA_DONT_CALL_ASSISTANCE,
    FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    FLAGS_EXTRA_NO_XP,
    KIT_CREATURE,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_BEAST,
    boss_binding,
    heroic_entry,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    DISPLAY_OLDCOIL,
    DISPLAY_RIPCLAW,
    DISPLAY_ZEPHYRA,
    DW_CAST,
    DW_GHOST,
    LS_ASLEEP,
    LS_BOLT,
    LS_CONE,
    LS_FERAL,
    LS_GUARD,
    LS_HEAL,
    LS_KINGSBLOOD,
    LS_LUNGE,
    LS_NAME,
    LS_POUNCE,
    LS_RAISE,
)

_D7 = 'Wailing Caverns build WP-D7 (Lord Serpentis)'

# --- constants (SerpentisLogic.h; lib/test_wailing_caverns_serpentis.py pins each against the header) -----------------

SERPENTIS = 3673
ZEPHYRA = 301790
RIPCLAW = 301791
OLD_COIL = 301792
ZEPHYRA_DREAM = 301793
RIPCLAW_DREAM = 301794
OLD_COIL_DREAM = 301795
PET_LEVEL = 20
PET_HEALTH_MODIFIER = 4.14          # 2,004 on the level 20 warrior base 484 (the spec's 2,000 each)

SPELL_KILL_COMMAND = 219730
SPELL_LIGHTNING_BREATH = 219731
SPELL_POUNCE = 219732
SPELL_LUNGE = 219733
SPELL_DRUIDS_SLUMBER = 219734
SPELL_HEALING_TOUCH = 219735
SPELL_LIGHTNING_BOLT = 219736
SPELL_LIGHTNING_BOLT_HIT = 219737
SPELL_SOOTHED = 219738
SPELL_FERAL = 219739
SPELL_KINGS_GUARD = 219740
SPELL_KINGSBLOOD = 219741
SPELL_RAISE_LOOK = 219742
SPELL_BREATH_LOOK = 219743
SPELL_POUNCE_LOOK = 219744
SPELL_LUNGE_LOOK = 219745
SPELL_DREAM_SELF = 219746
SERPENTIS_SPELLS = (219730, 219789)     # WailingCavernsRework.h kSpellsSerpentis

KILL_COMMAND_WARN_MS = 2000         # Tune::kKillCommandWarnMs
BOLT_CAST_MS = 3000                 # Tune::kBoltCastMs
HEAL_CAST_MS = 2500                 # Tune::kHealCastMs
SLUMBER_CAST_MS = 2500              # Tune::kSlumberCastMs
SLEEP_MS = 20000                    # Tune::kSleepMs
SLEEP_DAMAGE_TAKEN_PCT = 50         # Tune::kSleepDamageTakenPct
KINGS_GUARD_PCT = 25                # Tune::kKingsGuardPctPerPet
FERAL_CEILING = 20                  # Tune::kFeralCeiling
KINGSBLOOD_CEILING = 200            # Tune::kKingsbloodCeiling (the client's counter caps at 255)
BOLT_RANGE_YD = 40.0

_INTERRUPT_FLAGS_KICKABLE = 15      # movement, pushback, interrupt, auto attack (the stock 6778 / 9532 value)
_PREVENTION_SILENCE = 1
_TARGET_UNIT_TARGET_ENEMY = 6
_TARGET_UNIT_TARGET_ALLY = 21
_SCHOOL_MASK_ALL = 127
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000  # a finished cast leaves his swing timer alone (s3.5)
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_FOREVER_MS = -1
_SCRIPT_EXACT = 'the boss script sets the exact amount (a percent of the target\'s max health)'

# Stock icons (Spell.dbc SpellIconID of the named spell, read from the stock client 2026-12-08; the two marked
# [unverified] are this WP's picks, not read)
_ICON_LIGHTNING_BOLT = 62           # Lightning Bolt 9532
_ICON_HEALING_TOUCH = 962           # Healing Touch 5187 / 6778
_ICON_SLUMBER = 44                  # Druid's Slumber 8040
_ICON_SOOTHE = 454                  # Soothe Animal 2908
_ICON_KILL_COMMAND = 1173           # [unverified] a mark icon for Kill Command
_ICON_BEAST = 1                     # [unverified] the generic icon for the beast auras

_RAW_BAR = dict(
    AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
    AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
)

# --- the creatures ---------------------------------------------------------------------------------------------------

lord_serpentis_3673 = creature_template_columns(SERPENTIS, **boss_binding(SERPENTIS))

_PET = {
    **KIT_CREATURE, 'faction': FACTION_FANG, 'type': TYPE_BEAST, 'minlevel': PET_LEVEL, 'maxlevel': PET_LEVEL,
    'rank': 1, 'unit_class': 1, 'HealthModifier': PET_HEALTH_MODIFIER, 'DamageModifier': 0.0, 'unit_flags': 0,
    'detection_range': 0.0, 'RegenHealth': 0, 'subname': "Serpentis's Stable",
    'flags_extra': FLAGS_EXTRA_NO_XP | FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    'lootid': 0, 'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0, 'maxgold': 0,
    'ScriptName': 'npc_wc_serpentis_pet',
}

zephyra_301790 = creature_template(ZEPHYRA, 'Zephyra', **{**_PET, 'difficulty_entry_1': heroic_entry(ZEPHYRA)})
creature_model(ZEPHYRA, display_id=DISPLAY_ZEPHYRA)
ripclaw_301791 = creature_template(RIPCLAW, 'Ripclaw', **{**_PET, 'difficulty_entry_1': heroic_entry(RIPCLAW)})
creature_model(RIPCLAW, display_id=DISPLAY_RIPCLAW)
old_coil_301792 = creature_template(OLD_COIL, 'Old Coil', **{**_PET, 'difficulty_entry_1': heroic_entry(OLD_COIL)})
creature_model(OLD_COIL, display_id=DISPLAY_OLDCOIL)

_TWIN = {
    **KIT_CREATURE, 'faction': FACTION_FRIENDLY, 'type': TYPE_BEAST, 'minlevel': PET_LEVEL, 'maxlevel': PET_LEVEL,
    'rank': 0, 'unit_class': 1, 'HealthModifier': 1.0, 'DamageModifier': 0.0, 'unit_flags': 0,
    'detection_range': 0.0, 'flags_extra': FLAGS_EXTRA_NO_XP, 'lootid': 0, 'pickpocketloot': 0, 'skinloot': 0,
    'mingold': 0, 'maxgold': 0, 'ScriptName': '', 'subname': 'Dream',
}

zephyra_dream_301793 = creature_template(ZEPHYRA_DREAM, 'Zephyra', **_TWIN)
creature_model(ZEPHYRA_DREAM, display_id=DISPLAY_ZEPHYRA)
ripclaw_dream_301794 = creature_template(RIPCLAW_DREAM, 'Ripclaw', **_TWIN)
creature_model(RIPCLAW_DREAM, display_id=DISPLAY_RIPCLAW)
old_coil_dream_301795 = creature_template(OLD_COIL_DREAM, 'Old Coil', **_TWIN)
creature_model(OLD_COIL_DREAM, display_id=DISPLAY_OLDCOIL)


# --- helpers ---------------------------------------------------------------------------------------------------------

def _must_land_bar(spell_id: int, name: str, school: School, cast_ms: int, desc: str, notes: str, *, icon: int,
                   visual: int, target: int = TARGET_UNIT_CASTER, range_yd: float = RANGE_SELF):
    """A bar that must land (s7 #28 A, rule 83): InterruptFlags 0 and PreventionType 0, so neither a kick nor a
    silence stops it; DefenseType 0; no effect of its own (the script lands the mechanic at its end); his swing timer
    is left alone."""
    raw = kit_raw(desc, InterruptFlags=0, PreventionType=0, DefenseType=0, SpellVisualID_1=visual, **_RAW_BAR)
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=range_yd, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=target)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _stack_aura(spell_id: int, name: str, visual: int, notes: str, desc: str, aura_desc: str, *, ceiling: int,
                effect: Effect | None = None):
    """A visible aura whose stacks the script sets (DungeonKit::AddStacks; reasserted every 500 ms, rule 25): not
    dispellable or purgeable (Dispel none), NO_IMMUNITIES, CHANGE_MAP."""
    return spell(
        id=spell_id, name=name, school=School.NATURE, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=_FOREVER_MS,
        effects=[effect or Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                                  implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=_ICON_BEAST, notes=notes,
        raw_overrides=kit_raw(desc, aura_desc, instant=True, CumulativeAura=ceiling, SpellVisualID_1=visual,
                              AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                              AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
    )


# --- LS2 Kill Command ------------------------------------------------------------------------------------------------

kill_command_219730 = spell(
    id=SPELL_KILL_COMMAND, name='Kill Command', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=KILL_COMMAND_WARN_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_KILL_COMMAND,
    notes=f'{_D7}, LS2: from 8 s every 12 s (heroic 10 s) he points (ONESHOT_POINT and his emote, line 2) at a random '
          'awake player within 30 yd of his spawn, the tank included (feral: 2 players, heroic every player), and puts '
          'this 2 s mark on each (triggered: it always lands, the kick table). Each living, awake pet answers on the '
          'same 2 s warning (219731-219733). A DUMMY with no handler: the script holds the names. V LS_NAME (SV 3239, '
          "Hunter's Mark's State).",
    raw_overrides=kit_raw('Lord Serpentis points at you. Kill!', 'His beasts are coming for you.', instant=True,
                          SpellVisualID_1=LS_NAME, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

lightning_breath_219731 = resolve_copy(
    SPELL_LIGHTNING_BREATH, 'Lightning Breath', School.NATURE, 'Zephyra breathes lightning.',
    f'{_D7}, LS2 Zephyra: a 60 degree, 20 yd cone from where she stands toward the named player, 2 s of warning '
    '(registry tag 700): 20% (heroic 50%, +20% a Kingsblood stack) of the reference row, the tank row on the tank, and '
    'Weakened. Normal: the waking world only; heroic: both worlds (rule 78, the dream bites back). A copy of the '
    'resolve spell (Nature: it grows per stack, rule 2).')

pounce_219732 = resolve_copy(
    SPELL_POUNCE, 'Pounce', School.NATURE, 'Ripclaw pounces.',
    f'{_D7}, LS2 Ripclaw: a 6 yd circle on the named player\'s spot, 2 s (tag 701); he leaps there as it lands (only '
    'inside his 30 yd and 3 yd off the west rim, rule 80). 20% / 50% (+20% a Kingsblood stack) and Weakened. A copy of '
    'the resolve spell (Nature).')

lunge_219733 = resolve_copy(
    SPELL_LUNGE, 'Lunge', School.NATURE, 'Old Coil lunges.',
    f'{_D7}, LS2 Old Coil: a lane 6 yd wide and 25 yd long from him through the named player, 2 s (tag 702). 20% / '
    '50% (+20% a Kingsblood stack) and Weakened. A copy of the resolve spell (Nature).')

# --- LS3 Druid's Slumber and Soothe the Beast ------------------------------------------------------------------------

druids_slumber_219734 = _must_land_bar(
    SPELL_DRUIDS_SLUMBER, "Druid's Slumber", School.SHADOW, SLUMBER_CAST_MS, 'Opens a door into the dream.',
    f'{_D7}, LS3: a copy of 8040 (rule 84) that sleeps nobody: the 2.5 s bar with his emote (line 5); at its end the '
    'Dream Portal opens near him (the kit\'s DreamFight, FangLordDream.h: normal 1 place, heroic 2, from 20 s every 30 '
    's; open 10 s; the dream 12 s). The dreamer soothes a pet\'s twin (KT-WC\'s 219446). Never interruptible (rule 83, '
    'ruling 14): InterruptFlags 0, PreventionType 0, and Shadow (the stock school), so Healing Touch\'s Nature lockout '
    'never touches it (rule 26). DW_CAST (SV 87: cast hands only, never a State on him).',
    icon=_ICON_SLUMBER, visual=DW_CAST)

soothed_219738 = spell(
    id=SPELL_SOOTHED, name='Soothed', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=SLEEP_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                    base_points=SLEEP_DAMAGE_TAKEN_PCT - 1, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_SOOTHE,
    notes=f'{_D7}, LS3: a pet whose twin was soothed sleeps 20 s: it ignores Kill Command, guards nothing (heroic '
          'King\'s Guard) and takes 50% more damage (MOD_DAMAGE_PERCENT_TAKEN, every school). Cast by the pet on '
          'itself, triggered. Not dispellable (Dispel none: the kick table, bots and players cannot clear it); heroic: '
          'a Healing Touch that lands removes it. No pose change: V LS_ASLEEP (SV 3379, a Zzz head State; SV 4999 is '
          'never wired).',
    raw_overrides=kit_raw('Soothed by the dream.', 'Asleep. Takes $s1% more damage.', instant=True,
                          SpellVisualID_1=LS_ASLEEP, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

feral_219739 = _stack_aura(
    SPELL_FERAL, 'Feral', LS_FERAL,
    f'{_D7}, LS3 the stake: a place nobody took, or a dreamer who woke without a soothe, makes the pets feral: the '
    'next 2 Kill Commands name 2 players (heroic: every player, 2 more for each failure, no cap but the ceiling 20). '
    'The stacks on each standing pet are the feral Kill Commands left. A DUMMY: the script counts them. V LS_FERAL '
    '(SV 870, Frenzy\'s red head).',
    'Nobody calmed the beasts.', 'Feral: the next Kill Commands name more players.', ceiling=FERAL_CEILING)

# --- LS4 Healing Touch -----------------------------------------------------------------------------------------------

healing_touch_219735 = spell(
    id=SPELL_HEALING_TOUCH, name='Healing Touch', school=School.NATURE, dispel=0, mechanic=0, cast_time_ms=HEAL_CAST_MS,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=BOLT_RANGE_YD, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL, base_points=0, die_sides=0, implicit_target_a=_TARGET_UNIT_TARGET_ALLY,
                    potency_excluded=_SCRIPT_EXACT)],
    spell_icon_id=_ICON_HEALING_TOUCH,
    notes=f'{_D7}, LS4: a copy of 6778 (rule 84): from 12 s every 20 s, a 2.5 s bar on his most wounded pet standing '
          '(himself with none); landed, it heals 10% (heroic 25%) of the target\'s max health (the script casts it '
          'with the amount) and on heroic wakes every sleeping pet. Kickable (InterruptFlags 15, silence) and on the '
          'descriptor\'s interrupt list (priority 1): normal a reward, heroic expected (s7 #28 A). Nature: a kick '
          'locks his Lightning Bolt too, never Druid\'s Slumber (Shadow). DefenseType 0; IGNORE_CASTER_MODIFIERS. '
          'SV 58 (LS_HEAL).',
    raw_overrides=kit_raw('Heals a friendly target.', InterruptFlags=_INTERRUPT_FLAGS_KICKABLE,
                          PreventionType=_PREVENTION_SILENCE, DefenseType=0, SpellVisualID_1=LS_HEAL,
                          AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- LS5 Lightning Bolt ----------------------------------------------------------------------------------------------

lightning_bolt_219736 = _must_land_bar(
    SPELL_LIGHTNING_BOLT, 'Lightning Bolt', School.NATURE, BOLT_CAST_MS, 'Hurls a bolt of lightning at an enemy.',
    f'{_D7}, LS5: a copy of 9532 (rule 84): a 3 s bar at his victim (a player), from 2 s and every 6 s from a cast\'s '
    'start, between his other bars. Not kickable (s7 #28 A: Healing Touch is his one kick): InterruptFlags 0. Landed, '
    'the script hits the target with 219737. SV 173 (LS_BOLT).',
    icon=_ICON_LIGHTNING_BOLT, visual=LS_BOLT, target=_TARGET_UNIT_TARGET_ENEMY, range_yd=BOLT_RANGE_YD)

lightning_bolt_hit_219737 = resolve_copy(
    SPELL_LIGHTNING_BOLT_HIT, 'Lightning Bolt', School.NATURE, 'A bolt of lightning strikes you.',
    f'{_D7}, LS5: the landed bolt: 8% (heroic 16%, "twice as hard") of the tank row on the tank (s7 #29 A, a guess '
    'retuned after the clears), the non-tank row on anyone else, no Weakened (tag 705). A copy of the resolve spell '
    '(Nature).',
    icon=_ICON_LIGHTNING_BOLT)

# --- Heroic: King's Guard, Kingsblood, the raise ---------------------------------------------------------------------

kings_guard_219740 = _stack_aura(
    SPELL_KINGS_GUARD, "King's Guard", LS_GUARD,
    f'{_D7}, heroic: he takes 25% less damage a stack (MOD_DAMAGE_PERCENT_TAKEN -25, every school; the engine '
    'multiplies the amount by the stacks), one stack per awake, living pet (a sleeping or fallen pet guards '
    'nothing): a quarter of the damage with all three up. Not purgeable. V LS_GUARD (SV 8024).',
    'His beasts guard their king.', 'Damage taken reduced by 25% for each beast awake.', ceiling=3,
    effect=Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                  base_points=-(KINGS_GUARD_PCT + 1), misc_value=_SCHOOL_MASK_ALL,
                  implicit_target_a=TARGET_UNIT_CASTER))

kingsblood_219741 = _stack_aura(
    SPELL_KINGSBLOOD, 'Kingsblood', LS_KINGSBLOOD,
    f'{_D7}, heroic: each raise gives the pet a stack; its Kill Command hit is +20% a stack (the script scales the '
    'registry hit: 50%, 60%, 70%, 80% ...), no cap but the counter\'s ceiling 200. A DUMMY. V LS_KINGSBLOOD (SV 6682, '
    'Bloodlust\'s hands).',
    'Raised by the serpent king.', 'Kill Command hits 20% harder for each stack.', ceiling=KINGSBLOOD_CEILING)

raise_look_219742 = self_visual(
    SPELL_RAISE_LOOK, 'I Can Do Anything', LS_RAISE,
    f'{_D7}, heroic: a fallen pet (lying still 20 s) rises at full health with his stock yell; this is the look on it '
    '(V LS_RAISE, SV 344). Look only.',
    school=School.NATURE)

# --- the looks -------------------------------------------------------------------------------------------------------

breath_look_219743 = self_visual(
    SPELL_BREATH_LOOK, 'Lightning Breath', LS_CONE,
    f'{_D7}, LS2: Zephyra breathes as her cone lands (V LS_CONE, SV 4200; the breath attachment may not exist on a '
    'wind serpent: unverified). Look only.', school=School.NATURE)

pounce_look_219744 = self_visual(
    SPELL_POUNCE_LOOK, 'Pounce', LS_POUNCE,
    f'{_D7}, LS2: Ripclaw lands (V LS_POUNCE, SV 12500 DustCloud_Land; never Pounce 9005\'s stun swirl). Look only.',
    school=School.NATURE)

lunge_look_219745 = self_visual(
    SPELL_LUNGE_LOOK, 'Lunge', LS_LUNGE,
    f'{_D7}, LS2: Old Coil lunges along his lane (V LS_LUNGE, SV 867). Look only.', school=School.NATURE)

dream_self_219746 = spell(
    id=SPELL_DREAM_SELF, name='Dream-Self', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES | ATTR0_DO_NOT_DISPLAY, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_FOREVER_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_SOOTHE,
    notes=f'{_D7}, LS3: a pet\'s dream twin (301793-301795) as it truly is: the ghost look the whole fight (V '
          'DW_GHOST, Dream State\'s SV 14991; never its fly aura). A hidden DUMMY: the twin\'s phase 2 is the '
          'script\'s, not this aura\'s.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=DW_GHOST, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)
