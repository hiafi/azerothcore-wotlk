"""
Maraudon build D9, Princess Theradras (12201) (.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.5 D9, s3.6;
build spec docs/dungeons/maraudon-rework.md "Princess Theradras", decisions 35-37, ruling 8). WP-D9 owns this file:
its spells sit in 222830-222909, its creatures in 302092-302099 (modules/mod-dungeon-bosses
src/Maraudon/MaraudonRework.h; TheradrasLogic.h names the same ids; the texts, the immunity row, Zaetar's Remains and
the stock SmartAI rows are the core SQL rev rev_princess_theradras_maraudon.sql).

- 12201 Princess Theradras: WP-S0's binding (boss_binding: the boss script, SmartAI off, the s3.6 normal
  HealthModifier, INSTANCE_BIND with both assist flags, detection 12) with D9's immunity row 1980 (her stock -326 less
  ROOT, s10 #5: Zaetar's root lands): warrior 48 base 2,062 x 126.092 = 260,002; the stock DamageModifier, level, rank
  and faction stay. Her heroic 370,000 is WP-H's. One creature_template_columns call per entry.
- 302092-302094 the Bonds of Stone, Dust and Sight: the pillars her AI summons 20 yd from Zaetar's Remains at bearings
  0, 120, 240 (s10 #24 B); rooted, never in combat (npc_mara_theradras_bond_rework), not attackable but selectable (the
  players read their names), her faction 91, no loot or XP; ID_Pillar (TH_PILLAR_CDI; the stump TH_STUMP_CDI is the
  script's display swap at the break).
- 302095 Dust Devil (heroic Dust unbound): an invisible stalker (kit_helper) her Roamers walk; the look is the
  cyclone aura 222853, its 5 yd circle is the registry's (npc_mara_theradras_dust_devil_rework).

Her stock spawn 55342 is kept (s10 #24 B; the S0 rev drops path 553420). Zaetar's Spirit 12238 is the instance's
summon at her DONE.

Spells. Everything but the four bars is cast triggered by the script (instant, no lockout):

  222830  Boulder            the mark on a carrier, 5.5 s (the 4 s carry and the 1.5 s fall), SV TH_MARK
  222831  Boulder            the throw from her to the locked spot (a dest look), SV TH_BOULDER
  222832  Boulder            the landing: resolve copy (Physical), 40% (heroic 80%)
  222833  Boulder            the landing's 2 s stun rider (mechanic Stun: the stand-in for Weakened)
  222834  Tremor             every landing: 3% (heroic 6%) on every fight player, Physical, exact (script)
  222835  Stoneskin          Bond of Stone: damage taken -X% (the script's base point 0: 30; heroic 40/55/70)
  222836  Dust Field         the 2 s bar (not interruptible)
  222837  Dust Field         8 s rooted in the storm (on her), SV TH_FIELD
  222838  Dust Field         the inner storm: resolve copy (Nature), 6% (heroic 12%) a second
  222839  Dust Field         the outer storm: 2% (heroic 4/6/8%) a second, Nature, exact (script)
  222840  Repulsive Gaze     the 2 s bar
  222841  Repulsive Gaze     the 1.5 s bar (heroic, one bond broken)
  222842  Repulsive Gaze     the 1 s bar (heroic, two bonds broken; the warning stays 1.5 s)
  222843  Repulsive Gaze     the hit: resolve copy (Shadow), 30% (heroic 60/80/90%)
  222844  Repulsive Gaze     the ring on her as it lands, SV TH_GAZE
  222845  Repulsed           the 2 s fear rider (mechanic Fear)
  222846  Grief              +20% damage done and attack speed a stack (normal)
  222847  Grief              +25% a stack (heroic)
  222848  Bond               a bond's chain to her (a channel, SV TH_CHAINS)
  222849  Bond Breaks        a crack's flash and the break (SV TH_BREAK_BONDS)
  222850  Stone Crust        heroic Stone unbound: half speed and haste, bursts at 15 s (17 s aura), SV TH_CRUST
  222851  Stone Crust        the burst: resolve copy (Physical), 80% on them, 30% and Weakened within 10 yd
  222852  Dust Devil         a devil's touch: resolve copy (Nature), 20%, Weakened
  222853  Dust Devil         the cyclone on the devil, SV TH_DEVIL
  222854  Gaze of the Stump  the stump's 2 s glow, SV TH_GAZE
  222855  Gaze of the Stump  the hit: resolve copy (Shadow), 60%
  222856-222909 spare.

Visual ids are WP-V's (._visuals TH_*; every look is unconfirmed until seen in game).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    RESOLVE_RAW,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    BOSS_FLAGS_EXTRA,
    FLAGS_EXTRA_INSTANCE_BIND,
    FLAGS_EXTRA_NO_XP,
    IMMUNITY_THERADRAS,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_ELEMENTAL,
    TYPE_NOT_SPECIFIED,
    UNIT_FLAG_IMMUNE_TO_NPC,
    UNIT_FLAG_IMMUNE_TO_PC,
    UNIT_FLAG_NON_ATTACKABLE,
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
    TH_BOULDER,
    TH_BREAK_BONDS,
    TH_CHAINS,
    TH_CRUST,
    TH_DEVIL,
    TH_FIELD,
    TH_GAZE,
    TH_GRIEF,
    TH_MARK,
    TH_PILLAR_CDI,
    TH_STONESKIN,
)

THERADRAS = 12201
BOND_STONE = 302092
BOND_DUST = 302093
BOND_SIGHT = 302094
DUST_DEVIL = 302095
BOND_SCRIPT = 'npc_mara_theradras_bond_rework'
DEVIL_SCRIPT = 'npc_mara_theradras_dust_devil_rework'

princess_theradras_12201 = creature_template_columns(THERADRAS, **boss_binding(THERADRAS,
                                                                                immunity=IMMUNITY_THERADRAS))

_D9 = 'Maraudon build WP-D9 (Princess Theradras)'

# --- ids (TheradrasLogic.h TheradrasSpells: kSpellSlice.first + n) ---------------------------------------------------

SPELL_BOULDER_MARK = 222830
SPELL_BOULDER_LOOK = 222831
SPELL_BOULDER_HIT = 222832
SPELL_BOULDER_STUN = 222833
SPELL_SHAKE = 222834
SPELL_STONESKIN = 222835
SPELL_DUST_FIELD = 222836
SPELL_DUST_ROOT = 222837
SPELL_DUST_STORM_HIT = 222838
SPELL_DUST_PULSE = 222839
SPELL_GAZE_2000 = 222840
SPELL_GAZE_1500 = 222841
SPELL_GAZE_1000 = 222842
SPELL_GAZE_HIT = 222843
SPELL_GAZE_LOOK = 222844
SPELL_GAZE_FEAR = 222845
SPELL_GRIEF = 222846
SPELL_GRIEF_HEROIC = 222847
SPELL_BOND_CHAIN = 222848
SPELL_BOND_BREAK = 222849
SPELL_STONE_CRUST = 222850
SPELL_CRUST_HIT = 222851
SPELL_DEVIL_HIT = 222852
SPELL_DEVIL_LOOK = 222853
SPELL_STUMP_GLOW = 222854
SPELL_STUMP_HIT = 222855
SPELLS_USED = 26

# --- numbers (TheradrasLogic.h Tune and Numbers; lib/test_mara_theradras.py pins each against the header) -------------

BOULDER_MARK_AURA_MS = 5500         # Tune::kBoulderMarkAuraMs (the carry and the fall; the landing takes it off)
BOULDER_STUN_MS = 2000              # Tune::kBoulderStunMs
DUST_CAST_MS = 2000                 # Tune::kDustCastMs
DUST_STORM_MS = 8000                # Tune::kDustStormMs
GAZE_FEAR_MS = 2000                 # Tune::kGazeFearMs
CRUST_MS = 15000                    # Tune::kCrustMs (the burst's clock)
CRUST_AURA_MS = 17000               # Tune::kCrustAuraMs: outlasts the burst and its 1 s grace (RF-1 MA1, RB-42)
STUMP_GLOW_MS = 2000                # Tune::kStumpGlowMs
STONESKIN_PCT = 30                  # Numbers::stoneskinPct normal (the script's base point 0 sets the column's)
GRIEF_PCT = 20                      # Numbers::griefPct normal
GRIEF_PCT_HEROIC = 25               # Numbers::griefPct heroic
CRUST_SLOW_PCT = 50                 # "half speed, half haste" (S:1707)
CHAIN_MS = 30000                    # the chain's channel (the script casts it again when it drops)
BOULDER_SPEED = 25.0                # the throw's flight, yd/s (a look; the registry's 1.5 s clock lands the hit)
STACK_LIMIT = 255                   # CumulativeAura: the client's counter (the script holds the ceilings)
SCHOOL_MASK_ALL = 127
FACTION_THERADRAS = 91              # her stock faction (SELECT 2026-12-17)
BOND_LEVEL = 48
DEVIL_LEVEL = 60

_MECHANIC_FEAR = 5
_MECHANIC_STUN = 12
_ATTR0_DO_NOT_DISPLAY = 0x00000080
_ATTR0_DO_NOT_LOG = 0x00000100
_ATTR1_IS_CHANNELED = 0x00000004
_TARGET_DEST_DEST = 87
_TARGET_FLAG_DEST_LOCATION = 0x40
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000

# Stock icons (Spell.dbc SpellIconID of the named spell; read from the stock DBC 2026-12-17).
_ICON_BOULDER = 251                 # Boulder 21832
_ICON_DUST = 220                    # Dust Field 21909
_ICON_GAZE = 148                    # Repulsive Gaze 21869
_ICON_STONE = 93                    # Stoneform 20594
_ICON_FEAR = 98                     # Fear 5782
_ICON_TREMOR = 66                   # Ground Tremor 6524
_ICON_STUN = 302                    # Hammer of Justice 853
_ICON_GRIEF = 95                    # Enrage 8599
_ICON_GENERIC = 1

_SCRIPT_EXACT = f'{_D9}: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn of the reference row)'
_FIXED_PCT = f'{_D9}: a flat percent of a stat, not a damage or heal value'

# --- texts (rule 99: yells type 14, boss emotes type 41; hand SQL in rev_princess_theradras_maraudon.sql, rendered by
# _common.creature_text_sql(THERADRAS, TEXTS, TEXT_COMMENT); TheradrasLogic.h TheradrasTexts names the groups; groups
# 10-19 are D9H's) ---------------------------------------------------------------------------------------------------

TEXT_COMMENT = 'Princess Theradras (Maraudon build D9)'
TEXTS = [
    yell(0, 'You will not take him from me!'),
    boss_emote(1, '%s raises a boulder over $n!'),
    boss_emote(2, '%s turns her gaze on you. Look away!'),
    yell(3, 'No! He is mine. He is all I have!'),
    yell(4, 'Then there is nothing left. Nothing!'),
    boss_emote(5, "%s's broken pillar glares. Look away from it!"),
    boss_emote(6, '%s cases $n in stone. Drop a boulder on them!'),
]


# --- helpers ----------------------------------------------------------------------------------------------------------

def _script_hit(spell_id: int, name: str, school: School, desc: str, notes: str, *, icon: int, visual: int = 0):
    """A hit whose amount the script sets (CastCustomSpell base point 0, DieSides 0: exact; RefFlatOn of the reference
    row, the tank row on the tank) with the resolve attribute set: no active defense, no redirection or reflection, no
    threat, cannot crit, always hits, ignores line of sight and caster modifiers."""
    raw = dict(RESOLVE_RAW)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)],
        spell_icon_id=icon, notes=notes, raw_overrides=kit_raw(desc, **raw),
    )


def _debuff(spell_id: int, name: str, school: School, duration_ms: int, effects: list, desc: str, aura: str,
            notes: str, *, icon: int, visual: int = 0, mechanic: int = 0):
    """A debuff the script or the registry (a rider) casts on a player: AURA_IS_DEBUFF, Dispel none, gone on a map
    change."""
    raw = kit_raw(desc, aura_text(aura), CastingTimeIndex=1, AttributesEx4=ATTR4_NO_CAST_LOG,
                  AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=mechanic, attributes=ATTR0_AURA_IS_DEBUFF,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=duration_ms, effects=effects, spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _self_aura(spell_id: int, name: str, duration_ms: int, effects: list, desc: str, aura: str, notes: str, *,
               icon: int, visual: int = 0, stacks: int = 0, school: School = School.NORMAL):
    """An aura the caster puts on itself (her powers, a unit's look): lands through her immunities, not dispellable."""
    raw = kit_raw(desc, aura_text(aura), instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG)
    if visual:
        raw['SpellVisualID_1'] = visual
    if stacks:
        raw['CumulativeAura'] = stacks
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=duration_ms, effects=effects, spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _caster_aura(aura: AuraType, base_points: int = 0, *, misc_value: int = 0, excluded: str | None = None):
    return Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=base_points, die_sides=0,
                  misc_value=misc_value, implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=excluded)


