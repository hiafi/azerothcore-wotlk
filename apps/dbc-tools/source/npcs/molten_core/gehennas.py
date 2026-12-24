"""
Molten Core build D3: Gehennas's data (docs/dungeons/molten-core-gehennas-rework.md; HANDOFF s3.7). Spells
225080-225159, creatures 302280-302284 (`._common` SPELL_SLICES; no creature is minted). The C++ twin is
modules/mod-dungeon-bosses src/MoltenCore/GehennasLogic.h (the ids and the numbers) and boss_gehennas_rework.cpp;
lib/test_mcore_gehennas.py pins both sides. His texts and the Flamewakers' old SmartAI rows are the hand rev
data/sql/updates/pending_db_world/rev_gehennas_molten_core.sql.

Bound here: Gehennas 12259 (boss_gehennas_rework) and his Flamewakers 11661 (npc_mcore_flamewaker; both spawns of the
entry are his). Health is the script's. The raid heroic templates, spawn bits and immunity rows are WP H's.

  225080  Gehennas' Curse       -10% healing received a stack, 10 at most; a Curse (his own id, never the brand's)
  225081  Withering Drought     heroic: no healing at all for 20 s, on everyone; no immunity, no dispel
  225082  Gehennas' Curse       look: he curses the room as a Drought begins
  225083  Burned Away           look: Fire burns stacks off a player
  225084  Rain of Fire          20% a tick within 10 yd (Fire), by the registry
  225085  Rain of Fire          the same tick on a player who stands in it for the cure, by the script
  225086  Rain of Fire          look: the fire on the ground for 8 s, on the shared stalker
  225087  Shadow Bolt Volley    look: his hands
  225088  Shadow Bolt Volley    25% to one player (Shadow), a bolt in flight
  225089  Fist of Ragnaros      a Flamewaker's 3 s windup
  225090  Fist of Ragnaros      20% within 8 yd (Fire), by the registry
  225091  Fist of Ragnaros      the same Fist on a player who takes it for the cure, by the script
  225092  Fist of Ragnaros      a 2 s stun
  225093  Sunder Armor          -5% armor a stack, 5 at most, 30 s
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import RESOLVE_RAW
from lib.dsl.registry import creature_template_columns, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    add_binding,
    aura_text,
    boss_binding,
    cast_bar,
    kit_raw,
    resolve_copy,
    self_visual,
)
from ._visuals import (
    GEH_SV_BOLT,
    GEH_SV_BURN_OFF,
    GEH_SV_CURSE,
    GEH_SV_DROUGHT,
    GEH_SV_FIREFALL,
    GEH_SV_FIST,
    GEH_SV_MELEE_IMPACTS,
    GEH_SV_VOLLEY,
)

_D3 = 'Molten Core WP D3'

GEHENNAS = 12259
FLAMEWAKER = 11661
SCRIPT_FLAMEWAKER = 'npc_mcore_flamewaker'
SCRIPT_CURSE = 'spell_mcore_burnable_curse'     # WP KT-MC: a curse removal takes three stacks

# --- ids (GehennasLogic.h: the same names) ----------------------------------------------------------------------------

SPELL_CURSE = 225080
SPELL_DROUGHT = 225081
SPELL_CURSE_CAST = 225082
SPELL_BURN_OFF = 225083
SPELL_RAIN = 225084
SPELL_RAIN_CURE = 225085
SPELL_RAIN_LOOK = 225086
SPELL_VOLLEY_CAST = 225087
SPELL_VOLLEY = 225088
SPELL_FIST_BAR = 225089
SPELL_FIST = 225090
SPELL_FIST_CURE = 225091
SPELL_FIST_STUN = 225092
SPELL_SUNDER = 225093

# --- numbers (GehennasLogic.h Tune: the test pins each pair) ----------------------------------------------------------

CURSE_HEALING_PCT = -10
CURSE_MAX_STACKS = 10
CURSE_MS = 3600000                  # a safety net: a fight's end takes it off, a map change too
DROUGHT_MS = 20000
RAIN_BURN_MS = 8000
FIST_WINDUP_MS = 3000
FIST_STUN_MS = 2000
SUNDER_ARMOR_PCT = -5
SUNDER_MAX_STACKS = 5
SUNDER_MS = 30000
BOLT_SPEED = 36.0                   # stock Shadow Bolt 19728

# --- engine values (SharedDefines.h, SpellAuraDefines.h) --------------------------------------------------------------

_DISPEL_CURSE = 2
_MECHANIC_STUN = 12
_MISC_ARMOR = 1                             # the physical school: armor
_TARGET_UNIT_TARGET_ENEMY = 6
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # leaving Molten Core drops it

# Stock icons (client Spell.dbc).
_ICON_CURSE = 173                   # Gehennas' Curse 19716
_ICON_RAIN = 547                    # Rain of Fire 19717
_ICON_BOLT = 213                    # Shadow Bolt 19728
_ICON_FIST = 307                    # Fist of Ragnaros 20277
_ICON_SUNDER = 565                  # Sunder Armor 15502

_FIXED_PCT = f'{_D3}: a flat percent the design fixes, not a damage or healing value'
_SCRIPT_HIT = f'{_D3}: the script sets the damage per target from the reference row (CastCustomSpell)'


# --- the bindings -----------------------------------------------------------------------------------------------------

gehennas_12259 = creature_template_columns(GEHENNAS, **boss_binding(GEHENNAS))
flamewaker_11661 = creature_template_columns(FLAMEWAKER, **add_binding(SCRIPT_FLAMEWAKER))


# --- builders ---------------------------------------------------------------------------------------------------------

def _debuff(spell_id: int, name: str, aura: AuraType, duration_ms: int, desc: str, aura_desc: str, notes: str, *,
            icon: int, visual: int, school: School, amount: int = 0, misc: int = 0, stacks: int = 0, dispel: int = 0,
            mechanic: int = 0, immune_ok: bool = True):
    """An instant debuff the script puts on a player. `immune_ok` False: no immunity keeps it off or lifts it."""
    raw = kit_raw(desc, aura_text(aura_desc), instant=True, SpellVisualID_1=visual,
                  AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                  AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG,
                  AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP)
    if stacks:
        raw['CumulativeAura'] = stacks
    return spell(
        id=spell_id, name=name, school=school, dispel=dispel, mechanic=mechanic,
        attributes=ATTR0_AURA_IS_DEBUFF | (0 if immune_ok else ATTR0_NO_IMMUNITIES), cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=amount, die_sides=0, misc_value=misc,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_FIXED_PCT if amount else None)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _hit(spell_id: int, name: str, school: School, desc: str, notes: str, *, icon: int, visual: int = 0,
         speed: float = 0.0):
    """A hit on one player with the damage the script hands over; the attribute set of the registry's resolve copies."""
    raw = kit_raw(desc, **RESOLVE_RAW)
    if visual:
        raw['SpellVisualID_1'] = visual
    if speed:
        raw['Speed'] = speed
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY,
                        potency_excluded=_SCRIPT_HIT)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


