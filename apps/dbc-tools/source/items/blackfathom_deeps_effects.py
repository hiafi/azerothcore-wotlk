"""
The Blackfathom Deeps list item effects (the Blackfathom Deeps gear stage, BFDG-FX; HANDOFF section 4.1; designer text:
docs/dungeons/blackfathom-deeps-rework.md ## Loot, ruling 58): the four new trinkets' effects (Geyser Stone, Puffer
Bladder, Twilight Dreamstone, Fang of Aku'mai) and the three stock weapon procs rebuilt on potency (Darkwater Talwar's
Shadow Bolt, Bite of Serra'kis's Poison, Strike of the Hydra's Corrosive Poison; G5 A). The items that carry them are
the two LIST files (blackfathom_deeps_shallows.py: Geyser Stone, Darkwater Talwar, Puffer Bladder;
blackfathom_deeps_depths.py: Twilight Dreamstone, Bite of Serra'kis, Strike of the Hydra, Fang of Aku'mai); the hard
mode effects are blackfathom_deeps_hard_mode_effects.py. No stock effect spell survives on a list item (HANDOFF 1.5):
Darkwater Talwar's Shadow Bolt 16408, Bite of Serra'kis's Poison 8313 and Strike of the Hydra's Corrosive Poison 13526
(also on Hookfang Shanker 11635) are simply dropped from their slots, never edited here.

Every effect is `scale="budget"` on the `vanilla_dungeon` ladder: the declared numbers are the Heroic tier's (66 Epic,
the ladder's effect reference); the Normal tier (each item's own level, 25-31 Rare) and the three empowered tiers
(76 / 86 / 96 Epic) carry copies (lib/item_spell_copies.py). Damage is a flat number per item level (G7 A, the
2026-12-10 trinket rule and "a proc that strikes again is a flat potency": base potency only, rebase exempt, no spell
power or attack power coefficient), the Geyser's heal grows with spell power (spell power potency, the healer trinket
pass), Lucid's Crit rating on the secondary curve's ratio (G10 A). A script casts its tier's copy
(ItemSpellCopies::Resolve). The scripts are modules/mod-dungeon-bosses src/BlackfathomDeeps/blackfathom_deeps_items.cpp
(ids mirrored in BlackfathomDeepsItemsLogic.h; the shared rules in BlackfathomDeepsItemsCommon.h). No creature: the
pufferfish is the throw's missile (301370 stays spare).

Ids: the `blackfathom_deeps_items` reservation (source/ids.yaml), list effect slice 218760-218799; this file
218760-218772, 218773-218799 spare.

  218760  Geyser Stone             Equip: PROC_TRIGGER_SPELL -> 218761. Landed helpful spells (positive magic and none
                                   class; heal or no-heal type: a heal, a buff, a heal over time's application; no
                                   periodic tick), hit phase, 25%, 10 sec internal cooldown (G4 A).
                                   spell_bfd_item_geyser_stone: the wearer's own spell (not an item's), not a self-only
                                   spell, on a living friendly unit (the wearer included); one roll per cast.
  218761  Geyser                   the burst at the target's spot: a heal, spell power potency 8 (heal, T 1.5 sec), on
                                   up to 5 allies within 8 yd (MaxTargets 5). spell_bfd_item_geyser: the wearer or
                                   players of its group or raid, alive, never hostile or charmed; the 5 most injured.
  218762  Darkwater Talwar         Equip: PROC_TRIGGER_SPELL -> 218763 (G5 A). Landed melee swings and melee abilities,
                                   15%, 10 sec internal cooldown. spell_bfd_item_darkwater_talwar: one roll per cast,
                                   the enemy hit by the payout rule.
  218763  Shadow Bolt              Shadow, base potency 95 only (rebase exempt, T 1.5 sec), a bolt (speed 20).
  218764  Throw Pufferfish         Puffer Bladder's Use (2 min, off the GCD, G8 A): an enemy-targeted DUMMY, 30 yd, the
                                   pufferfish thrown as the missile (speed 20); amount 2 = the fuse (sec).
                                   spell_bfd_item_puffer_bladder: refuses a target a payout may not reach; where the
                                   fish lands, 2 sec later (the wearer's event queue), the wearer casts the tier's
                                   218765 at that spot.
  218765  Pufferfish Burst         Nature, base potency 330 only (rebase exempt, T 1.5 sec), up to 5 enemies within
                                   8 yd of the spot (MaxTargets 5). spell_bfd_item_pufferfish_burst: enemies a payout
                                   may reach that the spot can see (IGNORE_LINE_OF_SIGHT on the spell).
  218766  Lucid                    Twilight Dreamstone's Use (2 min, off the GCD, G10 A): 15 sec on the wearer, Crit
                                   rating +100 (MOD_RATING). Pure data.
  218767  Bite of Serra'kis        Equip: PROC_TRIGGER_SPELL -> 218768 (G5 A). Landed melee swings and melee abilities,
                                   20%, 15 sec internal cooldown. spell_bfd_item_bite_of_serrakis.
  218768  Poison                   Nature, base potency 10 a tick only (rebase exempt), a tick every 2 sec for 20 sec,
                                   dispel type Poison; a new one refreshes it.
  218769  Strike of the Hydra      Equip: PROC_TRIGGER_SPELL -> 218770 (G5 A). Landed melee swings and melee abilities,
                                   20%, 20 sec internal cooldown. spell_bfd_item_strike_of_the_hydra.
  218770  Corrosive Poison         Nature, base potency 17 a tick only (rebase exempt), a tick every 3 sec for 30 sec,
                                   dispel type Poison; a new one refreshes it. No armor reduction (G6 A).
  218771  Fang of Aku'mai          Equip: PROC_TRIGGER_SPELL -> 218772 (G9 A). Landed melee swings and melee abilities,
                                   30%, 2 sec internal cooldown. spell_bfd_item_fang_of_akumai.
  218772  Corrode                  Nature, base potency 6 a tick a stack only (rebase exempt), a tick every 2 sec for
                                   6 sec, up to 3 stacks (CumulativeAura 3: each proc adds one and refreshes), dispel
                                   type Poison.

The four melee procs share one script class (spell_bfd_item_melee_proc in the C++, registered under each item's
name): one roll per cast, the wearer's own hit, the enemy hit by the payout rule. The data rolls the chance and the
internal cooldown and triggers the tier's payout.

**Why flat chances, not procs per minute** (G5 A): docs/Systems.md section 5 makes every new proc a flat percent with
an internal cooldown; the stock procs per minute (16408 PPM 1, 8313 PPM 2.2, 13526 PPM 1) go with their spells. The
internal cooldowns are the throttle against haste and cleaves.

**Sizing** (proposals, STAGE-BFDG-FX report; the wailing_caverns_effects.py "Sizing" method at the Heroic tier, the
dps_trinket_kit.py flat damage numbers): the 0.7 effect discount removes 0.3 x the item's stat points, at 0.1% of a
2,000 output a point: about 22 a second on a trinket and about 17 on a one-hand weapon (the Wailing Caverns numbers on
the same ladder), about 30 on a two-hander (its slot multiplier 1.0 against 0.5625). A rebase exempt base potency point
is about 2.68 a direct hit at level 60 (T 1.5 sec) and about 1.785 a periodic tick per second of tick interval.
Attempts: 1.3 landed melee hits a second (one-hand, trinket), 1.0 for a two-hander's slower swings, 0.65 landed
helpful spells a second (the healer trinket pass).
- Geyser Stone: one geyser every 10 + 1 / (0.25 x 0.65) = 16.2 sec, about 164 an ally at 600 spell power (potency 8),
  sized for 3 allies (the AoE trinket rule): about 30 healing a second before overhealing (Naralex's Dreamcatcher's
  number on the same slot and ladder); 5 allies about 51.
- Darkwater Talwar: one bolt every 10 + 1 / (0.15 x 1.3) = 15.1 sec, about 254 (potency 95): about 17 a second.
- Puffer Bladder: about 883 an enemy (potency 330, the Ramstein's 333 rounded) sized for 3: about 2,650 a Use, about
  22 a second over 2 min; 5 enemies about 4,415, one about 883.
- Twilight Dreamstone: 100 Crit rating for 15 sec every 2 min, 12.5 on average (Thunder Lizard's Horn's Haste).
- Bite of Serra'kis: a proc every 15 + 1 / (0.2 x 1.3) = 18.8 sec against a 20 sec poison, up about 95% of the time;
  36 a tick every 2 sec (potency 10): about 17 a second.
- Strike of the Hydra: a proc every 20 + 1 / (0.2 x 1.0) = 25 sec against a 30 sec poison, up about 97%; 91 a tick
  every 3 sec (potency 17): about 30 a second.
- Fang of Aku'mai: a proc every 2 + 1 / (0.3 x 1.3) = 4.6 sec against a 6 sec Corrode: about 2.1 stacks on average (a
  simulation of the proc timing, STAGE-BFDG-FX report), 21 a tick a stack every 2 sec (potency 6): about 22 a second.

**Leveling caveat** (HANDOFF 4 and 8.1): a Normal copy scales by the tier ratio, budget(own level) / budget(66): 0.2077
at 25 and 26 (Geyser Stone, Darkwater Talwar), 0.225 at 28 (Puffer Bladder, Bite of Serra'kis), 0.2192 on the secondary
curve at 29 (Twilight Dreamstone: 22 Crit rating), 0.2596 at 31 (Strike of the Hydra, Fang of Aku'mai). Small on
purpose (the same budget share at a level 20-30 player's numbers), and thin: at the levels that wear them the Talwar's
bolt is about 10-13 (the stock 16408 deals 25), the Bite's tick about 1-2 (stock 4), the Hydra's about 5-8 (stock 7),
a Corrode stack about 1-2, the Puffer's burst about 40-56 an enemy, a geyser about 3-6 an ally (STAGE-BFDG-FX report,
Q-FX1; lib/test_blackfathom_deeps_effects.py pins them).

**Normal floors** (review M2, ruled B by the user 2026-12-11; STAGE-BFDG-F2 report): four Normal copies keep at least
a designer potency (`Effect(copy_floor={'normal': p})`: max(declared x ratio, floor), still potency, shown on the
tooltip), set so the item's required level reads the stock value or more: the Talwar's bolt base potency 50 (about 25
at level 21, the stock 16408's 25), the Bite's tick 7 (about 5 at 23, stock 4), the Hydra's tick 5 (about 7 at 26,
stock 7), the geyser spell power potency 6 (about 15 an ally at level 20 and 60 spell power). The Heroic and the
Empowered tiers are unchanged; the Puffer, Lucid and the Fang keep the plain ratio.

Rules (HANDOFF section 4): damage reaches enemies already in combat only, never one under a crowd control damage
breaks, never a player side unit; the heal reaches the wearer's group or raid members only; a cast rolls once (the
scripts' CastStamp, filters first, then the roll); every payout carries SUPPRESS_CASTER_PROCS (none feeds a proc);
item auras get no Proc Chance; the wearer's own spells only, never an item's. None of the looks were checked in game;
none is the build's (Ghamoo-ra's geyser and spout, Aku'mai's Corrosion tint SV 835 and pools).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import pot_text, procs_on, scripted_by, spell

from source.items import dps_trinket_kit as kit

# Implicit targets (SharedDefines.h Targets) the kit does not name
_TARGET_UNIT_DEST_AREA_ENEMY = 16
_TARGET_UNIT_DEST_AREA_ALLY = 31
_TARGET_DEST_TARGET_ANY = 63
_TARGET_DEST_DEST = 87

_DMG_CLASS_MAGIC = 1

# spell_proc (SpellMgr.h) the kit does not name
_PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS = 0x00000400
_PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS = 0x00004000
_PROC_SPELL_TYPE_HEAL = 0x2
# Landed helpful spells (positive magic and none class, no periodic tick; 0x4400, Naralex's Dreamcatcher's and the
# healer trinkets' mask): "your helpful spells" (Systems.md section 5, G4 A).
_HELPFUL_SPELLS = _PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS | _PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS
# A heal lands with a heal; a buff or a heal over time's application lands with none (PROC_SPELL_TYPE_NO_DMG_HEAL).
_HELPFUL_TYPES = _PROC_SPELL_TYPE_HEAL | kit.PROC_SPELL_TYPE_NO_DMG_HEAL

# Stock looks and icons, read from the client Spell.dbc by spell 2026-12-11 (none checked in game yet).
_SV_GEYSER = 7680               # Geyser 10987 (a water burst; Azshara's water elementals, not this dungeon's)
_ICON_GEYSER = 187              # Geyser 10987
_ICON_HEALING_WAVE = 94         # the Water Spout icon: a water splash
_SV_SHADOW_BOLT = 64            # Shadow Bolt 16408 (the stock Darkwater Talwar proc's look, HANDOFF 4.1)
_ICON_SHADOW_BOLT = 213         # Shadow Bolt 16408
_SHADOW_BOLT_SPEED = 20.0       # 16408's missile speed
_SV_REEF_FISH = 9952            # Tasty Reef Fish 44454: a thrown fish
_ICON_REEF_FISH = 2533          # Tasty Reef Fish 44454
_PUFFER_SPEED = 20.0            # the throw's flight (30 yd: 1.5 sec)
_SV_TOXIC_POLLEN = 5100         # Toxic Pollen 34758: an instant poison burst around a spot
_ICON_TOXIC_POLLEN = 1929       # Toxic Pollen 34758
_SV_FOCUS = 4381                # Focus 18803: a stock rating buff's look
_ICON_DREAM_VISION = 331        # Dream Vision 11403: the Emerald Dream
_SV_POISON = 19                 # Poison 8313 (the stock Bite of Serra'kis proc's look)
_ICON_POISON = 68               # Poison 8313 / Corrosive Poison 13526
_SV_TOXIC_SALIVA = 598          # Toxic Saliva 7125: a poison tint. Not 13526's SV 835: the build's Corrosion tint
_SV_CORRODE_ARMOR = 843         # Corrode Armor 34643: an acid splash
_ICON_ACID = 636                # Corrosive Acid 8245 / Acid Spit 9591

_ITEM_USE_COOLDOWN_MS = kit.ITEM_USE_COOLDOWN_MS     # 2 min (the doc)
_AOE_MAX_TARGETS = 5                                  # the AoE trinket cap, sized for 3 (the Ramstein's ruling)

# Geyser Stone (G4 A)
_GEYSER_CHANCE, _GEYSER_ICD_MS = 25.0, 10000         # Naralex's Dreamcatcher's
_GEYSER_RADIUS = 8.0                                  # the doc: "allies within 8 yd"
_GEYSER_POTENCY = 8.0                                 # heal, T 1.5 sec: about 164 at 600 spell power
_GEYSER_NORMAL_FLOOR = 6.0                            # M2 B: about 15 an ally at level 20 and 60 spell power
# Darkwater Talwar (G5 A, G7 A)
_TALWAR_CHANCE, _TALWAR_ICD_MS = 15.0, 10000
_TALWAR_POTENCY = 95.0                                # direct, flat: about 254 at level 60
_TALWAR_NORMAL_FLOOR = 50.0                           # M2 B: about 25 at level 21 (the stock 16408's 25)
# Puffer Bladder (G8 A)
_PUFFER_RANGE = 30.0
_PUFFER_FUSE_SEC = 2                                  # the doc: "bursts after 2 sec"
_PUFFER_RADIUS = 8.0                                  # the doc: "within 8 yd"
_PUFFER_POTENCY = 330.0                               # direct, flat: about 883 an enemy
# Twilight Dreamstone (G10 A)
_LUCID_MS = 15000                                     # the doc: "for 15 sec"
_LUCID_CRIT_RATING = 100                              # the Thunder Lizard's Horn's 100 Haste rating
# Bite of Serra'kis (G5 A, the stock 8313's shape)
_BITE_CHANCE, _BITE_ICD_MS = 20.0, 15000
_BITE_MS, _BITE_TICK_MS = 20000, 2000
_BITE_POTENCY = 10.0                                  # a tick, flat: about 36
_BITE_NORMAL_FLOOR = 7.0                              # M2 B: about 5 a tick at level 23 (the stock 8313's 4)
# Strike of the Hydra (G5 A, G6 A, the stock 13526's shape without its armor reduction)
_HYDRA_CHANCE, _HYDRA_ICD_MS = 20.0, 20000
_HYDRA_MS, _HYDRA_TICK_MS = 30000, 3000
_HYDRA_POTENCY = 17.0                                 # a tick, flat: about 91
_HYDRA_NORMAL_FLOOR = 5.0                             # M2 B: about 7 a tick at level 26 (the stock 13526's 7)
# Fang of Aku'mai (G9 A)
_FANG_CHANCE, _FANG_ICD_MS = 30.0, 2000
_CORRODE_MS, _CORRODE_TICK_MS = 6000, 2000            # the doc: "over 6 sec"
_CORRODE_STACKS = 3                                   # the doc: "stacking 3 times"
_CORRODE_POTENCY = 6.0                                # a tick a stack, flat: about 21


def _proc_trigger(trigger_spell: int) -> Effect:
    """A PROC_TRIGGER_SPELL aura on the wearer: the engine casts `trigger_spell` (the tier's copy) at the proc's
    target."""
    return Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=trigger_spell,
                  implicit_target_a=kit.TARGET_UNIT_CASTER)


def _melee_proc(equip, chance: float, cooldown_ms: int) -> None:
    """The melee proc row every weapon and the Fang share: landed melee swings and melee abilities (0x14, either hand;
    ranged excluded), damage type, hit phase, normal or critical, a flat chance, an internal cooldown."""
    procs_on(equip, proc_flags=kit.MELEE_HITS, spell_type_mask=kit.PROC_SPELL_TYPE_DAMAGE,
             spell_phase_mask=kit.PROC_SPELL_PHASE_HIT, hit_mask=kit.PROC_HIT_NORMAL_OR_CRITICAL, chance=chance,
             cooldown_ms=cooldown_ms)


def _poison(spell_id: int, name: str, potency: float, duration_ms: int, tick_ms: int, sv: int, icon: int,
            notes: str, *, stacks: int = 0, desc: str = '', aura_desc: str = '',
            normal_floor: float | None = None) -> object:
    """A Nature damage over time on the enemy hit: base potency a tick only (rebase exempt), dispel type Poison.
    `normal_floor`: the Normal tier copy's base potency floor (M2 B)."""
    more = {'CumulativeAura': stacks} if stacks else {}
    return spell(
        id=spell_id, name=name, school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_potency=potency,
                        potency_kind='periodic', rebase_exempt=True,  # a flat amount per item level (G7 A)
                        amplitude=tick_ms, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY,
                        copy_floor={'normal': normal_floor} if normal_floor else None)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit.payout_raw(desc or 'Deals {pot1} Nature damage every $t1 sec for $d.',
                                     aura_desc or 'Poisoned: {pot1} Nature damage every $t1 sec.',
                                     DispelType=kit.DISPEL_POISON, SpellVisualID_1=sv, **more),
    )


