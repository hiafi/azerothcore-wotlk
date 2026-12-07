"""
The Stormwind Stockade list item effects (the Stormwind Stockade gear stage, SG-HM; HANDOFF section 3.2; designer
text: docs/dungeons/stormwind-stockade-rework.md ## Loot, "Loot list", approved 2026-11-30, rulings 40 and 41): the four
new trinkets' effects (Token of the Reprieve, Morbent's Last Draught, Thandol Span Charge, Thredd's Last Smoke Bomb)
and Prison Shank's new bleed. Iron Knuckles keeps its stock Pummel 13491 (no spell here; stormwind_stockade.py). The
items are stormwind_stockade.py (SG-LIST); the hard mode effects are stormwind_stockade_hard_mode_effects.py.

Every item here is `scale="budget"` on the `vanilla_dungeon` ladder: the declared numbers are the Heroic tier's (66
Epic, the ladder's effect reference), the Normal tier (27 Rare; Prison Shank's own 26 Rare) and the three empowered
tiers (76 / 86 / 96 Epic) carry copies (lib/item_spell_copies.py). Damage scales through potency, the Reprieve's Crit
rating on the secondary curve's ratio, the Draught's Intellect on the primary's. The Smoke Bomb's miss chance is a
percent and stays 10% on every tier (the Lantern's G5 A reading). A script casts its tier's copy
(ItemSpellCopies::Resolve). The scripts are modules/mod-dungeon-bosses src/Stockade/stockade_items.cpp (ids mirrored in
StockadeItemsLogic.h).

Ids: the `stormwind_stockade_items` reservation 216500-216539 (source/ids.yaml); the list effects take 216500-216519,
this file 216500-216509.

  216500  Token of the Reprieve   Equip: a passive DUMMY proc aura. Landed heals and heal over time ticks (triggered
                                  heals too), 100% in spell_proc: spell_stockade_item_token_of_the_reprieve takes
                                  only a heal on a friendly target (the wearer included, G7 A) whose health was below
                                  30% before the heal, rolls once per cast (50%), and casts the tier's 216501. 30 sec
                                  internal cooldown (spell_proc).
  216501  Reprieve                10 sec on the wearer: Crit rating +60 (MOD_RATING, the stock melee + ranged + spell
                                  crit mask 1792; 4.3% at level 60). On the secondary curve.
  216502  Morbent's Last Draught  Use (2 min, off the GCD): 15 sec on the wearer, Intellect +80 (MOD_STAT). Pure data.
  216503  Thandol Span Charge     Equip: a passive DUMMY proc aura. Landed melee and ranged swings and abilities, 15%,
                                  10 sec internal cooldown. spell_stockade_item_thandol_span_charge: one roll per
                                  cast, only an enemy alive, attackable, in combat, not under a breakable crowd
                                  control and carrying no fuse; casts the tier's 216504 on it.
  216504  Thandol Fuse            the lit fuse on the target: a 3 sec DUMMY debuff (its duration IS the fuse).
                                  spell_stockade_item_thandol_fuse: when it runs out, or the target dies with it,
                                  the wearer sets off the tier's 216505 at the target's spot (next update, never
                                  inside the removal); the wearer may be dead.
  216505  Thandol Blast           Fire, every enemy in combat within 5 yd of the spot, not under a breakable crowd
                                  control (spell_stockade_item_thandol_blast filters), attack power potency 100
                                  (T 1.5 sec). Castable while dead.
  216506  Thredd's Last Smoke Bomb  Use (2 min, off the GCD): an 8 sec visible DUMMY buff on the wearer;
                                  spell_stockade_item_smoke_bomb drops the tier's 216507 at the wearer's feet.
  216507  Smoke Bomb              the smoke: 8 sec, 5 yd ground aura (PERSISTENT_AREA_AURA, the dynobject enemy side):
                                  enemies inside it have 10% less chance to hit with melee and ranged attacks
                                  (MOD_HIT_CHANCE -10). spell_stockade_item_smoke_bomb_zone keeps it to enemies in
                                  combat and not under a breakable crowd control (G2 A).
  216508  Prison Shank            Equip: a passive PROC_TRIGGER_SPELL aura. Landed melee swings and abilities, 2
                                  procs per minute (the dagger's "Chance on hit" shape), trigger 216509 on the enemy
                                  hit. spell_stockade_item_prison_shank: one roll per cast, the enemy alive,
                                  attackable, in combat and not under a breakable crowd control.
  216509  Prison Shank            the bleed (G10 A, named like Bruegal's): Physical, mechanic bleed (no armor on the
                                  ticks), a tick every 3 sec for 12 sec, attack power potency 6 a tick; a new one
                                  replaces the old (no stacks).
  216510-216519  spare (list effects)

**Sizing** (proposals, STAGE-SG-HM report): the Zul'Gurub FX-1 method at the Heroic tier. An effect is worth about the
stat budget the 0.7 effect discount took off its item: about 0.3 x the item's full stat points x 0.1% of output a
point, spread over the effect's uptime or proc rate. Proc rules (docs/Systems.md section 5): item auras get no Proc
Chance; every payout carries SUPPRESS_CASTER_PROCS (none feeds a proc). None of the looks were checked in game.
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
_TARGET_DEST_CASTER = 18
_TARGET_DEST_DYNOBJ_ENEMY = 28
_TARGET_DEST_DEST = 87

_ATTR0_PASSIVE = 0x00000040
_ATTR0_ALLOW_CAST_WHILE_DEAD = 0x00800000
_ATTR0_AURA_IS_DEBUFF = 0x04000000
_ATTR1_NO_REFLECTION = 0x00000080
_ATTR3_SUPPRESS_CASTER_PROCS = 0x00010000
_ATTR5_ALWAYS_AOE_LINE_OF_SIGHT = 0x04000000

_DMG_CLASS_MAGIC = 1
_DMG_CLASS_MELEE = 2
_MECHANIC_BLEED = 15            # no armor on its ticks (Unit::IsDamageReducedByArmor)
_STAT_INTELLECT = 3             # MOD_STAT misc value (SharedDefines.h Stats)
_AURA_MOD_HIT_CHANCE = 54       # SPELL_AURA_MOD_HIT_CHANCE: melee and ranged hit chance (m_modMeleeHitChance, Ranged)
# MOD_RATING mask CR_CRIT_MELEE | CR_CRIT_RANGED | CR_CRIT_SPELL (1792, Clearance: PRISMATIC's): on the level 60
# secondary curve, so each tier's copy scales by the secondary-curve ratio.
_CRIT_RATING_MASK = (1 << 8) | (1 << 9) | (1 << 10)

# spell_proc (SpellMgr.h)
_PROC_FLAG_DONE_MELEE_AUTO_ATTACK = 0x00000004
_PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS = 0x00000010
_PROC_FLAG_DONE_RANGED_AUTO_ATTACK = 0x00000040
_PROC_FLAG_DONE_SPELL_RANGED_DMG_CLASS = 0x00000100
_PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS = 0x00000400
_PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS = 0x00004000
_PROC_FLAG_DONE_PERIODIC = 0x00040000
_PROC_SPELL_TYPE_DAMAGE = 0x1
_PROC_SPELL_TYPE_HEAL = 0x2
_PROC_SPELL_PHASE_HIT = 0x2
_PROC_HIT_NORMAL_OR_CRITICAL = 0x1 | 0x2
_PROC_ATTR_TRIGGERED_CAN_PROC = 0x2

_MELEE_HITS = _PROC_FLAG_DONE_MELEE_AUTO_ATTACK | _PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS                  # 0x14
_WEAPON_HITS = _MELEE_HITS | _PROC_FLAG_DONE_RANGED_AUTO_ATTACK | _PROC_FLAG_DONE_SPELL_RANGED_DMG_CLASS  # 0x154
# Landed heals: helpful magic and none class spells and periodic ticks (the Fragment of the Disks' 0x44400).
_HEALS = (_PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS | _PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS
          | _PROC_FLAG_DONE_PERIODIC)

# Stock looks and icons, read from Spell.dbc by spell (none checked in game yet).
_SV_DIVINE_FAVOR = 7424         # Divine Favor 20216
_ICON_LIGHTS_GRACE = 2141       # Light's Grace 31834 (a healer's reprieve)
_ICON_DIVINE_FAVOR = 104        # Divine Favor 20216
_SV_MIND_QUICKENING = 4370      # Mind Quickening 23723 (the Mind Quickening Gem's Use)
_SV_DRINK_POTION = 147          # Drink Potion 3359 (a draught)
_ICON_ARCANE_ELIXIR = 1315      # Arcane Elixir 11390 (a flask)
_SV_IGNITE = 764                # Ignite 3261: a small burn on the target, the lit fuse
_ICON_DARK_IRON_BOMB = 37       # Dark Iron Bomb 19784 (the Dark Iron dwarves' charge)
_SV_DARK_IRON_BOMB = 3819       # Dark Iron Bomb 19784 / Thorium Grenade 19769: the blast
_SV_SMOKE_BOMB = 804            # Smoke Bomb 7964 (the Defias smoke bomb)
_ICON_SMOKE_BOMB = 157          # Smoke Bomb 7964
_SV_SHANK = 611                 # Shank 15248 (Bruegal's Prison Shank look, the dungeon doc's)
_ICON_SHANK = 243               # Shank 15248

# An off-GCD proc payout's time basis (the Deadmines items' precedent).
_PROC_PAYOUT_MS = 1500

# Token of the Reprieve
_REPRIEVE_CHANCE = 50.0         # the script's roll, once per cast (spell_proc stays 100%: the threshold comes first)
_REPRIEVE_ICD_MS = 30000
_REPRIEVE_MS = 10000
_REPRIEVE_CRIT_RATING = 60      # 4.3% at level 60 (14 rating a percent)
_REPRIEVE_THRESHOLD_PCT = 30    # the ally's health before the heal
# Morbent's Last Draught
_DRAUGHT_MS = 15000
_DRAUGHT_COOLDOWN_MS = 120000
_DRAUGHT_INTELLECT = 80
# Thandol Span Charge
_CHARGE_CHANCE = 15.0
_CHARGE_ICD_MS = 10000
_FUSE_MS = 3000
_BLAST_RADIUS = 5.0
_BLAST_POTENCY = 100.0
# Thredd's Last Smoke Bomb
_SMOKE_MS = 8000
_SMOKE_COOLDOWN_MS = 120000
_SMOKE_RADIUS = 5.0
_SMOKE_MISS_PCT = 10
# Prison Shank
_SHANK_PPM = 2.0
_SHANK_MS = 12000
_SHANK_TICK_MS = 3000
_SHANK_POTENCY = 6.0            # a tick


def _raw(desc: str = '', aura_desc: str = '', spell_level: int = 0, **more) -> dict:
    return {'SpellClassSet': 0, 'EquippedItemClass': -1, 'SpellLevel': spell_level, 'CastingTimeIndex': 1,
            'Description_Lang_enUS': desc, 'AuraDescription_Lang_enUS': aura_desc, **_TEXT_MASKS, **more}


def _dummy(amount: int, **more) -> Effect:
    """A DUMMY aura on the caster whose amount is `amount` (BasePoints + the 1 of the die)."""
    return Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=amount - 1,
                  implicit_target_a=_TARGET_UNIT_CASTER, **more)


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
# Targorr the Dread

# --- Token of the Reprieve (trinket, Equip) --------------------------------------------------------------------------

reprieve_216501 = spell(
    id=216501, name='Reprieve', school=School.HOLY, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_REPRIEVE_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_RATING,
                    base_points=_REPRIEVE_CRIT_RATING - 1, misc_value=_CRIT_RATING_MASK,
                    implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_LIGHTS_GRACE,
    notes='Stormwind Stockade list, Token of the Reprieve: the buff, cast by the wearer on itself (triggered) from '
          'spell_stockade_item_token_of_the_reprieve. 10 s, Crit rating +60 (MOD_RATING, the stock melee + ranged + '
          'spell crit mask 1792; BasePoints 59 + DieSides 1; 4.3% at level 60), no stacks (a new one refreshes; the '
          '30 s internal cooldown is longer than the buff). MOD_RATING on crit (CR 8-10) rides the secondary curve: '
          'each tier\'s copy takes the secondary-curve ratio (the report and the test list the per-tier values). '
          'Visible, not passive. SUPPRESS_CASTER_PROCS. Look: stock Divine Favor SV 7424, Light\'s Grace icon 2141.',
    raw_overrides=_raw('Increases your critical strike rating by $s1 for $d.', 'Critical strike rating increased by '
                       '$s1.', spell_level=1, SpellVisualID_1=_SV_DIVINE_FAVOR,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

token_of_the_reprieve_216500 = _equip_aura(
    216500, 'Token of the Reprieve', School.HOLY, [_dummy(_REPRIEVE_THRESHOLD_PCT), _dummy(int(_REPRIEVE_CHANCE))],
    'Your heals on an ally below $s1% health have a $s2% chance to grant you Reprieve, increasing your critical strike '
    'rating by $216501s1 for $216501d.',
    _ICON_DIVINE_FAVOR,
    'Stormwind Stockade list, Token of the Reprieve (Targorr the Dread, trinket), the Equip: a passive aura with a '
    'proc. Effect 1 DUMMY amount 30 = the health threshold in percent, effect 2 DUMMY amount 50 = the chance in '
    'percent (both stay on every tier: percents). spell_proc: landed heals and heal over time ticks (0x44400), heal '
    'type, hit phase, normal or critical, 100% (the script rolls), 30 s internal cooldown, TRIGGERED_CAN_PROC '
    '(triggered heals are the wearer\'s healing too). spell_stockade_item_token_of_the_reprieve: the wearer healed '
    'it, the target is friendly (the wearer included, G7 A), its health before the heal (now minus the effective '
    'heal) was below 30% of its maximum, the heal restored something (a full overheal is no reprieve), not an item\'s '
    'heal and not a heal sized from another (IGNORE_CASTER_MODIFIERS); then one roll per cast (a chain or area heal '
    'rolls for its first qualifying target only) at effect 2\'s chance, and the tier\'s 216501 on the wearer. Item '
    'auras get no Proc Chance (Systems.md section 5).',
    proc_type_mask=_HEALS, proc_chance=100,
)
procs_on(token_of_the_reprieve_216500, proc_flags=_HEALS, spell_type_mask=_PROC_SPELL_TYPE_HEAL,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL,
         attributes_mask=_PROC_ATTR_TRIGGERED_CAN_PROC, chance=100.0, cooldown_ms=_REPRIEVE_ICD_MS)
scripted_by(token_of_the_reprieve_216500, 'spell_stockade_item_token_of_the_reprieve')

# =====================================================================================================================
# Dextren Ward

# --- Morbent's Last Draught (trinket, Use) ---------------------------------------------------------------------------

morbents_last_draught_216502 = spell(
    id=216502, name="Morbent's Last Draught", school=School.SHADOW, cast_time_ms=0, cooldown_ms=_DRAUGHT_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_DRAUGHT_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_STAT, base_points=_DRAUGHT_INTELLECT - 1,
                    misc_value=_STAT_INTELLECT, implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_ARCANE_ELIXIR,
    notes='Stormwind Stockade list, Morbent\'s Last Draught (Dextren Ward, trinket), the Use: 2 min cooldown, off the '
          'GCD (StartRecoveryCategory 0), 15 s on the wearer: Intellect +80 (MOD_STAT, BasePoints 79 + DieSides 1). '
          'Precedent: the stock Mind Quickening Gem\'s Use (Mind Quickening 23723, a 20 s burst on a 5 min trinket) '
          'and Zul\'Gurub\'s Vial of the Low Tide 216409 (a 2 min rating Use). A stat aura, so each tier\'s copy '
          'scales it on the primary ratio. A positive aura on the caster, so the bots\' "use trinket" action presses '
          'it. Visible, not passive. Look: stock Drink Potion SV 147 (a draught), Arcane Elixir icon 1315.',
    raw_overrides=_raw('Increases your Intellect by $s1 for $d.', 'Intellect increased by $s1.',
                       SpellVisualID_1=_SV_DRINK_POTION, StartRecoveryCategory=0, StartRecoveryTime=0,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

# =====================================================================================================================
# Kam Deepfury

# --- Thandol Span Charge (trinket, Equip) ----------------------------------------------------------------------------

thandol_blast_216505 = spell(
    id=216505, name='Thandol Blast', school=School.FIRE, attributes=_ATTR0_ALLOW_CAST_WHILE_DEAD, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=_BLAST_POTENCY, potency_kind='direct',
                    time_basis_ms=_PROC_PAYOUT_MS, implicit_target_a=_TARGET_DEST_DEST,
                    implicit_target_b=_TARGET_UNIT_DEST_AREA_ENEMY, radius_yards=_BLAST_RADIUS)],
    spell_icon_id=_ICON_DARK_IRON_BOMB,
    notes='Stormwind Stockade list, Thandol Span Charge: the blast, cast by the wearer (triggered, at the fuse\'s '
          'spot) from spell_stockade_item_thandol_fuse when the fuse 216504 runs out or its target dies. Fire, every '
          'enemy within 5 yd of the spot (TARGET_DEST_DEST / TARGET_UNIT_DEST_AREA_ENEMY), uncapped; '
          'spell_stockade_item_thandol_blast keeps only enemies in combat and not under a crowd control damage breaks '
          '(a blast never pulls a pack or breaks a sheep). Attack power potency 100, T 1.5 s (an off-GCD payout; G8 '
          'A: Fire, attack power, an Agility trinket). DefenseType MAGIC (spell crit, no armor). '
          'ALLOW_CAST_WHILE_DEAD: a fuse lit before the wearer died still goes off. ALWAYS_AOE_LINE_OF_SIGHT: each '
          'target needs sight of the spot, not of the wearer. NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: stock Dark '
          'Iron Bomb 19784 (SV 3819, icon 37).',
    raw_overrides=_raw('Deals {pot1} Fire damage to all enemies in combat within $a1 yd.', spell_level=1,
                       DefenseType=_DMG_CLASS_MAGIC, SpellVisualID_1=_SV_DARK_IRON_BOMB,
                       AttributesEx=_ATTR1_NO_REFLECTION, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS,
                       AttributesEx5=_ATTR5_ALWAYS_AOE_LINE_OF_SIGHT),
)
scripted_by(thandol_blast_216505, 'spell_stockade_item_thandol_blast')

thandol_fuse_216504 = spell(
    id=216504, name='Thandol Fuse', school=School.FIRE, attributes=_ATTR0_AURA_IS_DEBUFF, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=_FUSE_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_DARK_IRON_BOMB,
    notes='Stormwind Stockade list, Thandol Span Charge: the lit fuse, cast by the wearer (triggered) on the enemy hit '
          'from spell_stockade_item_thandol_span_charge. A 3 s DUMMY debuff whose duration IS the fuse (the Deadmines '
          'Powder Keg Fuse 205401 precedent). spell_stockade_item_thandol_fuse: when it expires, or is removed by the '
          'target\'s death, the wearer (even dead) sets off the tier\'s 216505 at the target\'s spot on the wearer\'s '
          'next update (queued, never cast inside the aura removal: build LESSONS K1); a dispel, an evade or the '
          'target leaving the map puts it out. One fuse per target: the Charge never lights a second one on an enemy '
          'carrying any tier\'s fuse. SUPPRESS_CASTER_PROCS. Look: stock Ignite SV 764 (a small burn), Dark Iron Bomb '
          'icon 37.',
    raw_overrides=_raw('Lit fuse.', 'A lit fuse. It blasts in $d.', spell_level=1, SpellVisualID_1=_SV_IGNITE,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)
scripted_by(thandol_fuse_216504, 'spell_stockade_item_thandol_fuse')

thandol_span_charge_216503 = _equip_aura(
    216503, 'Thandol Span Charge', School.FIRE, [_dummy(1)],
    'Your melee and ranged attacks have a chance to light a fuse on the target. After $216504d it blasts the target '
    'and all enemies in combat within $216505a1 yd for ' + pot_text(thandol_blast_216505) + ' Fire damage.',
    _ICON_DARK_IRON_BOMB,
    'Stormwind Stockade list, Thandol Span Charge (Kam Deepfury, trinket), the Equip: a passive aura with a proc. '
    'spell_proc: landed melee and ranged swings and abilities (0x154), damage type, hit phase, normal or critical, '
    '15%, 10 s internal cooldown (the throttle against haste and cleaves; Systems.md section 5). '
    'spell_stockade_item_thandol_span_charge: one roll per cast (a cleave or a Multi-Shot rolls for its first target), '
    'the enemy hit alive, attackable, in combat, not under a crowd control damage breaks and carrying no fuse of any '
    'tier (G8 A: one fuse per target); then the tier\'s 216504 on it. Item auras get no Proc Chance.',
    proc_type_mask=_WEAPON_HITS, proc_chance=int(_CHARGE_CHANCE),
)
procs_on(thandol_span_charge_216503, proc_flags=_WEAPON_HITS, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=_CHARGE_CHANCE,
         cooldown_ms=_CHARGE_ICD_MS)
scripted_by(thandol_span_charge_216503, 'spell_stockade_item_thandol_span_charge')

# =====================================================================================================================
# Bazil Thredd

# --- Thredd's Last Smoke Bomb (trinket, Use) -------------------------------------------------------------------------

smoke_bomb_zone_216507 = spell(
    id=216507, name='Smoke Bomb', school=School.NORMAL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=_SMOKE_MS,
    effects=[Effect(type=EffectType.PERSISTENT_AREA_AURA, apply_aura=_AURA_MOD_HIT_CHANCE,
                    base_points=-_SMOKE_MISS_PCT - 1, implicit_target_a=_TARGET_DEST_CASTER,
                    implicit_target_b=_TARGET_DEST_DYNOBJ_ENEMY, radius_yards=_SMOKE_RADIUS)],
    spell_icon_id=_ICON_SMOKE_BOMB,
    notes='Stormwind Stockade list, Thredd\'s Last Smoke Bomb: the smoke, cast by the wearer (triggered) from '
          'spell_stockade_item_smoke_bomb at its own feet (TARGET_DEST_CASTER). An 8 s, 5 yd ground aura on the enemy '
          'side (TARGET_DEST_DYNOBJ_ENEMY: the engine\'s AoE target check, hostile and attackable): '
          'MOD_HIT_CHANCE -10 (aura 54, BasePoints -11 + DieSides 1: the melee and the ranged hit chance) while the '
          'enemy stands in it (G2 A: against anyone it attacks; in play the enemies in the smoke are the ones on the '
          'tank). spell_stockade_item_smoke_bomb_zone (CheckAreaTarget) keeps it to enemies in combat and not under a '
          'crowd control damage breaks, re-checked on every area update (a smoke never pulls). A percent, not a '
          'rating: every tier\'s copy keeps 10%. Look: stock Smoke Bomb 7964 (SV 804, icon 157; the Defias smoke).',
    raw_overrides=_raw('Enemies in the smoke have $s1% less chance to hit with melee and ranged attacks.',
                       'Blinded by smoke: chance to hit reduced by $s1%.', spell_level=1,
                       SpellVisualID_1=_SV_SMOKE_BOMB, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)
scripted_by(smoke_bomb_zone_216507, 'spell_stockade_item_smoke_bomb_zone')

thredds_last_smoke_bomb_216506 = spell(
    id=216506, name="Thredd's Last Smoke Bomb", school=School.NORMAL, cast_time_ms=0, cooldown_ms=_SMOKE_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_SMOKE_MS,
    effects=[_dummy(1)],
    spell_icon_id=_ICON_SMOKE_BOMB,
    notes='Stormwind Stockade list, Thredd\'s Last Smoke Bomb (Bazil Thredd, trinket), the Use: 2 min cooldown, off '
          'the GCD, a visible 8 s DUMMY buff on the wearer (the smoke\'s timer on the buff bar). '
          'spell_stockade_item_smoke_bomb (AfterCast) drops the tier\'s 216507 at the wearer\'s feet. The Use itself '
          'is a positive self aura, so the bots\' "use trinket" action presses it (a Use whose spell is a debuff on '
          'enemies would read as harmful). The smoke stays where it was dropped (the wearer can walk out of it).',
    raw_overrides=_raw('Drop a smoke bomb at your feet. For $216507d, enemies within $216507a1 yd of it have '
                       '$216507s1% less chance to hit with melee and ranged attacks.',
                       'Smoke at your feet.',
                       SpellVisualID_1=_SV_SMOKE_BOMB, StartRecoveryCategory=0, StartRecoveryTime=0,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)
scripted_by(thredds_last_smoke_bomb_216506, 'spell_stockade_item_smoke_bomb')

# =====================================================================================================================
# Bruegal Ironknuckle (rare)

# --- Prison Shank 2941 (dagger, Equip) -------------------------------------------------------------------------------

prison_shank_bleed_216509 = spell(
    id=216509, name='Prison Shank', school=School.NORMAL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=_SHANK_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, ap_potency=_SHANK_POTENCY,
                    potency_kind='periodic', amplitude=_SHANK_TICK_MS, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_SHANK,
    notes='Stormwind Stockade list, Prison Shank 2941: the bleed (G10 A: a new scaling spell, named like Bruegal\'s '
          'Prison Shank; duplicate names are allowed), cast by the wearer (triggered) on the enemy hit through 216508. '
          'A Physical bleed (Mechanic BLEED 15: no armor on the ticks), attack power potency 6 a tick (periodic, T '
          '3 s), a tick every 3 s for 12 s, no stacks: a new Shank replaces the old. At 2 procs a minute about one '
          'every 30 s, up about 40% of the time. DefenseType MELEE (the Savage Rend precedent). NO_REFLECTION, '
          'SUPPRESS_CASTER_PROCS. Look: stock Shank 15248 (SV 611, icon 243), the dungeon doc\'s.',
    raw_overrides=_raw('Deals {pot1} Physical damage every $t1 sec for $d.', 'Bleeding.', spell_level=1,
                       DefenseType=_DMG_CLASS_MELEE, Mechanic=_MECHANIC_BLEED, SpellVisualID_1=_SV_SHANK,
                       AttributesEx=_ATTR1_NO_REFLECTION, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

prison_shank_216508 = spell(
    id=216508, name='Prison Shank', school=School.NORMAL, attributes=_ATTR0_PASSIVE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL,
                    trigger_spell=prison_shank_bleed_216509.id, implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_SHANK,
    notes='Stormwind Stockade list, Prison Shank 2941 (Bruegal Ironknuckle, dagger), the new Equip: a passive '
          'PROC_TRIGGER_SPELL aura that casts 216509 on the enemy hit. spell_proc: landed melee swings and abilities '
          '(0x14, either hand), damage type, hit phase, normal or critical, 2 procs per minute (a dagger\'s Chance on '
          'hit rate; the engine reads the swing\'s weapon speed), no internal cooldown. '
          'spell_stockade_item_prison_shank: one roll per cast (a cleave bleeds one enemy), the enemy alive, '
          'attackable, in combat and not under a crowd control damage breaks. Item auras get no Proc Chance. '
          'scale="budget": the copy carries its own bleed and proc row.',
    raw_overrides=_raw('Your melee hits have a chance to shank the target, dealing '
                       + pot_text(prison_shank_bleed_216509) + ' Physical damage every $216509t1 sec for $216509d.',
                       ProcTypeMask=_MELEE_HITS, ProcChance=100),
)
procs_on(prison_shank_216508, proc_flags=_MELEE_HITS, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, ppm=_SHANK_PPM)
scripted_by(prison_shank_216508, 'spell_stockade_item_prison_shank')