# --- N1, H1: the curse and the Drought --------------------------------------------------------------------------------

curse_225080 = _debuff(
    SPELL_CURSE, "Gehennas' Curse", AuraType.MOD_HEALING_PCT, CURSE_MS, 'Reduces healing received by $s1%. Stacks.',
    'Healing received reduced. Fire burns it away.',
    f'{_D3}, N1: a stack on everyone every 6 s, 10% less healing received each, 10 at most (none left). A hit of this '
    f'fight\'s own fire burns 3 off, any other Fire 1, a curse removal 3 ({SCRIPT_CURSE}). The curse\'s stock look (SV '
    '561). The brand of Mohn is 224823.',
    icon=_ICON_CURSE, visual=GEH_SV_CURSE, school=School.SHADOW, amount=CURSE_HEALING_PCT, stacks=CURSE_MAX_STACKS,
    dispel=_DISPEL_CURSE,
)
scripted_by(curse_225080, SCRIPT_CURSE)

drought_225081 = _debuff(
    SPELL_DROUGHT, 'Withering Drought', AuraType.MOD_HEALING_PCT, DROUGHT_MS, 'Prevents all healing.',
    'No healing reaches you.',
    f'{_D3}, H1: on everyone, tanks included, for the 20 s of a Drought: a decurse or an immunity cannot buy a heal. '
    'Taken off by the script. The curse\'s look (V: no better one).',
    icon=_ICON_CURSE, visual=GEH_SV_DROUGHT, school=School.SHADOW, amount=-100, immune_ok=False,
)

curse_cast_225082 = self_visual(
    SPELL_CURSE_CAST, "Gehennas' Curse", GEH_SV_CURSE,
    f'{_D3}, H1: he curses the room as a Drought begins (SV 561). Look only.', icon=_ICON_CURSE, school=School.SHADOW,
)

burn_off_225083 = self_visual(
    SPELL_BURN_OFF, 'Burned Away', GEH_SV_BURN_OFF,
    f'{_D3}, N1: Fire burned stacks off this player (SV 5442, a small nova). Look only.', icon=_ICON_RAIN,
    school=School.FIRE,
)

