"""
The Sunken Temple list item effects (the Sunken Temple gear stage, STG-FX; HANDOFF section 4.1; designer text:
docs/dungeons/sunken-temple-rework.md ## Loot, decisions 63 and 64): the two new trinkets' effects (Vial of Corrupted
Blood, G9 A; Shed Scale of the Dreamer, G10 A) and the six stock weapon procs rebuilt on potency (G11 A: Smoldering
Claw's and Firebreather's Fireballs, Drakefang Butcher's Rend, Blade of the Wretched's Corruption, Fist of the Damned's
Drain Life, Dragon's Call's whelp). The items that carry them are the three LIST files (sunken_temple_list_a.py:
Smoldering Claw, Firebreather, Drakefang Butcher; sunken_temple_list_b.py: Blade of the Wretched, Fist of the Damned,
Vial of Corrupted Blood; sunken_temple_list_c.py: Dragon's Call, Shed Scale of the Dreamer); the hard mode effects are
sunken_temple_hard_mode_effects.py (STG-HM). No stock effect spell survives on a rebuilt weapon (HANDOFF 1.5): Fireball
15662 and 16413, Rend 14118, Corruption 18088, Drain Life 18084 and Dragon's Call 13049 (and its whelp, creature 8776)
are simply dropped from their slots, never edited here.

Every effect is `scale="budget"` on the `vanilla_dungeon` ladder: the declared numbers are the Heroic tier's (66 Epic,
the ladder's effect reference); the Normal tier (each item's own level, 53-57 Rare) and the three empowered tiers
(76 / 86 / 96 Epic) carry copies (lib/item_spell_copies.py). Damage is a flat number per item level (G12 A, the
2026-12-10 trinket rule and "a proc that strikes again is a flat potency": base potency only, rebase exempt, no spell
power or attack power coefficient); Shed Scale's absorb is a tank self effect on base potency (G10 A, G12 A; the
Gnomeregan Saved by the Bell shape). A script casts its tier's copy (ItemSpellCopies::Resolve). The scripts are
modules/mod-dungeon-bosses src/SunkenTemple/sunken_temple_items.cpp (ids mirrored in SunkenTempleItemsLogic.h; the
shared rules in SunkenTempleItemsCommon.h, the engine glue in SunkenTempleItemsEngine.h, both shared with the hard
mode items, which reuse the whelp engine for Waking Nightmare). One creature: Dragon's Call's whelp (301385,
source/npcs/sunken_temple/items.py), a look only (G13 A), the stock Emerald Dragon Whelp's display 694.

Ids: the `sunken_temple_items` reservation (source/ids.yaml), list effect slice 223100-223139; this file 223100-223116,
223117-223139 spare; creature 301385 (the FX slice; 301386 is HM's, 301387-301389 spare).

  223100  Smoldering Claw          Equip: PROC_TRIGGER_SPELL -> 223101. Landed melee swings and melee abilities (0x14),
                                   damage type, hit phase, 15%, 10 sec cooldown. spell_sunk_item_smoldering_claw
                                   (the shared hit proc script): one roll per cast, the payout rule.
  223101  Fireball                 Fire, base potency 145 direct and 6 a tick (a tick every 2 sec for 6 sec), 15662's
                                   shape. Normal floors 67 and 1.6 (G4 A).
  223102  Firebreather             Equip: as the Claw's (0x14, 15%, 10 sec). spell_sunk_item_firebreather.
  223103  Fireball                 Fire, base potency 80 direct and 4 a tick, 16413's shape. Normal floors 36 and 0.8.
  223104  Drakefang Butcher        Equip: 0x14, 20%, 20 sec. spell_sunk_item_drakefang_butcher.
  223105  Rend                     Physical bleed (no armor on ticks), base potency 17 a tick, a tick every 3 sec for
                                   30 sec (14118's shape), no dispel type. Normal floor 3.65.
  223106  Blade of the Wretched    Equip: 0x14, 20%, 10 sec. spell_sunk_item_blade_of_the_wretched.
  223107  Corruption               Shadow, base potency 44 a tick, a tick every 1 sec for 3 sec (18088's shape), dispel
                                   type Magic. Normal floor 21.6.
  223108  Fist of the Damned       Equip: 0x14, 20%, 10 sec. spell_sunk_item_fist_of_the_damned.
  223109  Drain Life               Shadow, a health leech (HEALTH_LEECH, 18084's shape), base potency 85 direct; the
                                   wearer heals for the damage drained (EffectMultipleValue 1). Normal floor 15.
  223110  Vial of Corrupted Blood  Equip (G9 A): PROC_TRIGGER_SPELL -> 223111; effect 2 a DUMMY whose radius (5 yd) is
                                   the jump's. Landed attacks and damaging spells (0x11154), damage type, hit phase,
                                   25%, 10 sec internal cooldown. spell_sunk_item_vial_of_corrupted_blood: one roll per
                                   cast, the payout rule; after the infection the script lands the same tier's 223111
                                   on one other enemy within the radius of the enemy hit (the jump).
  223111  Corrupted Blood          Nature, base potency 8 a tick, a tick every 2 sec for 10 sec; no stacks: a new one
                                   refreshes it. Never jumps itself (pure data; the jump is the Equip's script).
  223112  Dragon's Call            Equip (G13 A): PROC_TRIGGER_SPELL naming 223113. Landed melee swings and melee
                                   abilities (0x14), 20%, 20 sec internal cooldown (longer than the whelp's 10 sec).
                                   spell_sunk_item_dragons_call: one roll per cast, the payout rule; the proc casts the
                                   tier's 223113 on the wearer and calls the whelp.
  223113  Dragon's Call            the whelp's clock on the wearer: 10 sec, a PERIODIC_DUMMY every 2 sec (5 breaths).
                                   spell_sunk_item_dragons_call_whelp holds the whelp (301385); each tick the whelp
                                   shows its spit (223115) and the wearer casts the tier's 223114 at the wearer's
                                   current target (re-found each tick).
  223114  Emerald Breath           Nature, base potency 30 direct, each breath. Normal floor 23.4 (G4 A: the stock
                                   whelp's spits).
  223115  Emerald Breath           the breath's look, cast by the whelp at the target (a DUMMY; Acid Spit 9591's
                                   missile, the stock whelp's own attack).
  223116  Shed Scale of the Dreamer
                                   Use (G10 A; 2 min, off the GCD): 10 sec on the wearer, SCHOOL_ABSORB every school,
                                   base potency 160 (absorb, rebase exempt).

The five melee hit procs (Smoldering Claw, Firebreather, Drakefang Butcher, Blade of the Wretched, Fist of the Damned)
share one script class (spell_sunk_item_hit_proc in the C++, registered five times, under each item's name): one roll
per cast, the wearer's own hit, the enemy hit by the payout rule. What may proc is the proc row's flags (0x14 melee
only); the data rolls the chance and the internal cooldown and triggers the tier's payout. The Vial's roll is the same
rule on the attacks-and-spells mask, Dragon's Call's the melee one with the whelp as its payout.

**Why flat chances, not procs per minute** (G11 A): docs/Systems.md section 5 makes every new proc a flat percent with
an internal cooldown; the stock procs per minute (15662 and 16413 PPM 1, 14118 PPM 1, 18088 PPM 1.7, 18084 PPM 1.1,
13049 PPM 0.8) go with their spells. The internal cooldowns are the throttle against haste and cleaves.

**Sizing** (proposals, STAGE-STG-FX report; the wailing_caverns_effects.py "Sizing" method at the Heroic tier, the
dps_trinket_kit.py flat numbers): the 0.7 effect discount removes 0.3 x the item's stat points, at 0.1% of a 2,000
output a point: about 22 a second on a trinket, about 17 on a one-hand weapon, about 30 on a two-hander (slot
multiplier 1.0 against 0.5625); a tank's share about 14 a second (the Ringside Bell's line). A rebase exempt base
potency point is about 2.68 a direct hit at level 60 (T 1.5 sec), 1.78 a 1 sec tick, 3.57 a 2 sec tick, 5.35 a 3 sec
tick, and 10.6 an absorb. Attempts: 1.3 landed melee hits a second (attacks and damaging spells alike for the Vial).
- Smoldering Claw (two-hander): one Fireball every 10 + 1 / (0.15 x 1.3) = 15.1 sec, about 387 and 3 x 21 (potency 145
  and 6): about 30 a second.
- Firebreather (one-hander; stock 16413 about half the Claw's): the same rate, about 214 and 3 x 14 (potency 80 and 4):
  about 17 a second.
- Drakefang Butcher (two-hander): a proc every 20 + 3.8 = 23.8 sec against a 30 sec bleed, up about 99%; about 91 a
  tick every 3 sec (potency 17): about 30 a second.
- Blade of the Wretched (one-hander): one Corruption every 10 + 3.8 = 13.8 sec, 3 ticks of about 78 (potency 44):
  about 17 a second.
- Fist of the Damned (one-hander): one drain every 13.8 sec, about 228 (potency 85): about 16.5 a second, and the
  wearer heals as much (the stock shape's bonus, not counted).
- Vial of Corrupted Blood (trinket, sized for 2 targets): an infection every 10 + 1 / (0.25 x 1.3) = 13.1 sec against
  a 10 sec DoT, up about 76%; about 29 a tick every 2 sec (potency 8): about 11 a second on each of the enemy hit and
  the enemy it jumps to, 22 at two; a caster (0.67 casts a second) one every 16 sec.
- Dragon's Call (one-hander): one whelp every 20 + 1 / (0.2 x 1.3) = 23.8 sec, 5 breaths of about 80 (potency 30):
  about 17 a second.
- Shed Scale of the Dreamer (tank): about 1,695 absorbed every 2 min (potency 160): about 14 a second.

**Leveling caveat** (HANDOFF 4): a Normal copy scales by the tier ratio, budget(own level) / budget(66): 0.5538 at 53
and 54, 0.5885 at 56, 0.6058 at 57. At the required level the Normal copies read: the Claw's Fireball about 163 and 9
a tick at 49 (stock 15662: 135 and 5), Firebreather's about 86 and 6 a tick at 48 (stock 16413: 70 and 3), the Rend 37
a tick at 48 (stock 14118: 15), the Corruption 32 a tick at 49 (stock 18088: 30), the drain about 96 at 49 (stock
18084: 30), the Vial 13 a tick at 49, the breath 52.5 at 52 (its floor binds; the plain ratio would read 39), the
absorb about 796 at 51 (STAGE-STG-FX report; lib/test_sunken_temple_effects.py pins them).

**Normal floors** (G4 A): the six rebuilt damage procs carry `Effect(copy_floor={'normal': p})` on every potency line,
so their Normal copies never read below the stock spell at the item's required level: the Claw's Fireball 67 and 1.6
(135 and 5 at 49), Firebreather's 36 and 0.8 (70 and 3 at 48), the Rend 3.65 (15 at 48), the Corruption 21.6 (30 at
49), the drain 15 (30 at 49), the breath 23.4 (52.5 at 52: the stock whelp's Acid Spit 9591, 64 to 86, cast about 3.5
times in its 15 sec, spread over 5 breaths; its melee is not matched, the whelp is now a look only). Five sit below the
plain ratio today, so they bind only if a later retune lowers the Heroic numbers; the breath's binds today (Normal 23.4
against the plain 18.2). The two trinkets read sensibly at their levels and carry none (G4 A: the six rebuilt procs
only).

Rules (HANDOFF section 4): damage reaches enemies already in combat only, never one under a crowd control damage breaks,
never a player side unit; the Vial's jump is checked from the enemy hit (in its sight) and never jumps again; a cast
rolls once (the scripts' CastStamp, filters first, then the roll); every payout carries SUPPRESS_CASTER_PROCS (none
feeds a proc); item auras get no Proc Chance; the wearer's own spells only, never an item's. The Physical payout: the
Rend's ticks are DefenseType MELEE but periodic, so they never pass Unit::CalculateSpellDamageTaken and never consume
the Haunted set's Haunting Mark; no list payout is a direct physical hit, so INT needs no skip for these (the
SunkenTempleItems::IsItemSpell helper is there if a later one is). Name twins (allowed; nothing shared with the build):
Fireball, Rend, Corruption, Drain Life and Dragon's Call (the stock spells), Corrupted Blood (the Avatar's 24328 look,
accepted, HANDOFF 4.1), Emerald Dragon Whelp (the stock 8776). None of the looks were checked in game.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import pot_text, procs_on, scripted_by, spell

from source.items import dps_trinket_kit as kit

_ATTR0_DO_NOT_LOG = 0x00000100
_HEALTH_LEECH = 9               # SPELL_EFFECT_HEALTH_LEECH (lib.dsl EffectType does not name it)
_MECHANIC_BLEED = 15
_DISPEL_MAGIC = 1
_SCHOOL_MASK_ALL = 127

# "Your attacks and damaging spells" (G9 A): landed harmful magic and none class spells and melee and ranged swings and
# abilities (0x11154); the damage type keeps hits that deal damage (U12 A).
_ATTACKS_AND_DAMAGING_SPELLS = kit.HARMFUL_SPELLS | kit.WEAPON_HITS

# Stock looks and icons, read from the client Spell.dbc by spell 2026-12-18 (none checked in game yet).
_SV_FIREBALL = 67               # Fireball 15662 and 16413 (the stock Smoldering Claw and Firebreather procs' look)
_ICON_FIREBALL = 183            # Fireball 15662
_SV_REND = 372                  # Rend 14118 (the stock Drakefang Butcher proc's look)
_ICON_REND = 245                # Rend 14118
_SV_CORRUPTION = 381            # Corruption 18088 (the stock Blade of the Wretched proc's look)
_ICON_CORRUPTION = 313          # Corruption 18088
_SV_DRAIN_LIFE = 680            # Drain Life 18084 (the stock Fist of the Damned proc's look)
_ICON_DRAIN_LIFE = 546          # Drain Life 18084
_SV_CORRUPTED_BLOOD = 7273      # Corrupted Blood 24328 (the Avatar's look twin, accepted: HANDOFF 4.1)
_ICON_CORRUPTED_BLOOD = 160     # Corrupted Blood 24328
_ICON_DRAGONS_CALL = 217        # Dragon's Call 13049
_SV_ACID_SPIT = 854             # Acid Spit 9591: the stock Emerald Dragon Whelp 8776's own attack (a green missile)
_ICON_ACID_SPIT = 636           # Acid Spit 9591
_ACID_SPIT_SPEED = 24.0         # 9591's missile speed
_SV_INFRA_GREEN_SHIELD = 12658  # Infra-Green Shield 59288: a green shield around the wearer
_ICON_INFRA_GREEN_SHIELD = 2025  # Infra-Green Shield 59288

# Smoldering Claw (G11 A, G16 A: 15662's shape)
_CLAW_CHANCE, _CLAW_ICD_MS = 15.0, 10000
_CLAW_FIREBALL_POTENCY = 145.0                        # direct, flat: about 387 at level 60
_CLAW_BURN_POTENCY = 6.0                              # a tick, flat: about 21
_CLAW_FIREBALL_FLOOR, _CLAW_BURN_FLOOR = 67.0, 1.6    # G4 A: 135 and 5 at level 49 (15662's)
_FIREBALL_MS, _FIREBALL_TICK_MS = 6000, 2000          # 15662's and 16413's: 6 sec, a tick every 2 sec
# Firebreather (G11 A, G16 A: 16413's shape)
_BREATHER_CHANCE, _BREATHER_ICD_MS = 15.0, 10000
_BREATHER_FIREBALL_POTENCY = 80.0                     # direct, flat: about 214
_BREATHER_BURN_POTENCY = 4.0                          # a tick, flat: about 14
_BREATHER_FIREBALL_FLOOR, _BREATHER_BURN_FLOOR = 36.0, 0.8  # G4 A: 70 and 3 at level 48 (16413's)
# Drakefang Butcher (G11 A: 14118's shape)
_BUTCHER_CHANCE, _BUTCHER_ICD_MS = 20.0, 20000
_REND_MS, _REND_TICK_MS = 30000, 3000
_REND_POTENCY = 17.0                                  # a tick, flat: about 91
_REND_FLOOR = 3.65                                    # G4 A: 15 a tick at level 48 (14118's)
# Blade of the Wretched (G11 A, G17 A: 18088's shape)
_BLADE_CHANCE, _BLADE_ICD_MS = 20.0, 10000
_CORRUPTION_MS, _CORRUPTION_TICK_MS = 3000, 1000
_CORRUPTION_POTENCY = 44.0                            # a tick, flat: about 78
_CORRUPTION_FLOOR = 21.6                              # G4 A: 30 a tick at level 49 (18088's)
# Fist of the Damned (G11 A, G15 A: 18084's shape)
_FIST_CHANCE, _FIST_ICD_MS = 20.0, 10000
_DRAIN_POTENCY = 85.0                                 # direct, flat: about 228
_DRAIN_FLOOR = 15.0                                   # G4 A: 30 at level 49 (18084's)
# Vial of Corrupted Blood (G9 A)
_VIAL_CHANCE, _VIAL_ICD_MS = 25.0, 10000
_BLOOD_MS, _BLOOD_TICK_MS = 10000, 2000               # the HANDOFF: "over 10 sec", a tick every 2 sec
_BLOOD_POTENCY = 8.0                                  # a tick, flat: about 29
_JUMP_RADIUS = 5.0                                    # the HANDOFF: "within 5 yd"
# Dragon's Call (G11 A, G13 A)
_CALL_CHANCE, _CALL_ICD_MS = 20.0, 20000              # the internal cooldown longer than the whelp's 10 sec
_WHELP_MS, _WHELP_TICK_MS = 10000, 2000               # the HANDOFF: "every 2 sec for 10 sec"
_BREATH_POTENCY = 30.0                                # direct, flat, each breath: about 80
_BREATH_FLOOR = 23.4                                  # G4 A: 52.5 at level 52 (the stock whelp's spits, docstring)
# Shed Scale of the Dreamer (G10 A)
_SCALE_COOLDOWN_MS = 120000                           # "2 min cooldown"
_SCALE_MS = 10000                                     # "for 10 sec"
_SCALE_POTENCY = 160.0                                # absorb, flat: about 1,695 at level 60


def _proc_trigger(trigger_spell: int) -> Effect:
    """A PROC_TRIGGER_SPELL aura on the wearer: the engine casts `trigger_spell` (the tier's copy) at the proc's
    target (the enemy hit)."""
    return Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=trigger_spell,
                  implicit_target_a=kit.TARGET_UNIT_CASTER)


def _hit_proc(equip, flags: int, chance: float, cooldown_ms: int) -> None:
    """The hit proc row every list proc shares: landed swings and abilities (`flags`: melee 0x14, or the Vial's
    attacks and damaging spells 0x11154), damage type, hit phase, normal or critical, a flat chance, an internal
    cooldown."""
    procs_on(equip, proc_flags=flags, spell_type_mask=kit.PROC_SPELL_TYPE_DAMAGE,
             spell_phase_mask=kit.PROC_SPELL_PHASE_HIT, hit_mask=kit.PROC_HIT_NORMAL_OR_CRITICAL, chance=chance,
             cooldown_ms=cooldown_ms)


def _fireball(spell_id: int, item: str, trigger: int, stock: int, direct: float, burn: float, direct_floor: float,
              burn_floor: float, notes: str) -> object:
    """A rebuilt stock Fireball (15662 / 16413's shape): direct Fire and a 6 sec burn, both flat per item level."""
    return spell(
        id=spell_id, name='Fireball', school=School.FIRE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=_FIREBALL_MS,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=direct, potency_kind='direct',
                        rebase_exempt=True,  # a flat amount per item level (G12 A)
                        time_basis_ms=kit.PAYOUT_MS, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY,
                        copy_floor={'normal': direct_floor}),
                 Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_potency=burn,
                        potency_kind='periodic', rebase_exempt=True,  # a flat amount per item level (G12 A)
                        amplitude=_FIREBALL_TICK_MS, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY,
                        copy_floor={'normal': burn_floor})],
        spell_icon_id=_ICON_FIREBALL,
        notes=f'Sunken Temple list, {item}: the Fireball (G11 A, G16 A: the stock {stock} rebuilt on potency in the '
              f'same shape), cast by the wearer (triggered by {trigger}) on the enemy hit. ' + notes
              + ' The burn: no stacks, a new Fireball refreshes it; no dispel type (the stock one\'s). DefenseType '
              'MAGIC, ALWAYS_HIT, NO_REFLECTION, SUPPRESS_CASTER_PROCS (its hit and its ticks never proc an item: the '
              'flags of every list proc row hold no periodic tick). Look: stock Fireball ' f'{stock} (SV 67, icon '
              f'183). The stock {stock} is not touched.',
        raw_overrides=kit.payout_raw('Hurls a fiery ball at the enemy for {pot1} Fire damage and {pot2} Fire damage '
                                     'every $t2 sec for $d.', 'Burning: {pot2} Fire damage every $t2 sec.',
                                     SpellVisualID_1=_SV_FIREBALL),
    )


