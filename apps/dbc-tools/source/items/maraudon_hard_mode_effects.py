"""
The Maraudon hard mode item effects (the Maraudon gear stage, MARG-HM; HANDOFF section 4.3; designer text:
docs/dungeons/maraudon-rework.md ## Loot, "Hard mode list", decisions 42 and 43): Princess Theradras, Mother of the
Centaur's five, Blade of Eternal Darkness, Chain of the First Khans, Bond of Stone, Zaetar's Last Breath and Mother's
Grief. The items are maraudon_hard_mode.py; the list effects are maraudon_effects.py (MARG-FX).

Every damage and healing number is potency (user rule: everything on potency), so nothing in the scripts sizes a hit.
Every effect grows with the item level and is `scale="budget"` on its item: the hard mode ladder's 71 tier carries the
declared spells, the 81 / 91 / 101 tiers their own copies (lib/item_spell_copies.py), and a script casts its tier's
copy (ItemSpellCopies::Resolve). Damage and mana are flat numbers per item level (G8 A: base potency only, rebase
exempt; the Blade's mana a plain amount the copies scale, `scale_amount`, the Fist of Stone way); Zaetar's bloom heals
on spell power potency (the heal rule); Grief's haste is a rating on the secondary curve (G17 A). A percent never grows
(G16 A): Bond of Stone's 20%, its 10 hit cap, the radii and Grief's 5 stacks are the same on every tier. The scripts are
modules/mod-dungeon-bosses src/Maraudon/maraudon_hard_mode_items.cpp (ids mirrored in MaraudonHardModeItemsLogic.h; the
shared rules in MaraudonItemsCommon.h, the engine glue in MaraudonItemsEngine.h, both MARG-FX's). Two look-only helpers
(source/npcs/maraudon/hard_mode_items.py): the spectral Khan (301381, G6 A) and the bloom (301382).

Ids: the `maraudon_items` reservation (source/ids.yaml), hard mode slice 218970-218989; this file 218970-218982,
218983-218989 spare; creatures 301381-301382 (the HM slice).

  218970  Blade of Eternal Darkness  Equip (G2 A: Engulfing Shadows rebuilt): effect 1 PROC_TRIGGER_SPELL -> 218971 on
                                   the enemy, effect 2 PROC_TRIGGER_SPELL_WITH_VALUE -> 218972, amount 200 = the mana
                                   (grows with the tier). Landed harmful magic and none class spells (0x11000: no
                                   periodic tick, no wand shot), damage type, hit phase (U12 A), normal or critical,
                                   15%, 15 sec internal cooldown. spell_mara_item_blade_of_eternal_darkness: the
                                   wearer's own spell, the enemy by the payout rule, one roll per cast.
  218971  Engulfing Shadows        Shadow, base potency 455 only, on the enemy (27860's look).
  218972  Engulfing Shadows        the mana on the wearer (ENERGIZE); the amount is the Equip's effect 2.
  218973  Chain of the First Khans  Equip (G6 A): PROC_TRIGGER_SPELL -> 218974. Landed melee and ranged swings and
                                   abilities and harmful spells (0x11154), damage type, hit phase, normal or critical,
                                   20%, 10 sec internal cooldown. spell_mara_item_chain_of_the_first_khans: the wearer's
                                   own hit, the enemy by the payout rule, one roll per cast.
  218974  Call of the First Khans  a DUMMY on the enemy. spell_mara_item_call_of_the_first_khans: a spectral Khan
                                   (301381) appears beside the wearer and charges the enemy; the wearer's event queue
                                   lands the tier's 218975 when the Khan arrives (at once if it has no path).
  218975  Charge of the First Khan  Physical, melee class, base potency 295 only (armor applies), no dodge, parry or
                                   block.
  218976  Bond of Stone            Use (2 min, off the GCD): 8 sec on the wearer, damage taken -20% (every school) and a
                                   DUMMY amount 10 = the hit cap (G24 A). TAKEN proc (no phase mask): every landed
                                   melee, ranged or harmful spell hit taken. spell_mara_item_bond_of_stone counts them,
                                   at most 10; when the aura ends (expired, cancelled, dispelled or at death) the
                                   wearer's event queue casts the tier's 218977 with the count.
  218977  Shattered Bond           Nature, base potency 10 a hit only, to up to 5 enemies within 8 yd of the wearer
                                   (TARGET_SRC_CASTER / TARGET_UNIT_SRC_AREA_ENEMY, MaxTargets 5), times the count its
                                   effect 2 carries. spell_mara_item_shattered_bond: the payout rule, the nearest 5, the
                                   count.
  218978  Zaetar's Last Breath     Equip (G5 A): PROC_TRIGGER_SPELL -> 218979. Landed helpful spells (0x4400), heal or
                                   no-heal type, hit phase, 20%, 10 sec internal cooldown.
                                   spell_mara_item_zaetars_last_breath: the helpful-spell and ally rules, one roll per
                                   cast; then it plants the bloom itself (the default cast is prevented).
  218979  Zaetar's Bloom           the bloom's keeper on the wearer (hidden): 6 sec, a PERIODIC_DUMMY every 2 sec.
                                   spell_mara_item_zaetars_bloom: holds the bloom's spot and look (301382); each tick
                                   the wearer casts the tier's 218980 at the spot. One per wearer: a new bloom moves it.
  218980  Zaetar's Bloom           the tick heal: spell power potency 6 (heal) to up to 5 allies within 6 yd of the spot
                                   (TARGET_DEST_DEST / TARGET_UNIT_DEST_AREA_ALLY, MaxTargets 5).
                                   spell_mara_item_zaetars_bloom_heal: the ally rule, in sight of the spot, the
                                   nearest 5.
  218981  Mother's Grief           Equip (G17 A): PROC_TRIGGER_SPELL -> 218982. Landed melee swings and melee
                                   abilities (0x14), damage type, hit phase, 100%, no internal cooldown.
                                   spell_mara_item_mothers_grief: the wearer's own hit, one stack per cast.
  218982  Grief                    4 sec on the wearer: haste rating +4 a stack, up to 5 stacks (CumulativeAura); each
                                   new stack refreshes the 4 sec.
  218983-218989  spare

**Sizing** (the Zul'Gurub hard mode method, G-1 C, as Razorfen Downs', Blackfathom Deeps', Razorfen Kraul's, Wailing
Caverns' and Dire Maul's): an effect is worth HARD_MODE_EFFECT_BUDGET (1.5) times the stat budget the 0.7 effect
discount took off its item: 0.3 x the 71 Epic item's full stat points (79.66 x the slot multiplier: 1.0 for the staff,
0.5625 for the one-handers, the neck and the trinket) x 0.1% of output a point. So 2.0% of output on the minor slots
(about 54 DPS of 2,700) and 3.6% on the staff (about 143 HPS of 4,000). A rebase exempt base potency point is about
2.55 a direct hit at level 60; a spell power heal potency point at a 2 sec tick about 48.2 at 1,160 spell power.
Attempts: 2/3 damaging casts a second, 1.3 landed melee hits a second, 0.65 landed helpful spells a second, 1.0 hit
taken a second (a tank on a boss).
- Blade of Eternal Darkness: a proc every 15 + 1 / (0.15 x 2/3) = 25 sec: about 1,159 Shadow (potency 455) and 200
  mana (a mana point counted as a point of damage), about 54 DPS. Stock Engulfing Shadows: 100 and 100 at 10% with a
  30 sec item cooldown.
- Chain of the First Khans: a charge every 10 + 1 / (0.2 x 1.3) = 13.8 sec from a melee or ranged attacker, about 752
  before armor (potency 295), about 54 DPS; a caster (2/3 casts a second) one every 17.5 sec, about 43 DPS.
- Bond of Stone: the 20% for 8 sec every 2 min is 1.33% of the damage taken (about 17 a second of a tank's incoming
  1,250); the burst at 8 hits (a tank on a boss; the cap is 10) to 3 enemies is about 25 a hit to each (potency 10),
  about 610 a Use, about 5 DPS of a tank's 750 (0.68%). Together about 2.0% of the tank's output, the budget; the
  reduction carries two thirds of it (the 20% is the HANDOFF's start).
- Zaetar's Last Breath: a bloom every 10 + 1 / (0.2 x 0.65) = 17.7 sec, 3 ticks of about 289 (potency 6 at 1,160
  spell power) on 3 allies, about 2,600 a bloom, about 147 HPS (1.03 times the staff's budget).
- Mother's Grief: 5 stacks while the wearer keeps hitting (1.3 landed hits a second refresh the 4 sec), haste rating
  +20, about 2% haste and about 2% more damage; the first 4 hits of a fight build the stacks.
The numbers are in the STAGE-MARG-HM report; lib/test_maraudon_hard_mode_items.py recomputes them from the data.

Rules (HANDOFF section 4): damage reaches enemies already in combat only, never one under a crowd control damage
breaks, never a player side unit; the burst is checked from the wearer, the bloom from its spot (IGNORE_LINE_OF_SIGHT,
the script checks the sight from the spot, Stockade m1); the bloom reaches the wearer's group or raid members only,
alive, never hostile or charmed; a cast rolls once (the scripts' CastStamp, filters first, then the roll); every
payout carries SUPPRESS_CASTER_PROCS; item auras get no Proc Chance; the wearer's own spells only, never an item's.
Nothing is cast inside an aura removal: the burst waits on the wearer's event queue (build LESSONS K1), the Khan's
charge lands from it too. The Physical payout (the Khan's charge) is a direct melee class hit: it would consume the
Haunted set's Haunting Mark, so MaraudonHardModeItems::IsItemSpell is there for INT's skip in haunted_set_bonuses.cpp
(report, shared-file request). Name twins (allowed; nothing shared with the build): Engulfing Shadows (the stock 21978
and 27860; the stock 17780 keeps them), Grief (Theradras's stacks), Bond of Stone (Theradras's bond; the Use's look is
Stoneform's, not her Stoneskin 8072's SV 366). The Khan wears a stock centaur spirit display the build's Khans also wear
(a look twin the HANDOFF accepts). None of the looks were checked in game.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import pot_text, procs_on, scripted_by, spell

from source.items import dps_trinket_kit as kit

# Implicit targets (SharedDefines.h Targets) the kit does not name
_TARGET_UNIT_DEST_AREA_ALLY = 31
_TARGET_DEST_DEST = 87

_ATTR0_DO_NOT_DISPLAY = 0x00000080
_ATTR0_DO_NOT_LOG = 0x00000100
_ATTR0_ALLOW_CAST_WHILE_DEAD = 0x00800000
_SCHOOL_MASK_ALL = 127
_POWER_MANA = 0

# spell_proc (SpellMgr.h) the kit does not name
_PROC_FLAG_TAKEN_MELEE_AUTO_ATTACK = 0x00000008
_PROC_FLAG_TAKEN_SPELL_MELEE_DMG_CLASS = 0x00000020
_PROC_FLAG_TAKEN_RANGED_AUTO_ATTACK = 0x00000080
_PROC_FLAG_TAKEN_SPELL_RANGED_DMG_CLASS = 0x00000200
_PROC_FLAG_TAKEN_SPELL_NONE_DMG_CLASS_NEG = 0x00002000
_PROC_FLAG_TAKEN_SPELL_MAGIC_DMG_CLASS_NEG = 0x00020000
_PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS = 0x00000400
_PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS = 0x00004000
_PROC_SPELL_TYPE_HEAL = 0x2
# "Your attacks and damaging spells" (the Dud Detonator's 0x11154): landed harmful magic and none class spells and melee
# and ranged swings and abilities; the damage type keeps hits that deal damage (U12 A).
_ATTACKS_AND_DAMAGING_SPELLS = kit.HARMFUL_SPELLS | kit.WEAPON_HITS
# "Each hit you take" (Bond of Stone): melee and ranged swings and abilities and harmful spells taken (0x222A8); a
# periodic tick taken (0x80000) is no hit.
_TAKEN_HITS = (_PROC_FLAG_TAKEN_MELEE_AUTO_ATTACK | _PROC_FLAG_TAKEN_SPELL_MELEE_DMG_CLASS
               | _PROC_FLAG_TAKEN_RANGED_AUTO_ATTACK | _PROC_FLAG_TAKEN_SPELL_RANGED_DMG_CLASS
               | _PROC_FLAG_TAKEN_SPELL_NONE_DMG_CLASS_NEG | _PROC_FLAG_TAKEN_SPELL_MAGIC_DMG_CLASS_NEG)
# "Your helpful spells" (Systems.md section 5, G5 A): landed positive magic and none class spells, no periodic tick
# (0x4400, the healer trinkets' mask); a heal lands with a heal, a buff or a heal over time's application with none.
_HELPFUL_SPELLS = _PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS | _PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS
_HELPFUL_TYPES = _PROC_SPELL_TYPE_HEAL | kit.PROC_SPELL_TYPE_NO_DMG_HEAL

# Stock looks and icons, read from the client Spell.dbc by spell 2026-12-16 (none checked in game yet).
_SV_ENGULFING_SHADOWS = 64      # Engulfing Shadows 27860 (the stock Blade's proc, HANDOFF 4.3)
_ICON_ENGULFING_SHADOWS = 546   # Engulfing Shadows 27860 / 21978
_SV_CHARGE_STUN = 2816          # Charge Stun 7922: the impact of a charge (not the build's Trample SV 672)
_ICON_CHARGE = 457              # Charge 100
_SV_STONEFORM = 5787            # Stoneform 20594 (not Theradras's Stoneskin 8072, SV 366)
_ICON_STONEFORM = 93            # Stoneform 20594
_SV_EARTH_SHATTER = 390         # Earth Shatter 35750: a stone shattering (not the build's Ground Tremor SV 858)
_ICON_EARTH_SHATTER = 2301      # Earth Shatter 35750
_SV_LIFEBLOOM_BLOOM = 8101      # Lifebloom 33778 (the bloom's heal; not Tranquility's SV 1283 or 11144, the build's)
_ICON_LIFEBLOOM = 2101          # Lifebloom 33763
_SV_FRENZY = 6119               # Frenzy Effect 19615: a quickening (not Theradras's Storm of Grief SV 11142)
_ICON_FRENZY = 1562             # Frenzy Effect 19615

# G-1 C (Zul'Gurub, user 2026-12-03): every hard mode effect is worth 1.5 times the stat budget its 0.7 discount
# removed (module docstring, Sizing).
HARD_MODE_EFFECT_BUDGET = 1.5

# Blade of Eternal Darkness (G2 A)
_BLADE_CHANCE, _BLADE_ICD_MS = 15.0, 15000
_SHADOWS_POTENCY = 455.0                # direct, flat: about 1,159 at level 60 on the 71 tier
_SHADOWS_MANA = 200                     # the 71 tier's restore; the copies scale it
# Chain of the First Khans (G6 A)
_CHAIN_CHANCE, _CHAIN_ICD_MS = 20.0, 10000
_KHAN_POTENCY = 295.0                   # direct, flat: about 752 at level 60 before armor
# Bond of Stone (G16 A, G24 A)
_BOND_COOLDOWN_MS = 120000              # the doc: "2 min cooldown"
_BOND_MS = 8000                         # the doc: "for 8 sec"
_BOND_CUT_PCT = 20                      # the HANDOFF: "20% is the start"
_BOND_MAX_HITS = 10                     # G24 A
_BURST_POTENCY = 10.0                   # a hit, direct, flat: about 25 at level 60
_BURST_RADIUS = 8.0                     # the HANDOFF: "within 8 yd"
_BURST_MAX_TARGETS = 5                  # the AoE rule: at most 5, sized for 3
# Zaetar's Last Breath (G5 A)
_ZAETAR_CHANCE, _ZAETAR_ICD_MS = 20.0, 10000
_BLOOM_MS, _BLOOM_TICK_MS = 6000, 2000  # the doc: "for 6 sec"; a tick every 2 sec (3 ticks)
_BLOOM_RADIUS = 6.0                     # the doc: "within 6 yd"
_BLOOM_MAX_TARGETS = 5                  # the AoE rule: at most 5, sized for 3
_BLOOM_POTENCY = 6.0                    # spell power potency (heal): about 289 a tick at 1,160 spell power
# Mother's Grief (G16 A, G17 A)
_GRIEF_MS = 4000                        # the doc: "stop attacking for 4 sec"
_GRIEF_STACKS = 5                       # the doc: "up to 5 stacks"
_GRIEF_HASTE_RATING = 4                 # a stack, on the secondary curve: 5 / 7 / 10 on the 81 / 91 / 101 tiers


def _proc_trigger(trigger_spell: int) -> Effect:
    """A PROC_TRIGGER_SPELL aura on the wearer: the engine casts `trigger_spell` (the tier's copy) at the proc's
    target."""
    return Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=trigger_spell,
                  implicit_target_a=kit.TARGET_UNIT_CASTER)


def _hit_proc(equip, flags: int, chance: float, cooldown_ms: int) -> None:
    """A landed hit proc row: `flags`, damage type, hit phase, normal or critical, a flat chance, an internal
    cooldown."""
    procs_on(equip, proc_flags=flags, spell_type_mask=kit.PROC_SPELL_TYPE_DAMAGE,
             spell_phase_mask=kit.PROC_SPELL_PHASE_HIT, hit_mask=kit.PROC_HIT_NORMAL_OR_CRITICAL, chance=chance,
             cooldown_ms=cooldown_ms)


# =====================================================================================================================
# Princess Theradras, Mother of the Centaur (hard mode)

# --- Blade of Eternal Darkness (dagger, Intellect, Equip) ------------------------------------------------------------

engulfing_shadows_218971 = spell(
    id=218971, name='Engulfing Shadows', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=_SHADOWS_POTENCY, potency_kind='direct',
                    rebase_exempt=True,  # a flat amount per item level (G8 A)
                    time_basis_ms=kit.PAYOUT_MS, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_ENGULFING_SHADOWS,
    notes='Maraudon hard mode, Blade of Eternal Darkness: the strike (G2 A: the stock Engulfing Shadows 27860 rebuilt '
          'on potency), cast by the wearer (triggered by 218970\'s effect 1) on the enemy its damaging spell hit. '
          'Shadow, base potency 455 only (rebase exempt, T 1.5 s: about 1,159 at level 60 on the 71 tier; G8 A); the '
          'tier copies scale it. DefenseType MAGIC, ALWAYS_HIT, NO_REFLECTION, SUPPRESS_CASTER_PROCS (a strike never '
          'rolls the Blade again). A Shadow-immune enemy takes nothing (the engine\'s immunity). Look: stock '
          'Engulfing Shadows 27860 (SV 64, icon 546). The stock 27860 and 21978 (the stock Blade 17780\'s, which '
          'keeps them) are not touched.',
    raw_overrides=kit.payout_raw('Strikes the enemy for {pot1} Shadow damage.', SpellVisualID_1=_SV_ENGULFING_SHADOWS),
)

engulfing_shadows_mana_218972 = spell(
    id=218972, name='Engulfing Shadows', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.ENERGIZE, base_points=0, misc_value=_POWER_MANA,
                    implicit_target_a=kit.TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_ENGULFING_SHADOWS,
    notes='Maraudon hard mode, Blade of Eternal Darkness: the mana (the stock 27860\'s second effect rebuilt), cast by '
          'the wearer (triggered by 218970\'s effect 2, PROC_TRIGGER_SPELL_WITH_VALUE) at the enemy the strike hit; '
          'its effect targets the caster, so the mana goes to the wearer (the Fist of Stone 218954 shape). The amount '
          'is the Equip\'s (200 on the 71 tier, the tier\'s own on every copy); this spell\'s own 1 is never used. '
          'Range 100 (a triggered cast at another unit still checks range). SUPPRESS_CASTER_PROCS. No look of its own '
          '(the strike shows SV 64).',
    raw_overrides=kit.raw(spell_level=0, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)

blade_of_eternal_darkness_218970 = kit.equip_aura(
    218970, 'Blade of Eternal Darkness', School.SHADOW,
    [_proc_trigger(engulfing_shadows_218971.id),
     Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL_WITH_VALUE,
            trigger_spell=engulfing_shadows_mana_218972.id, base_points=_SHADOWS_MANA - 1,
            implicit_target_a=kit.TARGET_UNIT_CASTER,
            scale_amount=True)],  # a mana amount (no potency): the copies scale it on the primary ratio
    'Your damaging spells have a chance to strike the target for ' + pot_text(engulfing_shadows_218971)
    + ' Shadow damage and restore $s2 mana to you.',
    _ICON_ENGULFING_SHADOWS,
    'Maraudon hard mode, Blade of Eternal Darkness (Princess Theradras, Mother of the Centaur, Intellect dagger), the '
    'Equip (G2 A: a new hard mode item wearing the stock 17780\'s look and name; Engulfing Shadows rebuilt): a passive '
    'aura with two proc effects, both run on the same proc: effect 1 PROC_TRIGGER_SPELL casts 218971 on the enemy hit, '
    'effect 2 PROC_TRIGGER_SPELL_WITH_VALUE casts 218972 with its amount, 200 = the mana (BasePoints 199 + DieSides 1; '
    'scale_amount: each tier\'s copy its own). spell_proc: landed harmful magic and none class spells (0x11000: no '
    'periodic tick, no wand shot, a ranged auto attack), damage type, hit phase (U12 A: a damage over time\'s '
    'application with no initial hit rolls nothing), normal or critical, 15%, 15 s internal cooldown (a flat chance, '
    'not the stock 10% with a 30 s item cooldown: one strike every 25 s at 2/3 damaging casts a second). '
    'spell_mara_item_blade_of_eternal_darkness: the wearer\'s own spell (not an item\'s), the enemy hit alive, '
    'attackable, in combat, not under a crowd control damage breaks and never player side; one roll per cast (an '
    'Arcane Explosion rolls for its first such enemy; Blizzard\'s ticks are triggered casts and roll nothing). Item '
    'auras get no Proc Chance. scale="budget": each tier above 71 carries its own Equip, proc row, strike and amount.',
    proc_type_mask=kit.HARMFUL_SPELLS, proc_chance=int(_BLADE_CHANCE),
)
_hit_proc(blade_of_eternal_darkness_218970, kit.HARMFUL_SPELLS, _BLADE_CHANCE, _BLADE_ICD_MS)
scripted_by(blade_of_eternal_darkness_218970, 'spell_mara_item_blade_of_eternal_darkness')

# --- Chain of the First Khans (neck, Equip) --------------------------------------------------------------------------

charge_of_the_first_khan_218975 = spell(
    id=218975, name='Charge of the First Khan', school=School.NORMAL, attributes=kit.ATTR0_NO_ACTIVE_DEFENSE,
    cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=_KHAN_POTENCY, potency_kind='direct',
                    rebase_exempt=True,  # a flat amount per item level (G8 A)
                    time_basis_ms=kit.PAYOUT_MS, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_CHARGE,
    notes='Maraudon hard mode, Chain of the First Khans: the charge\'s hit, cast by the wearer from its event queue '
          '(spell_mara_item_call_of_the_first_khans) on the enemy when the spectral Khan reaches it. Physical, base '
          'potency 295 only (rebase exempt, T 1.5 s: about 752 at level 60 on the 71 tier before armor; G8 A); the '
          'tier copies scale it. Armor applies (a direct Physical hit, no bleed mechanic: '
          'Unit::IsDamageReducedByArmor). DefenseType MELEE (a weapon-like hit: melee crit, Versatility), '
          'NO_ACTIVE_DEFENSE (no dodge, parry or block), ALWAYS_HIT, NO_REFLECTION, SUPPRESS_CASTER_PROCS. A direct '
          'melee class hit passes Unit::CalculateSpellDamageTaken, so it would consume the Haunted set\'s Haunting '
          'Mark: MaraudonHardModeItems::IsItemSpell is the skip INT adds to haunted_set_bonuses.cpp. Look: stock '
          'Charge Stun 7922 (SV 2816), Charge 100\'s icon 457; not the build\'s Trample.',
    raw_overrides=kit.payout_raw('A spectral Khan charges the enemy for {pot1} Physical damage.',
                                 defense=kit.DMG_CLASS_MELEE, SpellVisualID_1=_SV_CHARGE_STUN),
)

call_of_the_first_khans_218974 = spell(
    id=218974, name='Call of the First Khans', school=School.NORMAL, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_CHARGE,
    notes='Maraudon hard mode, Chain of the First Khans: the call (G6 A), cast by the wearer (triggered by 218973) on '
          'the enemy hit. A DUMMY on the enemy: spell_mara_item_call_of_the_first_khans sets a spectral Khan (301381, '
          'a look: a stock centaur spirit display) beside the wearer and starts its charge at the enemy (a path, 30 yd '
          'a second); the wearer\'s event queue, when the Khan arrives (the path length over its speed, at most 1.5 '
          's), casts the tier\'s 218975 on the enemy, if the wearer is still on that map and instance and the enemy '
          'still one a payout may reach (build LESSONS K1: nothing cast in a callback, guids stored, the units found '
          'again). With no path to the enemy (a cave ledge) the hit lands at once and the Khan stays where it '
          'appeared. The Khan fades on its own (a timed summon). The tier copies run the same script (TierSpell gives '
          'the copy\'s hit); the 218973 tooltip names the hit. SUPPRESS_CASTER_PROCS. DefenseType MAGIC, ALWAYS_HIT, '
          'NO_REFLECTION (the call deals nothing).',
    raw_overrides=kit.payout_raw('Calls a spectral Khan who charges the enemy.', SpellVisualID_1=0),
)
scripted_by(call_of_the_first_khans_218974, 'spell_mara_item_call_of_the_first_khans')

chain_of_the_first_khans_218973 = kit.equip_aura(
    218973, 'Chain of the First Khans', School.NORMAL, [_proc_trigger(call_of_the_first_khans_218974.id)],
    'Your attacks and damaging spells have a chance to call a spectral Khan who charges the target for '
    + pot_text(charge_of_the_first_khan_218975) + ' Physical damage.',
    _ICON_CHARGE,
    'Maraudon hard mode, Chain of the First Khans (Princess Theradras, Mother of the Centaur, neck, Crit, Haste), the '
    'Equip (G6 A): a passive PROC_TRIGGER_SPELL aura that casts 218974 on the enemy hit. spell_proc: landed harmful '
    'magic and none class spells and melee and ranged swings and abilities (0x11154: Auto Shot, Shoot and Throw '
    'included; no periodic tick), damage type, hit phase (U12 A), normal or critical, 20%, 10 s internal cooldown (one '
    'charge every 13.8 s at 1.3 landed attacks a second, every 17.5 s at 2/3 damaging casts a second). '
    'spell_mara_item_chain_of_the_first_khans: the wearer\'s own hit (never an item\'s spell), the enemy hit alive, '
    'attackable, in combat, not under a crowd control damage breaks and never player side; one roll per cast (a '
    'Multi-Shot or a cleave rolls for its first such enemy; Blizzard\'s ticks are triggered casts and roll nothing). '
    'Item auras get no Proc Chance. scale="budget": each tier above 71 carries its own Equip, proc row, call and hit.',
    proc_type_mask=_ATTACKS_AND_DAMAGING_SPELLS, proc_chance=int(_CHAIN_CHANCE),
)
_hit_proc(chain_of_the_first_khans_218973, _ATTACKS_AND_DAMAGING_SPELLS, _CHAIN_CHANCE, _CHAIN_ICD_MS)
scripted_by(chain_of_the_first_khans_218973, 'spell_mara_item_chain_of_the_first_khans')

# --- Bond of Stone (trinket, Parry, Versatility, Use; tank) ----------------------------------------------------------

shattered_bond_218977 = spell(
    id=218977, name='Shattered Bond', school=School.NATURE, attributes=_ATTR0_ALLOW_CAST_WHILE_DEAD, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=_BURST_POTENCY, potency_kind='direct',
                    rebase_exempt=True,  # a flat amount per item level (G8 A)
                    time_basis_ms=kit.PAYOUT_MS, implicit_target_a=kit.TARGET_SRC_CASTER,
                    implicit_target_b=kit.TARGET_UNIT_SRC_AREA_ENEMY, radius_yards=_BURST_RADIUS),
             Effect(type=EffectType.DUMMY, base_points=0, implicit_target_a=kit.TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_EARTH_SHATTER,
    notes='Maraudon hard mode, Bond of Stone: the burst, cast by the wearer (triggered, from its event queue) when the '
          'bond ends. Effect 1: Nature, base potency 10 only a hit (rebase exempt, T 1.5 s: about 25 at level 60 on '
          'the 71 tier; G8 A), to up to 5 enemies within 8 yd of the wearer (TARGET_SRC_CASTER / '
          'TARGET_UNIT_SRC_AREA_ENEMY, MaxTargets 5; sized for 3, the AoE trinket rule). Effect 2: a DUMMY on the '
          'wearer whose amount is the count of hits the bond took (the script passes it, SPELLVALUE_BASE_POINT1; 1 to '
          '10, G24 A). spell_mara_item_shattered_bond reads the count at launch and multiplies each hit by it (OnHit, '
          'before crit and mitigation: the Dire Maul Gaze precedent), keeps enemies alive, attackable, in combat, not '
          'under a crowd control damage breaks, never player side, then the nearest 5 (the engine checks the sight '
          'from the wearer, the burst\'s center). ALLOW_CAST_WHILE_DEAD: a bond broken by the wearer\'s death still '
          'shatters. The tier copies scale the potency; the count, radius and cap stay. DefenseType MAGIC, ALWAYS_HIT, '
          'NO_REFLECTION, SUPPRESS_CASTER_PROCS (the burst feeds no proc). A Nature-immune enemy takes nothing. Look: '
          'stock Earth Shatter 35750 (SV 390, icon 2301).',
    raw_overrides=kit.payout_raw('Deals {pot1} Nature damage for each hit the bond took to up to '
                                 f'{_BURST_MAX_TARGETS} enemies in combat within $a1 yd.',
                                 SpellVisualID_1=_SV_EARTH_SHATTER, MaxTargets=_BURST_MAX_TARGETS),
)
scripted_by(shattered_bond_218977, 'spell_mara_item_shattered_bond')

bond_of_stone_218976 = spell(
    id=218976, name='Bond of Stone', school=School.NATURE, cast_time_ms=0, cooldown_ms=_BOND_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_BOND_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                    base_points=-(_BOND_CUT_PCT + 1), misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=kit.TARGET_UNIT_CASTER),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=_BOND_MAX_HITS - 1,
                    implicit_target_a=kit.TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_STONEFORM,
    notes='Maraudon hard mode, Bond of Stone (Princess Theradras, Mother of the Centaur, trinket, Parry, Versatility; '
          'tank), the Use: 2 min cooldown, off the GCD (StartRecoveryCategory 0; Cooldown Haste never touches an '
          'item\'s cooldown). 8 s on the wearer: effect 1 damage taken -20% in every school (MOD_DAMAGE_PERCENT_TAKEN, '
          'BasePoints -21 + DieSides 1; the same on every tier, G16 A); effect 2 an APPLY_AURA DUMMY, amount 10 = the '
          'hit cap (G24 A). spell_proc: melee and ranged swings and abilities and harmful spells taken (0x222A8; a '
          'periodic tick is no hit), damage type, normal or critical (a dodge, parry or full miss is no hit), 100%, no '
          'internal cooldown, no SpellPhaseMask (taken flags sit outside REQ_SPELL_PHASE_PROC_FLAG_MASK; Dire Maul R '
          'm1). spell_mara_item_bond_of_stone counts each landed hit while the wearer lives, at most effect 2\'s '
          'amount; when the aura goes (it runs out, is cancelled or dispelled, or the wearer dies) the wearer\'s event '
          'queue casts the tier\'s 218977 with the count (build LESSONS K1: never inside the removal), if the wearer '
          'is still on that map and instance and the bond took a hit. SpellInfo::IsPositive: a negative damage taken '
          'amount and a DUMMY on the caster read positive, so the bots\' "use trinket" presses it on boss and hard '
          'pulls, tanks included (it lowers the damage they take: UseTrinketAction). Dispel type none. '
          'scale="budget": each tier its own Use, cooldown and burst (G15 A). SUPPRESS_CASTER_PROCS. Look: stock '
          'Stoneform 20594 (SV 5787, icon 93), not Theradras\'s Stoneskin 8072 (SV 366).',
    raw_overrides=kit.use_raw('Reduces damage taken by $s1% for $d. Each hit you take meanwhile, up to $s2, adds '
                              + pot_text(shattered_bond_218977) + ' Nature damage to a burst that strikes up to '
                              f'{_BURST_MAX_TARGETS} enemies in combat within $218977a1 yd when the bond ends.',
                              'Damage taken reduced by $s1%. Each hit taken feeds the burst.', spell_level=1,
                              SpellVisualID_1=_SV_STONEFORM, ProcTypeMask=_TAKEN_HITS, ProcChance=100),
)
procs_on(bond_of_stone_218976, proc_flags=_TAKEN_HITS, spell_type_mask=kit.PROC_SPELL_TYPE_DAMAGE,
         hit_mask=kit.PROC_HIT_NORMAL_OR_CRITICAL, chance=100.0)
scripted_by(bond_of_stone_218976, 'spell_mara_item_bond_of_stone')

# --- Zaetar's Last Breath (staff, Intellect, Equip; healer) ----------------------------------------------------------

zaetars_bloom_heal_218980 = spell(
    id=218980, name="Zaetar's Bloom", school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL, sp_potency=_BLOOM_POTENCY, potency_kind='heal', time_basis_ms=_BLOOM_TICK_MS,
                    implicit_target_a=_TARGET_DEST_DEST, implicit_target_b=_TARGET_UNIT_DEST_AREA_ALLY,
                    radius_yards=_BLOOM_RADIUS)],
    spell_icon_id=_ICON_LIFEBLOOM,
    notes='Maraudon hard mode, Zaetar\'s Last Breath: a bloom\'s tick, cast by the wearer at the bloom\'s spot '
          '(spell_mara_item_zaetars_bloom, every 2 s for 6 s). A heal, spell power potency 6 (heal, T 2 s: about 289 '
          'at 1,160 spell power; G8 A, the heal rule) to up to 5 allies within 6 yd of the spot (TARGET_DEST_DEST / '
          'TARGET_UNIT_DEST_AREA_ALLY, MaxTargets 5; sized for 3). spell_mara_item_zaetars_bloom_heal keeps the '
          'wearer and players of its group or raid, alive, never hostile to the wearer, never charmed, in sight of the '
          'spot (IGNORE_LINE_OF_SIGHT: the spot\'s sight, not the wearer\'s), then the nearest 5. DefenseType MAGIC (a '
          'DmgClass NONE heal would get no spell power). The tier copies scale the potency. SUPPRESS_CASTER_PROCS: a '
          'tick rolls no proc (the staff included). Look: stock Lifebloom\'s bloom 33778 (SV 8101), icon 2101.',
    raw_overrides=kit.raw('Heals up to ' f'{_BLOOM_MAX_TARGETS} allies within $a1 yd for {{pot1}}.', spell_level=1,
                          DefenseType=kit.DMG_CLASS_MAGIC, SpellVisualID_1=_SV_LIFEBLOOM_BLOOM,
                          MaxTargets=_BLOOM_MAX_TARGETS, AttributesEx2=kit.ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
scripted_by(zaetars_bloom_heal_218980, 'spell_mara_item_zaetars_bloom_heal')

zaetars_bloom_218979 = spell(
    id=218979, name="Zaetar's Bloom", school=School.NATURE, attributes=_ATTR0_DO_NOT_DISPLAY | _ATTR0_DO_NOT_LOG,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=_BLOOM_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DUMMY, amplitude=_BLOOM_TICK_MS,
                    implicit_target_a=kit.TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_LIFEBLOOM,
    notes='Maraudon hard mode, Zaetar\'s Last Breath: the bloom\'s keeper, cast by the wearer on itself from '
          'spell_mara_item_zaetars_last_breath when the staff procs. 6 s (the doc: "for 6 sec"), a PERIODIC_DUMMY '
          'every 2 s (3 ticks). spell_mara_item_zaetars_bloom holds the spot (the ally\'s feet at the proc), its map '
          'and instance and the look (301382, a flower at the spot, a timed summon); each tick the wearer casts the '
          'tier\'s 218980 at the spot, if still on that map and instance. One bloom per wearer: a new proc refreshes '
          'this aura and moves the spot (the old flower fades, the new one appears); a tick never heals at an old '
          'spot. Hidden (DO_NOT_DISPLAY): the flower is the look. The aura goes at the wearer\'s death or a teleport '
          '(the bloom with it). The tier copies run the same script (TierSpell gives the copy\'s heal). Positive, no '
          'dispel type.',
    raw_overrides=kit.raw('A bloom heals allies around it.', spell_level=1),
)
scripted_by(zaetars_bloom_218979, 'spell_mara_item_zaetars_bloom')

zaetars_last_breath_218978 = kit.equip_aura(
    218978, "Zaetar's Last Breath", School.NATURE, [_proc_trigger(zaetars_bloom_218979.id)],
    'Your helpful spells have a chance to leave a bloom at the target that heals up to '
    f'{_BLOOM_MAX_TARGETS} allies within $218980a1 yd for ' + pot_text(zaetars_bloom_heal_218980)
    + ' every $218979t1 sec for $218979d.',
    _ICON_LIFEBLOOM,
    'Maraudon hard mode, Zaetar\'s Last Breath (Princess Theradras, Mother of the Centaur, staff, Intellect, Haste; '
    'healer), the Equip (G5 A: "your helpful spells", Systems.md section 5; the doc says "your direct heals"): a '
    'passive PROC_TRIGGER_SPELL aura naming the bloom\'s keeper 218979. spell_proc: landed positive magic and none '
    'class spells (0x4400; periodic ticks are not in the flags, so a heal over time\'s ticks roll nothing), heal or '
    'no-heal type (a buff or a heal over time\'s application lands with no heal), hit phase, normal or critical, 20%, '
    '10 s internal cooldown (a bloom every 17.7 s at 0.65 helpful spells a second). '
    'spell_mara_item_zaetars_last_breath: the wearer\'s own spell (not an item\'s), not a self-only spell (seals, '
    'forms, mounts, tracking), on the wearer or a player of its group or raid, alive, never hostile or charmed; then '
    'one roll per cast (a Chain Heal rolls for its first such ally). On the proc the script prevents the default cast '
    'and casts the tier\'s 218979 on the wearer itself, then plants the bloom at the ally\'s feet. Item auras get no '
    'Proc Chance. scale="budget": each tier above 71 carries its own Equip, proc row, keeper and heal. Bots: passive.',
    proc_type_mask=_HELPFUL_SPELLS, proc_chance=int(_ZAETAR_CHANCE),
)
procs_on(zaetars_last_breath_218978, proc_flags=_HELPFUL_SPELLS, spell_type_mask=_HELPFUL_TYPES,
         spell_phase_mask=kit.PROC_SPELL_PHASE_HIT, hit_mask=kit.PROC_HIT_NORMAL_OR_CRITICAL, chance=_ZAETAR_CHANCE,
         cooldown_ms=_ZAETAR_ICD_MS)
scripted_by(zaetars_last_breath_218978, 'spell_mara_item_zaetars_last_breath')

# --- Mother's Grief (fist weapon, one-hand, Agility, Equip) ----------------------------------------------------------

grief_218982 = spell(
    id=218982, name='Grief', school=School.NORMAL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_GRIEF_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_RATING, base_points=_GRIEF_HASTE_RATING - 1,
                    misc_value=kit.HASTE_RATING_MASK, implicit_target_a=kit.TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_FRENZY,
    notes='Maraudon hard mode, Mother\'s Grief: the stacks, cast by the wearer (triggered by 218981) on itself '
          '(TARGET_UNIT_CASTER, so the enemy the proc names is never the target). 4 s: haste rating +4 a stack '
          '(MOD_RATING, the stock melee + ranged + spell haste mask 917504; BasePoints 3 + DieSides 1; the engine '
          'multiplies the amount by the stacks, AuraEffect::CalculateAmount), up to 5 stacks (CumulativeAura 5, the '
          'same on every tier, G16 A); each new stack, and each hit at 5 stacks, refreshes the 4 s, so the stacks fall '
          '4 s after the last landed melee hit (the doc: "when you stop attacking for 4 sec"). MOD_RATING on haste '
          'rides the secondary curve (G17 A): each tier\'s copy takes the secondary-curve ratio (5 / 7 / 10 a stack '
          'on the 81 / 91 / 101 tiers). Spell haste: it shortens casts and every GCD (Systems.md section 3). A rating, '
          'not a percent buff: it joins no haste group. A visible positive buff, not passive, no dispel type. '
          'SUPPRESS_CASTER_PROCS. "Grief" is a name twin of Theradras\'s stacks (nothing shared). Look: stock Frenzy '
          'Effect 19615 (SV 6119, icon 1562), not Theradras\'s Storm of Grief.',
    raw_overrides=kit.raw('Increases haste rating by $s1 for $d. Stacks up to ' f'{_GRIEF_STACKS} times.',
                          'Haste rating increased by $s1.', spell_level=1, SpellVisualID_1=_SV_FRENZY,
                          CumulativeAura=_GRIEF_STACKS, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)

mothers_grief_218981 = kit.equip_aura(
    218981, "Mother's Grief", School.NORMAL, [_proc_trigger(grief_218982.id)],
    'Each of your melee hits grants a stack of Grief, increasing your haste rating by $218982s1, up to '
    f'{_GRIEF_STACKS} stacks. The stacks fall when you stop attacking for $218982d.',
    _ICON_FRENZY,
    'Maraudon hard mode, Mother\'s Grief (Princess Theradras, Mother of the Centaur, one-hand fist weapon, Agility, '
    'Haste), the Equip (G17 A): a passive PROC_TRIGGER_SPELL aura that casts 218982 on the wearer. spell_proc: landed '
    'melee swings and melee abilities (0x14, either hand; ranged excluded), damage type, hit phase, normal or '
    'critical, 100%, no internal cooldown (every landed hit; the stacks cap the value). spell_mara_item_mothers_grief: '
    'the wearer\'s own hit (not an item\'s spell), the wearer alive; one stack per cast (a cleave or a Whirlwind adds '
    'one, on its first target; an auto attack is its own). Item auras get no Proc Chance. scale="budget": each tier '
    'above 71 carries its own Equip, proc row and Grief.',
    proc_type_mask=kit.MELEE_HITS, proc_chance=100,
)
_hit_proc(mothers_grief_218981, kit.MELEE_HITS, 100.0, 0)
scripted_by(mothers_grief_218981, 'spell_mara_item_mothers_grief')
