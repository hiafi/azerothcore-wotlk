"""
The Wailing Caverns list item effects (the Wailing Caverns gear stage, WCG-FX; HANDOFF section 4.1; designer text:
docs/dungeons/wailing-caverns-rework.md ## Loot, rulings 64 and 65): the four new trinkets' effects (Pythas's
Lightning Rod, Thunder Lizard's Horn, Ripclaw's Collar, Naralex's Dreamcatcher) and the two stock weapon procs rebuilt
on potency (Stinging Viper's poison, Venomstrike's Venom Shot; G4 A). The items that carry them are the two LIST files
(wailing_caverns_pit.py: the Dreamcatcher; wailing_caverns_chasm.py: the other five); the set bonuses are
wailing_caverns_sets.py, the hard mode effects wailing_caverns_hard_mode_effects.py. No stock effect spell survives on
a list item (HANDOFF 1.6): Stinging Viper's 18197 (shared with Serpent's Kiss 5426) and Venomstrike's 29636 / 29653
are simply dropped from their slots, never edited here.

Every scaled effect is `scale="budget"` on the `vanilla_dungeon` ladder: the declared numbers are the Heroic tier's
(66 Epic, the ladder's effect reference); the Normal tier (each item's own level, 22-28 Rare) and the three empowered
tiers (76 / 86 / 96 Epic) carry copies (lib/item_spell_copies.py). Damage and healing scale through potency, the
Horn's Haste rating on the secondary curve's ratio. A script casts its tier's copy (ItemSpellCopies::Resolve). The
scripts are modules/mod-dungeon-bosses src/WailingCaverns/wailing_caverns_items.cpp (ids mirrored in
WailingCavernsItemsLogic.h); the look-only Ripclaw is source/npcs/wailing_caverns/items.py (301360).

Ids: the `wailing_caverns_items` reservation (source/ids.yaml), list effect slice 218560-218589; this file
218560-218570, 218571-218589 spare.

  218560  Pythas's Lightning Rod   Equip: PROC_TRIGGER_SPELL. Landed damaging spells (harmful magic and none class: a
                                   direct hit or a damage over time's application; ticks never roll), 20%, 15 sec
                                   internal cooldown. spell_wc_item_pythass_lightning_rod: one roll per cast, the
                                   wearer's own spell that deals damage (not an item's), the target alive,
                                   attackable, in combat, not under a breakable crowd control, not on a player's side.
  218561  Called Lightning         Nature, base potency 350 (G5 A: flat), T 1.5 sec, on the target.
  218562  Stinging Viper           Equip: PROC_TRIGGER_SPELL (G4 A). Landed melee swings and abilities, 15%, 15 sec
                                   internal cooldown. spell_wc_item_stinging_viper: one roll per cast, the enemy hit
                                   by the payout rule above.
  218563  Stinging Venom           Nature poison on the enemy (dispel type Poison), attack power potency 3 a tick, a
                                   tick every 3 sec for 15 sec; a new one replaces the old.
  218564  Thunderous Bellow        Thunder Lizard's Horn, Use (2 min, off the GCD, G8 A): 15 sec, Haste rating +100
                                   (MOD_RATING). Pure data.
  218565  Call Ripclaw             Ripclaw's Collar, Use (2 min, off the GCD, G6 A): an enemy-targeted DUMMY, 30 yd.
                                   spell_wc_item_ripclaws_collar refuses a target that is not in combat, is under a
                                   breakable crowd control or is on a player's side; on the hit the look-only Ripclaw
                                   (301360) appears beside the wearer and leaps at the target; on landing (at most 1
                                   sec later) the wearer strikes with the tier's 218566; Ripclaw leaves 2 sec after.
  218566  Ripclaw's Pounce         Physical, base potency 1400 (G5 A: flat), T 1.5 sec, armor applies, no dodge,
                                   parry or block.
  218567  Venomstrike              Equip: PROC_TRIGGER_SPELL (G4 A). Landed ranged auto shots and ranged abilities
                                   (the stock 29636's 0x140), 20%, 10 sec internal cooldown.
                                   spell_wc_item_venomstrike: one roll per cast, the payout rule above.
  218568  Venom Shot               Nature, ranged attack power potency 25, T 1.5 sec.
  218569  Naralex's Dreamcatcher   Equip: PROC_TRIGGER_SPELL (G7 A). Landed helpful spells (magic and none class; no
                                   periodic ticks), heal and no-heal types (a heal over time's application lands with
                                   no heal), 25%, 10 sec internal cooldown. spell_wc_item_naralexs_dreamcatcher: one
                                   roll per cast, the wearer's own heal (a direct heal or a heal over time, not an
                                   item's), its target alive.
  218570  Pleasant Dream           Heal over time on the heal's target, spell power potency 6 a tick, a tick every 2
                                   sec for 6 sec; a new one refreshes it (one per target per wearer).

Thunder Lizard's Horn is pure data; the other five need small scripts (one roll per cast and the target rules; the
Collar's refusal and Ripclaw).

**Why flat chances, not procs per minute** (G4 A, the HANDOFF asks FX to name it): docs/Systems.md section 5 makes
every new proc a flat percent with an internal cooldown ("Don't use it [PPM] for new designs"); the Stockade's Prison
Shank kept the stock 2 PPM shape before that line was enforced. The internal cooldowns are the throttle against haste
and cleaves.

**Venom Shot reads ranged attack power** through SPELL_ATTR0_USES_RANGED_SLOT (SpellInfo::IsRangedWeaponSpell) on a
MAGIC class spell: Unit::SpellDamageBonusDone then takes RANGED_ATTACK power, while Spell's attack type stays
BASE_ATTACK (only a RANGED damage class sets it), so no ammo is checked or taken and the shot rolls spell hit and spell
crit like the stock 29653 (also MAGIC class). A triggered cast skips the slot's extra 0.5 sec cast time.

**Sizing** (proposals, STAGE-WCG-FX report; the Zul'Gurub FX-1 method at the Heroic tier, the Dire Maul FX-1 numbers):
an effect is worth about the stat budget the 0.7 effect discount took off its item, 0.3 x the item's stat points x
0.1% of output a point x 2,000 (the 66 output target): about 22 a second on a trinket, about 17 on a one-hand weapon
or a bow, spread over the effect's rate or uptime. Potency at level 60 (lib/potency.py; about 600 spell power, 2,000
attack power): a base potency point on the spell side about 1.28 a hit, on the attack power side about 1.90; Venom
Shot 25 about 295; Stinging Venom 3 about 71 a tick; Pleasant Dream 6 about 164 a tick. Proc rules (docs/Systems.md
section 5): item auras get no Proc Chance; every payout carries SUPPRESS_CASTER_PROCS (none feeds a proc); triggered
spells never proc these (no TRIGGERED_CAN_PROC). None of the looks were checked in game.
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
_TARGET_UNIT_TARGET_ALLY = 21

_ATTR0_USES_RANGED_SLOT = 0x00000002    # ranged attack power on the strike (module docstring)
_ATTR0_PASSIVE = 0x00000040
_ATTR0_NO_ACTIVE_DEFENSE = 0x00200000   # no dodge, parry or block on a physical payout
_ATTR1_NO_REFLECTION = 0x00000080
_ATTR2_IGNORE_LINE_OF_SIGHT = 0x00000004
_ATTR3_SUPPRESS_CASTER_PROCS = 0x00010000

_DMG_CLASS_MAGIC = 1
_DMG_CLASS_MELEE = 2
_DISPEL_MAGIC = 1
_DISPEL_POISON = 4

# MOD_RATING mask CR_HASTE_MELEE | CR_HASTE_RANGED | CR_HASTE_SPELL (the stock haste rating auras' value, Kiss of the
# Spider 28866): on the level 60 secondary curve, so each tier's copy takes the secondary-curve ratio.
_HASTE_RATING_MASK = (1 << 17) | (1 << 18) | (1 << 19)

# spell_proc (SpellMgr.h)
_PROC_FLAG_DONE_MELEE_AUTO_ATTACK = 0x00000004
_PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS = 0x00000010
_PROC_FLAG_DONE_RANGED_AUTO_ATTACK = 0x00000040
_PROC_FLAG_DONE_SPELL_RANGED_DMG_CLASS = 0x00000100
_PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS = 0x00000400
_PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_NEG = 0x00001000
_PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS = 0x00004000
_PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x00010000
_PROC_SPELL_TYPE_DAMAGE = 0x1
_PROC_SPELL_TYPE_HEAL = 0x2
_PROC_SPELL_TYPE_NO_DMG_HEAL = 0x4
_PROC_SPELL_PHASE_HIT = 0x2
_PROC_HIT_NORMAL_OR_CRITICAL = 0x1 | 0x2

_HARMFUL_SPELLS = _PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG | _PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_NEG      # 0x11000
_HELPFUL_SPELLS = _PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS | _PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS      # 0x4400
_MELEE_HITS = _PROC_FLAG_DONE_MELEE_AUTO_ATTACK | _PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS                     # 0x14
_RANGED_HITS = _PROC_FLAG_DONE_RANGED_AUTO_ATTACK | _PROC_FLAG_DONE_SPELL_RANGED_DMG_CLASS                  # 0x140
# A damage over time's or a heal over time's application lands with no damage and no heal (Unit::ProcSkillsAndAuras
# reports PROC_SPELL_TYPE_NO_DMG_HEAL, hit mask NORMAL): the Dreamcatcher keeps them (a heal over time's application
# rolls); the Rod does not (user U12 A: "your damaging spells" means hits that deal damage).
_HEAL_OR_APPLICATION = _PROC_SPELL_TYPE_HEAL | _PROC_SPELL_TYPE_NO_DMG_HEAL

# Stock looks and icons, read from Spell.dbc by spell (none checked in game yet).
_SV_LIGHTNING_STRIKE = 4229     # Lightning Strike 16614 (a bolt from above on the target)
_ICON_LIGHTNING_STRIKE = 320    # Lightning Strike 16614
_ICON_LIGHTNING_BOLT = 62       # Lightning Bolt 403
_SV_POISON = 19                 # Poison 18197 (the stock Stinging Viper proc)
_ICON_POISON = 68               # Poison 18197
_SV_BELLOWING_ROAR = 4939       # Bellowing Roar 18431
_ICON_CHALLENGING_ROAR = 957    # Challenging Roar 5209
_SV_POUNCE = 3942               # Pounce 9005
_ICON_POUNCE = 495              # Pounce 9005
_SV_VENOM_SHOT = 7510           # Venom Shot 29653 (the stock Venomstrike proc)
_ICON_VENOM_SHOT = 320          # Venom Shot 29653
_ICON_VENOMSTRIKE = 502         # Venom Shot 29636 (the stock equip)
_SV_REJUVENATION = 32           # Rejuvenation 774 (a heal over time)
_ICON_SLEEP = 44                # Sleep 700 / Hibernate 2637: a dream
_ICON_DREAM_VISION = 331        # Dream Vision 11403

# An off-GCD proc payout's time basis (the Deadmines items' precedent).
_PROC_PAYOUT_MS = 1500
# A triggered payout's range: far enough that the wearer's own target is always in it.
_PAYOUT_RANGE = 100.0

# Pythas's Lightning Rod
_ROD_CHANCE = 20.0
_ROD_ICD_MS = 15000
_ROD_BASE_POTENCY = 350.0
# Stinging Viper
_VIPER_CHANCE = 15.0
_VIPER_ICD_MS = 15000
_VENOM_MS = 15000
_VENOM_TICK_MS = 3000
_VENOM_POTENCY = 3.0            # a tick
# Thunder Lizard's Horn
_BELLOW_MS = 15000
_BELLOW_COOLDOWN_MS = 120000
_BELLOW_HASTE_RATING = 100
# Ripclaw's Collar
_COLLAR_COOLDOWN_MS = 120000
_COLLAR_RANGE = 30.0
_POUNCE_BASE_POTENCY = 1400.0
# Venomstrike
_VENOMSTRIKE_CHANCE = 20.0
_VENOMSTRIKE_ICD_MS = 10000
_VENOM_SHOT_POTENCY = 25.0
# Naralex's Dreamcatcher
_DREAMCATCHER_CHANCE = 25.0
_DREAMCATCHER_ICD_MS = 10000
_DREAM_MS = 6000
_DREAM_TICK_MS = 2000
_DREAM_POTENCY = 6.0            # a tick


def _raw(desc: str = '', aura_desc: str = '', spell_level: int = 0, **more) -> dict:
    return {'SpellClassSet': 0, 'EquippedItemClass': -1, 'SpellLevel': spell_level, 'CastingTimeIndex': 1,
            'Description_Lang_enUS': desc, 'AuraDescription_Lang_enUS': aura_desc, **_TEXT_MASKS, **more}


def _proc_trigger(trigger_spell: int) -> Effect:
    """A PROC_TRIGGER_SPELL aura on the wearer: the engine casts `trigger_spell` at the proc's target."""
    return Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=trigger_spell,
                  implicit_target_a=_TARGET_UNIT_CASTER)


