"""
Zul'Gurub build WP-D10: Hakkar the Soulflayer (14834), The Blood God Drinks (.agents/plans/zul-gurub-build/
zul-gurub-build.HANDOFF.md s3.7.10, s3.5 rules 1-40, s7 #22 A, Df-7, Df-12, Df-13, Df-28; build spec
docs/dungeons/zul-gurub-rework.md "## Hakkar", HK1-HK8). WP-D10 owns this file: its spells are kSpellsHakkar
216190-216259 of modules/mod-dungeon-bosses src/ZulGurub/ZulGurubRework.h (HakkarLogic.h names the same ids at the same
offsets and holds every number; lib/test_zul_gurub_hakkar.py pins both sides), its creatures 301491-301492 (D10H takes
301493-301509). His texts are the D10 rev (data/sql/updates/pending_db_world/rev_hakkar_zul_gurub.sql).

- 14834 Hakkar: bound to boss_hakkar_rework once BIND_WAVE_2 flips (wave 2; W2-SETUP), SmartAI off (S0's
  boss_columns), and with it Df-12: the immunity set -273, which is -274 without the taunt bits (the same mechanics;
  -274 adds NO_TAUNT, effect 114 and aura 11; live SELECT 2026-12-03, the Edge's IMMUNITY_TAUNTABLE), so the two tanks
  trade him (ruling 132). Health comes from the raid frame (per player x the held count).
- 301491 Son of Hakkar (HK2): the stock Son 11357's level, rank, class, model and swing (DamageModifier 7.15, armor
  1.65), summoned by the script at the deck's edge 2 (heroic 3) a cycle; health set by script (4,500 / 5,000 a player
  x the held count); no loot, no XP (the stock Sons below stay trash with their own rows).
- 301492 a pool's disc: a passive helper on the shipped nature disc (the script scales it to the pool, r / 4.8; a
  spoiled pool turns to the Ascension void disc).

Spells. His percent hits on players are the kit's generic spells (spell_dungeon_refflat_damage / _periodic: the percent
in hundredths in the effect's value, the tank row on a tank); the cup and the heals are custom values the script sets
(a share of his own health); every damage spell ignores the caster's modifiers and cannot be redirected or reflected
(rule 2). Kept stock spells the spec rescales are copies here (rule 22, Df-13): Blood Siphon 24324 and its two halves
24322 / 24323, Poisonous Blood 24321 (Df-28: WP-PB adds 216195 to mod-playerbots' Zul'Gurub multiplier), Corrupted
Blood 24328. Nothing of his is kickable.

  216190  Blood Siphon          HK1 3% Shadow a second to each player drunk from (the tank row on the tank)
  216191  Blood Siphon          HK1 a poisoned share: the player casts it at him (a custom value; 24323's SV 7269)
  216192  Blood Siphon          HK1 a clean share: the player's beam to him (look; 24322's SV 7270)
  216193  Blood Siphon          HK1 his heal from the clean shares (a custom value; heroic three times)
  216194  Blood Siphon          HK1 the drink's look on him (24324's SV 7271), taken off at its end
  216195  Poisonous Blood       HK3 1% Nature a second for 15 s, Poison (never cured by bots: Df-28)
  216196  Pool of Poisoned Blood HK3 2% Nature a second inside a pool (with the Poison: 3%)
  216197  Son of Hakkar         HK2 the Son's arrival on the deck (look, SV 90857)
  216198  Blood Drinker         HK2 a Son in a pool heals 10% of its health a second (a custom value)
  216199  Drunk Dry             HK2 (heroic) a Son alive at the drink heals him 5% (a custom value)
  216200  Corrupted Blood       HK4 5% Shadow every 2 s for 12 s, no dispel; jumps by script
  216201  Hakkar's Favor        HK5 +5% damage done for 10 s, a buff the player may cancel
  216202  Hakkar's Favor        HK5 the paid Favor: +30% damage done for 10 s
  216203  Blood Frenzy          HK5 his +5% damage done a stack, the rest of the fight (255 stacks)
  216204  Soul Flay             HK6 +10% damage taken a stack for 30 s (12 stacks)
  216205  Dread of the Blood God HK7 (heroic) fear for 2 s, Magic
  216206  Endless Thirst        HK8 the tenth drink's mark on him (look and tooltip)
  216207-216259 spare.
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
    BIND_WAVE_2,
    KIT_CREATURE,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    boss_columns,
    kit_raw,
)
from ._visuals import (
    DISPLAY_POOL_POISONED,
    DISPLAY_POOL_SPOILED,
    DISPLAY_SON,
    HK_CORRUPTED_CARRIER,
    HK_DREAD,
    HK_FAVOR,
    HK_FRENZY,
    HK_POISONOUS_BLOOD,
    HK_SIPHON_CLEAN,
    HK_SIPHON_POISON,
    HK_SIPHON_POSE,
    HK_SON_ARRIVE,
    HK_SOUL_FLAY,
    HK_TENTH,
)

_D10 = "Zul'Gurub WP-D10 (Hakkar)"

# --- ids (HakkarLogic.h Spells and Creatures: the same names at the same offsets; the test pins them) -----------------

SPELL_SIPHON_DRAIN = 216190
SPELL_SIPHON_POISONED = 216191
SPELL_SIPHON_CLEAN = 216192
SPELL_SIPHON_HEAL = 216193
SPELL_SIPHON_POSE = 216194
SPELL_POISONOUS_BLOOD = 216195
SPELL_POOL_TICK = 216196
SPELL_SON_ARRIVAL = 216197
SPELL_SON_DRINKS = 216198
SPELL_DRUNK_DRY = 216199
SPELL_CORRUPTED_BLOOD = 216200
SPELL_FAVOR = 216201
SPELL_FAVOR_PAID = 216202
SPELL_BLOOD_FRENZY = 216203
SPELL_SOUL_FLAY = 216204
SPELL_DREAD = 216205
SPELL_ENDLESS_THIRST = 216206

HAKKAR = 14834
NPC_SON = 301491
NPC_POOL = 301492
SCRIPT_BOSS = 'boss_hakkar_rework'
SCRIPT_SON = 'npc_zg_hakkar_son'

# The displays HakkarLogic.h names (kDisplayPoolPoisoned, kDisplayPoolSpoiled): the test pins them to _visuals.
POOL_DISPLAY_POISONED = DISPLAY_POOL_POISONED
POOL_DISPLAY_SPOILED = DISPLAY_POOL_SPOILED

# --- numbers (HakkarLogic.h Tune: the test pins each pair) ------------------------------------------------------------

DRAIN_HUNDREDTHS = 300              # 3% a second while drunk from
POISON_HUNDREDTHS = 100             # Poisonous Blood: 1% a second
POISON_MS = 15000
POISON_TICK_MS = 1000
POOL_TICK_HUNDREDTHS = 200          # 2% a second in a pool (3% with the Poison)
CORRUPT_HUNDREDTHS = 500            # 5% every 2 s
CORRUPT_MS = 12000
CORRUPT_TICK_MS = 2000
FAVOR_PCT = 5
FAVOR_MS = 10000
FAVOR_PAID_PCT = 30
FAVOR_PAID_MS = 10000
FRENZY_PCT = 5
FRENZY_MAX_STACKS = 255
SOUL_FLAY_PCT = 10
SOUL_FLAY_MS = 30000
SOUL_FLAY_MAX_STACKS = 12
DREAD_MS = 2000
SON_DAMAGE_MODIFIER = 7.15          # the stock Son 11357's
SON_ARMOR_MODIFIER = 1.65
IMMUNITY_TAUNTABLE = -273           # Df-12: -274 without NO_TAUNT, effect 114 and aura 11 (live SELECT 2026-12-03)

# --- engine values (SharedDefines.h, SpellAuraDefines.h) --------------------------------------------------------------

_DISPEL_MAGIC = 1
_DISPEL_POISON = 4
_MECHANIC_FEAR = 5
_TARGET_UNIT_TARGET_ENEMY = 6
_DEFENSE_MAGIC = 1
_SCHOOL_MASK_ALL = 127
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # leaving Zul'Gurub drops it
_FLAGS_EXTRA_NO_XP = 0x40
_TYPE_BEAST = 1
_TYPE_NOT_SPECIFIED = 10

# Stock icons (client Spell.dbc, read 2026-12-04).
_ICON_SIPHON = 153                  # Blood Siphon 24324 / 24322
_ICON_SIPHON_POISON = 263           # Blood Siphon 24323
_ICON_POISONOUS_BLOOD = 149         # Poisonous Blood 24321
_ICON_CORRUPTED = 160               # Corrupted Blood 24328
_ICON_INSANITY = 235                # Cause Insanity 24327
_ICON_FRENZY = 95                   # Frenzy 24318
_ICON_FEAR = 71                     # Bellowing Roar 22686 (a fear)

_SCRIPT_EXCLUDED = ('Zul\'Gurub WP-D10: a percent of the reference row (hundredths in the value) through the kit\'s '
                    'spell_dungeon_refflat_damage / _periodic')
_CUP_EXCLUDED = ('Zul\'Gurub WP-D10: a custom value the boss script sets (a share of his own health: the cup, a Son\'s '
                 'drink)')
_DONE_EXCLUDED = 'Zul\'Gurub WP-D10: a flat percent on damage done or taken, not a damage value'
_REFFLAT_DAMAGE = 'spell_dungeon_refflat_damage'
_REFFLAT_PERIODIC = 'spell_dungeon_refflat_periodic'

# --- the creatures ----------------------------------------------------------------------------------------------------

if BIND_WAVE_2:
    hakkar_14834 = creature_template_columns(HAKKAR, **boss_columns(SCRIPT_BOSS,
                                                                     CreatureImmunitiesId=IMMUNITY_TAUNTABLE))

son_301491 = creature_template(
    NPC_SON, 'Son of Hakkar',
    **{**KIT_CREATURE, 'type': _TYPE_BEAST, 'minlevel': 60, 'maxlevel': 60, 'rank': 1, 'unit_class': 1,
       'HealthModifier': 5.0, 'DamageModifier': SON_DAMAGE_MODIFIER, 'ArmorModifier': SON_ARMOR_MODIFIER,
       'speed_run': 1.71429, 'detection_range': 0.0, 'flags_extra': _FLAGS_EXTRA_NO_XP, 'lootid': 0,
       'ScriptName': SCRIPT_SON},
)
creature_model(NPC_SON, display_id=DISPLAY_SON)

pool_301492 = creature_template(
    NPC_POOL, 'Pool of Poisoned Blood',
    **{**KIT_HELPER, 'type': _TYPE_NOT_SPECIFIED, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1},
)
creature_model(NPC_POOL, display_id=DISPLAY_POOL_POISONED)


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
         visual: int = 0):
    """A percent hit of his on one player (SCHOOL_DAMAGE), set at launch by spell_dungeon_refflat_damage (the tank row
    on the tank)."""
    more = {'SpellVisualID_1': visual} if visual else {}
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


def _self_heal(spell_id: int, name: str, desc: str, notes: str, *, icon: int, school: School = School.SHADOW):
    """A heal the caster casts on itself with a custom value (CastCustomSpell): the cup, a Son's drink."""
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=0,
        effects=[Effect(type=EffectType.HEAL, base_points=0, die_sides=1, implicit_target_a=TARGET_UNIT_CASTER,
                        potency_excluded=_CUP_EXCLUDED)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_CANT_CRIT,
                              AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_IGNORE_CASTER_MODIFIERS,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _self_aura(spell_id: int, name: str, aura: AuraType, amount: int, desc: str, aura_desc: str, notes: str, *,
               icon: int, stacks: int = 0, visual: int = 0):
    """A lasting aura he puts on himself (Blood Frenzy, the drink's look, the tenth's mark): no dispel, never fades on
    its own."""
    more = {'SpellVisualID_1': visual} if visual else {}
    if stacks:
        more['CumulativeAura'] = stacks
    return spell(
        id=spell_id, name=name, school=School.SHADOW, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=amount - 1 if amount else 0,
                        die_sides=1 if amount else 0, misc_value=_SCHOOL_MASK_ALL if amount else 0,
                        implicit_target_a=TARGET_UNIT_CASTER,
                        potency_excluded=_DONE_EXCLUDED if amount else None)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, aura_desc, instant=True, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG, **more),
    )


