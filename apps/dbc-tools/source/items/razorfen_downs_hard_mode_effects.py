"""
The Razorfen Downs hard mode item effects (the Razorfen Downs gear stage, RFDG-HM; HANDOFF section 4.3; designer text:
docs/dungeons/razorfen-downs-rework.md ## Loot, "Hard mode: Amnennar the Coldbringer, The Long Cold", ruling 29):
Longclimb Greaves, Rimeblade of the Coldbringer and Shroud of the Frost Spectre. The items are
razorfen_downs_hard_mode.py; the list effects are razorfen_downs_effects.py (RFDG-FX).

Every damage and absorb number is potency (user rule: everything on potency), so nothing in the scripts sizes a hit.
A number that grows with the item level is `scale="budget"` on its item: every tier above the hard mode ladder's 71
carries its own copies (lib/item_spell_copies.py) of the item spell and of every spell it reaches, and the engine casts
the tier's copy (each copy's PROC_TRIGGER_SPELL names its own tier's payout). A percent never grows (G16 A): the
Greaves's 30% is one spell for every tier. The scripts are modules/mod-dungeon-bosses
src/RazorfenDowns/razorfen_downs_hard_mode_items.cpp (ids mirrored in RazorfenDownsHardModeItemsLogic.h). No creature:
the nova is the payout's own look, so creature 301376 stays spare.

Ids: the `razorfen_downs_items` reservation (source/ids.yaml), hard mode slice 218890-218914; this file 218890-218894,
218895-218914 spare.

  218890  Longclimb Greaves        Equip (G2 A, user 2026-12-12): a passive PERIODIC_DUMMY aura, every 0.5 sec, amount
                                   30 = the cut in percent. spell_rfd_item_longclimb_greaves (with the
                                   RazorfenDownsLongclimbHook unit hook): every movement slow on the wearer
                                   (SPELL_AURA_MOD_DECREASE_SPEED, a negative amount, an aura the wearer owns alone) is
                                   30% weaker: its amount is cut on apply, on every stack or refresh, and again at the
                                   next tick after any other recalculation (a stack falling off, a dispel of one
                                   stack); restored when the Greaves come off. One spell for every tier.
  218891  Rimeblade of the Coldbringer
                                   Equip (G12 A): PROC_TRIGGER_SPELL -> 218892. Landed harmful magic and none class
                                   spells (no periodic tick, no wand: 0x11000), damage type, hit phase, critical only,
                                   100%, 6 sec internal cooldown. spell_rfd_item_rimeblade_of_the_coldbringer: the
                                   wearer's own spell (not an item's), the enemy hit a payout may reach; one check per
                                   cast. Scaled (budget).
  218892  Frost Nova               the payout at the enemy crit: effect 1 Frost, base potency 145 only to it; effect 2
                                   Frost, base potency 72.5 only (half) to up to 5 other enemies within 8 yd of it
                                   (TARGET_DEST_TARGET_ENEMY / TARGET_UNIT_DEST_AREA_ENEMY, MaxTargets 5).
                                   spell_rfd_item_rimeblade_nova: the area keeps enemies a payout may reach, in sight of
                                   the struck enemy, never the struck enemy itself. No root (G12 A).
  218893  Shroud of the Frost Spectre
                                   Equip (G4 A, G13 A): PROC_TRIGGER_SPELL -> 218894. Landed helpful spells (positive
                                   magic and none class, heal or no-heal type, no periodic tick: 0x4400), hit phase,
                                   25%, 10 sec internal cooldown. spell_rfd_item_shroud_of_the_frost_spectre: the
                                   wearer's own spell (not an item's), not a self-only spell, on the wearer or a player
                                   of its group or raid, alive, never hostile or charmed; one roll per cast. Scaled.
  218894  Rime Coat                the coat on the ally, 8 sec: SCHOOL_ABSORB every school, spell power potency 36
                                   (absorb kind). spell_rfd_item_rime_coat adds the spell power part (an absorb gets no
                                   spell power from the engine: .agents/docs/systems/potency.md). One per wearer and
                                   target: a new proc refreshes it (G13 A).
  218895-218914  spare

**The Greaves's mechanism** (G2 A): the engine moves a unit at the strongest slow (Unit::UpdateSpeed,
GetMaxNegativeAuraModifier(SPELL_AURA_MOD_DECREASE_SPEED)) and has no aura that scales other slows, so the script
rescales each slow aura effect's amount (AuraEffect::ChangeAmount, which reruns UpdateSpeed). The unit hook
(UnitScript::OnAuraApply) runs after every new application and after every stack or refresh of an existing aura
(Unit::_TryStackingOrRefreshingExistingAura calls it after ModStackAmount's recalculation), so a stacking slow (the
hard mode's Deepening Cold, 3% a stack) is cut at once on every new stack, on its total. The 0.5 sec tick re-cuts any
amount the engine recalculated without a hook (a stack taken off, Aura::SetStackAmount on a lower count). A slow the
wearer shares with other units (a ground zone's dynamic object aura, another unit's area aura: one amount for every
unit in it) is never touched: cutting it would weaken it for everyone (STAGE-RFDG-HM report, question HM-Q1). The
build's ramp storm (a "Zone", 30% slow) should apply its slow as a plain aura on each player in it (handoff).

**Sizing** (the Zul'Gurub hard mode method, G-1 C, as Blackfathom Deeps', Razorfen Kraul's, Wailing Caverns' and Dire
Maul's): an effect is worth HARD_MODE_EFFECT_BUDGET (1.5) times the stat budget the 0.7 effect discount took off its
item: 0.3 x the 71 Epic item's full stat points (79.66 x the slot multiplier: 0.5625 for the one-hander and the
cloak) x 0.1% of output a point. So 2.0% of output: about 54 DPS of 2,700, about 81 HPS of 4,000.
- Rimeblade of the Coldbringer: at 2/3 damaging casts a second and 20% spell crit, a crit every 7.5 sec on average,
  so a nova every 6 + 7.5 = 13.5 sec; a nova deals about 344 (base potency 145) to the target and about 172 (72.5) to
  each other enemy: sized for 3 enemies (the AoE trinket rule), about 688 a nova, about 51 DPS (0.94 times the
  budget). One enemy about 25 DPS, five enemies about 76. At 30% crit a nova every 11 sec (about 63 DPS at 3): the
  internal cooldown keeps the crit scaling to about 23% more for 50% more crit.
- Shroud of the Frost Spectre: at 0.65 helpful spells a second, a coat every 10 + 1 / (0.25 x 0.65) = 16.2 sec; a
  coat absorbs about 1,302 at 1,160 spell power (spell power potency 36): about 81 HPS if every coat is spent (1.0
  times the budget), less on a fight where the coated ally takes nothing in 8 sec.
- Longclimb Greaves: no output to size (a movement effect, as the stock snare-reduction items): the Greaves pay the
  0.7 effect discount like every effect item.
The numbers are in the STAGE-RFDG-HM report; lib/test_razorfen_downs_hard_mode_items.py recomputes them from the data.

Rules (HANDOFF section 4): the nova reaches enemies already in combat only, never one under a crowd control damage
breaks, never a player side unit, at most 5 others, in sight of the struck enemy; the coat reaches the wearer's group
or raid members only, alive, never a hostile or a mind-controlled unit; a cast checks once (the scripts' CastStamp
guard, filters first); item auras get no Proc Chance; every payout carries SUPPRESS_CASTER_PROCS (and NO_REFLECTION
where it lands on an enemy), so none feeds a proc. Nothing is cast inside an aura removal: the Greaves's restore runs
from the wearer's event queue. Name twins (allowed; nothing shared with the build): the spectres' Frost Nova (this
nova never roots and borrows none of its look), Amnennar's Frozen (the coat is "Rime Coat"). None of the looks were
checked in game.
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
_TARGET_UNIT_DEST_AREA_ENEMY = 16
_TARGET_UNIT_TARGET_ALLY = 21
_TARGET_DEST_TARGET_ENEMY = 53

_ATTR0_PASSIVE = 0x00000040
_ATTR1_NO_REFLECTION = 0x00000080
_ATTR2_IGNORE_LINE_OF_SIGHT = 0x00000004
_ATTR3_SUPPRESS_CASTER_PROCS = 0x00010000
_ATTR3_ALWAYS_HIT = 0x00040000

_DMG_CLASS_MAGIC = 1
_SCHOOL_MASK_ALL = 127

# spell_proc (SpellMgr.h)
_PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS = 0x00000400
_PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_NEG = 0x00001000
_PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS = 0x00004000
_PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x00010000
_PROC_SPELL_TYPE_DAMAGE = 0x1
_PROC_SPELL_TYPE_HEAL = 0x2
_PROC_SPELL_TYPE_NO_DMG_HEAL = 0x4
_PROC_SPELL_PHASE_HIT = 0x2
_PROC_HIT_NORMAL = 0x1
_PROC_HIT_CRITICAL = 0x2

# Landed harmful magic and none class spells, no periodic tick (0x11000; the Jawbone of the Risen Crone's and the
# Void-touched Fang's mask): "your damaging spells" (U12 A). A wand's Shoot is a ranged auto attack (0x40): not in it.
_HARMFUL_SPELLS = _PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG | _PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_NEG
# Landed helpful spells (positive magic and none class, no periodic tick; 0x4400, the Geyser Stone's and the healer
# trinkets' mask): "your helpful spells" (Systems.md section 5, G4 A). A heal lands with a heal; a buff or a heal over
# time's application lands with none.
_HELPFUL_SPELLS = _PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS | _PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS
_HELPFUL_TYPES = _PROC_SPELL_TYPE_HEAL | _PROC_SPELL_TYPE_NO_DMG_HEAL

# Stock looks and icons, read from the client Spell.dbc by spell (none checked in game yet).
_ICON_FROST_ARMOR = 181             # Frost Armor 168's icon: the Greaves (an icy guard on the legs)
_SV_ICE_NOVA = 6540                 # Ice Nova 22519 (SV 6540): an icy burst on the struck enemy; not the player Frost
                                    # Nova's SV 17, which the build's spectres may wear
_ICON_ICE_NOVA = 193                # Ice Nova 22519's icon (the Frost Nova icon)
_SV_ICE_BARRIER = 4302              # Ice Barrier 11426 (SV 4302): a sheet of ice around the coated ally
_ICON_ICE_BARRIER = 32              # Ice Barrier 11426's icon

# G-1 C (Zul'Gurub, user 2026-12-03): every hard mode effect is worth 1.5 times the stat budget its 0.7 discount
# removed (module docstring, Sizing).
HARD_MODE_EFFECT_BUDGET = 1.5

# Longclimb Greaves (G2 A, G16 A)
_GREAVES_CUT_PCT = 30               # user 2026-12-12: "30% to start" (a 50% slow becomes 35%)
_GREAVES_TICK_MS = 500              # the re-cut after a recalculation no hook sees (module docstring)
# Rimeblade of the Coldbringer (G12 A)
_RIMEBLADE_ICD_MS = 6000            # a nova every 13.5 sec at 20% crit (module docstring, Sizing)
_NOVA_POTENCY = 145.0               # base potency, the struck enemy: about 344 on the 71 tier
_NOVA_SPLASH_POTENCY = _NOVA_POTENCY / 2    # "half as much": about 172 on each other enemy
_NOVA_RADIUS = 8.0                  # the doc: "within 8 yd"
_NOVA_MAX_OTHERS = 5                # the AoE rule: at most 5, sized for 3 (HANDOFF section 4)
# Shroud of the Frost Spectre (G4 A, G13 A)
_SHROUD_CHANCE, _SHROUD_ICD_MS = 25.0, 10000    # a coat every 16.2 sec at 0.65 helpful spells a second
_COAT_MS = 8000                     # the doc: "for 8 sec"
_COAT_POTENCY = 36.0                # spell power potency (absorb): about 1,302 at 1,160 spell power


def _raw(desc: str = '', aura_desc: str = '', spell_level: int = 0, **more) -> dict:
    return {'SpellClassSet': 0, 'EquippedItemClass': -1, 'SpellLevel': spell_level, 'CastingTimeIndex': 1,
            'Description_Lang_enUS': desc, 'AuraDescription_Lang_enUS': aura_desc, **_TEXT_MASKS, **more}


def _equip_aura(spell_id: int, name: str, school: int, effect: Effect, desc: str, icon: int, notes: str, *,
                proc_type_mask: int = 0, proc_chance: int = 0) -> object:
    """A passive Equip aura on the wearer (an item's equip spell) with one effect and its proc columns."""
    more = {'ProcTypeMask': proc_type_mask, 'ProcChance': proc_chance} if proc_type_mask else {}
    return spell(
        id=spell_id, name=name, school=school, attributes=_ATTR0_PASSIVE, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=[effect], spell_icon_id=icon, notes=notes, raw_overrides=_raw(desc, **more),
    )


def _proc_trigger(trigger_spell: int) -> Effect:
    """A PROC_TRIGGER_SPELL aura on the wearer: the engine casts `trigger_spell` (the tier's copy) at the proc's
    target."""
    return Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=trigger_spell,
                  implicit_target_a=_TARGET_UNIT_CASTER)


