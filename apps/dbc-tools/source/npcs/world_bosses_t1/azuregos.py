"""
T1 world bosses build WP-W1: Azuregos (6109, map 1, Azshara) (.agents/plans/world-bosses-t1-build/
world-bosses-t1-build.HANDOFF.md s3.7.1, s3.5 rules 1-39 and the kick and dispel table, s3.6, s7 #8 A, #21 A, #22 A,
#25 A, #26 A, #27 A; build spec docs/dungeons/world-bosses-t1-rework.md "## Azuregos", AZ1-AZ14, rulings 13-25). WP-W1
owns this file: its spells are kSpellsAzuregos 215220-215289 of modules/mod-dungeon-bosses
src/WorldBosses/WorldBossesRework.h only (AzuregosLogic.h names the same ids and holds every number); his texts and the
new immunity set are the core SQL rev of W1 (data/sql/updates/pending_db_world).

- 6109 Azuregos: bound here and by the WS0 rev to boss_azuregos_rework, SmartAI off, and his own immunity set 1974
  (s7 #26 A: the stock -294 without the Arcane school; stun, root, snare, silence, fear and the rest stay; not
  interrupt immune: Arcane Blast is kickable). Health comes from the raid count at the pull (C++), so HealthModifier
  stays stock. His loot is L's.
- 301305 Manastorm: a passive helper (not attackable, not selectable) on the invisible stalker skin. He summons one
  on each storm's spot: it owns the storm's registry zone (rule 28) and casts the storm's ground (effect 27, SV 10386).

Spells. Registry hits are copies of the mod-boss-mechanics resolve spell (the registry sets each target's number: a
percent of the reference row, the tank row on a tank). His own hits (Backlash, Chill's freeze, the bomb carrier, Arcane
Blast, the Frost Breath tank hit) are bound to spell_azuregos_percent_hit, which sets the damage at launch from the
boss's live percent (Ascendant Magic, Arcane Charge, Brittle). Every damage spell ignores the caster's modifiers and
cannot be redirected or reflected (rule 2). The kick table: Arcane Blast is his only kickable cast (InterruptFlags 8,
PreventionType 1, Arcane); every bar has InterruptFlags 0 (s7 #8 A). Chill is the expected Magic dispel; Reflection,
Brittle, the fuse, Arcane Charge, Ascendant Magic, Stolen Mana and the lockout pair have no dispel type (rule 25,
s7 #25 A).

  215220  Arcane Vacuum       AZ1 the 2 s bar (SV 965)
  215221  Arcane Vacuum       AZ1 the landing flash a moved player casts on itself (SV 9343)
  215222  Frost Breath        AZ2 the 3 s bar (SV 5940)
  215223  Frost Breath        AZ2 -40% speed 6 s: the cone's rider and the tank's (SV 90856)
  215224  Brittle             AZ12 90 s on the tank Frost Breath hit (the double capped at 75% of maximum health)
  215225  Flame Nova          AZ3 the 3 s bar (SV 14908)
  215226  Arcane Implosion    AZ4 the 3 s bar (SV 90853, the violet nova)
  215227  Frost Attunement    the glow on him (SV 6589)
  215228  Fire Attunement     the glow on him (SV 90851)
  215229  Arcane Attunement   the glow on him (SV 90852)
  215230  Manastorm           AZ5 the storm's ground: effect 27 on the stalker, 8 yd, 20 s (SV 10386)
  215231  Manastorm           AZ5 10% a second: resolve copy, Frost
  215232  Stolen Mana         AZ6 the meter's stacks on him
  215233  Backlash            AZ7 the 3 s bar (SV 8808)
  215234  Backlash            AZ7 30% to everyone fighting him, Arcane
  215235  Reflection          AZ7 a copy of 22067: reflects every spell 10 s, no dispel type (SV 6379)
  215236  Chill               AZ8 Magic, a growing slow, 10 s (SV 5939)
  215237  Chill               AZ8 undispelled: frozen 2 s and 25%, Frost (SV 6778)
  215238  Living Bomb         AZ9 the 6 s fuse on the carrier (SV 11840)
  215239  Living Bomb         AZ9 the bystanders' 40%: resolve copy, Fire (SV 5679)
  215240  Arcane Blast        AZ10 2 s, kickable, on the tank, 40% (SV 268)
  215241  Arcane Charge       AZ10 +25% to the next Blast a stack, 60 s
  215242  Ascendant Magic     AZ11 +5% damage done a stack
  215243  Frost Breath        AZ2 the raid's cone: resolve copy, Frost
  215244  Mark of Frost       AZ13 the lockout mark (15 min, death persistent)
  215245  Aura of Frost       AZ13 the lockout effect: frozen 30 s (SV 6778)
  215246  Flame Nova          AZ3 resolve copy, Fire
  215247  Arcane Implosion    AZ4 resolve copy, Arcane
  215248  Frost Breath        AZ2 / AZ12 the tank's hit and Brittle's double, Frost
  215249  Living Bomb         AZ9 the carrier's 25%, Fire (SV 5679)
  215250-215289 spare.

Looks (V, s3.10, s7 #23 A, #24 A): Manastorm's SV 10386 is wired only on the effect-27 spell (WRONG as a registry
Zone); the markers are the registry's (blue cone, red Nova, purple donut on the 0.20 step, teal storms, red bomb rings).
The shipped ground discs (fire 90874 under the Nova, arcane 90871 on the Implosion's safe center, frost 90831 under
each storm) are creature displays the C++ puts on a 301305 stalker (AzuregosLogic.h kDisc*, pinned by the test).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR0_DO_NOT_LOG,
    ATTR0_NO_ACTIVE_DEFENSE,
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ATTR3_ALWAYS_HIT,
    ATTR3_NOT_A_PROC,
    kit_creature,
    kit_helper,
    self_visual,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    AZUREGOS,
    SCRIPT_AZUREGOS,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    boss_columns,
    cast_bar,
    kit_raw,
    lockout_mark,
    resolve_copy,
)
from ._visuals import (
    AZ_BACKLASH,
    AZ_BLAST,
    AZ_BOMB_BURST,
    AZ_BOMB_FUSE,
    AZ_CHILL,
    AZ_FLAME_NOVA,
    AZ_FREEZE,
    AZ_FROST_BREATH,
    AZ_FROST_BREATH_ALT,
    AZ_GLOW_ARCANE,
    AZ_GLOW_FIRE,
    AZ_GLOW_FROST,
    AZ_ICON_MANA_SIPHON,
    AZ_IMPLOSION,
    AZ_LAND_FLASH,
    AZ_MANASTORM,
    AZ_MARK_OF_FROST,
    AZ_REFLECTION,
    AZ_VACUUM,
    DISPLAY_RIFT_STALKER,
)

_W1 = 'T1 world bosses W1 (Azuregos)'

# --- ids (AzuregosLogic.h AzuregosSpells: the same names at the same offsets; the test pins them) ---------------------

SPELL_VACUUM_BAR = 215220
SPELL_VACUUM_LANDING = 215221
SPELL_FROST_BREATH_BAR = 215222
SPELL_FROST_BREATH_SLOW = 215223
SPELL_BRITTLE = 215224
SPELL_FLAME_NOVA_BAR = 215225
SPELL_IMPLOSION_BAR = 215226
SPELL_GLOW_FROST = 215227
SPELL_GLOW_FIRE = 215228
SPELL_GLOW_ARCANE = 215229
SPELL_MANASTORM_LOOK = 215230
SPELL_MANASTORM_TICK = 215231
SPELL_STOLEN_MANA = 215232
SPELL_BACKLASH_BAR = 215233
SPELL_BACKLASH_HIT = 215234
SPELL_REFLECTION = 215235
SPELL_CHILL = 215236
SPELL_CHILL_FREEZE = 215237
SPELL_BOMB_FUSE = 215238
SPELL_BOMB_BURST = 215239
SPELL_ARCANE_BLAST = 215240
SPELL_ARCANE_CHARGE = 215241
SPELL_ASCENDANT_MAGIC = 215242
SPELL_FROST_BREATH_HIT = 215243
SPELL_MARK_OF_FROST = 215244
SPELL_AURA_OF_FROST = 215245
SPELL_FLAME_NOVA_HIT = 215246
SPELL_IMPLOSION_HIT = 215247
SPELL_FROST_BREATH_TANK = 215248
SPELL_BOMB_CARRIER = 215249

NPC_MANASTORM = 301305

# s7 #26 A: the stock -294 (Arcane school, MechanicsMask 1235123966) without the school (the W1 rev inserts it).
IMMUNITY_AZUREGOS = 1974
STOCK_IMMUNITY_MECHANICS = 1235123966

# --- numbers (AzuregosLogic.h Tune: the test pins each pair) ----------------------------------------------------------

VACUUM_BAR_MS = 2000
ANSWER_BAR_MS = 3000
BACKLASH_BAR_MS = 3000
BREATH_SLOW_PCT = 40
BREATH_SLOW_MS = 6000
BRITTLE_MS = 90000                  # user 13 B (re-rules batch 2's 55 s): a repeat Frost answer meets it
BRITTLE_CAP_PCT = 75                # design batch 4 A: the doubled hit tops out at 75% of maximum health
STORM_RADIUS = 8.0
STORM_LIFE_MS = 20000
REFLECTION_MS = 10000
CHILL_MS = 10000
CHILL_SLOW_START_PCT = 10
CHILL_TICK_MS = 1000
CHILL_FREEZE_MS = 2000
BOMB_FUSE_MS = 6000
BLAST_CAST_MS = 2000
CHARGE_MS = 60000
ASCENDANT_PCT = 5
AURA_OF_FROST_MS = 30000
STACK_LIMIT = 255                   # rule 23: the client counter caps at 255

# --- engine values (SharedDefines.h, SpellAuraDefines.h) --------------------------------------------------------------

_DISPEL_MAGIC = 1
_AURA_REFLECT_SPELLS = 28           # SPELL_AURA_REFLECT_SPELLS (stock Reflection 22067's)
_SCHOOL_MASK_ALL = 127
_INTERRUPT_FLAG_INTERRUPT = 0x8     # SPELL_INTERRUPT_FLAG_INTERRUPT: a kick stops it
_PREVENTION_TYPE_SILENCE = 1
_TARGET_UNIT_TARGET_ENEMY = 6
_TARGET_DEST_CASTER = 18
_TARGET_DEST_DYNOBJ_ALLY = 29

_ICON_VACUUM = 1480                 # Arcane Vacuum 21147
_ICON_FROST_BREATH = 193            # Frost Breath 21099
_ICON_FLAME_NOVA = 33               # Fire Nova 8349
_ICON_IMPLOSION = 2152              # Arcane Nova 35261
_ICON_MANASTORM = 285               # Manastorm 21097
_ICON_CHILL = 35                    # Chill 21098
_ICON_BLAST = 12                    # Arcane Blast 16067
_ICON_CHARGE = 2294                 # Arcane Blast 36032 (the arcane charge icon)
_ICON_ASCENDANT = 62                # Arcane Power 12042
_ICON_BOMB = 1646                   # Living Bomb 20475
_ICON_REFLECTION = 87               # Reflection 22067
_ICON_MARK_OF_FROST = 180           # Mark of Frost 23182
_ICON_AURA_OF_FROST = 182           # Aura of Frost 23186

_HIT_EXCLUDED = ('T1 world bosses W1: spell_azuregos_percent_hit sets the damage at launch from the reference row and '
                 'the boss\'s live percent (Ascendant Magic, Arcane Charge, Brittle)')
_DONE_EXCLUDED = 'T1 world bosses W1: Ascendant Magic is a flat +5% damage done a stack, not a damage or heal value'
_PERCENT_HIT_SCRIPT = 'spell_azuregos_percent_hit'
_CHILL_SCRIPT = 'spell_azuregos_chill'

# --- the creatures ----------------------------------------------------------------------------------------------------

azuregos_6109 = creature_template_columns(AZUREGOS, **boss_columns(SCRIPT_AZUREGOS, immunities=IMMUNITY_AZUREGOS))

_HELPER = kit_helper(kit_creature(faction=14, type=2))      # dragonkin, like him
manastorm_301305 = creature_template(
    NPC_MANASTORM, 'Manastorm', **{**_HELPER, 'minlevel': 63, 'maxlevel': 63, 'rank': 0, 'unit_class': 1},
)
creature_model(NPC_MANASTORM, display_id=DISPLAY_RIFT_STALKER)      # the invisible stalker skin (CDI 11686)


# --- builders ---------------------------------------------------------------------------------------------------------

def _percent_hit(spell_id: int, name: str, school: School, desc: str, notes: str, *, icon: int, visual: int = 0,
                 cast_ms: int = 0, kickable: bool = False, extra_effects: tuple = (), duration_ms: int = 0):
    """A hit of his own: SCHOOL_DAMAGE on one enemy, the damage set at launch by spell_azuregos_percent_hit (rule 2:
    ignores caster modifiers, never redirected or reflected, cannot crit, always hits, DmgClass magic). `kickable`:
    InterruptFlags 8 and PreventionType 1 (Arcane Blast, s7 #8 A); else not interruptible."""
    raw = kit_raw(
        desc, Attributes=ATTR0_NO_ACTIVE_DEFENSE,
        AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION | ATTR1_NO_THREAT,
        AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT,
        AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS, DefenseType=1,
        InterruptFlags=_INTERRUPT_FLAG_INTERRUPT if kickable else 0,
        PreventionType=_PREVENTION_TYPE_SILENCE if kickable else 0,
    )
    if not cast_ms:
        raw['CastingTimeIndex'] = 1
        raw['AttributesEx4'] = ATTR4_NO_CAST_LOG
    if visual:
        raw['SpellVisualID_1'] = visual
    s = spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY,
                        potency_excluded=_HIT_EXCLUDED), *extra_effects],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )
    scripted_by(s, _PERCENT_HIT_SCRIPT)
    return s


