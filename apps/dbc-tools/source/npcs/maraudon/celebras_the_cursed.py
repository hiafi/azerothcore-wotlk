"""
Maraudon build D5, Celebras the Cursed (12225), "The Keeper Within"
(.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.5 D5, s3.6; build spec docs/dungeons/maraudon-rework.md
"Celebras the Cursed", S:870-1068). WP-D5 owns this file: its spells sit in 222550-222619, its creatures in
302060-302069 (modules/mod-dungeon-bosses src/Maraudon/MaraudonRework.h; CelebrasLogic.h names the same ids; the texts,
the guards' spawn rows and the stock SmartAI rows are the core SQL rev rev_celebras_maraudon.sql).

- 12225 Celebras the Cursed: WP-S0's binding (boss_binding: the boss script, SmartAI off, the s3.6 normal
  HealthModifier, immunity 1972, INSTANCE_BIND with both assist flags, detection 12): paladin 46 base 1,535 x 162.867 =
  250,001; the stock DamageModifier, level, rank and faction stay. His heroic 630,000 is WP-H's.
- 13743 Corrupt Force of Nature: the treants (the three stock guards 55107-55109 are the first wave; the rest rise
  from the lake). npc_corrupt_force_rework, SmartAI off (it had none), level 46 (stock 42-46), HealthModifier 1.2507
  (warrior 46 base 1,919: 2,401; the script sets 2,400 exactly, heroic 7,000 until WP-H's heroic template carries it).
- 302060 Spirit of Celebras: friendly (faction 35), healable, never attacks or is attacked by the group
  (npc_spirit_of_celebras_rework); the script sets its health (6,000 a channel; heroic one 46,000 pool). Celebras the
  Redeemed's model (CDI 13715, already translucent), no regen, no XP. No heroic template.
- 302061 Shade of the Curse: heroic only, level 60, 9,000 (the script sets it), no melee
  (npc_shade_of_the_curse_rework); Celebras's own model at 0.8 with Shadowform's tint. Stun, silence and kick land
  (CreatureImmunitiesId 0). No heroic template (it is summoned on heroic maps only, the RFD hard-mode unit precedent).

Celebras the Redeemed 13716 is the instance's summon at his DONE (his stock SmartAI row 4 is inert once he is C++).

Spells. The hits are dungeon copies of the mod-boss-mechanics resolve spell (the registry's percent of the reference
row; his scripted hits scaled by Cursed Vigor in the script, as the copies ignore caster modifiers); the roots' ticks
are the kit's generic percent spell (spell_dungeon_refflat_periodic: hundredths, heroic in EffectMiscValueB):

  222550  Wrath                 the 2 s kickable bar on his victim (V WRATH 94174), every 3 s
  222551  Wrath                 the landed hit, 10% (heroic 18%) x Vigor, Nature
  222552  Twisted Tranquility   his 6 s kickable channel at the spirit (V BEAM 94173)
  222553  Twisted Tranquility   a pulse on everyone, 8% (heroic 15%), Nature
  222554  Twisted Tranquility   the pulse's 50% slow, 3 s
  222555  Twisted Tranquility   the heroic Shade's 6 s kickable channel at the spirit
  222556  Entangling Roots      the 1.5 s bar (not kickable, Physical so a Wrath kick never locks it) (V ROOTS 94175)
  222557  Entangling Roots      the 6 s root, Magic, 2% (heroic 5%) every 2 s
  222558  Curse of Theradras    4% (heroic 6%) x Vigor on everyone every 5 s, Shadow
  222559  Spirit Torn           a torn spirit 20% / the keeper lost 40%, Shadow
  222560  Lucid                 5 s, 30% more damage taken (V CALM 94012; no kneel, s10 #25 A)
  222561  Burn the Curse        the look as 8% comes off him (SV 5101)
  222562  Cursed Vigor          10% more damage done a stack, cap 5 (normal)
  222563  Cursed Vigor          the same, no design cap (heroic, the keeper lost; the script holds a ceiling of 60)
  222564  Tranquility           the spirit's 10 s channel (SV 11144)
  222565  Tranquility           its 3% heal on a player within 8 yd, every second
  222566  Spirit of Celebras    the spirit's green glow (SV 5101)
  222567  Shade of the Curse    the Shade's Shadowform tint (SV 3619)
  222568  Step Out              the spirit leaving his body (SV 3619)
  222569  Rise                  a treant rising from the lake (V RISE 94117)
  222570-222619 spare.

Visual ids are the VISUALS-REPORT picks (VR "Per-boss id constants" CELEBRAS; CelebrasLogic.h Look): WP-V moves them
into ._visuals at INT (a Shared-file request in D5's report).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR1_NO_THREAT, ATTR2_IGNORE_LINE_OF_SIGHT, TARGET_UNIT_TARGET_ENEMY, standing_in_it
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    BOSS_FLAGS_EXTRA,
    FLAGS_EXTRA_INSTANCE_BIND,
    FLAGS_EXTRA_NO_XP,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_HUMANOID,
    add_binding,
    aura_text,
    boss_binding,
    boss_emote,
    cast_bar,
    kit_creature,
    kit_raw,
    resolve_copy,
    say,
    self_visual,
    yell,
)

CELEBRAS = 12225
CORRUPT_FORCE = 13743
SPIRIT = 302060
SHADE = 302061
TREANT_SCRIPT = 'npc_corrupt_force_rework'
SPIRIT_SCRIPT = 'npc_spirit_of_celebras_rework'
SHADE_SCRIPT = 'npc_shade_of_the_curse_rework'

celebras_the_cursed_12225 = creature_template_columns(CELEBRAS, **boss_binding(CELEBRAS))

_D5 = 'Maraudon build WP-D5 (Celebras the Cursed)'

# --- ids (CelebrasLogic.h CelebrasSpells: kSpellSlice.first + n; lib/test_mara_celebras.py pins both) ----------------

SPELL_WRATH_BAR = 222550
SPELL_WRATH_HIT = 222551
SPELL_TWISTED = 222552
SPELL_TWISTED_HIT = 222553
SPELL_TWISTED_SLOW = 222554
SPELL_SHADE_TWISTED = 222555
SPELL_ROOTS_BAR = 222556
SPELL_ROOTS = 222557
SPELL_CURSE_HIT = 222558
SPELL_TORN_HIT = 222559
SPELL_LUCID = 222560
SPELL_BURN = 222561
SPELL_VIGOR = 222562
SPELL_VIGOR_H = 222563
SPELL_TRANQUILITY = 222564
SPELL_TRANQUILITY_HEAL = 222565
SPELL_SPIRIT_LOOK = 222566
SPELL_SHADE_LOOK = 222567
SPELL_STEP_OUT = 222568
SPELL_RISE = 222569
SPELLS_USED = 20

# --- numbers (CelebrasLogic.h Tune; lib/test_mara_celebras.py pins each against the header) ---------------------------

WRATH_CAST_MS = 2000                # Tune::kWrathCastMs
ROOTS_CAST_MS = 1500                # Tune::kRootsCastMs
ROOTS_MS = 6000                     # Tune::kRootsMs
ROOTS_TICK_MS = 2000                # Tune::kRootsTickMs
ROOTS_HUNDREDTHS = 200              # Tune::kRootsHundredthsPerTick normal (2%)
ROOTS_HUNDREDTHS_HEROIC = 500       # Tune::kRootsHundredthsPerTick heroic (5%)
TWISTED_MS = 6000                   # Tune::kTwistedMs
TWISTED_SLOW_PCT = 50               # Tune::kTwistedSlowPct
TWISTED_SLOW_MS = 3000              # Tune::kTwistedSlowMs
SPIRIT_CHANNEL_MS = 10000           # Tune::kSpiritChannelMs
HEAL_PCT = 3                        # Tune::kHealPct
LUCID_MS = 5000                     # Tune::kLucidMs
LUCID_TAKEN_PCT = 30                # Tune::kLucidTakenPct
VIGOR_PCT = 10                      # Tune::kVigorPctPerStack
VIGOR_CAP = 5                       # Tune::kVigorCap
STACK_LIMIT = 255                   # CumulativeAura: the client's counter (the script holds the heroic ceiling)
SCHOOL_MASK_ALL = 127
TREANT_LEVEL = 46
TREANT_HEALTH_MODIFIER = 1.2507     # warrior 46 base 1,919 x 1.2507 = 2,401 (the script sets 2,400)
SPIRIT_LEVEL = 46
SHADE_LEVEL = 60
SHADE_HEALTH_MODIFIER = 3.6855      # paladin 60 base 2,442 x 3.6855 = 9,000 (the script sets it)
SHADE_SCALE = 0.8
FACTION_FRIENDLY = 35
FACTION_CELEBRAS = 90               # his stock faction (SELECT 2026-12-17)

# The VISUALS-REPORT picks (CelebrasLogic.h Look).
SV_BEAM = 94173                     # V: the twisted beam (ChannelKit, CHAIN 173)
SV_WRATH = 94174                    # V: SV 3860 copy, anim 32
SV_ROOTS = 94175                    # V: SV 38 copy, anim 32
SV_CALM = 94012                     # shipped State ~6 yd (no kneel: s10 #25 A; 68442 is wrong for this model)
SV_SPIRIT = 5101                    # GreenGhost_state
SV_SHADOW = 3619                    # Shadowform
SV_RISE = 94117                     # shipped geyser
SV_TRANQUILITY = 11144              # Tranquility Visual (~9 yd; VR: never SV 1283, the stock 30 yd storm)
CDI_SPIRIT = 13715                  # Celebras the Redeemed (already alpha 128)
CDI_CELEBRAS = 12350                # his own model (the Shade, smaller)

# Stock icons (Spell.dbc SpellIconID of the named spell; read from the stock DBC 2026-12-17).
_ICON_WRATH = 263                   # Wrath 5176 / 21807
_ICON_TRANQUILITY = 100             # Tranquility 740, Twisted Tranquility 21793
_ICON_ROOTS = 20                    # Entangling Roots 339 / 12747
_ICON_CURSE = 543                   # Curse of Weakness 1108
_ICON_SPIRIT = 143                  # Ghost Visual 9617
_ICON_BURN = 87                     # Spirit Burst 24050
_ICON_FRENZY = 95                   # Frenzy 8269
_ICON_SHADOW = 1552                 # Shadowform 15473
_ICON_TREANT = 111                  # Corrupt Forces of Nature 21968

_ATTR1_IS_CHANNELED = 0x00000004
_INTERRUPT_FLAGS_STANDARD = 15      # movement, pushback, interrupt, auto-attack: a kickable cast
_CHANNEL_INTERRUPT_KICK = 0x08      # CHANNEL_INTERRUPT_FLAG_INTERRUPT: a kick stops the channel
_PREVENTION_SILENCE = 1
_DISPEL_MAGIC = 1
_DEFENSE_MAGIC = 1
_MECHANIC_ROOT = 7
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # leaving Maraudon drops it

_FIXED_PCT = f'{_D5}: a flat percent of a stat, not a damage or heal value'
_SCRIPT_REFFLAT = (f'{_D5}: a percent of the reference row (hundredths in the value, heroic in EffectMiscValueB) '
                   'through spell_dungeon_refflat_periodic (DungeonKit::RefFlatOn)')

# --- texts (rule 99: yells type 14, boss emotes type 41; hand SQL in rev_celebras_maraudon.sql, rendered by
# _common.creature_text_sql; boss_celebras_the_cursed_rework.cpp CelebrasTexts / SpiritTexts name the groups) ---------

TEXT_COMMENT = 'Celebras the Cursed (Maraudon build D5)'
TEXTS = [
    yell(0, 'The grove is mine. He is mine.'),
    boss_emote(1, '%s turns on his own spirit. Interrupt him!'),
    say(2, 'I... I see you. Strike now, while I hold it back.'),
    yell(3, 'There. He is quiet again.'),
    boss_emote(4, "%s's spirit gutters out. The curse has him."),
]
SPIRIT_TEXT_COMMENT = 'Spirit of Celebras (Maraudon build D5)'
SPIRIT_TEXTS = [
    say(0, 'I am still here. Hold them off me!'),
]

# --- the treants (13743) ----------------------------------------------------------------------------------------------

corrupt_force_13743 = creature_template_columns(CORRUPT_FORCE, **add_binding(
    CORRUPT_FORCE, TREANT_SCRIPT, minlevel=TREANT_LEVEL, maxlevel=TREANT_LEVEL,
    HealthModifier=TREANT_HEALTH_MODIFIER))

# --- the Spirit of Celebras (302060) ----------------------------------------------------------------------------------

spirit_302060 = creature_template(
    SPIRIT, 'Spirit of Celebras',
    **kit_creature(faction=FACTION_FRIENDLY, type=TYPE_HUMANOID, minlevel=SPIRIT_LEVEL, maxlevel=SPIRIT_LEVEL,
                   unit_class=2, rank=0, unit_flags=0, DamageModifier=0.0, HealthModifier=1.0, RegenHealth=0,
                   detection_range=0.0, lootid=0, pickpocketloot=0, skinloot=0, mingold=0, maxgold=0,
                   flags_extra=FLAGS_EXTRA_NO_XP, ScriptName=SPIRIT_SCRIPT),
)
creature_model(SPIRIT, display_id=CDI_SPIRIT)

# --- the Shade of the Curse (302061, heroic) --------------------------------------------------------------------------

_SHADE_FLAGS_EXTRA = (BOSS_FLAGS_EXTRA & ~FLAGS_EXTRA_INSTANCE_BIND) | FLAGS_EXTRA_NO_XP

shade_302061 = creature_template(
    SHADE, 'Shade of the Curse',
    **kit_creature(faction=FACTION_CELEBRAS, type=TYPE_HUMANOID, minlevel=SHADE_LEVEL, maxlevel=SHADE_LEVEL,
                   unit_class=2, rank=0, unit_flags=0, DamageModifier=0.0, HealthModifier=SHADE_HEALTH_MODIFIER,
                   detection_range=0.0, lootid=0, pickpocketloot=0, skinloot=0, mingold=0, maxgold=0,
                   CreatureImmunitiesId=0, flags_extra=_SHADE_FLAGS_EXTRA, ScriptName=SHADE_SCRIPT),
)
creature_model(SHADE, display_id=CDI_CELEBRAS, scale=SHADE_SCALE)


# --- helpers ----------------------------------------------------------------------------------------------------------

def _channel(spell_id: int, desc: str, aura_desc: str, notes: str):
    """A Twisted Tranquility channel at the spirit (his or the Shade's): 6 s, a DUMMY aura on the spirit (the beam);
    kickable (ChannelInterruptFlags interrupt, PreventionType silence); the pulses are the script's (the registry's
    hits and the bite on the spirit). Ignores LoS; 100 yd."""
    return spell(
        id=spell_id, name='Twisted Tranquility', school=School.NATURE, dispel=0, mechanic=0, cast_time_ms=0,
        cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=TWISTED_MS,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=_ICON_TRANQUILITY, notes=notes,
        raw_overrides=kit_raw(desc, aura_desc, CastingTimeIndex=1, InterruptFlags=0,
                              ChannelInterruptFlags=_CHANNEL_INTERRUPT_KICK, PreventionType=_PREVENTION_SILENCE,
                              SpellVisualID_1=SV_BEAM, AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT,
                              AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT),
    )


def _vigor(spell_id: int, stacks: int, notes: str):
    """Cursed Vigor on him for the fight, one stack a failure: +10% damage done a stack (his melee; his scripted hits
    take the same factor in the script). Not dispellable; removed on his reset, evade or death."""
    return spell(
        id=spell_id, name='Cursed Vigor', school=School.SHADOW, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, base_points=VIGOR_PCT,
                        die_sides=0, misc_value=SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_CASTER,
                        potency_excluded=_FIXED_PCT)],
        spell_icon_id=_ICON_FRENZY, notes=notes,
        raw_overrides=kit_raw('Damage done increased.', aura_text('The curse feeds on the lost spirit. Hits harder.'),
                              instant=True, CumulativeAura=stacks, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _look(spell_id: int, name: str, visual: int, icon: int, notes: str):
    """A lasting look on a unit for its life (a DUMMY aura carrying a state visual)."""
    return spell(
        id=spell_id, name=name, school=School.NATURE, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


# --- Wrath ------------------------------------------------------------------------------------------------------------

wrath_bar_222550 = spell(
    id=SPELL_WRATH_BAR, name='Wrath', school=School.NATURE, dispel=0, mechanic=0, cast_time_ms=WRATH_CAST_MS,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=40.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_WRATH,
    notes=f'{_D5}: Wrath, a 2 s bar on his victim (the tank) every 3 s from 2 s, between his other casts; the landed '
          'bar is the registry hit 222551. Kickable (InterruptFlags standard, PreventionType silence): the spare '
          'interrupt (kick order 1, below both Twisted Tranquility channels). V WRATH 94174 (SV 3860 copy).',
    raw_overrides=kit_raw('Hurls a bolt of nature at an enemy.', InterruptFlags=_INTERRUPT_FLAGS_STANDARD,
                          PreventionType=_PREVENTION_SILENCE, SpellVisualID_1=SV_WRATH, AttributesEx=ATTR1_NO_THREAT),
)

wrath_hit_222551 = resolve_copy(
    SPELL_WRATH_HIT, 'Wrath', School.NATURE, 'A bolt of nature.',
    f'{_D5}: the landed Wrath on its target, 10% (heroic 18%) of the reference row (the tank row on the tank) times '
    'Cursed Vigor (1 + 10% a stack, by the script). Resolve copy (Nature).',
    icon=_ICON_WRATH,
)

# --- Twisted Tranquility ----------------------------------------------------------------------------------------------

twisted_222552 = _channel(
    SPELL_TWISTED, 'Turns the Tranquility of his own spirit against his enemies.',
    aura_text('Celebras drains the spirit.'),
    f'{_D5}: 4 s into each spirit\'s channel he channels at it 6 s (boss emote line 1); every 2 s (the third with the '
    'channel\'s end): 8% (heroic 15%) of the reference row times Cursed Vigor on every fight player (222553), the '
    '50% slow (222554) and 1,500 (heroic 4,000) off the spirit. A kick, stun or silence ends it (kick order 3). Cast '
    'triggered (TRIGGERED_IGNORE_GCD) so a Wrath kick\'s lockout never refuses it; still kickable. V BEAM 94173.',
)

twisted_hit_222553 = resolve_copy(
    SPELL_TWISTED_HIT, 'Twisted Tranquility', School.NATURE, 'The twisted spirit lashes out.',
    f'{_D5}: a Twisted Tranquility pulse on every fight player: 8% (heroic 15%) of the reference row, the tank row on '
    'the tank; his pulses times Cursed Vigor, the Shade\'s not. Resolve copy (Nature).',
    icon=_ICON_TRANQUILITY,
)

twisted_slow_222554 = standing_in_it(
    SPELL_TWISTED_SLOW,
    f'{_D5}: the Twisted Tranquility pulse\'s rider: 50% slower for 3 s (one pulse to the next and a second). The '
    'registry casts it with every pulse hit.',
    name='Twisted Tranquility', slow_pct=TWISTED_SLOW_PCT, duration_ms=TWISTED_SLOW_MS,
    desc='Slowed by the twisted spirit. Lasts $d.', aura_desc='Slowed by the twisted spirit.',
    icon=_ICON_TRANQUILITY,
)

shade_twisted_222555 = _channel(
    SPELL_SHADE_TWISTED, 'The Shade turns the spirit\'s Tranquility against its enemies.',
    aura_text('The Shade drains the spirit.'),
    f'{_D5}: heroic. The Shade of the Curse\'s own 6 s channel at the spirit, started as he starts his; the same '
    'pulses (15% on everyone, the slow, 4,000 off the spirit), not scaled by Cursed Vigor. Kick, stun or silence '
    'the Shade (kick order 2), or kill it (9,000). V BEAM 94173.',
)

# --- Entangling Roots -------------------------------------------------------------------------------------------------

roots_bar_222556 = cast_bar(
    SPELL_ROOTS_BAR, 'Entangling Roots', ROOTS_CAST_MS, 'Calls roots from the lake bed.',
    f'{_D5}: as each wave of treants rises, a 1.5 s bar at a random player (the tank included), never one already '
    'rooted; its landing roots them (222557). Not interruptible; Physical so a Wrath kick\'s Nature lockout never '
    'holds it. V ROOTS 94175 (SV 38 copy).',
    icon=_ICON_ROOTS, visual=SV_ROOTS,
)

roots_222557 = spell(
    id=SPELL_ROOTS, name='Entangling Roots', school=School.NATURE, dispel=_DISPEL_MAGIC, mechanic=_MECHANIC_ROOT,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=ROOTS_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_points=ROOTS_HUNDREDTHS,
                    die_sides=0, amplitude=ROOTS_TICK_MS, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_SCRIPT_REFFLAT),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_ROOT, mechanic=_MECHANIC_ROOT,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_ROOTS,
    notes=f'{_D5}: the roots bar\'s landing: rooted 6 s, 2% (heroic 5%: EffectMiscValueB) of the reference row every 2 '
          's through spell_dungeon_refflat_periodic (base point 200 = 2.00% in hundredths), the tank row on the tank. '
          'Magic: a dispel frees them (dispel priority 2). Ignores his modifiers. V ROOTS 94175. Leaving Maraudon '
          'drops it.',
    raw_overrides=kit_raw('Roots from the lake bed hold the target in place.',
                          aura_text('Rooted in place and taking Nature damage.'), CastingTimeIndex=1,
                          DefenseType=_DEFENSE_MAGIC, SpellVisualID_1=SV_ROOTS, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP, EffectMiscValueB_1=ROOTS_HUNDREDTHS_HEROIC),
)
scripted_by(roots_222557, 'spell_dungeon_refflat_periodic')

# --- Curse of Theradras, a torn spirit --------------------------------------------------------------------------------

curse_hit_222558 = resolve_copy(
    SPELL_CURSE_HIT, 'Curse of Theradras', School.SHADOW, 'The curse of Theradras gnaws at everyone.',
    f'{_D5}: every 5 s from 5 s, all fight: 4% (heroic 6%) of the reference row times Cursed Vigor on every fight '
    'player, the tank row on the tank. Unavoidable (the spirit\'s circle out-heals it). Resolve copy (Shadow).',
    icon=_ICON_CURSE,
)

torn_hit_222559 = resolve_copy(
    SPELL_TORN_HIT, 'Spirit Torn', School.SHADOW, 'The spirit of Celebras is torn apart.',
    f'{_D5}: the group failure as the spirit dies: normal (torn down) 20% of the reference row on every fight player '
    'and a Cursed Vigor stack; heroic (the pool at 0: the keeper lost) 40%, Vigor every 10 s from then and no more '
    'spirits. Resolve copy (Shadow).',
    icon=_ICON_SPIRIT,
)

# --- a finished channel: Lucid and the burn ---------------------------------------------------------------------------

lucid_222560 = spell(
    id=SPELL_LUCID, name='Lucid', school=School.NATURE, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=LUCID_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                    base_points=LUCID_TAKEN_PCT, die_sides=0, misc_value=SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_FIXED_PCT)],
    spell_icon_id=_ICON_TRANQUILITY,
    notes=f'{_D5}: a finished spirit channel leaves him Lucid 5 s (say line 2): 30% more damage taken; the script '
          'casts nothing and holds his melee meanwhile. Stands with V CALM 94012 (s10 #25 A: no kneel; 68442 has no '
          'anim on his model).',
    raw_overrides=kit_raw('Lucid for a moment. Takes more damage.', aura_text('Lucid. Taking more damage.'),
                          instant=True, SpellVisualID_1=SV_CALM, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

burn_222561 = self_visual(
    SPELL_BURN, 'Burn the Curse', SV_SPIRIT,
    f'{_D5}: the look as a finished channel burns 8% of his max health off him (the script, never the killing blow). '
    'SV 5101. Look only.',
    icon=_ICON_BURN, school=School.NATURE,
)

# --- Cursed Vigor -----------------------------------------------------------------------------------------------------

vigor_222562 = _vigor(
    SPELL_VIGOR, VIGOR_CAP,
    f'{_D5}: normal. A torn spirit gives him a stack: +10% damage done a stack (his melee here; Wrath, the Curse and '
    'his Twisted Tranquility pulses take the same factor in the script), cap 5 (CumulativeAura 5).',
)

vigor_heroic_222563 = _vigor(
    SPELL_VIGOR_H, STACK_LIMIT,
    f'{_D5}: heroic. The keeper lost: a stack at once and one every 10 s, no design cap (the enrage; the script '
    'holds a technical ceiling of 60 and logs it, RB-121). CumulativeAura 255.',
)

# --- the spirit -------------------------------------------------------------------------------------------------------

tranquility_222564 = spell(
    id=SPELL_TRANQUILITY, name='Tranquility', school=School.NATURE, dispel=0, mechanic=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=SPIRIT_CHANNEL_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_TRANQUILITY,
    notes=f'{_D5}: the spirit\'s 10 s channel where it stands (say line 0 of 302060); the heal ticks are 222565, cast '
          'by the spirit on the script\'s clock. Not interruptible. SV 11144 (~9 yd; VR: never SV 1283, the stock 30 '
          'yd storm).',
    raw_overrides=kit_raw('Channels Tranquility.', 'Channeling Tranquility.', CastingTimeIndex=1, InterruptFlags=0,
                          AuraInterruptFlags=0, ChannelInterruptFlags=0, PreventionType=0,
                          SpellVisualID_1=SV_TRANQUILITY, AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

tranquility_heal_222565 = spell(
    id=SPELL_TRANQUILITY_HEAL, name='Tranquility', school=School.NATURE, dispel=0, mechanic=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL_PCT, base_points=HEAL_PCT, die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_FIXED_PCT)],
    spell_icon_id=_ICON_TRANQUILITY,
    notes=f'{_D5}: the spirit\'s heal, every second of its channel, on each fight player within 8 yd of it: 3% of '
          'their max health (the healer\'s circle; a healer-only Stack for the bots, s10 #26 A).',
    raw_overrides=kit_raw('Heals a nearby ally.', instant=True, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

spirit_look_222566 = _look(
    SPELL_SPIRIT_LOOK, 'Spirit of Celebras', SV_SPIRIT, _ICON_SPIRIT,
    f'{_D5}: the spirit\'s green glow for its life (SV 5101 GreenGhost_state, on the Redeemed\'s translucent model).',
)

shade_look_222567 = _look(
    SPELL_SHADE_LOOK, 'Shade of the Curse', SV_SHADOW, _ICON_SHADOW,
    f'{_D5}: heroic. The Shade\'s Shadowform tint for its life (SV 3619 on his own model at 0.8).',
)

step_out_222568 = self_visual(
    SPELL_STEP_OUT, 'Step Out', SV_SHADOW,
    f'{_D5}: on him as the spirit steps out of him (SV 3619). Look only.',
    icon=_ICON_SHADOW, school=School.SHADOW,
)

rise_222569 = self_visual(
    SPELL_RISE, 'Rise', SV_RISE,
    f'{_D5}: on a treant as it rises from the lake 18 yd beyond the spirit (V RISE 94117, the shipped geyser). Look '
    'only.',
    icon=_ICON_TREANT, school=School.NATURE,
)
