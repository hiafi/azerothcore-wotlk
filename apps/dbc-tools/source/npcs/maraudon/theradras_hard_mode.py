"""
Maraudon build D9H, Mother of the Centaur: Princess Theradras's hard mode (heroic only, human only)
(.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.5 D9H, s3.7; build spec docs/dungeons/maraudon-rework.md
"Hard mode: Mother of the Centaur"). WP-D9H owns this file: its spells sit in kSpellsMother 222910-223009, its
creatures in 302100-302111 (the five fight Khans 302100-302104, the War Standard 302105, Zaetar Freed 302106, Zaetar's
Bound Spirit 302107, the ghosts of Gelk, Kolk and Magra 302108-302110) (modules/mod-dungeon-bosses
src/Maraudon/MaraudonRework.h; MotherOfTheCentaurLogic.h names the same ids). The engine side is
theradras_hard_mode.cpp, npc_zaetar_bound_spirit.cpp and the instance (the flag DATA_HARD_MODE_ARMED 102, saved; the
arming through SetGuidData(110); the Amulet of Union 17758 taken at a hard mode kill). The texts, the gossip greetings
and the spawns (the Bound Spirit and the three ghosts, spawnMask 3) are the core SQL rev
rev_theradras_hard_mode_maraudon.sql (TEXTS, ZAETAR_TEXTS, BOUND_TEXTS and NPC_TEXTS below are its source; the DT
test checks they agree).

Creatures:
- 302100-302104 the fight Khans Gelk, Kolk, Magra, Maraudos, Veng (her summons at 10 / 40 / 70 / 100 / 130 s on the
  hard mode only, so the normal row is the heroic body): level 60 elites, the stock Khans' type (6), faction (134) and
  looks (HM_KHAN_CDI), immunity 1972 (stun immune, kickable: Gelk's Mending is the fight's kick), no loot or XP, no
  instance bind; HealthModifier for 50,000 at level 60 (warrior basehp 3,052; the script sets the exact body);
  DamageModifier 1.7 (about 206 a 2 s swing: 5% of the tank reference row, a designer question).
- 302105 War Standard (Maraudos's banner): 15,000 (the script's exact body), rooted, never swings, faction 134,
  BannerCentaur01 (TH_BANNER_CDI).
- 302106 Zaetar's Spirit, freed (faction 35, s7 rule 141): not attackable; the package drives his root and heal.
- 302107 Zaetar's Bound Spirit (ScriptName npc_zaetar_bound_spirit, _common.ZAETAR_BOUND_SPIRIT_SCRIPT): faction 35,
  the gossip flag on menu 5300068, never fights; Zaetar's Spirit's look (12369); the calm State 222923 (s7 #25 A).
- 302108-302110 the inside ghosts of Gelk, Kolk and Magra (s7 #14 A): copies of the stock 12239-12241 (faction 35,
  levels 42 / 43 / 43, the stock subnames, modifiers and looks; SAI off, the C++ npc_mara_khan_ghost_rework carries the
  manifest and the Amulet of Spirits gossip on menu 5300069; standing still, no loot of their own).

Spells (every hit the registry's resolve copy, every number in MotherOfTheCentaurLogic.h Tune):

  222910  Blood of the Khans  +20% damage done a stack (her: the living Khans; a Khan: his living brothers)
  222911  Mother's Mending    Gelk's 3 s bar, kickable (InterruptFlags standard, PreventionType silence)
  222912  Mother's Mending    the landed bar: 4% of her health (she casts it on herself), SV TH_HEAL
  222913  Stampede            Kolk's 2 s bar (not interruptible)
  222914  Stampede            the 6 yd lane: resolve copy (Physical), 80%, Weakened
  222915  Stampede            the run's look on Kolk, SV TH_STAMPEDE
  222916  Reaping Sweep       Magra's 2 s bar (not interruptible)
  222917  Reaping Sweep       the 90 degree, 10 yd cone: resolve copy (Physical), 80%, Weakened
  222918  War Standard        +5% attack speed a stack (a stack a second while a banner stands)
  222919  Volley              Veng's shot look, SV TH_VOLLEY
  222920  Volley              the three 8 yd circles: resolve copy (Physical), 60%, Weakened
  222921  Zaetar's Bonds      3 s root on her (mechanic Root: immunity 1980 lacks it, s10 #5 A)
  222922  Zaetar's Blessing   5% of a player's health, every fight player every 3 s
  222923  Bound               the Bound Spirit's calm, SV SHIPPED_CALM
  222924-223009 spare.

Visual ids are WP-V's (._visuals; every look is unconfirmed until seen in game).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR1_NO_THREAT, ATTR2_IGNORE_LINE_OF_SIGHT
from lib.dsl.registry import creature_model, creature_template, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    BOSS_FLAGS_EXTRA,
    FLAGS_EXTRA_INSTANCE_BIND,
    FLAGS_EXTRA_NO_XP,
    IMMUNITY_MARA_BOSS,
    NPCFLAG_GOSSIP,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_NOT_SPECIFIED,
    TYPE_UNDEAD,
    UNIT_FLAG_IMMUNE_TO_NPC,
    UNIT_FLAG_IMMUNE_TO_PC,
    UNIT_FLAG_NON_ATTACKABLE,
    ZAETAR_BOUND_SPIRIT,
    ZAETAR_BOUND_SPIRIT_SCRIPT,
    aura_text,
    boss_emote,
    cast_bar,
    heroic_entry,
    kit_creature,
    kit_raw,
    resolve_copy,
    say,
    self_visual,
    yell,
)
from ._visuals import (
    HM_GHOST_CDI,
    HM_KHAN_CDI,
    HM_SPIRIT_CDI,
    SHIPPED_CALM,
    SV_ROOTS,
    TH_BANNER_CDI,
    TH_HEAL,
    TH_STAMPEDE,
    TH_VOLLEY,
)

THERADRAS = 12201
KHAN_GELK = 302100
KHAN_KOLK = 302101
KHAN_MAGRA = 302102
KHAN_MARAUDOS = 302103
KHAN_VENG = 302104
WAR_STANDARD = 302105
ZAETAR_FREED = 302106
BOUND_SPIRIT = ZAETAR_BOUND_SPIRIT          # 302107
SPIRIT_OF_GELK = 302108
SPIRIT_OF_KOLK = 302109
SPIRIT_OF_MAGRA = 302110
KHAN_SCRIPT = 'npc_mara_mother_khan_rework'
STANDARD_SCRIPT = 'npc_mara_war_standard_rework'
ZAETAR_SCRIPT = 'npc_mara_zaetar_freed_rework'
GHOST_SCRIPT = 'npc_mara_khan_ghost_rework'
BOUND_SPIRIT_MENU = 5300068                 # MotherOfTheCentaurLogic.h kBoundSpiritMenu
BOUND_SPIRIT_TEXT = 900192                  # kBoundSpiritText
GHOST_MENU = 5300069                        # kGhostMenu
GHOST_TEXT = 900193                         # kGhostText

_D9H = 'Maraudon build WP-D9H (Mother of the Centaur)'

# --- ids (MotherOfTheCentaurLogic.h MotherOfTheCentaurSpells: kSpellSlice.first + n) ----------------------------------

SPELL_BLOOD_OF_THE_KHANS = 222910
SPELL_MENDING_BAR = 222911
SPELL_MENDING_HEAL = 222912
SPELL_STAMPEDE_BAR = 222913
SPELL_STAMPEDE_HIT = 222914
SPELL_STAMPEDE_LOOK = 222915
SPELL_SWEEP_BAR = 222916
SPELL_SWEEP_HIT = 222917
SPELL_WAR_STANDARD_HASTE = 222918
SPELL_VOLLEY_LOOK = 222919
SPELL_VOLLEY_HIT = 222920
SPELL_ZAETAR_ROOT = 222921
SPELL_ZAETAR_HEAL = 222922
SPELL_BOUND_CALM = 222923
SPELLS_USED = 14

# --- numbers (MotherOfTheCentaurLogic.h Tune; lib/test_mara_mother_of_the_centaur.py pins each against the header) ---

BLOOD_PCT = 20                      # Tune::kBloodPct
MENDING_CAST_MS = 3000              # Tune::kMendingCastMs
MENDING_HEAL_PCT = 4                # Tune::kMendingHealPct
STAMPEDE_CAST_MS = 2000             # Tune::kStampedeCastMs
SWEEP_CAST_MS = 2000                # Tune::kSweepCastMs
STANDARD_HASTE_PCT = 5              # Tune::kStandardHastePct
ZAETAR_ROOT_MS = 3000               # Tune::kZaetarRootMs
ZAETAR_HEAL_PCT = 5                 # Tune::kZaetarHealPct
STACK_LIMIT = 255                   # CumulativeAura: the client's counter (the script holds the ceilings)
SCHOOL_MASK_ALL = 127
FACTION_KHAN = 134                  # the stock Khans 13738-13742 (SELECT 2026-12-17)
FACTION_FRIENDLY = 35               # Zaetar's Spirit 12238 and the stock ghosts 12239-12243
KHAN_LEVEL = 60
KHAN_HEALTH_MODIFIER = 16.3827      # 50,000 / 3,052 (warrior level 60 basehp0, SELECT 2026-12-17)
KHAN_DAMAGE_MODIFIER = 1.7          # 1.7 x 120.9 = 206 a 2 s swing (5% of the tank row 4,110)
STANDARD_HEALTH_MODIFIER = 4.9148   # 15,000 / 3,052

_MECHANIC_ROOT = 7
_INTERRUPT_FLAGS_STANDARD = 15      # movement, pushback, interrupt, auto-attack: a kickable cast (Celebras's Wrath)
_PREVENTION_SILENCE = 1
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000

# Stock icons (Spell.dbc SpellIconID of the named spell, as the package's other files read them).
_ICON_FRENZY = 95                   # Frenzy 8269
_ICON_TRANQUILITY = 100             # Tranquility 740
_ICON_CLEAVE = 277                  # Cleave (landslide.py)
_ICON_MULTI_SHOT = 85               # Multi-Shot 21390
_ICON_ROOTS = 20                    # Entangling Roots 339
_ICON_SPIRIT = 143                  # Ghost Visual 9617
_ICON_GENERIC = 1

_FIXED_PCT = f'{_D9H}: a flat percent of a stat, not a damage or heal value'

# --- texts (rule 99; hand SQL in rev_theradras_hard_mode_maraudon.sql, rendered by _common.creature_text_sql; the
# groups are MotherOfTheCentaurLogic.h MotherOfTheCentaurTexts; Theradras's groups 10-19 are D9H's) --------------------

TEXT_TYPE_WHISPER = 15              # CHAT_MSG_MONSTER_WHISPER (creature_text Type)
TEXT_COMMENT = 'Princess Theradras, Mother of the Centaur (Maraudon build D9H)'
TEXTS = [
    yell(10, 'My sons! Your mother calls!'),
    boss_emote(11, '%s calls $n to her side!'),
    boss_emote(12, "%s's son $n mends her wounds. Interrupt him!"),
]
ZAETAR_TEXT_COMMENT = "Zaetar's Spirit, freed (Maraudon build D9H)"
ZAETAR_TEXTS = [
    yell(0, 'Free! Free from my bonds at last!'),
]
BOUND_TEXT_COMMENT = "Zaetar's Bound Spirit (Maraudon build D9H)"
BOUND_TEXTS = [
    {**say(0, 'No. Do not wake them.'), 'type': TEXT_TYPE_WHISPER},
]
# npc_text (the greetings; text0_0 and text0_1 the same line, BroadcastTextID 0).
NPC_TEXTS = {
    BOUND_SPIRIT_TEXT: ("Zaetar's spirit stands bound at the edge of the platform, where Theradras keeps his grave. "
                        "The spirits of their sons sleep in the stone below."),
    GHOST_TEXT: ("The Khan's spirit waits here, far from Desolace. It will not answer a living voice, but it knows the "
                 "Amulet of Spirits."),
}


# --- helpers ----------------------------------------------------------------------------------------------------------

def _caster_aura(aura: AuraType, base_points: int = 0, *, misc_value: int = 0, excluded: str | None = None):
    return Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=base_points, die_sides=0,
                  misc_value=misc_value, implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=excluded)


def _self_aura(spell_id: int, name: str, effects: list, desc: str, aura: str, notes: str, *, icon: int,
               visual: int = 0, stacks: int = 0, school: School = School.NORMAL):
    """An aura the caster puts on itself, for as long as the script keeps it: lands through immunities, not
    dispellable (princess_theradras.py's _self_aura)."""
    raw = kit_raw(desc, aura_text(aura), instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG)
    if visual:
        raw['SpellVisualID_1'] = visual
    if stacks:
        raw['CumulativeAura'] = stacks
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=-1, effects=effects, spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _heal_pct(spell_id: int, name: str, pct: int, desc: str, notes: str, *, icon: int, visual: int):
    """A percent-of-max-health heal the script casts triggered on one unit (celebras_the_cursed.py's Tranquility heal
    shape)."""
    return spell(
        id=spell_id, name=name, school=School.NATURE, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.HEAL_PCT, base_points=pct, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_FIXED_PCT)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
    )


