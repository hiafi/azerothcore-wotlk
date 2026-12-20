"""
Sunken Temple build WP-S0: the instance's own rows (.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md
s3.2, rule 149, s7 #5). The instance slice 224500-224509 of kSpellsInstance (modules/mod-dungeon-bosses
src/SunkenTemple/SunkenTempleRework.h) is S0's, then the orchestrator's; Q has 224510-224559.

  224500  Jammal'an and Ogom   encounter 488's credit: a server-side DUMMY never cast; when the second of the two
                               dies (slot 3 DONE, D4 writes it) the instance credits it
                               (DungeonKit::CreditEncounterBySpell), and source/world/dungeons/sunken_temple.py
                               re-points the stock row 488 (bit 3) to it (creditType 1)
  224501-224509 spare.

  302124  Sleeping Dreamer     KT-ST's request 1 (STAGE-KT-ST report): the dreamer's stand-in DreamStandIns summons in
                               the awake world (D3's Wake Up; StandInSpec::entry). Never a target: faction 35, not
                               attackable, not selectable; no ScriptName (the kit drives it), no loot, no XP; the kit
                               mirrors the dreamer's display at the summon, so the model below is only a fallback.

ObjectMgr::LoadInstanceEncounters only needs the spell to exist (the Scarlet Monastery 212300 precedent).
"""

from lib.dsl import RANGE_SELF, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR1_NO_THREAT
from lib.dsl.registry import creature_model, creature_template, spell

from ._common import (
    ATTR4_NO_CAST_LOG,
    NPC_SLEEPING_DREAMER,
    SPELL_JAMMALAN_CREDIT,
    TARGET_UNIT_CASTER,
    TYPE_HUMANOID,
    kit_creature,
    kit_helper,
    kit_raw,
)

_SD = "Sunken Temple build WP-S0 (the instance)"
_ICON_GENERIC = 1

credit_224500 = spell(
    id=SPELL_JAMMALAN_CREDIT, name="Jammal'an and Ogom", school=School.NORMAL, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_GENERIC,
    notes=f'{_SD}: encounter 488\'s credit. Never cast: when the second of Jammal\'an and Ogom dies (slot 3 DONE, rule '
          f'149) the instance credits it (DungeonKit::CreditEncounterBySpell, spell {SPELL_JAMMALAN_CREDIT}), and the '
          're-pointed instance_encounters row 488 names it (creditType 1). ObjectMgr::LoadInstanceEncounters only '
          'needs the spell to exist. No effect.',
    raw_overrides=kit_raw('', instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# The stand-in's level: the dreamers' (49-50). It never fights; the level only sizes its health bar if one shows.
_STAND_IN_LEVEL = 50
# Atal'ai Deathwalker 5271's first model (creature_template_model, SELECT 2026-12-19): a stock humanoid fallback.
_STAND_IN_DISPLAY = 4773

sleeping_dreamer_302124 = creature_template(
    NPC_SLEEPING_DREAMER, 'Sleeping Dreamer',
    **kit_helper(kit_creature(faction=35, type=TYPE_HUMANOID), faction=35, minlevel=_STAND_IN_LEVEL,
                 maxlevel=_STAND_IN_LEVEL, rank=0, unit_class=1, ScriptName=''),
)
creature_model(NPC_SLEEPING_DREAMER, display_id=_STAND_IN_DISPLAY)