# =====================================================================================================================
# Hard mode: Amnennar the Coldbringer, The Long Cold

# --- Longclimb Greaves (plate feet, Equip) ---------------------------------------------------------------------------

longclimb_greaves_218890 = _equip_aura(
    218890, 'Longclimb Greaves', School.FROST,
    Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DUMMY, base_points=_GREAVES_CUT_PCT - 1,
           amplitude=_GREAVES_TICK_MS, implicit_target_a=_TARGET_UNIT_CASTER),
    'Movement slowing effects on you are $s1% weaker.',
    _ICON_FROST_ARMOR,
    'Razorfen Downs hard mode, Longclimb Greaves (Amnennar the Coldbringer, The Long Cold, Strength plate boots), the '
    'Equip (G2 A, user 2026-12-12: every slow 30% weaker, an MDB hook): a passive PERIODIC_DUMMY aura, amount 30 '
    '(BasePoints 29 + DieSides 1) = the cut in percent, a tick every 0.5 s. spell_rfd_item_longclimb_greaves and the '
    'RazorfenDownsLongclimbHook unit hook: every SPELL_AURA_MOD_DECREASE_SPEED effect with a negative amount on the '
    'wearer, from an aura the wearer owns alone (not a dynamic object\'s, not another unit\'s area aura), has its '
    'amount cut by 30% (AuraEffect::ChangeAmount: the engine reruns UpdateSpeed), on apply and on every stack or '
    'refresh (the unit hook, UnitScript::OnAuraApply, after the engine\'s recalculation), and at the next tick after '
    'any recalculation no hook sees; a 50% slow becomes 35%, ten stacks of a 3% slow 21% instead of 30%. Restored '
    'from the wearer\'s event queue when the Greaves come off. The same percent on every tier (G16 A): one spell. '
    'Bots: passive.',
)
scripted_by(longclimb_greaves_218890, 'spell_rfd_item_longclimb_greaves')