def _own_aura(spell_id: int, name: str, aura_desc: str, notes: str, *, icon: int, duration_ms: int = -1,
              visual: int = 0, stacks: int = 0, school: School = School.ARCANE, effect: Effect | None = None):
    """An aura he wears (a glow, a meter, a stack): on himself, positive, no dispel type (Purge and Spellsteal cannot
    take it, rule 25), NO_IMMUNITIES. `stacks`: CumulativeAura (the script sets the count, rule 23)."""
    more = {'AttributesEx': ATTR1_NO_THREAT, 'AttributesEx4': ATTR4_NO_CAST_LOG}
    if visual:
        more['SpellVisualID_1'] = visual
    if stacks:
        more['CumulativeAura'] = stacks
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0,
        cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=duration_ms,
        effects=[effect or Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                                  implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes, raw_overrides=kit_raw('', aura_desc, instant=True, **more),
    )


def _debuff(spell_id: int, name: str, school: School, desc: str, aura_desc: str, notes: str, *, icon: int,
            duration_ms: int, effects: list, visual: int = 0, dispel: int = 0, no_immunities: bool = True):
    """A debuff he puts on a player (AddAura or a triggered cast): TARGET_UNIT_TARGET_ANY."""
    more = {'AttributesEx': ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
            'AttributesEx2': ATTR2_IGNORE_LINE_OF_SIGHT, 'AttributesEx4': ATTR4_NO_CAST_LOG}
    if visual:
        more['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, dispel=dispel, mechanic=0,
        attributes=ATTR0_AURA_IS_DEBUFF | (ATTR0_NO_IMMUNITIES if no_immunities else 0), cast_time_ms=0,
        cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=duration_ms, effects=effects, spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, aura_desc, instant=True, **more),
    )


