"""
Classless enchants: rows no single enchant owns (ids 228340-228379 and creatures 300390-300399, `source/ids.yaml`
mystic_enchants_4). C++ side: `MysticEnchants::ShadowClone` (`EnchantShadowClone.h`).

- Creature 300390: the Shadow, a clone of the player (stage W10). Akaari's Echo's clone 300350 with its own entry: not
  attackable, not selectable. Its look and weapons are copied from the player at the summon.
- Creatures 300391 and 300392: the looks of Serpent Form and Worgen Form (stage W11, `kit.cat_form`). Never spawned: the
  form's transform reads their display only (not their scale). 90330 is the Sethrak of build_patch_f.py, 26789 stock.
- 228340: the shadow tint on the clone, for as long as it stands (Akaari's Echo's 204163 lasts 2 sec).
- 228341: the clone's thrown dagger. Only a missile: the player casts the real hit.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import creature_model, creature_template, custom_attr, spell

SPELL_SHADOW_TINT = 228340
SPELL_SHADOW_THROW = 228341
NPC_SHADOW = 300390

TARGET_UNIT_TARGET_ANY = 25
VISUAL_SHADOWFORM = 3619        # its state kit
VISUAL_THROWN_DAGGER = 11844    # missile Thrown_1H_Dagger_A_01, a throw animation, an impact
THROW_SPEED = 40.0

shadow_tint_228340 = spell(
    id=SPELL_SHADOW_TINT, name='Shadow', school=School.SHADOW, attributes=kit.ATTR0_NO_AURA_CANCEL, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[kit.self_aura(AuraType.DUMMY, 0)], spell_icon_id=kit.ICON_PLACEHOLDER,
    notes='Classless enchants W10, the Shadow clone 300390: its shadowy look (Shadowform\'s state kit), added by '
          'MysticEnchants::ShadowClone::Summon. Goes with the clone.',
    raw_overrides=kit_raw('A shadow copy.', 'Shadowy.', instant=True, DurationIndex=kit.DURATION_INFINITE,
                          SpellVisualID_1=VISUAL_SHADOWFORM),
)
custom_attr(shadow_tint_228340, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

shadow_throw_228341 = spell(
    id=SPELL_SHADOW_THROW, name='Shadow Throw', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=kit.RANGE_ANY,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=kit.ICON_PLACEHOLDER,
    notes='Classless enchants W10, the Shadow clone 300390: the look of a thrown dagger, cast by the clone through '
          'MysticEnchants::ShadowClone::Throw. No effect, threat, combat or proc; the player casts the real hit.',
    raw_overrides=kit_raw(
        'Throws a dagger.', instant=True, AttributesEx=kit.ATTR1_NO_THREAT,
        AttributesEx2=kit.ATTR2_IGNORE_LINE_OF_SIGHT | kit.ATTR2_CANT_CRIT,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS | kit.ATTR3_SUPPRESS_TARGET_PROCS | kit.ATTR3_ALWAYS_HIT,
        Speed=THROW_SPEED, SpellVisualID_1=VISUAL_THROWN_DAGGER),
)

# The columns of Akaari's Clone 300350 (source/classes/rogue/rogue_subtlety.py).
shadow_300390 = creature_template(
    NPC_SHADOW, 'Shadow', minlevel=60, maxlevel=60, exp=2, faction=31, speed_walk=1.0, speed_run=1.14286,
    detection_range=20.0, DamageModifier=1.0, BaseAttackTime=2000, RangeAttackTime=2000, unit_class=8,
    unit_flags=33554434, unit_flags2=2048, type=7, type_flags=16777216, HoverHeight=1.0, HealthModifier=0.4,
    RegenHealth=1, flags_extra=0, npcflag=0, AIName='', ScriptName='',
)
creature_model(NPC_SHADOW, display_id=11686, scale=1.0, idx=0, probability=1.0)

DISPLAY_SETHRAK = 90330     # data/sql/updates/pending_db_world/rev_visuals_serpent_form.sql, patch-F and patch-M
DISPLAY_WORGEN = 26789


def _look(entry: int, name: str, display: int):
    # No trigger flag in flags_extra: ObjectMgr::ChooseDisplayId would give the invisible model instead.
    row = creature_template(
        entry, name, minlevel=60, maxlevel=60, exp=2, faction=31, speed_walk=1.0, speed_run=1.14286,
        detection_range=20.0, DamageModifier=1.0, BaseAttackTime=2000, RangeAttackTime=2000, unit_class=1,
        unit_flags=33554434, unit_flags2=2048, type=7, type_flags=16777216, HoverHeight=1.0, HealthModifier=0.4,
        RegenHealth=1, flags_extra=0, npcflag=0, AIName='', ScriptName='',
    )
    creature_model(entry, display_id=display, scale=1.0, idx=0, probability=1.0)
    return row


serpent_look_300391 = _look(kit.NPC_SERPENT_LOOK, 'Serpent Form', DISPLAY_SETHRAK)
worgen_look_300392 = _look(kit.NPC_WORGEN_LOOK, 'Worgen Form', DISPLAY_WORGEN)