# --- Blood of the Khans -----------------------------------------------------------------------------------------------

blood_of_the_khans_222910 = _self_aura(
    SPELL_BLOOD_OF_THE_KHANS, 'Blood of the Khans',
    [_caster_aura(AuraType.MOD_DAMAGE_PERCENT_DONE, BLOOD_PCT, misc_value=SCHOOL_MASK_ALL, excluded=_FIXED_PCT)],
    'Damage done increased.', 'Her sons stand with her. Hits harder.',
    f'{_D9H}, Blood of the Khans: +20% damage done (every school) a stack. On her: a stack a living fight Khan; on a '
    'Khan: a stack a living brother. Set by the package every second (rule 25); five stacks at most (the five Khans, '
    'logged at the ceiling).', icon=_ICON_FRENZY, stacks=STACK_LIMIT,
)

# --- Gelk: Mother's Mending -------------------------------------------------------------------------------------------

mending_bar_222911 = spell(
    id=SPELL_MENDING_BAR, name="Mother's Mending", school=School.NATURE, dispel=0, mechanic=0,
    cast_time_ms=MENDING_CAST_MS, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
    range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_TRANQUILITY,
    notes=f'{_D9H}, Gelk: a 3 s bar every 12 s from 3 s after he arrives (her emote 12 names him); landed, she heals '
          '4% (222912). Kickable (InterruptFlags standard, PreventionType silence): the fight\'s one interrupt, on '
          'her descriptor\'s interrupt list (priority 3). Immunity 1972 (stun immune) keeps him kickable.',
    raw_overrides=kit_raw('Mends his mother\'s wounds.', InterruptFlags=_INTERRUPT_FLAGS_STANDARD,
                          PreventionType=_PREVENTION_SILENCE, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

mending_heal_222912 = _heal_pct(
    SPELL_MENDING_HEAL, "Mother's Mending", MENDING_HEAL_PCT, 'Heals Theradras.',
    f'{_D9H}, Gelk\'s landed Mending: 4% of her max health (17,200 of 430,000). She casts it on herself (triggered) '
    'so no cross-faction cast is needed. SV TH_HEAL (V: the stock heal glow 58).',
    icon=_ICON_TRANQUILITY, visual=TH_HEAL,
)

# --- Kolk: Stampede ---------------------------------------------------------------------------------------------------

stampede_bar_222913 = cast_bar(
    SPELL_STAMPEDE_BAR, 'Stampede', STAMPEDE_CAST_MS, 'Kolk lowers his head.',
    f'{_D9H}, Kolk: every 10 s from 3 s after he arrives: the 2 s bar while the registry\'s 6 yd lane to the farthest '
    'fight player shows (the kit\'s LaneCharge: the room clip and the navmesh ray, 40 yd); then he runs it. Not '
    'interruptible (it must land).', icon=_ICON_GENERIC,
)

stampede_hit_222914 = resolve_copy(
    SPELL_STAMPEDE_HIT, 'Stampede', School.NORMAL, 'Trampled.',
    f'{_D9H}, Stampede: everyone in the 6 yd lane as it lands, the tank too: 80% of the reference row (the tank row on '
    'the tank) and Weakened (tag 1381). Copy of the resolve spell 205001 (Physical).', icon=_ICON_GENERIC,
)

stampede_look_222915 = self_visual(
    SPELL_STAMPEDE_LOOK, 'Stampede', TH_STAMPEDE,
    f'{_D9H}, Stampede: the run\'s look on Kolk as he charges down the lane. SV TH_STAMPEDE (V: 867). Look only.',
)

# --- Magra: Reaping Sweep ---------------------------------------------------------------------------------------------

sweep_bar_222916 = cast_bar(
    SPELL_SWEEP_BAR, 'Reaping Sweep', SWEEP_CAST_MS, 'Magra draws back for a sweep.',
    f'{_D9H}, Magra: every 8 s from 3 s after she arrives: the 2 s bar facing a random fight player within 40 yd (the '
    'tank included) while the registry\'s 90 degree, 10 yd cone shows. Not interruptible.', icon=_ICON_CLEAVE,
)

sweep_hit_222917 = resolve_copy(
    SPELL_SWEEP_HIT, 'Reaping Sweep', School.NORMAL, 'Cut down by a sweep.',
    f'{_D9H}, Reaping Sweep: everyone in the cone as it lands, the tank too: 80% and Weakened (tag 1382). A bar that '
    'does not land takes its cone with it. Copy of the resolve spell 205001 (Physical).', icon=_ICON_CLEAVE,
)

# --- Maraudos: War Standard -------------------------------------------------------------------------------------------

war_standard_haste_222918 = _self_aura(
    SPELL_WAR_STANDARD_HASTE, 'War Standard',
    [_caster_aura(AuraType.MOD_MELEE_HASTE, STANDARD_HASTE_PCT, excluded=_FIXED_PCT)],
    'Attack speed increased.', 'A war standard drives them on. Attacks faster.',
    f'{_D9H}, War Standard: while one of Maraudos\'s banners (302105, 15,000) stands, she and every living Khan gain a '
    'stack a second: +5% attack speed each, 20 at most (RB-121, logged); with no banner standing the stacks fall off. '
    'Set by the package every second.', icon=_ICON_FRENZY, stacks=STACK_LIMIT,
)

# --- Veng: Volley -----------------------------------------------------------------------------------------------------

volley_look_222919 = self_visual(
    SPELL_VOLLEY_LOOK, 'Volley', TH_VOLLEY,
    f'{_D9H}, Volley: Veng\'s shot as the three circles show (his stock Multi-Shot\'s look). SV TH_VOLLEY (V: 567). '
    'Look only.', icon=_ICON_MULTI_SHOT,
)

volley_hit_222920 = resolve_copy(
    SPELL_VOLLEY_HIT, 'Volley', School.NORMAL, 'Struck by a volley.',
    f'{_D9H}, Volley: every 8 s from 3 s after he arrives, three 8 yd circles under random fight players (the tank '
    'included), 2 s: everyone inside as they land, 60% and Weakened (tag 1384). Copy of the resolve spell 205001 '
    '(Physical).', icon=_ICON_MULTI_SHOT,
)

# --- Free: Zaetar -----------------------------------------------------------------------------------------------------

zaetar_root_222921 = spell(
    id=SPELL_ZAETAR_ROOT, name="Zaetar's Bonds", school=School.NATURE, dispel=0, mechanic=_MECHANIC_ROOT,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=ZAETAR_ROOT_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_ROOT, base_points=0, die_sides=0,
                    mechanic=_MECHANIC_ROOT, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_ROOTS,
    notes=f'{_D9H}, Free: Zaetar roots her 3 s, 5 s after he breaks loose and every 15 s after. Mechanic Root and not '
          'NO_IMMUNITIES: her immunity row 1980 is the stock -326 less ROOT (s10 #5 A), so it lands. The package casts '
          'it from Zaetar; if the engine refuses a friendly caster\'s debuff she casts it on herself (logged '
          'path=self). SV_ROOTS (Celebras\'s Entangling Roots copy).',
    raw_overrides=kit_raw('Rooted by Zaetar.', aura_text('Held by the one she bound.'), CastingTimeIndex=1,
                          SpellVisualID_1=SV_ROOTS, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

zaetar_heal_222922 = _heal_pct(
    SPELL_ZAETAR_HEAL, "Zaetar's Blessing", ZAETAR_HEAL_PCT, 'Heals an ally.',
    f'{_D9H}, Free: every 3 s Zaetar heals every fight player (her threat list) 5% of their max health. SV TH_HEAL.',
    icon=_ICON_TRANQUILITY, visual=TH_HEAL,
)

bound_calm_222923 = _self_aura(
    SPELL_BOUND_CALM, 'Bound', [_caster_aura(AuraType.DUMMY)],
    'Bound to the grave.', 'Bound to the grave.',
    f'{_D9H}, Zaetar\'s Bound Spirit: the calm State over the standing model for its life (s7 #25 A: the Keeper '
    'model cannot kneel), cast by its AI at reset. SV SHIPPED_CALM (94012, Lucid Celebras\'s).',
    icon=_ICON_SPIRIT, visual=SHIPPED_CALM,
)

# --- the fight Khans --------------------------------------------------------------------------------------------------

_ADD_FLAGS_EXTRA = (BOSS_FLAGS_EXTRA & ~FLAGS_EXTRA_INSTANCE_BIND) | FLAGS_EXTRA_NO_XP
_FRIENDLY_FLAGS = UNIT_FLAG_IMMUNE_TO_PC | UNIT_FLAG_IMMUNE_TO_NPC


def _khan(entry: int, name: str, display: int):
    template = creature_template(
        entry, name,
        **kit_creature(faction=FACTION_KHAN, type=TYPE_UNDEAD, minlevel=KHAN_LEVEL, maxlevel=KHAN_LEVEL,
                       unit_class=1, rank=1, unit_flags=0, DamageModifier=KHAN_DAMAGE_MODIFIER,
                       HealthModifier=KHAN_HEALTH_MODIFIER, CreatureImmunitiesId=IMMUNITY_MARA_BOSS,
                       lootid=0, pickpocketloot=0, skinloot=0, mingold=0, maxgold=0, flags_extra=_ADD_FLAGS_EXTRA,
                       ScriptName=KHAN_SCRIPT),
    )
    creature_model(entry, display_id=display)
    return template


gelk_302100 = _khan(KHAN_GELK, 'Gelk', HM_KHAN_CDI[0])
kolk_302101 = _khan(KHAN_KOLK, 'Kolk', HM_KHAN_CDI[1])
magra_302102 = _khan(KHAN_MAGRA, 'Magra', HM_KHAN_CDI[2])
maraudos_302103 = _khan(KHAN_MARAUDOS, 'Maraudos', HM_KHAN_CDI[3])
veng_302104 = _khan(KHAN_VENG, 'Veng', HM_KHAN_CDI[4])

war_standard_302105 = creature_template(
    WAR_STANDARD, 'War Standard',
    **kit_creature(faction=FACTION_KHAN, type=TYPE_NOT_SPECIFIED, minlevel=KHAN_LEVEL, maxlevel=KHAN_LEVEL,
                   unit_class=1, rank=1, unit_flags=0, DamageModifier=0.0, HealthModifier=STANDARD_HEALTH_MODIFIER,
                   CreatureImmunitiesId=IMMUNITY_MARA_BOSS, detection_range=0.0, lootid=0, pickpocketloot=0,
                   skinloot=0, mingold=0, maxgold=0, flags_extra=_ADD_FLAGS_EXTRA, ScriptName=STANDARD_SCRIPT),
)
creature_model(WAR_STANDARD, display_id=TH_BANNER_CDI)

zaetar_freed_302106 = creature_template(
    ZAETAR_FREED, "Zaetar's Spirit",
    **kit_creature(faction=FACTION_FRIENDLY, type=TYPE_UNDEAD, minlevel=KHAN_LEVEL, maxlevel=KHAN_LEVEL,
                   unit_class=2, rank=1, unit_flags=UNIT_FLAG_NON_ATTACKABLE | _FRIENDLY_FLAGS, DamageModifier=0.0,
                   HealthModifier=1.0, detection_range=0.0, lootid=0, pickpocketloot=0, skinloot=0, mingold=0,
                   maxgold=0, flags_extra=FLAGS_EXTRA_NO_XP, ScriptName=ZAETAR_SCRIPT),
)
creature_model(ZAETAR_FREED, display_id=HM_SPIRIT_CDI)

zaetars_bound_spirit_302107 = creature_template(
    BOUND_SPIRIT, "Zaetar's Bound Spirit",
    **kit_creature(faction=FACTION_FRIENDLY, type=TYPE_UNDEAD, minlevel=KHAN_LEVEL, maxlevel=KHAN_LEVEL,
                   unit_class=2, rank=1, npcflag=NPCFLAG_GOSSIP, gossip_menu_id=BOUND_SPIRIT_MENU,
                   unit_flags=_FRIENDLY_FLAGS, DamageModifier=0.0, HealthModifier=1.0, detection_range=0.0, lootid=0,
                   pickpocketloot=0, skinloot=0, mingold=0, maxgold=0, flags_extra=FLAGS_EXTRA_NO_XP,
                   ScriptName=ZAETAR_BOUND_SPIRIT_SCRIPT),
)
creature_model(BOUND_SPIRIT, display_id=HM_SPIRIT_CDI)

# --- the inside ghosts (copies of the stock 12239-12241, SELECT 2026-12-17) -------------------------------------------


def _heroic_column(entry: int) -> dict:
    """`difficulty_entry_1` of a ghost once WP-H has predicted or minted its heroic entry (heroic_entry reads the lock,
    then HEROIC_PREDICTED). H lists the three ghosts in maraudon.py's `extra=` so each stands at the manifested Khan's
    heroic 25,000 body before `UpdateEntry` (the script also calls SetFullHealth after it)."""
    try:
        return {'difficulty_entry_1': heroic_entry(entry)}
    except KeyError:
        return {}


def _ghost(entry: int, name: str, subname: str, level: int, display: int):
    template = creature_template(
        entry, name,
        **kit_creature(faction=FACTION_FRIENDLY, type=TYPE_UNDEAD, subname=subname, minlevel=level, maxlevel=level,
                       unit_class=1, rank=1, npcflag=NPCFLAG_GOSSIP, gossip_menu_id=GHOST_MENU, unit_flags=64,
                       speed_walk=0.66667, DamageModifier=2.4, HealthModifier=3.0, ManaModifier=1.5,
                       CreatureImmunitiesId=-93, lootid=0, pickpocketloot=0, skinloot=0, mingold=0, maxgold=0,
                       ScriptName=GHOST_SCRIPT, **_heroic_column(entry)),
    )
    creature_model(entry, display_id=display)
    return template


spirit_of_gelk_302108 = _ghost(SPIRIT_OF_GELK, 'Spirit of Gelk', 'The Second Kahn', 42, HM_GHOST_CDI[0])
spirit_of_kolk_302109 = _ghost(SPIRIT_OF_KOLK, 'Spirit of Kolk', 'The First Kahn', 43, HM_GHOST_CDI[1])
spirit_of_magra_302110 = _ghost(SPIRIT_OF_MAGRA, 'Spirit of Magra', 'The Third Kahn', 43, HM_GHOST_CDI[2])