def _melee_equip(spell_id: int, name: str, school: int, payout, desc: str, icon: int, notes: str, chance: float,
                 cooldown_ms: int, script: str) -> object:
    """A rebuilt weapon proc's Equip: the shared melee hit proc row and script."""
    equip = kit.equip_aura(spell_id, name, school, [_proc_trigger(payout.id)], desc, icon, notes,
                           proc_type_mask=kit.MELEE_HITS, proc_chance=int(chance))
    _hit_proc(equip, kit.MELEE_HITS, chance, cooldown_ms)
    scripted_by(equip, script)
    return equip


def _melee_notes(item: str, stock: int, payout: int, chance: float, cooldown_ms: int, rate: str) -> str:
    return (f'the new Equip (G11 A: the stock Chance on hit {stock} rebuilt): a passive PROC_TRIGGER_SPELL aura that '
            f'casts {payout} on the enemy hit. spell_proc: landed melee swings and melee abilities (0x14; ranged '
            f'excluded), damage type, hit phase, normal or critical, {int(chance)}%, {cooldown_ms // 1000} s internal '
            f'cooldown (a flat chance, not the stock procs a minute: {rate}). spell_sunk_item_{item} (the shared hit '
            'proc script): the wearer\'s own hit (never an item\'s spell), the enemy hit alive, attackable, in combat, '
            'not under a crowd control damage breaks and never player side; one roll per cast. Item auras get no Proc '
            f'Chance. The stock {stock} is not touched: the item simply drops its slot. scale="budget": the copy '
            'carries its own payout and proc row.')