# --- N2, H2: Rain of Fire ---------------------------------------------------------------------------------------------

rain_225084 = resolve_copy(
    SPELL_RAIN, 'Rain of Fire', School.FIRE, 'Fire rains from above.',
    f'{_D3}, N2, H2: 20% of the reference row at the landing and 2, 4 and 6 s later, within 10 yd: on the players '
    'under 5 stacks, on everyone in a Drought. A copy of the resolve spell (Fire).',
    icon=_ICON_RAIN,
)

rain_cure_225085 = _hit(
    SPELL_RAIN_CURE, 'Rain of Fire', School.FIRE, 'Fire rains from above.',
    f'{_D3}, N2: the same tick on a player at 5 stacks or more (the bots\' Soak deals no damage of its own).',
    icon=_ICON_RAIN,
)

rain_look_225086 = spell(
    id=SPELL_RAIN_LOOK, name='Rain of Fire', school=School.FIRE, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=RAIN_BURN_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_RAIN,
    notes=f'{_D3}, N2: the fire on the ground, worn by the shared stalker 302254 for 8 s (Flame Zone State, SV 90508). '
          'The registry\'s red disc shows the exact edge. Look only.',
    raw_overrides=kit_raw(instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          SpellVisualID_1=GEH_SV_FIREFALL),
)

# --- N3, H4: the volley -----------------------------------------------------------------------------------------------

volley_cast_225087 = self_visual(
    SPELL_VOLLEY_CAST, 'Shadow Bolt Volley', GEH_SV_VOLLEY,
    f'{_D3}, N3: his hands as he throws a volley (SV 2318). Look only.', icon=_ICON_BOLT, school=School.SHADOW,
)

volley_225088 = _hit(
    SPELL_VOLLEY, 'Shadow Bolt Volley', School.SHADOW, 'Hurls bolts of shadow at several enemies.',
    f'{_D3}, N3, H4: 25% of the reference row to 1 per 5 players and his tank every 5 s; 1 per 3 in the Gathering '
    'dark. Unavoidable. The missile of Shadow Bolt 19728 (SV 64, 36 yd a second).',
    icon=_ICON_BOLT, visual=GEH_SV_BOLT, speed=BOLT_SPEED,
)

# --- N4: Fist of Ragnaros ---------------------------------------------------------------------------------------------

fist_bar_225089 = cast_bar(
    SPELL_FIST_BAR, 'Fist of Ragnaros', FIST_WINDUP_MS, 'Raises a burning fist.',
    f'{_D3}, N4: a Flamewaker\'s 3 s windup; it stands still for it. The registry\'s circle owns the hit (SV 322).',
    icon=_ICON_FIST, visual=GEH_SV_FIST, school=School.FIRE,
)

fist_225090 = resolve_copy(
    SPELL_FIST, 'Fist of Ragnaros', School.FIRE, 'Strikes the ground with a burning fist.',
    f'{_D3}, N4: 20% of the reference row within 8 yd of a Flamewaker. A copy of the resolve spell (Fire).',
    icon=_ICON_FIST,
)

fist_cure_225091 = _hit(
    SPELL_FIST_CURE, 'Fist of Ragnaros', School.FIRE, 'Strikes the ground with a burning fist.',
    f'{_D3}, N4: the same Fist on a melee player at 5 stacks or more.', icon=_ICON_FIST,
)

fist_stun_225092 = _debuff(
    SPELL_FIST_STUN, 'Fist of Ragnaros', AuraType.MOD_STUN, FIST_STUN_MS, 'Stuns the target.', 'Stunned.',
    f'{_D3}, N4: 2 s, on everyone a Fist hits: the price of the melee\'s cure.',
    icon=_ICON_FIST, visual=0, school=School.FIRE, mechanic=_MECHANIC_STUN,
)

# --- N5: Sunder Armor -------------------------------------------------------------------------------------------------

sunder_225093 = _debuff(
    SPELL_SUNDER, 'Sunder Armor', AuraType.MOD_RESISTANCE_PCT, SUNDER_MS, 'Reduces armor by $s1%. Stacks.',
    'Armor reduced.',
    f'{_D3}, N5: a stack every 6 s on whoever holds a Flamewaker, 5 at most: there the tanks trade. Put on by '
    'Gehennas\'s script, one stack a tank however many Flamewakers it holds.',
    icon=_ICON_SUNDER, visual=GEH_SV_MELEE_IMPACTS[0], school=School.NORMAL, amount=SUNDER_ARMOR_PCT,
    misc=_MISC_ARMOR, stacks=SUNDER_MAX_STACKS,
)