def _slow(pct: int) -> Effect:
    """-pct% movement (BasePoints -(pct + 1) + DieSides 1), the standing_in_it shape."""
    return Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DECREASE_SPEED, base_points=-(pct + 1),
                  die_sides=1, implicit_target_a=TARGET_UNIT_TARGET_ANY)


def _stun(target: int = TARGET_UNIT_TARGET_ANY) -> Effect:
    return Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_STUN, base_points=0, implicit_target_a=target)


# --- AZ1 Arcane Vacuum ------------------------------------------------------------------------------------------------

vacuum_bar_215220 = cast_bar(
    SPELL_VACUUM_BAR, 'Arcane Vacuum', VACUUM_BAR_MS, 'Azuregos draws everything magical to him.',
    f'{_W1}, AZ1: every 30 s from 30 s, the 2 s bar with the stock yell "Come, little ones. Face me!"; at its end '
    'every player fighting him within 50 yd lands 3 to 8 yd from him on the ground rule (C++ NearTeleportTo; no threat '
    'change, ruling 14). Not interruptible (s7 #8 A). Arcane Vacuum 21147\'s SV 965 (the blue dome). The stock 21147 '
    'and its spell_arcane_vacuum stay bound and unused (RB-6).',
    icon=_ICON_VACUUM, visual=AZ_VACUUM, school=School.ARCANE,
)

