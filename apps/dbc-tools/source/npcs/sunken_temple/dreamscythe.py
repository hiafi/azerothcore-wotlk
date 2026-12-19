"""
Sunken Temple build D1, Dreamscythe (5721) (.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md s3.5 D1,
s3.6, s10; build spec docs/dungeons/sunken-temple-rework.md "Dreamscythe" S:435-597). WP-D1 owns this file: its spells
sit in 223600-223679, its creatures in 302125-302129 (modules/mod-dungeon-bosses src/SunkenTemple/SunkenTempleRework.h);
DreamscytheLogic.h names the same ids at the same offsets (lib/test_sunk_dreamscythe.py pins both sides).

- 5721 Dreamscythe: WP-S0's binding below (boss_binding: the boss script, SmartAI off, the s3.6 normal
  HealthModifier, immunity -325 (stock, kept), INSTANCE_BIND with both assist flags, detection 12): warrior 50 base
  2,215 x 126.411 = 280,001; the stock DamageModifier, level, rank and faction stay. D1 adds nothing to the row. The
  S0 rev moves his spawn 239020 to the ring (kDreamscytheSpot, phase 1, no path, no formation); D1's rev
  (rev_dreamscythe_sunken_temple.sql) drops his own stock SmartAI rows (rule 151) and writes his new lines.
- 302125 Dream Stalker: every look on the floor (the bath's goo, the mist line, the heroic pools): KIT_HELPER,
  invisible, wearing one look until he despawns it. No heroic template (scenery nobody targets).

Spells. Every number a hit carries is a percent of the reference row (the tank row on the tank): the registry's resolve
copies set it per target, the script hits by CastCustomSpell (base point 0, DungeonKit::RefFlatOn). Nothing here
carries a damage number. The kick table (s3.5): none (the two bars are not interruptible; immunity -325 kept). No
dispel, no kill order.

  223600  Acid Breath        the 2 s bar (SV 2619, the stock 12884's breath; DS_BREATH_ALT 94226 if the x1.5 scale
                             enlarges it past the lane)
  223601  Acid Breath        the 7 x 15 yd lane: resolve copy (Nature; tag 1411)
  223602  Acid Breath        the lane lingering: resolve copy (Nature; tag 1412)
  223603  Acid Bath          the bath and the lost floor: resolve copy (Nature; tag 1410)
  223604  Turn Back          the 3 s bar (SV 94210, V's Wing Buffet copy)
  223605  Turn Back          the shared hit by cluster: script hit (Nature)
  223606  Gale               the 6 s channel (a look; the gusts are the script's)
  223607  Gale               a gust: script hit (Nature; Gust of Wind SV 9801 on the target)
  223608  Driven Out         on a cast-out player as it leaves (Blink SV 263)
  223609  Driven Out         his 3% heal: script heal on himself
  223610  Acid Bath          the goo on a bath stalker (SV 90505, the shipped 12 yd goo)
  223611  The Line           the mist on a line stalker (SV 90558, the shipped 6 yd fog)
  223612  Acid Pool          heroic: the goo on a pool stalker (SV 94225, the 3 yd goo)
  223613  Acid Pool          heroic: the pools' ZoneSet: resolve copy (Nature; tag 1417)
  223614  Acid Breath        the pull: he breathes down the hall behind him (SV 2619; look only)
  223615  No Way Back        heroic: one stack a cycle on him (the visual cap of the logged ceiling, 8)
  223616-223679 spare.

Visual ids are WP-V's, imported from ._visuals (DS_*). Slime Pool 66883, Gale 56861, Nightmare Cloud 71939 and the
stock Wing Buffet SV 4961 are WRONG (VISUALS-REPORT) and never wired. Every look is unconfirmed until seen in game.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR0_DO_NOT_LOG,
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
    ATTR3_NOT_A_PROC,
    RESOLVE_RAW,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    TARGET_UNIT_CASTER,
    TYPE_NOT_SPECIFIED,
    aura_text,
    boss_binding,
    boss_emote,
    cast_bar,
    kit_creature,
    kit_helper,
    kit_raw,
    resolve_copy,
    self_visual,
    yell,
)
from ._visuals import (
    DISPLAY_INVISIBLE_STALKER,
    DS_ACID_BATH_STATE,
    DS_ACID_POOL,
    DS_BLINK,
    DS_BREATH,
    DS_GUST,
    DS_MIST_6,
    DS_WING_BUFFET,
)

DREAMSCYTHE = 5721

dreamscythe_5721 = creature_template_columns(DREAMSCYTHE, **boss_binding(DREAMSCYTHE))

_D1 = 'Sunken Temple build WP-D1 (Dreamscythe)'

# --- ids (DreamscytheLogic.h DreamscytheSpells: kSpellSlice.first + n) ------------------------------------------------

SPELL_ACID_BREATH = 223600
SPELL_ACID_BREATH_HIT = 223601
SPELL_ACID_LANE_HIT = 223602
SPELL_ACID_BATH_HIT = 223603
SPELL_TURN_BACK = 223604
SPELL_TURN_BACK_HIT = 223605
SPELL_GALE = 223606
SPELL_GALE_GUST_HIT = 223607
SPELL_DRIVEN_OUT_LOOK = 223608
SPELL_DRIVEN_OUT_HEAL = 223609
SPELL_ACID_BATH_LOOK = 223610
SPELL_MIST_LOOK = 223611
SPELL_ACID_POOL_LOOK = 223612
SPELL_ACID_POOL_HIT = 223613
SPELL_PULL_BREATH = 223614
SPELL_NO_WAY_BACK = 223615
SPELLS_USED = 16

NPC_DREAM_STALKER = 302125
HELPER_LEVEL = 50
FACTION_DREAMSCYTHE = 50            # his stock faction (SELECT 2026-12-19); kit_helper sets 14 on the stalker

# --- numbers (DreamscytheLogic.h Tune; the DT test pins them) ---------------------------------------------------------

BREATH_CAST_MS = 2000               # Tune::kBreathCastMs
TURN_BACK_CAST_MS = 3000            # Tune::kTurnBackCastMs
GALE_CHANNEL_MS = 6000              # Tune::kGaleChannelMs
NO_WAY_BACK_CEILING = 8             # Tune::kNoWayBackCeilingSteps: SPELL_NO_WAY_BACK's stack limit (RB-121)

_SCRIPT_EXACT = f'{_D1}: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn)'
_SCRIPT_HEAL = f'{_D1}: 3% of his maximum health, the base point the script computes (not a potency value)'

# --- engine values (SharedDefines.h) ----------------------------------------------------------------------------------

_ATTR1_IS_CHANNELED = 0x00000004

# Icons of the stock spells each one stands in for (stock Spell.dbc SpellIconID, read 2026-12-19).
_ICON_ACID_BREATH = 636             # Acid Breath 12884
_ICON_WING_FLAP = 174               # Wing Flap 12882 (Turn Back, No Way Back)
_ICON_GUST = 220                    # Gust of Wind 43621 (Gale)
_ICON_BLINK = 1499                  # Blink 1953 (Driven Out)

# --- texts (rule 99: yells type 14, boss emotes type 41; hand SQL in rev_dreamscythe_sunken_temple.sql, rendered by
# _common.creature_text_sql(DREAMSCYTHE, TEXTS, TEXT_COMMENT); DreamscytheLogic.h DreamscytheTexts names the groups).
# His stock groups 0 ("Turn back! Do not wake the dreamer!", now the Turn Back cast) and 1 ("You know not what you
# do! ...", the aggro) are kept as they are (STOCK_TEXT_GROUPS). -----------------------------------------------------

STOCK_TEXT_GROUPS = (0, 1)
TEXT_COMMENT = 'Dreamscythe (Sunken Temple build D1)'
TEXTS = [
    boss_emote(2, '%s draws back his wings. Stand together!'),
    boss_emote(3, '%s beats his wings. Run into the wind!'),
    yell(4, 'Out. Back to the waking world with you.'),
    yell(5, 'No further. The dreamer sleeps on.'),
    yell(6, 'You... will wake him...'),
]


# --- helpers ----------------------------------------------------------------------------------------------------------

def _worn_look(spell_id: int, name: str, visual: int, notes: str, *, icon: int):
    """A look a stalker wears on itself until he despawns it (duration -1, DUMMY aura, no handler). Hidden from the
    log and the aura bar."""
    return spell(
        id=spell_id, name=name, school=School.NATURE, dispel=0, mechanic=0,
        attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _script_hit(spell_id: int, name: str, desc: str, notes: str, *, icon: int, visual: int = 0):
    """A script hit (SCHOOL_DAMAGE, base point 0: the script's CastCustomSpell sets it per target from RefFlatOn) with
    the resolve attribute set: ignores caster modifiers (rule 2), cannot crit, never reflected or redirected."""
    raw = kit_raw(desc, **RESOLVE_RAW)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


# --- the Dream Stalker ------------------------------------------------------------------------------------------------

dream_stalker_302125 = creature_template(
    NPC_DREAM_STALKER, 'Dream Stalker',
    **kit_helper(kit_creature(faction=FACTION_DREAMSCYTHE, type=TYPE_NOT_SPECIFIED), minlevel=HELPER_LEVEL,
                 maxlevel=HELPER_LEVEL, rank=0, unit_class=1),
)
creature_model(NPC_DREAM_STALKER, display_id=DISPLAY_INVISIBLE_STALKER)

# --- Acid Breath ------------------------------------------------------------------------------------------------------

acid_breath_223600 = cast_bar(
    SPELL_ACID_BREATH, 'Acid Breath', BREATH_CAST_MS, 'Breathes acid down half of the hall.',
    f'{_D1}: the bar at 3 s and 10 s of each 30 s cycle, at his victim; the registry lane (223601) registered beside '
    'it owns the hit. SV 2619 (the stock 12884\'s acidliquidbreath, 17.6 x 9.6 yd at x1). Not interruptible.',
    icon=_ICON_ACID_BREATH, visual=DS_BREATH, school=School.NATURE,
)

acid_breath_hit_223601 = resolve_copy(
    SPELL_ACID_BREATH_HIT, 'Acid Breath', School.NATURE, 'Struck by a stream of acid.',
    f'{_D1}: the 7 x 15 yd Line from him down the half of the runway the tank stands in, 2 s warning (tag 1411): 40% '
    '(heroic 50%) of the reference row, the tank row on the tank, and Weakened; each player hit is thrown 8 yd toward '
    'the door and he advances 3 yd a player hit. Copy of the resolve spell (Nature).', icon=_ICON_ACID_BREATH,
)

acid_lane_hit_223602 = resolve_copy(
    SPELL_ACID_LANE_HIT, 'Acid Breath', School.NATURE, 'Standing in acid.',
    f'{_D1}: the lane lingers 6 s after the breath (tag 1412): 5% (heroic 25%) of the reference row a second, the '
    'tank row on the tank. No Weakened (lingering). Copy of the resolve spell (Nature).', icon=_ICON_ACID_BREATH,
)

acid_bath_hit_223603 = resolve_copy(
    SPELL_ACID_BATH_HIT, 'Acid Bath', School.NATURE, 'Standing in acid.',
    f'{_D1}: the bath he breathes down the hall behind him at the pull (30 yd deep, full width) and the floor he '
    'leaves with each advance (tag 1410): 25% (heroic 50%) of the reference row a second, the tank row on the tank, '
    'for the fight. No Weakened (a wall). Copy of the resolve spell (Nature).', icon=_ICON_ACID_BREATH,
)

pull_breath_223614 = self_visual(
    SPELL_PULL_BREATH, 'Acid Breath', DS_BREATH,
    f'{_D1}: on the pull he turns and breathes down the hall behind him (the Acid Bath\'s tell). SV 2619. Visual '
    'only.', icon=_ICON_ACID_BREATH, school=School.NATURE,
)

# --- Turn Back --------------------------------------------------------------------------------------------------------

turn_back_223604 = cast_bar(
    SPELL_TURN_BACK, 'Turn Back', TURN_BACK_CAST_MS, 'Throws everyone toward the door. Those who stand together '
    'share the blow.',
    f'{_D1}: the bar at 15 s of each cycle (lands at 18), with the stock yell (group 0) and an emote (group 2); a 5 '
    'yd Stack on the tank (tag 1413). SV 94210 (V\'s Wing Buffet copy; the stock SV 4961 is WRONG). Not '
    'interruptible.', icon=_ICON_WING_FLAP, visual=DS_WING_BUFFET, school=School.NATURE,
)

turn_back_hit_223605 = _script_hit(
    SPELL_TURN_BACK_HIT, 'Turn Back', 'Struck by a blast of wind.',
    f'{_D1}: Turn Back\'s landing on every player in the fight, by the members within 5 yd of it (itself included, '
    'before anyone moves): five or more 15%, four 20%, three 25%, two 35%, alone 50% (heroic 75%) of the reference '
    'row, the tank row on the tank; thrown 2, 4, 7, 11 or 15 yd toward the door. A shared hit: no Weakened.',
    icon=_ICON_WING_FLAP,
)

# --- Gale -------------------------------------------------------------------------------------------------------------

gale_223606 = spell(
    id=SPELL_GALE, name='Gale', school=School.NATURE, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=GALE_CHANNEL_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_GUST,
    notes=f'{_D1}: the 6 s channel at 23 s of each cycle, with an emote (group 3) and a 10 yd Stack on him (tag '
          '1415); the four gusts (223607) are the script\'s, 1.5 s apart. A look: no effect of its own. Not '
          'interruptible.',
    raw_overrides=kit_raw('Beats his wings, driving everyone back.', instant=True, InterruptFlags=0,
                          ChannelInterruptFlags=0, PreventionType=0,
                          AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

gale_gust_hit_223607 = _script_hit(
    SPELL_GALE_GUST_HIT, 'Gale', 'Struck by a gust of wind.',
    f'{_D1}: each of the Gale\'s four gusts on every player in the fight: 3% of the reference row (the tank row on '
    'the tank) and a 5 yd throw toward the door. Gust of Wind SV 9801 (Cyclone_State at the target\'s feet; Gale '
    '56861 is WRONG).', icon=_ICON_GUST, visual=DS_GUST,
)

# --- Driven Out -------------------------------------------------------------------------------------------------------

driven_out_look_223608 = self_visual(
    SPELL_DRIVEN_OUT_LOOK, 'Driven Out', DS_BLINK,
    f'{_D1}: a player one of his throws lands past the mist line casts it on itself as it is moved to the top of '
    'the stair it came up (tag 1418). Blink SV 263. Visual only.', icon=_ICON_BLINK, school=School.NATURE,
)

driven_out_heal_223609 = spell(
    id=SPELL_DRIVEN_OUT_HEAL, name='Driven Out', school=School.NATURE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL, base_points=0, die_sides=0, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded=_SCRIPT_HEAL)],
    spell_icon_id=_ICON_BLINK,
    notes=f'{_D1}: his heal at each cast out: 3% of his maximum health (the script\'s base point), 5 a fight (15%); '
          'heroic no design cap (a logged technical ceiling of 30).',
    raw_overrides=kit_raw('Heals the caster.', instant=True, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_CANT_CRIT, AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS | ATTR3_NOT_A_PROC,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- the looks on the floor -------------------------------------------------------------------------------------------

acid_bath_look_223610 = _worn_look(
    SPELL_ACID_BATH_LOOK, 'Acid Bath', DS_ACID_BATH_STATE,
    f'{_D1}: the goo on a bath stalker (302125), one every 10 yd along the bath and the lost floor. SV 90505 (the '
    'shipped 12 yd goo; Slime Pool 66883 is WRONG).', icon=_ICON_ACID_BREATH,
)

mist_look_223611 = _worn_look(
    SPELL_MIST_LOOK, 'The Line', DS_MIST_6,
    f'{_D1}: the mist line 41 yd in front of him, three stalkers across the hall (4.5 yd apart). SV 90558 (the '
    'shipped 6 yd fog; Nightmare Cloud 71939 is WRONG).', icon=_ICON_GUST,
)

acid_pool_look_223612 = _worn_look(
    SPELL_ACID_POOL_LOOK, 'Acid Pool', DS_ACID_POOL,
    f'{_D1}: heroic: the goo on a pool stalker, one a pool. SV 94225 (the 3 yd acid goo).', icon=_ICON_ACID_BREATH,
)

acid_pool_hit_223613 = resolve_copy(
    SPELL_ACID_POOL_HIT, 'Acid Pool', School.NATURE, 'Standing in acid.',
    f'{_D1}: heroic: with each breath a 3 yd circle 10 yd behind the player farthest from him, for the fight: one '
    'ZoneSet (tag 1417), 25% of the reference row a second (the tank row on the tank). No Weakened (lingering). Copy '
    'of the resolve spell (Nature).', icon=_ICON_ACID_BREATH,
)

# --- No Way Back (heroic) ---------------------------------------------------------------------------------------------

no_way_back_223615 = spell(
    id=SPELL_NO_WAY_BACK, name='No Way Back', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_WING_FLAP,
    notes=f'{_D1}: heroic: one stack on him at each new 30 s cycle; the script throws x1.5 a cycle (no design cap). '
          'The stack limit (8, CumulativeAura) is the visual cap of the logged technical ceiling (RB-121); removed '
          'on his reset, evade or death. A DUMMY: no effect of its own.',
    raw_overrides=kit_raw('His wind grows stronger.', aura_text('His wind grows stronger.'), instant=True,
                          CumulativeAura=NO_WAY_BACK_CEILING, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)