# =====================================================================================================================
# Dreamscythe

# --- Smoldering Claw 12243 (two-hand polearm, Agility, Equip) --------------------------------------------------------

fireball_223101 = _fireball(
    223101, 'Smoldering Claw 12243', 223100, 15662, _CLAW_FIREBALL_POTENCY, _CLAW_BURN_POTENCY, _CLAW_FIREBALL_FLOOR,
    _CLAW_BURN_FLOOR,
    'Fire: effect 1 base potency 145 direct (rebase exempt, T 1.5 s: about 387 at level 60 on the Heroic tier), effect '
    '2 base potency 6 a tick (periodic, T 2 s: about 21 a tick), a tick every 2 s for 6 s (15662\'s 135 and 5). '
    'Normal floors 67 and 1.6 (G4 A: 135 and 5 at level 49, 15662\'s).')

smoldering_claw_223100 = _melee_equip(
    223100, 'Smoldering Claw', School.FIRE, fireball_223101,
    'Your melee hits have a chance to hurl a fiery ball at the target for ' + pot_text(fireball_223101)
    + ' Fire damage and burn it for ' + pot_text(fireball_223101, 2) + ' Fire damage every $223101t2 sec for '
    '$223101d.',
    _ICON_FIREBALL,
    'Sunken Temple list, Smoldering Claw 12243 (Dreamscythe, two-hand polearm, Agility), '
    + _melee_notes('smoldering_claw', 15662, 223101, _CLAW_CHANCE, _CLAW_ICD_MS,
                   'one Fireball every 15.1 s at 1.3 landed melee hits a second, about 30 damage a second'),
    _CLAW_CHANCE, _CLAW_ICD_MS, 'spell_sunk_item_smoldering_claw')