def _grief(spell_id: int, pct: int, notes: str):
    return _self_aura(
        spell_id, 'Grief', -1,
        [_caster_aura(AuraType.MOD_DAMAGE_PERCENT_DONE, pct, misc_value=SCHOOL_MASK_ALL, excluded=_FIXED_PCT),
         _caster_aura(AuraType.MOD_MELEE_HASTE, pct, excluded=_FIXED_PCT)],
        'Damage done and attack speed increased.', 'Grieving. Hits harder and faster.', notes,
        icon=_ICON_GRIEF, visual=TH_GRIEF, stacks=STACK_LIMIT,
    )


# --- the bonds and the devil ------------------------------------------------------------------------------------------

_ADD_FLAGS_EXTRA = (BOSS_FLAGS_EXTRA & ~FLAGS_EXTRA_INSTANCE_BIND) | FLAGS_EXTRA_NO_XP
_BOND_UNIT_FLAGS = UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_IMMUNE_TO_PC | UNIT_FLAG_IMMUNE_TO_NPC


def _bond(entry: int, name: str):
    template = creature_template(
        entry, name,
        **kit_creature(faction=FACTION_THERADRAS, type=TYPE_NOT_SPECIFIED, minlevel=BOND_LEVEL, maxlevel=BOND_LEVEL,
                       unit_class=1, rank=0, unit_flags=_BOND_UNIT_FLAGS, DamageModifier=0.0, HealthModifier=1.0,
                       detection_range=0.0, lootid=0, pickpocketloot=0, skinloot=0, mingold=0, maxgold=0,
                       flags_extra=_ADD_FLAGS_EXTRA, ScriptName=BOND_SCRIPT),
    )
    creature_model(entry, display_id=TH_PILLAR_CDI)
    return template


