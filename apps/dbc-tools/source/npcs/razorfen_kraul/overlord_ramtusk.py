"""
Razorfen Kraul build D4, Overlord Ramtusk (4420), his Razorfen Spearhides (4438), the War Banner (301885) and the
heroic war band (Totemic 301886, Berserker 301887), normal and heroic
(.agents/plans/razorfen-kraul-build/razorfen-kraul-build.HANDOFF.md s3.5 D4 digest, s3.6, s3.8, s3.9 row 5, s10;
build spec docs/dungeons/razorfen-kraul-rework.md "Overlord Ramtusk", S:550-719, rulings 17-19 and 35, gap 6). WP-D4
owns this file: its spells sit in kSpellsRamtusk 220590-220649 (modules/mod-dungeon-bosses
src/RazorfenKraul/RazorfenKraulRework.h), its creatures in 301885-301887 (301888 stays spare); RamtuskLogic.h names the
same ids at the same offsets (lib/test_razorfen_kraul_ramtusk.py pins both sides).

- 4420 Overlord Ramtusk: WP-S0's binding (boss_binding: boss_overlord_ramtusk_rework, SmartAI off, the s3.6 normal
  HealthModifier 60.00 for 48,000, immunity 1977 (stun immune), INSTANCE_BIND with both assist flags, detection 12).
  Faction 152 and DamageModifier 1.7 stay stock. Heroic 330,000 is WP-H's.
- 4438 Razorfen Spearhide: S0's binding (npc_rfk_spearhide_rework, SmartAI off) plus D4's numbers: level 26 (stock 25
  to 26), HealthModifier 5.3333 (4,000 on the level 26 warrior row, basehp0 750), both assist flags (rule 29). Faction,
  display 6078 and DamageModifier 1.7 stay stock. Heroic 40,000 is WP-H's; spawn 87388 stays normal-only (the Totemic
  takes its spot; a shared-file request to H).
- 301885 War Banner (s7 #11 A: a creature): the planted banner, CDI 14542 at 0.4 (V: DISPLAY_BANNER, BANNER_SCALE),
  friendly faction 35 so nobody attacks it, selectable; the boss's script sets its spellclick flag while it stands
  (npc_spellclick_spells in rev_overlord_ramtusk_razorfen_kraul.sql: 301885, 220594, cast_flags 1, user_type 0). No
  script, no melee, no XP, no loot.
- 301886 War Band Totemic and 301887 War Band Berserker: heroic-only summons, so their templates are the level 60 rows
  directly (no heroic entry needed): 40,000 each (Totemic: paladin row 2,442 x 16.38; Berserker: warrior row 3,052 x
  13.106). The Berserker's DamageModifier is 0: his swing is the script's 30% hit.

Spells. The spear, the axe and the clap are resolve copies the registry fires; War Cry, the burn, the reclaim hit and
the Berserker's swing are script hits (an exact amount: RefFlatOn with the boss as the owner; Nature or Shadow, so armor
never bends them); the mend, Healing Wave and the bandage are script heals. Every damage spell ignores caster modifiers
(rule 2). The held banners are positive dummy auras a player can cancel: the cancel is the human throw (the script
reads it). Kickable: Healing Wave and the bandage (InterruptFlags 15, silence); Reclaim and Thunderclap must land.

  220590  War Banner            RT1 his hands as he plants it (V RA_PLANT, SV 4363: never the banner itself)
  220591  Battle Shout          RT1/RT2 the war shout at the plant and each roar (V RA_SHOUT, SV 246)
  220592  War Banner            RT1 planted: the band deals 25% / 50% more (the script's bp)
  220593  War Banner            RT1 planted: the band regains 0.625% / 2% every 2 s (script heal; s10 R4)
  220594  Tear Out the Banner   RT1 a human's 1 s click (the ClickJob's marker aura on the banner)
  220595  Razorfen War Banner   RT1 normal: the banner on a player's back (V RA_HELD, SV 6823)
  220596  Death's Head Banner   RT1 heroic: the cursed banner (V RA_HELD_CURSED, SV 9584); the script burns
  220597  Rally                 RT1 normal: the party deals 10% more while a player holds it
  220598  Mark of the Dead      RT1 heroic: one per hold, never fades, no cap (V RA_MARKS)
  220599  Death's Head Banner   RT1 heroic: the burn, 2% a second plus 0.25% per Mark (script hit, Shadow; s10 R5)
  220600  Reclaim               RT2 the 3 s roar at the holder (must land)
  220601  War Cry               RT2 each roar: 4% / 6% to everyone (script hit, Nature)
  220602  Reclaim               RT2 the charge streak on him (V RA_CHARGE, SV 867)
  220603  Reclaim               RT2 a failed pass: 45% / 70% and Weakened (script hit, Nature)
  220604  Off Balance           RT2 a whiff: +20% damage taken for 4 s (V RA_OFF_BALANCE, SV 399 state)
  220605  Spear Throw           RT3 the 5 yd circle: 30% / 50% and Weakened (resolve copy, Physical)
  220606  Spear Throw           RT3 the spear missile (V RA_SPEAR, SV 11993)
  220607  Thunderclap           RT4 the 2 s wind-up (V RA_CLAP, SV 145; must land; Physical, R-1-A m1)
  220608  Thunderclap           RT4 the 10 yd circle: 30% / 50% and Weakened (resolve copy, Nature)
  220609  Thunderclap           RT4 the 4 s slow (the registry's rider)
  220610  Healing Wave          RT5 heroic: the Totemic's 2.5 s cast (kickable; V RA_HEAL, SV 58)
  220611  Healing Wave          RT5 heroic: its 15% heal (script amount)
  220612  Bind Wounds           RT6 heroic: his 2.5 s bandage with the Totemic dead (kickable; V RA_HEAL)
  220613  Bind Wounds           RT6 heroic: its 5% heal (script amount)
  220614  Axe Throw             RT6 heroic: his axe missile with the Spearhide dead (V RA_SPEAR_ALT_2, SV 3962)
  220615  Axe Throw             RT6 heroic: the axe's circle, the spear's numbers (resolve copy, Physical)
  220616  Frenzy                RT6 heroic: +30% attack speed with the Berserker dead (V RA_FRENZY, SV 870)
  220617  Fixate                RT5 heroic: the Berserker's mark on the holder (V RA_FIXATE, SV 3239)
  220618  Berserker Swing       RT5 heroic: 30% a swing (script hit, Nature)
  220619-220649 spare.

Visual ids are WP-V's (._visuals; every look is unconfirmed until seen in game).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ATTR3_ALWAYS_HIT,
    ATTR3_NOT_A_PROC,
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
    KIT_CREATURE,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_NOT_SPECIFIED,
    add_binding,
    aura_text,
    boss_binding,
    boss_emote,
    kit_raw,
    resolve_copy,
    self_visual,
    yell,
)
from ._visuals import (
    BANNER_SCALE,
    DISPLAY_BANNER,
    DISPLAY_BERSERKER,
    DISPLAY_TOTEMIC,
    RA_CHARGE,
    RA_CLAP,
    RA_FIXATE,
    RA_FRENZY,
    RA_HEAL,
    RA_HELD,
    RA_HELD_CURSED,
    RA_MARKS,
    RA_OFF_BALANCE,
    RA_PLANT,
    RA_SHOUT,
    RA_SPEAR,
    RA_SPEAR_ALT_2,
)

_D4 = 'Razorfen Kraul build WP-D4 (Overlord Ramtusk)'

# --- ids (RamtuskLogic.h RamtuskSpells: the same names at the same offsets) -------------------------------------------

OVERLORD_RAMTUSK = 4420
SPEARHIDE = 4438
NPC_WAR_BANNER = 301885
NPC_TOTEMIC = 301886
NPC_BERSERKER = 301887

SPELL_RT_PLANT_LOOK = 220590
SPELL_RT_SHOUT_LOOK = 220591
SPELL_RT_WAR_BANNER = 220592
SPELL_RT_BANNER_MEND = 220593
SPELL_RT_TEAR_OUT = 220594
SPELL_RT_HELD = 220595
SPELL_RT_HELD_CURSED = 220596
SPELL_RT_RALLY = 220597
SPELL_RT_MARK = 220598
SPELL_RT_BURN = 220599
SPELL_RT_RECLAIM = 220600
SPELL_RT_WAR_CRY = 220601
SPELL_RT_CHARGE_LOOK = 220602
SPELL_RT_RECLAIM_HIT = 220603
SPELL_RT_OFF_BALANCE = 220604
SPELL_RT_SPEAR_HIT = 220605
SPELL_RT_SPEAR_LOOK = 220606
SPELL_RT_CLAP_BAR = 220607
SPELL_RT_CLAP_HIT = 220608
SPELL_RT_CLAP_SLOW = 220609
SPELL_RT_HEALING_WAVE = 220610
SPELL_RT_HEALING_WAVE_HEAL = 220611
SPELL_RT_BANDAGE = 220612
SPELL_RT_BANDAGE_HEAL = 220613
SPELL_RT_AXE_LOOK = 220614
SPELL_RT_AXE_HIT = 220615
SPELL_RT_FRENZY = 220616
SPELL_RT_FIXATE_LOOK = 220617
SPELL_RT_BERSERKER_SWING = 220618
SPELLS_USED = 29

# --- numbers (RamtuskLogic.h Tune; the test pins them) ----------------------------------------------------------------

TEAR_OUT_MS = 1000                  # Tune::kTearOutMs
RECLAIM_CAST_MS = 3000              # Tune::kReclaimCastMs
OFF_BALANCE_MS = 4000               # Tune::kOffBalanceMs
OFF_BALANCE_PCT = 20                # Tune::kOffBalancePct
CLAP_CAST_MS = 2000                 # Tune::kClapWarnMs (the wind-up is the warning)
SLOW_MS = 4000                      # Tune::kSlowMs
WAVE_CAST_MS = 2500                 # Tune::kWaveCastMs
BANDAGE_CAST_MS = 2500              # Tune::kBandageCastMs
FRENZY_HASTE_PCT = 30               # Tune::kFrenzyHastePct
RALLY_PCT = 10                      # Tune::kRallyPct
PLANTED_PCT_NORMAL = 25             # Tune::kPlantedDamagePct (the script sends the heroic 50 as its bp)
MARK_CEILING = 255                  # Tune::kMarkCeiling
SLOW_MOVE_PCT = 40                  # the stock Thunderclap's movement slow (placeholder: D4 Q6)
SPEARHIDE_LEVEL = 26
SPEARHIDE_HEALTH_MODIFIER = 5.3333  # 4,000 on the level 26 warrior row (basehp0 750, SELECT 2026-12-10)
BAND_LEVEL = 60
TOTEMIC_HEALTH_MODIFIER = 16.38     # 40,000 on the level 60 paladin row (basehp0 2,442)
BERSERKER_HEALTH_MODIFIER = 13.106  # 40,000 on the level 60 warrior row (basehp0 3,052)
CLICK_MARKER_MS = 2000              # the click's hidden marker on the banner (the job polls every 250 ms)
FACTION_FRIENDLY = 35

# --- texts (creature_text 4420; RamtuskLogic.h RamtuskTexts; S:681-682). Group 0 is the stock "Victory! For
# Agamaggan!" (BroadcastText 6178, sound 5812) and stays untouched. The hand rev
# rev_overlord_ramtusk_razorfen_kraul.sql carries creature_text_sql(OVERLORD_RAMTUSK, TEXTS, TEXT_COMMENT) verbatim (the
# DT test checks it). Groups 5-7 are D4's drafts (D4 Q5).

TEXTS = [
    yell(1, 'Raise the banner! Razorfen, to me!'),
    boss_emote(2, '%s wants his banner back, $N!'),
    yell(3, 'Hold still, thief!'),
    yell(4, 'The banner... do not let it fall...'),
    yell(5, 'You broke my spear? Then catch my axe!'),
    yell(6, 'No more mending? I will bind my own wounds!'),
    yell(7, 'My blood is up! Bring me that banner!'),
]
TEXT_COMMENT = 'Overlord Ramtusk (Razorfen Kraul build D4)'

# --- engine values (SharedDefines.h) ----------------------------------------------------------------------------------

_DMG_CLASS_MAGIC = 1
_SCHOOL_MASK_ALL = 127
_MECHANIC_SNARE = 11
_ATTR0_NO_AURA_CANCEL = 0x80000000
_ATTR2_ALLOW_DEAD_TARGET = 0x00000001           # a holder who just died still gets the Mark
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000  # a finished bar leaves the swing timer alone
_ATTR3_ALLOW_AURA_WHILE_DEAD = 0x00100000       # Marks of the Dead survive a death in the fight
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000         # leaving Razorfen Kraul drops it (rule 3)
_INTERRUPT_FLAGS_KICKABLE = 15                  # movement, pushback, interrupt, auto attack (the stock 331 value)
_INTERRUPT_MOVE_INTERRUPT = 13                  # the click: movement, the interrupt, the auto attack (no pushback)
_PREVENTION_SILENCE = 1

_SCRIPT_EXACT = (f'{_D4}: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn or a percent of '
                 'the unit\'s own health)')
_FIXED_PCT = f'{_D4}: a flat percent aura (damage done or taken, attack speed, movement), not a damage value'

_ICON = 1

_RAW_BAR = dict(
    AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
    AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
)


# --- helpers ----------------------------------------------------------------------------------------------------------

def _script_hit(*, spell_id: int, name: str, school: School, desc: str, notes: str):
    """A hit whose amount the script sets (the Kresh / Dire Maul _script_hit pattern): single target, no threat,
    always hits, cannot crit, ignores the caster's modifiers and line of sight; never Physical (armor would bend it)."""
    return spell(
        id=spell_id, name=name, school=school, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)],
        spell_icon_id=_ICON, notes=notes,
        raw_overrides=kit_raw(desc, instant=True, AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION
                              | ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT,
                              AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
                              AttributesEx4=ATTR4_NO_CAST_LOG, DefenseType=_DMG_CLASS_MAGIC),
    )


