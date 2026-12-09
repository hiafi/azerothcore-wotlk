"""
Wailing Caverns build WP-S0: the instance's own ids (.agents/plans/wailing-caverns-build/
wailing-caverns-build.HANDOFF.md s3.2, s3.3, s3.7, s7 #12 A, #13 A, #16 A, #17 A, rule 84). The shared slice 219400-219439 (kSpellsShared of
modules/mod-dungeon-bosses src/WailingCaverns/WailingCavernsRework.h) is S0's, then the orchestrator's:

  219400         reserved: a script-applied Weakened copy (rule 22), if a WP needs one beyond the registry's own
  219401         Nightmare Fragment: the group marker (stacks = the Fragments killed, 1 to 4; heroic). The instance puts
                 it on every player at each kill and again on entering (rule 79, s3.7)
  219402         Owl Form (the Disciple's): Owl Form 8153's copy (rule 84): the Wailing Caverns owl look (TRANSFORM to
                 creature 5918) and +150% speed, no cast; the instance puts it on him for the flight (s3.2 item 2)
  219403         Naralex's Awakening (the Disciple's): 6271's copy (rule 84) as D9's 10 s ritual: stun on himself (the
                 channel pose, SV 274) and the stock 1 s trigger of 8136 (its visual at the stock destination)
  219404         Slow Fall (the way down): Slow Fall 130's copy (FEATHER_FALL, no fall damage) for 15 s at the shaft's
                 top (s7 #17 A)
  219405-219439  spare (the stock gossip's Mark of the Wild is not part of the rework: not copied)

Creatures (S0 and KT-WC, WailingCavernsRework.h WailingCavernsCreatures):

  301750  Dream Portal Anchor    the bots' Soak anchor on a Dream Portal (DungeonKit::ObjectJobs anchorEntry): a plain
                                 stalker (KIT_HELPER, the invisible stalker display)
  301751  Dream Stalker          a plain stalker KT-WC and the lords summon in phase 2: a dream-only shape's owner
  301752  Waking Dream Stalker   the same in phase 3: a both-world shape's owner (rule 78)
  301753  Ledge Stalker          reserved by S0 (the ledge helper needs no unit today)
  301754  Fragment of Nightmare  heroic only, phase 2 (KT-WC's helper summons it 15 yd from the portal's arrival): a
                                 passive level 60 body of 30,000 (its carried health is the instance's), the red wisp
                                 (V: CDI 20594 at 2.0, s10 #27 A amended), selectable and attackable by dreamers, no
                                 loot, no XP, never a bot's target (s7 #12 A: no registry entry names it)

The gossip menus 5300061-5300063, their npc_text 900120-900122 and the shared GO templates 301540 (the Dream Portal) and
301541 (the Nightmare Portal) are the S0 rev's (data/sql/updates/pending_db_world/rev_skeleton_wailing_caverns.sql).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR1_NO_THREAT
from lib.dsl.registry import creature_model, creature_template, spell

from ._common import (
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    FACTION_FANG,
    FLAGS_EXTRA_NO_XP,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TYPE_NOT_SPECIFIED,
    kit_raw,
)
from ._visuals import DISPLAY_FRAGMENT, DISPLAY_INVISIBLE_STALKER, FRAGMENT_SCALE

_S0 = 'Wailing Caverns build, the shared slice'
_ATTR0_NO_AURA_CANCEL = 0x80000000
_ATTR5_DO_NOT_DISPLAY_DURATION = 0x00000400
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_AURA_FEATHER_FALL = 105                # SPELL_AURA_FEATHER_FALL (SpellAuraDefines.h)

# Stock icons and visuals of the spells copied (Spell.dbc, read 2026-12-08).
_ICON_NIGHTMARE = 44                    # Naralex's Nightmare 7967
_ICON_OWL_FORM = 112                    # Owl Form 8153
_ICON_AWAKENING = 100                   # Naralex's Awakening 6271
_ICON_SLOW_FALL = 505                   # Slow Fall 130
_SV_OWL_FORM = 653
_SV_AWAKENING = 274
_SV_SLOW_FALL = 63
_CREATURE_OWL = 5918                    # Owl Form 8153's TRANSFORM (EffectMiscValue_1)
_SPELL_AWAKENING_PULSE = 8136           # Naralex's Awakening's stock 1 s trigger (a dummy at its stock destination)

NIGHTMARE_FRAGMENT = 219401
DISCIPLE_OWL_FORM = 219402
DISCIPLE_AWAKENING = 219403
LEDGE_SLOW_FALL = 219404

FRAGMENT_MARKER_STACKS = 4              # WailingCavernsRework.h kLordCount
AWAKENING_MS = 10000                    # ruling 54: the 10 s channel
SLOW_FALL_MS = 15000                    # WailingCavernsRework.h kSlowFallMs

DREAM_PORTAL_ANCHOR = 301750
DREAM_STALKER = 301751
BOTH_WORLDS_STALKER = 301752
LEDGE_STALKER = 301753
FRAGMENT_OF_NIGHTMARE = 301754

nightmare_fragment_219401 = spell(
    id=NIGHTMARE_FRAGMENT, name='Nightmare Fragment', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_NIGHTMARE,
    notes=f'{_S0}, s3.7, rule 79: the group marker of the Fragments of Nightmare killed in the fang lords\' heroic '
          'dreams (stacks 1 to 4, CumulativeAura 4). The instance AddAuras it on every player at each kill and again '
          'on entering the map (heroic only; normal never shows it) and sets the stack count from its saved count. '
          'No handler; gone on a map change (the instance puts it back on entering). At 4 the Disciple offers "Wake '
          'him all at once."',
    raw_overrides=kit_raw('', 'Fragments of Nightmare taken from the fang lords\' dreams. At four, the Disciple can '
                          'wake Naralex all at once.', instant=True, CumulativeAura=FRAGMENT_MARKER_STACKS,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AttributesEx5=_ATTR5_DO_NOT_DISPLAY_DURATION,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

disciple_owl_form_219402 = spell(
    id=DISCIPLE_OWL_FORM, name='Owl Form', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.TRANSFORM, misc_value=_CREATURE_OWL,
                    implicit_target_a=TARGET_UNIT_CASTER),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_INCREASE_SPEED, base_points=149,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_OWL_FORM,
    notes=f'{_S0}, s3.2 item 2, rule 84 (ruling 54: he flies ahead in Owl Form): Owl Form 8153\'s copy, its two '
          'effects as stock (TRANSFORM to creature 5918, the owl; +150% speed, BasePoints 149 + DieSides 1) and its '
          'visual SV 653, with no 5 s cast. The instance AddAuras it on the Disciple of Naralex at the fourth fang '
          'lord\'s DONE, flies him a straight line to the ritual spot (SetCanFly, a MovePoint) and removes it when he '
          'lands (arrival or the 20 s watchdog). Never on a player.',
    raw_overrides=kit_raw('', 'Owl Form.', instant=True, SpellVisualID_1=_SV_OWL_FORM, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

disciple_awakening_219403 = spell(
    id=DISCIPLE_AWAKENING, name='Naralex\'s Awakening', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=AWAKENING_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_STUN, implicit_target_a=TARGET_UNIT_CASTER),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_TRIGGER_SPELL, amplitude=1000,
                    trigger_spell=_SPELL_AWAKENING_PULSE, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_AWAKENING,
    notes=f'{_S0}, ruling 54, rule 84: Naralex\'s Awakening 6271\'s copy as D9\'s 10 s ritual (the stock aura is '
          'permanent): the stun on himself (his channel pose, SV 274) and the stock 1 s trigger of 8136 (a dummy, its '
          'visual at its stock destination), 10 s. D9 AddAuras it on the Disciple at "Wake him." while he is '
          'UNIT_FLAG_NON_ATTACKABLE; not interruptible (an aura, not a cast). Never on a player.',
    raw_overrides=kit_raw('', 'Performing the awakening ritual.', instant=True, SpellVisualID_1=_SV_AWAKENING,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

ledge_slow_fall_219404 = spell(
    id=LEDGE_SLOW_FALL, name='Slow Fall', school=School.ARCANE, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=SLOW_FALL_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=_AURA_FEATHER_FALL, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_SLOW_FALL,
    notes=f'{_S0}, s3.2 item 6, s7 #17 A (the way down): Slow Fall 130\'s copy (FEATHER_FALL; Player::HandleFall '
          'skips the fall damage under it), its visual SV 63, no reagent, no mana, 15 s, not cancelable, not '
          'dispellable. The instance AddAuras it on anyone within 3 yd of the shaft\'s top behind Verdan (the shaft '
          'mouth or DC\'s lip, NM "The island"), and on the group\'s bots it brings down once a member reaches the '
          'pool. Gone on a map change.',
    raw_overrides=kit_raw('', 'Slow Fall: falling slowly.', instant=True, SpellVisualID_1=_SV_SLOW_FALL,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

# --- creatures -------------------------------------------------------------------------------------------------------

_STALKER = {**KIT_HELPER, 'minlevel': 20, 'maxlevel': 20, 'rank': 0, 'unit_class': 1, 'type': TYPE_NOT_SPECIFIED}

dream_portal_anchor_301750 = creature_template(DREAM_PORTAL_ANCHOR, 'Dream Portal Anchor', **_STALKER)
dream_stalker_301751 = creature_template(DREAM_STALKER, 'Dream Stalker', **_STALKER)
both_worlds_stalker_301752 = creature_template(BOTH_WORLDS_STALKER, 'Waking Dream Stalker', **_STALKER)
ledge_stalker_301753 = creature_template(LEDGE_STALKER, 'Ledge Stalker', **_STALKER)
for _stalker in (DREAM_PORTAL_ANCHOR, DREAM_STALKER, BOTH_WORLDS_STALKER, LEDGE_STALKER):
    creature_model(_stalker, display_id=DISPLAY_INVISIBLE_STALKER)

# The Fragment of Nightmare: a heroic-only level 60 body (no heroic copy), 30,000 health on the warrior base 3,052
# (HealthModifier 9.83: ceil 30,002; KT-WC's helper sets the carried health at the summon), passive, rooted by its
# script, no melee, no loot, no XP; faction 270 so dreamers can attack it. Its AI is KT-WC's carried unit
# (DungeonKitDream.h kCarriedUnitScript); RegenHealth 0 so an evade never refills it.
fragment_of_nightmare_301754 = creature_template(
    FRAGMENT_OF_NIGHTMARE, 'Fragment of Nightmare', **{
        **KIT_HELPER, 'faction': FACTION_FANG, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1,
        'type': TYPE_NOT_SPECIFIED, 'unit_flags': 0, 'flags_extra': FLAGS_EXTRA_NO_XP, 'HealthModifier': 9.83,
        'DamageModifier': 0.0, 'speed_walk': 1.0, 'speed_run': 1.0,
        'ScriptName': 'npc_dungeon_kit_carried_unit', 'RegenHealth': 0,
    },
)
creature_model(FRAGMENT_OF_NIGHTMARE, display_id=DISPLAY_FRAGMENT, scale=FRAGMENT_SCALE)
