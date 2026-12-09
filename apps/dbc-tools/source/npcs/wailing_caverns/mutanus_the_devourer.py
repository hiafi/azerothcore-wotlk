"""
Wailing Caverns build D9, Mutanus the Devourer (3654) with the reworked Naralex awakening
(.agents/plans/wailing-caverns-build/wailing-caverns-build.HANDOFF.md s3.5 D9 digest and the kick table, s3.6, s3.7,
s3.9 rows 1 and 9, s3.10 MU, s7 #9 A, #10 A, #12 A, #13 A, #18 A, #27 A; build spec docs/dungeons/wailing-caverns-
rework.md "## Mutanus the Devourer"). WP-D9 owns this file: its spells (the slice 219830-219889, kSpellsMutanus of
modules/mod-dungeon-bosses src/WailingCaverns/WailingCavernsRework.h; the C++ names are MutanusLogic.h MutanusSpells,
pinned both sides by tests/wailing_caverns_mutanus_test.cpp and lib/test_wailing_caverns_mutanus.py), its units
301810-301813 and the four bindings below (WP-S0 wrote them; D9 extended the ectoplasm's call). The texts and the dream
thorn's GO template are the core SQL rev rev_mutanus_wailing_caverns.sql; S0's rev drops the stock SmartAI of all four
and the action lists 367800 / 367900.

- 3654 Mutanus: WP-S0's binding (boss_columns: boss_mutanus_the_devourer_rework, SmartAI off, HealthModifier 78.52 =
  38,004 on the level 20 warrior base 484, stun immunity 1977, INSTANCE_BIND with both assist flags, detection 12),
  unchanged: the DamageModifier stays stock (s3.6). Heroic 500,000 is WP-H's override; the hard mode's 800,000 the
  script's. The Disciple's ritual summons him at his stop beside the bed.
- 3678 the Disciple of Naralex: npc_disciple_of_naralex_rework (npc_naralex_awakening_rework.cpp), SmartAI off, the
  Waiting menu 5300061 as his template menu (the AI shows the menu of the awakening's state). Faction 35 and his flags
  stay; the AI turns his gossip flag off and makes him unattackable for the ritual and the fight.
- 3679 Naralex: npc_naralex_rework, SmartAI off (faction 35, civilian, immune: stock). He wakes at Mutanus's death.
- 5763 Nightmare Ectoplasm: npc_wc_nightmare_ectoplasm (boss_mutanus_the_devourer_rework.cpp), SmartAI off (its stock
  death counter fed the old escort), HealthModifier 1.24 (601 on the level 20 warrior base 484: s3.6's 600). Passive:
  it crawls to Mutanus and he eats it. Its stock loot stays (Wailing Essence, quest 1491). Heroic 12,000 is WP-H's
  override (the script sets 12,000 / the hard mode's 15,000 until then).
- 301810 Mutanus's dream-self: CDI 4088 at scale 2 (V: DREAM_MUTANUS_SCALE) under the ghost, in phase 2 over Naralex's
  bed, not selectable or attackable (a hazard: the lunge), passive.
- 301811 Naralex's dream-self: CDI 4216 asleep under the ghost in phase 2; the dream thorns lie round him.
- 301812 Nightmare Thorn (waking, heroic): CDI 19034 (the black Lasher) at DisplayScale 1.5, a passive rooted body a
  dreamer's pull drops where they stand: 5,000 (the hard mode 6,000), withers after 20 s. A level 20 template; WP-H's
  heroic copy (level 60, 5,000), the script's fallback until then.
- 301813 Nightmare Portal: the portal's look stalker (V: MU_PORTAL, SV 15214, Valithria's red Nightmare Portal) beside
  the clickable GO 301541 while it is open. KIT_HELPER.

Spells. Registry hits are dungeon copies of the mod-boss-mechanics resolve spell. The kick table (s7 #28 A): no kickable
cast on Mutanus; Naralex's Nightmare (Shadow, the stock school), the Thundercrack and Devour wind-ups and Terrify's
cast are InterruptFlags 0 and PreventionType 0. Terrify's fear is Magic (a dispel is the reward); nothing else of his
is dispellable; Fed is not purgeable.

  219830  Naralex's Nightmare   MU1 the 2 s bar (a copy of 7967, rule 84), SV 87 cast hands only (MU_CAST)
  219831  Dream-Self            look: the ghost (SV 14991) on the two dream-selves
  219832  Pull the Thorn        MU2 a dreaming human's 1 s use of a thorn (go_wc_dwell_object)
  219833  Thorn Pulled          MU2 its hidden 2 s marker (the job's poll)
  219834  Nightmare Thorn       look: the splinters (SV 90344) on dream Naralex at each pull
  219835  Unraveling Nightmare  MU2 +10% damage taken a stack, 15 s, a stack per thorn pulled
  219836  Dream Lunge           MU3 the lunge's 60 degree cone: resolve copy (Shadow)
  219837  Fed                   MU4 +10% damage done a stack (SV 90554); normal capped at 5 by the script
  219838  Fed                   MU4 the hard mode's, +15% a stack
  219839  Devour                MU4 heroic: the 2.5 s bar (the jaws are his emote state 451)
  219840  Devour                look: the Death Grip chain (SV 10906) on each thing he drags in
  219841  Nightmare Portal      look: SV 15214 on the portal's stalker
  219842  Thundercrack          MU5 the 2 s wind-up bar (a copy of 8150, rule 84; SV 358)
  219843  Thundercrack          MU5 the circle round him: resolve copy (Nature)
  219844  Terrify               MU6 the 2 s bar (a copy of 7399, rule 84; SV 736)
  219845  Terrify               MU6 the look-away's hit: resolve copy (Shadow)
  219846  Terrify               MU6 the 2 s fear, Magic
  219847-219889 spare.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_DO_NOT_DISPLAY,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    self_visual,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    FACTION_FRIENDLY,
    FACTION_MONSTER,
    FLAGS_EXTRA_NO_XP,
    GOSSIP_MENU_WAITING,
    KIT_CREATURE,
    KIT_HELPER,
    SCRIPT_NAMES,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_HUMANOID,
    TYPE_NOT_SPECIFIED,
    boss_binding,
    heroic_entry,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    DISPLAY_INVISIBLE_STALKER,
    DISPLAY_MUTANUS,
    DISPLAY_NARALEX,
    DISPLAY_THORN_WAKING,
    DREAM_MUTANUS_SCALE,
    DW_GHOST,
    MU_CAST,
    MU_CRACK,
    MU_DEVOUR,
    MU_FED,
    MU_PORTAL,
    MU_TERRIFY,
    MU_THORN_PULL,
    WAKING_THORN_SCALE,
)

_D9 = 'Wailing Caverns build WP-D9 (Mutanus the Devourer)'

# --- constants (MutanusLogic.h; lib/test_wailing_caverns_mutanus.py pins each against the header) --------------------

MUTANUS = 3654
DISCIPLE = 3678
NARALEX = 3679
NIGHTMARE_ECTOPLASM = 5763
DREAM_MUTANUS = 301810              # NPC_DREAM_MUTANUS
DREAM_NARALEX = 301811              # NPC_DREAM_NARALEX
NIGHTMARE_THORN = 301812            # NPC_NIGHTMARE_THORN
NIGHTMARE_PORTAL = 301813           # NPC_NIGHTMARE_PORTAL
GO_DREAM_THORN = 301554             # the rev's gameobject_template (in the dream, usable)
HELPER_LEVEL = 20
ECTOPLASM_HEALTH_MODIFIER = 1.24    # 601 on 484 (s3.6: 600; WailingCavernsRework.h Health::kNightmareEctoplasm)

SPELL_NARALEX_NIGHTMARE = 219830
SPELL_DREAM_SELF = 219831
SPELL_PULL_THORN = 219832
SPELL_THORN_PULLED = 219833
SPELL_THORN_PULL_LOOK = 219834
SPELL_UNRAVELING = 219835
SPELL_DREAM_LUNGE = 219836
SPELL_FED = 219837
SPELL_FED_HARD_MODE = 219838
SPELL_DEVOUR = 219839
SPELL_DEVOUR_PULL = 219840
SPELL_NIGHTMARE_PORTAL = 219841
SPELL_THUNDERCRACK = 219842
SPELL_THUNDERCRACK_HIT = 219843
SPELL_TERRIFY = 219844
SPELL_TERRIFY_HIT = 219845
SPELL_TERRIFY_FEAR = 219846
MUTANUS_SPELLS = (219830, 219889)   # WailingCavernsRework.h kSpellsMutanus

NIGHTMARE_CAST_MS = 2000            # Tune::kNightmareCastMs
THORN_USE_MS = 1000                 # Tune::kThornUseMs (the bots' held Soak matches)
THORN_MARKER_MS = 2000              # Tune::kThornMarkerMs
UNRAVEL_PCT = 10                    # Tune::kUnravelPct
UNRAVEL_MS = 15000                  # Tune::kUnravelMs
FED_PCT = 10                        # Tune::kFedPct normal / heroic
FED_HARD_MODE_PCT = 15              # Tune::kFedPct hard mode
STACK_LIMIT = 255                   # the client's counter (the script caps normal Fed at 5)
DEVOUR_CAST_MS = 2500               # Tune::kDevourCastMs
CRACK_WINDUP_MS = 2000              # Tune::kCrackWindupMs
TERRIFY_CAST_MS = 2000              # Tune::kTerrifyCastMs
FEAR_MS = 2000                      # Tune::kFearMs

_DISPEL_MAGIC = 1
_DEFENSE_MAGIC = 1
_MECHANIC_FEAR = 5
_SCHOOL_MASK_ALL = 127
_INTERRUPT_MOVE_INTERRUPT = 13      # InterruptFlags: movement, the interrupt, the auto attack (no pushback)
_ATTR0_NO_AURA_CANCEL = 0x80000000
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000  # a finished bar leaves his swing alone (s3.5)
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_SCRIPT_PCT = 'a percent aura, not a damage effect'

# Stock icons (Spell.dbc SpellIconID of the named spell, read from the stock client 2026-12-08)
_ICON_NIGHTMARE = 44                # Naralex's Nightmare 7967 (and Druid's Slumber)
_ICON_THORNS = 53                   # Thorns 467
_ICON_SHADOW_WEAVING = 9            # Shadow Weaving 15258
_ICON_THRASH = 108                  # Thrash 3391
_ICON_CANNIBALIZE = 146             # Cannibalize 20577
_ICON_MANGLE = 2312                 # Mangle (Cat) 33876
_ICON_DEATH_GRIP = 2723             # Death Grip 49576
_ICON_THUNDERCRACK = 199            # Thundercrack 8150
_ICON_TERRIFY = 201                 # Terrify 7399

_RAW_BAR = dict(
    AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
    AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
)

# --- the bindings (S0's calls, D9's additions) ----------------------------------------------------------------------

mutanus_the_devourer_3654 = creature_template_columns(MUTANUS, **boss_binding(MUTANUS))
disciple_of_naralex_3678 = creature_template_columns(
    DISCIPLE, ScriptName=SCRIPT_NAMES[DISCIPLE], AIName='', gossip_menu_id=GOSSIP_MENU_WAITING,
)
naralex_3679 = creature_template_columns(NARALEX, ScriptName=SCRIPT_NAMES[NARALEX], AIName='')
nightmare_ectoplasm_5763 = creature_template_columns(
    NIGHTMARE_ECTOPLASM, AIName='', ScriptName='npc_wc_nightmare_ectoplasm',
    HealthModifier=ECTOPLASM_HEALTH_MODIFIER,
)

# --- the units ------------------------------------------------------------------------------------------------------


def _dream_self(entry: int, name: str, display: int, faction: int, scale: float):
    """A dream-self: visible to dreamers only (the script puts it in phase 2), never selectable or attackable, no melee,
    no loot, no XP (KIT_HELPER's columns with the boss's own look)."""
    row = creature_template(
        entry, name, **{**KIT_HELPER, 'faction': faction, 'type': TYPE_HUMANOID, 'minlevel': HELPER_LEVEL,
                        'maxlevel': HELPER_LEVEL, 'rank': 0, 'unit_class': 1},
    )
    creature_model(entry, display_id=display, scale=scale)
    return row


dream_mutanus_301810 = _dream_self(DREAM_MUTANUS, 'Mutanus the Devourer', DISPLAY_MUTANUS, FACTION_MONSTER,
                                   DREAM_MUTANUS_SCALE)
dream_naralex_301811 = _dream_self(DREAM_NARALEX, 'Naralex', DISPLAY_NARALEX, FACTION_FRIENDLY, 1.0)

nightmare_thorn_301812 = creature_template(
    NIGHTMARE_THORN, 'Nightmare Thorn', **{
        **KIT_CREATURE, 'faction': FACTION_MONSTER, 'type': TYPE_NOT_SPECIFIED, 'minlevel': HELPER_LEVEL,
        'maxlevel': HELPER_LEVEL, 'rank': 0, 'unit_class': 1, 'HealthModifier': 1.0, 'DamageModifier': 0.0,
        'detection_range': 0.0, 'speed_walk': 1.0, 'speed_run': 1.0, 'RegenHealth': 0, 'lootid': 0,
        'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0, 'maxgold': 0, 'flags_extra': FLAGS_EXTRA_NO_XP,
        'ScriptName': 'npc_wc_nightmare_thorn', 'difficulty_entry_1': heroic_entry(NIGHTMARE_THORN),
    },
)
creature_model(NIGHTMARE_THORN, display_id=DISPLAY_THORN_WAKING, scale=WAKING_THORN_SCALE)

nightmare_portal_301813 = creature_template(
    NIGHTMARE_PORTAL, 'Nightmare Portal', **{
        **KIT_HELPER, 'minlevel': HELPER_LEVEL, 'maxlevel': HELPER_LEVEL, 'rank': 0, 'unit_class': 1,
        'type': TYPE_NOT_SPECIFIED,
    },
)
creature_model(NIGHTMARE_PORTAL, display_id=DISPLAY_INVISIBLE_STALKER)


# --- helpers --------------------------------------------------------------------------------------------------------

def _must_land_bar(spell_id: int, name: str, school: School, cast_ms: int, desc: str, notes: str, *, icon: int,
                   visual: int = 0):
    """A bar that must land (s7 #28 A): InterruptFlags 0 and PreventionType 0, so neither a kick nor a silence stops
    it; DefenseType 0; no effect of its own (the script and the registry land the mechanic at its end); his swing is
    left alone (DO_NOT_RESET_COMBAT_TIMERS)."""
    raw = kit_raw(desc, InterruptFlags=0, PreventionType=0, DefenseType=0, **_RAW_BAR)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _look(spell_id: int, name: str, visual: int, notes: str, *, icon: int):
    """A State look a unit wears on itself for its life: a DUMMY aura, no dispel, DO_NOT_DISPLAY."""
    return spell(
        id=spell_id, name=name, school=School.SHADOW, dispel=0, mechanic=0,
        attributes=ATTR0_NO_IMMUNITIES | ATTR0_DO_NOT_DISPLAY, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _fed(spell_id: int, pct: int, notes: str):
    """Fed: +pct% damage done a stack (SPELL_AURA_MOD_DAMAGE_PERCENT_DONE, every school: his melee; his registry hits
    ignore caster modifiers), SV 90554 (V: MU_FED), the client's counter 255 (the script caps normal at 5). Not
    purgeable; gone on his reset, evade or death."""
    return spell(
        id=spell_id, name='Fed', school=School.SHADOW, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE,
                        base_points=pct - 1, die_sides=1, misc_value=_SCHOOL_MASK_ALL,
                        implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_SCRIPT_PCT)],
        spell_icon_id=_ICON_CANNIBALIZE, notes=notes,
        raw_overrides=kit_raw('Damage dealt increased by $s1%.', 'Damage dealt increased by $s1% per application.',
                              instant=True, CumulativeAura=STACK_LIMIT, SpellVisualID_1=MU_FED,
                              AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
    )


# --- MU1 Naralex's Nightmare and the dream-selves ------------------------------------------------------------------

naralex_nightmare_219830 = _must_land_bar(
    SPELL_NARALEX_NIGHTMARE, "Naralex's Nightmare", School.SHADOW, NIGHTMARE_CAST_MS,
    'Naralex thrashes as the nightmare takes root in him.',
    f'{_D9}, MU1: a copy of 7967 (rule 84) that sleeps nobody: the 2 s bar at 15 s and every 30 s; at its end 3 '
    '(heroic 6, +1 per thing he has eaten) Nightmare Thorns grow on dream Naralex, the Disciple opens the red '
    'Nightmare Portal by the bed (1 / 2 places, 10 s; a dream up to 12 s) and one Nightmare Ectoplasm spills from '
    'the bed. Never interruptible: InterruptFlags 0, PreventionType 0, Shadow (the stock school). SV 87 (MU_CAST: '
    'cast hands only, never a State; the murloc has no cast animation, VR flag 15).',
    icon=_ICON_NIGHTMARE, visual=MU_CAST)

dream_self_219831 = _look(
    SPELL_DREAM_SELF, 'Dream-Self', DW_GHOST,
    f'{_D9}, MU1 / MU3: the ghost on Mutanus\'s dream-self 301810 and Naralex\'s 301811 in phase 2 (V: DW_GHOST, SV '
    '14991, Dream State\'s green ghost). Look only; never Fitful Dream\'s sleep pose.',
    icon=_ICON_NIGHTMARE)

nightmare_portal_219841 = _look(
    SPELL_NIGHTMARE_PORTAL, 'Nightmare Portal', MU_PORTAL,
    f'{_D9}, MU1: Valithria\'s red Nightmare Portal (V: MU_PORTAL, SV 15214, s7 #27 A) on the stalker 301813 beside '
    'the clickable GO 301541 while the portal is open. Look only.',
    icon=_ICON_NIGHTMARE)

# --- MU2 the thorns ------------------------------------------------------------------------------------------------

pull_the_thorn_219832 = spell(
    id=SPELL_PULL_THORN, name='Pull the Thorn', school=School.NATURE, dispel=0, mechanic=0, attributes=0,
    cast_time_ms=THORN_USE_MS, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
    range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.TRIGGER_SPELL, trigger_spell=SPELL_THORN_PULLED,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_THORNS,
    notes=f'{_D9}, MU2: a dreaming human\'s 1 s use of a Nightmare Thorn on dream Naralex (GO 301554, '
          'go_wc_dwell_object, a DungeonKit::JobObjectAI armed by the fight\'s ObjectJobs, made a dream job by '
          'FangLordDream.h DreamJob): cast on themselves, not triggered, the bar shows; moving or an interrupt breaks '
          'it, damage never pushes it back (InterruptFlags 13). Finished, it triggers the marker 219833; the job\'s '
          'poll finds it within 5 yd of the thorn. Each pull: Mutanus takes 10% more for 15 s (219835); the last '
          'one wakes the dreamers clean; heroic, the thorn drops where its dreamer stands (301812). Dreaming bots '
          'hold a 1 s Soak at the thorn instead (tag 723). Pythas\'s Plant the Rod 219630 is the pattern.',
    raw_overrides=kit_raw('Pull a thorn of the nightmare from Naralex.', InterruptFlags=_INTERRUPT_MOVE_INTERRUPT,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

thorn_pulled_219833 = spell(
    id=SPELL_THORN_PULLED, name='Thorn Pulled', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_DO_NOT_DISPLAY | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=THORN_MARKER_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_THORNS,
    notes=f'{_D9}, MU2: the hidden 2 s DUMMY marker a finished Pull the Thorn 219832 leaves on the player. '
          'DungeonKit::ObjectJobs polls it every 250 ms on the thorn\'s users and removes it when it counts the '
          'job. No effect, not shown.',
    raw_overrides=kit_raw(instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

thorn_pull_look_219834 = self_visual(
    SPELL_THORN_PULL_LOOK, 'Nightmare Thorn', MU_THORN_PULL,
    f'{_D9}, MU2: the splinters of a pulled thorn (V: MU_THORN_PULL, SV 90344, the Deadmines splinter burst), cast '
    'by dream Naralex 301811 on himself in the dream at each pull. Look only.',
    icon=_ICON_THORNS, school=School.NATURE)

unraveling_219835 = spell(
    id=SPELL_UNRAVELING, name='Unraveling Nightmare', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=UNRAVEL_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                    base_points=UNRAVEL_PCT - 1, die_sides=1, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_SCRIPT_PCT)],
    spell_icon_id=_ICON_SHADOW_WEAVING,
    notes=f'{_D9}, MU2: each thorn pulled from Naralex is a stack on Mutanus: +10% damage taken a stack for 15 s '
          '(every pull refreshes the stacks\' clock; DungeonKit::AddStacks). The client\'s counter is 255 (heroic '
          'dreams grow with Nothing Wasted). Not purgeable; gone on his reset, evade or death.',
    raw_overrides=kit_raw('Damage taken increased by $s1%.', 'Damage taken increased by $s1% per application.',
                          instant=True, CumulativeAura=STACK_LIMIT, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- MU3 the Devourer in the dream ----------------------------------------------------------------------------------

dream_lunge_219836 = resolve_copy(
    SPELL_DREAM_LUNGE, 'Dream Lunge', School.SHADOW, 'The Devourer lunges through the dream.',
    f'{_D9}, MU3: his dream-self over Naralex lunges at a dreamer every 5 s (heroic 4 s): a 2 s wind-up, then a 60 '
    'degree cone 12 yd from him toward where that dreamer stood (tag 726, dream only: rule 78, BM-W1 PhaseMask 2). '
    '20% (heroic 50%, the hard mode 60%) of the reference row, the tank row on the tank, and Weakened. A copy of '
    'the resolve spell (Shadow).',
    icon=_ICON_THRASH)

# --- MU4 the ectoplasms, Fed and Devour -----------------------------------------------------------------------------

fed_219837 = _fed(
    SPELL_FED, FED_PCT,
    f'{_D9}, MU4: one stack for each ectoplasm or waking thorn he eats (each also heals him 5%): +10% damage done a '
    'stack; normal caps at 5 (the heal still lands), heroic has no cap (S:1667).')

fed_hard_mode_219838 = _fed(
    SPELL_FED_HARD_MODE, FED_HARD_MODE_PCT,
    f'{_D9}, MU4 hard mode (Wake Him All at Once): Fed at +15% a stack (S:1683), no cap.')

devour_219839 = _must_land_bar(
    SPELL_DEVOUR, 'Devour', School.SHADOW, DEVOUR_CAST_MS, 'Opens his jaws wide.',
    f'{_D9}, MU4 heroic: every 20 s (first at 25 s) a 2.5 s wind-up with his jaws open (emote state 451, his emote '
    'line 0), then every Nightmare Thorn and ectoplasm within 20 yd is dragged into his mouth (the chain 219840) and '
    'eaten: 5% healed, a Fed stack and, Nothing Wasted, one more thorn in every later dream each. His reach shows as '
    'a purple ring (a registry Decoy, tag 727: bots never see it; the tank-only keep-away circles are their answer, '
    's7 #10 A). Not kickable.',
    icon=_ICON_MANGLE)

devour_pull_219840 = spell(
    id=SPELL_DEVOUR_PULL, name='Devour', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=40.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_DEATH_GRIP,
    notes=f'{_D9}, MU4 heroic: the look of a thing he drags in (V: MU_DEVOUR, SV 10906, Death Grip\'s chain from him '
          'to it), cast by Mutanus on each pulled unit, triggered, as DungeonKit::JumpTo\'s look spell. No effect.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=MU_DEVOUR, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- MU5 Thundercrack -----------------------------------------------------------------------------------------------

thundercrack_219842 = _must_land_bar(
    SPELL_THUNDERCRACK, 'Thundercrack', School.NATURE, CRACK_WINDUP_MS, 'Gathers the thunder about him.',
    f'{_D9}, MU5: a copy of 8150 (rule 84) as a 2 s wind-up (no stun: removed), then 10 yd (heroic 12) round him '
    '(219843, the registry\'s RunOut measured from him, tag 724, awake players; both worlds during the hard mode\'s '
    'swallow). First at 10 s, every 18 s (heroic 15). Not kickable. SV 358 (MU_CRACK: the 13 yd ring and the shake '
    'at the cast\'s end, VR flag 13: the BM circle carries the shape).',
    icon=_ICON_THUNDERCRACK, visual=MU_CRACK)

thundercrack_hit_219843 = resolve_copy(
    SPELL_THUNDERCRACK_HIT, 'Thundercrack', School.NATURE, 'The thunder strikes those close to him.',
    f'{_D9}, MU5: 10 / 12 / 12 yd round him at the end of the wind-up: 30% (heroic 60%, the hard mode 75%) of the '
    'reference row, the tank row on the tank, and Weakened. A copy of the resolve spell (Nature).',
    icon=_ICON_THUNDERCRACK)

# --- MU6 Terrify -----------------------------------------------------------------------------------------------------

terrify_219844 = _must_land_bar(
    SPELL_TERRIFY, 'Terrify', School.SHADOW, TERRIFY_CAST_MS, 'Turn away from him!',
    f'{_D9}, MU6: a copy of 7399 (rule 84) as a 2 s cast (the stock 4 s fear on the tank removed): at its end anyone '
    'within 40 yd who faces him (the front half) is hit (219845) and feared (219846), the tank included: the '
    'registry\'s Gaze (tag 725, awake players; both worlds during the hard mode\'s swallow). First at 20 s, every '
    '25 s (heroic 20). Not kickable. SV 736 (MU_TERRIFY: the shout\'s chest impact; the murloc has no roar anim).',
    icon=_ICON_TERRIFY, visual=MU_TERRIFY)

terrify_hit_219845 = resolve_copy(
    SPELL_TERRIFY_HIT, 'Terrify', School.SHADOW, 'The Devourer\'s gaze.',
    f'{_D9}, MU6: the Gaze\'s hit on everyone facing him: 0% on normal (the fear and Weakened only), 30% heroic, 40% '
    'the hard mode, of the reference row (the tank row on the tank), Weakened, the fear 219846 as its rider. A copy '
    'of the resolve spell (Shadow).',
    icon=_ICON_TERRIFY)

terrify_fear_219846 = spell(
    id=SPELL_TERRIFY_FEAR, name='Terrify', school=School.SHADOW, dispel=_DISPEL_MAGIC, mechanic=_MECHANIC_FEAR,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=FEAR_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_FEAR, base_points=0, mechanic=_MECHANIC_FEAR,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_TERRIFY,
    notes=f'{_D9}, MU6: the 2 s fear on everyone who faced him (the registry\'s rider, cast with him as original '
          'caster). Magic: a dispel is the reward (the bots\' dispel list, priority 1; s7 #28 A "heroic reward"); a '
          'fear immunity (Fear Ward, Berserker Rage) answers it. TARGET_UNIT_TARGET_ANY (the registry\'s riders).',
    raw_overrides=kit_raw('Terrified by the Devourer.', 'Feared.', CastingTimeIndex=1, DefenseType=_DEFENSE_MAGIC,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
