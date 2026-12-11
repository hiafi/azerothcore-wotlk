"""
The Blackfathom Deeps hard mode item effects (the Blackfathom Deeps gear stage, BFDG-HM; HANDOFF section 4.3; designer
text: docs/dungeons/blackfathom-deeps-rework.md ## Loot, "Hard mode: Aku'mai, The Void", approved, ruling 58):
Void-touched Fang, Cloak of Dark Protection and Vial of Clean Water. The items are blackfathom_deeps_hard_mode.py; the
list effects are blackfathom_deeps_effects.py (BFDG-FX).

Every damage, heal and absorb number is potency (user rule: everything on potency), so nothing in the scripts sizes a
hit. A number that grows with the item level is `scale="budget"` on its item: every tier above the hard mode ladder's
71 carries its own copies (lib/item_spell_copies.py) of the item spell and of every spell it reaches (a trigger spell,
a `$<id>` token or a `pot_text()` in its text), and the scripts cast their tier's copy (ItemSpellCopies::Resolve). A
percent, a radius, a duration or a cooldown never grows (G16 A): Shadow Seep's 1% a stack is the same on every tier,
so the Fang is one spell family for every tier (no copies). The Cloak's absorb and the Vial's heal grow, so both are
scaled: each tier's Use is its own copy with its own cooldown (G17 A). The scripts are modules/mod-dungeon-bosses
src/BlackfathomDeeps/blackfathom_deeps_hard_mode_items.cpp (ids mirrored in BlackfathomDeepsHardModeItemsLogic.h). No
creature: the pool is a ground look (a dynobject with a stock look), so creature 301371 stays spare.

Ids: the `blackfathom_deeps_items` reservation 218760-218859 (source/ids.yaml); the hard mode items take 218800-218829,
this file 218800-218807.

  218800  Void-touched Fang        Equip: a passive DUMMY proc aura. Landed harmful magic and none class spells (no
                                   periodic tick), damage type, hit phase (U12 A), 30%, 2 sec internal cooldown.
                                   spell_bfd_item_void_touched_fang: the wearer's own spell (not an item's), the target
                                   alive, attackable, in combat, not under a breakable crowd control, never player
                                   side; then one roll per cast; then 218801 on the target. One spell for every tier.
  218801  Shadow Seep              the debuff on the target, 10 sec: the wearer's spells deal 1% more damage to it a
                                   stack (MOD_DAMAGE_FROM_CASTER, family 0, per caster), up to 3 stacks (CumulativeAura
                                   3); each proc adds a stack and refreshes the duration (the engine's own stacking).
  218802  Cloak of Dark Protection Equip: a passive DUMMY aura, effect 1 amount 35 = the health threshold in percent.
                                   spell_proc: any damage taken (melee, spells, periodic ticks; TRIGGERED_CAN_PROC),
                                   100%, no phase mask. spell_bfd_item_cloak_of_dark_protection: the wearer alive and
                                   below the threshold after the hit, and no Darkness Spent (218804); then the wearer
                                   gets 218804 and casts the tier's 218803 on itself. Scaled (budget).
  218803  Dark Protection          8 sec on the wearer: SCHOOL_ABSORB every school, base potency 285 (an absorb, no
                                   spell power, rebase exempt: about 3,020 on the 71 tier).
  218804  Darkness Spent           120 sec on the wearer (the "once every 2 min"): a visible debuff marker; while it
                                   lasts the cloak cannot wrap the wearer. One spell for every tier.
  218805  Clean Water              Use (2 min, off the GCD): 10 sec on the wearer, a visible DUMMY marker (the
                                   APPLY_AURA bots need, G14 A), and TRIGGER_SPELL 218806 on the wearer. Pure data.
                                   Scaled (budget): each tier its own Use, cooldown and pool.
  218806  Cleansing Pool           the pool: a 10 sec, 8 yd ground zone at the wearer's feet at the Use (TARGET_DEST_
                                   CASTER / TARGET_DEST_DYNOBJ_ALLY: fixed, it never follows), PERIODIC_TRIGGER_SPELL
                                   every 2 sec on each ally inside: 218807. spell_bfd_item_cleansing_pool keeps only the
                                   wearer's group or raid members (players, the wearer included), alive, not charmed,
                                   in sight of the pool.
  218807  Cleansing Pool           the tick, cast by the wearer on the ally: a heal, spell power potency 13 (heal, T 2
                                   sec), and a SCRIPT_EFFECT: spell_bfd_item_cleansing_pool_wash removes one stack of
                                   one harmful Magic, Poison or Disease aura (picked at random among the eligible ones,
                                   as a dispel picks), whatever the wearer's class. IGNORE_LINE_OF_SIGHT (the pool's
                                   sight decides), ALLOW_CAST_WHILE_DEAD (a pool poured before the wearer died still
                                   works).
  218808-218829  spare

**Sizing** (the Zul'Gurub hard mode method, G-1 C, as Razorfen Kraul's, Wailing Caverns' and Dire Maul's): an effect
is worth HARD_MODE_EFFECT_BUDGET (1.5) times the stat budget the 0.7 effect discount took off its item: 0.3 x the 71
Epic item's full stat points (79.66 x the slot multiplier: 0.5625 for the one-hander, the cloak and the trinket) x 0.1%
of output a point. So 2.0% of output on all three: about 54 DPS of 2,700, about 81 HPS of 4,000, about 25 a second of
a tank's incoming 1,250 a second (before armor; the tank trinket pass's boss).
- Void-touched Fang: 1% a stack, 30% a damaging cast with a 2 sec internal cooldown, at 2/3 damaging casts a second:
  a proc every 7 sec on average, 3 stacks most of the time, 2.08 stacks on average (exact for a steady cast rate: the
  stack after each proc is a Markov chain, the gaps an internal cooldown plus an exponential wait), so 2.08% more spell
  damage on the Seeped target, about 1.03 times the budget. Ramp from 0 takes 3 procs (about 21 sec).
- Cloak of Dark Protection: one Dark Protection every 2 min at most, about 3,020 absorbed on the 71 tier (25.2 a
  second x 120 sec), about 1.0 times the budget if it rings every lockout; it rings only when the tank drops below
  35%, so it pays less on an easy fight and exactly when it matters (the Ringside Bell's reasoning).
- Vial of Clean Water: 5 ticks (10 sec at 2 sec) on about 3 allies (an 8 yd pool in a 5 player group, ranged spread),
  15 heals of about 627 at 1,160 spell power, about 9,400 a Use, about 78 HPS over the 2 min cooldown, about 0.97 times
  the budget. The cleanse is on top (Waking Light's dispel was not budgeted either).
The numbers are in the STAGE-BFDG-HM report; lib/test_blackfathom_deeps_hard_mode_items.py recomputes them from the
data.

Rules (HANDOFF section 4): the Seep reaches enemies already in combat only, never one under a crowd control damage
breaks, never a player side unit; a cast rolls once (the script's CastStamp guard, filters first); item auras get no
Proc Chance; every payout carries SUPPRESS_CASTER_PROCS (and NO_REFLECTION where it lands on an enemy), so none feeds a
proc. The pool reaches the wearer's group or raid members only, alive, never a hostile or a mind-controlled unit.
Nothing is cast inside an aura removal: the Cloak casts from its proc handler (the Ringside Bell's shape), the pool's
ticks are the engine's own periodic trigger. Shadow Seep and the Haunted set's Soul Rend 205703 are both
MOD_DAMAGE_FROM_CASTER from the same caster: Unit::SpellDamageBonusTaken multiplies them (1.03 x 1.05 at full stacks);
against the boss's other damage taken debuffs the Seep is its own multiplier (Systems.md section 7). Auto attacks have
no spell, so the Seep never raises them (harmless on a caster dagger). Name twins (allowed; nothing shared with the
build): Aku'mai's hard mode Shadow Seep and Dark Protection, her Cleansing Pools. None of the looks were checked in
game.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import pot_text, procs_on, scripted_by, spell

_TEXT_MASKS = {
    'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '',
    'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712190,
}

# Implicit targets (SharedDefines.h Targets)
_TARGET_UNIT_CASTER = 1
_TARGET_UNIT_TARGET_ENEMY = 6
_TARGET_DEST_CASTER = 18
_TARGET_UNIT_TARGET_ALLY = 21
_TARGET_DEST_DYNOBJ_ALLY = 29

_ATTR0_PASSIVE = 0x00000040
_ATTR0_ALLOW_CAST_WHILE_DEAD = 0x00800000
_ATTR0_AURA_IS_DEBUFF = 0x04000000
_ATTR0_NO_IMMUNITIES = 0x20000000
_ATTR0_NO_AURA_CANCEL = 0x80000000
_ATTR1_NO_REFLECTION = 0x00000080
_ATTR2_IGNORE_LINE_OF_SIGHT = 0x00000004
_ATTR3_SUPPRESS_CASTER_PROCS = 0x00010000
_ATTR3_SUPPRESS_TARGET_PROCS = 0x00020000

_DMG_CLASS_MAGIC = 1
_SCHOOL_MASK_ALL = 127

# spell_proc (SpellMgr.h)
_PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_NEG = 0x00001000
_PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x00010000
_PROC_FLAG_TAKEN_DAMAGE = 0x00100000
_PROC_SPELL_TYPE_DAMAGE = 0x1
_PROC_SPELL_PHASE_HIT = 0x2
_PROC_HIT_NORMAL_OR_CRITICAL = 0x1 | 0x2
_PROC_ATTR_TRIGGERED_CAN_PROC = 0x2

# Landed harmful magic and none class spells, no periodic tick (0x11000; the Jawbone of the Risen Crone's and the Eye
# of Immol'thar's mask): "your damaging spells" (U12 A).
_HARMFUL_SPELLS = _PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG | _PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_NEG

# Stock looks and icons, read from Spell.dbc by spell (none checked in game yet).
_ICON_SHADOW_EMBRACE = 2209     # Shadow Embrace 32385 (a shadow clinging to the target)
_SV_SHADOW_WARD = 343           # Shadow Ward 6229 (a dark ward on the caster)
_ICON_SHADOW_WARD = 207         # Shadow Ward 6229
_ICON_DARK_PACT = 154           # Dark Pact 18220 (the darkness drawn out: the lockout)
_SV_GIFT_OF_THE_WATER_SPIRIT = 7797     # Gift of the Water Spirit 30874 (a water splash on the drinker)
_ICON_GIFT_OF_THE_WATER_SPIRIT = 2011   # Gift of the Water Spirit 30874
_SV_WATER_NOVA = 10404          # Water Nova 38237: its persistent area kit is a water splash at the base (the pool)
_ICON_WATER_NOVA = 193          # Water Nova 38237
_SV_PURIFY = 312                # Purify 1152 (a cleansing sparkle on the ally)
_ICON_PURIFY = 300              # Purify 1152

# G-1 C (Zul'Gurub, user 2026-12-03): every hard mode effect is worth 1.5 times the stat budget its 0.7 discount
# removed (module docstring, Sizing).
HARD_MODE_EFFECT_BUDGET = 1.5

# Void-touched Fang (G11 A, G16 A)
_FANG_CHANCE, _FANG_ICD_MS = 30.0, 2000           # "a short internal cooldown" (module docstring, Sizing)
_SEEP_MS = 10000                # the doc: "for 10 sec"
_SEEP_PCT = 1                   # a stack: 1 / 2 / 3% (G16 A: every tier)
_SEEP_STACKS = 3                # the doc: "stacking 3 times"
# Cloak of Dark Protection (G12 A)
_CLOAK_THRESHOLD_PCT = 35       # the doc: "falling below 35% health"
_DARK_PROTECTION_MS = 8000      # the doc: "for 8 sec"
_DARK_PROTECTION_POTENCY = 285.0  # base potency (absorb, rebase exempt): about 3,020 on the 71 tier
_DARKNESS_SPENT_MS = 120000     # the doc: "Once every 2 min"
# Vial of Clean Water (G13 A, G14 A)
_VIAL_COOLDOWN_MS = 120000      # the doc: "2 min cooldown"
_POOL_MS = 10000                # the doc: "for 10 sec"
_POOL_RADIUS = 8.0              # G13 A: 8 yd (the doc gives none)
_POOL_TICK_MS = 2000            # the doc: "every 2 sec"
_POOL_HEAL_POTENCY = 13.0       # a tick (heal, T 2 sec): about 627 at 1,160 spell power


def _raw(desc: str = '', aura_desc: str = '', spell_level: int = 0, **more) -> dict:
    return {'SpellClassSet': 0, 'EquippedItemClass': -1, 'SpellLevel': spell_level, 'CastingTimeIndex': 1,
            'Description_Lang_enUS': desc, 'AuraDescription_Lang_enUS': aura_desc, **_TEXT_MASKS, **more}


def _equip_aura(spell_id: int, name: str, school: int, effect: Effect, desc: str, icon: int, notes: str, *,
                proc_type_mask: int, proc_chance: int) -> object:
    """A passive Equip aura on the wearer (an item's equip spell) with one effect and its proc columns."""
    return spell(
        id=spell_id, name=name, school=school, attributes=_ATTR0_PASSIVE, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=[effect], spell_icon_id=icon, notes=notes,
        raw_overrides=_raw(desc, ProcTypeMask=proc_type_mask, ProcChance=proc_chance),
    )


# =====================================================================================================================
# Hard mode: Aku'mai, The Void

# --- Void-touched Fang (dagger, Equip) -------------------------------------------------------------------------------

shadow_seep_218801 = spell(
    id=218801, name='Shadow Seep', school=School.SHADOW, attributes=_ATTR0_AURA_IS_DEBUFF, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=_SEEP_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_FROM_CASTER, base_points=_SEEP_PCT - 1,
                    implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_SHADOW_EMBRACE,
    notes='Blackfathom Deeps hard mode, Void-touched Fang: Shadow Seep, cast by the wearer (triggered) from '
          'spell_bfd_item_void_touched_fang on the enemy its damaging spell hit. MOD_DAMAGE_FROM_CASTER +1% a stack '
          '(BasePoints 0 + DieSides 1), family 0: every spell of the caster and every tick, read live '
          '(Unit::SpellDamageBonusTaken; AuraEffect::IsAffectedOnSpell passes every spell for family 0; the Haunted '
          'Soul Rend 205703 shape); per caster, so it never counts another player\'s spells. Auto attacks carry no '
          'spell and never gain. CumulativeAura 3: each proc adds a stack and refreshes the duration '
          '(Aura::ModStackAmount; at 3 it only refreshes). 10 s. The same percent on every tier (G16 A): one spell. A '
          'debuff with no dispel type. NO_REFLECTION, SUPPRESS_CASTER_PROCS and SUPPRESS_TARGET_PROCS: applying it '
          'feeds no proc. Aku\'mai\'s own Shadow Seep (the build\'s hard mode) is another spell: nothing shared. Look: '
          'stock Shadow Embrace icon 2209.',
    raw_overrides=_raw('Your spells deal $s1% more damage to the target. Stacks up to $u times.',
                       'Taking $s1% more damage from the caster\'s spells.', spell_level=1, CumulativeAura=_SEEP_STACKS,
                       AttributesEx=_ATTR1_NO_REFLECTION,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS | _ATTR3_SUPPRESS_TARGET_PROCS),
)

void_touched_fang_218800 = _equip_aura(
    218800, 'Void-touched Fang', School.SHADOW,
    Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, implicit_target_a=_TARGET_UNIT_CASTER),
    'Your damaging spells have a chance to leave Shadow Seep on the target, raising the damage your spells deal to it '
    f'by $218801s1% for $218801d, stacking up to {_SEEP_STACKS} times.',
    _ICON_SHADOW_EMBRACE,
    'Blackfathom Deeps hard mode, Void-touched Fang (Aku\'mai, The Void, Intellect dagger), the Equip: a passive aura '
    'with a proc (G11 A). Effect 1 DUMMY, no number. spell_proc: landed harmful magic and none class spells (0x11000, '
    'no periodic tick), damage type, hit phase (U12 A: a damage over time\'s application with no initial hit does not '
    'roll), normal or critical, 30%, 2 s internal cooldown: at 2/3 damaging casts a second, a proc every 7 s on '
    'average. spell_bfd_item_void_touched_fang: the wearer\'s own spell, never an item\'s; the target alive, '
    'attackable, in combat, not under a crowd control damage breaks and never player side; then one roll per cast (a '
    'multi-target spell leaves one stack); then 218801 on the target. Item auras get no Proc Chance. No number grows '
    '(G16 A): one spell for every tier.',
    proc_type_mask=_HARMFUL_SPELLS, proc_chance=int(_FANG_CHANCE),
)
procs_on(void_touched_fang_218800, proc_flags=_HARMFUL_SPELLS, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=_FANG_CHANCE,
         cooldown_ms=_FANG_ICD_MS)
