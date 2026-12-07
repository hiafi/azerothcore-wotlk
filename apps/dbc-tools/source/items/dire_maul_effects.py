"""
The Dire Maul list item effects (the Dire Maul gear stage, DMG-FX1; HANDOFF section 4.1; designer text:
docs/dungeons/dire-maul-rework.md ## Loot, rulings 115-130): Pimgib's Collar's imp, Mindtap Talisman's mana, Vigilance
Charm's Dodge, Kreeg's Mug's drink, the new Last Call Bell, Counterattack Lodestone's riposte and Razor Gauntlets'
rebuilt thorns. The items that carry them are the four LIST files (dire_maul_east.py, dire_maul_west.py,
dire_maul_north_1.py, dire_maul_north_2.py); the set bonuses are dire_maul_sets.py, the hard mode effects
dire_maul_hard_mode_effects.py. No stock effect spell survives on any list item (HANDOFF 1.6): the stock equips
(22855, 21366, 13670, 13665 / 9332, 20886) are simply dropped from their slots, never edited here.

Every scaled effect is `scale="budget"` on the `vanilla_dungeon` ladder: the declared numbers are the Heroic tier's
(66 Epic, the ladder's effect reference); the Normal tier (each item's own stock level, 58-63 Rare) and the three
empowered tiers (76 / 86 / 96 Epic) carry copies (lib/item_spell_copies.py). Damage and healing scale through potency,
Vigilance's Dodge rating on the secondary curve's ratio, the two mana restores through `scale_amount` (aura amounts:
PERIODIC_ENERGIZE is not a stat aura, so the flag makes the copies scale it, the Zul'Gurub Brain Boost way). The Last
Call Bell carries only percents and charges (G9 A), so it is one spell on every tier and is not scaled. A script casts
its tier's copy (ItemSpellCopies::Resolve). The scripts are modules/mod-dungeon-bosses src/DireMaul/dire_maul_items.cpp
(ids mirrored in DireMaulItemsLogic.h); the imp is source/npcs/dire_maul/items.py (301355).

Ids: the `dire_maul_items` reservation (source/ids.yaml), list effect slice 217040-217069; this file 217040-217052,
217053-217069 spare.

  217040  Pimgib's Collar          Equip: a passive DUMMY proc aura. Landed damaging spells (harmful magic and none
                                   class, hit phase), 20%, 25 sec internal cooldown. spell_dmaul_item_pimgibs_collar:
                                   one roll per cast, the wearer's own non-item spell, an enemy in combat; casts the
                                   tier's 217041 on the wearer and hands it the enemy hit.
  217041  Pimgib's Imp             10 sec visible buff on the wearer, PERIODIC_DUMMY every 2 sec.
                                   spell_dmaul_item_pimgibs_imp: the look-only imp 301355 follows the wearer (one per
                                   wearer; a new proc refreshes the buff and the imp's timer); each tick the wearer
                                   casts the tier's 217042 at its current target when that is a valid enemy in combat,
                                   else at the proc's enemy; the wearer dead or out of combat ends it.
  217042  Firebolt                 Fire, spell power potency 20, T 1.5 sec, 40 yd, a missile (the stock Firebolt 3110).
  217043  Mindtap Talisman         Equip: PROC_TRIGGER_SPELL. Cast phase (one event per cast) of the wearer's spells,
                                   REQ_MANA_COST, 50%, 10 sec internal cooldown; spell_dmaul_item_mindtap_talisman
                                   keeps spells that cost mana (not rage, energy or runic power) and no item's spell.
  217044  Mindtap                  3 sec on the wearer: 12 mana every sec (PERIODIC_ENERGIZE, `scale_amount`).
  217045  Vigilance                Vigilance Charm, Use (2 min, off the GCD): 15 sec, Dodge rating +100 (MOD_RATING).
  217046  Kreeg's Brew             Kreeg's Mug, Use (2 min, off the GCD, G7 A): 6 sec on the wearer, each sec a heal
                                   (spell power potency 30, heal over time) and 20 mana (`scale_amount`); usable in
                                   combat, no sitting, not broken by damage or movement.
  217047  Last Call                Last Call Bell, Use (90 sec, off the GCD, G2 A ruled): 20 sec, +30% casting speed
                                   (MOD_CASTING_SPEED_NOT_STACK, the exclusive spell haste group 1122, G10 A), 3
                                   charges; spell_dmaul_item_last_call: a heal of the wearer's whose cast had a cast
                                   time spends one when it finishes (cast phase).
  217048  Counterattack Lodestone  Equip: PROC_TRIGGER_SPELL. A melee hit taken that the wearer parries (auto attack
                                   or ability), 100%: the tier's 217049 on the wearer.
  217049  Counterattack            10 sec on the wearer, 1 charge, PROC_TRIGGER_SPELL: the wearer's next landed melee
                                   or ranged hit (auto attack or ability) spends it and casts the tier's 217050 on the
                                   enemy hit. A parry while it is up refreshes it (no stack).
  217050  Counterattack            Physical, base potency 200 (a flat amount that scales with item level), armor
                                   applies, no dodge, parry or block.
  217051  Razor Gauntlets          Equip: PROC_TRIGGER_SPELL (G5 A). A landed melee hit taken (auto attack or
                                   ability), 100%, 2 sec internal cooldown: the tier's 217052 at the attacker.
  217052  Razor Thorns             Arcane, attack power potency 5, T 1.5 sec, 40 yd.

Pimgib's Collar, Mindtap Talisman and the Last Call Bell need C++ (the imp; the mana power check; the heal with a cast
time); the other four are pure data.

**Razor Gauntlets: why a proc, not DAMAGE_SHIELD** (the HANDOFF asks FX-1 to name it). The engine prices a damage
shield twice and at the wrong time: AuraEffect::CalculateAmount runs SpellDamageBonusDone on SPELL_AURA_DAMAGE_SHIELD
when the equip aura is applied (a snapshot of the wearer's power at equip or login, never updated), and
Unit::DealDamageShieldDamage runs SpellDamageBonusDone again on every reflect. A potency coefficient would be counted
twice off a stale snapshot. A PROC_TRIGGER_SPELL aura that casts a plain potency spell at the attacker prices it once,
live, through the normal spell path (crit, school modifiers, resist).

**Sizing** (proposals, STAGE-DMG-FX1 report; the Zul'Gurub FX-1 method at the Heroic tier): an effect is worth about
the stat budget the 0.7 effect discount took off its item: 0.3 x the item's stat points (66 x the slot multiplier:
trinket and held off-hand 0.5625, hands 0.75) x 0.1% of output a point x 2,000 DPS (the 66 tuning target), so about 22
DPS on a trinket and 30 on gloves, spread over the effect's rate or uptime. Potency to damage at 66 (lib/potency.py,
level 60, about 600 spell power, 2,000 attack power): a direct spell power point about 6.5, an attack power point
about 12.3, a base potency point about 1.9 (it takes the attack power base), a spell power heal over time point
(T 1 sec) about 13.6 a tick. Proc rules (docs/Systems.md section 5): item auras get no Proc Chance; every payout
carries SUPPRESS_CASTER_PROCS (none feeds a proc); triggered spells never proc these (no TRIGGERED_CAN_PROC).
None of the looks were checked in game.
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

_ATTR0_PASSIVE = 0x00000040
_ATTR0_NO_ACTIVE_DEFENSE = 0x00200000   # no dodge, parry or block on a physical payout
_ATTR1_NO_REFLECTION = 0x00000080
_ATTR3_SUPPRESS_CASTER_PROCS = 0x00010000

_DMG_CLASS_MAGIC = 1
_DMG_CLASS_MELEE = 2

_POWER_MANA = 0
# MOD_RATING mask CR_DODGE 2 (Unit.h): on the level 60 secondary curve, so each tier's copy takes the secondary ratio.
_DODGE_RATING_MASK = 1 << 2

# spell_proc (SpellMgr.h)
_PROC_FLAG_DONE_MELEE_AUTO_ATTACK = 0x00000004
_PROC_FLAG_TAKEN_MELEE_AUTO_ATTACK = 0x00000008
_PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS = 0x00000010
_PROC_FLAG_TAKEN_SPELL_MELEE_DMG_CLASS = 0x00000020
_PROC_FLAG_DONE_RANGED_AUTO_ATTACK = 0x00000040
_PROC_FLAG_DONE_SPELL_RANGED_DMG_CLASS = 0x00000100
_PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS = 0x00000400
_PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_NEG = 0x00001000
_PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS = 0x00004000
_PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x00010000
_PROC_SPELL_TYPE_DAMAGE = 0x1
_PROC_SPELL_TYPE_MASK_ALL = 0x7
_PROC_SPELL_PHASE_CAST = 0x1
_PROC_SPELL_PHASE_HIT = 0x2
_PROC_HIT_NORMAL_OR_CRITICAL = 0x1 | 0x2
_PROC_HIT_PARRY = 0x20
_PROC_ATTR_REQ_MANA_COST = 0x4

_HARMFUL_SPELLS = _PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG | _PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_NEG      # 0x11000
_HEALS = _PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS | _PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS              # 0x4400
_SPELLS = _HARMFUL_SPELLS | _HEALS                                                                          # 0x15400
_WEAPON_HITS = (_PROC_FLAG_DONE_MELEE_AUTO_ATTACK | _PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS
                | _PROC_FLAG_DONE_RANGED_AUTO_ATTACK | _PROC_FLAG_DONE_SPELL_RANGED_DMG_CLASS)            # 0x154
_MELEE_TAKEN = _PROC_FLAG_TAKEN_MELEE_AUTO_ATTACK | _PROC_FLAG_TAKEN_SPELL_MELEE_DMG_CLASS                  # 0x28

# Stock looks and icons, read from Spell.dbc by spell (none checked in game yet).
_ICON_SUMMON_IMP = 215          # Summon Imp 688
_SV_FIREBOLT = 67               # Firebolt 3110 (the imp's own bolt)
_ICON_FIREBOLT = 18
_FIREBOLT_SPEED = 16.0          # 3110's missile
_ICON_MANA_TAP = 2152           # Mana Tap 28734
_SV_INNERVATE = 3884            # Innervate 29166
_SV_EVASION = 72                # Evasion 5277
_ICON_EVASION = 178
_SV_DRINK = 101                 # Drink 22734
_ICON_DRINK = 1687
_SV_INNER_FOCUS = 4372          # Inner Focus 14751
_ICON_INNER_FOCUS = 101
_ICON_RIPOSTE = 278             # Riposte 14251 / Counterattack 19306
_SV_RIPOSTE = 3799              # Riposte 14251
_ICON_RAZOR = 19                # the stock Thorns Dmg +3 20886's icon
_ICON_THORNS = 53               # Thorns 467

# An off-GCD proc payout's time basis (the Deadmines items' precedent).
_PROC_PAYOUT_MS = 1500

# Pimgib's Collar
_COLLAR_CHANCE = 20.0
_COLLAR_ICD_MS = 25000
_IMP_MS = 10000
_IMP_TICK_MS = 2000
_FIREBOLT_POTENCY = 20.0
_FIREBOLT_RANGE = 40.0
# Mindtap Talisman
_MINDTAP_CHANCE = 50.0
_MINDTAP_ICD_MS = 10000
_MINDTAP_MS = 3000
_MINDTAP_MANA_TICK = 12
# Vigilance Charm
_VIGILANCE_MS = 15000
_VIGILANCE_COOLDOWN_MS = 120000
_VIGILANCE_DODGE = 100
# Kreeg's Mug
_BREW_MS = 6000
_BREW_COOLDOWN_MS = 120000
_BREW_HEAL_POTENCY = 30.0       # a tick
_BREW_MANA_TICK = 20
# Last Call Bell
_LAST_CALL_MS = 20000
_LAST_CALL_COOLDOWN_MS = 90000
_LAST_CALL_PCT = 30
_LAST_CALL_CHARGES = 3
# Counterattack Lodestone
_COUNTER_MS = 10000
_COUNTER_BASE_POTENCY = 200.0
# Razor Gauntlets
_RAZOR_ICD_MS = 2000
_RAZOR_POTENCY = 5.0
_RAZOR_RANGE = 40.0


def _raw(desc: str = '', aura_desc: str = '', spell_level: int = 0, **more) -> dict:
    return {'SpellClassSet': 0, 'EquippedItemClass': -1, 'SpellLevel': spell_level, 'CastingTimeIndex': 1,
            'Description_Lang_enUS': desc, 'AuraDescription_Lang_enUS': aura_desc, **_TEXT_MASKS, **more}


def _equip_aura(spell_id: int, name: str, school: int, effects: list, desc: str, icon: int, notes: str, *,
                proc_type_mask: int, proc_chance: int) -> object:
    """A passive Equip aura on the wearer (an item's equip spell)."""
    return spell(
        id=spell_id, name=name, school=school, attributes=_ATTR0_PASSIVE, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=effects, spell_icon_id=icon, notes=notes,
        raw_overrides=_raw(desc, ProcTypeMask=proc_type_mask, ProcChance=proc_chance),
    )


def _use_buff(spell_id: int, name: str, school: int, cooldown_ms: int, duration_ms: int, effects: list, icon: int,
              visual: int, desc: str, aura_desc: str, notes: str, **more) -> object:
    """An item Use: a visible buff on the wearer, off the GCD, the item's cooldown on the spell."""
    return spell(
        id=spell_id, name=name, school=school, cast_time_ms=0, cooldown_ms=cooldown_ms, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=duration_ms, effects=effects,
        spell_icon_id=icon, notes=notes,
        raw_overrides=_raw(desc, aura_desc, SpellVisualID_1=visual, StartRecoveryCategory=0, StartRecoveryTime=0,
                           AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS, **more),
    )


# =====================================================================================================================
# Lethtendris (Pimgib)

# --- Pimgib's Collar 18354 (trinket, Equip) --------------------------------------------------------------------------

firebolt_217042 = spell(
    id=217042, name='Firebolt', school=School.FIRE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=_FIREBOLT_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=_FIREBOLT_POTENCY, potency_kind='direct',
                    time_basis_ms=_PROC_PAYOUT_MS, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_FIREBOLT,
    notes='Dire Maul list, Pimgib\'s Collar 18354: the imp\'s bolt, cast by the wearer (triggered) from '
          'spell_dmaul_item_pimgibs_imp every 2 s while the imp is out, at the wearer\'s current target when it is a '
          'valid enemy in combat, else at the enemy the proc hit (G6 A: the summon is a look, the hit is the '
          'wearer\'s own potency spell). Fire, spell power potency 20, T 1.5 s (an off-GCD payout): about 130 a '
          'bolt at 66, 5 bolts an imp. 40 yd (a triggered cast still checks range and the wearer\'s sight of the '
          'target; the script skips a target out of range). DefenseType MAGIC (spell power, spell crit). '
          'NO_REFLECTION, SUPPRESS_CASTER_PROCS. scale="budget" through the Collar\'s family. Look: stock Firebolt '
          '3110 (SV 67, icon 18, missile speed 16).',
    raw_overrides=_raw('Hurls a fiery bolt at the enemy for {pot1} Fire damage.', spell_level=1,
                       DefenseType=_DMG_CLASS_MAGIC, SpellVisualID_1=_SV_FIREBOLT, Speed=_FIREBOLT_SPEED,
                       AttributesEx=_ATTR1_NO_REFLECTION, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

pimgibs_imp_217041 = spell(
    id=217041, name="Pimgib's Imp", school=School.FIRE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_IMP_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DUMMY, amplitude=_IMP_TICK_MS,
                    implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_SUMMON_IMP,
    notes='Dire Maul list, Pimgib\'s Collar 18354: the imp\'s timer, a visible 10 s buff on the wearer cast '
          '(triggered) by spell_dmaul_item_pimgibs_collar; a new proc while it is up refreshes it to 10 s (no '
          'stack). PERIODIC_DUMMY every 2 s. spell_dmaul_item_pimgibs_imp: the look-only imp 301355 (Pimgib\'s '
          'display) appears beside the wearer and follows it (one per wearer; the refresh also re-arms the imp\'s own '
          'timer); each tick the wearer casts the tier\'s 217042 (target rule on 217042); the wearer dead or out of '
          'combat ends the buff on the next tick; when the buff ends the imp leaves (DespawnOrUnsummon, deferred: '
          'nothing is cast or destroyed inside the removal). SUPPRESS_CASTER_PROCS. Look: the imp itself; Summon '
          'Imp icon 215.',
    raw_overrides=_raw('Pimgib\'s imp fights beside you.',
                       'An imp hurls Firebolt at your target every $t1 sec.', spell_level=1,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)
scripted_by(pimgibs_imp_217041, 'spell_dmaul_item_pimgibs_imp')

pimgibs_collar_217040 = _equip_aura(
    217040, "Pimgib's Collar", School.FIRE,
    [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
            implicit_target_a=_TARGET_UNIT_CASTER)],
    'Your damaging spells have a chance to call an imp to your side for $217041d. The imp hurls Firebolt at your '
    'target every $217041t1 sec for ' + pot_text(firebolt_217042) + ' Fire damage.',
    _ICON_SUMMON_IMP,
    'Dire Maul list, Pimgib\'s Collar 18354 (Lethtendris, from Pimgib; trinket, Intellect), the Equip (G6 A): a '
    'passive aura with a proc. spell_proc: landed harmful magic and none class spells (0x11000), damage type, hit '
    'phase, normal or critical, 20%, 25 s internal cooldown (about 30 s between imps while casting: a third uptime). '
    'spell_dmaul_item_pimgibs_collar: one roll per cast (an area spell rolls for its first target), the wearer\'s '
    'own spell (not an item\'s), the enemy hit alive, attackable, in combat, not under a breakable crowd control and '
    'not on a player\'s side; then the tier\'s 217041 on the wearer, handed the enemy hit as the imp\'s fallback '
    'target. Item auras get no Proc Chance. The stock 22855 (Increased Imp Firebolt Damage, owned by '
    'source/spells/npc.csv) is not touched: the item simply drops its slot. scale="budget": the copy carries its own '
    'imp buff, bolt and proc row.',
    proc_type_mask=_HARMFUL_SPELLS, proc_chance=int(_COLLAR_CHANCE),
)
procs_on(pimgibs_collar_217040, proc_flags=_HARMFUL_SPELLS, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=_COLLAR_CHANCE,
         cooldown_ms=_COLLAR_ICD_MS)
scripted_by(pimgibs_collar_217040, 'spell_dmaul_item_pimgibs_collar')

# =====================================================================================================================
# Magister Kalendris

# --- Mindtap Talisman 18371 (trinket, Equip) -------------------------------------------------------------------------

mindtap_217044 = spell(
    id=217044, name='Mindtap', school=School.ARCANE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_MINDTAP_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_ENERGIZE,
                    base_points=_MINDTAP_MANA_TICK - 1, misc_value=_POWER_MANA, amplitude=1000,
                    implicit_target_a=_TARGET_UNIT_CASTER, scale_amount=True)],
    spell_icon_id=_ICON_MANA_TAP,
    notes='Dire Maul list, Mindtap Talisman 18371: the restore, triggered on the wearer by 217043. 3 s, 12 mana '
          'every second (PERIODIC_ENERGIZE, BasePoints 11 + DieSides 1), 36 a proc at 66. A mana restore has no '
          'potency: scale_amount makes each tier\'s copy scale it by the budget ratio (the Zul\'Gurub Brain Boost '
          'energize; ENERGIZE 30, an instant effect, would not scale, hence the short aura). A new proc refreshes it '
          '(the 10 s internal cooldown is longer). Visible, not passive. SUPPRESS_CASTER_PROCS. Look: stock Innervate '
          'SV 3884, Mana Tap icon 2152.',
    raw_overrides=_raw('Restores $s1 mana every $t1 sec for $d.', 'Restores $s1 mana every $t1 sec.', spell_level=1,
                       SpellVisualID_1=_SV_INNERVATE, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

mindtap_talisman_217043 = _equip_aura(
    217043, 'Mindtap Talisman', School.ARCANE,
    [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=mindtap_217044.id,
            implicit_target_a=_TARGET_UNIT_CASTER)],
    'Your spells that cost mana have a chance to restore $217044s1 mana every $217044t1 sec for $217044d.',
    _ICON_MANA_TAP,
    'Dire Maul list, Mindtap Talisman 18371 (Magister Kalendris; trinket, Intellect), the Equip (G8 A): a passive '
    'PROC_TRIGGER_SPELL aura that casts 217044 on the wearer. spell_proc: the wearer\'s spells (0x15400: harmful and '
    'helpful, magic and none class), cast phase (one event per cast, whatever it hits), REQ_MANA_COST, 50%, 10 s '
    'internal cooldown (attempts grow with haste; Systems.md section 5), no TRIGGERED_CAN_PROC. '
    'spell_dmaul_item_mindtap_talisman: the spell costs mana (REQ_MANA_COST reads ManaCost, which is also rage and '
    'energy; the script keeps PowerType mana) and is not an item\'s. A damage or heal spell, or any other mana spell '
    '(a buff): the engine cannot tell them apart at the cast phase. Item auras get no Proc Chance. scale="budget".',
    proc_type_mask=_SPELLS, proc_chance=int(_MINDTAP_CHANCE),
)
procs_on(mindtap_talisman_217043, proc_flags=_SPELLS, spell_phase_mask=_PROC_SPELL_PHASE_CAST,
         attributes_mask=_PROC_ATTR_REQ_MANA_COST, chance=_MINDTAP_CHANCE, cooldown_ms=_MINDTAP_ICD_MS)
scripted_by(mindtap_talisman_217043, 'spell_dmaul_item_mindtap_talisman')

# =====================================================================================================================
# Immol'thar

# --- Vigilance Charm 18370 (trinket, Use) ----------------------------------------------------------------------------

vigilance_217045 = _use_buff(
    217045, 'Vigilance', School.NORMAL, _VIGILANCE_COOLDOWN_MS, _VIGILANCE_MS,
    [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_RATING, base_points=_VIGILANCE_DODGE - 1,
            misc_value=_DODGE_RATING_MASK, implicit_target_a=_TARGET_UNIT_CASTER)],
    _ICON_EVASION, _SV_EVASION,
    'Increases your dodge rating by $s1 for $d.', 'Dodge rating increased by $s1.',
    'Dire Maul list, Vigilance Charm 18370 (Immol\'thar; trinket, Dodge and Versatility), the Use: 2 min cooldown and '
    '15 s (the doc\'s), off the GCD: Dodge rating +100 (MOD_RATING, CR_DODGE mask 4; BasePoints 99 + DieSides 1). '
    'MOD_RATING on Dodge rides the level 60 secondary curve, so each tier\'s copy takes the secondary-curve ratio '
    '(the report and the test give the per-tier values). Replaces the stock Equip 13670 (+24 Dodge rating). A '
    'positive self aura: the bots\' "use trinket" action presses it. Look: stock Evasion 5277 (SV 72, icon 178).',
)

# =====================================================================================================================
# Stomper Kreeg

# --- Kreeg's Mug 18425 (held in off-hand, Use) -----------------------------------------------------------------------

kreegs_brew_217046 = _use_buff(
    217046, "Kreeg's Brew", School.NATURE, _BREW_COOLDOWN_MS, _BREW_MS,
    [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_HEAL, sp_potency=_BREW_HEAL_POTENCY,
            potency_kind='heal_periodic', amplitude=1000, implicit_target_a=_TARGET_UNIT_CASTER),
     Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_ENERGIZE, base_points=_BREW_MANA_TICK - 1,
            misc_value=_POWER_MANA, amplitude=1000, implicit_target_a=_TARGET_UNIT_CASTER, scale_amount=True)],
    _ICON_DRINK, _SV_DRINK,
    'Take a long drink, restoring {pot1} health and $s2 mana every $t1 sec for $d.',
    'Restoring {pot1} health and $s2 mana every $t1 sec.',
    'Dire Maul list, Kreeg\'s Mug 18425 (Stomper Kreeg; held in off-hand, Spirit), the Use (G7 A): 2 min cooldown, off '
    'the GCD, 6 s on the wearer: each second a heal over time tick (spell power potency 30, T 1 s: about 400 a tick '
    'at 66, a heal like any HoT: crit and healing modifiers) and 20 mana (PERIODIC_ENERGIZE, scale_amount). Usable in '
    'combat; no sitting, no AuraInterruptFlags (damage and movement do not break it); not channeled. DefenseType '
    'MAGIC (a DmgClass NONE heal gets no spell power). An off-hand Use is never pressed by the bots (Uldaman G3). '
    'The stock row has no spell (a 10 min cooldown on an empty slot). Look: stock Drink 22734 (SV 101, icon 1687).',
    spell_level=1, DefenseType=_DMG_CLASS_MAGIC,
)

