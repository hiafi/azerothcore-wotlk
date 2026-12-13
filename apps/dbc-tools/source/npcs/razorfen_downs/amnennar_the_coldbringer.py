"""
Razorfen Downs build D6, Amnennar the Coldbringer (7358) on the summit
(.agents/plans/razorfen-downs-build/razorfen-downs-build.HANDOFF.md s3.5 D6 digest, s3.6, s3.8, s3.9 row 7; build spec
docs/dungeons/razorfen-downs-rework.md "Amnennar the Coldbringer"). WP-D6 owns this file: its spells sit in
kSpellsAmnennar 221900-221979 (27 used, 221900-221926), its creatures in 301989-301991
(modules/mod-dungeon-bosses src/RazorfenDowns/RazorfenDownsRework.h); AmnennarLogic.h names the same ids at the same
offsets, pinned both sides by tests/razorfen_downs_amnennar_test.cpp and lib/test_razorfen_downs_amnennar.py.

- 7358 Amnennar the Coldbringer: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the
  stock rows), the s3.6 normal HealthModifier, immunity 1977, INSTANCE_BIND with both assist flags, detection 12):
  paladin 37 base 1,093 x 131.748 = 144,001; the stock DamageModifier, level and faction 152 stay. One
  creature_template_columns call per entry (never declare it twice); D6 adds no column.
- 8585 Frost Spectre (stock, AM1): the spectre the boss summons at 55% and 30% (stock it was his SmartAI's Summon
  Frost Spectres 12642; nothing spawns it in the world). Now untargetable and passive: not selectable, not
  attackable, immune to players and creatures, no XP, both assist flags, no melee, standing still (MovementType 0:
  the boss's Roamers walk it), SmartAI off (D6's rev drops its one stock row, "On Reset - Attack Start"), bound to
  npc_rfd_frost_spectre_rework. The stock look (CDI 146, the pale ghost) stays; the heroic shadow turn swaps CDI 10701.
- 301989 Blizzard (AM3): the storm's stalker (a kit helper): the storm look rides it while it chases its mark.
- 301991 Death and Decay (AM4): the runes' stalker (a kit helper), timed to the circle.
- 301990 (Shadow Spectre) stays reserved, undeclared: the heroic shadow turn is an aura and a look swap on the same
  spectre (designer question in the D6 report).

Spells. Registry hits are resolve copies (the registry's script sets the damage per target; nothing here carries a
number). The three bars have no effect of their own: landed, the script lands the hit through the registry (the G1
groups 1154 and 1155 are those landed hits); all three are kicks (InterruptFlags 15, PreventionType 1). Grave Rot is
script-exact (CastCustomSpell base point 0 = the per-tick share of Numbers().graveRotPct). Texts carry no number (rule
99).
  221900  Frostbolt           the 3 s bar on his target (Frost, kickable; stock look SV 13)
  221901  Frostbolt           its hit: resolve copy (Frost)
  221902  Frostbolt           its 4 s slow, 50% (Magic; the hit's rider)
  221903  Shadow Bolt         from 70%: the 2 s bar at a random player (Shadow, kickable; stock look SV 64)
  221904  Shadow Bolt         its hit: resolve copy (Shadow)
  221905  Shadow Bolt Volley  heroic from 70%: the 2.5 s bar (Shadow, kickable; V AM_VOLLEY)
  221906  Shadow Bolt Volley  its hit on everyone: resolve copy (Shadow)
  221907  Amnennar's Wrath    the knockback on his target (the stock 13009's push; V AM_WRATH)
  221908  Amnennar's Wrath    its hit: resolve copy (Frost)
  221909  Frost Armor         the buff on him (Magic, purgeable; V AM_FROST_ARMOR)
  221910  Chilled             Frost Armor's 5 s 30% slow on a melee attacker (Magic; V AM_FROST_SLOW)
  221911  Frost Spectre       the 2 s glow on a spectre (look; V AM_FROST_SLOW)
  221912  Frost Nova          the spectre's nova: resolve copy (Frost)
  221913  Frost Nova          its burst on the spectre (look; V AM_FROST_NOVA)
  221914  Frozen              the 3 s root (Magic; the nova's rider; V AM_FROST_NOVA_ALT, stock SV 17)
  221915  Ice Lance           the missile (look; 38 yd/s; V AM_ICE_LANCE)
  221916  Ice Lance           its hit: resolve copy (Frost)
  221917  Blizzard            the 14 s mark on the storm's player (a clock)
  221918  Blizzard            the storm on its stalker (look; V AM_BLIZZARD)
  221919  Blizzard            the storm's tick: resolve copy (Frost)
  221920  Blizzard            its 30% slow, 1.5 s, re-applied every tick (per player)
  221921  Death and Decay     the runes on their stalker (look; V AM_DECAY)
  221922  Death and Decay     its tick: resolve copy (Shadow)
  221923  Shadow-Touched      heroic, a spectre turned to shadow for 20 s (the CDI swap is the look)
  221924  Shadow Nova         heroic, the shadow spectre's nova: resolve copy (Shadow)
  221925  Shadow Nova         its burst on the spectre (look; V AM_SHADOW_NOVA)
  221926  Grave Rot           heroic, the Shadow Nova's rot (Magic; script-exact ticks; V RG_GRAVE_ROT's SV 94007)
  221927-221979 spare.

creature_text: TEXTS below (the two new groups, 6 and 7; the stock 0-5 stay), written by the hand rev
data/sql/updates/pending_db_world/rev_amnennar_razorfen_downs.sql (dbc-tools has no creature_text table).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ATTR3_NOT_A_PROC,
    TARGET_UNIT_TARGET_ENEMY,
    standing_in_it,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    FLAGS_EXTRA_DONT_CALL_ASSISTANCE,
    FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    FLAGS_EXTRA_NO_XP,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_NOT_SPECIFIED,
    UNIT_FLAG_IMMUNE_TO_NPC,
    UNIT_FLAG_IMMUNE_TO_PC,
    UNIT_FLAG_NON_ATTACKABLE,
    UNIT_FLAG_NOT_SELECTABLE,
    add_binding,
    aura_text,
    boss_binding,
    boss_emote,
    kit_raw,
    resolve_copy,
    self_visual,
    yell,
)
from ._visuals import (
    AM_BLIZZARD,
    AM_DECAY,
    AM_FROST_ARMOR,
    AM_FROST_NOVA,
    AM_FROST_NOVA_ALT,
    AM_FROST_SLOW,
    AM_ICE_LANCE,
    AM_SHADOW_NOVA,
    AM_VOLLEY,
    AM_WRATH,
    DISPLAY_INVISIBLE_STALKER,
    RG_GRAVE_ROT,
)

AMNENNAR = 7358
FROST_SPECTRE = 8585
STORM = 301989
DECAY = 301991

SPECTRE_SCRIPT = 'npc_rfd_frost_spectre_rework'

_D6 = 'Razorfen Downs build WP-D6 (Amnennar the Coldbringer)'

# The spell ids (AmnennarLogic.h AmnennarSpells: kSpellSlice.first + n). lib/test_razorfen_downs_amnennar.py pins
# them.
FROSTBOLT = 221900
FROSTBOLT_HIT = 221901
FROSTBOLT_SLOW = 221902
SHADOW_BOLT = 221903
SHADOW_BOLT_HIT = 221904
VOLLEY = 221905
VOLLEY_HIT = 221906
WRATH = 221907
WRATH_HIT = 221908
FROST_ARMOR = 221909
FROST_ARMOR_CHILL = 221910
SPECTRE_GLOW = 221911
NOVA_HIT = 221912
NOVA_LOOK = 221913
FROZEN = 221914
ICE_LANCE = 221915
ICE_LANCE_HIT = 221916
BLIZZARD_MARK = 221917
STORM_LOOK = 221918
STORM_HIT = 221919
STORM_CHILL = 221920
DECAY_LOOK = 221921
DECAY_HIT = 221922
SHADOW_TURN = 221923
SHADOW_NOVA_HIT = 221924
SHADOW_NOVA_LOOK = 221925
GRAVE_ROT = 221926

AMNENNAR_SPELLS = (221900, 221979)      # RazorfenDownsRework.h kSpellsAmnennar

# AmnennarLogic.h Tune (lib/test_razorfen_downs_amnennar.py reads each back from the header).
FROSTBOLT_CAST_MS = 3000                # kFrostboltCastMs
FROSTBOLT_SLOW_MS = 4000                # kFrostboltSlowMs
SHADOW_BOLT_CAST_MS = 2000              # kShadowBoltCastMs
VOLLEY_CAST_MS = 2500                   # kVolleyCastMs
FROST_ARMOR_CHILL_MS = 5000             # kFrostArmorChillMs
FROST_ARMOR_SLOW_PCT = 30               # kFrostArmorSlowPct
NOVA_GLOW_MS = 2000                     # kNovaGlowMs
FROZEN_MS = 3000                        # kFrozenMs
LANCE_SPEED = 38.0                      # kLanceSpeed
BLIZZARD_WARN_MS = 2000                 # kBlizzardWarnMs
BLIZZARD_CHASE_MS = 12000               # kBlizzardChaseMs
STORM_SLOW_PCT = 30                     # kStormSlowPct
STORM_SLOW_MS = 1500                    # kStormSlowMs
SHADOW_TURN_MS = 20000                  # kShadowTurnMs
GRAVE_ROT_MS = 10000                    # kGraveRotMs
CAST_RANGE_YD = 45.0                    # kCastRangeYd

FROSTBOLT_SLOW_PCT = 50                 # the stock 15530's -50% (its 4 s here)

# Stock (Spell.dbc 3.3.5): Frostbolt 15530 icon 188 SV 13; Shadow Bolt 9613 icon 213 SV 64; Amnennar's Wrath 13009
# icon 246, KNOCK_BACK 47 (5 sides) with vertical 300; Frost Armor 12556 icon 181; Frost Nova 15531 icon 193; Ice Lance
# 30455 icon 186; Blizzard 10 icon 285; Death and Decay 43265 icon 118; Shadowform 15473 icon 1552.
_ICON_FROSTBOLT = 188
_ICON_SHADOW_BOLT = 213
_ICON_WRATH = 246
_ICON_FROST_ARMOR = 181
_ICON_FROST_NOVA = 193
_ICON_ICE_LANCE = 186
_ICON_BLIZZARD = 285
_ICON_DECAY = 118
_ICON_SHADOW = 1552
_SV_FROSTBOLT = 13
_SV_SHADOW_BOLT = 64
_WRATH_PUSH = 47                        # the stock 13009's KNOCK_BACK base points (5 sides), horizontal / 10
_WRATH_PUSH_SIDES = 5
_WRATH_VERTICAL = 300                   # its MiscValue: the vertical speed x 10
_WRATH_RANGE_YD = 10.0

_DISPEL_MAGIC = 1
_MECHANIC_ROOT = 7
_MECHANIC_SNARE = 11
_INTERRUPT_FLAGS_KICKABLE = 15          # movement, pushback, interrupt, auto attack (the stock 15530 value)
_PREVENTION_SILENCE = 1
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000      # a finished cast leaves the caster's swing timer alone
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000             # dropped on a map change (the skum.py precedent)

_SCRIPT_EXACT = (f'{_D6}: an exact amount from the script (CastCustomSpell base point 0: the per-tick share of '
                 'RefFlatOn, a percent of the reference row)')

_RAW_BAR = dict(
    AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
    AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
    InterruptFlags=_INTERRUPT_FLAGS_KICKABLE,
    PreventionType=_PREVENTION_SILENCE,
)


def _bar(spell_id: int, name: str, school: School, cast_ms: int, desc: str, notes: str, *, visual: int, icon: int,
         target: int = TARGET_UNIT_CASTER, range_yd: float = RANGE_SELF):
    """A kickable named cast with no effect of its own (DUMMY; the script lands the hit at its end through the kit's
    BarLatch): InterruptFlags 15 and silence, DefenseType 0 (no haste shortens it); the swing timer is left alone."""
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=range_yd, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=target)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, DefenseType=0, SpellVisualID_1=visual, **_RAW_BAR),
    )


def _aura(spell_id: int, name: str, school: School, duration_ms: int, aura: AuraType, desc: str, aura_desc: str,
          notes: str, *, icon: int, visual: int = 0, base_points: int = 0, dispel: int = 0, mechanic: int = 0,
          debuff: bool = True, target: int = TARGET_UNIT_TARGET_ANY, **more):
    """An aura the script puts on (AddAura) or casts triggered: one effect, no threat, dropped on a map change."""
    raw = kit_raw(desc, aura_text(aura_desc), instant=True, AttributesEx=ATTR1_NO_THREAT,
                  AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP, **more)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, dispel=dispel, mechanic=mechanic,
        attributes=ATTR0_AURA_IS_DEBUFF if debuff else 0, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0 if target != TARGET_UNIT_CASTER else RANGE_SELF,
        duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=base_points,
                        mechanic=mechanic, implicit_target_a=target)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


# --- the creatures ---------------------------------------------------------------------------------------------------

amnennar_the_coldbringer_7358 = creature_template_columns(AMNENNAR, **boss_binding(AMNENNAR))

_SPECTRE_FLAGS = (UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_IMMUNE_TO_PC | UNIT_FLAG_IMMUNE_TO_NPC
                  | UNIT_FLAG_NOT_SELECTABLE)
_SPECTRE_FLAGS_EXTRA = FLAGS_EXTRA_NO_XP | FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS

frost_spectre_8585 = creature_template_columns(
    FROST_SPECTRE, **add_binding(FROST_SPECTRE, SPECTRE_SCRIPT, unit_flags=_SPECTRE_FLAGS,
                                 flags_extra=_SPECTRE_FLAGS_EXTRA, MovementType=0, DamageModifier=0.0,
                                 detection_range=0.0, lootid=0, mingold=0, maxgold=0))

_HELPER = {**KIT_HELPER, 'minlevel': 37, 'maxlevel': 37, 'rank': 0, 'unit_class': 1, 'type': TYPE_NOT_SPECIFIED,
           'ScriptName': ''}

storm_301989 = creature_template(STORM, 'Blizzard', **_HELPER)
creature_model(STORM, display_id=DISPLAY_INVISIBLE_STALKER)

decay_301991 = creature_template(DECAY, 'Death and Decay', **_HELPER)
creature_model(DECAY, display_id=DISPLAY_INVISIBLE_STALKER)

# --- AM5 the casts ---------------------------------------------------------------------------------------------------

frostbolt_221900 = _bar(
    FROSTBOLT, 'Frostbolt', School.FROST, FROSTBOLT_CAST_MS, 'Launches a bolt of frost at the enemy.',
    f'{_D6}: a copy of 15530 (rule 84), his 3 s bar on his target, 2 s into the fight, then every 6 s (the shadow '
    'cast goes first when both are due). Kickable (InterruptFlags 15, PreventionType 1; the descriptor\'s lowest '
    'kick, priority 1). Landed, the script hits his target through the registry: 10% of the reference row (the tank '
    'row on the tank; the spec\'s starting guess), no Weakened, the 4 s slow (221902); tag 1154 (G1\'s group). Stock '
    'look SV 13.',
    visual=_SV_FROSTBOLT, icon=_ICON_FROSTBOLT, target=TARGET_UNIT_TARGET_ENEMY, range_yd=CAST_RANGE_YD)

frostbolt_hit_221901 = resolve_copy(
    FROSTBOLT_HIT, 'Frostbolt', School.FROST, 'A bolt of frost strikes you.',
    f'{_D6}: the landed Frostbolt\'s hit (tag 1154). A copy of the resolve spell (Frost).',
    icon=_ICON_FROSTBOLT)

frostbolt_slow_221902 = _aura(
    FROSTBOLT_SLOW, 'Frostbolt', School.FROST, FROSTBOLT_SLOW_MS, AuraType.MOD_DECREASE_SPEED,
    'Slowed by frost.', 'Movement speed reduced.',
    f'{_D6}: the landed Frostbolt\'s rider: movement -50% for 4 s (the stock 15530\'s slow). Magic (a dispel takes '
    'it), snare mechanic.',
    icon=_ICON_FROSTBOLT, base_points=-(FROSTBOLT_SLOW_PCT + 1), dispel=_DISPEL_MAGIC, mechanic=_MECHANIC_SNARE)

shadow_bolt_221903 = _bar(
    SHADOW_BOLT, 'Shadow Bolt', School.SHADOW, SHADOW_BOLT_CAST_MS, 'Sends a shadowy bolt at the enemy.',
    f'{_D6}: a copy of 9613 (rule 84), from 70% (1 s after the mark, then every 8 s): his 2 s bar at a random player '
    'within 45 yd, the tank included. Kickable (priority 2, before Frostbolt). Landed: 15% of the reference row (the '
    'tank row on the tank), no Weakened; tag 1155 (G1\'s group). Normal only (heroic casts the Volley). Stock look '
    'SV 64.',
    visual=_SV_SHADOW_BOLT, icon=_ICON_SHADOW_BOLT, target=TARGET_UNIT_TARGET_ENEMY, range_yd=CAST_RANGE_YD)

shadow_bolt_hit_221904 = resolve_copy(
    SHADOW_BOLT_HIT, 'Shadow Bolt', School.SHADOW, 'A shadowy bolt strikes you.',
    f'{_D6}: the landed Shadow Bolt\'s hit (tag 1155). A copy of the resolve spell (Shadow).',
    icon=_ICON_SHADOW_BOLT)

volley_221905 = _bar(
    VOLLEY, 'Shadow Bolt Volley', School.SHADOW, VOLLEY_CAST_MS, 'Sends shadowy bolts at every enemy.',
    f'{_D6}: heroic, a copy of 9081 (rule 84): from 70% (1 s after the mark, then every 12 s) his 2.5 s bar. '
    'Kickable (priority 2). Landed: 30% of the reference row on every player within 45 yd (the tank row on the '
    'tank), no Weakened; tag 1155. V AM_VOLLEY (SV 2318).',
    visual=AM_VOLLEY, icon=_ICON_SHADOW_BOLT)

volley_hit_221906 = resolve_copy(
    VOLLEY_HIT, 'Shadow Bolt Volley', School.SHADOW, 'Shadowy bolts strike you.',
    f'{_D6}: heroic, the landed Volley\'s hit on everyone (tag 1155). A copy of the resolve spell (Shadow).',
    icon=_ICON_SHADOW_BOLT)

wrath_221907 = spell(
    id=WRATH, name="Amnennar's Wrath", school=School.NORMAL, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=_WRATH_RANGE_YD, duration_ms=0,
    effects=[Effect(type=EffectType.KNOCK_BACK, base_points=_WRATH_PUSH, die_sides=_WRATH_PUSH_SIDES,
                    misc_value=_WRATH_VERTICAL, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_WRATH,
    notes=f'{_D6}: a copy of 13009 (rule 84) kept as his tank push: the stock knockback (47, 5 sides; vertical 300). '
          '12 s into the fight, then every 15 s, cast triggered on his target between bars; the damage is the '
          'registry\'s (221908: 10% of the tank row, tag 1158). Stock look SV 2778 (V AM_WRATH).',
    raw_overrides=kit_raw('Knocks the enemy back.', instant=True, SpellVisualID_1=AM_WRATH,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

wrath_hit_221908 = resolve_copy(
    WRATH_HIT, "Amnennar's Wrath", School.FROST, 'The Coldbringer\'s wrath strikes you.',
    f'{_D6}: Amnennar\'s Wrath\'s hit on his target (tag 1158, live only). A copy of the resolve spell (Frost: no '
    'armor bends the registry\'s number).',
    icon=_ICON_WRATH)

frost_armor_221909 = _aura(
    FROST_ARMOR, 'Frost Armor', School.FROST, -1, AuraType.DUMMY,
    'Melee attackers are chilled.', 'Melee attackers are chilled.',
    f'{_D6}: a copy of 12556 (rule 84): the buff on him from the pull, recast every 30 s when gone. Magic: a purge '
    'or a spellsteal takes it (the descriptor\'s purge row). While it holds, every melee hit on him chills the '
    'attacker (221910; the script\'s DamageTaken). No armor of its own. V AM_FROST_ARMOR (SV 94151; alt 90856).',
    icon=_ICON_FROST_ARMOR, visual=AM_FROST_ARMOR, dispel=_DISPEL_MAGIC, debuff=False, target=TARGET_UNIT_CASTER)

frost_armor_chill_221910 = _aura(
    FROST_ARMOR_CHILL, 'Chilled', School.FROST, FROST_ARMOR_CHILL_MS, AuraType.MOD_DECREASE_SPEED,
    'Chilled by Frost Armor.', 'Movement speed reduced.',
    f'{_D6}: Frost Armor\'s chill on a melee attacker: movement -30% for 5 s, refreshed by every melee hit. Magic, '
    'snare mechanic. V AM_FROST_SLOW (SV 90856).',
    icon=_ICON_FROST_ARMOR, visual=AM_FROST_SLOW, base_points=-(FROST_ARMOR_SLOW_PCT + 1), dispel=_DISPEL_MAGIC,
    mechanic=_MECHANIC_SNARE)

# --- AM1 the spectres, AM2 Shatter -----------------------------------------------------------------------------------

spectre_glow_221911 = _aura(
    SPECTRE_GLOW, 'Frost Spectre', School.FROST, NOVA_GLOW_MS, AuraType.DUMMY,
    'Gathering cold.', 'Gathering cold.',
    f'{_D6}: the 2 s glow on a spectre before its nova (the kit\'s Roamers cast it, triggered, on the spectre at each '
    'glow start; the hard mode\'s ramp spectres use it too). Look: V AM_FROST_SLOW (SV 90856, the frost tint; a V '
    'request names a brighter glow).',
    icon=_ICON_FROST_NOVA, visual=AM_FROST_SLOW, debuff=False, target=TARGET_UNIT_CASTER)

nova_hit_221912 = resolve_copy(
    NOVA_HIT, 'Frost Nova', School.FROST, 'The spectre\'s nova freezes you.',
    f'{_D6}: the spectre\'s Frost Nova: 8 yd (heroic 10), 30% (heroic 50%) of the reference row plus Weakened, the '
    'tank included, then Frozen (221914; tags 1150 normal, 1151 heroic). A copy of the resolve spell (Frost).',
    icon=_ICON_FROST_NOVA)

nova_look_221913 = self_visual(
    NOVA_LOOK, 'Frost Nova', AM_FROST_NOVA,
    f'{_D6}: the nova\'s burst on the spectre as its glow runs out. V AM_FROST_NOVA (SV 94149; alt stock 17).',
    icon=_ICON_FROST_NOVA, school=School.FROST)

frozen_221914 = _aura(
    FROZEN, 'Frozen', School.FROST, FROZEN_MS, AuraType.MOD_ROOT,
    'Frozen in place.', 'Frozen in place. The Coldbringer aims an Ice Lance at you.',
    f'{_D6}: the nova\'s rider: a 3 s root. Magic (the descriptor\'s urgent cure, priority 2: a dispel before the '
    'Ice Lance lands saves the player), root mechanic (a freedom effect frees too). Stock look SV 17 (V '
    'AM_FROST_NOVA_ALT: the ice on the feet).',
    icon=_ICON_FROST_NOVA, visual=AM_FROST_NOVA_ALT, dispel=_DISPEL_MAGIC, mechanic=_MECHANIC_ROOT)

ice_lance_221915 = spell(
    id=ICE_LANCE, name='Ice Lance', school=School.FROST, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_ICE_LANCE,
    notes=f'{_D6}: Shatter\'s missile: 1.5 s into a Frozen player\'s root he throws it (triggered) at 38 yd/s; the '
          'script judges the landing (still Frozen: 221916). Look only. V AM_ICE_LANCE (SV 7906).',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=AM_ICE_LANCE, Speed=LANCE_SPEED,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

ice_lance_hit_221916 = resolve_copy(
    ICE_LANCE_HIT, 'Ice Lance', School.FROST, 'An Ice Lance shatters on you.',
    f'{_D6}: Shatter: 30% (heroic 50%) of the reference row (the tank row on the tank) on a player still Frozen when '
    'the lance lands, no Weakened (tag 1156, live only). A copy of the resolve spell (Frost).',
    icon=_ICON_ICE_LANCE)

# --- AM3 Blizzard ----------------------------------------------------------------------------------------------------

blizzard_mark_221917 = _aura(
    BLIZZARD_MARK, 'Blizzard', School.FROST, BLIZZARD_WARN_MS + BLIZZARD_CHASE_MS, AuraType.DUMMY,
    'A storm follows you.', 'A Blizzard follows you. Keep moving, away from the group.',
    f'{_D6}: the mark on the storm\'s player (never his target, nor a Frozen or already marked player), 2 s warning '
    'plus the 12 s chase; removed when the chase ends or a hold releases the storm. A clock: Dispel none, no '
    'effect.',
    icon=_ICON_BLIZZARD)

storm_look_221918 = _aura(
    STORM_LOOK, 'Blizzard', School.FROST, -1, AuraType.DUMMY,
    'A following storm.', 'A following storm.',
    f'{_D6}: the storm on its stalker (301989), cast by the stalker on itself at its summon. V AM_BLIZZARD (SV '
    '94146: the storm State at about a 6 yd radius, s7 #26 A).',
    icon=_ICON_BLIZZARD, visual=AM_BLIZZARD, debuff=False, target=TARGET_UNIT_CASTER)

storm_hit_221919 = resolve_copy(
    STORM_HIT, 'Blizzard', School.FROST, 'The storm freezes you.',
    f'{_D6}: the storm\'s tick: radius 6 (s7 #26 A), every second, 8% (heroic 12%) of the reference row, the tank '
    'included, no Weakened, then the slow (221920; tag 1152). A copy of the resolve spell (Frost).',
    icon=_ICON_BLIZZARD)

storm_chill_221920 = standing_in_it(
    STORM_CHILL,
    f'{_D6}: the storm\'s rider: movement -30% for 1.5 s, re-applied by every tick that hits (per player: HM-Q1 A, '
    'the hard mode\'s slow-immune item answers the same spell). Dispel none, snare mechanic.',
    name='Blizzard', slow_pct=STORM_SLOW_PCT, duration_ms=STORM_SLOW_MS, desc='Slowed by the storm.',
    aura_desc='Slowed by the storm.', icon=_ICON_BLIZZARD)

# --- AM4 Death and Decay ---------------------------------------------------------------------------------------------

decay_look_221921 = _aura(
    DECAY_LOOK, 'Death and Decay', School.SHADOW, -1, AuraType.DUMMY,
    'Rotting ground.', 'Rotting ground.',
    f'{_D6}: the runes on their stalker (301991), cast by the stalker on itself; the stalker lives the circle\'s '
    'warning and life (20 s; the hard mode: the fight). V AM_DECAY (SV 94148: about an 8 yd radius).',
    icon=_ICON_DECAY, visual=AM_DECAY, debuff=False, target=TARGET_UNIT_CASTER)

decay_hit_221922 = resolve_copy(
    DECAY_HIT, 'Death and Decay', School.SHADOW, 'The rotting ground burns you.',
    f'{_D6}: from 70%, every 25 s under his target: 8 yd, live after 2 s for 20 s (heroic too, ruling 24; the hard '
    'mode: the fight), 10% (heroic 15%) of the reference row a second, the tank included, no Weakened (tag 1153). A '
    'copy of the resolve spell (Shadow).',
    icon=_ICON_DECAY)

# --- AM6 heroic: the shadow spectres ---------------------------------------------------------------------------------

shadow_turn_221923 = _aura(
    SHADOW_TURN, 'Shadow-Touched', School.SHADOW, SHADOW_TURN_MS, AuraType.DUMMY,
    'Turned to shadow by the rot.', 'Turned to shadow by the rot.',
    f'{_D6}: heroic, a spectre that drifts through a live Death and Decay turns to shadow for 20 s: its next novas '
    'are Shadow Novas (221924). The look is the spectre\'s CDI swap (146 to 10701, V DISPLAY_SHADOW_SPECTRE); the '
    'aura marks the state for players. Put on by the boss (AddAura).',
    icon=_ICON_SHADOW, debuff=False)

shadow_nova_hit_221924 = resolve_copy(
    SHADOW_NOVA_HIT, 'Shadow Nova', School.SHADOW, 'The shadow spectre\'s nova rots you.',
    f'{_D6}: heroic, a shadow spectre\'s nova: 10 yd, 50% of the reference row plus Weakened, no root, then Grave '
    'Rot (221926; tag 1157, live only). A copy of the resolve spell (Shadow).',
    icon=_ICON_SHADOW)

shadow_nova_look_221925 = self_visual(
    SHADOW_NOVA_LOOK, 'Shadow Nova', AM_SHADOW_NOVA,
    f'{_D6}: heroic, the shadow nova\'s burst on the spectre. V AM_SHADOW_NOVA (SV 94150, shared with Ragglesnout).',
    icon=_ICON_SHADOW, school=School.SHADOW)

grave_rot_221926 = spell(
    id=GRAVE_ROT, name='Grave Rot', school=School.SHADOW, dispel=_DISPEL_MAGIC, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=GRAVE_ROT_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_points=0, die_sides=0,
                    amplitude=1000, implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_SCRIPT_EXACT)],
    spell_icon_id=_ICON_SHADOW,
    notes=f'{_D6}: heroic, the Shadow Nova\'s rot: 60% of the reference row over 10 s (a tenth each second; the tank '
          'row on the tank), the script\'s per-tick amount (CastCustomSpell base point 0, so the hard mode\'s '
          'Numbers().graveRotPct raise applies). Magic (the descriptor\'s cure, priority 1). V RG_GRAVE_ROT '
          '(SV 94007, the shadow dots).',
    raw_overrides=kit_raw('Rots the target.', aura_text('Rotting. Shadow damage over time.'), instant=True,
                          SpellVisualID_1=RG_GRAVE_ROT,
                          AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                          AttributesEx2=ATTR2_CANT_CRIT, AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_IGNORE_CASTER_MODIFIERS,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

# --- creature_text (rule 99: no number; the hand rev renders these with creature_text_sql) ---------------------------
# The stock groups stay (SELECT 2026-12-12): 0 aggro (type 14), 1 "To me, my servants!" (55%), 2 "Come, spirits -
# attend your master!" (30%), 3 "I am the hand of the Lich King!" (70%), 4 "Too easy." (a kill, type 12), 5 the
# wraiths emote (type 16, at 55% and 30%).

TEXTS = [
    boss_emote(6, '%s calls a Blizzard down on $n!'),
    yell(7, 'The ground itself will rot beneath you!'),
]
TEXT_COMMENT = 'Amnennar the Coldbringer'