# =====================================================================================================================
# Ghamoo-ra

# --- Geyser Stone (new trinket, Intellect, Equip) --------------------------------------------------------------------

geyser_218761 = spell(
    id=218761, name='Geyser', school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL, sp_potency=_GEYSER_POTENCY, potency_kind='heal',
                    time_basis_ms=kit.PAYOUT_MS, implicit_target_a=_TARGET_DEST_TARGET_ANY,
                    implicit_target_b=_TARGET_UNIT_DEST_AREA_ALLY, radius_yards=_GEYSER_RADIUS,
                    copy_floor={'normal': _GEYSER_NORMAL_FLOOR})],
    spell_icon_id=_ICON_GEYSER,
    notes='Blackfathom Deeps list, Geyser Stone: the geyser, cast by the wearer (triggered by 218760) at the unit its '
          'helpful spell landed on (TARGET_DEST_TARGET_ANY: the spot is that unit\'s position) and healing allies '
          'within 8 yd of it (TARGET_UNIT_DEST_AREA_ALLY, MaxTargets 5). Spell power potency 8 (heal, T 1.5 s: about '
          '164 at 66 and 600 spell power; sized for 3 allies, about 30 healing a second). spell_bfd_item_geyser keeps '
          'the wearer and the players of its group or raid only (alive, never hostile, never charmed: no pet, no '
          'stranger), then the 5 most injured (the engine keeps them all: MaxTargets trims after the filter). '
          'DefenseType MAGIC (a DmgClass NONE heal gets no spell power). Direct, so the healer trinket REVIEW\'s '
          'snapshot finding does not apply. SUPPRESS_CASTER_PROCS. Look: stock Geyser 10987 (SV 7680, icon 187), not '
          'the build\'s Ghamoo-ra geyser.',
    raw_overrides=kit.raw(f'Heals up to {_AOE_MAX_TARGETS} allies within $a1 yd for {{pot1}}.', spell_level=1,
                          DefenseType=_DMG_CLASS_MAGIC, SpellVisualID_1=_SV_GEYSER, MaxTargets=_AOE_MAX_TARGETS,
                          AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
scripted_by(geyser_218761, 'spell_bfd_item_geyser')

geyser_stone_218760 = kit.equip_aura(
    218760, 'Geyser Stone', School.NATURE, [_proc_trigger(geyser_218761.id)],
    'Your helpful spells have a chance to burst a geyser under the target, healing up to '
    f'{_AOE_MAX_TARGETS} allies within $218761a1 yd for ' + pot_text(geyser_218761) + '.',
    _ICON_HEALING_WAVE,
    'Blackfathom Deeps list, Geyser Stone (Ghamoo-ra, new trinket, Intellect), the Equip (G4 A: "your helpful '
    'spells", Systems.md section 5; the list says "your heals"): a passive PROC_TRIGGER_SPELL aura that casts 218761 '
    'at the unit the spell landed on. spell_proc: landed positive magic and none class spells (0x4400; periodic ticks '
    'are not in the flags, so a heal over time\'s ticks roll nothing), heal or no-heal type (a buff or a heal over '
    'time\'s application lands with no heal), hit phase, normal or critical, 25%, 10 s internal cooldown (Naralex\'s '
    'Dreamcatcher\'s: one geyser every 16.2 s at 0.65 helpful spells a second). spell_bfd_item_geyser_stone: the '
    'wearer\'s own spell (not an item\'s), not a self-only spell (seals, forms, mounts, tracking), on a living '
    'friendly unit (the wearer included); then one roll per cast (a Chain Heal or a Prayer of Healing rolls for its '
    'first such target). Item auras get no Proc Chance. scale="budget": the copy carries its own geyser and proc row.',
    proc_type_mask=_HELPFUL_SPELLS, proc_chance=int(_GEYSER_CHANCE),
)
procs_on(geyser_stone_218760, proc_flags=_HELPFUL_SPELLS, spell_type_mask=_HELPFUL_TYPES,
         spell_phase_mask=kit.PROC_SPELL_PHASE_HIT, hit_mask=kit.PROC_HIT_NORMAL_OR_CRITICAL, chance=_GEYSER_CHANCE,
         cooldown_ms=_GEYSER_ICD_MS)
scripted_by(geyser_stone_218760, 'spell_bfd_item_geyser_stone')

# =====================================================================================================================
# Lady Sarevess

# --- Darkwater Talwar 11121 (one-hand sword, Strength, Equip) --------------------------------------------------------

shadow_bolt_218763 = spell(
    id=218763, name='Shadow Bolt', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=_TALWAR_POTENCY, potency_kind='direct',
                    rebase_exempt=True,  # a flat amount per item level (G7 A)
                    time_basis_ms=kit.PAYOUT_MS, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY,
                    copy_floor={'normal': _TALWAR_NORMAL_FLOOR})],
    spell_icon_id=_ICON_SHADOW_BOLT,
    notes='Blackfathom Deeps list, Darkwater Talwar 11121: the bolt (G5 A: the stock 16408 rebuilt on potency in the '
          'same shape), cast by the wearer (triggered by 218762) on the enemy hit. Shadow, base potency 95 only '
          '(rebase exempt, T 1.5 s: about 254 at level 60 on the Heroic tier; G7 A, B would be attack power potency); '
          'the tier copies scale it. A bolt (Speed 20, 16408\'s). DefenseType MAGIC (16408\'s: spell crit, Shadow '
          'resistance, no armor), ALWAYS_HIT, NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: stock Shadow Bolt 16408 '
          '(SV 64, icon 213). The stock 16408 is not touched.',
    raw_overrides=kit.payout_raw('Hurls a Shadow Bolt at the enemy for {pot1} Shadow damage.',
                                 SpellVisualID_1=_SV_SHADOW_BOLT, Speed=_SHADOW_BOLT_SPEED),
)