# --- Last Call Bell (new trinket, Use) --------------------------------------------------------------------------------

last_call_217047 = _use_buff(
    217047, 'Last Call', School.HOLY, _LAST_CALL_COOLDOWN_MS, _LAST_CALL_MS,
    [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_CASTING_SPEED_NOT_STACK,
            base_points=_LAST_CALL_PCT - 1, implicit_target_a=_TARGET_UNIT_CASTER)],
    _ICON_INNER_FOCUS, _SV_INNER_FOCUS,
    'Your next ' + str(_LAST_CALL_CHARGES) + ' heals with a cast time cast $s1% faster. Lasts $d.',
    'Casting speed increased by $s1%. Spent by heals with a cast time.',
    'Dire Maul list, Last Call Bell (Stomper Kreeg, new trinket, Spirit), the Use (G2 A, ruled by the user '
    '2026-12-07): 90 s cooldown, off the GCD, 20 s on the wearer: +30% casting speed (MOD_CASTING_SPEED_NOT_STACK '
    '65, BasePoints 29 + DieSides 1) with 3 charges (ProcCharges 3, spell_proc Charges 3). spell_proc: the wearer\'s '
    'helpful magic and none class spells (0x4400), cast phase (once per finished cast), 100%; '
    'spell_dmaul_item_last_call keeps a heal (a direct or periodic heal effect) whose cast had a cast time (an instant '
    'or channeled heal, or one a proc made instant, spends none) and not an item\'s; each such cast spends a charge, '
    'the third ends the buff. Damage casts are hasted too while it lasts (G2 A). Joins the exclusive spell haste group '
    '1122 (G10 A; the row sits in source/classes/shaman/shaman_haste_group.py): it does not stack with another '
    'temporary casting speed buff (Bloodlust and Heroism left that group, so they stack). Percents and charges only '
    '(G9 A), so one spell on every tier (no scale="budget"): every tier shares the cooldown and the group row. '
    'Item auras get no Proc Chance (a 100% charge). A positive self aura: the bots press it. Look: stock Inner '
    'Focus 14751 (SV 4372, icon 101).',
    ProcTypeMask=_HEALS, ProcChance=100, ProcCharges=_LAST_CALL_CHARGES,
)
procs_on(last_call_217047, proc_flags=_HEALS, spell_phase_mask=_PROC_SPELL_PHASE_CAST, chance=100.0,
         charges=_LAST_CALL_CHARGES)
