"""
Maraudon build D3, Lord Vyletongue (12236) (.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.5 D3, s3.6; build
spec docs/dungeons/maraudon-rework.md S:555-719). WP-D3 owns this file: its spells sit in 222440-222509, its creatures
in 302046-302053 (modules/mod-dungeon-bosses src/Maraudon/MaraudonRework.h; VyletongueLogic.h names the same ids; the
texts are the core SQL rev rev_lord_vyletongue_maraudon.sql).

- 12236 Lord Vyletongue: WP-S0's binding below (boss_binding: the boss script, SmartAI off, the s3.6 normal
  HealthModifier, immunity 1972, INSTANCE_BIND with both assist flags, detection 12): warrior 44 base 1,782 x 87.543 =
  156,002; the stock DamageModifier, level, rank and faction stay. One creature_template_columns call per entry (never
  declare it twice). His heroic 375,000 is WP-H's.
- 302046 Vyle Image: an illusion that wears his model (CDI 12334; Clone Me! 45204 copies the display only, so the
  image is its own template; the script copies his weapons). Rooted, never melees (its script); 1,500 health (warrior
  44 base 1,782 x 0.8418; the script sets 1,500 / 6,000 itself), level 44, elite like him, a demon of his faction 90.
  It carries his name: the glint is the only tell (designer question 3). No XP, no loot, both assist flags.
- 302047 the smoke cloud's look carrier: a kit helper (the invisible stalker) that wears the burst and the 30 s cloud.
- 302048 Smoke Stalker (heroic): a copy of Putridus Shadowstalker 11792's look (CDI 2021), unattackable and not
  selectable, stealthed by its script (stock 30831). The boss's Backstab is its strike. No heroic template (a helper).

The images are combat adds: WP-H lists 302046 in `extra=` (heroic 6,000 at level 60, s3.6); until it mints the heroic
entry the script sets the heroic health itself and _heroic_column adds nothing.

Spells. Every hit is cast triggered by the script, or is the registry's resolve copy; nothing is kickable (no
interrupts, no dispels: spec Boss data).

  222440  Barrage           VY3 the 4 s bar (not kickable: InterruptFlags 0; rule 86)
  222441  Barrage           VY3 75% (heroic 150%) on every visible player (resolve copy, Arcane, SV 10384)
  222442  Multi-Shot        VY5 8% (heroic 15%) on every visible player (script amount, Arcane, SV 567)
  222443  Shoot             VY4 an image's Shoot, 2% (heroic 4%) (script amount, Arcane, SV 567)
  222444  Choking           VY1 the stacking debuff (5 s, refreshed each second inside)
  222445  Choking           VY1 the per-second hit, stacks x 2% (heroic 5%) (script amount, Nature: rule 2)
  222446  Unseen            VY1 the buff on a player inside a cloud (a look; the script reads the cloud itself)
  222447  Smoke Burst       VY4 the image pop's 2 s stun (registry rider)
  222448  Ambush            VY6 heroic, 80% (resolve copy, Physical)
  222449  Backstab          VY7 heroic, 10% (resolve copy, Physical)
  222450  Smoke Bomb        VY1 the burst look on a new cloud (SV 804)
  222451  Smoke Cloud       VY1 the cloud's lasting look on its carrier (State 94170)
  222452  Vanish            VY2 the vanish and step-out look (SV 255)
  222453  Celebrian Glint   VY2 the tell on the real one (SV 90854)
  222454-222509 spare.

Visuals: WP V has not run (no _visuals.py in this package yet); the picks below are VISUALS-REPORT's (handoff D3
digest), named as V will name them, and the report asks V to add them to _visuals.py (then this file imports them).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ATTR3_ALWAYS_HIT,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    FLAGS_EXTRA_DONT_CALL_ASSISTANCE,
    FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    FLAGS_EXTRA_NO_XP,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TEXT_TYPE_BOSS_EMOTE,
    aura_text,
    boss_binding,
    boss_emote,
    cast_bar,
    heroic_entry,
    kit_creature,
    kit_helper,
    kit_raw,
    resolve_copy,
    self_visual,
    yell,
)

VYLETONGUE = 12236
VYLE_IMAGE = 302046
SMOKE_CLOUD = 302047
SMOKE_STALKER = 302048

lord_vyletongue_12236 = creature_template_columns(VYLETONGUE, **boss_binding(VYLETONGUE))

_D3 = 'Maraudon build WP-D3 (Lord Vyletongue)'
_SCRIPT_BP = ('Maraudon Vyletongue: a percent of reference health the script sets as the base point '
              '(DungeonKit::RefFlatOn, the tank row on the tank)')

# --- visuals (VISUALS-REPORT, Vyletongue; V's names, to move into _visuals.py) ---------------------------------------

VY_BOMB = 804                       # Smoke Bomb 7964's one-shot poof
VY_CLOUD = 94170                    # V's new State: BlackRadiationFog at ~x4.5 (SV 1164 is one-shot: WRONG)
VY_GLINT = 90854                    # the shipped purple chest glint (Kazzak's Siphoned Soul state)
VY_VANISH = 255                     # Vanish 1856
VY_VOLLEY = 10384                   # Volley 1510
VY_SHOT = 567                       # Multi-Shot 21390's missile (Shoot 16100 has no visual: WRONG)
DISPLAY_VYLETONGUE = 12334          # his own CDI (Satyr x2)
DISPLAY_SMOKE_STALKER = 2021        # Putridus Shadowstalker 11792's CDI
DISPLAY_INVISIBLE_STALKER = 11686   # the kit helper skin every other dungeon's _visuals.py names

# --- constants (VyletongueLogic.h Tune; lib/test_mara_lord_vyletongue.py pins each against the header) -------------

LEVEL = 44
FACTION_PUTRIDUS = 90               # 12236's and 11792's stock faction
TYPE_DEMON = 3
BARRAGE_CAST_MS = 4000              # kBarrageCastMs
CHOKING_CLEAR_MS = 5000             # kChokingClearMs
CHOKING_STACK_CAP = 255             # kChokingStackCap
UNSEEN_AURA_MS = 1000               # kUnseenAuraMs
POP_STUN_MS = 2000                  # kPopStunMs
SHOT_SPEED = 30.0                   # Multi-Shot 21390's missile speed
CAST_RANGE = 100.0                  # the room: every hit lands anywhere in it

# creature_classlevelstats basehp0, warrior level 44 (MaraudonRework.h kBaseHealthWarrior44): 1,782.
IMAGE_HEALTH_MODIFIER = 0.8418      # 1,500.1 -> 1,501 (kImageHealth normal 1,500)

# Stock icons (Spell.dbc SpellIconID of the named spell).
_ICON_VOLLEY = 126                  # Volley 1510 (and Shoot 16100)
_ICON_MULTI_SHOT = 85               # Multi-Shot 21390
_ICON_SMOKE_BOMB = 157              # Smoke Bomb 7964
_ICON_VANISH = 252                  # Vanish 1856
_ICON_AMBUSH = 856                  # Ambush 8676
_ICON_BACKSTAB = 243                # Backstab 53

_MECHANIC_STUN = 12
_DEFENSE_MAGIC = 1
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000         # SpellDefines.h AURA_INTERRUPT_FLAG_CHANGE_MAP: leaving the map

_ADD_FLAGS_EXTRA = FLAGS_EXTRA_NO_XP | FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS
_KIT = kit_creature(faction=FACTION_PUTRIDUS, type=TYPE_DEMON)


def _heroic_column(entry: int) -> dict:
    """`difficulty_entry_1` of a build unit once WP-H has predicted or minted its heroic entry (heroic_entry reads the
    lock, then HEROIC_PREDICTED); until then the unit has none and the script sets the heroic health itself."""
    try:
        return {'difficulty_entry_1': heroic_entry(entry)}
    except KeyError:
        return {}


def _script_hit(spell_id: int, name: str, school: School, desc: str, notes: str, *, icon: int, visual: int = 0,
                speed: float = 0.0):
    """A hit the script casts triggered with its own amount (CastCustomSpell bp0 = RefFlatOn): an exact number, no
    crit, always hits, ignores caster modifiers and line of sight (the script checks sight itself), no threat."""
    raw = kit_raw(desc, instant=True, InterruptFlags=0, PreventionType=0, DefenseType=_DEFENSE_MAGIC,
                  AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_CANT_CRIT | ATTR2_IGNORE_LINE_OF_SIGHT,
                  AttributesEx3=ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG)
    if visual:
        raw['SpellVisualID_1'] = visual
    if speed:
        raw['Speed'] = speed
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=CAST_RANGE, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_BP)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _lasting_look(spell_id: int, name: str, visual: int, aura_desc: str, notes: str, *, icon: int):
    """A lasting DUMMY aura the caster puts on itself (no handler): the look a State visual plays while it is up."""
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(aura_desc, aura_text(aura_desc), instant=True, SpellVisualID_1=visual,
                              AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
    )


# --- creatures -------------------------------------------------------------------------------------------------------

vyle_image_302046 = creature_template(
    VYLE_IMAGE, 'Lord Vyletongue',
    **{**_KIT, 'minlevel': LEVEL, 'maxlevel': LEVEL, 'unit_class': 1, 'rank': 1, 'unit_flags': 0,
       'HealthModifier': IMAGE_HEALTH_MODIFIER, 'DamageModifier': 1.0, 'detection_range': 0.0, 'lootid': 0,
       'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0, 'maxgold': 0, 'flags_extra': _ADD_FLAGS_EXTRA,
       'ScriptName': 'npc_vyle_image_rework', **_heroic_column(VYLE_IMAGE)},
)
creature_model(VYLE_IMAGE, display_id=DISPLAY_VYLETONGUE)

smoke_cloud_302047 = creature_template(
    SMOKE_CLOUD, 'Smoke Cloud',
    **{**kit_helper(_KIT), 'minlevel': LEVEL, 'maxlevel': LEVEL, 'rank': 0, 'unit_class': 1, 'ScriptName': ''},
)
creature_model(SMOKE_CLOUD, display_id=DISPLAY_INVISIBLE_STALKER)

smoke_stalker_302048 = creature_template(
    SMOKE_STALKER, 'Smoke Stalker',
    **{**kit_helper(_KIT), 'minlevel': LEVEL, 'maxlevel': LEVEL, 'rank': 0, 'unit_class': 1,
       'ScriptName': 'npc_smoke_stalker_rework'},
)
creature_model(SMOKE_STALKER, display_id=DISPLAY_SMOKE_STALKER)

# --- VY3 Barrage -----------------------------------------------------------------------------------------------------

barrage_bar_222440 = cast_bar(
    222440, 'Barrage', BARRAGE_CAST_MS, 'Nocks a fistful of arrows.',
    f'{_D3}, VY3: every 30 s from 20 s, the 4 s bar with the emote (group 1). Must land: not kickable '
    '(InterruptFlags 0) through the kit\'s BarLatch (rule 86); his immunity set 1972 makes him stun immune. As it '
    'lands, 222441 hits every player he can see. Meanwhile one get-in Soak per cloud (tag 1241) tells the bots to '
    'step in for the last 1.5 s (heroic 1.2 s; BM-MA1 ClaimWindow).',
    icon=_ICON_VOLLEY,
)

barrage_222441 = resolve_copy(
    222441, 'Barrage', School.ARCANE, 'A hail of arrows.',
    f'{_D3}, VY3: as the bar lands, 75% (heroic 150%) of the reference row (the tank row on the tank) on every player '
    'he can see: alive, not inside a smoke cloud, in his line of sight (RegistryHit, tag 1250). No Weakened (a large '
    'hit, spec). Copy of the resolve spell 205001 (Arcane). Volley 1510\'s SV 10384 (V VY_VOLLEY).',
    icon=_ICON_VOLLEY, visual=VY_VOLLEY,
)

# --- VY5 Multi-Shot, VY4 the images' Shoot ---------------------------------------------------------------------------

multi_shot_222442 = _script_hit(
    222442, 'Multi-Shot', School.ARCANE, 'Arcane damage.',
    f'{_D3}, VY5: every 8 s, 8% (heroic 15%) of the reference row on every player he can see (the tank row on the '
    'tank). Arcane, as stock Multi-Shot 21390, whose missile it wears (SV 567, speed 30; V VY_SHOT). 21390 is never '
    'cast.',
    icon=_ICON_MULTI_SHOT, visual=VY_SHOT, speed=SHOT_SPEED,
)

image_shot_222443 = _script_hit(
    222443, 'Shoot', School.ARCANE, 'Arcane damage.',
    f'{_D3}, VY4: each Vyle Image every 2 s at a random player it can see: 2% (heroic 4%) of the reference row. '
    'Arcane like Multi-Shot (an illusion\'s arrow; an exact percent through armor). SV 567 (V VY_SHOT): stock Shoot '
    '16100 has no visual (VISUALS-REPORT: WRONG).',
    icon=_ICON_VOLLEY, visual=VY_SHOT, speed=SHOT_SPEED,
)

# --- VY1 Smoke -------------------------------------------------------------------------------------------------------

choking_222444 = spell(
    id=222444, name='Choking', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=CAST_RANGE, duration_ms=CHOKING_CLEAR_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_SMOKE_BOMB,
    notes=f'{_D3}, VY1: a stack for each second inside a smoke cloud (DungeonKit::AddStacks from the boss); each new '
          'stack brings the hit 222445 for stacks x 2% (heroic 5%). 5 s, refreshed with every stack: the stacks '
          'clear 5 s after leaving. No cap (the counter tops at 255). Not dispellable (no dispels, spec). No '
          'Weakened.',
    raw_overrides=kit_raw('Choking on smoke.', aura_text('Choking on smoke.'), instant=True,
                          CumulativeAura=CHOKING_STACK_CAP, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

choking_hit_222445 = _script_hit(
    222445, 'Choking', School.NATURE, 'Nature damage.',
    f'{_D3}, VY1: each second inside a cloud, the Choking stacks x 2% (heroic 5%) of the reference row (3 s inside '
    'costs 12%, 5 s 30%; heroic 2 s 15%). Nature (rule 2: a per-stack hit is never Physical).',
    icon=_ICON_SMOKE_BOMB,
)

unseen_222446 = spell(
    id=222446, name='Unseen', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=CAST_RANGE,
    duration_ms=UNSEEN_AURA_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_VANISH,
    notes=f'{_D3}, VY1: on a player inside a smoke cloud, refreshed every 250 ms while inside and taken off as they '
          'leave. A look only: the script reads the cloud itself (nothing he or an image fires lands on a player '
          'inside). A buff (not a debuff).',
    raw_overrides=kit_raw('Hidden in the smoke.', aura_text('Hidden in the smoke. His arrows cannot find you.'),
                          instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

pop_stun_222447 = spell(
    id=222447, name='Smoke Burst', school=School.NORMAL, dispel=0, mechanic=_MECHANIC_STUN,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=CAST_RANGE, duration_ms=POP_STUN_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_STUN, base_points=0,
                    mechanic=_MECHANIC_STUN, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_SMOKE_BOMB,
    notes=f'{_D3}, VY4: a Vyle Image bursts as it dies: 2 s on every player within 5 yd of it, the tank too (the '
          'registry rider of a RegistryHit, tag 1242; no damage). A stun (Mechanic 12), so stun breakers work; the '
          '2 s limit (spec Loss of control). Not dispellable.',
    raw_overrides=kit_raw('Stunned by a bursting image.', aura_text('Stunned.'), instant=True,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

# --- VY6 Ambush, VY7 Backstab (heroic) -------------------------------------------------------------------------------

ambush_222448 = resolve_copy(
    222448, 'Ambush', School.NORMAL, 'Struck from the smoke.',
    f'{_D3}, VY6 heroic: a player inside the smoke more than 2 s takes 80% of the reference row (the tank row on the '
    'tank) and is thrown 10 yd on, out of the cloud (DungeonKit::JumpTo; RegistryHit, tag 1243). No Weakened (a '
    'large hit). The first one a pull brings the emote (group 3). Copy of the resolve spell 205001 (Physical).',
    icon=_ICON_AMBUSH,
)

backstab_222449 = resolve_copy(
    222449, 'Backstab', School.NORMAL, 'A blade from the smoke.',
    f'{_D3}, VY7 heroic: every 6 s each cloud\'s Smoke Stalker strikes the nearest visible player within 15 yd of '
    'its cloud (21 yd of its center): 10% of the reference row (the tank row on the tank; RegistryHit, tag 1244). No '
    'Weakened. Copy of the resolve spell 205001 (Physical).',
    icon=_ICON_BACKSTAB,
)

# --- looks -----------------------------------------------------------------------------------------------------------

smoke_bomb_222450 = self_visual(
    222450, 'Smoke Bomb', VY_BOMB,
    f'{_D3}, VY1: the burst as a cloud forms (his bomb at each Vanish, a popped image), cast by the cloud\'s carrier '
    '302047 on itself. Smoke Bomb 7964\'s SV 804 (V VY_BOMB); 7964 itself (a 4 s stun) is never cast. Visual only.',
    icon=_ICON_SMOKE_BOMB,
)

smoke_cloud_222451 = _lasting_look(
    222451, 'Smoke Cloud', VY_CLOUD, 'Smoke.',
    f'{_D3}, VY1: the cloud\'s lasting look on its carrier 302047 for the cloud\'s life (the carrier despawns with '
    'it). V\'s new State 94170 (BlackRadiationFog at about x4.5 for the 6 yd radius; V VY_CLOUD). Smoke Cloud 9458\'s '
    'SV 1164 is one-shot (VISUALS-REPORT: WRONG) and is never used.',
    icon=_ICON_SMOKE_BOMB,
)

vanish_222452 = self_visual(
    222452, 'Vanish', VY_VANISH,
    f'{_D3}, VY2: on him as he vanishes and as he steps out again, and on each Vyle Image as it appears. Vanish '
    '1856\'s SV 255 (V VY_VANISH). Visual only.',
    icon=_ICON_VANISH,
)

glint_222453 = _lasting_look(
    222453, 'Celebrian Glint', VY_GLINT, 'Carries the Celebrian Diamond.',
    f'{_D3}, VY2: the tell. Only the real Lord Vyletongue wears it (on reset, at the pull and as he steps out of each '
    'Vanish); his images never do. The shipped purple chest glint SV 90854 (V VY_GLINT).',
    icon=_ICON_VANISH,
)

# --- texts (hand SQL in rev_lord_vyletongue_maraudon.sql, rendered by _common.creature_text_sql; VyletongueLogic.h
# VyletongueTexts names the groups). 12236 has no stock text. -------------------------------------------------------

TEXT_COMMENT = 'Lord Vyletongue (Maraudon build D3)'
TEXTS = [
    yell(0, 'You will not find me. You will only find my arrows.'),
    boss_emote(1, '%s nocks a fistful of arrows. Get out of sight!'),
    boss_emote(2, '%s vanishes in a burst of smoke.'),
    # The spec's line names nobody: a boss emote without the "%s " lead (boss_emote would add it).
    {**yell(3, 'Something moves inside the smoke.'), 'type': TEXT_TYPE_BOSS_EMOTE},
]