darkwater_talwar_218762 = kit.equip_aura(
    218762, 'Darkwater Talwar', School.SHADOW, [_proc_trigger(shadow_bolt_218763.id)],
    'Your melee hits have a chance to hurl a Shadow Bolt at the target, dealing ' + pot_text(shadow_bolt_218763)
    + ' Shadow damage.',
    _ICON_SHADOW_BOLT,
    'Blackfathom Deeps list, Darkwater Talwar 11121 (Lady Sarevess, one-hand sword, Strength), the new Equip (G5 A: '
    'the stock Chance on hit 16408 rebuilt): a passive PROC_TRIGGER_SPELL aura that casts 218763 on the enemy hit. '
    'spell_proc: landed melee swings and melee abilities (0x14, either hand; ranged excluded), damage type, hit phase, '
    'normal or critical, 15%, 10 s internal cooldown (a flat chance, not the stock 1 proc a minute: module docstring; '
    'one bolt every 15.1 s at 1.3 landed melee hits a second, about 17 damage a second). spell_bfd_item_darkwater_'
    'talwar (the shared melee proc script): the wearer\'s own hit (not an item\'s spell), the enemy hit alive, '
    'attackable, in combat, not under a crowd control damage breaks and never player side; one roll per cast (a '
    'cleave rolls for its first such enemy). Item auras get no Proc Chance. The stock 16408 is not touched: the item '
    'simply drops its slot. scale="budget": the copy carries its own bolt and proc row.',
    proc_type_mask=kit.MELEE_HITS, proc_chance=int(_TALWAR_CHANCE),
)
_melee_proc(darkwater_talwar_218762, _TALWAR_CHANCE, _TALWAR_ICD_MS)
scripted_by(darkwater_talwar_218762, 'spell_bfd_item_darkwater_talwar')