# --- Rimeblade of the Coldbringer (one-hand sword, Equip) ------------------------------------------------------------

frost_nova_218892 = spell(
    id=218892, name='Frost Nova', school=School.FROST, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=_NOVA_POTENCY, potency_kind='direct',
               rebase_exempt=True,  # a flat amount per item level (G8 A)
               time_basis_ms=1500, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY),
        Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=_NOVA_SPLASH_POTENCY, potency_kind='direct',
               rebase_exempt=True, time_basis_ms=1500, implicit_target_a=_TARGET_DEST_TARGET_ENEMY,
               implicit_target_b=_TARGET_UNIT_DEST_AREA_ENEMY, radius_yards=_NOVA_RADIUS),
    ],
    spell_icon_id=_ICON_ICE_NOVA,
    notes='Razorfen Downs hard mode, Rimeblade of the Coldbringer: the nova, cast by the wearer (triggered by 218891) '
          'on the enemy its spell crit. Effect 1: Frost, base potency 145 only (rebase exempt, T 1.5 s: about 344 at '
          'level 60 on the 71 tier) to the struck enemy. Effect 2: Frost, base potency 72.5 only (half) to up to 5 '
          'other enemies within 8 yd of it (TARGET_DEST_TARGET_ENEMY / TARGET_UNIT_DEST_AREA_ENEMY, MaxTargets 5; '
          'sized for 3). spell_rfd_item_rimeblade_nova keeps enemies alive, attackable, in combat, not under a crowd '
          'control damage breaks, never player side, in sight of the struck enemy (IGNORE_LINE_OF_SIGHT: the sight '
          'is checked from the struck enemy, not the wearer), never the struck enemy itself, then keeps the nearest 5 '
          '(HM-Q5: the engine\'s random cut has nothing left). No root (G12 A): the name and look only. The tier '
          'copies scale both potencies. DefenseType MAGIC, ALWAYS_HIT, NO_REFLECTION, SUPPRESS_CASTER_PROCS (a '
          'nova\'s crit never sets off another). A '
          'Frost-immune enemy takes nothing (the engine\'s immunity). The spectres\' Frost Nova (the build) is '
          'another spell: nothing shared. Look: stock Ice Nova 22519 (SV 6540, icon 193).',
    raw_overrides=_raw(f'Deals {{pot1}} Frost damage to the target and {{pot2}} Frost damage to up to '
                       f'{_NOVA_MAX_OTHERS} other enemies in combat within $a2 yd.', spell_level=1,
                       DefenseType=_DMG_CLASS_MAGIC, SpellVisualID_1=_SV_ICE_NOVA, MaxTargets=_NOVA_MAX_OTHERS,
                       AttributesEx=_ATTR1_NO_REFLECTION, AttributesEx2=_ATTR2_IGNORE_LINE_OF_SIGHT,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS | _ATTR3_ALWAYS_HIT),
)
scripted_by(frost_nova_218892, 'spell_rfd_item_rimeblade_nova')