def _favor(spell_id: int, name: str, pct: int, duration_ms: int, aura_desc: str, notes: str):
    """Hakkar's Favor on a player: +pct% damage done, a buff they may cancel (right-click), lost on leaving."""
    return spell(
        id=spell_id, name=name, school=School.SHADOW, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE,
                        base_points=pct - 1, die_sides=1, misc_value=_SCHOOL_MASK_ALL,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_DONE_EXCLUDED)],
        spell_icon_id=_ICON_INSANITY, notes=notes,
        raw_overrides=kit_raw('The Blood God offers his favor.', aura_desc, instant=True, SpellVisualID_1=HK_FAVOR,
                              AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                              AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
    )


# --- HK1 Blood Siphon -------------------------------------------------------------------------------------------------

siphon_drain_216190 = _hit(
    SPELL_SIPHON_DRAIN, 'Blood Siphon', School.SHADOW, DRAIN_HUNDREDTHS, 'Hakkar drinks your blood.',
    f'{_D10}, HK1: every 60 s (from 1:00) he drinks for 8 s from every player within 100 yd of him, wherever they '
    'stand (ruling 129: no range on the deck, no way out, nobody stunned): each second 3% of the reference row (the '
    'tank row on the tank). The tenth drink (10:00) never ends (HK8). A copy of Blood Siphon 24324 (its icon; the '
    'channel and the stun are gone).',
    icon=_ICON_SIPHON,
)