# =====================================================================================================================
# Gelihast

# --- Puffer Bladder (new trinket, Agility, Use) ----------------------------------------------------------------------

pufferfish_burst_218765 = spell(
    id=218765, name='Pufferfish Burst', school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=_PUFFER_POTENCY, potency_kind='direct',
                    rebase_exempt=True,  # a flat amount per item level (G7 A)
                    time_basis_ms=kit.PAYOUT_MS, implicit_target_a=_TARGET_DEST_DEST,
                    implicit_target_b=_TARGET_UNIT_DEST_AREA_ENEMY, radius_yards=_PUFFER_RADIUS)],
    spell_icon_id=_ICON_TOXIC_POLLEN,
    notes='Blackfathom Deeps list, Puffer Bladder: the burst, cast by the wearer (triggered) at the spot where the '
          'pufferfish landed (TARGET_DEST_DEST) from spell_bfd_item_puffer_bladder 2 s after it landed, on up to 5 '
          'enemies within 8 yd of the spot (TARGET_UNIT_DEST_AREA_ENEMY, MaxTargets 5; G8 A). Nature, base potency '
          '330 only (rebase exempt, T 1.5 s: about 883 an enemy at level 60 on the Heroic tier; sized for 3, about '
          '2,650 a Use, the Ramstein\'s ruling); the tier copies scale it. spell_bfd_item_pufferfish_burst keeps '
          'enemies alive, attackable, in combat, not under a crowd control damage breaks, never player side, in sight '
          'of the spot (IGNORE_LINE_OF_SIGHT: the wearer may not see the spot; Stockade m1); the engine then keeps 5 '
          'at random. 100 yd (a triggered cast still checks range). DefenseType MAGIC, ALWAYS_HIT, NO_REFLECTION, '
          'SUPPRESS_CASTER_PROCS. Look: stock Toxic Pollen 34758 (SV 5100, icon 1929).',
    raw_overrides=kit.payout_raw(f'Bursts for {{pot1}} Nature damage to up to {_AOE_MAX_TARGETS} enemies in combat '
                                 'within $a1 yd.', attributes_ex2=kit.ATTR2_IGNORE_LINE_OF_SIGHT,
                                 SpellVisualID_1=_SV_TOXIC_POLLEN, MaxTargets=_AOE_MAX_TARGETS),
)
scripted_by(pufferfish_burst_218765, 'spell_bfd_item_pufferfish_burst')