rimeblade_of_the_coldbringer_218891 = _equip_aura(
    218891, 'Rimeblade of the Coldbringer', School.FROST, _proc_trigger(frost_nova_218892.id),
    'Your critical strikes with damaging spells set off a Frost Nova on the target, dealing '
    + pot_text(frost_nova_218892) + ' Frost damage to it and ' + pot_text(frost_nova_218892, 2)
    + ' Frost damage to up to ' f'{_NOVA_MAX_OTHERS} other enemies in combat within $218892a2 yd.',
    _ICON_ICE_NOVA,
    'Razorfen Downs hard mode, Rimeblade of the Coldbringer (Amnennar the Coldbringer, The Long Cold, Intellect '
    'one-hand sword), the Equip (G12 A): a passive PROC_TRIGGER_SPELL aura that casts 218892 on the enemy the spell '
    'crit. spell_proc: landed harmful magic and none class spells (0x11000: no periodic tick, no wand shot, a ranged '
    'auto attack), damage type, hit phase (U12 A), critical only, 100%, 6 s internal cooldown (the trigger rate '
    'grows with crit: Systems.md section 5; a nova every 13.5 s at 20% crit). spell_rfd_item_rimeblade_of_the_'
    'coldbringer: the wearer\'s own spell (not an item\'s), the struck enemy alive, attackable, in combat, not under '
    'a crowd control damage breaks and never player side; one check per cast (an area spell such as Arcane '
    'Explosion that crits on several enemies sets off one nova, on its first that passes). Channeled area spells '
    'whose ticks are triggered casts (Blizzard 42208) set off no nova: triggered hits do not proc. Item auras get '
    'no Proc Chance. scale="budget": each tier above 71 carries its own Equip, proc row and nova.',
    proc_type_mask=_HARMFUL_SPELLS, proc_chance=100,
)
procs_on(rimeblade_of_the_coldbringer_218891, proc_flags=_HARMFUL_SPELLS, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_CRITICAL, chance=100.0,
         cooldown_ms=_RIMEBLADE_ICD_MS)