bond_of_stone_302092 = _bond(BOND_STONE, 'Bond of Stone')
bond_of_dust_302093 = _bond(BOND_DUST, 'Bond of Dust')
bond_of_sight_302094 = _bond(BOND_SIGHT, 'Bond of Sight')

dust_devil_302095 = creature_template(
    DUST_DEVIL, 'Dust Devil',
    **kit_helper(kit_creature(faction=FACTION_THERADRAS, type=TYPE_ELEMENTAL, minlevel=DEVIL_LEVEL,
                              maxlevel=DEVIL_LEVEL, unit_class=1, rank=0, ScriptName=DEVIL_SCRIPT)),
)
creature_model(DUST_DEVIL, display_id=DISPLAY_INVISIBLE_STALKER)

# --- Boulder ----------------------------------------------------------------------------------------------------------

boulder_mark_222830 = _debuff(
    SPELL_BOULDER_MARK, 'Boulder', School.NORMAL, BOULDER_MARK_AURA_MS,
    [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
            implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    'A boulder hangs over you.', 'A boulder hangs over you. Carry it to a bond.',
    f'{_D9}, Boulder: from 8 s, every 12 s, one random player plus one per broken bond (the tank included, the crusted '
    'player never) carries the mark: the registry\'s 6 yd circle follows them 4 s (tag 1360), then locks where they '
    'stand and lands 1.5 s later (222832). The aura covers the carry and the fall. SV TH_MARK (a boulder on the head '
    'attachment).', icon=_ICON_BOULDER, visual=TH_MARK,
)

boulder_look_222831 = spell(
    id=SPELL_BOULDER_LOOK, name='Boulder', school=School.NORMAL, attributes=_ATTR0_DO_NOT_DISPLAY | _ATTR0_DO_NOT_LOG,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=0, effects=[Effect(type=EffectType.DUMMY, implicit_target_a=_TARGET_DEST_DEST)],
    spell_icon_id=_ICON_BOULDER,
    notes=f'{_D9}, Boulder: the throw from her to the locked spot as the mark locks (a dest look, no handler, cast '
          'triggered at the spot). SV TH_BOULDER (V: the thrown boulder 10475 on anim 32; never the stock 1506, a '
          '0.5 yd stone). Look only: the registry\'s 1.5 s clock lands the hit.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=TH_BOULDER, Targets=_TARGET_FLAG_DEST_LOCATION,
                          Speed=BOULDER_SPEED, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

boulder_hit_222832 = resolve_copy(
    SPELL_BOULDER_HIT, 'Boulder', School.NORMAL, 'Crushed by a boulder.',
    f'{_D9}, Boulder: everyone inside the 6 yd circle as it lands, the carrier too, the tank too (the crusted player '
    'never: they are freed instead): 40% (heroic 80%) of the reference row (the tank row on the tank), with the 2 s '
    'stun rider (222833) in place of Weakened. A bond inside is cracked. Copy of the resolve spell 205001 '
    '(Physical).', icon=_ICON_BOULDER,
)

boulder_stun_222833 = _debuff(
    SPELL_BOULDER_STUN, 'Boulder', School.NORMAL, BOULDER_STUN_MS,
    [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_STUN, base_points=0, die_sides=0,
            mechanic=_MECHANIC_STUN, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    'Stunned.', 'Stunned under a boulder.',
    f'{_D9}, Boulder: the landing\'s rider on everyone it hits (the stock Boulder\'s stun; S:1646 it stands in for '
    'Weakened). Mechanic Stun and not NO_IMMUNITIES: a stun break is a reward.', icon=_ICON_STUN,
    mechanic=_MECHANIC_STUN,
)

shake_222834 = _script_hit(
    SPELL_SHAKE, 'Tremor', School.NORMAL, 'The platform shakes.',
    f'{_D9}, Boulder: every landing shakes the platform: 3% (heroic 6%) of the reference row on every fight player '
    '(her threat list), the tank row on the tank; the crusted player a landing frees is spared. Unavoidable (the '
    'healer\'s check). Exact amount from the script.', icon=_ICON_TREMOR,
)

# --- Bond of Stone: Stoneskin -----------------------------------------------------------------------------------------

stoneskin_222835 = _self_aura(
    SPELL_STONESKIN, 'Stoneskin', -1,
    [_caster_aura(AuraType.MOD_DAMAGE_PERCENT_TAKEN, -STONESKIN_PCT, misc_value=SCHOOL_MASK_ALL, excluded=_FIXED_PCT)],
    'Damage taken reduced.', 'The Bond of Stone hardens her skin.',
    f'{_D9}, Bond of Stone: while the Stone pillar stands she takes 30% less damage (every school). Heroic 40% / 55% / '
    '70% by the broken bonds (the Empowered table): the script casts it with base point 0 at the column and checks it '
    'every second (rule 25). Gone when Stone breaks. SV TH_STONESKIN (the shipped gray tint; never SV 366).',
    icon=_ICON_STONE, visual=TH_STONESKIN,
)

# --- Bond of Dust: Dust Field -----------------------------------------------------------------------------------------

dust_field_222836 = cast_bar(
    SPELL_DUST_FIELD, 'Dust Field', DUST_CAST_MS, 'Theradras calls up a storm of dust.',
    f'{_D9}, Bond of Dust: from 15 s, every 30 s while Dust stands: the 2 s bar on herself; then 8 s rooted in the '
    'storm (222837). The registry\'s inner circle on her lands with the bar (tag 1363). Not interruptible (the kick '
    'table: none for her).', icon=_ICON_DUST, school=School.NATURE,
)

dust_root_222837 = _self_aura(
    SPELL_DUST_ROOT, 'Dust Field', DUST_STORM_MS,
    [_caster_aura(AuraType.MOD_ROOT)],
    'Rooted in a storm of dust.', 'Rooted in her own storm.',
    f'{_D9}, Dust Field: 8 s rooted at the storm\'s heart (the tank and melee walk out of the inner circle). Inside it '
    '6% (heroic 12%) a second (222838) and a 10 yd throw every 2 s; outside 2% (heroic 4/6/8%) a second (222839). '
    'Ends at once when Dust breaks. SV TH_FIELD (the SandVortex State; never SV 6259).',
    icon=_ICON_DUST, visual=TH_FIELD, school=School.NATURE,
)

dust_storm_hit_222838 = resolve_copy(
    SPELL_DUST_STORM_HIT, 'Dust Field', School.NATURE, 'Scoured by the storm.',
    f'{_D9}, Dust Field: every second of the 8 s storm, everyone inside the inner circle on her (20 yd; heroic 20 / '
    '30 / 40 by the broken bonds), the tank too: 6% (heroic 12%) of the reference row. Copy of the resolve spell '
    '205001 (Nature).', icon=_ICON_DUST,
)

dust_pulse_222839 = _script_hit(
    SPELL_DUST_PULSE, 'Dust Field', School.NATURE, 'Grit in the wind.',
    f'{_D9}, Dust Field: every second of the storm, every fight player outside the inner circle: 2% (heroic 4% / 6% '
    '/ 8% by the broken bonds) of the reference row. Exact amount from the script.', icon=_ICON_DUST,
)

# --- Bond of Sight: Repulsive Gaze ------------------------------------------------------------------------------------


def _gaze_bar(spell_id: int, cast_ms: int, when: str):
    return cast_bar(
        spell_id, 'Repulsive Gaze', cast_ms, 'Theradras turns her gaze on you. Look away.',
        f'{_D9}, Bond of Sight: {when}. The registry\'s Gaze (tag 1364) lands with the bar: everyone within 40 yd '
        'facing her takes the hit (222843) and the fear (222845). The emote comes at least 1.5 s before the end '
        '(rule 7). Not interruptible.', icon=_ICON_GAZE, visual=TH_GAZE, school=School.SHADOW,
    )


gaze_2000_222840 = _gaze_bar(SPELL_GAZE_2000, 2000, 'from 16 s, every 20 s while Sight stands, the 2 s bar')
gaze_1500_222841 = _gaze_bar(SPELL_GAZE_1500, 1500, 'heroic with one bond broken, the 1.5 s bar')
gaze_1000_222842 = _gaze_bar(SPELL_GAZE_1000, 1000, 'heroic with two bonds broken, the 1 s bar (the emote 0.5 s '
                             'before it)')

gaze_hit_222843 = resolve_copy(
    SPELL_GAZE_HIT, 'Repulsive Gaze', School.SHADOW, 'You met her gaze.',
    f'{_D9}, Repulsive Gaze: everyone within 40 yd facing her as it ends, the tank too: 30% (heroic 60% / 80% / 90%) '
    'of the reference row and the 2 s fear (222845); no Weakened (the fear is the penalty). Copy of the resolve spell '
    '205001 (Shadow).', icon=_ICON_GAZE,
)

gaze_look_222844 = self_visual(
    SPELL_GAZE_LOOK, 'Repulsive Gaze', TH_GAZE,
    f'{_D9}, Repulsive Gaze: the ring on her as the Gaze lands. SV TH_GAZE (V: the shout ring x10 on anim 32, no fear '
    'state; never SV 247, a Sunken Temple donor). Look only.', icon=_ICON_GAZE, school=School.SHADOW,
)

gaze_fear_222845 = _debuff(
    SPELL_GAZE_FEAR, 'Repulsed', School.SHADOW, GAZE_FEAR_MS,
    [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_FEAR, base_points=0, die_sides=0,
            mechanic=_MECHANIC_FEAR, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    'Runs in revulsion.', 'Running from her gaze.',
    f'{_D9}, Repulsive Gaze and Gaze of the Stump: the 2 s fear rider on everyone the Gaze hits. Mechanic Fear and not '
    'NO_IMMUNITIES: a fear break is a reward.', icon=_ICON_FEAR, mechanic=_MECHANIC_FEAR,
)

# --- Grief ------------------------------------------------------------------------------------------------------------

grief_222846 = _grief(
    SPELL_GRIEF, GRIEF_PCT,
    f'{_D9}, Grief (normal): a stack per broken bond: +20% damage done and +20% attack speed a stack (two at most: the '
    'last bond holds). Set by the script every second (rule 25). SV TH_GRIEF (the shipped red State; never SV 11142).',
)

grief_heroic_222847 = _grief(
    SPELL_GRIEF_HEROIC, GRIEF_PCT_HEROIC,
    f'{_D9}, Grief (heroic): +25% damage done and attack speed a stack; once all three bonds are broken one more stack '
    'every 10 s, no design cap (RB-121 ceiling 40, logged).',
)

# --- the bonds' looks -------------------------------------------------------------------------------------------------

bond_chain_222848 = spell(
    id=SPELL_BOND_CHAIN, name='Bond', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=CHAIN_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_GENERIC,
    notes=f'{_D9}, the bonds: each standing pillar\'s chain to her (a channel on her; the script casts it again '
          'when it drops, every 2 s check, in and out of combat). Stops at the break. SV TH_CHAINS (the shipped '
          'white beam; never SV 11917, 0.13 yd). Not interruptible; ignores line of sight.',
    raw_overrides=kit_raw('Bound to Theradras.', aura_text('Bound to Theradras.'), CastingTimeIndex=1,
                          InterruptFlags=0, ChannelInterruptFlags=0, PreventionType=0, SpellVisualID_1=TH_CHAINS,
                          AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

bond_break_222849 = self_visual(
    SPELL_BOND_BREAK, 'Bond Breaks', TH_BREAK_BONDS,
    f'{_D9}, the bonds: a Boulder\'s crack (a flash) and the break (with the stump display swap, TH_STUMP_CDI). Break '
    'Bonds 59463\'s SV 9731. Look only.', icon=_ICON_STONE,
)

# --- Heroic Unbound: Stone Crust --------------------------------------------------------------------------------------

stone_crust_222850 = spell(
    id=SPELL_STONE_CRUST, name='Stone Crust', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=CRUST_AURA_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DECREASE_SPEED, base_points=-CRUST_SLOW_PCT,
                    die_sides=0, implicit_target_a=TARGET_UNIT_TARGET_ANY),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.HASTE_ALL, base_points=-CRUST_SLOW_PCT,
                    die_sides=0, implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_FIXED_PCT)],
    spell_icon_id=_ICON_STONE,
    notes=f'{_D9}, heroic Stone unbound: from 10 s after Stone breaks, every 20 s, a random player (the tank included) '
          'is cased for 15 s: half speed, half haste (melee, ranged and casting). A Boulder landing on them breaks it '
          'and does them no harm (the bots drop their Boulder on them: PreferUnit). Left 15 s it bursts (222851). '
          'Lands through immunities, not dispellable. The aura lasts 17 s so it is still up when the burst resolves '
          '(the player update would expire a 15 s aura before the boss clock and the registry, RF-1 MA1); the burst '
          'or a Boulder takes it off. SV TH_CRUST.',
    raw_overrides=kit_raw('Cased in stone.', aura_text('Cased in stone. A falling boulder would break it.'),
                          CastingTimeIndex=1, SpellVisualID_1=TH_CRUST, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

crust_hit_222851 = resolve_copy(
    SPELL_CRUST_HIT, 'Stone Crust', School.NORMAL, 'The crust bursts.',
    f'{_D9}, heroic Stone Crust left 15 s: 80% of the reference row on the crusted player (no Weakened) and, within 10 '
    'yd of them, 30% and Weakened (the 10 yd circle shows 2 s before, tag 1367). Copy of the resolve spell 205001 '
    '(Physical).', icon=_ICON_STONE,
)

# --- Heroic Unbound: the dust devils ----------------------------------------------------------------------------------

devil_hit_222852 = resolve_copy(
    SPELL_DEVIL_HIT, 'Dust Devil', School.NATURE, 'Caught in a dust devil.',
    f'{_D9}, heroic Dust unbound: each Dust Field slot after Dust breaks forms a dust devil that roams the platform at '
    '3 yd/s for the fight: everyone it touches (its 5 yd circle, every second, tag 1365): 20% of the reference row, '
    'Weakened and a 10 yd throw (cut to the dry floor). Copy of the resolve spell 205001 (Nature).',
    icon=_ICON_DUST,
)

devil_look_222853 = _self_aura(
    SPELL_DEVIL_LOOK, 'Dust Devil', -1,
    [_caster_aura(AuraType.DUMMY)],
    'A whirling column of dust.', 'A whirling column of dust.',
    f'{_D9}, heroic Dust unbound: the cyclone on the devil (an invisible stalker) for its life. SV TH_DEVIL '
    '(CycloneEarth State).', icon=_ICON_DUST, visual=TH_DEVIL, school=School.NATURE,
)

# --- Heroic Unbound: Gaze of the Stump --------------------------------------------------------------------------------

stump_glow_222854 = _self_aura(
    SPELL_STUMP_GLOW, 'Gaze of the Stump', STUMP_GLOW_MS,
    [_caster_aura(AuraType.DUMMY)],
    'The broken pillar glares.', 'The broken pillar glares.',
    f'{_D9}, heroic Sight unbound: each Gaze slot after Sight breaks, the Sight stump glows 2 s (the emote with it); '
    'then everyone within 40 yd of the stump facing it takes 222855 and the fear. SV TH_GAZE.',
    icon=_ICON_GAZE, visual=TH_GAZE, school=School.SHADOW,
)

stump_hit_222855 = resolve_copy(
    SPELL_STUMP_HIT, 'Gaze of the Stump', School.SHADOW, 'You met the stump\'s glare.',
    f'{_D9}, heroic Gaze of the Stump: everyone within 40 yd of the Sight stump facing it as the glow ends, the tank '
    'too: 60% of the reference row and the 2 s fear (222845; tag 1368). Copy of the resolve spell 205001 (Shadow).',
    icon=_ICON_GAZE,
)