throw_pufferfish_218764 = spell(
    id=218764, name='Throw Pufferfish', school=School.NATURE, cast_time_ms=0, cooldown_ms=_ITEM_USE_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=_PUFFER_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, base_points=_PUFFER_FUSE_SEC - 1,
                    implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_REEF_FISH,
    notes='Blackfathom Deeps list, Puffer Bladder (Gelihast, new trinket, Agility), the Use (G8 A): 2 min cooldown, '
          'off the GCD, an enemy-targeted DUMMY within 30 yd (the explicit target is the wearer\'s hostile target), '
          'the pufferfish the missile (Speed 20). The DUMMY\'s amount 2 (BasePoints 1 + DieSides 1) is the fuse in '
          'seconds, read by the script (a DUMMY amount without potency: every tier the same). spell_bfd_item_puffer_'
          'bladder (CheckCast) refuses a target that is not alive and attackable, not in combat, under a crowd control '
          'damage breaks or on a player\'s side (SPELL_FAILED_BAD_TARGETS; the cooldown is not spent). Where the fish '
          'lands (the target\'s position on the hit; the burst does not follow the target), the wearer\'s event queue '
          'casts the tier\'s 218765 at that spot 2 s later (the map instance rechecked; nothing if the wearer died or '
          'left). An enemy-unit Use with an explicit target: the bots\' "use trinket" presses it at their target '
          '(GetEnemyUseTarget, the Smolderweb\'s Eye precedent). DefenseType NONE (no hit roll on the DUMMY). '
          'SUPPRESS_CASTER_PROCS. scale="budget": the copy carries its own burst (a scaled Use: each tier its own '
          'cooldown, G17 A). Look: stock Tasty Reef Fish 44454 (SV 9952, a thrown fish; icon 2533).',
    raw_overrides=kit.use_raw('Throw a pufferfish at an enemy in combat. It bursts $s1 sec after it lands, dealing '
                              + pot_text(pufferfish_burst_218765) + f' Nature damage to up to {_AOE_MAX_TARGETS} '
                              'enemies in combat within $218765a1 yd of where it landed.',
                              SpellVisualID_1=_SV_REEF_FISH, Speed=_PUFFER_SPEED),
)
scripted_by(throw_pufferfish_218764, 'spell_bfd_item_puffer_bladder')