# --- Firebreather 10797 (one-hand sword, Strength, Equip; a tank sword) ----------------------------------------------

fireball_223103 = _fireball(
    223103, 'Firebreather 10797', 223102, 16413, _BREATHER_FIREBALL_POTENCY, _BREATHER_BURN_POTENCY,
    _BREATHER_FIREBALL_FLOOR, _BREATHER_BURN_FLOOR,
    'Fire: effect 1 base potency 80 direct (rebase exempt, T 1.5 s: about 214 at level 60 on the Heroic tier), effect '
    '2 '
    'base potency 4 a tick (periodic, T 2 s: about 14 a tick), a tick every 2 s for 6 s (16413\'s 70 and 3: about half '
    'the Claw\'s, a one-hander). Normal floors 36 and 0.8 (G4 A: 70 and 3 at level 48, 16413\'s). Its own spell (a '
    'separate family from the Claw\'s 223101), the same look.')

firebreather_223102 = _melee_equip(
    223102, 'Firebreather', School.FIRE, fireball_223103,
    'Your melee hits have a chance to hurl a fiery ball at the target for ' + pot_text(fireball_223103)
    + ' Fire damage and burn it for ' + pot_text(fireball_223103, 2) + ' Fire damage every $223103t2 sec for '
    '$223103d.',
    _ICON_FIREBALL,
    'Sunken Temple list, Firebreather 10797 (Dreamscythe, one-hand sword, Strength; a tank sword), '
    + _melee_notes('firebreather', 16413, 223103, _BREATHER_CHANCE, _BREATHER_ICD_MS,
                   'one Fireball every 15.1 s, about 17 damage a second'),
    _BREATHER_CHANCE, _BREATHER_ICD_MS, 'spell_sunk_item_firebreather')

