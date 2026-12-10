"""
Wailing Caverns build D8, Verdan the Everliving (5775): the boss WP's declarations (spells 219790-219829, creatures
301805-301809; modules/mod-dungeon-bosses src/WailingCaverns/WailingCavernsRework.h kSpellsVerdan). VerdanLogic.h
names the same ids at the same offsets (lib/test_wailing_caverns_verdan.py pins both sides). Handoff s3.5 D8 digest,
s3.6, s3.8, s7 #10 A, #23 A, #28 A, #29 A; build spec docs/dungeons/wailing-caverns-rework.md "Verdan the Everliving"
(S:1417-1577, Build spec 1550-1570; rulings 49-53).

- 5775 Verdan the Everliving: WP-S0's binding as written (boss_verdan_the_everliving_rework, SmartAI off, the S0 rev
  drops his stock row 0, Grasping Vines 8142; HealthModifier 70.25 for 34,001 on 484; immunity set 1977; detection
  12; the stock DamageModifier 7.5 and BaseAttackTime 3500 left alone). His swing (ruling 51, s7 #29 A: a 3 s swing of
  about 12% / 25% of the tank row) and his 60% run speed are the script's on both difficulties (ApplySwing solves the
  weapon range for the template's DamageModifier; DungeonKit::SetRunSpeedPct), so neither this binding nor WP-H's
  heroic copy carries them. Heroic health 430,000 is WP-H's.
- 301805 Living Vine: heroic only, a level 60 body with no heroic copy (never in WP-H's `extra=`), immune to players
  and creatures, passive and rooted by its script (npc_wc_living_vine), no melee, no loot, no XP; the Deviate Lasher
  CDI 8172 at LIVING_VINE_SCALE 2.0. Verdan summons it where a Grasping Vines circle lands and despawns it.
  301806-301809 spare.

Spells. Every hit is a percent of the reference row (the tank row on the tank) through the registry (resolve copies,
which ignore caster modifiers). Per-stack hits are Nature, never Physical (rule 2). Nothing is kickable (s3.5 table:
Slam and Earthshaker must land); the vine root is Magic, a dispel for a reward (s7 #28 A).

  219790  Slam                    the 2 s arms-up bar, facing locked on the tank (VD_SLAM 94051; must land)
  219791  Slam                    the 90 degree cone, 10 yd + 1 a stack: 40% / 60% + 10% a stack, Weakened
  219792  Earthshaker             the 3.5 s fists-up bar, every third Slam (VD_SLAM; must land)
  219793  Earthshaker             8 yd + 1 a stack round him (a RunOut from him): as the Slam, Weakened
  219794  Tremor                  the shake after each Slam and Earthshaker: 4% to everyone, +25% of that a stack
  219795  Grasping Vines          a 4 yd circle under a named player: 20% / 50%, Weakened, the root (VD_VINES 838)
  219796  Grasping Vines          the 2 s root, Magic (a dispel is a reward)
  219797  Overgrowth              the stack count on him (DUMMY; the script sets reach, scale and the shake)
  219798  Feeding Vine            heroic: a Living Vine's channel on him (VD_FEED 94005; look only)
  219799  Grasping Drag           Lumbering: the vine that drags his target back (VD_DRAG 94006; look only)
  219800  Pruned                  heroic: a vine cut by a Slam or Earthshaker (VD_PRUNE 90344; look only)
  219801  Taking Root             heroic: about to be named by the vines, 3 s (designer question 1)
  219802-219829 spare.

Visual ids are WP-V's (._visuals; every look is unconfirmed until seen in game).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR0_DO_NOT_LOG,
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    FACTION_FANG,
    FLAGS_EXTRA_NO_XP,
    KIT_CREATURE,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_NOT_SPECIFIED,
    UNIT_FLAG_IMMUNE_TO_NPC,
    UNIT_FLAG_IMMUNE_TO_PC,
    boss_binding,
    cast_bar,
    kit_raw,
    resolve_copy,
    self_visual,
)
from ._visuals import (
    DISPLAY_VINE,
    LIVING_VINE_SCALE,
    SHIPPED_KEENED_SKULL,
    VD_DRAG,
    VD_FEED,
    VD_PRUNE,
    VD_SLAM,
    VD_VINES,
)

_D8 = 'Wailing Caverns build D8 (Verdan the Everliving)'

# --- ids (VerdanLogic.h VerdanSpells, VerdanCreatures: the same names at the same offsets) ----------------------------

VERDAN = 5775
NPC_LIVING_VINE = 301805

SPELL_SLAM_CAST = 219790
SPELL_SLAM_HIT = 219791
SPELL_EARTHSHAKER_CAST = 219792
SPELL_EARTHSHAKER_HIT = 219793
SPELL_SHAKE_HIT = 219794
SPELL_VINES_HIT = 219795
SPELL_VINES_ROOT = 219796
SPELL_OVERGROWTH = 219797
SPELL_FEED_BEAM = 219798
SPELL_DRAG_BEAM = 219799
SPELL_PRUNE_LOOK = 219800
SPELL_VINE_MARK = 219801
SPELLS_USED = 12

# --- numbers (VerdanLogic.h Tune; the test pins them) -----------------------------------------------------------------

SLAM_WINDUP_MS = 2000
EARTHSHAKER_WINDUP_MS = 3500  # R-C5 A (CLEAR3): was 2500
VINES_ROOT_MS = 2000
VINE_MARK_LEAD_MS = 3000
OVERGROWTH_CEILING = 200                # rules 48 / 25: heroic has no cap; the technical ceiling (the counter: 255)
DRAG_BEAM_MS = 1500

# --- engine values (SharedDefines.h, SpellAuraDefines.h) --------------------------------------------------------------

_ATTR1_IS_CHANNELED = 0x00000004
_ATTR3_ALWAYS_HIT = 0x00040000
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # leaving the caverns drops it
_DISPEL_MAGIC = 1
_FOREVER_MS = -1

# Icons of the stock spells each one stands in for (stock Spell.dbc SpellIconID).
_ICON_TRAMPLE = 168             # Trample 5568: Slam, Earthshaker, the shake
_ICON_ROOTS = 20                # Entangling Roots 339: the vines, the root, the drag, the feeding, the mark
_ICON_BARKSKIN = 689            # Barkskin: Overgrowth


def _look_aura(spell_id: int, name: str, visual: int, duration_ms: int, notes: str, *, channel: bool = False):
    """A hidden DUMMY aura that carries a look (no handler), on the target, through immunities and line of sight;
    `channel` makes it a channel (the caster's beam: the Living Vine's feeding)."""
    attributes_ex = ATTR1_NO_THREAT | (_ATTR1_IS_CHANNELED if channel else 0)
    raw = kit_raw('', '', instant=True, SpellVisualID_1=visual, AttributesEx=attributes_ex,
                  AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=_ATTR3_ALWAYS_HIT,
                  AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP)
    if channel:
        raw.update(InterruptFlags=0, ChannelInterruptFlags=0, PreventionType=0)
    return spell(
        id=spell_id, name=name, school=School.NATURE, dispel=0, mechanic=0,
        attributes=ATTR0_NO_IMMUNITIES | ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=_ICON_ROOTS, notes=notes, raw_overrides=raw,
    )


# --- the creatures ----------------------------------------------------------------------------------------------------

verdan_the_everliving_5775 = creature_template_columns(VERDAN, **boss_binding(VERDAN))

living_vine_301805 = creature_template(
    NPC_LIVING_VINE, 'Living Vine', **{
        **KIT_CREATURE, 'faction': FACTION_FANG, 'type': TYPE_NOT_SPECIFIED, 'minlevel': 60, 'maxlevel': 60,
        'rank': 0, 'unit_class': 1, 'unit_flags': UNIT_FLAG_IMMUNE_TO_PC | UNIT_FLAG_IMMUNE_TO_NPC,
        'HealthModifier': 1.0, 'DamageModifier': 0.0, 'detection_range': 0.0, 'speed_walk': 1.0, 'speed_run': 1.0,
        'flags_extra': FLAGS_EXTRA_NO_XP, 'lootid': 0, 'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0,
        'maxgold': 0, 'ScriptName': 'npc_wc_living_vine',
    },
)
creature_model(NPC_LIVING_VINE, display_id=DISPLAY_VINE, scale=LIVING_VINE_SCALE)

# --- Slam, Earthshaker, the shake ------------------------------------------------------------------------------------

slam_cast_219790 = cast_bar(
    SPELL_SLAM_CAST, 'Slam', SLAM_WINDUP_MS, 'Raises both arms to slam the ground in front.',
    f'{_D8}: every second attack, in place of the swing: he stops, raises both arms for 2 s (the emote; his facing '
    'locked on the tank, s7 #10) and the cone lands (219791). Not kickable (it must land; rule 15: a refused bar '
    'retries each second). V VD_SLAM (SV 94051, the raise anim 53 and the ring; fallback 8083). Registry tag 710.',
    icon=_ICON_TRAMPLE, visual=VD_SLAM, school=School.NATURE,
)

slam_hit_219791 = resolve_copy(
    SPELL_SLAM_HIT, 'Slam', School.NATURE, 'Slammed into the ground.',
    f'{_D8}: the 90 degree cone in front of him, 10 yd + 1 a stack of Overgrowth (38 yd at most while Serpentis '
    'lives, s7 #23 A), the tank included: 40% of the reference row (heroic 60% + 10% a stack) and Weakened. Heroic: '
    'every Living Vine under it is cut (Prune). Copy of the resolve spell (Nature: it grows per stack, rule 2).',
    icon=_ICON_TRAMPLE,
)

earthshaker_cast_219792 = cast_bar(
    SPELL_EARTHSHAKER_CAST, 'Earthshaker', EARTHSHAKER_WINDUP_MS, 'Lifts both fists to shake the earth around him.',
    f'{_D8}: every third Slam is this instead: 3.5 s, then the circle round him (219793). Not kickable. V VD_SLAM. '
    'Registry tag 711.',
    icon=_ICON_TRAMPLE, visual=VD_SLAM, school=School.NATURE,
)

earthshaker_hit_219793 = resolve_copy(
    SPELL_EARTHSHAKER_HIT, 'Earthshaker', School.NATURE, 'The earth heaves.',
    f'{_D8}: 8 yd + 1 a stack round him (a RunOut from him, the tank and the melee run out and back): as the Slam, '
    '40% (heroic 60% + 10% a stack) and Weakened. Heroic: every Living Vine inside is cut. Copy of the resolve spell '
    '(Nature).',
    icon=_ICON_TRAMPLE,
)

shake_hit_219794 = resolve_copy(
    SPELL_SHAKE_HIT, 'Tremor', School.NATURE, 'The cavern shakes.',
    f'{_D8}: with every Slam and Earthshaker, everyone on his floor: 4% of the reference row plus 25% of that a stack '
    '(4%, 5%, 6% ... 12% at the normal cap), unavoidable, no Weakened (DungeonKit::RegistryHit, tag 715). Copy of the '
    'resolve spell (Nature).',
    icon=_ICON_TRAMPLE,
)

# --- Grasping Vines ---------------------------------------------------------------------------------------------------

vines_hit_219795 = resolve_copy(
    SPELL_VINES_HIT, 'Grasping Vines', School.NATURE, 'Vines burst from the ground.',
    f'{_D8}: at 6 s, then every 12 s, a 4 yd circle under 2 (heroic 3) random players, the tank included, 2 s: 20% '
    '(heroic 50%) of the reference row, Weakened and the 2 s root 219796; each player caught gives him a stack of '
    'Overgrowth. Heroic: every circle leaves a Living Vine. Replaces the stock 10 s root and knockdown (8142). Copy of '
    'the resolve spell (Nature); V VD_VINES (SV 838). Registry tag 712.',
    icon=_ICON_ROOTS, visual=VD_VINES,
)

vines_root_219796 = spell(
    id=SPELL_VINES_ROOT, name='Grasping Vines', school=School.NATURE, dispel=_DISPEL_MAGIC, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=VINES_ROOT_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_ROOT, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_ROOTS,
    notes=f'{_D8}: the caught player\'s 2 s root (the registry\'s rider): being held in front of the next Slam is the '
          'danger. Magic: a dispel is a reward (s7 #28 A); no boss data lists it (the spec). V VD_VINES (SV 838).',
    raw_overrides=kit_raw('Rooted by the vines.', 'Rooted.', instant=True, SpellVisualID_1=VD_VINES,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

vine_mark_219801 = spell(
    id=SPELL_VINE_MARK, name='Taking Root', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=VINE_MARK_LEAD_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_ROOTS,
    notes=f'{_D8}, heroic (designer question 1): the players the next Grasping Vines will name, 3 s ahead, each with a '
          'Spot inside his reach in front of him (tag 713), so their vines land where his Slam can cut them. A DUMMY '
          'with no handler (the script holds the names: a dispel changes nothing). V SHIPPED_KEENED_SKULL (a debuff '
          'mark over the head).',
    raw_overrides=kit_raw('Vines will burst from the ground under you.',
                          'Vines will burst from under you. Stand where his fists reach, then step out.',
                          instant=True, SpellVisualID_1=SHIPPED_KEENED_SKULL, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

# --- Overgrowth -------------------------------------------------------------------------------------------------------

overgrowth_219797 = spell(
    id=SPELL_OVERGROWTH, name='Overgrowth', school=School.NATURE, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=_FOREVER_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_BARKSKIN,
    notes=f'{_D8}: the stack count on him (DungeonKit::AddStacks; reasserted each second, rule 25). Normal: a stack '
          'every 20 s and one a catch or a drag, cap 8. Heroic: no cap (the technical ceiling 200): a vine gives one '
          'as it takes root and one every 10 s it lives, a catch one, a drag two; a Slam or Earthshaker strips one a '
          'vine cut and one more. A DUMMY: the script sets his reach (+1 yd a stack), his size (x1.05 a stack, at most '
          'x2.5) and the shake (+25% a stack). Not dispellable or purgeable.',
    raw_overrides=kit_raw('Everything his vines catch feeds him.', 'Larger and reaching farther with every stack.',
                          instant=True, CumulativeAura=OVERGROWTH_CEILING, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- the looks --------------------------------------------------------------------------------------------------------

feed_beam_219798 = _look_aura(
    SPELL_FEED_BEAM, 'Feeding Vine', VD_FEED, _FOREVER_MS,
    f'{_D8}, heroic: a Living Vine\'s channel on him for its life (triggered; the script re-casts it after a break). '
    'V VD_FEED (Dire Maul\'s thin vine beam, SV 94005). Look only: the script counts the feeding. Unconfirmed in game.',
    channel=True,
)

drag_beam_219799 = _look_aura(
    SPELL_DRAG_BEAM, 'Grasping Drag', VD_DRAG, DRAG_BEAM_MS,
    f'{_D8}: Lumbering: his target out of his reach 4 s is dragged to his feet (DungeonKit::JumpTo with this look, '
    'cast by Verdan on the player) and he gains a stack (heroic two). V VD_DRAG (Dire Maul\'s thick vine beam, SV '
    '94006). Look only. Unconfirmed in game.',
)

prune_look_219800 = self_visual(
    SPELL_PRUNE_LOOK, 'Pruned', VD_PRUNE,
    f'{_D8}, heroic Prune: a Living Vine cut by a Slam or Earthshaker (with ONESHOT_SUBMERGE 374, then it goes). V '
    'VD_PRUNE (the shipped splinter burst, SV 90344). Visual only.',
    icon=_ICON_ROOTS, school=School.NATURE,
)
