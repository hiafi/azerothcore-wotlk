"""
Razorfen Kraul build D9, The Tainted Blood (301898, new), normal and heroic (.agents/plans/razorfen-kraul-build/
razorfen-kraul-build.HANDOFF.md s3.5 D9 digest, s3.6, s7 #15, #16, #23 A, #36, #38; build spec
docs/dungeons/razorfen-kraul-rework.md "The Tainted Blood"). WP-D9 owns this file (S0 declared the boss row): its spells
sit in the kSpells slice 220850-220879 (modules/mod-dungeon-bosses src/RazorfenKraul/RazorfenKraulRework.h), its
creatures in 301898-301900; TaintedBloodLogic.h names the same ids at the same offsets (lib/test_razorfen_kraul_tainted_
blood.py pins both sides). The fight is src/RazorfenKraul/boss_the_tainted_blood_rework.cpp; his spawn (guid 3018980),
the two hides and his texts are rev_the_tainted_blood_razorfen_kraul.sql.

- 301898 The Tainted Blood: S0's row (level 27 elite warrior, faction 16 and creature type 10 like the stock Blood of
  Agamaggan 4541 he replaces in kind (S0 Q10), the boss columns: boss_the_tainted_blood_rework, the s3.6 normal
  HealthModifier 50.00 for 40,000 on the warrior base 800, immunity 1977 (stun immune), INSTANCE_BIND with both assist
  flags, detection 12), display 11140. No loot yet (L's list group on every difficulty; the Vial of Tainted Blood on
  heroic only, one per kill: D8H's item, L's loot row, s7 #36). Heroic: his `difficulty_entry_1` is set once WP-H's
  HEROIC_PREDICTED (or the write run's lock) names it (heroic_entry); until then the row has no link.
- 301899 Clot: the add he sheds (kill target, 3,000 health on normal: HealthModifier 3.75 on the warrior base 800;
  heroic 15,000 (R2) is WP-H's override). Level 27 warrior, faction 16 and creature type 10 (his kin), no melee
  (DamageModifier 0), no loot, no gold, no XP, both assist flags (rule 29). npc_rfk_clot (REACT_PASSIVE: it crawls to
  him and never fights). Heroic body: `difficulty_entry_1` = heroic_entry(301899) once predicted (WP-H lists 301899 in
  `extra=` of source/world/dungeons/razorfen_kraul.py).
- 301900 Tainted Puddle: the invisible stalker under each heroic puddle; it wears the black pool (220853).
  npc_rfk_tainted_puddle (a NullCreatureAI). No heroic template (stalkers get none).

Spells. The puddle's tick is a percent of the reference row (the kit's spell_dungeon_refflat_damage: shown value in
hundredths, heroic in EffectMiscValueB); the Clot's heal is an exact amount the script sets (a percent of his own
health, base point 0); the Curse's amount is the aura's own number (a percent, Tune::kCursePct).

  220850  Curse of Blood      TB1 the 2 s cast on the tank (kept from the stock oozes' 8282, reworked to a percent):
                              +20% Physical damage taken for 2 min, a Curse (Dispel 2, a reward)
  220851  Clot Absorbed       TB2 the heal on arrival: 10% of his health (script sets base point 0)
  220852  Tainted Puddle      TB3 the tick: 20% of the reference row a second, Shadow, heroic only (the puddle's field)
  220853  Tainted Puddle      TB3 a puddle stalker's look (V TB_PUDDLE, SV 90601, the 4 yd shadow quad)
  220854-220879 spare.

Visual ids are WP-V's (._visuals; every look is unconfirmed until seen in game).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR0_DO_NOT_LOG,
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ATTR3_ALWAYS_HIT,
    RESOLVE_RAW,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_model, creature_template, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    FACTION_MONSTER,
    FLAGS_EXTRA_DONT_CALL_ASSISTANCE,
    FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    FLAGS_EXTRA_NO_XP,
    HEALTH_MODIFIER,
    KIT_CREATURE,
    KIT_HELPER,
    SCRIPT_NAMES,
    TARGET_UNIT_CASTER,
    TYPE_NOT_SPECIFIED,
    aura_text,
    boss_columns,
    boss_emote,
    heroic_entry,
    kit_raw,
)
from ._visuals import (
    DISPLAY_CLOT,
    DISPLAY_INVISIBLE_STALKER,
    DISPLAY_TAINTED_BLOOD,
    TB_CURSE,
    TB_PUDDLE,
)

THE_TAINTED_BLOOD = 301898
CLOT = 301899
TAINTED_PUDDLE = 301900
LEVEL = 27

_D9 = 'Razorfen Kraul build WP-D9 (The Tainted Blood)'

# --- ids (TaintedBloodLogic.h TaintedBloodSpells: kSpellSlice.first + n) ----------------------------------------------

SPELL_CURSE_OF_BLOOD = 220850
SPELL_CLOT_ABSORBED = 220851
SPELL_PUDDLE_TICK = 220852
SPELL_PUDDLE_LOOK = 220853
SPELLS_USED = 4

# --- numbers (TaintedBloodLogic.h Tune; the DT test pins them) --------------------------------------------------------

CURSE_CAST_MS = 2000
CURSE_DURATION_MS = 120000
CURSE_PCT = 20                      # kCursePct: +20% Physical damage taken
PUDDLE_TICK_HUNDREDTHS = 2000       # kPuddleTickHundredths: 20%, both difficulties
CLOT_HEALTH_MODIFIER = 3.75         # 3,000 on the warrior base 800 (RazorfenKraulRework.h Health::kClot.normal)

# --- engine values (SharedDefines.h) ----------------------------------------------------------------------------------

_DISPEL_CURSE = 2
_SCHOOL_MASK_PHYSICAL = 1
_DEFENSE_MAGIC = 1
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000

# Icons: stock Curse of Blood 8282's (130); the rest generic.
_ICON_CURSE_OF_BLOOD = 130
_ICON_GENERIC = 1

_SCRIPT_HEAL = f'{_D9}: a percent of his own health, base point 0 set by boss_the_tainted_blood_rework'
_SCRIPT_REFFLAT = (f'{_D9}: a percent of reference health in hundredths, set at launch by the kit\'s '
                   'spell_dungeon_refflat_damage (DungeonKit::RefFlatOn)')

# --- texts (rule 99: boss emotes type 41; hand SQL in rev_the_tainted_blood_razorfen_kraul.sql, rendered by
# _common.creature_text_sql(THE_TAINTED_BLOOD, TEXTS, TEXT_COMMENT); TaintedBloodLogic.h TaintedBloodTexts names the
# groups) --------------------------------------------------------------------------------------------------------------

TEXT_COMMENT = 'The Tainted Blood (Razorfen Kraul build D9)'
TEXTS = [
    boss_emote(0, '%s sheds a Clot!'),
    boss_emote(1, '%s sheds two Clots!'),
    boss_emote(2, '%s takes the Clot back into itself and mends.'),
]


def heroic_link(entry: int) -> dict:
    """`difficulty_entry_1` once WP-H's prediction (or the write run's lock line) names the heroic body of `entry`;
    nothing before (heroic_entry raises KeyError then). The DT test pins that a named entry is linked."""
    try:
        return {'difficulty_entry_1': heroic_entry(entry)}
    except KeyError:
        return {}


# --- the three creatures ----------------------------------------------------------------------------------------------

the_tainted_blood_301898 = creature_template(
    THE_TAINTED_BLOOD, 'The Tainted Blood',
    **{**KIT_CREATURE, 'faction': FACTION_MONSTER, 'type': TYPE_NOT_SPECIFIED, 'minlevel': LEVEL, 'maxlevel': LEVEL,
       'rank': 1, 'unit_class': 1, 'DamageModifier': 1.7, 'lootid': 301898, 'pickpocketloot': 0, 'skinloot': 0,
       'mingold': 0, 'maxgold': 0,
       **boss_columns(SCRIPT_NAMES[THE_TAINTED_BLOOD], HEALTH_MODIFIER[THE_TAINTED_BLOOD]),
       **heroic_link(THE_TAINTED_BLOOD)},
)
creature_model(THE_TAINTED_BLOOD, display_id=DISPLAY_TAINTED_BLOOD)

clot_301899 = creature_template(
    CLOT, 'Clot',
    **{**KIT_CREATURE, 'faction': FACTION_MONSTER, 'type': TYPE_NOT_SPECIFIED, 'minlevel': LEVEL, 'maxlevel': LEVEL,
       'rank': 0, 'unit_class': 1, 'HealthModifier': CLOT_HEALTH_MODIFIER, 'DamageModifier': 0.0, 'lootid': 0,
       'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0, 'maxgold': 0, 'detection_range': 5.0,
       'flags_extra': (FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS
                       | FLAGS_EXTRA_NO_XP),
       'ScriptName': 'npc_rfk_clot', 'AIName': '', **heroic_link(CLOT)},
)
creature_model(CLOT, display_id=DISPLAY_CLOT)

tainted_puddle_301900 = creature_template(
    TAINTED_PUDDLE, 'Tainted Puddle',
    **{**KIT_HELPER, 'minlevel': LEVEL, 'maxlevel': LEVEL, 'rank': 0, 'unit_class': 1,
       'type': TYPE_NOT_SPECIFIED, 'ScriptName': 'npc_rfk_tainted_puddle'},
)
creature_model(TAINTED_PUDDLE, display_id=DISPLAY_INVISIBLE_STALKER)

# --- TB1 Curse of Blood -----------------------------------------------------------------------------------------------

curse_of_blood_220850 = spell(
    id=SPELL_CURSE_OF_BLOOD, name='Curse of Blood', school=School.SHADOW, dispel=_DISPEL_CURSE, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=CURSE_CAST_MS, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=40.0, duration_ms=CURSE_DURATION_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN, base_points=CURSE_PCT,
                    die_sides=0, misc_value=_SCHOOL_MASK_PHYSICAL, implicit_target_a=TARGET_UNIT_TARGET_ENEMY,
                    potency_excluded='Curse of Blood: a flat +20% Physical damage taken, not a damage or heal value')],
    spell_icon_id=_ICON_CURSE_OF_BLOOD,
    notes=f'{_D9}, TB1: Curse of Blood, a 2 s cast at the tank first at 5 s and then every 20 s (DungeonKit::BarLatch, '
          'not kickable: InterruptFlags 0, PreventionType 0, the descriptor lists no interrupt). The stock oozes\' '
          '8282 reworked: a Curse (Dispel 2) that makes the target take 20% more Physical damage for 2 min (8282 '
          'itself is a flat amount that would be nothing against these bodies: designer question 1); recast refreshes '
          'it. A dispel is the reward (the descriptor\'s dispel list, priority 2): the tank is clean until the next '
          'cast. Always hits, ignores line of sight. SV 876 (TB_CURSE: the curse hands and the lasting curse state), '
          'the same as 8282. Dropped on a map change.',
    raw_overrides=kit_raw('Curses the target: it takes more Physical damage.',
                          aura_text('More Physical damage taken.'),
                          InterruptFlags=0, PreventionType=0, DefenseType=_DEFENSE_MAGIC, SpellVisualID_1=TB_CURSE,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx3=ATTR3_ALWAYS_HIT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

# --- TB2 the Clot heals him -------------------------------------------------------------------------------------------

clot_absorbed_220851 = spell(
    id=SPELL_CLOT_ABSORBED, name='Clot Absorbed', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL, base_points=0, die_sides=0, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded=_SCRIPT_HEAL)],
    spell_icon_id=_ICON_CURSE_OF_BLOOD,
    notes=f'{_D9}, TB2: a Clot that reaches him is taken back in (emote line 3) and heals him 10% of his maximum '
          'health (4,000 on normal, 25,000 on heroic). Cast by him on himself (triggered, instant) with base point 0 '
          'set from the script (DieSides 0: exact); the healing-reduction effects on him still count, his own '
          'modifiers do not. No visual of its own (the combat text and the emote are the cue; unconfirmed).',
    raw_overrides=kit_raw('The Clot is taken back in and heals the Tainted Blood.', instant=True, InterruptFlags=0,
                          PreventionType=0, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- TB3 the tainted puddle -------------------------------------------------------------------------------------------

puddle_tick_220852 = spell(
    id=SPELL_PUDDLE_TICK, name='Tainted Puddle', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=PUDDLE_TICK_HUNDREDTHS - 1, die_sides=1,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_REFFLAT)],
    spell_icon_id=_ICON_GENERIC,
    notes=f'{_D9}, TB3 (heroic): the tick of the tainted puddles: 20% of the reference row (the tank row on the tank) '
          'once a second to every player inside the union of armed puddles, however many overlap (the boss\'s '
          'DungeonKit::PuddleField tick, cast by him triggered). Shadow. The kit\'s spell_dungeon_refflat_damage: '
          'shown value 2000 hundredths, EffectMiscValueB the same (both difficulties; only heroic has puddles). No '
          'Weakened (lingering). The resolve attribute set. No impact look (a tick a second; the puddle is the look).',
    raw_overrides=kit_raw('Standing in a tainted puddle.',
                          **{**{k: v for k, v in RESOLVE_RAW.items() if k != 'CastingTimeIndex'},
                             'EffectMiscValueB_1': PUDDLE_TICK_HUNDREDTHS}),
)
scripted_by(puddle_tick_220852, 'spell_dungeon_refflat_damage')

puddle_look_220853 = spell(
    id=SPELL_PUDDLE_LOOK, name='Tainted Puddle', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_GENERIC,
    notes=f'{_D9}, TB3: the look of a tainted puddle. The puddle stalker 301900 casts it on itself (triggered) when it '
          'is summoned and keeps it until it despawns (his death or a wipe): a hidden DUMMY aura (not passive: a '
          'passive aura is never sent to the client, so its state visual would not show) whose StateKit is V\'s '
          'TB_PUDDLE (SV 90601, the shipped Blackrock Spire shadow quad, 4 yd; fallback 90605, 6 yd, or the optional '
          'new black goo 94091). The PuddleField draws the marker and deals the tick.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=TB_PUDDLE, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)