# =====================================================================================================================
# Morphaz and Hazzas

# --- Drakefang Butcher 12463 (two-hand sword, Strength, Equip) -------------------------------------------------------

rend_223105 = spell(
    id=223105, name='Rend', school=School.NORMAL, mechanic=_MECHANIC_BLEED, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=_REND_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_potency=_REND_POTENCY,
                    potency_kind='periodic', rebase_exempt=True,  # a flat amount per item level (G12 A)
                    amplitude=_REND_TICK_MS, mechanic=_MECHANIC_BLEED, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY,
                    copy_floor={'normal': _REND_FLOOR})],
    spell_icon_id=_ICON_REND,
    notes='Sunken Temple list, Drakefang Butcher 12463: the bleed (G11 A: the stock 14118 rebuilt on potency in the '
          'same shape), cast by the wearer (triggered by 223104) on the enemy hit. Physical, base potency 17 a tick '
          'only (rebase exempt, periodic, T 3 s: about 91 a tick at level 60 on the Heroic tier), a tick every 3 s for '
          '30 s (14118\'s), no stacks, no dispel type: a new one refreshes it. Mechanic BLEED 15 on the spell and the '
          'effect, so armor never reduces a tick (Unit::IsDamageReducedByArmor). DefenseType MELEE (14118\'s; the RFD '
          'Glutton\'s Cleaver and Maraudon Gatorbite Axe precedent): its ticks never pass '
          'Unit::CalculateSpellDamageTaken, so the Haunted set\'s Haunting Mark (ModifySpellDamageTaken, melee and '
          'ranged classes) is never consumed by it and needs no skip. Up about 99% of the time (a proc every 23.8 s): '
          'about 30 damage a second (a two-hander). Normal floor 3.65 (G4 A: 15 a tick at level 48, 14118\'s 15). '
          'ALWAYS_HIT (no dodge, parry or miss on the application), NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: stock '
          'Rend 14118 (SV 372, icon 245). The stock 14118 is not touched.',
    raw_overrides=kit.payout_raw('Wounds the enemy for {pot1} Physical damage every $t1 sec for $d.',
                                 'Bleeding: {pot1} Physical damage every $t1 sec.', defense=kit.DMG_CLASS_MELEE,
                                 SpellVisualID_1=_SV_REND),
)

drakefang_butcher_223104 = _melee_equip(
    223104, 'Drakefang Butcher', School.NORMAL, rend_223105,
    'Your melee hits have a chance to wound the target, causing it to bleed for ' + pot_text(rend_223105)
    + ' Physical damage every $223105t1 sec for $223105d.',
    _ICON_REND,
    'Sunken Temple list, Drakefang Butcher 12463 (Morphaz and Hazzas, two-hand sword, Strength), '
    + _melee_notes('drakefang_butcher', 14118, 223105, _BUTCHER_CHANCE, _BUTCHER_ICD_MS,
                   'a bleed every 23.8 s against its 30 s, up about 99%, about 30 damage a second'),
    _BUTCHER_CHANCE, _BUTCHER_ICD_MS, 'spell_sunk_item_drakefang_butcher')

# =====================================================================================================================
# Jammal'an and Ogom

# --- Blade of the Wretched 10803 (one-hand sword, Agility, Equip) ----------------------------------------------------

