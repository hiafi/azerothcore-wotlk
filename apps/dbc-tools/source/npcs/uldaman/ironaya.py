"""
Uldaman build WP-D3: Ironaya (7228) and the Makers' Lights helper (.agents/plans/uldaman-build/uldaman-build.HANDOFF.md
s3.5 row D3 and its kick and dispel table, s3.6, s3.7, s3.8, s3.9 row 4, s3.10, s7 #8 A, #10 A, #11 A, #13 B, #14 A,
#26 (e) and (f) A, #27 A, s10; build spec docs/dungeons/uldaman-rework.md "Ironaya", IR0-IR6, rulings 15, 16, 36).
WP-D3 owns this file (its spells: kSpellsIronaya 214820-214869 of modules/mod-dungeon-bosses src/Uldaman/
UldamanRework.h only; IronayaLogic.h and MakersLightsLogic.h name the same ids and hold every number; her texts 1-7 are
the core SQL rev rev_ironaya_uldaman.sql; line 0 stays the Keystone's).

- 7228 Ironaya: boss_ironaya_rework (WP-S0's binding, kept: SmartAI off, the S0 rev drops her rows; the normal health
  of s3.6, 82,500 = HealthModifier 56.55 on the level 39 warrior base 1,459; the stun immunity set 1972 in place of her
  stock -273; INSTANCE_BIND with both assist flags; detection range 12; DamageModifier stock 4.5). Her held unit_flags
  (33554434) stay: the Keystone's timer removes them, the instance again after a reload (s7 #14 A). Heroic 320,000 is
  WP-H's override.
- 301220 the Keeper's Conduit (npc_uldaman_keepers_conduit), IR6, heroic only (summoned only on heroic, so its normal
  row is its heroic body: level 60, 16,000 health = UldamanRework.h Health::kKeepersConduit, HealthModifier 5.2424 on
  the level 60 warrior base 3,052, the script sets the same at the summon): a titan pylon, attackable, hostile (14),
  still, harmless (no melee), no loot, no XP, stun immunity set 1972. V's CDI 90877 (UL_TitanEnergy_02, model info
  0.9 / 1.5) at scale 2.5. No heroic template (heroic only; WP-H: do not list it in `extra=`).
- 301221 the rune stalker: a passive helper (KIT_HELPER, the invisible stalker skin 11686) that wears the Holy or Arcane
  ground disc (V's CDI 90870 / 90871 at scale radius / 4.8) under each hammer (the Makers' Lights, any owner) and each
  of Ironaya's four runes, and channels the gold chain to her during Judgment. No script, no heroic template.

Spells (every player hit ignores the caster's modifiers and is never reflected or redirected: rule 2; percents are of
the reference row, the tank row on the tank: RefFlatOn, rule 17). The kick table (s7 #9 A): Ironaya has no kickable
cast; her bars have InterruptFlags 0. The dispel table (s7 #10 A): Makers' Brand is the Magic dispel expected; the
Infusions, Exposed, Sanctified and the stone cannot be dispelled (rule 27).

  214820  Infusion of the Makers    IR1 / HM1 Holy: the color aura (the Makers' Lights; bots read it, rule 43)
  214821  Infusion of the Makers    IR1 / HM1 Arcane
  214822  Hammer of the Makers      IR2 her 3 s bar (Holy, InterruptFlags 0)
  214823  Judgment                  IR3 her 12 s self channel (Holy, InterruptFlags 0)
  214824  Judgment                  IR3 a rune stalker's gold chain to her (look)
  214825  Shield of the Makers      IR3a the absorb on her (every school; the amount set by the script)
  214826  Sanctified                IR3 spared by Judgment (a buff, no effect)
  214827  Judged                    IR3 turned to stone 2 s (a stun)
  214828  Judgment                  IR3 the fall's hit (script hit, Holy)
  214829  Judgment                  IR3 the stone pulse every 2 s (script hit, Holy)
  214830  Hammer of the Makers      IR2 / HM3 the Holy split share and unsoaked hit (script hit, Holy)
  214831  Hammer of the Makers      IR2 / HM3 the Arcane split share and unsoaked hit (script hit, Arcane)
  214832  Hammer of the Makers      IR2 / HM3 a Holy hammer on the other color (resolve copy, Holy; Weakened)
  214833  Hammer of the Makers      IR2 / HM3 an Arcane hammer on the other color (resolve copy, Arcane; Weakened)
  214834  Hammer of the Makers      IR2 / HM3 the falling gold hammer (look, on the disc)
  214835  Hammer of the Makers      IR2 / HM3 its burst (look, on the disc)
  214836  Wrath of the Makers       IR3b the channel finished with the shield up (script hit, Holy)
  214837  Exposed                   IR3a the shield broken: +25% damage taken for 6 s (on her)
  214838  Makers' Brand             IR4 the Magic debuff (12 s; its ticks are 214839)
  214839  Makers' Brand             IR4 the tick every 2 s (script hit, Holy)
  214840  Wrath of Light            IR5 heroic: the 2 s bar at a player (Holy, InterruptFlags 0)
  214841  Wrath of Light            IR5 heroic: each struck player (script hit, Holy)
  214842  Arcing Smash              IR0 heroic: the 5 yd cone, 10% of the tank row (Physical; the stock 8374 on normal)
  214843  Keeper's Conduit          IR6 heroic: the rise (look)
  214844-214869 spare.

Looks (V, s3.10, _visuals.py): never SV 5600 (Consecration), 13069 (Rune of Power), 13128 (Shield of Runes, red) or
10942 (Hammer of Righteousness).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ATTR3_ALWAYS_HIT,
    TARGET_UNIT_TARGET_ENEMY,
    self_visual,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    IMMUNITY_BOSS_STUN,
    KIT_CREATURE,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    boss_columns,
    cast_bar,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    DISPLAY_INVISIBLE_STALKER,
    IR_BRAND_BURST,
    IR_CHANNEL_CHAIN,
    IR_CONDUIT,
    IR_CONDUIT_RISE_PILLAR,
    IR_HAMMER,
    IR_HAMMER_BURST,
    IR_RING_ARCANE,
    IR_RING_HOLY,
    IR_SHIELD,
    IR_STONE,
    IR_WRATH,
)

_D3 = 'Uldaman build WP-D3 (Ironaya)'

# --- constants (IronayaLogic.h / MakersLightsLogic.h; lib/test_uldaman_ironaya.py pins each against the headers) -----

IRONAYA = 7228
KEEPERS_CONDUIT = 301220            # UldamanRework.h NPC_KEEPERS_CONDUIT
RUNE_STALKER = 301221               # UldamanRework.h NPC_RUNE_STALKER
HEALTH_MODIFIER = 56.55             # UldamanRework.h HealthModifier::kIronaya
CONDUIT_HEALTH = 16000              # UldamanRework.h Health::kKeepersConduit
BASE_HEALTH_WARRIOR_60 = 3052       # creature_classlevelstats class 1 level 60 basehp0 (SELECT 2026-11-27)
CONDUIT_HEALTH_MODIFIER = 5.2424    # 16,000 / 3,052 = 5.24246: the engine's ceil(base x mod) is 16,000
CONDUIT_SCALE = 2.5                 # IronayaLogic.h Tune::kConduitScale (V: CONDUIT_SCALE_RANGE 2 to 3)
HAMMER_CAST_MS = 3000               # Tune::kHammerCastMs
JUDGMENT_CHANNEL_MS = 12000         # Tune::kJudgmentChannelMs
STONE_MS = 2000                     # Tune::kStoneMs
EXPOSED_MS = 6000                   # Tune::kExposedMs
EXPOSED_TAKEN_PCT = 25              # Tune::kExposedTakenPct
BRAND_MS = 12000                    # Tune::kBrandMs
WRATH_CAST_MS = 2000                # Tune::kWrathCastMs
INFUSION_MS = 120000                # MakersLightsLogic.h kInfusionAuraMs (refreshed every second by the frame)
SANCTIFIED_MS = 10000               # the rest of a 12 s channel from its 3 s fall, with room; removed at its end
SHIELD_MS = 14000                   # longer than the channel: the script removes it
BEAM_MS = 14000                     # longer than the channel: the stalker's despawn ends it
ARCING_SMASH_RADIUS = 5.0           # the stock 8374's EffectRadiusIndex 8

_DEFENSE_MAGIC = 1
_DEFENSE_MELEE = 2
_DISPEL_MAGIC = 1
_MECHANIC_STUN = 12
_SCHOOL_MASK_ALL = 127
_TARGET_UNIT_CONE_ENEMY_24 = 24
_ATTR0_NO_AURA_CANCEL = 0x80000000
_ATTR1_IS_CHANNELED = 0x00000004
_ATTR1_IS_SELF_CHANNELED = 0x00000040
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000
_ATTR5_DO_NOT_DISPLAY_DURATION = 0x00000400
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_FLAGS_EXTRA_NO_XP = 0x40
_SCRIPT_BP = 'Uldaman D3: the amount is the script\'s base point (a percent of the reference row), not a potency value'
_SCRIPT_ABSORB = 'Uldaman D3: the absorb is the script\'s base point (Health::kShieldOfTheMakers), not a potency value'
_FLAT_TAKEN = 'Uldaman D3: Exposed is a flat +25% damage taken, not a damage or heal value'

# Stock icons (Spell.dbc SpellIconID of the named spell, read from the stock DBC 2026-11-27)
_ICON_ARCING_SMASH = 277            # Arcing Smash 8374
_ICON_HOLY_FIRE = 156               # Holy Fire 14914
_ICON_HOLY_WRATH = 158              # Holy Wrath 2812
_ICON_HOLY_WRATH_NAXX = 548         # Holy Wrath 28883
_ICON_PETRIFY = 148                 # Petrify 11020
_ICON_SHIELD_OF_RUNES = 2207        # Shield of Runes 62274
_ICON_HAMMER_OF_WRATH = 42          # Hammer of Wrath 24275
_ICON_BLESSING_OF_WISDOM = 306      # Blessing of Wisdom 19742 (Holy Infusion)
_ICON_ARCANE_INTELLECT = 125        # Arcane Intellect 1459 (Arcane Infusion)
_ICON_DIVINE_PROTECTION = 73        # Divine Protection 498
_ICON_EXPOSE_WEAKNESS = 2112        # Expose Weakness 34501
_ICON_AVENGING_WRATH = 2168         # Avenging Wrath 31884 (the Conduit)

_HIT_ATTRS = dict(
    AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
    AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT | _ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
    AttributesEx3=ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
)

# --- the creatures ---------------------------------------------------------------------------------------------------

creature_template_columns(IRONAYA, **boss_columns('boss_ironaya_rework', HEALTH_MODIFIER))

keepers_conduit_301220 = creature_template(
    KEEPERS_CONDUIT, "Keeper's Conduit", **{
        **KIT_CREATURE, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1,
        'HealthModifier': CONDUIT_HEALTH_MODIFIER, 'DamageModifier': 0.0, 'unit_flags': 0,
        'CreatureImmunitiesId': IMMUNITY_BOSS_STUN, 'flags_extra': _FLAGS_EXTRA_NO_XP, 'detection_range': 0.0,
        'RegenHealth': 0, 'lootid': 0, 'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0, 'maxgold': 0,
        'ScriptName': 'npc_uldaman_keepers_conduit',
    },
)
creature_model(KEEPERS_CONDUIT, display_id=IR_CONDUIT, scale=CONDUIT_SCALE)

rune_stalker_301221 = creature_template(
    RUNE_STALKER, 'Rune Stalker', **{**KIT_HELPER, 'minlevel': 39, 'maxlevel': 39, 'rank': 0, 'unit_class': 1},
)
creature_model(RUNE_STALKER, display_id=DISPLAY_INVISIBLE_STALKER)


# --- helpers ---------------------------------------------------------------------------------------------------------

def _script_hit(spell_id: int, name: str, school: School, desc: str, notes: str, *, icon: int, visual: int = 0):
    """A player hit whose amount the script sets as the base point (CastCustomSpell bp0; DieSides 0, so the amount is
    exact): triggered, always hits, cannot crit, never reflected or redirected, ignores LoS and the caster's modifiers,
    DmgClass magic, no threat (the Zul'Farrak recipe, taragaman.py)."""
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_SCRIPT_BP)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, instant=True, InterruptFlags=0, PreventionType=0, DefenseType=_DEFENSE_MAGIC,
                              **_HIT_ATTRS, **({'SpellVisualID_1': visual} if visual else {})),
    )


