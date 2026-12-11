"""
Razorfen Kraul build D6, Agathelos the Raging (4422), normal and heroic
(.agents/plans/razorfen-kraul-build/razorfen-kraul-build.HANDOFF.md s3.5 D6 digest, s3.6, s3.9 row 7, s7 #14, #24, #28,
#29; build spec docs/dungeons/razorfen-kraul-rework.md "Agathelos the Raging", S:782-917, rulings 21-23). WP-D6 owns
this file: its spells sit in kSpellsAgathelos 220670-220709 (modules/mod-dungeon-bosses
src/RazorfenKraul/RazorfenKraulRework.h); AgathelosLogic.h names the same ids at the same offsets
(lib/test_razorfen_kraul_agathelos.py pins both sides). No creature of his own.

- 4422 Agathelos the Raging: WP-S0's binding (boss_binding: boss_agathelos_the_raging_rework, SmartAI off, the s3.6
  normal HealthModifier 87.50 for 70,000, immunity 1977, INSTANCE_BIND with both assist flags, detection 12). Faction
  16, DamageModifier 1.7 and BaseAttackTime 2000 stay stock (his melee is stock; Rampage hastes it). Heroic 336,000
  (R3) is WP-H's. His spawn 87486 stays in the pen with its stock patrol (path 874860): the script turns the patrol
  off when the Ward Keepers' door opens (SetData(1, 0), s7 #14 A) and walks him to the hall center (2081, 1995,
  s7 #24 A), so no spawn SQL. His stock text group 0 ("%s goes into a frenzy!", type 16) stays: the 25% enrage uses it.

Spells. The hits are script hits (an exact amount, DungeonKit::RefFlatOn: the tank row on the tank, the boss the
caster), Nature so armor never bends a percent; the bleed is the kit's spell_dungeon_refflat_periodic (Physical, a
bleed: armor does not apply). Every damage spell ignores caster modifiers (rule 2). Nothing is kickable: both bars
must land (InterruptFlags 0; the kit's BarLatch retries a lost one).

  220670  Seething              AT1 every 3 s: 1% (heroic 2%) per full 20 Rage to everyone (script hit)
  220671  Rampage               AT2 at 100 Rage, on him: 10 s of 50% faster attacks (V AT_RAMPAGE, AT_RAGE_GLOW)
  220672  Rampage               AT2 at 100 Rage: 30% +10 a repeat, cap 50 (heroic 40% +20, no cap) to all (script hit)
  220673  Frenzy                AT1 from 25%: the Rage fills twice as fast (shown on him, V AT_RAGE_GLOW)
  220674  Gore                  AT3 the 3 s bar (must land)
  220675  Gore                  AT3 everyone in the 4 yd circle: 40% (heroic 60% +50% a stack), double when marked
  220676  Gore                  AT3 the bleed: 3% a second for 6 s (refflat periodic, both difficulties)
  220677  Gore                  AT3 the lunge trail on him (V AT_GORE_LUNGE)
  220678  Tusk Sweep            AT4 the 2.5 s bar (must land)
  220679  Tusk Sweep            AT4 a share: 60% (heroic 120%) split evenly, each share double when marked (heroic
                                     +50% a stack)
  220680  Tusk Sweep            AT4 the swing on him (V AT_SWEEP)
  220681  Left for Dead         AT5 normal: 25 s, taken attacks deal double and spend no Rage
  220682  Left for Dead         AT5 heroic: permanent, a stack per taken attack (+50% each)
  220683  Knocked Down          AT5 2 s with each mark (a stun)
  220684-220709 spare.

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
from lib.dsl.registry import creature_template_columns, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    aura_text,
    boss_binding,
    boss_emote,
    kit_raw,
    self_visual,
)
from ._visuals import AT_GORE_BLEED, AT_GORE_HIT, AT_GORE_LUNGE, AT_LFD, AT_RAGE_GLOW, AT_RAMPAGE, AT_SWEEP

_D6 = 'Razorfen Kraul build WP-D6 (Agathelos the Raging)'

# --- ids (AgathelosLogic.h AgathelosSpells: the same names at the same offsets) ---------------------------------------

AGATHELOS_THE_RAGING = 4422

SPELL_AT_SEETHING = 220670
SPELL_AT_RAMPAGE = 220671
SPELL_AT_RAMPAGE_HIT = 220672
SPELL_AT_FRENZY = 220673
SPELL_AT_GORE_BAR = 220674
SPELL_AT_GORE_HIT = 220675
SPELL_AT_GORE_BLEED = 220676
SPELL_AT_LUNGE_LOOK = 220677
SPELL_AT_SWEEP_BAR = 220678
SPELL_AT_SWEEP_HIT = 220679
SPELL_AT_SWEEP_LOOK = 220680
SPELL_AT_LEFT_FOR_DEAD = 220681
SPELL_AT_LEFT_FOR_DEAD_H = 220682
SPELL_AT_KNOCKDOWN = 220683
SPELLS_USED = 14

# --- numbers (AgathelosLogic.h Tune; the test pins them) --------------------------------------------------------------

RAMPAGE_HASTE_MS = 10000            # Tune::kRampageHasteMs
RAMPAGE_HASTE_PCT = 50              # Tune::kRampageHastePct
GORE_WARN_MS = 3000                 # Tune::kGoreWarnMs
SWEEP_WARN_MS = 2500                # Tune::kSweepWarnMs
BLEED_MS = 6000                     # Tune::kBleedMs
BLEED_TICK_MS = 1000                # Tune::kBleedTickMs
BLEED_HUNDREDTHS = (300, 300)       # Tune::kBleedPctPerSec 3% a tick, normal and heroic (EffectMiscValueB)
MARK_MS = 25000                     # Tune::kMarkMs
KNOCKDOWN_MS = 2000                 # Tune::kKnockdownMs
STACK_CEILING = 255                 # Tune::kStackCeiling

# --- texts (creature_text 4422; AgathelosLogic.h AgathelosTexts; the Build spec's texts). Group 0 is the stock frenzy
# emote (kept, never deleted). The hand rev rev_agathelos_the_raging_razorfen_kraul.sql carries
# creature_text_sql(AGATHELOS_THE_RAGING, TEXTS, TEXT_COMMENT) verbatim (the DT test checks it).

TEXTS = [
    boss_emote(1, '%s lowers his tusks.'),
    boss_emote(2, '%s swings his head wide!'),
    boss_emote(3, '%s goes on a rampage!'),
]
TEXT_COMMENT = 'Agathelos the Raging (Razorfen Kraul build D6)'

# --- engine values (SharedDefines.h) ----------------------------------------------------------------------------------

_DMG_CLASS_MAGIC = 1
_MECHANIC_STUN = 12
_MECHANIC_BLEED = 15
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000  # the bars every 20 s leave his swing timer alone
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000

_SCRIPT_EXACT = f'{_D6}: an exact amount from the script (CastCustomSpell base point 0, DungeonKit::RefFlatOn)'
_SCRIPT_REFFLAT = (f'{_D6}: a percent of reference health in hundredths, set per tick by the kit\'s '
                   'spell_dungeon_refflat_periodic')
_FIXED_PCT = f'{_D6}: a flat percent modifier, not a damage value'
_REFFLAT_PERIODIC = 'spell_dungeon_refflat_periodic'

_ICON = 1


# --- helpers ----------------------------------------------------------------------------------------------------------

def _script_hit(*, spell_id: int, name: str, desc: str, notes: str, visual: int = 0):
    """A Nature hit whose amount the script sets (the Aggem / Dire Maul _script_hit pattern): single target, no threat,
    always hits, cannot crit, ignores the caster's modifiers and line of sight."""
    raw = kit_raw(desc, instant=True, AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION | ATTR1_NO_THREAT,
                  AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT,
                  AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
                  AttributesEx4=ATTR4_NO_CAST_LOG, DefenseType=_DMG_CLASS_MAGIC)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)],
        spell_icon_id=_ICON, notes=notes, raw_overrides=raw,
    )