corruption_223107 = spell(
    id=223107, name='Corruption', school=School.SHADOW, dispel=_DISPEL_MAGIC, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=_CORRUPTION_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_potency=_CORRUPTION_POTENCY,
                    potency_kind='periodic', rebase_exempt=True,  # a flat amount per item level (G12 A)
                    amplitude=_CORRUPTION_TICK_MS, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY,
                    copy_floor={'normal': _CORRUPTION_FLOOR})],
    spell_icon_id=_ICON_CORRUPTION,
    notes='Sunken Temple list, Blade of the Wretched 10803: the Corruption (G11 A, G17 A: the stock 18088 rebuilt on '
          'potency in the same shape), cast by the wearer (triggered by 223106) on the enemy hit. Shadow, base potency '
          '44 a tick only (rebase exempt, periodic, T 1 s: about 78 a tick at level 60 on the Heroic tier), a tick '
          'every 1 s for 3 s (18088\'s), no stacks: a new one refreshes it. Dispel type Magic (18088\'s, G17 A). One '
          'every 13.8 s: about 17 damage a second. Normal floor 21.6 (G4 A: 30 a tick at level 49, 18088\'s 30). '
          'DefenseType MAGIC, ALWAYS_HIT, NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: stock Corruption 18088 (SV 381, '
          'icon 313). The stock 18088 is not touched.',
    raw_overrides=kit.payout_raw('Corrupts the enemy for {pot1} Shadow damage every $t1 sec for $d.',
                                 'Corrupted: {pot1} Shadow damage every $t1 sec.', SpellVisualID_1=_SV_CORRUPTION),
)

blade_of_the_wretched_223106 = _melee_equip(
    223106, 'Blade of the Wretched', School.SHADOW, corruption_223107,
    'Your melee hits have a chance to corrupt the target for ' + pot_text(corruption_223107)
    + ' Shadow damage every $223107t1 sec for $223107d.',
    _ICON_CORRUPTION,
    'Sunken Temple list, Blade of the Wretched 10803 (Jammal\'an and Ogom, one-hand sword, Agility), '
    + _melee_notes('blade_of_the_wretched', 18088, 223107, _BLADE_CHANCE, _BLADE_ICD_MS,
                   'one Corruption every 13.8 s, about 17 damage a second'),
    _BLADE_CHANCE, _BLADE_ICD_MS, 'spell_sunk_item_blade_of_the_wretched')

# --- Fist of the Damned 10804 (one-hand mace, Strength, Equip) -------------------------------------------------------

drain_life_223109 = spell(
    id=223109, name='Drain Life', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=_HEALTH_LEECH, base_potency=_DRAIN_POTENCY, potency_kind='direct',
                    rebase_exempt=True,  # a flat amount per item level (G12 A)
                    time_basis_ms=kit.PAYOUT_MS, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY,
                    copy_floor={'normal': _DRAIN_FLOOR})],
    spell_icon_id=_ICON_DRAIN_LIFE,
    notes='Sunken Temple list, Fist of the Damned 10804: the drain (G11 A, G15 A: the stock 18084 rebuilt on potency '
          'in the same shape), cast by the wearer (triggered by 223108) on the enemy hit. Shadow, a health leech '
          '(SPELL_EFFECT_HEALTH_LEECH, 18084\'s), base potency 85 only (rebase exempt, T 1.5 s: about 228 at level 60 '
          'on the Heroic tier); the wearer heals for the damage drained (EffectMultipleValue 1, 18084\'s: '
          'Spell::DoSpellHitOnUnit heals the caster by the damage dealt times it; no separate heal number, G15 A). One '
          'every 13.8 s: about 16.5 damage a second and as much healing. Normal floor 15 (G4 A: 30 at level 49, '
          '18084\'s 30). DefenseType MAGIC, ALWAYS_HIT, NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: stock Drain Life '
          '18084 (SV 680, icon 546). The stock 18084 is not touched.',
    raw_overrides=kit.payout_raw('Drains {pot1} health from the enemy and heals you for the amount drained.',
                                 SpellVisualID_1=_SV_DRAIN_LIFE, EffectMultipleValue_1=1.0),
)

fist_of_the_damned_223108 = _melee_equip(
    223108, 'Fist of the Damned', School.SHADOW, drain_life_223109,
    'Your melee hits have a chance to drain ' + pot_text(drain_life_223109)
    + ' health from the target and heal you for the amount drained.',
    _ICON_DRAIN_LIFE,
    'Sunken Temple list, Fist of the Damned 10804 (Jammal\'an and Ogom, one-hand mace, Strength), '
    + _melee_notes('fist_of_the_damned', 18084, 223109, _FIST_CHANCE, _FIST_ICD_MS,
                   'one drain every 13.8 s, about 16.5 damage a second'),
    _FIST_CHANCE, _FIST_ICD_MS, 'spell_sunk_item_fist_of_the_damned')

# =====================================================================================================================
# Avatar of Hakkar

# --- Vial of Corrupted Blood (new trinket, Crit, Proc Chance, Equip) -------------------------------------------------

corrupted_blood_223111 = spell(
    id=223111, name='Corrupted Blood', school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=_BLOOD_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_potency=_BLOOD_POTENCY,
                    potency_kind='periodic', rebase_exempt=True,  # a flat amount per item level (G12 A)
                    amplitude=_BLOOD_TICK_MS, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_CORRUPTED_BLOOD,
    notes='Sunken Temple list, Vial of Corrupted Blood: the infection, cast by the wearer on the enemy hit (triggered '
          'by 223110) and, by spell_sunk_item_vial_of_corrupted_blood, on the one enemy it jumps to. Nature, base '
          'potency 8 a tick only (rebase exempt, periodic, T 2 s: about 29 a tick at level 60 on the Heroic tier), a '
          'tick every 2 s for 10 s, no stacks: a new infection from the same wearer refreshes it (one per target per '
          'wearer). It never jumps itself: no script, no proc row, and SUPPRESS_CASTER_PROCS, so neither its '
          'application nor a tick rolls the Vial again (its ticks are periodic, outside the Vial\'s flags anyway); the '
          'jump is the Equip\'s script, once per infection. No dispel type (the doc\'s plague is the Avatar\'s; an '
          'item DoT that a mob cannot purge). DefenseType MAGIC, ALWAYS_HIT, NO_REFLECTION. Look: stock Corrupted '
          'Blood 24328 (SV 7273, icon 160; the Avatar\'s look twin, accepted: HANDOFF 4.1). IGNORE_LINE_OF_SIGHT: the '
          'engine\'s check from the wearer is skipped; the jump\'s sight is checked from the enemy hit (STG-R n5). '
          'The Avatar\'s own Corrupted Blood is the build\'s spell; nothing shared.',
    raw_overrides=kit.payout_raw('Infects the enemy for {pot1} Nature damage every $t1 sec for $d.',
                                 'Corrupted Blood: {pot1} Nature damage every $t1 sec.',
                                 attributes_ex2=kit.ATTR2_IGNORE_LINE_OF_SIGHT,
                                 SpellVisualID_1=_SV_CORRUPTED_BLOOD),
)