scripted_by(rimeblade_of_the_coldbringer_218891, 'spell_rfd_item_rimeblade_of_the_coldbringer')

# --- Shroud of the Frost Spectre (cloak, Equip) ----------------------------------------------------------------------

rime_coat_218894 = spell(
    id=218894, name='Rime Coat', school=School.FROST, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=_COAT_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.SCHOOL_ABSORB, misc_value=_SCHOOL_MASK_ALL,
                    sp_potency=_COAT_POTENCY, potency_kind='absorb', implicit_target_a=_TARGET_UNIT_TARGET_ALLY)],
    spell_icon_id=_ICON_ICE_BARRIER,
    notes='Razorfen Downs hard mode, Shroud of the Frost Spectre: the coat, cast by the wearer (triggered by 218893) '
          'on the ally its helpful spell landed on. 8 s, absorbs every school, spell power potency 36 (absorb kind, '
          'G8 A: a healer item, the heal rule): about 1,302 at 1,160 spell power. An absorb gets no spell power from '
          'the engine (SCHOOL_ABSORB has no bonus case in AuraEffect::CalculateAmount), so spell_rfd_item_rime_coat '
          'adds the generated coefficient (EffectBonusMultiplier) times the wearer\'s healing power, as Power Word: '
          'Shield does. One per wearer and target: a new proc refreshes it at full (G13 A). A plain absorb: it '
          'stacks with other shields and soaks in the engine\'s absorb order. No dispel type (an enemy cannot purge '
          'it). Visible, not passive; "Rime Coat", not Amnennar\'s "Frozen" (a root). The tier copies scale it. '
          'SUPPRESS_CASTER_PROCS. Look: stock Ice Barrier 11426 (SV 4302, icon 32).',
    raw_overrides=_raw('Absorbs {pot1} damage.', 'Coated in rime: absorbs damage.', spell_level=1,
                       SpellVisualID_1=_SV_ICE_BARRIER, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)