def _infusion(spell_id: int, color: str, visual: int, icon: int, school: School):
    """IR1 / HM1: a color, a DUMMY buff the owner puts on with AddAura. Not dispellable or stealable (Dispel 0),
    NO_IMMUNITIES (a bubble keeps it), cannot be canceled, no shown duration (the frame refreshes its 2 min life every
    second: an orphan fades), gone on a map change. The BM eligibility reads it (rule 43)."""
    return spell(
        id=spell_id, name='Infusion of the Makers', school=school, dispel=0, mechanic=0,
        attributes=ATTR0_NO_IMMUNITIES | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=INFUSION_MS,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=icon,
        notes=f'{_D3}, IR1 / HM1: the {color} Infusion of the Makers (the Makers\' Lights InfusionFrame): 2 of one '
              'color and 3 of the other at the pull, the tank and the healer apart, reshuffled after every Judgment '
              '(the hard mode every 40 s), flipped by an expired Makers\' Brand until the next reshuffle. No effect of '
              'its own: the hammers, the runes and Wrath of Light read it. The registry reads it as the color '
              '(Eligibility{auraSpell}). V: the Odyn ring under the player.',
        raw_overrides=kit_raw(f'Infused with the Makers\' {color} light.',
                              f'Infused with {color} light. Soak {color} hammers; stand in {color} runes.',
                              instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG, AttributesEx5=_ATTR5_DO_NOT_DISPLAY_DURATION,
                              AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
    )


# --- IR1 Infusion of the Makers (the Makers' Lights) -----------------------------------------------------------------

infusion_holy_214820 = _infusion(214820, 'Holy', IR_RING_HOLY, _ICON_BLESSING_OF_WISDOM, School.HOLY)
infusion_arcane_214821 = _infusion(214821, 'Arcane', IR_RING_ARCANE, _ICON_ARCANE_INTELLECT, School.ARCANE)

# --- IR2 Hammer of the Makers ----------------------------------------------------------------------------------------

hammer_bar_214822 = cast_bar(
    214822, 'Hammer of the Makers', HAMMER_CAST_MS,
    'Raises a hammer of the Makers\' light: its own color gathers under it, the other color gets out.',
    f'{_D3}, IR2: her 3 s bar (every 20 s, heroic 15 s, first at 10 s; heroic both colors from the second hammer), the '
    'emote naming the color (text 1 / 2). Holy and not interruptible (InterruptFlags 0: she has no kickable cast). The '
    'Makers\' Lights hammer registers the Soak and the Zone beside it.',
    icon=_ICON_HAMMER_OF_WRATH, school=School.HOLY,
)

hammer_share_holy_214830 = _script_hit(
    214830, 'Hammer of the Makers', School.HOLY, 'The Makers\' hammer falls.',
    f'{_D3}, IR2 / HM3 (any owner of the Makers\' Lights): a Holy hammer\'s split share, the soak percent (Ironaya '
    '75%, heroic 100%; the hard mode 100%) split evenly among the Holy players inside; and its unsoaked hit, 25% '
    '(heroic and the hard mode 40%) on every player when no Holy player stood inside. No Weakened.',
    icon=_ICON_HAMMER_OF_WRATH,
)
hammer_share_arcane_214831 = _script_hit(
    214831, 'Hammer of the Makers', School.ARCANE, 'The Makers\' hammer falls.',
    f'{_D3}, IR2 / HM3: the Arcane hammer\'s split share and unsoaked hit (as 214830).',
    icon=_ICON_HAMMER_OF_WRATH,
)
hammer_other_holy_214832 = resolve_copy(
    214832, 'Hammer of the Makers', School.HOLY, 'The wrong light burns.',
    f'{_D3}, IR2 / HM3: a Holy hammer on everyone inside who is not Holy: 40% (heroic and the hard mode 45%) of the '
    'reference row, the tank row on the tank, and Weakened (registry tag 41 for Ironaya). Copy of the resolve spell '
    '205001 (Holy).',
    icon=_ICON_HAMMER_OF_WRATH,
)
hammer_other_arcane_214833 = resolve_copy(
    214833, 'Hammer of the Makers', School.ARCANE, 'The wrong light burns.',
    f'{_D3}, IR2 / HM3: an Arcane hammer on everyone inside who is not Arcane (as 214832). Copy of the resolve spell '
    '205001 (Arcane).',
    icon=_ICON_HAMMER_OF_WRATH,
)
hammer_fall_look_214834 = self_visual(
    214834, 'Hammer of the Makers', IR_HAMMER,
    f'{_D3}, IR2 / HM3: the falling gold hammer over the colored disc, cast by the rune stalker on itself 1.5 s before '
    'the hammer lands. Execution Sentence\'s SV 90044 (shipped; gold on both colors, the disc names the color; SV '
    '10942 is never wired).',
    icon=_ICON_HAMMER_OF_WRATH, school=School.HOLY,
)
hammer_burst_look_214835 = self_visual(
    214835, 'Hammer of the Makers', IR_HAMMER_BURST,
    f'{_D3}, IR2 / HM3: the hammer\'s burst as it lands, cast by the rune stalker on itself. SV 90045 (shipped).',
    icon=_ICON_HAMMER_OF_WRATH, school=School.HOLY,
)

# --- IR3 Judgment ----------------------------------------------------------------------------------------------------

judgment_214823 = spell(
    id=214823, name='Judgment', school=School.HOLY, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=JUDGMENT_CHANNEL_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_HOLY_WRATH,
    notes=f'{_D3}, IR3: her 12 s self channel (every 45 s, heroic 40 s, first at 30 s; yell 3): the Shield of the '
          'Makers, four runes beside the pillars, Judgment falls at 3 s. Not interruptible (InterruptFlags 0, '
          'ChannelInterruptFlags 0, PreventionType 0); the script ends it when the shield breaks. No look of its own '
          '(SV 126 is a cast with a missile): the runes\' gold chains (214824) carry it.',
    raw_overrides=kit_raw('Channels the Makers\' Judgment.', 'Judging.', instant=True, InterruptFlags=0,
                          ChannelInterruptFlags=0, PreventionType=0,
                          AttributesEx=_ATTR1_IS_SELF_CHANNELED | ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

judgment_beam_214824 = spell(
    id=214824, name='Judgment', school=School.HOLY, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=BEAM_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_HOLY_WRATH,
    notes=f'{_D3}, IR3: the gold chain from each rune stalker to Ironaya while she channels (cast by the stalker, '
          'triggered; the stalker\'s despawn ends it). Spirit Shackle\'s SV 10165 (Beam_ChainGold). Look only.',
    raw_overrides=kit_raw('', '', instant=True, InterruptFlags=0, ChannelInterruptFlags=0, PreventionType=0,
                          SpellVisualID_1=IR_CHANNEL_CHAIN, AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=ATTR3_ALWAYS_HIT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

shield_214825 = spell(
    id=214825, name='Shield of the Makers', school=School.HOLY, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=SHIELD_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.SCHOOL_ABSORB, base_points=0, die_sides=0,
                    misc_value=_SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded=_SCRIPT_ABSORB)],
    spell_icon_id=_ICON_SHIELD_OF_RUNES,
    notes=f'{_D3}, IR3a: the shield she raises with each Judgment, cast on herself (triggered) with the absorb as its '
          'custom value: 10,500 (heroic 37,333; s3.6, the spec x1.5 / x4/3), every school; she takes no health damage '
          'while it holds. Broken: the channel stops and she is Exposed (214837); the channel\'s end removes it. Not '
          'dispellable or stealable (Dispel 0). HolyDivineShield_State\'s SV 784, a gold bubble (SV 13128 is red).',
    raw_overrides=kit_raw('A shield of the Makers\' light.', 'Absorbs damage. Break it to stop the Judgment.',
                          CastingTimeIndex=1, SpellVisualID_1=IR_SHIELD, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

sanctified_214826 = spell(
    id=214826, name='Sanctified', school=School.HOLY, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=SANCTIFIED_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_DIVINE_PROTECTION,
    notes=f'{_D3}, IR3: spared by Judgment (inside a rune of one\'s own color when it falls): free to leave for the '
          'rest of the channel. No effect (the script spares the carrier); removed at the Judgment\'s end. Not '
          'dispellable.',
    raw_overrides=kit_raw('Spared by the Makers\' Judgment.', 'Spared by the Judgment. Break the shield.',
                          CastingTimeIndex=1, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

judged_214827 = spell(
    id=214827, name='Judged', school=School.HOLY, dispel=0, mechanic=_MECHANIC_STUN, attributes=ATTR0_AURA_IS_DEBUFF,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=STONE_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_STUN, mechanic=_MECHANIC_STUN,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_PETRIFY,
    notes=f'{_D3}, IR3: Judgment falls on everyone outside a rune of their color: turned to stone for 2 s (the shared '
          'loss of control rule; mechanic stun, so a stun break or an immunity answers it), with 214828 and Weakened. '
          'Not dispellable (s7 #10 A). Petrify 11020\'s SV 2111 (the gray tint).',
    raw_overrides=kit_raw('Turned to stone by the Makers\' Judgment.', 'Turned to stone.', CastingTimeIndex=1,
                          SpellVisualID_1=IR_STONE, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

judgment_hit_214828 = _script_hit(
    214828, 'Judgment', School.HOLY, 'The Makers judge the intruders.',
    f'{_D3}, IR3: the fall on each judged player: 35% (heroic 45%) of the reference row, the tank row on the tank, and '
    'Weakened (the script adds the stack).',
    icon=_ICON_HOLY_WRATH,
)
stone_pulse_214829 = _script_hit(
    214829, 'Judgment', School.HOLY, 'The judgment grinds on.',
    f'{_D3}, IR3: every 2 s after the fall, on each judged player, until the shield breaks or the channel ends: 8% '
    '(heroic 12%). No Weakened.',
    icon=_ICON_PETRIFY,
)
wrath_of_the_makers_214836 = _script_hit(
    214836, 'Wrath of the Makers', School.HOLY, 'The Judgment completes.',
    f'{_D3}, IR3b: the channel finished with the shield up: 40% (heroic 60%) to every player of the fight (a group '
    'failure, once per Judgment). No Weakened.',
    icon=_ICON_HOLY_WRATH,
)

exposed_214837 = spell(
    id=214837, name='Exposed', school=School.HOLY, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=EXPOSED_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                    base_points=EXPOSED_TAKEN_PCT, die_sides=0, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_FLAT_TAKEN)],
    spell_icon_id=_ICON_EXPOSE_WEAKNESS,
    notes=f'{_D3}, IR3a: the shield broken: she takes 25% more damage from every school for 6 s (cast on herself, '
          'triggered). Not dispellable or stealable.',
    raw_overrides=kit_raw('Exposed: +25% damage taken.', 'Damage taken increased by 25%.', CastingTimeIndex=1,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- IR4 Makers' Brand -----------------------------------------------------------------------------------------------

makers_brand_214838 = spell(
    id=214838, name='Makers\' Brand', school=School.HOLY, dispel=_DISPEL_MAGIC, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=BRAND_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_HOLY_FIRE,
    notes=f'{_D3}, IR4: every 15 s (first at 6 s) on a random player, tank included: Magic, 12 s, the expected dispel '
          '(the descriptor\'s dispel list, priority 2). Its ticks are the script\'s (214839, every 2 s). Expired: the '
          'player\'s color flips until the next reshuffle (s7 #26 f A); dispelled: gone. Holy Fire\'s SV 3400 once at '
          'the apply.',
    raw_overrides=kit_raw('Brands an intruder with the Makers\' light.',
                          'Holy damage every 2 sec. When it runs out, your light changes.', CastingTimeIndex=1,
                          SpellVisualID_1=IR_BRAND_BURST, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)
makers_brand_tick_214839 = _script_hit(
    214839, 'Makers\' Brand', School.HOLY, 'The brand burns.',
    f'{_D3}, IR4: the Brand\'s tick every 2 s while it lasts: 5% (heroic 8%) of the reference row, the tank row on the '
    'tank. No Weakened.',
    icon=_ICON_HOLY_FIRE,
)

# --- IR5 Wrath of Light (heroic) -------------------------------------------------------------------------------------

wrath_of_light_214840 = spell(
    id=214840, name='Wrath of Light', school=School.HOLY, dispel=0, mechanic=0, cast_time_ms=WRATH_CAST_MS,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_HOLY_WRATH_NAXX,
    notes=f'{_D3}, IR5 (heroic): every 12 s, a 2 s cast at a random player, tank included (a registry Spread of 8 yd '
          'for the bots, tag 44). Holy and not interruptible (InterruptFlags 0, PreventionType 0); ignores LoS (a '
          'pillar never refuses it). At the end the script deals the jumps (214841). No look on the bar.',
    raw_overrides=kit_raw('Hurls a bolt of the Makers\' light that leaps between intruders standing close.',
                          InterruptFlags=0, PreventionType=0, DefenseType=_DEFENSE_MAGIC,
                          AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | _ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)
wrath_of_light_hit_214841 = _script_hit(
    214841, 'Wrath of Light', School.HOLY, 'The bolt leaps.',
    f'{_D3}, IR5 (heroic): each struck player: the target, then up to 4 jumps to the nearest player within 8 yd: 30%, '
    'or 60% on a player whose Infusion differs from the first target\'s (ruling 36), and Weakened (the script adds the '
    'stack). Holy Wrath 28883\'s SV 12986 (gold hands, a heal beam, the impact).',
    icon=_ICON_HOLY_WRATH_NAXX, visual=IR_WRATH,
)

# --- IR0 Arcing Smash (heroic copy) ----------------------------------------------------------------------------------

arcing_smash_heroic_214842 = spell(
    id=214842, name='Arcing Smash', school=School.NORMAL, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                    implicit_target_a=_TARGET_UNIT_CONE_ENEMY_24, radius_yards=ARCING_SMASH_RADIUS,
                    potency_excluded=_SCRIPT_BP)],
    spell_icon_id=_ICON_ARCING_SMASH,
    notes=f'{_D3}, IR0 (heroic): the copy of Arcing Smash 8374 (its 5 yd cone in front of her, every 6-10 s): 10% of '
          'the tank row as its base point (the stock spell is weapon damage, and stays the normal hit; rule 16: never '
          'an edit of the stock row). Physical, melee: armor, dodge and parry count. Arcing Smash\'s SV 906.',
    raw_overrides=kit_raw('Smashes everything in front of the caster.', instant=True, InterruptFlags=0,
                          PreventionType=0, DefenseType=_DEFENSE_MELEE, SpellVisualID_1=906,
                          AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- IR6 the Keeper's Conduit (heroic) -------------------------------------------------------------------------------

conduit_rise_214843 = self_visual(
    214843, "Keeper's Conduit", IR_CONDUIT_RISE_PILLAR,
    f'{_D3}, IR6 (heroic): the Conduit rises 12 yd from Ironaya with each Judgment shield (emote 5), cast by it on '
    'itself at the summon. V\'s IR_CONDUIT_RISE_PILLAR (a 2.9 yd holy pillar, SM; shipped).',
    icon=_ICON_AVENGING_WRATH, school=School.HOLY,
)