def _bar(spell_id: int, name: str, cast_ms: int, desc: str, notes: str):
    """A must-land bar: a no-effect cast (DUMMY on the caster), never kickable, leaving his swing timer alone."""
    return spell(
        id=spell_id, name=name, school=School.NORMAL, cast_time_ms=cast_ms, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=_ICON, notes=notes,
        raw_overrides=kit_raw(desc, InterruptFlags=0, PreventionType=0, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS, AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _mark(spell_id: int, heroic: bool):
    which = 'heroic' if heroic else 'normal'
    extra = {'CumulativeAura': STACK_CEILING} if heroic else {}
    return spell(
        id=spell_id, name='Left for Dead', school=School.NORMAL, dispel=0, mechanic=0,
        attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=-1 if heroic else MARK_MS,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=_ICON,
        notes=f'{_D6}, AT5 ({which}): every player a Gore or a Tusk Sweep hits is marked (the tank never by his own '
              'Sweep; s7 #28 A: the tank is marked only by a Gore). A dummy the script reads: '
              + ('heroic: permanent, the script sets its counter to the taken attacks (+50% of the base per stack on '
                 'every later Gore or Sweep share; no cap: the client counter tops at 255, logged). A marked taker '
                 'still spends Rage. '
                 if heroic else 'normal: 25 s; a marked taker takes double and spends no Rage. ')
              + 'Not dispellable (Dispel 0). V AT_LFD (the shipped cursed head State, SV 90506) [unverified]. Dropped '
              'on a map change; cleared at every end of the pull.',
        raw_overrides=kit_raw('Gored and left for dead.', aura_text('Left for dead. Taking his attacks hurts more.'),
                              instant=True, SpellVisualID_1=AT_LFD, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                              AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP, **extra),
    )


# --- the boss ---------------------------------------------------------------------------------------------------------

agathelos_the_raging_4422 = creature_template_columns(AGATHELOS_THE_RAGING, **boss_binding(AGATHELOS_THE_RAGING))

# --- AT1 Rage: Seething and the 25% Frenzy ----------------------------------------------------------------------------

seething_220670 = _script_hit(
    spell_id=SPELL_AT_SEETHING, name='Seething', desc='His rage scalds everyone near.',
    notes=f'{_D6}, AT1: every 3 s, 1% (heroic 2%) of the reference row per full 20 Rage on his bar to every player of '
          'the fight (the tank row on the tank). Unavoidable, no Weakened: a healer check that grows with the bar. '
          'Agathelos is the caster.',
)

frenzy_220673 = spell(
    id=SPELL_AT_FRENZY, name='Frenzy', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON,
    notes=f'{_D6}, AT1: below 25% his Rage fills at 8 a second instead of 4 (the script reads its own state; this '
          'aura only shows it, with the stock frenzy emote, text group 0). Not dispellable, not purgeable. The frenzy '
          'red tint (V AT_RAGE_GLOW, SV 870). Removed at every end of the pull.',
    raw_overrides=kit_raw(aura_text('Enraged. His rage builds faster.'), aura_text('Enraged. His rage builds faster.'),
                          instant=True, SpellVisualID_1=AT_RAGE_GLOW, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- AT2 Rampage ------------------------------------------------------------------------------------------------------

rampage_220671 = spell(
    id=SPELL_AT_RAMPAGE, name='Rampage', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=RAMPAGE_HASTE_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_MELEE_HASTE,
                    base_points=RAMPAGE_HASTE_PCT - 1, die_sides=1, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded=_FIXED_PCT)],
    spell_icon_id=_ICON,
    notes=f'{_D6}, AT2: his Rage bar full (100): 10 s of 50% faster melee on himself, the bar resets to 0, and the '
          'Rampage hit (220672) lands on everyone. Melee only: the bars are never hasted. Not dispellable, not '
          'purgeable. The Rampage ring (V AT_RAMPAGE, SV 879) in slot 1 and the red tint (AT_RAGE_GLOW, SV 870) in '
          'slot 2 [unverified: two slots together].',
    raw_overrides=kit_raw(aura_text('Rampaging. Attacks faster.'), aura_text('Rampaging. Attacks faster.'),
                          instant=True, SpellVisualID_1=AT_RAMPAGE, SpellVisualID_2=AT_RAGE_GLOW,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

rampage_hit_220672 = _script_hit(
    spell_id=SPELL_AT_RAMPAGE_HIT, name='Rampage', desc='He goes on a rampage.',
    notes=f'{_D6}, AT2: at 100 Rage, to every player of the fight: 30% of the reference row, +10 for each Rampage in '
          'a row with no taken attack between them, at most 50% (heroic 40%, +20 each, no cap and no reset: ruling '
          '22). The tank row on the tank. Unavoidable: the fight\'s wipe clock when nobody takes the attacks.',
)

# --- AT3 Gore ---------------------------------------------------------------------------------------------------------

gore_bar_220674 = _bar(
    SPELL_AT_GORE_BAR, 'Gore', GORE_WARN_MS, 'Lowers his tusks to charge.',
    f'{_D6}, AT3: the 3 s bar every 20 s from 8 s (heroic from 50%: the Sweep rides it). The script marks a 4 yd '
    'circle 10-15 yd away (a Soak, the bots\' tag 810 / heroic 812) and lunges through it as the bar lands (the kit\'s '
    'LaneCharge). Must land: not kickable (InterruptFlags 0); a lost bar retries.',
)

gore_hit_220675 = _script_hit(
    spell_id=SPELL_AT_GORE_HIT, name='Gore', desc='Gored by a charging boar.', visual=AT_GORE_HIT,
    notes=f'{_D6}, AT3: every player in the 4 yd circle as the bar lands: 40% of the reference row, double while '
          'marked (normal), or 60% +50% of that per Left for Dead stack (heroic); the tank row on the tank. Everyone '
          'hit is marked and knocked down. The impact (V AT_GORE_HIT, SV 39).',
)

gore_bleed_220676 = spell(
    id=SPELL_AT_GORE_BLEED, name='Gore', school=School.NORMAL, dispel=0, mechanic=_MECHANIC_BLEED,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=BLEED_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_points=BLEED_HUNDREDTHS[0],
                    die_sides=0, amplitude=BLEED_TICK_MS, mechanic=_MECHANIC_BLEED,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_SCRIPT_REFFLAT)],
    spell_icon_id=_ICON,
    notes=f'{_D6}, AT3: each Gore taker bleeds 3% of the reference row a second for 6 s '
          '(spell_dungeon_refflat_periodic: hundredths in the base points, heroic in EffectMiscValueB, the same), the '
          'tank row on the tank. A bleed (Mechanic 15): armor does not apply; not dispellable. V AT_GORE_BLEED (SV '
          '376) [unverified]. Removed at every end of the pull.',
    raw_overrides=kit_raw('Bleeding from a gore wound.', aura_text('Bleeding.'), instant=True,
                          SpellVisualID_1=AT_GORE_BLEED, EffectMiscValueB_1=BLEED_HUNDREDTHS[1],
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
scripted_by(gore_bleed_220676, _REFFLAT_PERIODIC)

lunge_look_220677 = self_visual(
    SPELL_AT_LUNGE_LOOK, 'Gore', AT_GORE_LUNGE,
    f'{_D6}, AT3: the lunge trail and dust on him as he charges through the circle (V AT_GORE_LUNGE, SV 11183). Visual '
    'only.',
)

# --- AT4 Tusk Sweep ---------------------------------------------------------------------------------------------------

sweep_bar_220678 = _bar(
    SPELL_AT_SWEEP_BAR, 'Tusk Sweep', SWEEP_WARN_MS, 'Swings his head wide.',
    f'{_D6}, AT4: the 2.5 s bar every 20 s from 18 s (heroic from 50%: with each Gore). The script marks a 3 yd circle '
    'on the tank (or 5 yd before him; a Soak of 2 holding the tank\'s facing, s7 #29 A, tag 811 / heroic 813). Must '
    'land: not kickable (InterruptFlags 0); a lost bar retries.',
)

sweep_hit_220679 = _script_hit(
    spell_id=SPELL_AT_SWEEP_HIT, name='Tusk Sweep', desc='Caught by a sweep of his tusks.',
    notes=f'{_D6}, AT4: 60% (heroic 120%) of the reference row split evenly between the players in the circle as the '
          'bar lands, each share double while its taker is marked (heroic +50% per stack); the tank row on the tank. '
          'The tank alone takes it all and spends no Rage; every other taker is marked and knocked down.',
)

sweep_look_220680 = self_visual(
    SPELL_AT_SWEEP_LOOK, 'Tusk Sweep', AT_SWEEP,
    f'{_D6}, AT4: the swing on him as the Sweep lands (V AT_SWEEP, SV 219: Cleave\'s). Visual only.',
)

# --- AT5 Left for Dead ------------------------------------------------------------------------------------------------

left_for_dead_220681 = _mark(SPELL_AT_LEFT_FOR_DEAD, heroic=False)
left_for_dead_heroic_220682 = _mark(SPELL_AT_LEFT_FOR_DEAD_H, heroic=True)

knockdown_220683 = spell(
    id=SPELL_AT_KNOCKDOWN, name='Knocked Down', school=School.NORMAL, dispel=0, mechanic=_MECHANIC_STUN,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=KNOCKDOWN_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_STUN, base_points=0,
                    mechanic=_MECHANIC_STUN, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON,
    notes=f'{_D6}, AT5: 2 s with each mark (normal and heroic): a stun (Mechanic 12), so stun breakers work. Not '
          'dispellable.',
    raw_overrides=kit_raw('Knocked down.', aura_text('Knocked down.'), instant=True, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