def _script_heal(*, spell_id: int, name: str, desc: str, notes: str, target: int = TARGET_UNIT_CASTER,
                 range_yd: float = RANGE_SELF):
    """A heal of an exact amount (the script's percent of the unit's own health), ignoring the caster's modifiers."""
    return spell(
        id=spell_id, name=name, school=School.NATURE, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=range_yd, duration_ms=0,
        effects=[Effect(type=EffectType.HEAL, base_points=0, die_sides=0, implicit_target_a=target,
                        potency_excluded=_SCRIPT_EXACT)],
        spell_icon_id=_ICON, notes=notes,
        raw_overrides=kit_raw(desc, instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_CANT_CRIT,
                              AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_IGNORE_CASTER_MODIFIERS,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _bar(spell_id: int, name: str, school: School, cast_ms: int, desc: str, notes: str, *, visual: int,
         kickable: bool, target: int = TARGET_UNIT_CASTER, range_yd: float = RANGE_SELF, raw: dict | None = None):
    """A named cast with no effect of its own (DUMMY; the script lands the mechanic at its end, the kit's BarLatch).
    Kickable: InterruptFlags 15 and silence; must land: InterruptFlags 0 and PreventionType 0. DefenseType 0 (no haste
    shortens it); the caster's swing timer is left alone."""
    extra = dict(_RAW_BAR, **(raw or {}))
    if kickable:
        extra.update(InterruptFlags=_INTERRUPT_FLAGS_KICKABLE, PreventionType=_PREVENTION_SILENCE)
    else:
        extra.update(InterruptFlags=0, PreventionType=0)
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=range_yd, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=target)],
        spell_icon_id=_ICON, notes=notes,
        raw_overrides=kit_raw(desc, DefenseType=0, SpellVisualID_1=visual, **extra),
    )