scripted_by(last_call_217047, 'spell_dmaul_item_last_call')
# The haste group row (G10 A) lives in source/classes/shaman/shaman_haste_group.py, the server-wide haste group file:
# source/items loads with no spell_group ids, so spell_group() cannot run here (INT adds `spell_group(1122, 217047)`).

# =====================================================================================================================
# Guard Mol'dar (the chest)

# --- Counterattack Lodestone 18537 (trinket, Equip) ------------------------------------------------------------------

counterattack_strike_217050 = spell(
    id=217050, name='Counterattack', school=School.NORMAL, attributes=_ATTR0_NO_ACTIVE_DEFENSE, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=_COUNTER_BASE_POTENCY, potency_kind='direct',
                    time_basis_ms=_PROC_PAYOUT_MS, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_RIPOSTE,
    notes='Dire Maul list, Counterattack Lodestone 18537: the strike 217049 triggers on the enemy the wearer\'s hit '
          'landed on. Physical, base potency 200 (a flat amount on the level curve, no attack power: "a flat '
          'potency", the HANDOFF; about 380 on average at level 60, 362 at the minimum roll, before armor: a MELEE '
          'DefenseType puts a pure base potency line on the attack power rebase side, so 200 resolves to 361.8 baked, '
          'not the 245 a spell power side line would give), T 1.5 s; the tier copies scale it by item level. '
          'DefenseType MELEE (armor applies, melee crit) with NO_ACTIVE_DEFENSE (it follows a landed hit: no dodge, '
          'parry or block). NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: stock Riposte 14251 (SV 3799, icon 278).',
    raw_overrides=_raw('Strikes the enemy for {pot1} Physical damage.', spell_level=1, DefenseType=_DMG_CLASS_MELEE,
                       SpellVisualID_1=_SV_RIPOSTE, AttributesEx=_ATTR1_NO_REFLECTION,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

counterattack_217049 = spell(
    id=217049, name='Counterattack', school=School.NORMAL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_COUNTER_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL,
                    trigger_spell=counterattack_strike_217050.id, implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_RIPOSTE,
    notes='Dire Maul list, Counterattack Lodestone 18537: the readied riposte, a visible 10 s buff on the wearer '
          '(triggered by 217048 after a parry). A PROC_TRIGGER_SPELL aura with 1 charge: the wearer\'s next landed '
          'melee or ranged hit (auto attack or ability, 0x154; damage type, hit phase, normal or critical, 100%) '
          'spends it and casts 217050 on the enemy hit; a cleave spends the charge on its first target (the aura is '
          'gone for the rest: one per cast). A parry while it is up refreshes it to 10 s (no stack, still 1 charge). '
          'Triggered hits never spend it (no TRIGGERED_CAN_PROC). No internal cooldown: one payout per own hit after '
          'a parry. SUPPRESS_CASTER_PROCS. Not passive.',
    raw_overrides=_raw('Your next melee or ranged hit strikes the enemy for an extra '
                       + pot_text(counterattack_strike_217050) + ' Physical damage.',
                       'Your next melee or ranged hit strikes again.', spell_level=1,
                       ProcTypeMask=_WEAPON_HITS, ProcChance=100, ProcCharges=1,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)
procs_on(counterattack_217049, proc_flags=_WEAPON_HITS, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=100.0, charges=1)

counterattack_lodestone_217048 = _equip_aura(
    217048, 'Counterattack Lodestone', School.NORMAL,
    [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL,
            trigger_spell=counterattack_217049.id, implicit_target_a=_TARGET_UNIT_CASTER)],
    'After you parry an attack, your next melee or ranged hit within $217049d deals an extra '
    + pot_text(counterattack_strike_217050) + ' Physical damage.',
    _ICON_RIPOSTE,
    'Dire Maul list, Counterattack Lodestone 18537 (Guard Mol\'dar, from the chest; trinket, Strength and Parry), the '
    'Equip: a passive PROC_TRIGGER_SPELL aura. spell_proc: melee hits taken (auto attacks and melee abilities, 0x28) '
    'that the wearer parried (hit mask PARRY 0x20), every spell type, no phase mask (TAKEN flags ignore it), 100%, no '
    'internal cooldown (the '
    'payout is one per own hit after a parry); triggers 217049 on the wearer (TARGET_UNIT_CASTER, so the attacker '
    'the engine hands the trigger is ignored). Item auras get no Proc Chance. Replaces the stock Equips 13665 (+20 '
    'Parry rating) and 9332 (+22 attack power), absorbed into the budget. Pure data. scale="budget": the copy '
    'carries its own buff, strike and proc rows.',
    proc_type_mask=_MELEE_TAKEN, proc_chance=100,
)
procs_on(counterattack_lodestone_217048, proc_flags=_MELEE_TAKEN, spell_type_mask=_PROC_SPELL_TYPE_MASK_ALL,
         hit_mask=_PROC_HIT_PARRY, chance=100.0)

# =====================================================================================================================
# Alzzin the Wildshaper

# --- Razor Gauntlets 18326 (plate hands, Equip) ----------------------------------------------------------------------

razor_thorns_217052 = spell(
    id=217052, name='Razor Thorns', school=School.ARCANE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=_RAZOR_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=_RAZOR_POTENCY, potency_kind='direct',
                    time_basis_ms=_PROC_PAYOUT_MS, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_THORNS,
    notes='Dire Maul list, Razor Gauntlets 18326: the thorns, cast by the wearer (triggered by 217051) at the '
          'attacker that struck it in melee. Arcane (the stock 20886\'s school), attack power potency 5 (a Strength '
          'item), T 1.5 s: about 60 a hit at 66, at most one every 2 s. DefenseType MAGIC (spell crit, resistances, '
          'no armor). 40 yd. NO_REFLECTION, SUPPRESS_CASTER_PROCS. Not a damage shield (module docstring). Look: no '
          'visual of its own (the stock thorns had none), Thorns icon 53.',
    raw_overrides=_raw('Deals {pot1} Arcane damage to the attacker.', spell_level=1, DefenseType=_DMG_CLASS_MAGIC,
                       AttributesEx=_ATTR1_NO_REFLECTION, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

razor_gauntlets_217051 = _equip_aura(
    217051, 'Razor Gauntlets', School.ARCANE,
    [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL,
            trigger_spell=razor_thorns_217052.id, implicit_target_a=_TARGET_UNIT_CASTER)],
    'When struck in melee, deals ' + pot_text(razor_thorns_217052) + ' Arcane damage to the attacker. This effect '
    'cannot occur more than once every 2 sec.',
    _ICON_RAZOR,
    'Dire Maul list, Razor Gauntlets 18326 (Alzzin the Wildshaper; plate hands, Strength), the Equip (G5 A: the '
    'stock thorns 20886, a flat 3 Arcane, rebuilt on potency): a passive PROC_TRIGGER_SPELL aura on the wearer. '
    'spell_proc: landed melee hits taken (auto attacks and melee abilities, 0x28), every spell type, no phase mask '
    '(TAKEN flags ignore it), '
    'normal or critical, 100%, 2 s internal cooldown (attempts grow with the number of attackers; Systems.md section '
    '5: a pack pays what one boss swinging every 2 s pays). The engine casts the trigger at the proc target, which '
    'for a hit taken is the attacker. Item auras get no Proc Chance. A proc, not a DAMAGE_SHIELD aura: the module '
    'docstring says why. Pure data. scale="budget".',
    proc_type_mask=_MELEE_TAKEN, proc_chance=100,
)
procs_on(razor_gauntlets_217051, proc_flags=_MELEE_TAKEN, spell_type_mask=_PROC_SPELL_TYPE_MASK_ALL,
         hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=100.0, cooldown_ms=_RAZOR_ICD_MS)