vial_of_corrupted_blood_223110 = kit.equip_aura(
    223110, 'Vial of Corrupted Blood', School.NATURE,
    [_proc_trigger(corrupted_blood_223111.id),
     Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, implicit_target_a=kit.TARGET_UNIT_CASTER,
            radius_yards=_JUMP_RADIUS)],
    'Your attacks and damaging spells have a chance to infect the target with Corrupted Blood, dealing '
    + pot_text(corrupted_blood_223111) + ' Nature damage every $223111t1 sec for $223111d. It also jumps to one '
    'other enemy in combat within $a2 yd.',
    _ICON_CORRUPTED_BLOOD,
    'Sunken Temple list, Vial of Corrupted Blood (Avatar of Hakkar, new trinket, no primary, Crit, Proc Chance), the '
    'Equip (G9 A: "your attacks and damaging spells"; the doc says only "proc"): a passive aura. Effect 1 '
    'PROC_TRIGGER_SPELL casts 223111 on the enemy hit. Effect 2 a DUMMY whose radius (5 yd) is the jump\'s (read by '
    'the script, shown as $a2). spell_proc: landed harmful magic and none class spells and melee and ranged swings and '
    'abilities (0x11154: Auto Shot, Shoot and Throw included; no periodic tick), damage type, hit phase (U12 A: a '
    'damage over time\'s application with no initial hit rolls nothing), normal or critical, 25%, 10 s internal '
    'cooldown (an infection every 13.1 s at 1.3 landed attacks a second against its 10 s, up about 76%; every 16 s at '
    '0.67 damaging casts a second). spell_sunk_item_vial_of_corrupted_blood: the wearer\'s own hit (never an item\'s '
    'spell), the enemy hit alive, attackable, in combat, not under a crowd control damage breaks and never player '
    'side; one roll per cast (an Arcane Explosion, a Multi-Shot or a cleave rolls for its first such enemy; '
    'Blizzard\'s ticks are triggered casts and roll nothing). After the infection the script lands the same tier\'s '
    '223111 on one other enemy within 5 yd of the enemy hit: the nearest one a payout may reach (in combat, no '
    'breakable crowd control, never player side) that the enemy hit can see; none, no jump. Sized for 2 targets '
    '(about 11 a second on each). Item auras get no Proc Chance. scale="budget": the copy carries its own infection '
    'and proc row; the radius stays.',
    proc_type_mask=_ATTACKS_AND_DAMAGING_SPELLS, proc_chance=int(_VIAL_CHANCE),
)
_hit_proc(vial_of_corrupted_blood_223110, _ATTACKS_AND_DAMAGING_SPELLS, _VIAL_CHANCE, _VIAL_ICD_MS)
scripted_by(vial_of_corrupted_blood_223110, 'spell_sunk_item_vial_of_corrupted_blood')

# =====================================================================================================================
# Shade of Eranikus

# --- Dragon's Call 10847 (one-hand sword, Strength, Equip) -----------------------------------------------------------

emerald_breath_look_223115 = spell(
    id=223115, name='Emerald Breath', school=School.NATURE, attributes=_ATTR0_DO_NOT_LOG, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=kit.TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_ACID_SPIT,
    notes='Sunken Temple list, Dragon\'s Call: the breath\'s look, cast by the whelp (301385) at the target each tick '
          '(spell_sunk_item_dragons_call_whelp, through SunkenTempleItemsEngine::StrikeWithHelper). A DUMMY on the '
          'target (TARGET_UNIT_TARGET_ANY: the whelp is friendly to all, so no hostile target check), nothing else: '
          'the damage is the wearer\'s 223114. One spell for every tier (no text names it, so no tier copies it). '
          'Look: stock Acid Spit 9591 (SV 854, a green missile, Speed 24, icon 636): the stock Emerald Dragon Whelp '
          '8776\'s own attack (its SmartAI casts 9591); not the build\'s Acid Spit (Weaver, Acid Breath 12884\'s SV '
          '2619). SUPPRESS_CASTER_PROCS.',
    raw_overrides=kit.raw(SpellVisualID_1=_SV_ACID_SPIT, Speed=_ACID_SPIT_SPEED,
                          AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)

emerald_breath_223114 = spell(
    id=223114, name='Emerald Breath', school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=_BREATH_POTENCY, potency_kind='direct',
                    rebase_exempt=True,  # a flat amount per item level (G12 A)
                    time_basis_ms=kit.PAYOUT_MS, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY,
                    copy_floor={'normal': _BREATH_FLOOR})],
    spell_icon_id=_ICON_ACID_SPIT,
    notes='Sunken Temple list, Dragon\'s Call: a breath, cast by the wearer (triggered, from the whelp\'s clock '
          '223113) '
          'at the wearer\'s current target each tick. Nature, base potency 30 only (rebase exempt, T 1.5 s: about 80 '
          'at level 60 on the Heroic tier; G12 A); the tier copies scale it; Normal floor 23.4 (G4 A: 52.5 at level '
          '52, the stock whelp\'s spits; it binds today, docstring). Speed 24 (the look\'s), so the hit lands with the '
          'whelp\'s spit; no look of its own (the whelp shows it), so nothing plays from the wearer. The payout is the '
          'wearer\'s spell (never the whelp\'s swing: the whelp deals nothing). DefenseType MAGIC, ALWAYS_HIT, '
          'NO_REFLECTION, SUPPRESS_CASTER_PROCS (a breath never calls another whelp).',
    raw_overrides=kit.payout_raw('Breathes on the enemy for {pot1} Nature damage.', Speed=_ACID_SPIT_SPEED),
)