def _held(spell_id: int, name: str, visual: int, desc: str, aura_desc: str, notes: str):
    """A held banner: a positive dummy aura on the holder (put on by the script or moved by the bots' Pass), endless,
    cancellable (the human throw), dropped on death or a map change."""
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=_ICON, notes=notes,
        raw_overrides=kit_raw(desc, aura_text(aura_desc), instant=True, SpellVisualID_1=visual,
                              AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                              AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
    )


# --- the units --------------------------------------------------------------------------------------------------------

overlord_ramtusk_4420 = creature_template_columns(OVERLORD_RAMTUSK, **boss_binding(OVERLORD_RAMTUSK))
spearhide_4438 = creature_template_columns(SPEARHIDE, **add_binding(
    SPEARHIDE, minlevel=SPEARHIDE_LEVEL, maxlevel=SPEARHIDE_LEVEL, HealthModifier=SPEARHIDE_HEALTH_MODIFIER,
    flags_extra=FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS))

_NO_LOOT = {'lootid': 0, 'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0, 'maxgold': 0}
_BAND_FLAGS_EXTRA = FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS | FLAGS_EXTRA_NO_XP

war_banner_301885 = creature_template(
    NPC_WAR_BANNER, 'Razorfen War Banner', **{
        **KIT_CREATURE, 'faction': FACTION_FRIENDLY, 'type': TYPE_NOT_SPECIFIED, 'unit_flags': 0,
        'minlevel': 27, 'maxlevel': 27, 'rank': 0, 'unit_class': 1, 'HealthModifier': 1.0, 'DamageModifier': 0.0,
        'detection_range': 0.0, 'RegenHealth': 0,
        'flags_extra': _BAND_FLAGS_EXTRA, 'ScriptName': '', **_NO_LOOT,
    },
)
creature_model(NPC_WAR_BANNER, display_id=DISPLAY_BANNER, scale=BANNER_SCALE)

war_band_totemic_301886 = creature_template(
    NPC_TOTEMIC, 'War Band Totemic', **{
        **KIT_CREATURE, 'unit_flags': 0, 'minlevel': BAND_LEVEL, 'maxlevel': BAND_LEVEL, 'rank': 1, 'unit_class': 2,
        'HealthModifier': TOTEMIC_HEALTH_MODIFIER, 'DamageModifier': 1.0, 'detection_range': 12.0,
        'flags_extra': _BAND_FLAGS_EXTRA, 'ScriptName': 'npc_rfk_war_band_totemic_rework', **_NO_LOOT,
    },
)
creature_model(NPC_TOTEMIC, display_id=DISPLAY_TOTEMIC)

war_band_berserker_301887 = creature_template(
    NPC_BERSERKER, 'War Band Berserker', **{
        **KIT_CREATURE, 'unit_flags': 0, 'minlevel': BAND_LEVEL, 'maxlevel': BAND_LEVEL, 'rank': 1, 'unit_class': 1,
        'HealthModifier': BERSERKER_HEALTH_MODIFIER, 'DamageModifier': 0.0, 'detection_range': 12.0,
        'flags_extra': _BAND_FLAGS_EXTRA, 'ScriptName': 'npc_rfk_war_band_berserker_rework', **_NO_LOOT,
    },
)
creature_model(NPC_BERSERKER, display_id=DISPLAY_BERSERKER)

# --- RT1 the War Banner -----------------------------------------------------------------------------------------------

plant_look_220590 = self_visual(
    SPELL_RT_PLANT_LOOK, 'War Banner', RA_PLANT,
    f'{_D4}, RT1: his hands as he plants the banner at the pull (V RA_PLANT, SV 4363: the conjure and throw pose; the '
    'banner itself is creature 301885). Visual only.',
)

shout_look_220591 = self_visual(
    SPELL_RT_SHOUT_LOOK, 'Battle Shout', RA_SHOUT,
    f'{_D4}, RT1/RT2: the war shout at the plant and with each Reclaim roar (V RA_SHOUT, SV 246, Battle Shout 9128\'s '
    'look). Visual only.',
)

war_banner_220592 = spell(
    id=SPELL_RT_WAR_BANNER, name='War Banner', school=School.NORMAL, dispel=0, mechanic=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE,
                    base_points=PLANTED_PCT_NORMAL, die_sides=0, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_FIXED_PCT)],
    spell_icon_id=_ICON,
    notes=f'{_D4}, RT1: while the banner stands, Ramtusk puts it on himself, the Spearhides and the heroic band '
          '(triggered, base point 25, heroic 50 from the script) and takes it off when it is torn out. Their melee '
          'reads it; the registry and script percents take the same multiplier in the script (DamageMult). Not '
          'dispellable.',
    raw_overrides=kit_raw('The war banner stands.', aura_text('Damage done increased while the war banner stands.'),
                          instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

banner_mend_220593 = _script_heal(
    spell_id=SPELL_RT_BANNER_MEND, name='War Banner', desc='The war banner mends its fighters.',
    notes=f'{_D4}, RT1: while the banner stands, every 2 s, each living member of the band (Ramtusk, the Spearhides, '
          'the heroic Totemic and Berserker) heals itself 0.625% (heroic 2%) of its own maximum health (s10 R4 A: '
          'about 150 a second on normal Ramtusk; the spec\'s 1% outhealed the bots).',
)

tear_out_220594 = spell(
    id=SPELL_RT_TEAR_OUT, name='Tear Out the Banner', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=TEAR_OUT_MS, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=10.0, duration_ms=CLICK_MARKER_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON,
    notes=f'{_D4}, RT1 (ruling 35): the creature-click job (DungeonKit::ClickJobs, the WC Soothe precedent). A human '
          'clicks the planted banner (npc_spellclick_spells: 301885, this spell, cast_flags 1, user_type 0; the kit '
          'sets the spellclick flag while it stands) and casts this at it: 1 s, not triggered, the bar shows, moving '
          'or an interrupt breaks it (InterruptFlags 13, no pushback). Its hidden 2 s dummy aura on the banner, the '
          'player as caster, is the marker the kit polls; the boss gives the clicker the held banner. Bots (and '
          'anyone) take it by standing on it 1 s instead (the job\'s held Soak, tag 795).',
    raw_overrides=kit_raw('Tear the war banner out of the ground.', InterruptFlags=_INTERRUPT_MOVE_INTERRUPT,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

held_220595 = _held(
    SPELL_RT_HELD, 'Razorfen War Banner', RA_HELD,
    'You carry the Razorfen war banner. Cancel it to throw it to a friend.',
    'Carrying the war banner. Cancel to throw it to your target.',
    f'{_D4}, RT1 normal: the held banner (V RA_HELD, SV 6823: the Horde CTF flag on the chest). Put on the taker by '
    'the '
    'script (AddAura), moved by the bots\' Pass (PassEntry::MovingAura). Cancelling it is the human throw: the script '
    'sees it gone and gives it to the selected friend within 30 yd, else the ranked pick; inside the 3 s hold it goes '
    'back on them. While a player holds it the party has Rally (220597).',
)

held_cursed_220596 = _held(
    SPELL_RT_HELD_CURSED, 'Death\'s Head Banner', RA_HELD_CURSED,
    'The cursed banner drains its carrier. Cancel it to throw it to a friend.',
    'The cursed banner burns you. Cancel to throw it to your target.',
    f'{_D4}, RT1 heroic: the cursed held banner (V RA_HELD_CURSED, SV 9584: the Forsaken banner on the chest). As the '
    'normal one, and the script burns the holder every second (220599); each hold ends with a Mark (220598).',
)

rally_220597 = spell(
    id=SPELL_RT_RALLY, name='Rally', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, base_points=RALLY_PCT,
                    die_sides=0, misc_value=_SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded=_FIXED_PCT)],
    spell_icon_id=_ICON,
    notes=f'{_D4}, RT1 normal: while a player holds the banner, every player in the fight has it (the script syncs it '
          'every second: AddAura on, removed when it is planted, reclaimed or the fight ends). Gone on heroic (ruling '
          '19).',
    raw_overrides=kit_raw('The stolen banner rallies you.', aura_text('Damage done increased.'), instant=True,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

mark_220598 = spell(
    id=SPELL_RT_MARK, name='Mark of the Dead', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON,
    notes=f'{_D4}, RT1 heroic: one stack per hold (passed, thrown, reclaimed or a death), never fades in the fight, no '
          'cap (the client counter tops at 255, logged: a technical ceiling, rule 48). Each adds 0.25% a second to the '
          'cursed banner\'s burn; the bots\' Pass picks the fewest (BM-R1 RankByStacks). Survives a death in the '
          'fight; the script clears it at every end of the pull. V RA_MARKS (SV 94007, the shadow dots).',
    raw_overrides=kit_raw('Marked by the Death\'s Head banner.', aura_text('The cursed banner burns you hotter.'),
                          instant=True, SpellVisualID_1=RA_MARKS, CumulativeAura=MARK_CEILING,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=_ATTR2_ALLOW_DEAD_TARGET,
                          AttributesEx3=_ATTR3_ALLOW_AURA_WHILE_DEAD, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

burn_220599 = _script_hit(
    spell_id=SPELL_RT_BURN, name='Death\'s Head Banner', school=School.SHADOW,
    desc='The cursed banner burns its carrier.',
    notes=f'{_D4}, RT1 heroic: every second, the holder takes 2% plus 0.25% per Mark (s10 R5 B) of the reference row '
          '(the tank row on the tank). Ramtusk is the caster.',
)

# --- RT2 Reclaim ------------------------------------------------------------------------------------------------------

reclaim_220600 = _bar(
    SPELL_RT_RECLAIM, 'Reclaim', School.NORMAL, RECLAIM_CAST_MS, 'Ramtusk wants his banner back.',
    f'{_D4}, RT2: 12 s after a take and every 12 s while it is held (heroic with the Berserker dead: 9 s), the 3 s '
    'roar '
    'at the holder with the emote and War Cry (220601). Must land (InterruptFlags 0, he is stun immune); the bots\' '
    'Pass reads this cast (PassTrigger::Casting). As it lands the script charges that player: still holding, a hit '
    '(220603) and a replant; passed, a whiff (220604). V RA_SHOUT (SV 246) on the bar.',
    visual=RA_SHOUT, kickable=False, target=TARGET_UNIT_TARGET_ANY, range_yd=100.0,
    raw={'AttributesEx2': _ATTR2_DO_NOT_RESET_COMBAT_TIMERS | ATTR2_IGNORE_LINE_OF_SIGHT},
)

war_cry_220601 = _script_hit(
    spell_id=SPELL_RT_WAR_CRY, name='War Cry', school=School.NATURE, desc='Ramtusk\'s roar shakes the cave.',
    notes=f'{_D4}, RT2: each Reclaim roar, 4% (heroic 6%) of the reference row to everyone in the fight (the tank row '
          'on the tank). Unavoidable, no Weakened.',
)

charge_look_220602 = self_visual(
    SPELL_RT_CHARGE_LOOK, 'Reclaim', RA_CHARGE,
    f'{_D4}, RT2: the streak on Ramtusk as he charges the Reclaim\'s target (V RA_CHARGE, SV 867). Visual only.',
)

reclaim_hit_220603 = _script_hit(
    spell_id=SPELL_RT_RECLAIM_HIT, name='Reclaim', school=School.NATURE, desc='Ramtusk tears his banner back.',
    notes=f'{_D4}, RT2: a holder who kept the banner through the roar: 45% (heroic 70%) of the reference row (the tank '
          'row on the tank) and Weakened (the script). He takes the banner, yells the stock "Victory!" and plants it '
          'where he stands.',
)

off_balance_220604 = spell(
    id=SPELL_RT_OFF_BALANCE, name='Off Balance', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=OFF_BALANCE_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                    base_points=OFF_BALANCE_PCT, die_sides=0, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_FIXED_PCT)],
    spell_icon_id=_ICON,
    notes=f'{_D4}, RT2: a whiffed charge: Ramtusk casts it on himself (triggered), +20% damage taken from every school '
          'for 4 s. No mechanic (never a stun his immunity strips). V RA_OFF_BALANCE (SV 399\'s state swirl).',
    raw_overrides=kit_raw('Off balance after a wild charge.', aura_text('Damage taken increased.'), instant=True,
                          SpellVisualID_1=RA_OFF_BALANCE, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- RT3 Spear Throw, RT6 the axe -------------------------------------------------------------------------------------

spear_hit_220605 = resolve_copy(
    SPELL_RT_SPEAR_HIT, 'Spear Throw', School.NORMAL, 'Struck by a Spearhide\'s spear.',
    f'{_D4}, RT3: every 8 s a Spearhide in turn throws at the holder (planted: a random player): a 5 yd circle at '
    'their feet, 2 s, 30% (heroic 50%) of the reference row, times the planted banner\'s 1.25 / 1.5, and Weakened (the '
    'registry, tag 791, Ramtusk the owner). Copy of the resolve spell (Physical).',
)

spear_look_220606 = spell(
    id=SPELL_RT_SPEAR_LOOK, name='Spear Throw', school=School.NORMAL, dispel=0, mechanic=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON,
    notes=f'{_D4}, RT3: the spear missile from the Spearhide to the circle\'s player (V RA_SPEAR, SV 11993: Throw '
          'Spear 54617\'s HumanSpear01 missile; never SV 862). Visual only; the circle (220605) is the hit.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=RA_SPEAR, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG, Speed=20.0),
)

# --- RT4 Thunderclap --------------------------------------------------------------------------------------------------

clap_bar_220607 = _bar(
    SPELL_RT_CLAP_BAR, 'Thunderclap', School.NORMAL, CLAP_CAST_MS, 'Ramtusk winds up a Thunderclap.',
    f'{_D4}, RT4: every 15 s from 8 s, the 2 s wind-up (Thunderclap 15548 gains a wind-up, S:584); the registry\'s '
    '10 yd circle (220608) resolves as it lands. Must land. Physical (stock 15548\'s school; R-1-A m1): a must-land '
    'bar never shares a school with his kickable bandage (Nature), so a kick never locks it. V RA_CLAP (SV 145).',
    visual=RA_CLAP, kickable=False,
)

clap_hit_220608 = resolve_copy(
    SPELL_RT_CLAP_HIT, 'Thunderclap', School.NATURE, 'Struck by Ramtusk\'s Thunderclap.',
    f'{_D4}, RT4: 10 yd round him as the wind-up lands: 30% (heroic 50%) of the reference row, times the planted '
    'banner\'s 1.25 / 1.5, Weakened and the 4 s slow (220609, the rider). The tank steps out too. The registry, tag '
    '792. Copy of the resolve spell (Nature, the stock Thunderclap\'s school).',
)

clap_slow_220609 = spell(
    id=SPELL_RT_CLAP_SLOW, name='Thunderclap', school=School.NATURE, dispel=0, mechanic=_MECHANIC_SNARE,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=SLOW_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DECREASE_SPEED,
                    base_points=-(SLOW_MOVE_PCT + 1), die_sides=1, mechanic=_MECHANIC_SNARE,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_FIXED_PCT)],
    spell_icon_id=_ICON,
    notes=f'{_D4}, RT4: the clap\'s rider on every player it hits: movement slowed 40% for 4 s (stock 10 s; S:584), '
          'the worst thing to carry into a Reclaim (the bots\' Pass never throws to a slowed player). Not '
          'dispellable (no dispel list).',
    raw_overrides=kit_raw('Movement slowed.', aura_text('Movement slowed.'), instant=True,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- RT5 heroic, the war band -----------------------------------------------------------------------------------------

healing_wave_220610 = _bar(
    SPELL_RT_HEALING_WAVE, 'Healing Wave', School.NATURE, WAVE_CAST_MS, 'Heals a fighter of the war band.',
    f'{_D4}, RT5 heroic: the War Band Totemic\'s 2.5 s cast every 10 s from 6 s at the lowest of the band (Ramtusk, '
    'the Spearhide, the Berserker, itself); a landed one heals 15% (220611). The expected interrupt (InterruptFlags '
    '15, silence; the descriptor\'s interrupt list, priority 2). V RA_HEAL (SV 58).',
    visual=RA_HEAL, kickable=True, target=TARGET_UNIT_TARGET_ANY, range_yd=40.0,
)

healing_wave_heal_220611 = _script_heal(
    spell_id=SPELL_RT_HEALING_WAVE_HEAL, name='Healing Wave', desc='Heals a fighter of the war band.',
    target=TARGET_UNIT_TARGET_ANY, range_yd=100.0,
    notes=f'{_D4}, RT5 heroic: a landed Healing Wave, 15% of the target\'s maximum health (the Totemic the caster).',
)

fixate_look_220617 = spell(
    id=SPELL_RT_FIXATE_LOOK, name='Fixate', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON,
    notes=f'{_D4}, RT5 heroic: the Berserker\'s mark on the holder he chases (V RA_FIXATE, SV 3239). Moved by the '
          'script with every pass; a dummy (the chase is DungeonKit::Chaser).',
    raw_overrides=kit_raw('Hunted by the War Band Berserker.', aura_text('The Berserker is after you.'),
                          instant=True, SpellVisualID_1=RA_FIXATE, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

berserker_swing_220618 = _script_hit(
    spell_id=SPELL_RT_BERSERKER_SWING, name='Berserker Swing', school=School.NATURE,
    desc='The War Band Berserker cuts down the banner\'s carrier.',
    notes=f'{_D4}, RT5 heroic: the Berserker\'s swing every 2 s (1.33 s under half health) at the holder he chases '
          '(nobody holding: his threat target): 30% of the reference row (the tank row on the tank), times the '
          'planted banner\'s 1.5. Ramtusk owns the percent (rule 2); the Berserker is the caster.',
)

# --- RT6 heroic, the fallen's jobs ------------------------------------------------------------------------------------

bandage_220612 = _bar(
    SPELL_RT_BANDAGE, 'Bind Wounds', School.NATURE, BANDAGE_CAST_MS, 'Ramtusk binds his own wounds.',
    f'{_D4}, RT6 heroic: with the Totemic dead, Ramtusk binds his wounds every 10 s (the first 5 s after): 2.5 s, '
    'kickable (InterruptFlags 15, silence; the interrupt list, priority 1); a landed one heals him 5% (220613). '
    'V RA_HEAL (SV 58).',
    visual=RA_HEAL, kickable=True,
)

bandage_heal_220613 = _script_heal(
    spell_id=SPELL_RT_BANDAGE_HEAL, name='Bind Wounds', desc='Ramtusk binds his own wounds.',
    notes=f'{_D4}, RT6 heroic: a landed bandage, 5% of his maximum health.',
)

axe_look_220614 = spell(
    id=SPELL_RT_AXE_LOOK, name='Axe Throw', school=School.NORMAL, dispel=0, mechanic=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON,
    notes=f'{_D4}, RT6 heroic: with the Spearhide dead, Ramtusk\'s axe missile at the holder (V RA_SPEAR_ALT_2, SV '
          '3962: Throw Axe 16075). Visual only; the circle (220615) is the hit.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=RA_SPEAR_ALT_2, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG, Speed=20.0),
)

axe_hit_220615 = resolve_copy(
    SPELL_RT_AXE_HIT, 'Axe Throw', School.NORMAL, 'Struck by Ramtusk\'s thrown axe.',
    f'{_D4}, RT6 heroic: the Spearhide\'s job falls to him: the spear\'s circle (5 yd at the holder\'s feet, 2 s, 50% '
    'times the planted 1.5, Weakened; tag 791) every 8 s. Copy of the resolve spell (Physical).',
)

frenzy_220616 = spell(
    id=SPELL_RT_FRENZY, name='Frenzy', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_MELEE_HASTE,
                    base_points=FRENZY_HASTE_PCT - 1, die_sides=1, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded=_FIXED_PCT)],
    spell_icon_id=_ICON,
    notes=f'{_D4}, RT6 heroic: with the Berserker dead, Ramtusk frenzies for the rest of the fight: +30% attack speed '
          '(and the script\'s Reclaim every 9 s). Not dispellable (no Enrage dispel type). V RA_FRENZY (SV 870).',
    raw_overrides=kit_raw('Ramtusk frenzies.', aura_text('Attack speed increased.'), instant=True,
                          SpellVisualID_1=RA_FRENZY, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)