vacuum_landing_215221 = self_visual(
    SPELL_VACUUM_LANDING, 'Arcane Vacuum', AZ_LAND_FLASH,
    f'{_W1}, AZ1: the flash a moved player casts on itself (triggered) where it lands. V: SV 9343. Look only.',
    icon=_ICON_VACUUM, school=School.ARCANE,
)

# --- AZ2 Frost Breath and AZ12 Brittle --------------------------------------------------------------------------------

frost_breath_bar_215222 = cast_bar(
    SPELL_FROST_BREATH_BAR, 'Frost Breath', ANSWER_BAR_MS, 'Azuregos draws a breath of frost.',
    f'{_W1}, AZ2: the 3 s bar 0.5 s after the landing, with the raid emote (group 3) and the Frost glow 215227; the '
    'registry Frontal (120 degrees, 30 yd, tank exempt, blue, tag 11) owns the raid\'s hit 215243. Not interruptible '
    '(s7 #8 A). Frost Breath 21099\'s SV 5940.',
    icon=_ICON_FROST_BREATH, visual=AZ_FROST_BREATH, school=School.FROST,
)

frost_breath_slow_215223 = _debuff(
    SPELL_FROST_BREATH_SLOW, 'Frost Breath', School.FROST, 'Frozen breath slows you. Lasts $d.',
    'Movement speed reduced by $s1%.',
    f'{_W1}, AZ2: -40% speed for 6 s (the stock 5 s stun is gone): the cone\'s rider on everyone it hits and the '
    'tank\'s with his own hit. Not dispellable. V: SV 90856 (state only: the frozen head state).',
    icon=_ICON_FROST_BREATH, duration_ms=BREATH_SLOW_MS, effects=[_slow(BREATH_SLOW_PCT)],
    visual=AZ_FROST_BREATH_ALT, no_immunities=False,
)