scripted_by(rime_coat_218894, 'spell_rfd_item_rime_coat')

shroud_of_the_frost_spectre_218893 = _equip_aura(
    218893, 'Shroud of the Frost Spectre', School.FROST, _proc_trigger(rime_coat_218894.id),
    'Your helpful spells have a chance to coat the target in rime, absorbing ' + pot_text(rime_coat_218894)
    + ' damage for $218894d.',
    _ICON_ICE_BARRIER,
    'Razorfen Downs hard mode, Shroud of the Frost Spectre (Amnennar the Coldbringer, The Long Cold, Spirit cloak), '
    'the Equip (G4 A: "your helpful spells", Systems.md section 5; the list says "your heals"): a passive '
    'PROC_TRIGGER_SPELL aura that casts 218894 on the unit the spell landed on. spell_proc: landed positive magic and '
    'none class spells (0x4400; periodic ticks are not in the flags, so a heal over time\'s ticks roll nothing), heal '
    'or no-heal type (a buff or a heal over time\'s application lands with no heal), hit phase, normal or critical, '
    '25%, 10 s internal cooldown (a coat every 16.2 s at 0.65 helpful spells a second). spell_rfd_item_shroud_of_the_'
    'frost_spectre: the wearer\'s own spell (not an item\'s), not a self-only spell (seals, forms, mounts, tracking), '
    'on the wearer or a player of its group or raid, alive, never hostile or charmed; then one roll per cast (a Chain '
    'Heal rolls for its first such target). Item auras get no Proc Chance. scale="budget": each tier above 71 '
    'carries its own Equip, proc row and coat. Bots: passive.',
    proc_type_mask=_HELPFUL_SPELLS, proc_chance=int(_SHROUD_CHANCE),
)
procs_on(shroud_of_the_frost_spectre_218893, proc_flags=_HELPFUL_SPELLS, spell_type_mask=_HELPFUL_TYPES,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL | _PROC_HIT_CRITICAL,
         chance=_SHROUD_CHANCE, cooldown_ms=_SHROUD_ICD_MS)
scripted_by(shroud_of_the_frost_spectre_218893, 'spell_rfd_item_shroud_of_the_frost_spectre')