def _equip_aura(spell_id: int, name: str, school: int, effects: list, desc: str, icon: int, notes: str, *,
                proc_type_mask: int, proc_chance: int) -> object:
    """A passive Equip aura on the wearer (an item's equip spell)."""
    return spell(
        id=spell_id, name=name, school=school, attributes=_ATTR0_PASSIVE, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=effects, spell_icon_id=icon, notes=notes,
        raw_overrides=_raw(desc, ProcTypeMask=proc_type_mask, ProcChance=proc_chance),
    )


# =====================================================================================================================
# Lord Pythas

# --- Pythas's Lightning Rod (new trinket, Equip) ---------------------------------------------------------------------

called_lightning_218561 = spell(
    id=218561, name='Called Lightning', school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=_PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=_ROD_BASE_POTENCY, potency_kind='direct',
                    time_basis_ms=_PROC_PAYOUT_MS, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_LIGHTNING_STRIKE,
    notes='Wailing Caverns list, Pythas\'s Lightning Rod: the strike, cast by the wearer (triggered by 218560) on the '
          'enemy its damaging spell hit. Nature, base potency 350 (G5 A, the doc\'s "flat potency for the strike": a '
          'flat amount on the level curve, no spell power; about 449 on average at level 60, the spell side\'s 0.48 '
          'base scale), T 1.5 s (an off-GCD payout); the tier copies scale it by item level. DefenseType MAGIC '
          '(spell crit, Nature resistance, no armor). 100 yd (a triggered cast still checks range). NO_REFLECTION, '
          'SUPPRESS_CASTER_PROCS. Look: stock Lightning Strike 16614 (SV 4229, icon 320).',
    raw_overrides=_raw('Calls down a bolt of lightning on the enemy for {pot1} Nature damage.', spell_level=1,
                       DefenseType=_DMG_CLASS_MAGIC, SpellVisualID_1=_SV_LIGHTNING_STRIKE,
                       AttributesEx=_ATTR1_NO_REFLECTION, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

pythass_lightning_rod_218560 = _equip_aura(
    218560, "Pythas's Lightning Rod", School.NATURE, [_proc_trigger(called_lightning_218561.id)],
    'Your damaging spells have a chance to call a lightning strike on the target, dealing '
    + pot_text(called_lightning_218561) + ' Nature damage.',
    _ICON_LIGHTNING_BOLT,
    'Wailing Caverns list, Pythas\'s Lightning Rod (Lord Pythas, new trinket, Intellect), the Equip (G5 A): a passive '
    'PROC_TRIGGER_SPELL aura that casts 218561 on the enemy hit. spell_proc: landed harmful magic and none class '
    'spells (0x11000), damage type only (user U12 A: a damage over time\'s no-damage application does not roll; '
    'periodic ticks are not in the flags), hit phase, normal or critical, 20%, 15 s internal cooldown (about one '
    'strike every 22 s while casting at 0.67 casts a second). spell_wc_item_pythass_lightning_rod: the wearer\'s own '
    'spell (not an item\'s) that deals damage (a direct damage or leech effect, or a periodic damage, leech or '
    'trigger aura), the enemy hit alive, attackable, in combat, not under a breakable crowd control and not on a '
    'player\'s side; one roll per cast (an area spell rolls for its first such target). Item auras get no Proc '
    'Chance. scale="budget": the copy carries its own strike and proc row.',
    proc_type_mask=_HARMFUL_SPELLS, proc_chance=int(_ROD_CHANCE),
)
procs_on(pythass_lightning_rod_218560, proc_flags=_HARMFUL_SPELLS, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=_ROD_CHANCE,
         cooldown_ms=_ROD_ICD_MS)
scripted_by(pythass_lightning_rod_218560, 'spell_wc_item_pythass_lightning_rod')

# --- Stinging Viper 6472 (one-hand mace, Equip) ----------------------------------------------------------------------

stinging_venom_218563 = spell(
    id=218563, name='Stinging Venom', school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=_PAYOUT_RANGE, duration_ms=_VENOM_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, ap_potency=_VENOM_POTENCY,
                    potency_kind='periodic', amplitude=_VENOM_TICK_MS, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_POISON,
    notes='Wailing Caverns list, Stinging Viper 6472: the poison (G4 A: the stock 18197 rebuilt on potency in the '
          'same shape), cast by the wearer (triggered by 218562) on the enemy hit. Nature, attack power potency 3 a '
          'tick (periodic, T 3 s: about 71 a tick at 66 and 2,000 attack power), a tick every 3 s for 15 s, dispel '
          'type Poison, no stacks: a new one replaces the old. DefenseType MAGIC (the stock 18197\'s: spell hit, '
          'Nature resistance). At 15% with a 15 s internal cooldown about one every 20 s, up about 75% of the time: '
          'about 18 damage a second. NO_REFLECTION, SUPPRESS_CASTER_PROCS (its ticks feed nothing). Look: stock '
          'Poison 18197 (SV 19, icon 68).',
    raw_overrides=_raw('Deals {pot1} Nature damage every $t1 sec for $d.', 'Poisoned: {pot1} Nature damage every $t1 '
                       'sec.', spell_level=1, DefenseType=_DMG_CLASS_MAGIC, DispelType=_DISPEL_POISON,
                       SpellVisualID_1=_SV_POISON, AttributesEx=_ATTR1_NO_REFLECTION,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

stinging_viper_218562 = _equip_aura(
    218562, 'Stinging Viper', School.NATURE, [_proc_trigger(stinging_venom_218563.id)],
    'Your melee hits have a chance to poison the target, dealing ' + pot_text(stinging_venom_218563)
    + ' Nature damage every $218563t1 sec for $218563d.',
    _ICON_POISON,
    'Wailing Caverns list, Stinging Viper 6472 (Lord Pythas, one-hand mace, Agility), the new Equip (G4 A): a passive '
    'PROC_TRIGGER_SPELL aura that casts 218563 on the enemy hit. spell_proc: landed melee swings and abilities (0x14, '
    'either hand), damage type, hit phase, normal or critical, 15%, 15 s internal cooldown (a flat chance, not the '
    'stock Chance on hit: module docstring). spell_wc_item_stinging_viper: one roll per cast (a cleave poisons one '
    'enemy), the enemy alive, attackable, in combat, not under a breakable crowd control and not on a player\'s side. '
    'Item auras get no Proc Chance. The stock 18197 (Poison, also on Serpent\'s Kiss 5426) is not touched: the item '
    'simply drops its Chance on hit slot. scale="budget": the copy carries its own poison and proc row.',
    proc_type_mask=_MELEE_HITS, proc_chance=int(_VIPER_CHANCE),
)
procs_on(stinging_viper_218562, proc_flags=_MELEE_HITS, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=_VIPER_CHANCE,
         cooldown_ms=_VIPER_ICD_MS)
scripted_by(stinging_viper_218562, 'spell_wc_item_stinging_viper')

# =====================================================================================================================
# Skum

# --- Thunder Lizard's Horn (new trinket, Use) ------------------------------------------------------------------------

thunderous_bellow_218564 = spell(
    id=218564, name='Thunderous Bellow', school=School.NATURE, cast_time_ms=0, cooldown_ms=_BELLOW_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_BELLOW_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_RATING,
                    base_points=_BELLOW_HASTE_RATING - 1, misc_value=_HASTE_RATING_MASK,
                    implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_CHALLENGING_ROAR,
    notes='Wailing Caverns list, Thunder Lizard\'s Horn (Skum, new trinket, Strength), the Use (G8 A): 2 min '
          'cooldown, off the GCD (StartRecoveryCategory 0), 15 s on the wearer: Haste rating +100 (MOD_RATING, the '
          'stock melee + ranged + spell haste mask 917504; BasePoints 99 + DieSides 1; about 10% at level 60, the '
          'Uldaman Two Lights note). Spell haste: it shortens casts and every GCD (Systems.md section 3). MOD_RATING '
          'on haste rides the level 60 secondary curve, so each tier\'s copy takes the secondary-curve ratio (the '
          'report and the test give the per-tier values). A rating, not a percent buff, so it joins no haste group. A '
          'positive self aura: the bots\' "use trinket" action presses it. Visible, not passive. '
          'SUPPRESS_CASTER_PROCS. Look: stock Bellowing Roar 18431 (SV 4939), Challenging Roar icon 957.',
    raw_overrides=_raw('Let out a thunderous bellow, increasing your haste rating by $s1 for $d.',
                       'Haste rating increased by $s1.', SpellVisualID_1=_SV_BELLOWING_ROAR, StartRecoveryCategory=0,
                       StartRecoveryTime=0, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

# =====================================================================================================================
# Lord Serpentis

# --- Ripclaw's Collar (new trinket, Use) -----------------------------------------------------------------------------

ripclaws_pounce_218566 = spell(
    id=218566, name="Ripclaw's Pounce", school=School.NORMAL, attributes=_ATTR0_NO_ACTIVE_DEFENSE, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=_PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=_POUNCE_BASE_POTENCY, potency_kind='direct',
                    time_basis_ms=_PROC_PAYOUT_MS, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_POUNCE,
    notes='Wailing Caverns list, Ripclaw\'s Collar: the pounce, cast by the wearer (triggered) from '
          'spell_wc_item_ripclaws_collar when Ripclaw lands on the target (at most 1 s after the Use). Physical, base '
          'potency 1400 (G5 A, the doc\'s "flat potency for the pounce": a flat amount on the level curve, no attack '
          'power; a MELEE DefenseType puts a pure base potency line on the attack power rebase side: about 2,659 on '
          'average at level 60 before armor), T 1.5 s; the tier copies scale it by item level. DefenseType MELEE '
          '(armor applies, melee crit) with NO_ACTIVE_DEFENSE (no dodge, parry or block). IGNORE_LINE_OF_SIGHT: the '
          'script checks the sight from where Ripclaw landed (from the wearer when no Ripclaw came). NO_REFLECTION, '
          'SUPPRESS_CASTER_PROCS (rolls no procs). Look: stock Pounce 9005 (SV 3942, icon 495).',
    raw_overrides=_raw('Ripclaw pounces the enemy for {pot1} Physical damage.', spell_level=1,
                       DefenseType=_DMG_CLASS_MELEE, SpellVisualID_1=_SV_POUNCE, AttributesEx=_ATTR1_NO_REFLECTION,
                       AttributesEx2=_ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

call_ripclaw_218565 = spell(
    id=218565, name='Call Ripclaw', school=School.NORMAL, cast_time_ms=0, cooldown_ms=_COLLAR_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=_COLLAR_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_POUNCE,
    notes='Wailing Caverns list, Ripclaw\'s Collar (Lord Serpentis, new trinket, Agility), the Use (G6 A): 2 min '
          'cooldown, off the GCD, an enemy-targeted DUMMY within 30 yd (the explicit target is the wearer\'s hostile '
          'target). spell_wc_item_ripclaws_collar (CheckCast) refuses a target that is not alive and attackable, not '
          'in combat, under a crowd control damage breaks or on a player\'s side (SPELL_FAILED_BAD_TARGETS). On the '
          'hit the look-only Ripclaw (301360) appears beside the wearer (a collision-checked spot), leaps at the '
          'target, and when it lands (at most 1 s later) the wearer casts the tier\'s 218566 on it from the wearer\'s '
          'event queue; Ripclaw leaves 2 s after the strike. One Ripclaw per wearer (an older one leaves). If Ripclaw '
          'cannot appear, the strike still lands. DefenseType NONE (no hit roll on the DUMMY). The Use is a harmful '
          'spell, so the bots\' "use trinket" action never presses it (the report). SUPPRESS_CASTER_PROCS. '
          'scale="budget": the copy carries its own pounce. Look: Ripclaw itself; Pounce icon 495.',
    raw_overrides=_raw('Ripclaw pounces your target for ' + pot_text(ripclaws_pounce_218566) + ' Physical damage. '
                       'The target must be in combat.',
                       StartRecoveryCategory=0, StartRecoveryTime=0, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)
scripted_by(call_ripclaw_218565, 'spell_wc_item_ripclaws_collar')

# --- Venomstrike 6469 (bow, Equip) -----------------------------------------------------------------------------------

venom_shot_218568 = spell(
    id=218568, name='Venom Shot', school=School.NATURE, attributes=_ATTR0_USES_RANGED_SLOT, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=_PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=_VENOM_SHOT_POTENCY, potency_kind='direct',
                    time_basis_ms=_PROC_PAYOUT_MS, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_VENOM_SHOT,
    notes='Wailing Caverns list, Venomstrike 6469: the strike (G4 A: the stock 29653 rebuilt on potency), cast by the '
          'wearer (triggered by 218567) on the enemy hit. Nature, ranged attack power potency 25 (USES_RANGED_SLOT on '
          'a MAGIC class spell: module docstring), T 1.5 s (an off-GCD payout): about 295 at 66 and 2,000 ranged '
          'attack power. DefenseType MAGIC (the stock 29653\'s: spell hit and crit, Nature resistance, no armor, no '
          'ammo). NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: stock Venom Shot 29653 (SV 7510, icon 320).',
    raw_overrides=_raw('Strikes the enemy with venom for {pot1} Nature damage.', spell_level=1,
                       DefenseType=_DMG_CLASS_MAGIC, SpellVisualID_1=_SV_VENOM_SHOT,
                       AttributesEx=_ATTR1_NO_REFLECTION, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

venomstrike_218567 = _equip_aura(
    218567, 'Venomstrike', School.NATURE, [_proc_trigger(venom_shot_218568.id)],
    'Your ranged attacks have a chance to strike the target with a Venom Shot, dealing '
    + pot_text(venom_shot_218568) + ' Nature damage.',
    _ICON_VENOMSTRIKE,
    'Wailing Caverns list, Venomstrike 6469 (Lord Serpentis, bow, Agility), the new Equip (G4 A): a passive '
    'PROC_TRIGGER_SPELL aura that casts 218568 on the enemy hit. spell_proc: landed ranged auto shots and ranged '
    'abilities (0x140, the stock 29636\'s ProcTypeMask), damage type, hit phase, normal or critical, 20%, 10 s '
    'internal cooldown (about one every 15 s at one landed ranged attack a second: about 20 damage a second). '
    'spell_wc_item_venomstrike: one roll per cast (a Multi-Shot rolls for its first target), the enemy alive, '
    'attackable, in combat, not under a breakable crowd control and not on a player\'s side. Item auras get no Proc '
    'Chance. The stock 29636 / 29653 are not touched: the item simply drops its slot. scale="budget": the copy '
    'carries its own shot and proc row.',
    proc_type_mask=_RANGED_HITS, proc_chance=int(_VENOMSTRIKE_CHANCE),
)
procs_on(venomstrike_218567, proc_flags=_RANGED_HITS, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=_VENOMSTRIKE_CHANCE,
         cooldown_ms=_VENOMSTRIKE_ICD_MS)
scripted_by(venomstrike_218567, 'spell_wc_item_venomstrike')

# =====================================================================================================================
# Mutanus the Devourer

# --- Naralex's Dreamcatcher (new trinket, Equip) ---------------------------------------------------------------------

pleasant_dream_218570 = spell(
    id=218570, name='Pleasant Dream', school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=_PAYOUT_RANGE, duration_ms=_DREAM_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_HEAL, sp_potency=_DREAM_POTENCY,
                    potency_kind='heal_periodic', amplitude=_DREAM_TICK_MS,
                    implicit_target_a=_TARGET_UNIT_TARGET_ALLY)],
    spell_icon_id=_ICON_SLEEP,
    notes='Wailing Caverns list, Naralex\'s Dreamcatcher: the heal over time, cast by the wearer (triggered by '
          '218569) on the unit its heal landed on (the wearer included). Spell power potency 6 a tick '
          '(heal_periodic, T 2 s: about 164 a tick at 66 and 600 spell power), a tick every 2 s for 6 s (3 ticks, '
          'about 490 a Dream). One per target per wearer: a new proc refreshes it (no stack). Dispel type Magic '
          '(Rejuvenation\'s). DefenseType MAGIC (a DmgClass NONE heal would get no spell power). Visible, not '
          'passive. SUPPRESS_CASTER_PROCS (its ticks feed nothing). Look: stock Rejuvenation SV 32, Sleep icon 44.',
    raw_overrides=_raw('Heals the target for {pot1} every $t1 sec for $d.', 'A pleasant dream: healing {pot1} every '
                       '$t1 sec.', spell_level=1, DefenseType=_DMG_CLASS_MAGIC, DispelType=_DISPEL_MAGIC,
                       SpellVisualID_1=_SV_REJUVENATION, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

naralexs_dreamcatcher_218569 = _equip_aura(
    218569, "Naralex's Dreamcatcher", School.NATURE, [_proc_trigger(pleasant_dream_218570.id)],
    'Your heals have a chance to leave a Pleasant Dream on the target, healing it for '
    + pot_text(pleasant_dream_218570) + ' every $218570t1 sec for $218570d.',
    _ICON_DREAM_VISION,
    'Wailing Caverns list, Naralex\'s Dreamcatcher (Mutanus the Devourer, new trinket, Intellect), the Equip (G7 A): a '
    'passive PROC_TRIGGER_SPELL aura that casts 218570 on the unit the heal landed on. spell_proc: landed helpful '
    'magic and none class spells (0x4400; periodic ticks are not in the flags, so a heal over time\'s ticks roll '
    'nothing), heal or no-heal type (a heal over time\'s application lands with no heal), hit phase, normal or '
    'critical, 25%, 10 s internal cooldown (about one Dream every 17 s at 0.6 heals a second: about 30 healing a '
    'second before overhealing). spell_wc_item_naralexs_dreamcatcher: the wearer\'s own spell (not an item\'s) that '
    'heals (a direct heal effect or a periodic heal aura; a buff or a shield is not a heal), its target alive; one '
    'roll per cast (a Chain Heal rolls for its first target). Item auras get no Proc Chance. scale="budget": the copy '
    'carries its own Dream and proc row.',
    proc_type_mask=_HELPFUL_SPELLS, proc_chance=int(_DREAMCATCHER_CHANCE),
)
procs_on(naralexs_dreamcatcher_218569, proc_flags=_HELPFUL_SPELLS, spell_type_mask=_HEAL_OR_APPLICATION,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=_DREAMCATCHER_CHANCE,
         cooldown_ms=_DREAMCATCHER_ICD_MS)
scripted_by(naralexs_dreamcatcher_218569, 'spell_wc_item_naralexs_dreamcatcher')