brittle_215224 = _debuff(
    SPELL_BRITTLE, 'Brittle', School.FROST,
    'Frost Breath deals double damage to you, up to 75% of your maximum health. Lasts $d.',
    'Frost Breath deals double damage, up to 75% of maximum health.',
    f'{_W1}, AZ12: 90 s on the tank Frost Breath hits (user 13 B, the design\'s 90 s; batch 2 A\'s 55 s is re-ruled): '
    'a Frost answer 60 s after the last one meets a tank who did not swap; Frost Breath deals double to a bearer, '
    'the doubled hit capped at 75% of maximum health (design batch 4 A; the script reads it: the tank\'s hit and the '
    'cone\'s). The bots swap at one stack (TauntSwapEntry, L27). Not dispellable, NO_IMMUNITIES (rule 25).',
    icon=_ICON_FROST_BREATH, duration_ms=BRITTLE_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
)

frost_breath_hit_215243 = resolve_copy(
    SPELL_FROST_BREATH_HIT, 'Frost Breath', School.FROST, 'Azuregos breathes frost.',
    f'{_W1}, AZ2: the 120 degree, 30 yd cone in front of him (registry Frontal, tank exempt, tag 11): 50% x Ascendant '
    'Magic, no Weakened, with the slow 215223. A copy of the resolve spell (Frost).',
    icon=_ICON_FROST_BREATH,
)

frost_breath_tank_215248 = _percent_hit(
    SPELL_FROST_BREATH_TANK, 'Frost Breath', School.FROST, 'Azuregos breathes frost on his foe.',
    f'{_W1}, AZ2 / AZ12: the tank\'s own hit as the cone lands, 50% of tank health x Ascendant Magic, doubled on a '
    'Brittle bearer, then the slow and Brittle; and the rest of the double on a Brittle player the cone caught. A '
    'Brittle double tops out at 75% of the target\'s maximum health, the cone\'s own hit included (design batch '
    '4 A).',
    icon=_ICON_FROST_BREATH,
)

# --- AZ3 Flame Nova ---------------------------------------------------------------------------------------------------

flame_nova_bar_215225 = cast_bar(
    SPELL_FLAME_NOVA_BAR, 'Flame Nova', ANSWER_BAR_MS, 'Azuregos burns with gathering flame.',
    f'{_W1}, AZ3: the 3 s bar, the raid emote (group 4) and the Fire glow 215228; the registry Circle (15 yd on him, '
    'red, tag 12) owns the hit 215246, over the fire disc (CDI 90874 at 3.1). Not interruptible. Fire Nova 8349\'s '
    'SV 14908.',
    icon=_ICON_FLAME_NOVA, visual=AZ_FLAME_NOVA, school=School.FIRE,
)

flame_nova_hit_215246 = resolve_copy(
    SPELL_FLAME_NOVA_HIT, 'Flame Nova', School.FIRE, 'Flame bursts from Azuregos.',
    f'{_W1}, AZ3: everyone within 15 yd of him (registry Circle, tag 12): 50% x Ascendant Magic, the tank row on the '
    'tank, no Weakened. A copy of the resolve spell (Fire).',
    icon=_ICON_FLAME_NOVA,
)

# --- AZ4 Arcane Implosion ---------------------------------------------------------------------------------------------

implosion_bar_215226 = cast_bar(
    SPELL_IMPLOSION_BAR, 'Arcane Implosion', ANSWER_BAR_MS, 'Azuregos pulls the arcane inward.',
    f'{_W1}, AZ4: the 3 s bar, the raid emote (group 5) and the Arcane glow 215229; the registry Donut (safe within '
    '10 yd, hit to 50 yd, purple on the 0.20 step, tag 13) owns the hit 215247; the arcane disc (CDI 90871 at 2.1) '
    'marks the safe center. Not interruptible (s7 #8 A: its school does not matter, the bar is cast with a trigger '
    'flag). V: SV 90853 (the violet nova, s7 #23 A).',
    icon=_ICON_IMPLOSION, visual=AZ_IMPLOSION, school=School.ARCANE,
)

