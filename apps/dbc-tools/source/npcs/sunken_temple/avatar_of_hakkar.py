"""
Sunken Temple build D5, the Avatar of Hakkar (8443) (.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md
s3.5 D5, s3.6; build spec docs/dungeons/sunken-temple-rework.md S:1118-1303). WP-D5 owns this file: its spells sit in
223960-224059, its creatures in 302150-302159, its GameObjects in 301620-301622 (modules/mod-dungeon-bosses
src/SunkenTemple/SunkenTempleRework.h). The C++ names the same ids at the same offsets (AvatarOfHakkarLogic.h);
lib/test_sunk_avatar_of_hakkar.py checks both.

- 8443 the Avatar of Hakkar: WP-S0's binding (boss_binding: the boss script, SmartAI off, the s3.6 normal
  HealthModifier, immunity -325 (stock, kept: no kick), INSTANCE_BIND with both assist flags, detection 12): warrior 50
  base 2,215 x 126.411 = 280,001 (stock level 49-50: 270,267 at 49, a designer question) plus unit_flags 0: the stock
  row is not selectable and immune to players (the stock event lifted that). His level, rank, faction (16) and
  DamageModifier stay stock. One creature_template_columns call per entry. Summoned, never spawned: the start object
  (the D5 rev's 301620 at the focus) replaces the stock egg path.
- 8440 Shade of Hakkar: SmartAI off (the D5 rev drops its 23 stock rows, the old event); the start object summons it
  at the focus for the 5 s before him, a look only.
- 8437 Hakkari Minion, 8438 Hakkari Bloodkeeper, 8497 Nightmare Suppressor: SmartAI off (the D5 rev drops their stock
  rows; none is spawned, only the old event summoned them).
- 302150 Hakkari Bloodkeeper: the rework's Bloodkeeper (npc_hakkari_bloodkeeper_rework): rises 3 yd from the
  focus (user 2026-12-30), walks about 15 s to a flame and feeds it; never attacks. The script sets
  its health (12,000, heroic 20,000).
- 302151 Spat Blood: a heroic spat pool's look (kit helper wearing the blood quad, scaled to the pool's radius).
- 302152 Drain Blood: an invisible stalker at his jaws, one for each player drunk; it channels 223977 at them.

Spells (223960-223977):
  223960  Drain Blood       the 3 s bar (not kickable; SV 94231: the drip, then his breath)
  223961  Drain Blood       the drink's hit (resolve copy, Shadow; SV 7269): the Frontal and the RegistryHit
  223962  Drained           5 s, cannot be healed (the drink's rider; not dispellable)
  223963  Clean Blood       his heal for each clean player drunk (script amount)
  223964  Tainted Blood     a drunk carrier's hit on him (script amount, Shadow)
  223965  Corrupted Blood   the carrier aura (until he drinks it; SHIPPED_RED_STATE)
  223966  Corrupted Blood   the plague's hit every 2 s (script amount, Shadow)
  223967  Blood Nova        the hit on everyone (resolve copy, Shadow)
  223968  Blood Nova        the nova on him (SV 15283, a look)
  223969  Fed Flame         his buff, one stack per feeding: +10% melee damage
  223970  Fed Flame         his heal for a feeding (script amount)
  223971  Curse of Tongues  heroic, first flame: casting 50% slower 15 s (a Curse: the bots' dispel)
  223972  Lash              heroic, second flame: 1 s stun on the tank (SV 808)
  223973  Lash              heroic, second flame: 5 s disarm on the tank
  223974  Cause Insanity    heroic, third flame: hostile to friends 8 s (MOD_FACTION 16; Magic; section 7 #1 A)
  223975  Spat Blood        heroic, the pools' hit (resolve copy, Shadow)
  223976  Fed Flame         a Bloodkeeper pours its blood at a flame (SV 7270, a look)
  223977  Drain Blood       the line to each player drunk, 2 s (Drain Life's SV 12655, a look)

Visual ids are VISUALS-REPORT's picks, imported from ._visuals (AV_*).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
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
    TYPE_NOT_SPECIFIED,
    aura_text,
    boss_binding,
    cast_bar,
    heroic_entry,
    kit_creature,
    kit_helper,
    kit_raw,
    resolve_copy,
    self_visual,
    yell,
)
from ._visuals import (
    AV_BLOOD_NOVA,
    AV_BLOODKEEPER_CDI,
    AV_CARRIER,
    AV_CAUSE_INSANITY,
    AV_CURSE_OF_TONGUES,
    AV_DRAIN_BREATH,
    AV_DRAIN_LINE,
    AV_LASH,
    AV_POOL_CDI,
    AV_SIPHON,
    AV_SIPHON_ALT,
    DISPLAY_INVISIBLE_STALKER,
)

_D5 = 'Sunken Temple build WP-D5 (the Avatar of Hakkar)'

AVATAR_OF_HAKKAR = 8443
SHADE_OF_HAKKAR = 8440
HAKKARI_MINION = 8437
HAKKARI_BLOODKEEPER_STOCK = 8438
NIGHTMARE_SUPPRESSOR = 8497
NPC_BLOODKEEPER = 302150
NPC_POOL = 302151
NPC_DRAIN_LINE = 302152

SPELL_DRAIN_BAR = 223960
SPELL_DRAIN_BLOOD = 223961
SPELL_DRAINED = 223962
SPELL_CLEAN_BLOOD = 223963
SPELL_TAINTED_BLOOD = 223964
SPELL_CORRUPTED_BLOOD = 223965
SPELL_CORRUPTED_TICK = 223966
SPELL_BLOOD_NOVA = 223967
SPELL_BLOOD_NOVA_LOOK = 223968
SPELL_FED_FLAME = 223969
SPELL_FEED_HEAL = 223970
SPELL_TONGUES = 223971
SPELL_LASH_STUN = 223972
SPELL_LASH_DISARM = 223973
SPELL_CAUSE_INSANITY = 223974
SPELL_SPAT_POOL = 223975
SPELL_FEED_LOOK = 223976
SPELL_DRAIN_LINE = 223977
SPELLS_USED = 18

# The C++ Tune (AvatarOfHakkarLogic.h); the DT test reads both.
DRAIN_CAST_MS = 3000                # Tune::kDrainCastMs
DRAIN_LINE_MS = 2000                # Tune::kDrainLineMs
HEAL_BLOCK_MS = 5000                # Tune::kHealBlockMs
FEED_BONUS_PCT = 10                 # Tune::kFeedBonusPct
FEED_CEILING_HEROIC = 20            # Tune::kFeedCeilingHeroic (the stack cap of Fed Flame)
TONGUES_MS = 15000                  # Tune::kTonguesMs
TONGUES_CAST_SLOW_PCT = 50
LASH_STUN_MS = 1000                 # Tune::kLashStunMs
LASH_DISARM_MS = 5000               # Tune::kLashDisarmMs
INSANITY_MS = 8000                  # Tune::kInsanityMs (section 7 #1 A; the spec's 10 s)
INSANITY_FACTION = 16               # Tune::kInsanityFaction: 8443's own faction (SELECT 2026-12-19)

LEVEL = 49                          # the Bloodkeeper's level (the stock 8438's)
FACTION_HAKKARI = 16                # 8443's and 8438's stock faction
# creature_classlevelstats basehp0, warrior level 49: 2,138 (SELECT 2026-12-19). The script sets the health on
# spawn (Health::kBloodkeeper 12,000, heroic 20,000); the modifier gives the same 12,000 before it does.
BLOODKEEPER_HEALTH_MODIFIER = 5.613         # 12,000.6 -> 12,001

TEXTS = [
    yell(1, 'I DRAW CLOSER TO THE WORLD!', sound=5867),
    yell(2, 'I TASTE THE BLOOD OF LIFE.', sound=5868),
    yell(3, 'I AM HERE!', sound=5869),
    yell(4, 'HAKKAR LIVES!', sound=5870),
    {**yell(5, 'The Avatar of Hakkar opens his jaws to drink. The corrupted, step forward!'),
     'type': TEXT_TYPE_BOSS_EMOTE},
]
TEXT_COMMENT = 'Avatar of Hakkar (Sunken Temple build D5)'

KEEPER_TEXTS = [
    {**yell(0, 'A Hakkari Bloodkeeper carries blood to the flame!'), 'type': TEXT_TYPE_BOSS_EMOTE},
]
KEEPER_TEXT_COMMENT = 'Hakkari Bloodkeeper (Sunken Temple build D5)'

_AURA_INTERRUPT_CHANGE_MAP = 0x00080000         # SpellDefines.h AURA_INTERRUPT_FLAG_CHANGE_MAP: leaving the map
_ATTR1_IS_CHANNELED = 0x4
_DEFENSE_MAGIC = 1
_DISPEL_MAGIC = 1
_DISPEL_CURSE = 2
_MECHANIC_DISARM = 1
_MECHANIC_STUN = 12
_AURA_MOD_FACTION = 243                         # SPELL_AURA_MOD_FACTION (not in the DSL's AuraType)
_SPELL_SCHOOL_MASK_NORMAL = 1                   # Fed Flame grows his melee only (the registry hits ignore it)
_SCRIPT_BP = ('Sunken Temple Avatar of Hakkar: an exact amount the script sets as the base point '
              '(DungeonKit::RefFlatOn on a player, a percent of his maximum health on him)')

_ADD_FLAGS_EXTRA = FLAGS_EXTRA_NO_XP | FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS
_KIT = kit_creature(faction=FACTION_HAKKARI, type=TYPE_NOT_SPECIFIED)

# Stock icons (stock Spell.dbc SpellIconID of the named spell).
_ICON_SIPHON = 153                  # Blood Siphon 24322
_ICON_CORRUPTED_BLOOD = 160         # Corrupted Blood 24328
_ICON_FRENZY = 95                   # Frenzy 24318
_ICON_TONGUES = 692                 # Curse of Tongues 12889
_ICON_LASH = 138                    # Lash 6607
_ICON_INSANITY = 235                # Cause Insanity 12888


def _heroic_column(entry: int) -> dict:
    """`difficulty_entry_1` of a build unit once WP-H has predicted or minted its heroic entry; until then the unit has
    none and the script sets the heroic health itself."""
    try:
        return {'difficulty_entry_1': heroic_entry(entry)}
    except KeyError:
        return {}


def _script_hit(spell_id: int, name: str, desc: str, notes: str, *, icon: int):
    """A Shadow hit the script casts triggered with its own amount (CastCustomSpell bp0): an exact number, no crit,
    always hits, ignores caster modifiers and line of sight, no threat. Any target (R-1 #9 B): an insane carrier wears
    his faction for 8 s and an enemy-only target would refuse it; a damage-only spell is negative either way."""
    return spell(
        id=spell_id, name=name, school=School.SHADOW, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_SCRIPT_BP)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, instant=True, InterruptFlags=0, PreventionType=0, DefenseType=_DEFENSE_MAGIC,
                              AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_CANT_CRIT | ATTR2_IGNORE_LINE_OF_SIGHT,
                              AttributesEx3=ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _self_heal(spell_id: int, name: str, desc: str, notes: str, *, icon: int):
    """His heal of the amount the script sets (a percent of his maximum health), on himself: no crit, ignores his
    modifiers, no threat."""
    return spell(
        id=spell_id, name=name, school=School.SHADOW, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=0,
        effects=[Effect(type=EffectType.HEAL, base_points=0, die_sides=0, implicit_target_a=TARGET_UNIT_CASTER,
                        potency_excluded=_SCRIPT_BP)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_CANT_CRIT,
                              AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _debuff(spell_id: int, name: str, duration_ms: int, aura: int, base_points: int, desc: str, aura_desc: str,
            icon: int, notes: str, *, dispel: int = 0, mechanic: int = 0, misc_value: int = 0, visual: int = 0,
            target: int = TARGET_UNIT_TARGET_ENEMY):
    """A debuff the boss puts on a player (triggered): it lands (always hits, through immunities), gone on a map
    change; `dispel` 0 is not dispellable. `target` TARGET_UNIT_TARGET_ANY reaches an insane player too (R-1 #9 B; the
    debuff attribute keeps it negative)."""
    raw = kit_raw(desc, aura_text(aura_desc), instant=True, DefenseType=_DEFENSE_MAGIC, AttributesEx=ATTR1_NO_THREAT,
                  AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=ATTR3_ALWAYS_HIT,
                  AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=School.SHADOW, dispel=dispel, mechanic=mechanic,
        attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=base_points, die_sides=0,
                        misc_value=misc_value, implicit_target_a=target,
                        potency_excluded=f'{name}: a fixed effect, not a damage or heal value')],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


# --- the units --------------------------------------------------------------------------------------------------------

avatar_of_hakkar_8443 = creature_template_columns(AVATAR_OF_HAKKAR, **boss_binding(AVATAR_OF_HAKKAR, unit_flags=0))
shade_of_hakkar_8440 = creature_template_columns(SHADE_OF_HAKKAR, AIName='')
hakkari_minion_8437 = creature_template_columns(HAKKARI_MINION, AIName='')
hakkari_bloodkeeper_8438 = creature_template_columns(HAKKARI_BLOODKEEPER_STOCK, AIName='')
nightmare_suppressor_8497 = creature_template_columns(NIGHTMARE_SUPPRESSOR, AIName='')

bloodkeeper_302150 = creature_template(
    NPC_BLOODKEEPER, 'Hakkari Bloodkeeper',
    **{**_KIT, 'minlevel': LEVEL, 'maxlevel': LEVEL, 'unit_class': 1, 'rank': 1, 'unit_flags': 0,
       'HealthModifier': BLOODKEEPER_HEALTH_MODIFIER, 'DamageModifier': 1.0, 'detection_range': 0.0, 'lootid': 0,
       'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0, 'maxgold': 0, 'flags_extra': _ADD_FLAGS_EXTRA,
       'ScriptName': 'npc_hakkari_bloodkeeper_rework', **_heroic_column(NPC_BLOODKEEPER)},
)
creature_model(NPC_BLOODKEEPER, display_id=AV_BLOODKEEPER_CDI)

spat_blood_302151 = creature_template(
    NPC_POOL, 'Spat Blood',
    **{**kit_helper(_KIT), 'minlevel': LEVEL, 'maxlevel': LEVEL, 'rank': 0, 'unit_class': 1, 'ScriptName': ''},
)
creature_model(NPC_POOL, display_id=AV_POOL_CDI)

drain_line_302152 = creature_template(
    NPC_DRAIN_LINE, 'Drain Blood',
    **{**kit_helper(_KIT), 'minlevel': LEVEL, 'maxlevel': LEVEL, 'rank': 0, 'unit_class': 1, 'ScriptName': ''},
)
creature_model(NPC_DRAIN_LINE, display_id=DISPLAY_INVISIBLE_STALKER)

# --- Drain Blood ------------------------------------------------------------------------------------------------------

drain_bar_223960 = cast_bar(
    SPELL_DRAIN_BAR, 'Drain Blood', DRAIN_CAST_MS, 'Opens his jaws to drink the blood of those before him.',
    f'{_D5}: the 3 s bar at 17 s of each 20 s cycle, with the boss emote (the kit BarLatch, tag 1498 live-only). The '
    'Frontal on the clean (tag 1491) and the carriers\' cone Soak (tag 1492) are registered as it starts and resolve '
    'as it lands. Must land: not interruptible (his immunity -325; the cone is the warning). SV 94231: red drips '
    'from his jaws through the bar, then the red breath as it lands.',
    icon=_ICON_SIPHON, visual=AV_DRAIN_BREATH, school=School.SHADOW,
)

drain_blood_223961 = resolve_copy(
    SPELL_DRAIN_BLOOD, 'Drain Blood', School.SHADOW, 'He drinks the blood of everyone before him.',
    f'{_D5}: the drink. The Frontal\'s hit (90 degrees, 20 yd on his facing, tag 1491): a clean player who is not the '
    'tank takes 40% (heroic 50%) of the reference row and Weakened, and heals him 1% (heroic 3%). The RegistryHit as '
    'the bar lands (tag 1497): the tank and every carrier in the cone take 20% (heroic 30%), the tank row on the tank; '
    'a carrier drunk hurts him 1% and is cured. Everyone drunk wears Drained. A copy of the mod-boss-mechanics resolve '
    'spell (Shadow). V AV_SIPHON = Blood Siphon 24323\'s SV 7269 (the drink beam).',
    icon=_ICON_SIPHON, visual=AV_SIPHON,
)

drained_223962 = _debuff(
    SPELL_DRAINED, 'Drained', HEAL_BLOCK_MS, AuraType.MOD_HEALING_PCT, -100, 'Drained of blood.',
    'Drained of blood. Cannot be healed.', _ICON_SIPHON,
    f'{_D5}: the drink\'s rider (the Frontal and the RegistryHit): healing taken -100% for 5 s. Not dispellable. '
    'AuraInterruptFlags CHANGE_MAP; removed when the fight ends.',
)

drain_line_223977 = spell(
    id=SPELL_DRAIN_LINE, name='Drain Blood', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_DO_NOT_DISPLAY, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=DRAIN_LINE_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_SIPHON,
    notes=f'{_D5}: the line from his jaws to each player drunk (user 2026-12-30): a stalker (302152) there channels at '
          'them for 2 s from the landing. One stalker each: a unit channels at one target only. V AV_DRAIN_LINE = '
          'Drain Life 689\'s SV 12655. Look only.',
    raw_overrides=kit_raw(CastingTimeIndex=1, InterruptFlags=0, ChannelInterruptFlags=0, PreventionType=0,
                          SpellVisualID_1=AV_DRAIN_LINE, AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

clean_blood_223963 = _self_heal(
    SPELL_CLEAN_BLOOD, 'Clean Blood', 'Clean blood restores the Blood God.',
    f'{_D5}: his heal for each clean player drunk (the Frontal\'s onHit, and a clean tank as the bar lands): 1% '
    '(heroic 3%) of his maximum health, the amount set by the script (CastCustomSpell on himself).',
    icon=_ICON_SIPHON,
)

tainted_blood_223964 = _script_hit(
    SPELL_TAINTED_BLOOD, 'Tainted Blood', 'Corrupted blood sickens the Blood God.',
    f'{_D5}: a drunk carrier\'s hit on him: the carrier casts it (triggered) at him for 1% of his maximum health, the '
    'amount set by the script. Shadow, no threat. Still lands after the fourth heroic feeding (the drink no longer '
    'cures).',
    icon=_ICON_CORRUPTED_BLOOD,
)

# --- Corrupted Blood --------------------------------------------------------------------------------------------------

corrupted_blood_223965 = spell(
    id=SPELL_CORRUPTED_BLOOD, name='Corrupted Blood', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_CORRUPTED_BLOOD,
    notes=f'{_D5}: the carrier aura (tag 1490): at 3 s of each cycle on 2 (heroic 3) random players, the tank '
          'included, with an emote naming them; every 2 s it jumps to every clean player within 5 (heroic 8) yd of a '
          'carrier and the plague hits every carrier (223966). Lasts until he drinks it (Drain Blood cures a drunk '
          'carrier 1 s after the bar; after the fourth heroic feeding nothing cures it). Not dispellable. Heroic: a '
          'spat pool infects whoever touches it. V AV_CARRIER = SHIPPED_RED_STATE (the red carrier state).',
    raw_overrides=kit_raw('Corrupted blood that spreads to anyone nearby.',
                          aura_text('Your blood is corrupted. It spreads to anyone nearby until the Avatar drinks it.'),
                          instant=True, SpellVisualID_1=AV_CARRIER, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

corrupted_tick_223966 = _script_hit(
    SPELL_CORRUPTED_TICK, 'Corrupted Blood', 'Corrupted blood burns the carrier.',
    f'{_D5}: the plague\'s hit on every carrier every 2 s (tag 1499 live-only): 4% (heroic 5%) of the reference row, '
    'the tank row on the tank, grown by Fed Flame (BuffedPct, both difficulties: decision 59), the amount set by the '
    'script (RefFlatOn). Shadow.',
    icon=_ICON_CORRUPTED_BLOOD,
)

# --- Blood Nova -------------------------------------------------------------------------------------------------------

blood_nova_223967 = resolve_copy(
    SPELL_BLOOD_NOVA, 'Blood Nova', School.SHADOW, 'A wave of blood strikes everyone in the room.',
    f'{_D5}: at 8 s and 16 s of each cycle, a RegistryHit on everyone in the room (tag 1496 live-only): 15% (heroic '
    '20%) of the reference row, the tank row on the tank, grown by Fed Flame (both difficulties), no Weakened. A copy '
    'of the mod-boss-mechanics resolve spell (Shadow).',
    icon=_ICON_CORRUPTED_BLOOD,
)

blood_nova_look_223968 = self_visual(
    SPELL_BLOOD_NOVA_LOOK, 'Blood Nova', AV_BLOOD_NOVA,
    f'{_D5}: the nova on him as Blood Nova lands. V AV_BLOOD_NOVA = SV 15283. Look only.',
    icon=_ICON_CORRUPTED_BLOOD, school=School.SHADOW,
)

# --- the Bloodkeepers and the fed flames ------------------------------------------------------------------------------

fed_flame_223969 = spell(
    id=SPELL_FED_FLAME, name='Fed Flame', school=School.SHADOW, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE,
                    base_points=FEED_BONUS_PCT, die_sides=0, misc_value=_SPELL_SCHOOL_MASK_NORMAL,
                    implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded='Fed Flame: a flat +10% melee damage per stack, not a damage value')],
    spell_icon_id=_ICON_FRENZY,
    notes=f'{_D5}: his buff, one stack per feeding (tags 1493 and 1496 live-only): +10% melee damage per stack '
          '(Physical only; his avoidable hits grow by the same percent in the script: BuffedPct, normal the plague '
          'and Blood Nova, heroic every avoidable hit). Normal four at most; heroic no cap (a ceiling of 20 stacks, '
          'logged). Removed when the fight ends.',
    raw_overrides=kit_raw('The flames feed the Blood God.',
                          aura_text('Fed by the eternal flames. Deals more damage with each feeding.'),
                          instant=True, CumulativeAura=FEED_CEILING_HEROIC, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

feed_heal_223970 = _self_heal(
    SPELL_FEED_HEAL, 'Fed Flame', 'The flame feeds the Blood God.',
    f'{_D5}: his heal as a Bloodkeeper feeds a flame: 5% of his maximum health, the amount set by the script.',
    icon=_ICON_FRENZY,
)

feed_look_223976 = self_visual(
    SPELL_FEED_LOOK, 'Fed Flame', AV_SIPHON_ALT,
    f'{_D5}: a Bloodkeeper pours its blood at its flame (it casts this on itself, turns unselectable and despawns '
    '1.5 s later). V AV_SIPHON_ALT = Blood Siphon 24322\'s SV 7270 (the bloodbolt chest). Look only.',
    icon=_ICON_SIPHON, school=School.SHADOW,
)

# --- heroic: the flames' spells and the spat pools --------------------------------------------------------------------

tongues_223971 = _debuff(
    SPELL_TONGUES, 'Curse of Tongues', TONGUES_MS, AuraType.MOD_CASTING_SPEED_NOT_STACK, -TONGUES_CAST_SLOW_PCT,
    'Forces the target to speak in the tongue of the Blood God.', 'Casting slowed.', _ICON_TONGUES,
    f'{_D5}, heroic, after the first feeding: at 1 s of each cycle on every player within 20 yd of him: casting 50% '
    'slower for 15 s. A Curse: the bots dispel it (Descriptor dispels, priority 1). V AV_CURSE_OF_TONGUES = Curse of '
    'Tongues 12889\'s SV 339.',
    dispel=_DISPEL_CURSE, visual=AV_CURSE_OF_TONGUES, target=TARGET_UNIT_TARGET_ANY,
)

lash_stun_223972 = _debuff(
    SPELL_LASH_STUN, 'Lash', LASH_STUN_MS, AuraType.MOD_STUN, 0, 'Lashes the target.', 'Stunned.', _ICON_LASH,
    f'{_D5}, heroic, after the second feeding: at 11 s of each cycle on his victim, 1 s stun (with the disarm '
    '223973). Not dispellable. V AV_LASH = Lash 6607\'s SV 808.',
    mechanic=_MECHANIC_STUN, visual=AV_LASH,
)

lash_disarm_223973 = _debuff(
    SPELL_LASH_DISARM, 'Lash', LASH_DISARM_MS, AuraType.MOD_DISARM, 0, 'Lashes the weapon from the target\'s grip.',
    'Disarmed.', _ICON_LASH,
    f'{_D5}, heroic, after the second feeding: with the stun 223972, 5 s disarm on his victim. Not dispellable.',
    mechanic=_MECHANIC_DISARM,
)

cause_insanity_223974 = _debuff(
    SPELL_CAUSE_INSANITY, 'Cause Insanity', INSANITY_MS, _AURA_MOD_FACTION, 0, 'Drives the target insane.',
    'Insane. Hostile to your allies.', _ICON_INSANITY,
    f'{_D5}, heroic, after the third feeding: at 5 s of each cycle on a random player who is not the tank: '
    'SPELL_AURA_MOD_FACTION (243) to faction 16 (his own) for 8 s: hostile to the group, not charmed (the player keeps '
    'control). Magic, a negative aura: a teammate\'s offensive dispel cannot remove it (Unit::GetDispellableAuraList '
    'lists only positive auras on a hostile target); a self-cleanse or an immunity can. Section 7 #1 A: never in the '
    'bots\' dispels or hostile player auras. V AV_CAUSE_INSANITY = Cause Insanity 12888\'s SV 137.',
    dispel=_DISPEL_MAGIC, misc_value=INSANITY_FACTION, visual=AV_CAUSE_INSANITY,
)

spat_pool_223975 = resolve_copy(
    SPELL_SPAT_POOL, 'Spat Blood', School.SHADOW, 'A pool of spat blood burns everyone inside and corrupts them.',
    f'{_D5}, heroic: the pools\' hit: one ZoneSet for every pool (rule 154; tag 1494), a 4 yd circle where each drunk '
    'carrier stood and a 5 yd circle where a Bloodkeeper died, 20% of the reference row a second (the tank row on the '
    'tank) grown by Fed Flame, and Corrupted Blood on whoever it hits. The pools last the fight. A copy of the '
    'mod-boss-mechanics resolve spell (Shadow). The look is 302151 wearing the blood quad (AV_POOL_CDI).',
    icon=_ICON_CORRUPTED_BLOOD,
)