# =====================================================================================================================
# Twilight Lord Kelris

# --- Twilight Dreamstone (new trinket, Intellect, Use) ---------------------------------------------------------------

lucid_218766 = spell(
    id=218766, name='Lucid', school=School.NATURE, cast_time_ms=0, cooldown_ms=_ITEM_USE_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_LUCID_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_RATING, base_points=_LUCID_CRIT_RATING - 1,
                    misc_value=kit.CRIT_RATING_MASK, implicit_target_a=kit.TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_DREAM_VISION,
    notes='Blackfathom Deeps list, Twilight Dreamstone (Twilight Lord Kelris, new trinket, Intellect), the Use (G10 '
          'A): 2 min cooldown, off the GCD (StartRecoveryCategory 0), 15 s on the wearer: Crit rating +100 '
          '(MOD_RATING, the stock melee + ranged + spell crit mask 1792; BasePoints 99 + DieSides 1; the Thunder '
          'Lizard\'s Horn\'s 100 Haste rating, about 12.5 on average). MOD_RATING rides the secondary curve, so each '
          'tier\'s copy takes the secondary-curve ratio (the report and the test give the per-tier values). A '
          'positive self aura with an APPLY_AURA effect: the bots\' "use trinket" presses it on boss and hard pulls. '
          'Visible, not passive. Kelris\'s Lucid (the build\'s dream reward) is another spell with the same name: '
          'nothing shared. SUPPRESS_CASTER_PROCS. Pure data. Look: stock Focus 18803 (SV 4381, a rating buff), '
          'Dream Vision icon 331.',
    raw_overrides=kit.use_raw('Become Lucid, increasing your critical strike rating by $s1 for $d.',
                              'Critical strike rating increased by $s1.', SpellVisualID_1=_SV_FOCUS),
)