dragons_call_whelp_223113 = spell(
    id=223113, name="Dragon's Call", school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_WHELP_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DUMMY, amplitude=_WHELP_TICK_MS,
                    implicit_target_a=kit.TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_DRAGONS_CALL,
    notes='Sunken Temple list, Dragon\'s Call: the whelp\'s clock on the wearer, cast by the wearer on itself from '
          'spell_sunk_item_dragons_call when the sword procs. 10 s (the HANDOFF: "every 2 sec for 10 sec"), a '
          'PERIODIC_DUMMY every 2 s (5 breaths; a dummy: no haste on the ticks). spell_sunk_item_dragons_call_whelp '
          'holds the whelp (301385, a look, a timed summon beside the wearer that follows it); each tick, if the '
          'wearer is still on the map and instance it was called on and the whelp is there, the wearer\'s current '
          'target is found again (its selection, else the unit it attacks) and, if a payout may reach it (alive, in '
          'combat, no breakable crowd control, never player side) and the whelp can see it, the whelp spits its look '
          '(223115) and the wearer casts the tier\'s 223114 at it; else the tick breathes nothing. One whelp per '
          'wearer: a new call refreshes this aura and the old whelp fades (every whelp the wearer summoned is '
          'dismissed first). A visible buff (positive, no dispel type) that shows the whelp\'s time. The aura ends at '
          'the wearer\'s death or on its own; after a teleport the tick finds the whelp gone (map and instance '
          'check) and strikes nothing; the whelp fades on its own timer. The tier copies run the same script '
          '(TierSpell gives the copy\'s breath). SUPPRESS_CASTER_PROCS.',
    raw_overrides=kit.raw('An Emerald Dragon Whelp breathes on your target.',
                          'An Emerald Dragon Whelp breathes on your target every $t1 sec.', spell_level=1,
                          AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
scripted_by(dragons_call_whelp_223113, 'spell_sunk_item_dragons_call_whelp')

dragons_call_223112 = kit.equip_aura(
    223112, "Dragon's Call", School.NATURE, [_proc_trigger(dragons_call_whelp_223113.id)],
    'Your melee hits have a chance to call an Emerald Dragon Whelp that breathes on your target for '
    + pot_text(emerald_breath_223114) + ' Nature damage every $223113t1 sec for $223113d.',
    _ICON_DRAGONS_CALL,
    'Sunken Temple list, Dragon\'s Call 10847 (the Shade of Eranikus, one-hand sword, Strength), the new Equip (G11 A: '
    'the stock Chance on hit 13049 rebuilt; G13 A: a look-only whelp that breathes): a passive PROC_TRIGGER_SPELL aura '
    'naming the whelp\'s clock 223113. spell_proc: landed melee swings and melee abilities (0x14; ranged excluded), '
    'damage type, hit phase, normal or critical, 20%, 20 s internal cooldown (longer than the whelp\'s 10 s; a flat '
    'chance, not the stock 0.8 procs a minute and 60 s category cooldown: one whelp every 23.8 s at 1.3 landed melee '
    'hits a second, 5 breaths of about 80, about 17 damage a second). spell_sunk_item_dragons_call: the wearer\'s own '
    'hit (never an item\'s spell), the enemy hit alive, attackable, in combat, not under a crowd control damage breaks '
    'and never player side; one roll per cast. On the proc the script prevents the default cast, casts the tier\'s '
    '223113 on the wearer itself and calls the whelp (one per wearer). Item auras get no Proc Chance. The stock 13049 '
    'and its whelp 8776 are not touched: the item simply drops its slot. scale="budget": the copy carries its own '
    'clock, breath and proc row.',
    proc_type_mask=kit.MELEE_HITS, proc_chance=int(_CALL_CHANCE),
)
_hit_proc(dragons_call_223112, kit.MELEE_HITS, _CALL_CHANCE, _CALL_ICD_MS)
scripted_by(dragons_call_223112, 'spell_sunk_item_dragons_call')

# --- Shed Scale of the Dreamer (new trinket, Dodge, Versatility, Use; tank) ------------------------------------------

shed_scale_of_the_dreamer_223116 = spell(
    id=223116, name='Shed Scale of the Dreamer', school=School.NATURE, cast_time_ms=0, cooldown_ms=_SCALE_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_SCALE_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.SCHOOL_ABSORB, misc_value=_SCHOOL_MASK_ALL,
                    rebase_exempt=True,  # a flat amount per item level (G10 A, G12 A; Saved by the Bell's shape)
                    base_potency=_SCALE_POTENCY, potency_kind='absorb', implicit_target_a=kit.TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_INFRA_GREEN_SHIELD,
    notes='Sunken Temple list, Shed Scale of the Dreamer (the Shade of Eranikus, new trinket, no primary, Dodge, '
          'Versatility; tank), the Use (G10 A): 2 min cooldown, off the GCD (StartRecoveryCategory 0; Cooldown Haste '
          'never touches an item\'s cooldown). 10 s on the wearer: SCHOOL_ABSORB every school, base potency 160 (an '
          'absorb, no spell power, rebase exempt: about 1,695 at level 60 on the Heroic tier; the tier copies scale '
          'it; the Ringside Bell\'s Saved by the Bell shape). About 14 a second over the 2 min, the tank line. A plain '
          'absorb: it stacks with other shields and soaks in the engine\'s absorb order. No dispel type (an enemy '
          'cannot purge it). A positive self Use with an APPLY_AURA effect (SCHOOL_ABSORB reads positive in '
          'SpellInfo::_IsPositiveEffect): the bots\' "use trinket" presses it on boss and hard pulls. scale="budget": '
          'each tier its own Use, cooldown and absorb (G23 A). No script. SUPPRESS_CASTER_PROCS. Look: stock '
          'Infra-Green Shield 59288 (SV 12658, icon 2025), a green shield; not the build\'s.',
    raw_overrides=kit.use_raw('Sheds a scale of the Dreamer that absorbs {pot1} damage for $d.',
                              'Absorbs {pot1} damage.', spell_level=1, SpellVisualID_1=_SV_INFRA_GREEN_SHIELD),
)