scripted_by(void_touched_fang_218800, 'spell_bfd_item_void_touched_fang')

# --- Cloak of Dark Protection (cloak, Equip) -------------------------------------------------------------------------

darkness_spent_218804 = spell(
    id=218804, name='Darkness Spent', school=School.SHADOW,
    attributes=_ATTR0_AURA_IS_DEBUFF | _ATTR0_NO_IMMUNITIES | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_DARKNESS_SPENT_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_DARK_PACT,
    notes='Blackfathom Deeps hard mode, Cloak of Dark Protection: the lockout ("Once every 2 min"), cast by the wearer '
          'on itself (triggered) from spell_bfd_item_cloak_of_dark_protection when the cloak wraps it. 120 s, a '
          'visible DUMMY marker: while it lasts the cloak cannot wrap the wearer (G12 A, the tank trinket lockout: the '
          'Ringside Bell\'s Ringing Ears). AURA_IS_DEBUFF and NO_AURA_CANCEL (no right-click); no dispel type '
          '(nothing dispels it); NO_IMMUNITIES (an immune wearer still gets it, and an immunity that purges harmful '
          'effects cannot strip it). One spell for every tier (no text names its id, so no tier copies it). '
          'SUPPRESS_CASTER_PROCS. Look: stock Dark Pact icon 154.',
    raw_overrides=_raw('Your Cloak of Dark Protection cannot wrap you.', 'Your Cloak of Dark Protection cannot wrap '
                       'you.', spell_level=1, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

dark_protection_218803 = spell(
    id=218803, name='Dark Protection', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_DARK_PROTECTION_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.SCHOOL_ABSORB, misc_value=_SCHOOL_MASK_ALL,
                    rebase_exempt=True,  # scales with item level, not the potency rebase (the Ringside Bell's shape)
                    base_potency=_DARK_PROTECTION_POTENCY, potency_kind='absorb',
                    implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_SHADOW_WARD,
    notes='Blackfathom Deeps hard mode, Cloak of Dark Protection: the absorb, cast by the wearer on itself (triggered) '
          'from spell_bfd_item_cloak_of_dark_protection. 8 s, absorbs every school, base potency 285 (an absorb, no '
          'spell power, rebase exempt: about 3,020 on the 71 tier; the tier copies scale it). A plain absorb: it '
          'stacks with other shields and soaks in the engine\'s absorb order (AbsorbAuraOrderPred). No dispel type '
          '(an enemy cannot purge it). Visible, not passive. SUPPRESS_CASTER_PROCS. Aku\'mai\'s own Dark Protection '
          '(the build\'s hard mode) is another spell: nothing shared. Look: stock Shadow Ward 6229 (SV 343, icon '
          '207).',
    raw_overrides=_raw('Absorbs {pot1} damage.', 'Absorbs {pot1} damage.', spell_level=1,
                       SpellVisualID_1=_SV_SHADOW_WARD, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

cloak_of_dark_protection_218802 = spell(
    id=218802, name='Cloak of Dark Protection', school=School.SHADOW, attributes=_ATTR0_PASSIVE, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=_CLOAK_THRESHOLD_PCT - 1,
                    implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_SHADOW_WARD,
    notes='Blackfathom Deeps hard mode, Cloak of Dark Protection (Aku\'mai, The Void, Strength tank cloak), the Equip '
          '(G12 A, the Gnomeregan "drops you below 35%" shape): a passive DUMMY aura, effect 1 amount 35 = the health '
          'threshold in percent (BasePoints 34 + DieSides 1; every tier: a percent). spell_proc: any damage taken '
          '(0x100000: melee, spells and periodic ticks), TRIGGERED_CAN_PROC (a boss\'s triggered spell counts), 100%, '
          'no internal cooldown in spell_proc (the lockout carries it: Darkness Spent 218804, 120 s) and no '
          'SpellPhaseMask (taken flags sit outside REQ_SPELL_PHASE_PROC_FLAG_MASK; Dire Maul R m1). '
          'spell_bfd_item_cloak_of_dark_protection: the wearer alive and below 35% of its health after the hit (the '
          'proc runs after the damage, so the hit itself is not absorbed; a killing blow never wraps it; a wearer '
          'already below 35% when the lockout ends is wrapped by the next hit), and no Darkness Spent; then the wearer '
          'gets 218804 and casts the tier\'s 218803 on itself. Item auras get no Proc Chance. scale="budget": each '
          'tier above 71 carries its own Equip and absorb. Bots: passive.',
    raw_overrides=_raw('When a hit leaves you below $s1% health, Dark Protection wraps you, absorbing '
                       + pot_text(dark_protection_218803) + f' damage for $218803d. This cannot occur more than once '
                       f'every {_DARKNESS_SPENT_MS // 60000} min.', ProcTypeMask=_PROC_FLAG_TAKEN_DAMAGE,
                       ProcChance=100),
)
procs_on(cloak_of_dark_protection_218802, proc_flags=_PROC_FLAG_TAKEN_DAMAGE,
         attributes_mask=_PROC_ATTR_TRIGGERED_CAN_PROC, chance=100.0)
scripted_by(cloak_of_dark_protection_218802, 'spell_bfd_item_cloak_of_dark_protection')

# --- Vial of Clean Water (trinket, Use) ------------------------------------------------------------------------------

cleansing_pool_tick_218807 = spell(
    id=218807, name='Cleansing Pool', school=School.NATURE, attributes=_ATTR0_ALLOW_CAST_WHILE_DEAD, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[
        Effect(type=EffectType.HEAL, sp_potency=_POOL_HEAL_POTENCY, potency_kind='heal', time_basis_ms=_POOL_TICK_MS,
               implicit_target_a=_TARGET_UNIT_TARGET_ALLY),
        Effect(type=EffectType.SCRIPT_EFFECT, base_points=0, implicit_target_a=_TARGET_UNIT_TARGET_ALLY),
    ],
    spell_icon_id=_ICON_PURIFY,
    notes='Blackfathom Deeps hard mode, Vial of Clean Water: one tick of the pool, cast by the wearer (triggered, the '
          'pool\'s PERIODIC_TRIGGER_SPELL: TARGET_UNIT_TARGET_ALLY needs an explicit unit, so the engine makes the '
          'aura\'s caster cast it, SpellInfo::NeedsToBeTriggeredByCaster) on each ally standing in the pool, every 2 '
          's. Effect 1 HEAL, spell power potency 13 (heal, T 2 s): about 627 at 1,160 spell power (module docstring, '
          'Sizing). DefenseType MAGIC (a DmgClass NONE heal gets no spell power). Effect 2 SCRIPT_EFFECT: '
          'spell_bfd_item_cleansing_pool_wash removes one stack of one harmful Magic, Poison or Disease aura the ally '
          'carries (G13 A: one per ally a tick, whatever the wearer\'s class, the Waking Light precedent; random among '
          'the eligible ones, as a dispel picks; never a passive aura, a NO_IMMUNITIES one or a Curse). '
          'IGNORE_LINE_OF_SIGHT: the pool\'s sight decides (spell_bfd_item_cleansing_pool), not the wearer\'s. '
          'ALLOW_CAST_WHILE_DEAD: a pool poured before the wearer died still works. SUPPRESS_CASTER_PROCS: the tick '
          'feeds no proc (the Geyser Stone included). Aku\'mai\'s Cleansing Pools (the build) are other things: '
          'nothing shared. Look: stock Purify 1152 (SV 312, icon 300).',
    raw_overrides=_raw('Heals the target for {pot1} and removes one harmful Magic, Poison or Disease effect.',
                       spell_level=1, DefenseType=_DMG_CLASS_MAGIC, SpellVisualID_1=_SV_PURIFY,
                       AttributesEx2=_ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)
scripted_by(cleansing_pool_tick_218807, 'spell_bfd_item_cleansing_pool_wash')

cleansing_pool_218806 = spell(
    id=218806, name='Cleansing Pool', school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_POOL_MS,
    effects=[Effect(type=EffectType.PERSISTENT_AREA_AURA, apply_aura=AuraType.PERIODIC_TRIGGER_SPELL,
                    amplitude=_POOL_TICK_MS, trigger_spell=cleansing_pool_tick_218807.id,
                    implicit_target_a=_TARGET_DEST_CASTER, implicit_target_b=_TARGET_DEST_DYNOBJ_ALLY,
                    radius_yards=_POOL_RADIUS)],
    spell_icon_id=_ICON_WATER_NOVA,
    notes='Blackfathom Deeps hard mode, Vial of Clean Water: the pool, cast by the wearer (triggered by the Use\'s '
          'TRIGGER_SPELL) at its own feet (TARGET_DEST_CASTER / TARGET_DEST_DYNOBJ_ALLY, the Shield of the Blue 45848 '
          'shape: the dynobject stays where the wearer stood, it never follows). An 8 yd ground zone for 10 s (G13 A); '
          'each ally inside gets the aura, whose PERIODIC_TRIGGER_SPELL casts the tier\'s 218807 on it every 2 s. The '
          'engine admits units friendly to the wearer (DynObjAura::FillTargetMap, AnyFriendlyUnitInObjectRangeCheck); '
          'spell_bfd_item_cleansing_pool (DoCheckAreaTarget) keeps only players in the wearer\'s group or raid (the '
          'wearer included), alive, not charmed (never a mind-controlled unit), and in sight of the pool; a unit that '
          'stops passing loses the aura at the next target update. Look: stock Water Nova 38237 (SV 10404, its '
          'persistent area kit a water splash at the base), icon 193; not the build\'s Aku\'mai pool look.',
    raw_overrides=_raw('Heals allies standing in it for ' + pot_text(cleansing_pool_tick_218807) + ' and removes one '
                       'harmful Magic, Poison or Disease effect from each every $t1 sec.',
                       'Standing in clean water.', spell_level=1, SpellVisualID_1=_SV_WATER_NOVA),
)
scripted_by(cleansing_pool_218806, 'spell_bfd_item_cleansing_pool')

clean_water_218805 = spell(
    id=218805, name='Clean Water', school=School.NATURE, cast_time_ms=0, cooldown_ms=_VIAL_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_POOL_MS,
    effects=[
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
               implicit_target_a=_TARGET_UNIT_CASTER),
        Effect(type=EffectType.TRIGGER_SPELL, trigger_spell=cleansing_pool_218806.id,
               implicit_target_a=_TARGET_UNIT_CASTER),
    ],
    spell_icon_id=_ICON_GIFT_OF_THE_WATER_SPIRIT,
    notes='Blackfathom Deeps hard mode, Vial of Clean Water (Aku\'mai, The Void, Spirit trinket), the Use: 2 min '
          'cooldown, off the GCD (StartRecoveryCategory and Time 0; Cooldown Haste never touches an item Use). '
          'Effect 1 APPLY_AURA DUMMY on the wearer, 10 s: the visible "Clean Water" marker (G14 A: bots press a '
          'positive Use only when an effect is APPLY_AURA, UseTrinketAction::UseTrinket). Effect 2 TRIGGER_SPELL: '
          'the tier\'s pool 218806 at the wearer\'s feet. SpellInfo::IsPositive: no AURA_IS_DEBUFF, a DUMMY on the '
          'caster, and the triggered pool positive (its targets are the caster\'s spot and the ally dynobject), so '
          'bots press it on boss and hard pulls (healers and tanks alike: nothing here raises damage taken). Pure '
          'data, no script. scale="budget": each tier its own Use, cooldown and pool (G17 A). A visible positive buff '
          '(cancelable: the pool stays). SUPPRESS_CASTER_PROCS. Look: stock Gift of the Water Spirit 30874 (SV 7797, '
          'icon 2011).',
    raw_overrides=_raw('Pour a Cleansing Pool at your feet for $218806d. Every $218806t1 sec, allies standing within '
                       '$218806a1 yd of it are healed for ' + pot_text(cleansing_pool_tick_218807) + ' and lose one '
                       'harmful Magic, Poison or Disease effect.',
                       'Clean water pours at your feet.', spell_level=1, SpellVisualID_1=_SV_GIFT_OF_THE_WATER_SPIRIT,
                       StartRecoveryCategory=0, StartRecoveryTime=0, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)