siphon_poisoned_216191 = spell(
    id=SPELL_SIPHON_POISONED, name='Blood Siphon', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_NO_ACTIVE_DEFENSE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=1,
                    implicit_target_a=_TARGET_UNIT_TARGET_ENEMY, potency_excluded=_CUP_EXCLUDED)],
    spell_icon_id=_ICON_SIPHON_POISON,
    notes=f'{_D10}, HK1: a poisoned player\'s share, each second of the drink: the player (the stock 24323 pattern) '
          'casts it at him for 1/8 of their share of the cup (the cup is 5% of his maximum health split over the '
          'players drunk from at its start: 3,219 a second at 20 normal). Not from the tenth drink on (HK8). A copy '
          'of Blood Siphon 24323 (its icon and SV 7269).',
    raw_overrides=_raw('The poisoned blood burns Hakkar.', SpellVisualID_1=HK_SIPHON_POISON,
                       AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS),
)

siphon_clean_216192 = spell(
    id=SPELL_SIPHON_CLEAN, name='Blood Siphon', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_DO_NOT_DISPLAY, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_SIPHON,
    notes=f'{_D10}, HK1: a clean player\'s share, each second of the drink: the beam from the player to him (Blood '
          'Siphon 24322\'s SV 7270). Look only: his heal is 216193.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=HK_SIPHON_CLEAN, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

siphon_heal_216193 = _self_heal(
    SPELL_SIPHON_HEAL, 'Blood Siphon', 'Clean blood heals Hakkar.',
    f'{_D10}, HK1: each second of the drink he heals the clean shares of the cup (1/8 of each clean player\'s share; '
    'heroic three times: "clean blood is a feast"). The value is the script\'s (CastCustomSpell).',
    icon=_ICON_SIPHON,
)

siphon_pose_216194 = _self_aura(
    SPELL_SIPHON_POSE, 'Blood Siphon', AuraType.DUMMY, 0, 'Hakkar drinks.', 'Drinking from every living thing.',
    f'{_D10}, HK1: the drink\'s look on him from its start to its end (8 s; the tenth never ends), Blood Siphon '
    '24324\'s SV 7271. He keeps swinging (no channel: RB-4).',
    icon=_ICON_SIPHON, visual=HK_SIPHON_POSE,
)

# --- HK3 the pools ----------------------------------------------------------------------------------------------------

poisonous_blood_216195 = spell(
    id=SPELL_POISONOUS_BLOOD, name='Poisonous Blood', school=School.NATURE, dispel=_DISPEL_POISON, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=POISON_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE,
                    base_points=POISON_HUNDREDTHS - 1, die_sides=1, amplitude=POISON_TICK_MS,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_SCRIPT_EXCLUDED)],
    spell_icon_id=_ICON_POISONOUS_BLOOD,
    notes=f'{_D10}, HK3: standing in a poisoned pool renews it every second; it lasts 15 s after leaving: 1% of the '
          'reference row a second (the tank row on the tank) through spell_dungeon_refflat_periodic. A player carrying '
          'it is a poisoned share of the cup (the drink hurts him). A Poison that must not be removed (SPEC): the '
          'bots never cure it (the descriptor holds it; Df-28: WP-PB adds this id to mod-playerbots\' Zul\'Gurub '
          'multiplier, as 24321). A copy of Poisonous Blood 24321 (its icon and SV 7267). Leaving the instance drops '
          'it.',
    raw_overrides=_raw('Poisoned blood.', 'Your blood is poison to the Blood God. Taking $o1 Nature damage over $d.',
                       SpellVisualID_1=HK_POISONOUS_BLOOD, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
scripted_by(poisonous_blood_216195, _REFFLAT_PERIODIC)

pool_tick_216196 = _hit(
    SPELL_POOL_TICK, 'Pool of Poisoned Blood', School.NATURE, POOL_TICK_HUNDREDTHS, 'The poisoned blood burns.',
    f'{_D10}, HK3: each second in a pool (the ledger, BM-Z3: PoolAt) 2% of the reference row; with the Poison\'s 1% '
    'the spec\'s "costs 3% a sec". A black (spoiled, heroic) pool deals it too and corrupts instead of poisoning. The '
    'tank too (rule 13).',
    icon=_ICON_POISONOUS_BLOOD,
)

# --- HK2 the Sons -----------------------------------------------------------------------------------------------------

son_arrival_216197 = self_visual(
    SPELL_SON_ARRIVAL, 'Son of Hakkar', HK_SON_ARRIVE,
    f'{_D10}, HK2: a Son climbs onto the deck at its edge point (and a heroic Son drunk dry at the drink): the shipped '
    'infernal impact SV 90857. Look only.',
    icon=_ICON_SIPHON, school=School.SHADOW,
)

son_drinks_216198 = _self_heal(
    SPELL_SON_DRINKS, 'Blood Drinker', 'The Son drinks the pool.',
    f'{_D10}, HK2: a Son standing in a pool drinks it, 10% of its maximum health a second (ruling 135: not to full), '
    'so each one has to die on clean floor. The value is the script\'s.',
    icon=_ICON_SIPHON,
)

drunk_dry_216199 = _self_heal(
    SPELL_DRUNK_DRY, 'Drunk Dry', 'Hakkar drinks his Son dry.',
    f'{_D10}, HK2 (heroic): a Son alive when the drink starts is drunk dry (it vanishes, no pool) and heals him 5% of '
    'his maximum health. The value is the script\'s.',
    icon=_ICON_SIPHON,
)

# --- HK4 Corrupted Blood ----------------------------------------------------------------------------------------------

corrupted_blood_216200 = spell(
    id=SPELL_CORRUPTED_BLOOD, name='Corrupted Blood', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=CORRUPT_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE,
                    base_points=CORRUPT_HUNDREDTHS - 1, die_sides=1, amplitude=CORRUPT_TICK_MS,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_SCRIPT_EXCLUDED)],
    spell_icon_id=_ICON_CORRUPTED,
    notes=f'{_D10}, HK4: at 20 and 45 s (heroic 20 and 43) on 1 player per 5 on the deck, tanks included: 5% of the '
          'reference row every 2 s for 12 s (spell_dungeon_refflat_periodic). It jumps to any player within 5 yd '
          '(heroic 8 yd) each second: on normal the caught player keeps the carrier\'s time left, on heroic both start '
          'their 12 s again. Heroic: a carrier who touches a pool spoils it for good, and a black pool gives it to '
          'whoever stands in it. No dispel (the stock 24328 has none). Bots: a RunOut on every carrier (tag 398). The '
          'shipped red plague aura SV 90554.',
    raw_overrides=_raw('Corrupted blood.', 'Taking $o1 Shadow damage over $d. Spreads to anyone near you.',
                       SpellVisualID_1=HK_CORRUPTED_CARRIER, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
scripted_by(corrupted_blood_216200, _REFFLAT_PERIODIC)

# --- HK5 the pledge ---------------------------------------------------------------------------------------------------

favor_216201 = _favor(
    SPELL_FAVOR, 'Hakkar\'s Favor', FAVOR_PCT, FAVOR_MS, 'Damage done increased by $s1%. If Hakkar drinks from you, '
    'he grows stronger.',
    f'{_D10}, HK5 (ruling 131): at 52 s he whispers to 1 player per 5 on the deck (stock group 5) and gives it: +5% '
    'damage done for 10 s, a buff the player may cancel. If it is still up when he drinks (the drink starts at 60 s) '
    'he gains a Blood Frenzy stack and the player gets 216202. Bots keep it until he has 4 stacks (heroic 2), then '
    'cancel it (BM-Z1 KeepBuffEntry). SV 7304.',
)

favor_paid_216202 = _favor(
    SPELL_FAVOR_PAID, 'Hakkar\'s Favor', FAVOR_PAID_PCT, FAVOR_PAID_MS, 'Damage done increased by $s1%.',
    f'{_D10}, HK5 (ruling 136, "the pledge pays 30%"): the paid Favor at the drink: +30% damage done for another 10 s.',
)

blood_frenzy_216203 = _self_aura(
    SPELL_BLOOD_FRENZY, 'Blood Frenzy', AuraType.MOD_DAMAGE_PERCENT_DONE, FRENZY_PCT, 'Hakkar drinks a pledged soul.',
    'Damage done increased by $s1%.',
    f'{_D10}, HK5: a stack each time he drinks from a favored player: +5% damage done a stack for the rest of the '
    'fight, no cap in the spec (the client\'s 255 stacks the ceiling, rule 26). His percent hits ignore caster '
    'modifiers, so it raises his swing. Frenzy 24318\'s icon and SV 870.',
    icon=_ICON_FRENZY, stacks=FRENZY_MAX_STACKS, visual=HK_FRENZY,
)

# --- HK6 Soul Flay ----------------------------------------------------------------------------------------------------

soul_flay_216204 = spell(
    id=SPELL_SOUL_FLAY, name='Soul Flay', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=SOUL_FLAY_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                    base_points=SOUL_FLAY_PCT - 1, die_sides=1, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_DONE_EXCLUDED)],
    spell_icon_id=_ICON_SIPHON_POISON,
    notes=f'{_D10}, HK6 (ruling 132): a stack on his tank every 10 s (each new stack resets the 30 s): +10% damage '
          'taken a stack, at most 12 (rule 26). The tanks trade after every drink (a BM event taunt swap; his '
          'immunity set -273 lets a taunt land). No dispel. SV 12656.',
    raw_overrides=_raw('Hakkar flays your soul.', 'Damage taken increased by $s1%.',
                       CumulativeAura=SOUL_FLAY_MAX_STACKS, SpellVisualID_1=HK_SOUL_FLAY,
                       AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

# --- HK7 Dread of the Blood God (heroic) ------------------------------------------------------------------------------

dread_216205 = spell(
    id=SPELL_DREAD, name='Dread of the Blood God', school=School.SHADOW, dispel=_DISPEL_MAGIC,
    mechanic=_MECHANIC_FEAR, attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=DREAD_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_FEAR, base_points=0,
                    mechanic=_MECHANIC_FEAR, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_FEAR,
    notes=f'{_D10}, HK7 (heroic; ruling 137: the fear in the place of Cause Insanity, kept for now): at 47 s every '
          'player on the deck flees for 2 s, with the yell "Fleeing will do you no good, mortals!" (stock group 1). '
          'Magic, a fear: fear removal and immunity are the reward (the bots\' urgent dispel entry). Fear cannot walk '
          'a player off the deck (NAVMESH: fleeing paths stay on the mesh). SV 336.',
    raw_overrides=_raw('Fleeing in terror.', 'Feared.', SpellVisualID_1=HK_DREAD),
)

# --- HK8 the tenth drink ----------------------------------------------------------------------------------------------

endless_thirst_216206 = _self_aura(
    SPELL_ENDLESS_THIRST, 'Endless Thirst', AuraType.DUMMY, 0, 'Hakkar will drink this world dry.',
    'The drink does not end. Poison no longer harms Hakkar.',
    f'{_D10}, HK8 (ruling 133): the tenth drink at 10:00 with "Enough. I will drink this world dry." (group 12): it '
    'never ends (3% a second from everyone, his heal from every clean share) and poisoned shares no longer hurt him: '
    'the enrage. The mark on him tells the raid. SV 7271.',
    icon=_ICON_SIPHON, visual=HK_TENTH,
)

# The stock Poisonous Blood (24321) and Corrupted Blood (24328) stay for the stock scripts (the Sons below the deck).
STOCK_POISONOUS_BLOOD = 24321
STOCK_CORRUPTED_BLOOD = 24328