# =====================================================================================================================
# Old Serra'kis

# --- Bite of Serra'kis 6904 (one-hand dagger, Agility, Equip) --------------------------------------------------------

poison_218768 = _poison(
    218768, 'Poison', _BITE_POTENCY, _BITE_MS, _BITE_TICK_MS, _SV_POISON, _ICON_POISON,
    'Blackfathom Deeps list, Bite of Serra\'kis 6904: the poison (G5 A: the stock 8313 rebuilt on potency in the same '
    'shape), cast by the wearer (triggered by 218767) on the enemy hit. Nature, base potency 10 a tick only (rebase '
    'exempt, periodic, T 2 s: about 36 a tick at level 60 on the Heroic tier), a tick every 2 s for 20 s (8313\'s), '
    'dispel type Poison, no stacks: a new one refreshes it. Up about 95% of the time (a proc every 18.8 s): about 17 '
    'damage a second. DefenseType MAGIC (8313\'s), ALWAYS_HIT, NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: stock '
    'Poison 8313 (SV 19, icon 68). The stock 8313 is not touched.',
    normal_floor=_BITE_NORMAL_FLOOR,
)

bite_of_serrakis_218767 = kit.equip_aura(
    218767, "Bite of Serra'kis", School.NATURE, [_proc_trigger(poison_218768.id)],
    'Your melee hits have a chance to poison the target, dealing ' + pot_text(poison_218768)
    + ' Nature damage every $218768t1 sec for $218768d.',
    _ICON_POISON,
    'Blackfathom Deeps list, Bite of Serra\'kis 6904 (Old Serra\'kis, one-hand dagger, Agility), the new Equip (G5 A: '
    'the stock Chance on hit 8313 rebuilt): a passive PROC_TRIGGER_SPELL aura that casts 218768 on the enemy hit. '
    'spell_proc: landed melee swings and melee abilities (0x14, either hand), damage type, hit phase, normal or '
    'critical, 20%, 15 s internal cooldown (a flat chance, not the stock 2.2 procs a minute). spell_bfd_item_bite_of_'
    'serrakis (the shared melee proc script): one roll per cast, the payout rule. Item auras get no Proc Chance. The '
    'stock 8313 is not touched: the item simply drops its slot. scale="budget": the copy carries its own poison and '
    'proc row.',
    proc_type_mask=kit.MELEE_HITS, proc_chance=int(_BITE_CHANCE),
)
_melee_proc(bite_of_serrakis_218767, _BITE_CHANCE, _BITE_ICD_MS)
scripted_by(bite_of_serrakis_218767, 'spell_bfd_item_bite_of_serrakis')

# =====================================================================================================================
# Aku'mai

# --- Strike of the Hydra 6909 (two-hand sword, Strength, Equip) ------------------------------------------------------