implosion_hit_215247 = resolve_copy(
    SPELL_IMPLOSION_HIT, 'Arcane Implosion', School.ARCANE, 'The arcane collapses toward Azuregos.',
    f'{_W1}, AZ4: everyone from 10 to 50 yd of him (registry Donut, tag 13): 50% x Ascendant Magic, the tank row on '
    'the tank, no Weakened. A copy of the resolve spell (Arcane).',
    icon=_ICON_IMPLOSION,
)

# --- the attunements --------------------------------------------------------------------------------------------------

glow_frost_215227 = _own_aura(
    SPELL_GLOW_FROST, 'Frost Attunement', 'Attuned to Frost: Chill follows.',
    f'{_W1}: the Frost attunement from the Frost Breath bar to the next Vacuum. V: Glowy Blue SV 6589 (s7 #24 A).',
    icon=_ICON_FROST_BREATH, visual=AZ_GLOW_FROST, school=School.FROST,
)

glow_fire_215228 = _own_aura(
    SPELL_GLOW_FIRE, 'Fire Attunement', 'Attuned to Fire: Living Bombs follow.',
    f'{_W1}: the Fire attunement from the Flame Nova bar to the next Vacuum. V: SV 90851 (minted).',
    icon=_ICON_FLAME_NOVA, visual=AZ_GLOW_FIRE, school=School.FIRE,
)

glow_arcane_215229 = _own_aura(
    SPELL_GLOW_ARCANE, 'Arcane Attunement', 'Attuned to the Arcane: Arcane Blasts follow.',
    f'{_W1}: the Arcane attunement from the Implosion bar to the next Vacuum. V: SV 90852 (minted, the violet nova).',
    icon=_ICON_IMPLOSION, visual=AZ_GLOW_ARCANE,
)

# --- AZ5 Manastorm and AZ6 Stolen Mana --------------------------------------------------------------------------------

