"""
The Zul'Gurub list item effects (the Zul'Gurub gear stage, ZGG-FX1; HANDOFF section 5.1): the seven stock effects kept
by ruling Z6 B, rebuilt as potency spells in the stock spell's look (school, icon, visual), Nat Pagle's Broken Reel's
Use turned into a Haste buff (Z7 A), and the two new trinkets' effects (Renataki's Thousand Cuts, Vial of the Low
Tide). Jin'do's Bag of Whammies has no effect (Z8 A). The items are zul_gurub.py (ZGG-LIST); no stock spell survives on
any list item.

Every spell here is declared at the Heroic tier (76 Epic, the `raid_t1` ladder's effect reference) and carried with
`scale="budget"`: the Normal tier (66 Epic) gets a copy scaled by budget(66) / budget(76) (lib/item_spell_copies.py,
ids from the `item_spell_copy` block at the write run). Damage and healing scale through potency, the stat buffs (Haste
and Mastery rating on the secondary curve's ratio, Agility on the primary's) and the mana restore (`scale_amount`)
through their amounts. No C++: every effect is pure data.

Ids: the `zul_gurub_items` reservation 216400-216499 (source/ids.yaml); the list effects take 216400-216409, their
helpers 216410-216419.

  216400  Drain Life               Ancient Hakkari Manslayer 19852, Chance on hit (2 ppm, the stock rate): Shadow
                                   damage, attack power potency 65, and its effect 2 triggers 216410. Replaces 24585.
  216401  Jeklik's Crushing Blow   Jeklik's Crusher 19918, Chance on hit (3 ppm): Physical, attack power potency 80, no
                                   dodge, parry or block. Replaces 24257.
  216402  Zulian Slice             Zulian Slicer 19901, Chance on hit (1.2 ppm): Nature, attack power potency 110.
                                   Replaces 24251 (the junk slots 9141 and 24591 are absorbed into the budget).
  216403  Decapitate               Halberd of Smiting 19874, Equip: the stock 25669 shape, a proc aura that triggers
                                   216411 on landed melee swings and melee abilities at 1 proc per minute (its stock
                                   spell_proc row). Replaces 25669 / 24241.
  216404  Shadow Bolt              Arlokk's Grasp 19910, Chance on hit (3.5 ppm, off-hand swings): Shadow, attack power
                                   potency 75, a missile. Replaces 18205.
  216405  Mar'li's Brain Boost     Mar'li's Eye 19930, Use (3 min): 60 mana every 5 sec for 30 sec (`scale_amount`).
                                   Replaces 24268.
  216406  Pagle's Broken Reel      Nat Pagle's Broken Reel 19947, Use (75 sec): 15 sec, Haste rating +65 (Z7 A).
                                   Replaces 24610 (+79 spell hit, a dead stat).
  216407  Renataki's Thousand Cuts Renataki's Thousand Cuts (new trinket), Equip: landed melee and ranged hits, 10%,
                                   45 sec internal cooldown, trigger 216408.
  216408  Thousand Cuts            10 sec on the wearer: Agility +60.
  216409  Low Tide                 Vial of the Low Tide (new trinket), Use (2 min): 20 sec, Mastery rating +75.
  216410  Drain Life               216400's heal on the wearer: attack power potency 50 (heal), about the damage dealt.
  216411  Decapitate               216403's strike: Physical, attack power potency 160, no dodge, parry or block.
  216412-216419  spare helpers

**Sizing** (proposals, STAGE-ZGG-FX1 report): an effect is worth about the stat budget the 0.7 effect discount took
off its item, at the declared tier: 0.3 x the item's full stat points (76 Epic: about 76 x the slot multiplier) x 0.1%
of output per point x 2,500 DPS, so about 32 DPS on a one-hander or trinket (slot 0.5625) and 57 on a two-hander. A
proc's damage is that times its average seconds between procs, at 2,500 attack power. The Uses and the buff spread the
same worth over their uptime (Reel 15 / 75 sec, Vial 20 / 120 sec, Thousand Cuts about 10 / 47 sec).

Proc rules (docs/Systems.md section 5): item "Chance on hit" spells and item auras get no Proc Chance; the stock rates
stay (HANDOFF section 4 note 1). Every payout carries SUPPRESS_CASTER_PROCS, so none feeds another proc. None of the
looks were checked in game.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import pot_text, procs_on, spell

_TEXT_MASKS = {
    'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '',
    'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712190,
}

# Implicit targets (SharedDefines.h Targets)
_TARGET_UNIT_CASTER = 1
_TARGET_UNIT_TARGET_ENEMY = 6

_ATTR0_PASSIVE = 0x00000040
_ATTR0_NO_ACTIVE_DEFENSE = 0x00200000  # no dodge, parry or block on a physical payout
_ATTR1_NO_REFLECTION = 0x00000080
_ATTR3_SUPPRESS_CASTER_PROCS = 0x00010000

_DMG_CLASS_MAGIC = 1
_DMG_CLASS_MELEE = 2

_POWER_MANA = 0
_STAT_AGILITY = 1  # MOD_STAT misc value (SharedDefines.h Stats)
# MOD_RATING masks: CR_HASTE_MELEE | CR_HASTE_RANGED | CR_HASTE_SPELL (the stock haste rating auras' 917504) and
# CR_MASTERY 20 (Unit.h, custom). Both ride the level 60 secondary curve, so the Normal copies scale them by its ratio.
_HASTE_RATING_MASK = (1 << 17) | (1 << 18) | (1 << 19)
_MASTERY_RATING_MASK = 1 << 20

# spell_proc (SpellMgr.h)
_PROC_FLAG_DONE_MELEE_AUTO_ATTACK = 0x00000004
_PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS = 0x00000010
_PROC_FLAG_DONE_RANGED_AUTO_ATTACK = 0x00000040
_PROC_FLAG_DONE_SPELL_RANGED_DMG_CLASS = 0x00000100
_PROC_SPELL_TYPE_DAMAGE = 0x1
_PROC_SPELL_PHASE_HIT = 0x2
_PROC_HIT_NORMAL_OR_CRITICAL = 0x1 | 0x2

_MELEE_HITS = _PROC_FLAG_DONE_MELEE_AUTO_ATTACK | _PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS  # 0x14, the stock 25669 mask
_WEAPON_HITS = _MELEE_HITS | _PROC_FLAG_DONE_RANGED_AUTO_ATTACK | _PROC_FLAG_DONE_SPELL_RANGED_DMG_CLASS

# Stock looks and icons, read from Spell.dbc (none checked in game yet).
_SV_DRAIN_LIFE = 7293           # Drain Life 24585
_ICON_DRAIN_LIFE = 546
_SV_CRUSHING_BLOW = 121         # Jeklik's Crushing Blow 24257 (and Decapitate 24241)
_ICON_CRUSHING_BLOW = 245
_SV_ZULIAN_SLICE = 3882         # Zulian Slice 24251
_ICON_ZULIAN_SLICE = 68         # G-7 B: the stock poison icon (the stock row's icon 1 is a blank placeholder)
_SV_SHADOW_BOLT = 64            # Shadow Bolt 18205
_ICON_SHADOW_BOLT = 213
_SHADOW_BOLT_SPEED = 20.0       # 18205's missile
_SV_BRAIN_BOOST = 306           # Mar'li's Brain Boost 24268
_ICON_BRAIN_BOOST = 1738
_SV_BROKEN_REEL = 7300          # Pagle's Broken Reel 24610
_ICON_BROKEN_REEL = 133
_ICON_DECAPITATE_AURA = 1       # Decapitate 25669's icon
_SV_LIGHTNING_SPEED = 4345      # Lightning Speed 28093 (an Agility buff)
_ICON_LIGHTNING_SPEED = 2010
_ICON_BLADE_FLURRY = 1477       # Blade Flurry 13877 (Renataki, the loa of rogues)
_SV_TIDAL_CHARM = 657           # Tidal Charm 835
_ICON_TIDAL_CHARM = 94

# An off-GCD proc payout's time basis (the Deadmines items' precedent).
_PROC_PAYOUT_MS = 1500

_THOUSAND_CUTS_CHANCE = 10.0
_THOUSAND_CUTS_ICD_MS = 45000


def _raw(desc: str = '', aura_desc: str = '', spell_level: int = 0, **more) -> dict:
    return {'SpellClassSet': 0, 'EquippedItemClass': -1, 'SpellLevel': spell_level, 'CastingTimeIndex': 1,
            'Description_Lang_enUS': desc, 'AuraDescription_Lang_enUS': aura_desc, **_TEXT_MASKS, **more}


def _strike(spell_id: int, name: str, school: int, ap_potency: float, icon: int, visual: int, desc: str, notes: str,
            *, defense: int, attributes: int = 0, **more) -> object:
    """A one-target proc payout cast by the wearer on its enemy (direct, attack power potency, T 1.5 s)."""
    return spell(
        id=spell_id, name=name, school=school, attributes=attributes, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=ap_potency, potency_kind='direct',
                        time_basis_ms=_PROC_PAYOUT_MS, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=_raw(desc, spell_level=1, DefenseType=defense, SpellVisualID_1=visual,
                           AttributesEx=_ATTR1_NO_REFLECTION, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS, **more),
    )


def _use_buff(spell_id: int, name: str, school: int, cooldown_ms: int, duration_ms: int, effect: Effect, icon: int,
              visual: int, desc: str, aura_desc: str, notes: str) -> object:
    """An item Use: a visible buff on the wearer, off the GCD, the item's cooldown on the spell."""
    return spell(
        id=spell_id, name=name, school=school, cast_time_ms=0, cooldown_ms=cooldown_ms, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=duration_ms, effects=[effect],
        spell_icon_id=icon, notes=notes,
        raw_overrides=_raw(desc, aura_desc, SpellVisualID_1=visual, StartRecoveryCategory=0, StartRecoveryTime=0,
                           AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
    )


# =====================================================================================================================
# The five chance-on-hit weapons (Z6 B)

# --- Ancient Hakkari Manslayer 19852 (one-hand axe, Chance on hit 2 ppm) ---------------------------------------------

drain_life_heal_216410 = spell(
    id=216410, name='Drain Life', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL, ap_potency=50.0, potency_kind='heal', time_basis_ms=_PROC_PAYOUT_MS,
                    implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_DRAIN_LIFE,
    notes='Zul\'Gurub list, Ancient Hakkari Manslayer 19852: the heal half of the drain, triggered by 216400\'s '
          'effect 2 on the wearer (TARGET_UNIT_CASTER). Attack power potency 50 (heal), about the damage 216400 deals '
          '(heal potency carries the heal multipliers, so the same amount takes a smaller number). DefenseType MAGIC '
          '(a DmgClass NONE heal would get no attack power). SUPPRESS_CASTER_PROCS. Look: the stock drain (no visual '
          'of its own).',
    raw_overrides=_raw('Heals you for {pot1}.', spell_level=1, DefenseType=_DMG_CLASS_MAGIC,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

hakkari_drain_life_216400 = spell(
    id=216400, name='Drain Life', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=65.0, potency_kind='direct', time_basis_ms=_PROC_PAYOUT_MS,
               implicit_target_a=_TARGET_UNIT_TARGET_ENEMY),
        Effect(type=EffectType.TRIGGER_SPELL, trigger_spell=drain_life_heal_216410.id,
               implicit_target_a=_TARGET_UNIT_TARGET_ENEMY),
    ],
    spell_icon_id=_ICON_DRAIN_LIFE,
    notes='Zul\'Gurub list, Ancient Hakkari Manslayer 19852 (Hakkar), Chance on hit at the stock 2 procs per minute '
          '(the item\'s ppm): replaces Drain Life 24585 (a flat 48 to 54 health leech). Effect 1 Shadow damage, '
          'attack power potency 65 (a Strength weapon), T 1.5 s; effect 2 triggers 216410, the heal on the wearer. '
          'DefenseType MAGIC (the stock one). NO_REFLECTION, SUPPRESS_CASTER_PROCS. scale="budget": 65 is the Heroic '
          '(76 Epic) number, the Normal copy x budget(66) / budget(76). Look: stock 24585 (SV 7293, icon 546).',
    raw_overrides=_raw('Steals {pot1} life from target enemy.', spell_level=1, DefenseType=_DMG_CLASS_MAGIC,
                       SpellVisualID_1=_SV_DRAIN_LIFE, AttributesEx=_ATTR1_NO_REFLECTION,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

# --- Jeklik's Crusher 19918 (two-hand mace, Chance on hit 3 ppm) -----------------------------------------------------

jekliks_crushing_blow_216401 = _strike(
    216401, "Jeklik's Crushing Blow", School.NORMAL, 80.0, _ICON_CRUSHING_BLOW, _SV_CRUSHING_BLOW,
    'Wounds the target for {pot1} damage.',
    'Zul\'Gurub list, Jeklik\'s Crusher 19918 (Jeklik), Chance on hit at the stock 3 procs per minute: replaces 24257 '
    '(a flat 200 to 220 wound). Physical, attack power potency 80, T 1.5 s, DefenseType MELEE (armor and melee crit) '
    'with NO_ACTIVE_DEFENSE (no dodge, parry or block). NO_REFLECTION, SUPPRESS_CASTER_PROCS. scale="budget". Look: '
    'stock 24257 (SV 121, icon 245).',
    defense=_DMG_CLASS_MELEE, attributes=_ATTR0_NO_ACTIVE_DEFENSE,
)

# --- Zulian Slicer 19901 (one-hand sword, Chance on hit 1.2 ppm) -----------------------------------------------------

zulian_slice_216402 = _strike(
    216402, 'Zulian Slice', School.NATURE, 110.0, _ICON_ZULIAN_SLICE, _SV_ZULIAN_SLICE,
    'Slices the enemy for {pot1} Nature damage.',
    'Zul\'Gurub list, Zulian Slicer 19901 (Thekal), Chance on hit at the stock 1.2 procs per minute: replaces 24251 (a '
    'flat 72 to 96 Nature). Nature, attack power potency 110 (an Agility sword), T 1.5 s, DefenseType MELEE (the stock '
    'one: melee crit) with NO_ACTIVE_DEFENSE. NO_REFLECTION, SUPPRESS_CASTER_PROCS. scale="budget". Look: stock 24251 '
    '(SV 3882); icon 68, the stock poison icon (G-7 B; the stock row\'s icon 1 is a blank placeholder).',
    defense=_DMG_CLASS_MELEE, attributes=_ATTR0_NO_ACTIVE_DEFENSE,
)

# --- Halberd of Smiting 19874 (polearm, Equip: the stock Decapitate proc aura) ----------------------------------------

decapitate_strike_216411 = _strike(
    216411, 'Decapitate', School.NORMAL, 160.0, _ICON_CRUSHING_BLOW, _SV_CRUSHING_BLOW,
    'Attempts to decapitate the target, causing {pot1} damage.',
    'Zul\'Gurub list, Halberd of Smiting 19874: the strike 216403 triggers (replaces 24241, a flat 452 to 676). '
    'Physical, attack power potency 160, T 1.5 s, DefenseType MELEE with NO_ACTIVE_DEFENSE. Sized for about 1.5 procs '
    'a minute (1 ppm rolled on swings and on melee abilities). NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: stock 24241 '
    '(SV 121, icon 245).',
    defense=_DMG_CLASS_MELEE, attributes=_ATTR0_NO_ACTIVE_DEFENSE,
)

decapitate_216403 = spell(
    id=216403, name='Decapitate', school=School.NORMAL, attributes=_ATTR0_PASSIVE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL,
                    trigger_spell=decapitate_strike_216411.id, implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_DECAPITATE_AURA,
    notes='Zul\'Gurub list, Halberd of Smiting 19874 (Mandokir), the Equip: the stock Decapitate 25669 shape (a '
          'passive PROC_TRIGGER_SPELL aura on the wearer, landed melee swings and melee abilities 0x14) with the new '
          'strike 216411. spell_proc: damage type, hit phase, normal or critical, 1 proc per minute (the stock 25669 '
          'row), no internal cooldown. Item auras get no Proc Chance. scale="budget": the copy carries its own strike '
          'and proc row.',
    raw_overrides=_raw('Chance to decapitate the target on a melee swing, causing '
                       + pot_text(decapitate_strike_216411) + ' damage.',
                       ProcTypeMask=_MELEE_HITS, ProcChance=100),
)
procs_on(decapitate_216403, proc_flags=_MELEE_HITS, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, ppm=1.0)

# --- Arlokk's Grasp 19910 (off-hand fist, Chance on hit 3.5 ppm) ----------------------------------------------------

arlokks_shadow_bolt_216404 = _strike(
    216404, 'Shadow Bolt', School.SHADOW, 75.0, _ICON_SHADOW_BOLT, _SV_SHADOW_BOLT,
    'Sends a shadowy bolt at the enemy causing {pot1} Shadow damage.',
    'Zul\'Gurub list, Arlokk\'s Grasp 19910 (Arlokk), Chance on hit at the stock 3.5 procs per minute (rolled on the '
    'off-hand\'s own swings, so about half that in practice): replaces 18205 (a flat 55 to 85 Shadow). Shadow, attack '
    'power potency 75 (an Agility fist), T 1.5 s, DefenseType MAGIC, a missile (Speed 20, the stock bolt). '
    'NO_REFLECTION, SUPPRESS_CASTER_PROCS. scale="budget". Look: stock 18205 (SV 64, icon 213).',
    defense=_DMG_CLASS_MAGIC, Speed=_SHADOW_BOLT_SPEED,
)

# =====================================================================================================================
# The two kept Uses (Z6 B, Z7 A)

brain_boost_216405 = _use_buff(
    216405, "Mar'li's Brain Boost", School.ARCANE, 180000, 30000,
    Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_ENERGIZE, base_points=59, misc_value=_POWER_MANA,
           amplitude=5000, implicit_target_a=_TARGET_UNIT_CASTER, scale_amount=True),
    _ICON_BRAIN_BOOST, _SV_BRAIN_BOOST,
    'Restores $s1 mana every $t1 sec for $d.', 'Restores $s1 mana every $t1 sec.',
    'Zul\'Gurub list, Mar\'li\'s Eye 19930 (Mar\'li), the Use: 3 min cooldown (the stock one), off the GCD, 30 s on '
    'the wearer: 60 mana every 5 s (PERIODIC_ENERGIZE, BasePoints 59 + DieSides 1), 360 in all. Replaces 24268 (the '
    'same shape at 60 a tick). A mana restore has no potency (not damage or healing): scale_amount makes the Normal '
    'copy scale it by budget(66) / budget(76). Look: stock 24268 (SV 306, icon 1738).',
)

broken_reel_216406 = _use_buff(
    216406, "Pagle's Broken Reel", School.ARCANE, 75000, 15000,
    Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_RATING, base_points=64, misc_value=_HASTE_RATING_MASK,
           implicit_target_a=_TARGET_UNIT_CASTER),
    _ICON_BROKEN_REEL, _SV_BROKEN_REEL,
    'Increases haste rating by $s1 for $d.', 'Haste rating increased by $s1.',
    'Zul\'Gurub list, Nat Pagle\'s Broken Reel 19947 (Gahz\'ranka), the Use (Z7 A): 75 s cooldown and 15 s (the stock '
    'ones), off the GCD: haste rating +65 (MOD_RATING, the stock melee + ranged + spell haste mask 917504; BasePoints '
    '64 + DieSides 1). Replaces 24610 (+79 spell hit rating, a dead stat). MOD_RATING on haste rides the level 60 '
    'secondary curve, so the Normal copy takes the secondary budget ratio (78 / 105), not the primary one. Look: stock '
    '24610 (SV 7300, icon 133).',
)

# =====================================================================================================================
# The two new trinkets

# --- Renataki's Thousand Cuts (Edge of Madness, Equip) ---------------------------------------------------------------

thousand_cuts_216408 = spell(
    id=216408, name='Thousand Cuts', school=School.NORMAL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=10000,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_STAT, base_points=59, misc_value=_STAT_AGILITY,
                    implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_LIGHTNING_SPEED,
    notes='Zul\'Gurub list, Renataki\'s Thousand Cuts: the buff 216407 triggers. 10 s on the wearer, Agility +60 '
          '(MOD_STAT, BasePoints 59 + DieSides 1); a new proc refreshes it (the internal cooldown is longer than the '
          'buff). A stat aura, so the Normal copy scales it (primary ratio). Visible, not passive. '
          'SUPPRESS_CASTER_PROCS. Look: stock Lightning Speed 28093 (SV 4345, icon 2010).',
    raw_overrides=_raw('Increases Agility by $s1 for $d.', 'Agility increased by $s1.',
                       SpellVisualID_1=_SV_LIGHTNING_SPEED, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

renatakis_thousand_cuts_216407 = spell(
    id=216407, name="Renataki's Thousand Cuts", school=School.NORMAL, attributes=_ATTR0_PASSIVE, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL,
                    trigger_spell=thousand_cuts_216408.id, implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_BLADE_FLURRY,
    notes='Zul\'Gurub list, Renataki\'s Thousand Cuts (Edge of Madness, new trinket), the Equip: a passive '
          'PROC_TRIGGER_SPELL aura that triggers 216408 on the wearer. spell_proc: landed melee and ranged swings and '
          'abilities (0x154), damage type, hit phase, normal or critical, 10%, 45 s internal cooldown (the trinket\'s '
          'throttle: attempts grow with haste and target count, Systems.md section 5), about 10 / 47 s uptime. Item '
          'auras get no Proc Chance. scale="budget": the copy carries its own buff and proc row.',
    raw_overrides=_raw('Your melee and ranged hits have a chance to increase your Agility by $216408s1 for $216408d.',
                       ProcTypeMask=_WEAPON_HITS, ProcChance=int(_THOUSAND_CUTS_CHANCE)),
)
procs_on(renatakis_thousand_cuts_216407, proc_flags=_WEAPON_HITS, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=_THOUSAND_CUTS_CHANCE,
         cooldown_ms=_THOUSAND_CUTS_ICD_MS)

# --- Vial of the Low Tide (Gahz'ranka, Use) --------------------------------------------------------------------------

low_tide_216409 = _use_buff(
    216409, 'Low Tide', School.FROST, 120000, 20000,
    Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_RATING, base_points=74,
           misc_value=_MASTERY_RATING_MASK, implicit_target_a=_TARGET_UNIT_CASTER),
    _ICON_TIDAL_CHARM, _SV_TIDAL_CHARM,
    'Increases mastery rating by $s1 for $d.', 'Mastery rating increased by $s1.',
    'Zul\'Gurub list, Vial of the Low Tide (Gahz\'ranka, new trinket), the Use: 2 min cooldown, off the GCD, 20 s on '
    'the wearer: mastery rating +75 (MOD_RATING, CR_MASTERY 20; BasePoints 74 + DieSides 1). On the secondary curve, '
    'so the Normal copy takes the secondary budget ratio. Look: stock Tidal Charm 835 (SV 657, icon 94).',
)