corrosive_poison_218770 = _poison(
    218770, 'Corrosive Poison', _HYDRA_POTENCY, _HYDRA_MS, _HYDRA_TICK_MS, _SV_TOXIC_SALIVA, _ICON_POISON,
    'Blackfathom Deeps list, Strike of the Hydra 6909: the poison (G5 A: the stock 13526 rebuilt on potency in the '
    'same shape; G6 A: its armor reduction goes), cast by the wearer (triggered by 218769) on the enemy hit. Nature, '
    'base potency 17 a tick only (rebase exempt, periodic, T 3 s: about 91 a tick at level 60 on the Heroic tier), a '
    'tick every 3 s for 30 s (13526\'s), dispel type Poison, no stacks: a new one refreshes it. Up about 97% of the '
    'time (a proc every 25 s): about 30 damage a second (a two-hander\'s budget). DefenseType MAGIC, ALWAYS_HIT, '
    'NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: stock Toxic Saliva SV 598 (a poison tint; not 13526\'s SV 835, the '
    'build\'s Aku\'mai Corrosion tint), Poison icon 68. The stock 13526 is not touched.',
    normal_floor=_HYDRA_NORMAL_FLOOR,
)

strike_of_the_hydra_218769 = kit.equip_aura(
    218769, 'Strike of the Hydra', School.NATURE, [_proc_trigger(corrosive_poison_218770.id)],
    'Your melee hits have a chance to corrode the target with Corrosive Poison, dealing '
    + pot_text(corrosive_poison_218770) + ' Nature damage every $218770t1 sec for $218770d.',
    _ICON_POISON,
    'Blackfathom Deeps list, Strike of the Hydra 6909 (Aku\'mai, two-hand sword, Strength), the new Equip (G5 A: the '
    'stock Chance on hit 13526 rebuilt, G6 A: no armor reduction): a passive PROC_TRIGGER_SPELL aura that casts 218770 '
    'on the enemy hit. spell_proc: landed melee swings and melee abilities (0x14), damage type, hit phase, normal or '
    'critical, 20%, 20 s internal cooldown (a flat chance, not the stock 1 proc a minute). spell_bfd_item_strike_of_'
    'the_hydra (the shared melee proc script): one roll per cast, the payout rule. Item auras get no Proc Chance. The '
    'stock 13526 (also on Hookfang Shanker 11635) is not touched: the item simply drops its slot. scale="budget": the '
    'copy carries its own poison and proc row.',
    proc_type_mask=kit.MELEE_HITS, proc_chance=int(_HYDRA_CHANCE),
)
_melee_proc(strike_of_the_hydra_218769, _HYDRA_CHANCE, _HYDRA_ICD_MS)
scripted_by(strike_of_the_hydra_218769, 'spell_bfd_item_strike_of_the_hydra')

# --- Fang of Aku'mai (new trinket, Strength, Equip) ------------------------------------------------------------------

corrode_218772 = _poison(
    218772, 'Corrode', _CORRODE_POTENCY, _CORRODE_MS, _CORRODE_TICK_MS, _SV_CORRODE_ARMOR, _ICON_ACID,
    'Blackfathom Deeps list, Fang of Aku\'mai: Corrode (G9 A), cast by the wearer (triggered by 218771) on the enemy '
    'hit. Nature, base potency 6 a tick a stack only (rebase exempt, periodic, T 2 s: about 21 a tick a stack at level '
    '60 on the Heroic tier), a tick every 2 s for 6 s, up to 3 stacks (CumulativeAura 3: the engine multiplies each '
    'tick by the stacks; each proc adds one and refreshes the whole duration), one stack set per wearer on a target. '
    'About 2.1 stacks on average (a proc every 4.6 s): about 22 damage a second. Dispel type Poison. DefenseType '
    'MAGIC, ALWAYS_HIT, NO_REFLECTION, SUPPRESS_CASTER_PROCS. Aku\'mai\'s Corrosion (the build\'s) is another spell: '
    'nothing shared. Look: stock Corrode Armor 34643 (SV 843, an acid splash), Corrosive Acid icon 636.',
    stacks=_CORRODE_STACKS,
    desc='Corrodes the enemy for {pot1} Nature damage every $t1 sec for $d. Stacks up to $u times.',
    aura_desc='Corroded: {pot1} Nature damage every $t1 sec a stack.',
)

fang_of_akumai_218771 = kit.equip_aura(
    218771, "Fang of Aku'mai", School.NATURE, [_proc_trigger(corrode_218772.id)],
    'Your melee hits have a chance to Corrode the target, dealing ' + pot_text(corrode_218772)
    + ' Nature damage every $218772t1 sec for $218772d. Stacks up to $218772u times.',
    _ICON_ACID,
    'Blackfathom Deeps list, Fang of Aku\'mai (Aku\'mai, new trinket, Strength), the Equip (G9 A): a passive '
    'PROC_TRIGGER_SPELL aura that casts 218772 on the enemy hit. spell_proc: landed melee swings and melee abilities '
    '(0x14, either hand; ranged excluded), damage type, hit phase, normal or critical, 30%, 2 s internal cooldown '
    '(short, so the stacks can build within the 6 s: a proc every 4.6 s at 1.3 landed melee hits a second). '
    'spell_bfd_item_fang_of_akumai (the shared melee proc script): one roll per cast, the payout rule. Item auras get '
    'no Proc Chance. scale="budget": the copy carries its own Corrode and proc row.',
    proc_type_mask=kit.MELEE_HITS, proc_chance=int(_FANG_CHANCE),
)
_melee_proc(fang_of_akumai_218771, _FANG_CHANCE, _FANG_ICD_MS)
scripted_by(fang_of_akumai_218771, 'spell_bfd_item_fang_of_akumai')