manastorm_look_215230 = spell(
    id=SPELL_MANASTORM_LOOK, name='Manastorm', school=School.FROST, attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=STORM_LIFE_MS,
    effects=[Effect(type=EffectType.PERSISTENT_AREA_AURA, base_points=0, implicit_target_a=_TARGET_DEST_CASTER,
                    implicit_target_b=_TARGET_DEST_DYNOBJ_ALLY, apply_aura=AuraType.DUMMY, radius_yards=STORM_RADIUS)],
    spell_icon_id=_ICON_MANASTORM,
    notes=f'{_W1}, AZ5: visual only, the storm\'s ground at the Manastorm stalker 301305 (TARGET_DEST_CASTER / '
          'TARGET_DEST_DYNOBJ_ALLY, the Baron Rivendare rot shape: its DUMMY aura reaches nobody), cast as its 2 s '
          'marker ends, 20 s at 8 yd. Manastorm 21097\'s SV 10386 draws its ground only on an effect-27 dynamic '
          'object (VR flag 2: WRONG as a registry Zone). The registry\'s persistent teal circle (215231) owns the '
          'ticks.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=AZ_MANASTORM, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

manastorm_tick_215231 = resolve_copy(
    SPELL_MANASTORM_TICK, 'Manastorm', School.FROST, 'The storm tears at your mana.',
    f'{_W1}, AZ5: 10 and 22 s after each Vacuum, 1 per 10 players, a storm on a random fighting player\'s spot (any '
    'player, s7 #27 A; a storm still live after the next landing is pushed to 18 yd from his center, off the landing '
    'ring and the Implosion\'s safe center: design batch 6 A): a 2 s marker, then 20 s at 8 yd: 10% a second x '
    'Ascendant Magic, the tank row on the tank, no Weakened (a lingering patch), and 4% of maximum mana (the zone\'s '
    'OnHit), over the frost disc (CDI 90831 at 1.67). Nobody soaks it (ruling 16). A copy of the resolve spell '
    '(Frost).',
    icon=_ICON_MANASTORM,
)

stolen_mana_215232 = _own_aura(
    SPELL_STOLEN_MANA, 'Stolen Mana', 'Stolen mana. At 4 a player he unleashes it.',
    f'{_W1}, AZ6: the meter, one stack per Stolen Mana (the script sets it each second, rule 23; the shown count caps '
    'at 255): each live storm feeds 1 per 3 s (design batch 3 B, was 1 per 4 s), each fighting player inside a storm '
    '1 a second; at 4 per player (80 at 20, user 12 B: two Backlashes in a clean 270 s kill) Backlash. Not '
    'purgeable (rule 25).',
    icon=AZ_ICON_MANA_SIPHON, stacks=STACK_LIMIT,
)

# --- AZ7 Backlash and Reflection --------------------------------------------------------------------------------------

backlash_bar_215233 = cast_bar(
    SPELL_BACKLASH_BAR, 'Backlash', BACKLASH_BAR_MS, 'Azuregos unleashes the mana he has stolen.',
    f'{_W1}, AZ7: the 3 s bar with the raid emote (group 6) when the meter fills; never into a Vacuum, never inside '
    'an Arcane Blast window, and never so late that Reflection reaches the next one (design batch 5 A). Not '
    'interruptible. Arcane Explosion\'s SV 8808 (the rune build-up and the wave).',
    icon=_ICON_VACUUM, visual=AZ_BACKLASH, school=School.ARCANE,
)

backlash_hit_215234 = _percent_hit(
    SPELL_BACKLASH_HIT, 'Backlash', School.ARCANE, 'The stolen mana bursts out.',
    f'{_W1}, AZ7: 30% x Ascendant Magic to everyone fighting him (the threat list, rule 27), the tank row on the tank, '
    'no Weakened (group damage); then Reflection 215235 for 10 s and the meter empties.',
    icon=_ICON_VACUUM,
)

reflection_215235 = _own_aura(
    SPELL_REFLECTION, 'Reflection', 'Reflects all spells.',
    f'{_W1}, AZ7: after Backlash, 10 s: reflects every spell cast at him (SPELL_AURA_REFLECT_SPELLS 100%, stock '
    '22067\'s effect). A copy with no dispel type (s7 #25 A: Purge and Spellsteal cannot take it). The bots hold magic '
    'damage while he has it (HoldEntry::Damage). Never up during an Arcane Blast window, so no kick is reflected '
    '(design batch 5 A). Its stock SV 6379.',
    icon=_ICON_REFLECTION, duration_ms=REFLECTION_MS, visual=AZ_REFLECTION,
    effect=Effect(type=EffectType.APPLY_AURA, apply_aura=_AURA_REFLECT_SPELLS, base_points=99, die_sides=1,
                  implicit_target_a=TARGET_UNIT_CASTER),
)

# --- AZ8 Chill --------------------------------------------------------------------------------------------------------

chill_215236 = _debuff(
    SPELL_CHILL, 'Chill', School.FROST, 'A deepening chill. If it is not removed, you freeze.',
    'Movement slowed, more each second. Freezes when it ends.',
    f'{_W1}, AZ8: Frost attunement, 8 s after the answer lands, 1 per 5 players, the tanks too (ruling 25): Magic, '
    '10 s, a slow growing each second (10% +3% a second to 40%: spell_azuregos_chill on effect 2\'s 1 s tick). '
    'Undispelled at 10 s: the freeze 215237. The expected dispel (the descriptor, urgent with 4 s left). Stock Chill '
    '21098\'s SV 5939.',
    icon=_ICON_CHILL, duration_ms=CHILL_MS, visual=AZ_CHILL, dispel=_DISPEL_MAGIC, no_immunities=False,
    effects=[_slow(CHILL_SLOW_START_PCT),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DUMMY, base_points=0,
                    amplitude=CHILL_TICK_MS, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
)
scripted_by(chill_215236, _CHILL_SCRIPT)

chill_freeze_215237 = _percent_hit(
    SPELL_CHILL_FREEZE, 'Chill', School.FROST, 'Frozen solid.',
    f'{_W1}, AZ8: Chill ran out undispelled: frozen 2 s and 25% x Ascendant Magic (the tank row on a tank). Not '
    'dispellable. The stock Aura of Frost\'s SV 6778.',
    icon=_ICON_CHILL, visual=AZ_FREEZE,
    extra_effects=(_stun(_TARGET_UNIT_TARGET_ENEMY),), duration_ms=CHILL_FREEZE_MS,
)

# --- AZ9 Living Bomb --------------------------------------------------------------------------------------------------

bomb_fuse_215238 = _debuff(
    SPELL_BOMB_FUSE, 'Living Bomb', School.FIRE, 'You are a living bomb. Run away from your allies!',
    'Explodes when it ends, burning nearby allies.',
    f'{_W1}, AZ9: Fire attunement, 8 and 18 s after the answer lands, 1 per 10 players, never the current tank '
    '(ruling 25): the 6 s fuse (look and timer; the registry RunOut, 10 yd, tag 15, deals the burst). Not '
    'dispellable, NO_IMMUNITIES. Living Bomb 20475\'s SV 11840.',
    icon=_ICON_BOMB, duration_ms=BOMB_FUSE_MS, visual=AZ_BOMB_FUSE,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
)

bomb_burst_215239 = resolve_copy(
    SPELL_BOMB_BURST, 'Living Bomb', School.FIRE, 'A living bomb bursts beside you.',
    f'{_W1}, AZ9: everyone else within 10 yd of the carrier at the fuse\'s end (registry RunOut, tag 15): 40% x '
    'Ascendant Magic, the tank row on the tank, and Weakened (rule 21: Weakened on the bystanders only). A copy of '
    'the resolve spell (Fire). The burst\'s SV 5679.',
    icon=_ICON_BOMB, visual=AZ_BOMB_BURST,
)

bomb_carrier_215249 = _percent_hit(
    SPELL_BOMB_CARRIER, 'Living Bomb', School.FIRE, 'The living bomb bursts.',
    f'{_W1}, AZ9: the carrier\'s own 25% x Ascendant Magic at the burst, no Weakened. SV 5679.',
    icon=_ICON_BOMB, visual=AZ_BOMB_BURST,
)

# --- AZ10 Arcane Blast and Arcane Charge ------------------------------------------------------------------------------

arcane_blast_215240 = _percent_hit(
    SPELL_ARCANE_BLAST, 'Arcane Blast', School.ARCANE, 'Blasts the target with arcane energy.',
    f'{_W1}, AZ10: Arcane attunement, from the answer\'s landing to the next Vacuum: 2 s casts on the current tank, '
    '40% of tank health x (1 + 0.25 an Arcane Charge + 0.05 a Vacuum: s7 #27 A, they add). His only kickable cast '
    '(InterruptFlags 8, PreventionType 1, Arcane); every cast uses TRIGGERED_IGNORE_GCD, so the Arcane lockout of a '
    'kick never holds him (s7 #8 A): the next starts 1 s after a stop. The interrupt list (priority 3, a 3 s '
    'cadence). Stock Arcane Blast 16067\'s SV 268.',
    icon=_ICON_BLAST, visual=AZ_BLAST, cast_ms=BLAST_CAST_MS, kickable=True,
)

arcane_charge_215241 = _own_aura(
    SPELL_ARCANE_CHARGE, 'Arcane Charge', 'Arcane Blast deals 25% more damage a charge.',
    f'{_W1}, AZ10: one stack per Arcane Blast that lands, refreshed to 60 s by each; all fall off 60 s after the last '
    '(ruling 19). The script reads its count (rule 23). Not purgeable.',
    icon=_ICON_CHARGE, duration_ms=CHARGE_MS, stacks=STACK_LIMIT,
)

# --- AZ11 Ascendant Magic ---------------------------------------------------------------------------------------------

ascendant_magic_215242 = _own_aura(
    SPELL_ASCENDANT_MAGIC, 'Ascendant Magic', 'Damage done increased by $s1%.',
    f'{_W1}, AZ11: one stack per Vacuum for the rest of the fight, no cap (ruling 23): +5% damage done a stack (his '
    'melee and Cleave through the aura; his custom hits ignore caster modifiers, so the script multiplies their '
    'percents by the same factor). Not purgeable. Arcane Power\'s icon.',
    icon=_ICON_ASCENDANT, stacks=STACK_LIMIT,
    effect=Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE,
                  base_points=ASCENDANT_PCT - 1, die_sides=1, misc_value=_SCHOOL_MASK_ALL,
                  implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_DONE_EXCLUDED),
)

# --- AZ13 Mark of Frost -----------------------------------------------------------------------------------------------

mark_of_frost_215244 = lockout_mark(
    SPELL_MARK_OF_FROST, 'Mark of Frost', 'Marked by Azuregos.',
    'Coming within 50 yards of Azuregos while he fights freezes you.',
    f'{_W1}, AZ13 (rulings 6, 21, 22): the graveyard lockout, put on at release by the world boss frame (never at '
    'death; a battle resurrection escapes), 15 min, death persistent; cleared when his fight ends (s7 #4 A). A copy of '
    'the stock 23182 (left untouched, RB-6). No visual (the stock has none).',
    icon=_ICON_MARK_OF_FROST, school=School.FROST,
)

aura_of_frost_215245 = _debuff(
    SPELL_AURA_OF_FROST, 'Aura of Frost', School.FROST, 'Frozen by Azuregos.', 'Frozen.',
    f'{_W1}, AZ13 (ruling 21): a marked player within 50 yd of him while he fights is frozen 30 s (the stock 90 s '
    'shortened), and the mark comes off (the frame\'s 1 s scan). Stun, no mechanic (no trinket breaks it), not '
    'dispellable, NO_IMMUNITIES. A copy of the stock 23186 (left untouched). Its SV 6778.',
    icon=_ICON_AURA_OF_FROST, duration_ms=AURA_OF_FROST_MS, visual=AZ_MARK_OF_FROST, effects=[_stun()],
)
