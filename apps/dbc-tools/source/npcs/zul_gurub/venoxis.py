"""
Zul'Gurub build WP-D2: High Priest Venoxis (14507), Serenity and Venom (.agents/plans/zul-gurub-build/
zul-gurub-build.HANDOFF.md s3.7.2, s3.5 rules 1-40, s7 #23 B, #28 A, Df-13, Df-30; build spec
docs/dungeons/zul-gurub-rework.md "## High Priest Venoxis", VX1-VX14). WP-D2 owns this file: its spells are
kSpellsVenoxis 215500-215569 of modules/mod-dungeon-bosses src/ZulGurub/ZulGurubRework.h (VenoxisLogic.h names the same
ids at the same offsets and holds every number; lib/test_zul_gurub_venoxis.py pins both sides), its creatures
301410-301412 (D2H takes 301415-301419). His texts, the four stock cobra spawns' removal (Df-30) and the bite's
ScriptName are the D2 rev (data/sql/updates/pending_db_world/rev_venoxis_zul_gurub.sql).

- 14507 High Priest Venoxis: bound here to boss_venoxis_rework, SmartAI off (S0's boss_columns). Health comes from the
  raid frame (per player x the held count), so HealthModifier stays stock; immunities stay stock (Df-12).
- 301410 Razzashi Cobra: 1 per 5 players at the pull (Df-30; 60,000 flat, set by script), the stock cobra's level,
  rank, model and melee (DamageModifier 9.4); bites for a stack of Venom (npc_zg_venoxis_add).
- 301411 Parasitic Serpent: 1 per 5 every 30 s as the snake (15,000 flat), the stock model; the same bite.
- 301412 a cloud's or holy ground's stalker: a passive helper on the invisible stalker skin wearing a look.

Spells. His percent hits are the kit's generic spells (spell_dungeon_refflat_damage / _periodic: the percent in
hundredths in the effect's value, the heroic one in EffectMiscValueB), registry hits are copies of the
mod-boss-mechanics resolve spell; every damage spell ignores the caster's modifiers and cannot be redirected or
reflected (rule 2). Kept stock spells the spec rescales are copies here (rule 22, Df-13): Holy Nova, Holy Fire, Renew,
the transform, Venom Spit, Poison Cloud. Thrash 3391 is used as it is. Nothing of his is kickable: the Nova's bar has
InterruptFlags 0 and is cast with the flag that skips the school lockout.

  215500  Venom               VX1 the stacking Poison: 2% every 3 s a stack, never fades, poison removal takes 2
  215501  Venom Spit          VX2 20% Nature + 3 Venom (the snake: 1)
  215502  Holy Nova           VX3 the 3 s bar (SV 3643)
  215503  Holy Nova           VX3 25% (heroic 40%) Holy to everyone within 12 yd
  215504  Holy Nova           VX3 his heal by the share inside (and the adds' inside): a custom value
  215505  Holy Fire           VX5 the 6.5 s glow over the target's head (SV 3239)
  215506  Holy Fire           VX5 the landing: resolve copy, Holy (SV 3400)
  215507  Poison Cloud        VX4 the cloud set's tick: resolve copy, Nature
  215508  Poison Cloud        VX4 the fog on a cloud's stalker (SV 90558, look only)
  215509  Renew               3% of his health over 15 s, Magic (purge)
  215510  Venoxis Transform   VX6 the snake (stock 23849's transform without its +75% damage)
  215511  Poison Nova         VX7 the look on him (SV 12084)
  215512  Poison Nova         VX7 10% Nature to everyone fighting (+1 Venom by script)
  215513  Caustic Fire        VX8 8% Nature a second for 8 s, no dispel; a pool at its end (SV 4199)
  215514  Consecrated Ground  VX9 20% Holy a second (heroic)
  215515  Consecrated Ground  VX9 the 6 yd holy ground on a stalker (SV 90511, look only)
  215516  Consecrated Ground  VX9 the 8 yd rung (SV 90512; ground of 7 yd or wider, D2H's grown pools)
  215517  Venom Spill         VX10 the burst where a player died (heroic; SV 7204, look only)
  215518  Lost to Hethiss     VX14 the hard enrage: +300% damage done
  215519  Venomous Bite       the adds' bite (a stack of Venom by script)
  215520-215569 spare.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR0_NO_ACTIVE_DEFENSE,
    ATTR2_CANT_CRIT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ATTR3_NOT_A_PROC,
    self_visual,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR3_ALWAYS_HIT,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    KIT_CREATURE,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    boss_columns,
    cast_bar,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    DISPLAY_COBRA,
    DISPLAY_PARASITIC_SERPENT,
    VX_CAUSTIC,
    VX_CLOUD,
    VX_CONSECRATED,
    VX_CONSECRATED_ALT,
    VX_FIRE,
    VX_FIRE_MARK,
    VX_MOLT,
    VX_NOVA,
    VX_POISON_NOVA,
    VX_SPILL,
    VX_VENOM_STATE,
)

_D2 = "Zul'Gurub WP-D2 (Venoxis)"

# --- ids (VenoxisLogic.h Spells and Creatures: the same names at the same offsets; the test pins them) ----------------

SPELL_VENOM = 215500
SPELL_VENOM_SPIT = 215501
SPELL_HOLY_NOVA_BAR = 215502
SPELL_HOLY_NOVA_HIT = 215503
SPELL_HOLY_NOVA_HEAL = 215504
SPELL_HOLY_FIRE_MARK = 215505
SPELL_HOLY_FIRE_HIT = 215506
SPELL_POISON_CLOUD_TICK = 215507
SPELL_POISON_CLOUD_LOOK = 215508
SPELL_RENEW = 215509
SPELL_SNAKE_FORM = 215510
SPELL_POISON_NOVA = 215511
SPELL_POISON_NOVA_HIT = 215512
SPELL_CAUSTIC_FIRE = 215513
SPELL_CONSECRATED_HIT = 215514
SPELL_CONSECRATED_LOOK = 215515
SPELL_CONSECRATED_LOOK_8 = 215516
SPELL_VENOM_SPILL = 215517
SPELL_HARD_ENRAGE = 215518
SPELL_VENOM_BITE = 215519

VENOXIS = 14507
NPC_COBRA = 301410
NPC_SERPENT = 301411
NPC_GROUND = 301412
SCRIPT_ADD = 'npc_zg_venoxis_add'

# --- numbers (VenoxisLogic.h Tune: the test pins each pair) -----------------------------------------------------------

VENOM_TICK_HUNDREDTHS = 200         # 2% a stack every 3 s
VENOM_TICK_MS = 3000
VENOM_MAX_STACKS = 255              # rule 31: the client's stack counter
SPIT_HUNDREDTHS = 2000              # 20%
NOVA_CAST_MS = 3000
NOVA_HUNDREDTHS = 2500              # 25%
NOVA_HEROIC_HUNDREDTHS = 4000       # 40%
FIRE_MARK_MS = 6500                 # the 5 s mark and the 1.5 s to the landing
POISON_NOVA_HUNDREDTHS = 1000       # 10%
CAUSTIC_TICK_HUNDREDTHS = 800       # 8% a second
CAUSTIC_MS = 8000
CONSECRATED_HUNDREDTHS = 2000       # 20% a second
RENEW_MS = 15000
RENEW_TICK_MS = 3000
ENRAGE_PCT = 300
COBRA_DAMAGE_MODIFIER = 9.4         # the stock cobra 11373's
SERPENT_DAMAGE_MODIFIER = 2.0       # STAGE-D2 designer question 3 (stock 14884 is a level 1 critter)

# --- engine values (SharedDefines.h, SpellAuraDefines.h) --------------------------------------------------------------

_DISPEL_MAGIC = 1
_DISPEL_POISON = 4
_TARGET_UNIT_TARGET_ENEMY = 6
_DEFENSE_MAGIC = 1
_DEFENSE_MELEE = 2
_SCHOOL_MASK_ALL = 127
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # leaving Zul'Gurub drops it
_STOCK_SNAKE_CREATURE = 14877               # stock 23849's transform target (CDI 15102, Slith x2)
_STOCK_THRASH = 3391                        # kept as it is (rule 22)
_FLAGS_EXTRA_NO_XP = 0x40
_TYPE_BEAST = 1
_TYPE_NOT_SPECIFIED = 10
# The invisible stalker skin (CDI 11686; World Bosses' DISPLAY_RIFT_STALKER). Shared-file request: a Zul'Gurub
# _visuals constant.
_DISPLAY_INVISIBLE_STALKER = 11686

_ICON_VENOM_SPIT = 68               # Venom Spit 23862
_ICON_POISON_CLOUD = 40             # Poison Cloud 23861
_ICON_HOLY_NOVA = 70                # Holy Nova 23858
_ICON_HOLY_FIRE = 156               # Holy Fire 23860
_ICON_RENEW = 321                   # Renew 23895
_ICON_TRANSFORM = 149               # Venoxis Transform 23849
_ICON_FRENZY = 95                   # Frenzy 8269

_SCRIPT_EXCLUDED = ('Zul\'Gurub WP-D2: a percent of the reference row (hundredths in the value, the heroic one in '
                    'EffectMiscValueB) through the kit\'s spell_dungeon_refflat_damage / _periodic')
_HEAL_EXCLUDED = 'Zul\'Gurub WP-D2: a custom value the boss script sets (his heal by the share inside)'
_RENEW_EXCLUDED = 'Zul\'Gurub WP-D2: spell_zg_venoxis_renew sets each tick from his maximum health (3% over 15 s)'
_DONE_EXCLUDED = 'Zul\'Gurub WP-D2: the hard enrage is a flat +300% damage done, not a damage value'
_REFFLAT_DAMAGE = 'spell_dungeon_refflat_damage'
_REFFLAT_PERIODIC = 'spell_dungeon_refflat_periodic'

# --- the creatures ----------------------------------------------------------------------------------------------------

venoxis_14507 = creature_template_columns(VENOXIS, **boss_columns('boss_venoxis_rework'))

cobra_301410 = creature_template(
    NPC_COBRA, 'Razzashi Cobra',
    **{**KIT_CREATURE, 'type': _TYPE_BEAST, 'minlevel': 60, 'maxlevel': 60, 'rank': 1, 'unit_class': 1,
       'HealthModifier': 5.0, 'DamageModifier': COBRA_DAMAGE_MODIFIER, 'detection_range': 0.0,
       'flags_extra': _FLAGS_EXTRA_NO_XP, 'ScriptName': SCRIPT_ADD},
)
creature_model(NPC_COBRA, display_id=DISPLAY_COBRA)

serpent_301411 = creature_template(
    NPC_SERPENT, 'Parasitic Serpent',
    **{**KIT_CREATURE, 'type': _TYPE_BEAST, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1,
       'HealthModifier': 1.0, 'DamageModifier': SERPENT_DAMAGE_MODIFIER, 'detection_range': 0.0,
       'flags_extra': _FLAGS_EXTRA_NO_XP, 'ScriptName': SCRIPT_ADD},
)
creature_model(NPC_SERPENT, display_id=DISPLAY_PARASITIC_SERPENT)

ground_301412 = creature_template(
    NPC_GROUND, 'Poison Cloud',
    **{**KIT_HELPER, 'type': _TYPE_NOT_SPECIFIED, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1},
)
creature_model(NPC_GROUND, display_id=_DISPLAY_INVISIBLE_STALKER)


# --- builders ---------------------------------------------------------------------------------------------------------

def _raw(desc: str, aura_desc: str = '', **more) -> dict:
    """His spells' common columns (rule 2): ignores caster modifiers, not redirected or reflected, no threat, cannot
    crit, ignores line of sight, instant, no cast log."""
    columns = dict(AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION | ATTR1_NO_THREAT,
                   AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT,
                   AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_IGNORE_CASTER_MODIFIERS,
                   AttributesEx4=ATTR4_NO_CAST_LOG, DefenseType=_DEFENSE_MAGIC)
    columns.update(more)
    return kit_raw(desc, aura_desc, instant=True, **columns)


def _hit(spell_id: int, name: str, school: School, hundredths: int, desc: str, notes: str, *, icon: int,
         visual: int = 0, heroic_hundredths: int = 0):
    """A percent hit of his on one enemy (SCHOOL_DAMAGE), set at launch by spell_dungeon_refflat_damage (the tank row
    on the tank)."""
    more = {'SpellVisualID_1': visual} if visual else {}
    if heroic_hundredths:
        more['EffectMiscValueB_1'] = heroic_hundredths
    s = spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, attributes=ATTR0_NO_ACTIVE_DEFENSE,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=hundredths - 1, die_sides=1,
                        implicit_target_a=_TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXCLUDED)],
        spell_icon_id=icon, notes=notes, raw_overrides=_raw(desc, AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_ALWAYS_HIT
                                                            | ATTR3_IGNORE_CASTER_MODIFIERS, **more),
    )
    scripted_by(s, _REFFLAT_DAMAGE)
    return s


def _look(spell_id: int, name: str, visual: int, notes: str, *, icon: int):
    """A look a stalker wears on itself (a State visual), forever, until it despawns. No dispel, positive."""
    return spell(
        id=spell_id, name=name, school=School.NATURE, dispel=0, mechanic=0,
        attributes=ATTR0_NO_IMMUNITIES | ATTR0_DO_NOT_DISPLAY, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


# --- VX1 Venom --------------------------------------------------------------------------------------------------------

venom_215500 = spell(
    id=SPELL_VENOM, name='Venom', school=School.NATURE, dispel=_DISPEL_POISON, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE,
                    base_points=VENOM_TICK_HUNDREDTHS - 1, die_sides=1, amplitude=VENOM_TICK_MS,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_SCRIPT_EXCLUDED)],
    spell_icon_id=_ICON_VENOM_SPIT,
    notes=f'{_D2}, VX1: the core. Every stack is his (Unit::AddAura from the boss, one aura a player: the cobras\', '
          'serpents\' and clouds\' stacks are added by the boss script). Each stack deals 2% of the reference row '
          'every 3 s (200 hundredths, the same on heroic; the tank row on the tank) through '
          'spell_dungeon_refflat_periodic; never fades (duration -1, up to 255 stacks). Poison: a cure takes off 2 '
          'stacks (spell_zg_venoxis_venom sets the dispel\'s count; the reward); the Holy Nova takes them all. On '
          'heroic a death spills the stacks to everyone within 10 yd (the same script, VX10). Ignores caster '
          'modifiers. Venom Spit 23862\'s SV 809 (the green chest state). Leaving the instance drops it.',
    raw_overrides=_raw('Venom courses through you.', 'Taking $o1 Nature damage every 3 sec a stack. Does not fade.',
                       CumulativeAura=VENOM_MAX_STACKS, SpellVisualID_1=VX_VENOM_STATE,
                       AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
scripted_by(venom_215500, _REFFLAT_PERIODIC, 'spell_zg_venoxis_venom')

# --- VX2 Venom Spit ---------------------------------------------------------------------------------------------------

venom_spit_215501 = _hit(
    SPELL_VENOM_SPIT, 'Venom Spit', School.NATURE, SPIT_HUNDREDTHS, 'Spits venom at an enemy.',
    f'{_D2}, VX2: every 10 s on 2 per 5 players (any player, the tank too): 20% of the reference row and, on the hit '
    '(the boss\'s SpellHitTarget), 3 stacks of Venom; as the snake 1 (ruling 52). A copy of Venom Spit 23862 (its '
    'SV 809 and icon; the stock damage over time is the Venom stacks now).',
    icon=_ICON_VENOM_SPIT, visual=VX_VENOM_STATE,
)

# --- VX3 Holy Nova ----------------------------------------------------------------------------------------------------

holy_nova_bar_215502 = cast_bar(
    SPELL_HOLY_NOVA_BAR, 'Holy Nova', NOVA_CAST_MS, 'Venoxis gathers the Light around him.',
    f'{_D2}, VX3: to 30%, every 30 s, the 3 s bar with the raid emote (group 4). Not interruptible (InterruptFlags 0, '
    'cast with the flag that skips the school lockout). At its end everyone within 12 yd takes 215503 and loses every '
    'Venom stack, and he heals 215504. Bots: a Stack on him for 4 or more Venom, a Zone for the rest (tags 232, 246). '
    'Holy Nova 23858\'s SV 3643.',
    icon=_ICON_HOLY_NOVA, visual=VX_NOVA, school=School.HOLY,
)

holy_nova_hit_215503 = _hit(
    SPELL_HOLY_NOVA_HIT, 'Holy Nova', School.HOLY, NOVA_HUNDREDTHS, 'The Light burns everyone near Venoxis.',
    f'{_D2}, VX3: everyone within 12 yd of him at the bar\'s end, the tank included: 25% (heroic 40%: '
    'EffectMiscValueB 4000) of the reference row, Holy; the boss script then clears their Venom.',
    icon=_ICON_HOLY_NOVA, heroic_hundredths=NOVA_HEROIC_HUNDREDTHS,
)

holy_nova_heal_215504 = spell(
    id=SPELL_HOLY_NOVA_HEAL, name='Holy Nova', school=School.HOLY, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL, base_points=0, die_sides=1, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_HEAL_EXCLUDED)],
    spell_icon_id=_ICON_HOLY_NOVA,
    notes=f'{_D2}, VX3: his heal at the bar\'s end, 5% (heroic 15%) of his maximum health times the share of the raid '
          'inside (inside / the held count): everyone in is 5%, a quarter of the raid 1.25%; and each cobra or '
          'serpent inside heals 5% (heroic 15%) of its own (STAGE-D2 designer question 2). The value is the '
          'script\'s (CastCustomSpell). D2H\'s Blessing heals through it too (HealByShare).',
    raw_overrides=kit_raw(instant=True, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_IGNORE_CASTER_MODIFIERS,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- VX5 Holy Fire ----------------------------------------------------------------------------------------------------

holy_fire_mark_215505 = spell(
    id=SPELL_HOLY_FIRE_MARK, name='Holy Fire', school=School.HOLY, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=FIRE_MARK_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_HOLY_FIRE,
    notes=f'{_D2}, VX5: the heads up (ruling 41): the glow over the target\'s head for the 5 s mark and the 1.5 s to '
          'the landing, with the raid emote (group 5) and the 8 yd circle that follows them (a registry Zone '
          'anchored on them, tag 234) until it locks to a point (BM decision 7: a point hits its carrier too). No '
          'dispel. SV 3239 (the red reticle over the head).',
    raw_overrides=kit_raw('Holy Fire will fall where you stand.',
                          'Holy Fire falls where you stand. Carry it onto the poison clouds, then step out.',
                          instant=True, SpellVisualID_1=VX_FIRE_MARK, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

holy_fire_hit_215506 = resolve_copy(
    SPELL_HOLY_FIRE_HIT, 'Holy Fire', School.HOLY, 'Holy Fire falls from above.',
    f'{_D2}, VX5: the landing, 8 yd round the locked point (a registry Circle, tag 234): 50% of the reference row, '
    'the tank row on the tank, the carrier too; every Poison Cloud it touches burns away (the script). A copy of the '
    'resolve spell (Holy), Holy Fire 23860\'s SV 3400.',
    icon=_ICON_HOLY_FIRE, visual=VX_FIRE,
)

# --- VX4 Poison Cloud -------------------------------------------------------------------------------------------------

poison_cloud_tick_215507 = resolve_copy(
    SPELL_POISON_CLOUD_TICK, 'Poison Cloud', School.NATURE, 'The poison cloud burns.',
    f'{_D2}, VX4 / VX8 / VX10: one registry ZoneSet holds every cloud and pool (tag 233, purple rings): each second '
    '10% of the reference row (the tank row on the tank) to everyone inside, and the boss script adds a stack of '
    'Venom to each player hit. A copy of the resolve spell (Nature).',
    icon=_ICON_POISON_CLOUD,
)

poison_cloud_look_215508 = _look(
    SPELL_POISON_CLOUD_LOOK, 'Poison Cloud', VX_CLOUD,
    f'{_D2}, VX4: the fog a cloud\'s stalker (301412) wears from the cloud\'s landing until it burns or the fight '
    'ends: the shipped 6 yd green fog State SV 90558 (VR: the stock Poison Cloud\'s PersistentAreaKit draws only for '
    'a dynamic object). Look only.',
    icon=_ICON_POISON_CLOUD,
)

# --- Renew ------------------------------------------------------------------------------------------------------------

renew_215509 = spell(
    id=SPELL_RENEW, name='Renew', school=School.HOLY, dispel=_DISPEL_MAGIC, mechanic=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=RENEW_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_HEAL, base_points=0, die_sides=1,
                    amplitude=RENEW_TICK_MS, implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_RENEW_EXCLUDED)],
    spell_icon_id=_ICON_RENEW,
    notes=f'{_D2}: Renew (stock kit, "a purge reward"): to 30%, every 30 s from 20 s, 3% of his maximum health over '
          '15 s (5 ticks of 0.6%, spell_zg_venoxis_renew). Magic: Purge and dispels take it (the bots\' purge '
          'entry). A copy of Renew 23895 (its icon; no visual constant yet: STAGE-D2 shared-file request).',
    raw_overrides=kit_raw('Heals Venoxis over time.', 'Heals $o1 over $d.', instant=True,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)
scripted_by(renew_215509, 'spell_zg_venoxis_renew')

# --- VX6 the snake ----------------------------------------------------------------------------------------------------

snake_form_215510 = spell(
    id=SPELL_SNAKE_FORM, name='Venoxis Transform', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.TRANSFORM, misc_value=_STOCK_SNAKE_CREATURE,
                    base_points=0, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_TRANSFORM,
    notes=f'{_D2}, VX6: at 30% with "Let the coils of hate unfurl!" (group 6): stock 23849\'s transform (creature '
          '14877, CDI 15102, Slith x2) and SV 7059, without its +75% damage done (no hidden tuning passive; the '
          'snake\'s enrage is its kit, ruling 45). No threat wipe (ruling 16). No dispel. Taken off at the kill (he '
          'dies as the man) and at an evade.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=VX_MOLT, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- VX7 Poison Nova --------------------------------------------------------------------------------------------------

poison_nova_215511 = self_visual(
    SPELL_POISON_NOVA, 'Poison Nova', VX_POISON_NOVA,
    f'{_D2}, VX7: the look on him each Poison Nova (S 55081\'s green fel nova, SV 12084). Look only.',
    icon=_ICON_POISON_CLOUD, school=School.NATURE,
)

poison_nova_hit_215512 = _hit(
    SPELL_POISON_NOVA_HIT, 'Poison Nova', School.NATURE, POISON_NOVA_HUNDREDTHS, 'Poison washes over the room.',
    f'{_D2}, VX7: every 15 s (heroic 10) from the change: 10% of the reference row to everyone fighting him (the tank '
    'too) and a stack of Venom each (the script). Nothing cleanses it now but poison removal: the soft enrage.',
    icon=_ICON_POISON_CLOUD,
)

# --- VX8 Caustic Fire -------------------------------------------------------------------------------------------------

caustic_fire_215513 = spell(
    id=SPELL_CAUSTIC_FIRE, name='Caustic Fire', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=CAUSTIC_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE,
                    base_points=CAUSTIC_TICK_HUNDREDTHS - 1, die_sides=1, amplitude=1000,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_SCRIPT_EXCLUDED)],
    spell_icon_id=_ICON_VENOM_SPIT,
    notes=f'{_D2}, VX8: every 20 s from the change on 1 player (heroic 1 per 10), no telegraph (ruling 44: the damage '
          'is the warning): 8% of the reference row a second for 8 s through spell_dungeon_refflat_periodic, healed '
          'through, no dispel type. When it runs out (or the carrier dies with it) a pool drops where they stand: a '
          'Poison Cloud that never fades (spell_zg_venoxis_caustic_fire tells the boss). Bots: a registry RunOut to '
          'the shelf\'s edge or onto a pool already there (tag 237). SV 4199 (a corrosive spit, green burn state).',
    raw_overrides=_raw('Caustic poison eats at you. When it ends, a pool of poison drops where you stand.',
                       'Taking $o1 Nature damage over $d. A pool of poison drops where you stand when it ends.',
                       SpellVisualID_1=VX_CAUSTIC, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
scripted_by(caustic_fire_215513, _REFFLAT_PERIODIC, 'spell_zg_venoxis_caustic_fire')

# --- VX9 Consecrated ground (heroic) ----------------------------------------------------------------------------------

consecrated_hit_215514 = _hit(
    SPELL_CONSECRATED_HIT, 'Consecrated Ground', School.HOLY, CONSECRATED_HUNDREDTHS, 'The holy ground burns.',
    f'{_D2}, VX9 (heroic): where a Holy Fire burned a cloud the floor stays lit for 10 s; standing on it, each second '
    '20% of the reference row and a stack of Venom off (the boss script\'s beat, one hit a second however many '
    'grounds overlap). Opt-in: the bots keep off it (a registry ZoneSet hazard, tag 238, orange).',
    icon=_ICON_HOLY_FIRE,
)

consecrated_look_215515 = _look(
    SPELL_CONSECRATED_LOOK, 'Consecrated Ground', VX_CONSECRATED_ALT,
    f'{_D2}, VX9: the 6 yd holy ground (the shipped Stratholme holyzone State SV 90511) a stalker wears for 10 s. '
    'Look only.',
    icon=_ICON_HOLY_FIRE,
)

consecrated_look_8_215516 = _look(
    SPELL_CONSECRATED_LOOK_8, 'Consecrated Ground', VX_CONSECRATED,
    f'{_D2}, VX9: the 8 yd rung (SV 90512) for holy ground 7 yd or wider (D2H\'s grown clouds). Look only.',
    icon=_ICON_HOLY_FIRE,
)

# --- VX10 Venom spills (heroic) ---------------------------------------------------------------------------------------

venom_spill_215517 = self_visual(
    SPELL_VENOM_SPILL, 'Venom Spill', VX_SPILL,
    f'{_D2}, VX10 (heroic): the burst a new cloud\'s stalker casts where a player died (SV 7204); the dead player\'s '
    'stacks jump to everyone within 10 yd (spell_zg_venoxis_venom). Look only.',
    icon=_ICON_VENOM_SPIT, school=School.NATURE,
)

# --- VX14 the hard enrage ---------------------------------------------------------------------------------------------

hard_enrage_215518 = spell(
    id=SPELL_HARD_ENRAGE, name='Lost to Hethiss', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE,
                    base_points=ENRAGE_PCT - 1, die_sides=1, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_DONE_EXCLUDED)],
    spell_icon_id=_ICON_FRENZY,
    notes=f'{_D2}, VX14: the hard enrage at 6:30 (ruling 47; D2H\'s hook moves it to 8:30): +300% damage done, with '
          'the raid emote (group 8). His percent hits ignore caster modifiers, so it doubles as a melee enrage on the '
          'tank. No dispel type (Purge cannot take it).',
    raw_overrides=kit_raw('Venoxis is lost to Hethiss.', 'Damage done increased by $s1%.', instant=True,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- the adds' bite ---------------------------------------------------------------------------------------------------

venom_bite_215519 = spell(
    id=SPELL_VENOM_BITE, name='Venomous Bite', school=School.NATURE, dispel=0, mechanic=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=5.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_VENOM_SPIT,
    notes=f'{_D2}: a Razzashi Cobra\'s or a Parasitic Serpent\'s bite on its victim, 8 s after it engages and every '
          '15 s (the stock cobra Poison 24097\'s clock): a stack of Venom on a hit (npc_zg_venoxis_add tells the '
          'boss). No damage of its own (the add\'s melee is the damage); a melee attack: it can miss, be dodged or '
          'parried.',
    raw_overrides=kit_raw('Bites an enemy, adding a stack of Venom.', instant=True, DefenseType=_DEFENSE_MELEE,
                          AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# Kept as it is (rule 22: the spec keeps Thrash unchanged).
STOCK_THRASH = _STOCK_THRASH
