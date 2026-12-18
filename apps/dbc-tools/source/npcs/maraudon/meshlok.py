"""
Maraudon build D4, Meshlok the Harvester, the rare (12237) (.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.5
D4, s3.6; build spec docs/dungeons/maraudon-rework.md "Meshlok the Harvester (rare)", decisions 14-19, ruling 5).
WP-D4 owns this file: its spells sit in 222510-222549, its creatures in 302054-302059 (modules/mod-dungeon-bosses
src/Maraudon/MaraudonRework.h; MeshlokLogic.h names the same ids; the texts and the immunity row are the core SQL rev
rev_meshlok_maraudon.sql).

- 12237 Meshlok the Harvester: WP-S0's binding (boss_binding: the boss script, SmartAI off, the s3.6 normal
  HealthModifier, INSTANCE_BIND with both assist flags, detection 12) with D4's immunity row 1979 (-231 + STUN, s7 #5
  A): warrior 46 base 1,919 x 67.744 = 130,001; the stock DamageModifier 7.5, level, rare elite rank and faction 834
  stay. His heroic 240,000 is WP-H's (source/world/dungeons/maraudon.py).
- 302054 Bog Pod: rooted, no attacks (npc_mara_bog_pod_rework), level 46, 2,500 (heroic 6,000: the script sets it
  until WP-H's heroic template carries it), his faction, no loot or XP; the Green Seedling's model (CDI 19292, VR).

His 15% roll is the instance's (s7 #13 A, saved once per instance), not this file's.

Spells. Everything but the two bars is cast triggered by the script (instant, no lockout):

  222510  Seed             Sow: the 6.5 s debuff on the carrier ("A seed is taking root..."), SV 180
  222511  Spores           Sow: 8% (heroic 15%) of the reference row on every fight player, Nature, SV 6099
  222512  Sow              Sow: his scatter, SV 180 (Plant Seeds' anim), look only
  222513  Spore Pulse      a live pod's pulse: 3% (heroic 4%) on every fight player every 3 s, Nature, SV 6099
  222514  Ripe             the ripe pod: +50% size and SV 90812's green tint, for its life
  222515  Harvest          the 2 s bar at the pod (the kit's Feast heals 8% / 10% and stacks Fattened)
  222516  Fattened         +15% damage done a stack (normal; the script caps it at 4)
  222517  Fattened         +20% damage done a stack (heroic; no design cap, RB-121 ceiling 40)
  222518  War Stomp        the 2 s bar (no stun; the registry's 8 yd circle lands with it)
  222519  War Stomp        the resolve copy: 35% (heroic 60%), Physical, Weakened
  222520  War Stomp        the stomp on him as it lands, SV 90752
  222521-222549 spare.

Visual ids are the VISUALS-REPORT picks (VR "Per-boss id constants" MESHLOK; MeshlokLogic.h kVisual*): WP-V moves them
into ._visuals at INT (a Shared-file request in D4's report).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR1_NO_THREAT, RESOLVE_RAW, TARGET_UNIT_TARGET_ENEMY
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    BOSS_FLAGS_EXTRA,
    FLAGS_EXTRA_INSTANCE_BIND,
    FLAGS_EXTRA_NO_XP,
    IMMUNITY_MESHLOK,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_ELEMENTAL,
    aura_text,
    boss_binding,
    boss_emote,
    cast_bar,
    heroic_entry,
    kit_creature,
    kit_raw,
    resolve_copy,
    self_visual,
)

MESHLOK = 12237
BOG_POD = 302054
POD_SCRIPT = 'npc_mara_bog_pod_rework'

meshlok_12237 = creature_template_columns(MESHLOK, **boss_binding(MESHLOK, immunity=IMMUNITY_MESHLOK))

_D4 = 'Maraudon build WP-D4 (Meshlok the Harvester)'

# --- ids (MeshlokLogic.h MeshlokSpells: kSpellSlice.first + n) -------------------------------------------------------

SPELL_SEED = 222510
SPELL_SPORES = 222511
SPELL_SOW_LOOK = 222512
SPELL_POD_PULSE = 222513
SPELL_RIPE = 222514
SPELL_HARVEST = 222515
SPELL_FATTENED = 222516
SPELL_FATTENED_HEROIC = 222517
SPELL_WAR_STOMP = 222518
SPELL_WAR_STOMP_HIT = 222519
SPELL_WAR_STOMP_LOOK = 222520
SPELLS_USED = 11

# --- numbers (MeshlokLogic.h Tune; lib/test_mara_meshlok.py pins each against the header) -----------------------------

SEED_AURA_MS = 6500                 # Tune::kSeedAuraMs (the 6 s carry and a margin; the landing takes it off)
HARVEST_CAST_MS = 2000              # Tune::kHarvestCastMs
STOMP_CAST_MS = 2000                # Tune::kStompCastMs
FATTENED_PCT = 15                   # Tune::kFattenedPct normal
FATTENED_PCT_HEROIC = 20            # Tune::kFattenedPct heroic
RIPE_SCALE_PCT = 50                 # the ripe pod's growth (VR: "scale growth only, no stock state kit")
STACK_LIMIT = 255                   # CumulativeAura: the client's counter (the script holds the caps)
SCHOOL_MASK_ALL = 127
POD_LEVEL = 46
POD_HEALTH_MODIFIER = 1.3028        # warrior 46 base 1,919 x 1.3028 = 2,501 (the script sets 2,500 exactly)
FACTION_MESHLOK = 834               # his stock faction (SELECT 2026-12-17)

# The VISUALS-REPORT picks (MeshlokLogic.h kVisual*).
SV_SEEDS = 180                      # Plant Seeds 5206 (anim only; VR RISKY: the pod appearing is the rest)
CDI_POD = 19292                     # Green Seedling, LasherOrchid x0.4 (creature_model_info 0.14 / 0.4)
SV_RIPE = 90812                     # Uldaman Jade Spines' green tint (with the growth)
SV_SPORE = 6099                     # Spore Cloud 21547
SV_STOMP = 90752                    # the shipped ThunderClap (VR: 2355 is WRONG, a StunSwirl State)

# Stock icons (Spell.dbc SpellIconID of the named spell; read from the stock DBC 2026-12-17).
_ICON_SEED = 1634                   # Seed Pod 48082
_ICON_SPORE = 41                    # Spore Cloud 21547
_ICON_STOMP = 50                    # War Stomp 15593
_ICON_HARVEST = 146                 # Cannibalize 20578 (Glutton's meal icon)

_SCRIPT_EXACT = f'{_D4}: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn of the reference row)'
_FIXED_PCT = f'{_D4}: a flat percent of a stat, not a damage or heal value'

# --- texts (rule 99: boss emotes type 41; hand SQL in rev_meshlok_maraudon.sql, rendered by
# _common.creature_text_sql(MESHLOK, TEXTS, TEXT_COMMENT); MeshlokLogic.h MeshlokTexts names the groups) -------------

TEXT_COMMENT = 'Meshlok the Harvester (Maraudon build D4)'
TEXTS = [
    boss_emote(0, '%s scatters seed. Carry it away from him!'),
    boss_emote(1, '%s lumbers toward a ripe pod.'),
    boss_emote(2, '%s devours a pod sprouting at his feet.'),
]


# --- helpers ----------------------------------------------------------------------------------------------------------

def _script_hit(spell_id: int, name: str, desc: str, notes: str, *, visual: int, icon: int):
    """A Nature hit whose amount the script sets (CastCustomSpell base point 0, DieSides 0: exact; RefFlatOn of the
    reference row, the tank row on the tank) with the resolve attribute set: no active defense, no redirection or
    reflection, no threat, cannot crit, always hits, ignores line of sight and caster modifiers."""
    return spell(
        id=spell_id, name=name, school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)],
        spell_icon_id=icon, notes=notes, raw_overrides=kit_raw(desc, **{**RESOLVE_RAW, 'SpellVisualID_1': visual}),
    )


def _fattened(spell_id: int, pct: int, notes: str):
    """Fattened on him for the fight, one stack a meal: +pct% damage done a stack (CumulativeAura 255; the script's
    Feast holds the cap). Not dispellable; removed on his reset, evade or death."""
    return spell(
        id=spell_id, name='Fattened', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, base_points=pct,
                        die_sides=0, misc_value=SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_CASTER,
                        potency_excluded=_FIXED_PCT)],
        spell_icon_id=_ICON_HARVEST, notes=notes,
        raw_overrides=kit_raw('Damage done increased.', aura_text('Fattened on the harvest. Hits harder.'),
                              instant=True, CumulativeAura=STACK_LIMIT, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _heroic_column(entry: int) -> dict:
    """`difficulty_entry_1` of the pod once WP-H has predicted or minted its heroic entry (heroic_entry reads the lock,
    then HEROIC_PREDICTED); until then it has none and the script sets the heroic health itself."""
    try:
        return {'difficulty_entry_1': heroic_entry(entry)}
    except KeyError:
        return {}


# --- the Bog Pod ------------------------------------------------------------------------------------------------------

_POD_FLAGS_EXTRA = (BOSS_FLAGS_EXTRA & ~FLAGS_EXTRA_INSTANCE_BIND) | FLAGS_EXTRA_NO_XP

bog_pod_302054 = creature_template(
    BOG_POD, 'Bog Pod',
    **kit_creature(faction=FACTION_MESHLOK, type=TYPE_ELEMENTAL, minlevel=POD_LEVEL, maxlevel=POD_LEVEL,
                   unit_class=1, rank=0, unit_flags=0, DamageModifier=0.0, HealthModifier=POD_HEALTH_MODIFIER,
                   detection_range=0.0, lootid=0, pickpocketloot=0, skinloot=0, mingold=0, maxgold=0,
                   flags_extra=_POD_FLAGS_EXTRA, ScriptName=POD_SCRIPT, **_heroic_column(BOG_POD)),
)
creature_model(BOG_POD, display_id=CDI_POD)

# --- Sow --------------------------------------------------------------------------------------------------------------

seed_222510 = spell(
    id=SPELL_SEED, name='Seed', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=SEED_AURA_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_SEED,
    notes=f'{_D4}, Sow: from 8 s, every 15 s, a random player (the tank included; heroic Bumper Crop: every fight '
          'player) carries the seed 6 s; the registry\'s 3 yd circle follows them (tag 1266) and lands where they '
          'stand; a Bog Pod sprouts there 3 s later. The carrier takes nothing extra (a job). A non-tank carrier\'s '
          'bot keeps a 15 yd RunOut from him (tag 1260); heroic carriers stack on one spot (tag 1262). The aura '
          'outlasts the carry by 0.5 s; the landing takes it off. Not dispellable. SV 180 (Plant Seeds).',
    raw_overrides=kit_raw('A seed is taking root.', aura_text('A seed is taking root. It will sprout where you stand.'),
                          CastingTimeIndex=1, SpellVisualID_1=SV_SEEDS, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

spores_222511 = _script_hit(
    SPELL_SPORES, 'Spores', 'A burst of spores.',
    f'{_D4}, Sow: with every Sow, 8% (heroic 15%) of the reference row on every fight player (his threat list), the '
    'tank row on the tank. Unavoidable (the healer\'s check). Exact amount from the script. Spore Cloud 21547\'s SV '
    '6099.', visual=SV_SPORE, icon=_ICON_SPORE,
)

sow_look_222512 = self_visual(
    SPELL_SOW_LOOK, 'Sow', SV_SEEDS,
    f'{_D4}, Sow: his scatter as he sows (the emote "%s scatters seed. Carry it away from him!"). Plant Seeds 5206\'s '
    'SV 180 (VR RISKY: an anim only; the seed\'s circle and the pod are the rest). Look only.',
    icon=_ICON_SEED, school=School.NATURE,
)

# --- the pods ---------------------------------------------------------------------------------------------------------

pod_pulse_222513 = _script_hit(
    SPELL_POD_PULSE, 'Spore Pulse', 'The pod puffs spores.',
    f'{_D4}, Pod pulse: each live Bog Pod, from its sprout, every 3 s: 3% (heroic 4%: five live pods are 20% a pulse) '
    'of the reference row on every fight player, the tank row on the tank. Cast by the pod (Meshlok as the original '
    'caster). Exact amount from the script. SV 6099.', visual=SV_SPORE, icon=_ICON_SPORE,
)

ripe_222514 = spell(
    id=SPELL_RIPE, name='Ripe', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_SCALE, base_points=RIPE_SCALE_PCT,
                    die_sides=0, implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_FIXED_PCT)],
    spell_icon_id=_ICON_SEED,
    notes=f'{_D4}, Harvest: a pod 15 s after its sprout is ripe: it casts this on itself (+50% size and Jade Spines\' '
          'green tint, SV 90812; VR: no stock "ripe" state, so growth and a tint). Meshlok walks to the nearest ripe '
          'pod and eats it. For the pod\'s life.',
    raw_overrides=kit_raw('Ripe for the harvest.', aura_text('Ripe for the harvest.'), instant=True,
                          SpellVisualID_1=SV_RIPE, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- Harvest, Fattened ------------------------------------------------------------------------------------------------

harvest_222515 = cast_bar(
    SPELL_HARVEST, 'Harvest', HARVEST_CAST_MS, 'Meshlok eats a pod.',
    f'{_D4}, Harvest: the 2 s bar at a ripe pod (or one that sprouted within 12 yd of him, eaten at once), cast on '
    'himself once he reaches it. The bar itself does nothing: the kit\'s Feast heals him 8% (heroic 10%) of his '
    'health and stacks Fattened (222516 / 222517) at its end. Not interruptible (the kick table: none for him).',
    icon=_ICON_HARVEST, school=School.NATURE,
)

fattened_222516 = _fattened(
    SPELL_FATTENED, FATTENED_PCT,
    f'{_D4}, Harvest (normal): each pod he eats adds a stack for the fight: +15% damage done a stack (his melee and '
    'Strike), cap 4 (+60%, the Feast\'s stackCap); he grows 10% a stack (the script, visual cap 1.4). Removed on his '
    'reset, evade or death.',
)

fattened_heroic_222517 = _fattened(
    SPELL_FATTENED_HEROIC, FATTENED_PCT_HEROIC,
    f'{_D4}, Harvest (heroic): +20% damage done a stack, no design cap (a whole missed crop is +100%); RB-121\'s '
    'ceiling is 40 stacks (logged "fattened-ceiling"), the size\'s visual cap 1.5. Removed on his reset, evade or '
    'death.',
)

# --- War Stomp --------------------------------------------------------------------------------------------------------

war_stomp_222518 = cast_bar(
    SPELL_WAR_STOMP, 'War Stomp', STOMP_CAST_MS, 'Meshlok rears up to stomp.',
    f'{_D4}, War Stomp: from 14 s, every 20 s: the 2 s bar on himself (the stock 15593 stunned 8 s; the stun goes). '
    'The registry\'s 8 yd circle round him lands with it (222519, tag 1264). Not interruptible.',
    icon=_ICON_STOMP,
)

war_stomp_hit_222519 = resolve_copy(
    SPELL_WAR_STOMP_HIT, 'War Stomp', School.NORMAL, 'Stomped.',
    f'{_D4}, War Stomp: everyone within 8 yd of him as the bar ends, the tank included (the tank may step out too): '
    '35% (heroic 60%) of the reference row (the tank row on the tank) and Weakened. No stun. Copy of the resolve '
    'spell 205001 (Physical).', icon=_ICON_STOMP,
)

war_stomp_look_222520 = self_visual(
    SPELL_WAR_STOMP_LOOK, 'War Stomp', SV_STOMP,
    f'{_D4}, War Stomp: the stomp on him as it lands. SV 90752 (the shipped ThunderClap; VR: the stock SV 2355 is '
    'WRONG, a stun swirl State). Look only.', icon=_ICON_STOMP,
)
