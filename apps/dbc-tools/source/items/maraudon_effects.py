"""
The Maraudon list item effects (the Maraudon gear stage, MARG-FX; HANDOFF section 4.1; designer text:
docs/dungeons/maraudon-rework.md ## Loot, decision 42): the three new trinkets' effects (Dud Detonator, Keeper's Lucid
Charm, Shardling Core) and the five stock weapon procs rebuilt on potency (Satyr's Lash's Shadow Bolt, Claw of
Celebras's poison, Gatorbite Axe's Rend, Fist of Stone's mana, Princess Theradras' Scepter's Wound; G7 A). The items
that carry them are the three LIST files (maraudon_list_a.py: Satyr's Lash; maraudon_list_b.py: Claw of Celebras,
Keeper's Lucid Charm, Gatorbite Axe, Fist of Stone, Shardling Core; maraudon_list_c.py: Dud Detonator, Princess
Theradras' Scepter); the hard mode effects are maraudon_hard_mode_effects.py (MARG-HM). Heart of Noxxion keeps its
stock Use 21954 (G13 A): LIST-A declares it, nothing here. No stock effect spell survives on a rebuilt weapon (HANDOFF
1.5): Shadow Bolt 18205 (also on item 3194), Poison 21952, Rend 21949, Fist of Stone 21951 (also on the stock twin
17733) and Wound 21961 are simply dropped from their slots, never edited here.

Every effect is `scale="budget"` on the `vanilla_dungeon` ladder: the declared numbers are the Heroic tier's (66 Epic,
the ladder's effect reference); the Normal tier (each item's own level, 50-54 Rare) and the three empowered tiers
(76 / 86 / 96 Epic) carry copies (lib/item_spell_copies.py). Damage is a flat number per item level (G8 A, the
2026-12-10 trinket rule and "a proc that strikes again is a flat potency": base potency only, rebase exempt, no spell
power or attack power coefficient); Keeper's Lucid Charm heals on spell power potency (heal_periodic, the heal rule);
Fist of Stone's mana is a plain amount that grows with the tier (`scale_amount`: a mana restore has no potency, the
Zul'Gurub Brain Boost precedent); the Scepter's armor cut is a percent, the same on every tier (G12 A, G16 A). A
script casts its tier's copy (ItemSpellCopies::Resolve). The scripts are modules/mod-dungeon-bosses
src/Maraudon/maraudon_items.cpp (ids mirrored in MaraudonItemsLogic.h; the shared rules in MaraudonItemsCommon.h, the
engine glue in MaraudonItemsEngine.h, both shared with the hard mode items). One creature: the Dud Detonator's mine
(301380, source/npcs/maraudon/items.py), a look only; no stock mine-sized ground visual exists, and the stock land mine
display 6271 is the build's Hypertech Mine (doc: Gizlock), so the mine wears the stock Proximity Bomb's 277.

Ids: the `maraudon_items` reservation (source/ids.yaml), list effect slice 218940-218969; this file 218940-218956,
218957-218969 spare; creature 301380 (of the FX slice; 301381-301382 are HM's, 301383-301384 spare).

  218940  Dud Detonator            Equip (G9 A): PROC_TRIGGER_SPELL -> 218941. Landed melee and ranged swings and
                                   abilities and harmful spells (0x11154), damage type, hit phase, 25%, 10 sec internal
                                   cooldown. spell_mara_item_dud_detonator (the shared hit proc script): one roll per
                                   cast, the enemy hit by the payout rule.
  218941  Dud Detonator            the drop: a DUMMY on the enemy hit; its duration (1 sec) is the fuse.
                                   spell_mara_item_dud_detonator_drop: the mine (301380) appears at the enemy's feet
                                   and, the fuse later (the wearer's event queue), the mine shows its blast (218943)
                                   and the wearer casts the tier's 218942 at the spot.
  218942  Dud Blast                Fire, base potency 36 only, up to 5 enemies within 5 yd of the spot
                                   (TARGET_DEST_DEST / TARGET_UNIT_DEST_AREA_ENEMY, MaxTargets 5, sized for 3).
                                   spell_mara_item_dud_detonator_blast: enemies a payout may reach, in sight of the
                                   spot, the nearest 5.
  218943  Dud Blast                the blast's look, cast by the mine on itself (no effect but a DUMMY on itself).
  218944  Keeper's Lucid Charm     Use (2 min, off the GCD): the wearer and party members within 30 yd
                                   (TARGET_UNIT_CASTER_AREA_PARTY): a heal over time, 6 sec, a tick every 2 sec, spell
                                   power potency 11 a tick (heal_periodic). spell_mara_item_keepers_lucid_charm: the
                                   ally rule (the wearer or a player of its group, alive, never hostile or charmed).
  218945  Shardling Core           Equip (tank): PROC_TRIGGER_SPELL -> 218946. Melee swings and melee abilities taken
                                   (0x28), dodge or parry, 100%, 3 sec internal cooldown, no phase mask.
                                   spell_mara_item_shardling_core: the attacker an enemy a payout may reach.
  218946  Flung Shard              Nature, base potency 42 only, a missile at the attacker.
  218947  Satyr's Lash             Equip: PROC_TRIGGER_SPELL -> 218948. Landed melee swings and melee abilities (0x14),
                                   15%, 10 sec internal cooldown. spell_mara_item_satyrs_lash (the hit proc).
  218948  Shadow Bolt              Shadow, base potency 95 only, a bolt (18205's look). Normal floor 41.25 (G3 A).
  218949  Claw of Celebras         Equip (G11 A): PROC_TRIGGER_SPELL -> 218950. Landed melee swings and melee abilities
                                   of either hand (0x14), 20%, 15 sec internal cooldown.
                                   spell_mara_item_claw_of_celebras.
  218950  Poison                   Nature, base potency 10 a tick only, a tick every 2 sec for 20 sec, dispel type
                                   Poison (21952's shape). Normal floor 3.6 (G3 A).
  218951  Gatorbite Axe            Equip: PROC_TRIGGER_SPELL -> 218952. Landed melee swings and melee abilities (0x14),
                                   20%, 20 sec internal cooldown. spell_mara_item_gatorbite_axe.
  218952  Rend                     Physical bleed (no armor on the ticks), base potency 17 a tick only, a tick every 3
                                   sec for 30 sec (21949's shape), no dispel type. Normal floor 5.75 (G3 A).
  218953  Fist of Stone            Equip (G10 A): PROC_TRIGGER_SPELL_WITH_VALUE -> 218954, amount 150 = the mana (grows
                                   with the tier). Landed helpful spells (0x4400), heal or no-heal type, hit phase, 20%,
                                   10 sec internal cooldown. spell_mara_item_fist_of_stone: the helpful-spell rule.
  218954  Fist of Stone            the energize on the wearer; the amount is the Equip's (its own 1 is never used).
  218955  Princess Theradras' Scepter
                                   Equip (G12 A): PROC_TRIGGER_SPELL -> 218956. Landed melee swings and melee abilities
                                   (0x14), 20%, 10 sec internal cooldown. spell_mara_item_princess_theradras_scepter.
  218956  Wound                    Physical, base potency 155 only (armor applies), and armor -5% for 30 sec
                                   (MOD_RESISTANCE_PCT, the same on every tier). Normal floor 82 (G3 A).

The five hit procs (the Dud Detonator's and the four weapons') share one script class (spell_mara_item_hit_proc in the
C++, registered five times, under each item's name): one roll per cast, the wearer's own hit, the enemy hit by the
payout rule. What may proc is the proc row's flags (0x14 melee only, the Detonator's 0x11154 attacks and damaging
spells); the data rolls the chance and the internal cooldown and triggers the tier's payout.

**Why flat chances, not procs per minute** (G7 A): docs/Systems.md section 5 makes every new proc a flat percent with
an internal cooldown; the stock procs per minute (18205 and 21952 PPM 2, 21949 PPM 1, 21951 PPM 2, 21961 PPM 1) go
with their spells. The internal cooldowns are the throttle against haste and cleaves.

**Sizing** (proposals, STAGE-MARG-FX report; the wailing_caverns_effects.py "Sizing" method at the Heroic tier, the
dps_trinket_kit.py flat numbers): the 0.7 effect discount removes 0.3 x the item's stat points, at 0.1% of a 2,000
output a point: about 22 a second on a trinket, about 17 on a one-hand weapon, about 30 on a two-hander (slot
multiplier 1.0 against 0.5625); a tank's share about 14 a second (the Ringside Bell's line); a healer trinket's 22
healing a second at 600 spell power. A rebase exempt base potency point is about 2.68 a direct hit at level 60 (T 1.5
sec), 3.6 a 2 sec tick and 5.4 a 3 sec tick. Attempts: 1.3 landed melee hits a second; 1.0 melee swings taken a second
with 20% dodged or parried; 0.65 landed helpful spells a second; a mana point is worth 2 healing.
- Dud Detonator: one mine every 10 + 1 / (0.25 x 1.3) = 13.1 sec, about 96 (potency 36) to each enemy: sized for 3
  (the AoE trinket rule), about 22 a second at 3, 7 at one, 37 at 5; a caster (0.67 casts a second) one every 16 sec.
- Keeper's Lucid Charm: 3 ticks of about 300 (potency 11 at 600 spell power) on each party member, sized for 3: about
  2,700 every 2 min, about 22 a second.
- Shardling Core: one shard every 3 + 1 / (0.2 x 1.0) = 8 sec, about 112 (potency 42): about 14 a second.
- Satyr's Lash: one bolt every 10 + 1 / (0.15 x 1.3) = 15.1 sec, about 254 (potency 95): about 17 a second.
- Claw of Celebras: a proc every 15 + 1 / (0.2 x 1.3) = 18.8 sec against a 20 sec poison, up about 94%; about 36 a
  tick every 2 sec (potency 10): about 17 a second.
- Gatorbite Axe: a proc every 20 + 3.8 = 23.8 sec against a 30 sec bleed, up about 99%; about 92 a tick every 3 sec
  (potency 17): about 30 a second.
- Fist of Stone: one restore every 10 + 1 / (0.2 x 0.65) = 17.7 sec, 150 mana: about 8.5 mana a second (17 healing).
- Princess Theradras' Scepter: one Wound every 10 + 3.8 = 13.8 sec, about 415 (potency 155) before armor: about 30 a
  second (about 21 after a level 63 boss's armor); the 5% armor cut is up all the time and helps every physical hit.

**Leveling caveat** (HANDOFF 4): a Normal copy scales by the tier ratio, budget(own level) / budget(66): 0.5019 at 50
(Satyr's Lash), 0.5538 at 52 to 54 (the rest). At the required level the Normal copies read: the blast about 39 at 48,
the Charm about 78 a tick at 47 with 250 spell power, the shard about 45 at 48, the bolt about 82 at 44 (stock 18205:
55-85), the poison 13 a tick at 46 (stock 21952: 9), the Rend 37 a tick at 48 (stock 21949: 23), 83 mana (stock 21951:
50), the Wound about 168 at 48 (stock 21961: 160) (STAGE-MARG-FX report; lib/test_maraudon_effects.py pins them).

**Normal floors** (G3 A): the four rebuilt damage procs carry `Effect(copy_floor={'normal': p})` so their Normal
copies never read below the stock spell at the item's required level: the bolt 41.25 (70 at level 44, 18205's 55-85 on
average), the poison 3.6 (9 a tick at 46, 21952's 9), the Rend 5.75 (23 a tick at 48, 21949's 23), the Wound 82 (160 at
48, 21961's 160). All four sit below the plain ratio today, so they bind only if a later retune lowers the Heroic
numbers. Fist of Stone's mana is not potency (a floor applies to potency only): its plain ratio gives 83 at Normal
against the stock 50, and the test pins that it stays at or above it. The three trinkets read sensibly at their levels
and carry none (G3 A: the five rebuilt procs only).

Rules (HANDOFF section 4): damage reaches enemies already in combat only, never one under a crowd control damage breaks,
never a player side unit; the blast is checked from its spot (Stockade m1); a cast rolls once (the scripts' CastStamp,
filters first, then the roll); every payout carries SUPPRESS_CASTER_PROCS (none feeds a proc); item auras get no Proc
Chance; the wearer's own spells only, never an item's. The Physical payouts: the Rend's ticks are DefenseType MELEE but
periodic, so they never pass Unit::CalculateSpellDamageTaken and never consume the Haunted set's Haunting Mark; the
Wound is a direct melee class hit and would consume it, so MaraudonItems::IsItemSpell is there for INT's skip in
haunted_set_bonuses.cpp (report, shared-file request). Name twins (allowed; nothing shared with the build): Shadow Bolt,
Poison, Rend, Fist of Stone and Wound (the stock spells), Shardling (the stock Theradrim Shardling 11783; the payout is
"Flung Shard"). The looks are the stock procs' own (HANDOFF 4.1) and none of the build's (Boulder SV 1506, Bomb SV 148,
the Hypertech Mine's display 6271 and visuals 10865 and its explosion); Fist of Stone's SV 32 is also the stock Corrupt
Forces of Nature 21968's, which the build copies for Celebras's treants (a stock look both keep). None of the looks were
checked in game.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import pot_text, procs_on, scripted_by, spell

from source.items import dps_trinket_kit as kit

# Implicit targets (SharedDefines.h Targets) the kit does not name
_TARGET_UNIT_DEST_AREA_ENEMY = 16
_TARGET_UNIT_CASTER_AREA_PARTY = 20
_TARGET_DEST_DEST = 87

_ATTR0_ALLOW_CAST_WHILE_DEAD = 0x00800000
_ATTR0_DO_NOT_LOG = 0x00000100
_MECHANIC_BLEED = 15
_DISPEL_POISON = 4
_POWER_MANA = 0
_ARMOR = 1                      # SPELL_AURA_MOD_RESISTANCE_PCT misc: the Physical school mask, armor

# spell_proc (SpellMgr.h) the kit does not name
_PROC_FLAG_TAKEN_MELEE_AUTO_ATTACK = 0x00000008
_PROC_FLAG_TAKEN_SPELL_MELEE_DMG_CLASS = 0x00000020
_PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS = 0x00000400
_PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS = 0x00004000
_PROC_SPELL_TYPE_HEAL = 0x2
_PROC_HIT_DODGE = 0x10
_PROC_HIT_PARRY = 0x20
# "Your attacks and damaging spells" (G9 A): landed harmful magic and none class spells and melee and ranged swings and
# abilities (0x11154); the damage type keeps hits that deal damage (U12 A).
_ATTACKS_AND_DAMAGING_SPELLS = kit.HARMFUL_SPELLS | kit.WEAPON_HITS
# Melee swings and melee abilities taken (0x28): what a dodge or a parry answers.
_TAKEN_MELEE = _PROC_FLAG_TAKEN_MELEE_AUTO_ATTACK | _PROC_FLAG_TAKEN_SPELL_MELEE_DMG_CLASS
# "Your helpful spells" (Systems.md section 5, G10 A): landed positive magic and none class spells, no periodic tick
# (0x4400, the healer trinkets' mask); a heal lands with a heal, a buff or a heal over time's application with none.
_HELPFUL_SPELLS = _PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS | _PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS
_HELPFUL_TYPES = _PROC_SPELL_TYPE_HEAL | kit.PROC_SPELL_TYPE_NO_DMG_HEAL

# Stock looks and icons, read from the client Spell.dbc by spell 2026-12-16 (none checked in game yet).
_ICON_BOMB = 37                 # Big Bronze Bomb 4067 / Heavy Dynamite 4062
_SV_MINE_DETONATION = 10160     # Land Mine Detonation 45768 (cast by the mine on itself: not the build's 49321)
_SV_REGROWTH = 58               # Regrowth 8936: a heal over time's look (not Rejuvenation's 32 nor Tranquility)
_ICON_REGROWTH = 197            # Regrowth 8936
_SV_THROW_ROCK = 98             # Throw Rock 4164: a thrown rock missile (not the build's Boulder SV 1506)
_ICON_THROW_ROCK = 132          # Throw Rock 4164
_THROW_ROCK_SPEED = 40.0        # 4164's missile speed
_SV_SHADOW_BOLT = 64            # Shadow Bolt 18205 (the stock Satyr's Lash proc's look, HANDOFF 4.1)
_ICON_SHADOW_BOLT = 213         # Shadow Bolt 18205
_SHADOW_BOLT_SPEED = 20.0       # 18205's missile speed
_SV_POISON = 19                 # Poison 21952 (the stock Claw of Celebras proc's look)
_ICON_POISON = 68               # Poison 21952
_SV_REND = 372                  # Rend 21949 (the stock Gatorbite Axe proc's look)
_ICON_REND = 245                # Rend 21949
_SV_FIST_OF_STONE = 32          # Fist of Stone 21951 (the stock Fist of Stone proc's look)
_ICON_FIST_OF_STONE = 125       # Fist of Stone 21951
_SV_WOUND = 121                 # Wound 21961 (the stock Scepter proc's look)
_ICON_WOUND = 245               # Wound 21961

# Dud Detonator (G9 A)
_DETONATOR_CHANCE, _DETONATOR_ICD_MS = 25.0, 10000
_FUSE_MS = 1000                                       # the HANDOFF: "a 1 sec fuse"
_BLAST_POTENCY = 36.0                                 # direct, flat, each enemy: about 96 at level 60
_BLAST_RADIUS = 5.0                                   # the doc: "within 5 yd"
_BLAST_MAX_TARGETS = 5                                # the AoE rule: at most 5, sized for 3
# Keeper's Lucid Charm
_CHARM_COOLDOWN_MS = 120000                           # the doc: "2 min cooldown"
_CHARM_MS, _CHARM_TICK_MS = 6000, 2000                # the doc: "over 6 sec"
_CHARM_RADIUS = 30.0                                  # the doc: "within 30 yd"
_CHARM_POTENCY = 11.0                                 # spell power potency a tick: about 300 at 600 spell power
# Shardling Core (G23 A: Nature)
_SHARDLING_ICD_MS = 3000                              # the doc: "once per 3 sec"
_SHARD_POTENCY = 42.0                                 # direct, flat: about 112 at level 60
# Satyr's Lash (G7 A, the stock 18205's shape)
_LASH_CHANCE, _LASH_ICD_MS = 15.0, 10000
_BOLT_POTENCY = 95.0                                  # direct, flat: about 254 at level 60
_BOLT_NORMAL_FLOOR = 41.25                            # G3 A: 70 at level 44 (18205's 55-85)
# Claw of Celebras (G7 A, G11 A, the stock 21952's shape)
_CLAW_CHANCE, _CLAW_ICD_MS = 20.0, 15000
_POISON_MS, _POISON_TICK_MS = 20000, 2000
_POISON_POTENCY = 10.0                                # a tick, flat: about 36
_POISON_NORMAL_FLOOR = 3.6                            # G3 A: 9 a tick at level 46 (21952's 9)
# Gatorbite Axe (G7 A, the stock 21949's shape)
_AXE_CHANCE, _AXE_ICD_MS = 20.0, 20000
_REND_MS, _REND_TICK_MS = 30000, 3000
_REND_POTENCY = 17.0                                  # a tick, flat: about 92
_REND_NORMAL_FLOOR = 5.75                             # G3 A: 23 a tick at level 48 (21949's 23)
# Fist of Stone (G7 A, G10 A)
_FIST_CHANCE, _FIST_ICD_MS = 20.0, 10000
_FIST_MANA = 150                                      # the Heroic tier's restore; Normal 83 (stock 21951: 50)
# Princess Theradras' Scepter (G7 A, G12 A, the stock 21961's shape)
_SCEPTER_CHANCE, _SCEPTER_ICD_MS = 20.0, 10000
_WOUND_POTENCY = 155.0                                # direct, flat: about 415 at level 60 before armor
_WOUND_NORMAL_FLOOR = 82.0                            # G3 A: 160 at level 48 (21961's 160)
_WOUND_ARMOR_PCT = 5                                  # G12 A: every tier (G16 A)
_WOUND_MS = 30000                                     # 21961's


def _proc_trigger(trigger_spell: int) -> Effect:
    """A PROC_TRIGGER_SPELL aura on the wearer: the engine casts `trigger_spell` (the tier's copy) at the proc's
    target (the enemy hit; for a taken proc, the attacker)."""
    return Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=trigger_spell,
                  implicit_target_a=kit.TARGET_UNIT_CASTER)


def _hit_proc(equip, flags: int, chance: float, cooldown_ms: int) -> None:
    """The hit proc row the five hit procs share: landed swings and abilities (`flags`: melee 0x14, or the Detonator's
    attacks and damaging spells 0x11154), damage type, hit phase, normal or critical, a flat chance, an internal
    cooldown."""
    procs_on(equip, proc_flags=flags, spell_type_mask=kit.PROC_SPELL_TYPE_DAMAGE,
             spell_phase_mask=kit.PROC_SPELL_PHASE_HIT, hit_mask=kit.PROC_HIT_NORMAL_OR_CRITICAL, chance=chance,
             cooldown_ms=cooldown_ms)


# =====================================================================================================================
# Lord Vyletongue

# --- Satyr's Lash 17752 (one-hand dagger, Agility, Equip) ------------------------------------------------------------

shadow_bolt_218948 = spell(
    id=218948, name='Shadow Bolt', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=_BOLT_POTENCY, potency_kind='direct',
                    rebase_exempt=True,  # a flat amount per item level (G8 A)
                    time_basis_ms=kit.PAYOUT_MS, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY,
                    copy_floor={'normal': _BOLT_NORMAL_FLOOR})],
    spell_icon_id=_ICON_SHADOW_BOLT,
    notes='Maraudon list, Satyr\'s Lash 17752: the bolt (G7 A: the stock 18205 rebuilt on potency in the same shape), '
          'cast by the wearer (triggered by 218947) on the enemy hit. Shadow, base potency 95 only (rebase exempt, T '
          '1.5 s: about 254 at level 60 on the Heroic tier; G8 A); the tier copies scale it; Normal floor 41.25 (G3 A: '
          '70 at level 44, 18205\'s 55-85 on average). A bolt (Speed 20, 18205\'s). DefenseType MAGIC, ALWAYS_HIT, '
          'NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: stock Shadow Bolt 18205 (SV 64, icon 213). The stock 18205 '
          '(also on item 3194) is not touched.',
    raw_overrides=kit.payout_raw('Sends a shadowy bolt at the enemy for {pot1} Shadow damage.',
                                 SpellVisualID_1=_SV_SHADOW_BOLT, Speed=_SHADOW_BOLT_SPEED),
)

satyrs_lash_218947 = kit.equip_aura(
    218947, "Satyr's Lash", School.SHADOW, [_proc_trigger(shadow_bolt_218948.id)],
    'Your melee hits have a chance to send a shadowy bolt at the target, dealing ' + pot_text(shadow_bolt_218948)
    + ' Shadow damage.',
    _ICON_SHADOW_BOLT,
    'Maraudon list, Satyr\'s Lash 17752 (Lord Vyletongue, one-hand dagger, Agility), the new Equip (G7 A: the stock '
    'Chance on hit 18205 rebuilt): a passive PROC_TRIGGER_SPELL aura that casts 218948 on the enemy hit. spell_proc: '
    'landed melee swings and melee abilities (0x14, either hand; ranged excluded), damage type, hit phase, normal or '
    'critical, 15%, 10 s internal cooldown (a flat chance, not the stock 2 procs a minute: one bolt every 15.1 s at '
    '1.3 landed melee hits a second, about 17 damage a second). spell_mara_item_satyrs_lash (the shared hit proc '
    'script): one roll per cast, the payout rule. Item auras get no Proc Chance. The stock 18205 is not touched: the '
    'item simply drops its slot. scale="budget": the copy carries its own bolt and proc row.',
    proc_type_mask=kit.MELEE_HITS, proc_chance=int(_LASH_CHANCE),
)
_hit_proc(satyrs_lash_218947, kit.MELEE_HITS, _LASH_CHANCE, _LASH_ICD_MS)
scripted_by(satyrs_lash_218947, 'spell_mara_item_satyrs_lash')

# =====================================================================================================================
# Celebras the Cursed

# --- Claw of Celebras 17738 (off-hand fist, Agility, Equip) ----------------------------------------------------------

poison_218950 = spell(
    id=218950, name='Poison', school=School.NATURE, dispel=_DISPEL_POISON, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=_POISON_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_potency=_POISON_POTENCY,
                    potency_kind='periodic', rebase_exempt=True,  # a flat amount per item level (G8 A)
                    amplitude=_POISON_TICK_MS, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY,
                    copy_floor={'normal': _POISON_NORMAL_FLOOR})],
    spell_icon_id=_ICON_POISON,
    notes='Maraudon list, Claw of Celebras 17738: the poison (G7 A: the stock 21952 rebuilt on potency in the same '
          'shape), cast by the wearer (triggered by 218949) on the enemy hit. Nature, base potency 10 a tick only '
          '(rebase exempt, periodic, T 2 s: about 36 a tick at level 60 on the Heroic tier), a tick every 2 s for 20 '
          's (21952\'s), no stacks: a new one refreshes it. Dispel type Poison (21952\'s). Up about 94% of the time '
          '(a proc every 18.8 s): about 17 damage a second. Normal floor 3.6 (G3 A: 9 a tick at level 46, 21952\'s '
          '9). DefenseType MAGIC, ALWAYS_HIT, NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: stock Poison 21952 (SV 19, '
          'icon 68). The stock 21952 is not touched.',
    raw_overrides=kit.payout_raw('Poisons the enemy for {pot1} Nature damage every $t1 sec for $d.',
                                 'Poisoned: {pot1} Nature damage every $t1 sec.', SpellVisualID_1=_SV_POISON),
)

claw_of_celebras_218949 = kit.equip_aura(
    218949, 'Claw of Celebras', School.NATURE, [_proc_trigger(poison_218950.id)],
    'Your melee hits have a chance to poison the target for ' + pot_text(poison_218950)
    + ' Nature damage every $218950t1 sec for $218950d.',
    _ICON_POISON,
    'Maraudon list, Claw of Celebras 17738 (Celebras the Cursed, off-hand fist weapon, Agility), the new Equip (G7 A: '
    'the stock Chance on hit 21952 rebuilt; G11 A: any melee hit, either hand): a passive PROC_TRIGGER_SPELL aura '
    'that casts 218950 on the enemy hit. spell_proc: landed melee swings and melee abilities (0x14: auto attacks of '
    'either hand and melee abilities, so a main hand swing rolls too; ranged excluded), damage type, hit phase, '
    'normal or critical, 20%, 15 s internal cooldown (a flat chance, not the stock 2 procs a minute). '
    'spell_mara_item_claw_of_celebras (the shared hit proc script): one roll per cast, the payout rule. Item auras '
    'get no Proc Chance. The stock 21952 is not touched: the item simply drops its slot. scale="budget": the copy '
    'carries its own poison and proc row.',
    proc_type_mask=kit.MELEE_HITS, proc_chance=int(_CLAW_CHANCE),
)
_hit_proc(claw_of_celebras_218949, kit.MELEE_HITS, _CLAW_CHANCE, _CLAW_ICD_MS)
scripted_by(claw_of_celebras_218949, 'spell_mara_item_claw_of_celebras')

# --- Keeper's Lucid Charm (new trinket, Intellect, Cooldown Haste, Use; healer) --------------------------------------

keepers_lucid_charm_218944 = spell(
    id=218944, name="Keeper's Lucid Charm", school=School.NATURE, cast_time_ms=0, cooldown_ms=_CHARM_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_CHARM_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_HEAL, sp_potency=_CHARM_POTENCY,
                    potency_kind='heal_periodic', amplitude=_CHARM_TICK_MS,
                    implicit_target_a=_TARGET_UNIT_CASTER_AREA_PARTY, radius_yards=_CHARM_RADIUS)],
    spell_icon_id=_ICON_REGROWTH,
    notes='Maraudon list, Keeper\'s Lucid Charm (Celebras the Cursed, new trinket, Intellect, Cooldown Haste; healer), '
          'the Use: 2 min cooldown, off the GCD (StartRecoveryCategory 0; Cooldown Haste never touches an item\'s '
          'cooldown). The wearer and its party members within 30 yd (TARGET_UNIT_CASTER_AREA_PARTY, the Orders of the '
          'General shape) get a heal over time: 6 s, a tick every 2 s (3 ticks), spell power potency 11 a tick '
          '(heal_periodic, the heal rule G8 A: about 300 a tick at 600 spell power, about 900 a member). '
          'spell_mara_item_keepers_lucid_charm: the ally rule on the area\'s targets (the wearer, or a player of its '
          'group or raid, alive, never hostile to the wearer, never charmed; pets and guardians get none). The healer '
          'trinket REVIEW\'s snapshot finding: a heal over time fixes its tick at application (the wearer\'s spell '
          'power and healing done modifiers then); each tick still reads the target\'s healing taken modifiers live. '
          'A party area heal over time from another caster does not stack with it (Aura::CanStackWith: periodic auras '
          'that target an area never stack across casters); the same wearer\'s next Use refreshes it. A positive self '
          'Use with an APPLY_AURA effect (PERIODIC_HEAL reads positive in SpellInfo::_IsPositiveEffect): the bots\' '
          '"use trinket" presses it on boss and hard pulls. Dispel type none (an enemy cannot purge it). DefenseType '
          'MAGIC (a DmgClass NONE heal would get no spell power). scale="budget": each tier its own Use, cooldown and '
          'heal (G15 A). SUPPRESS_CASTER_PROCS. Look: stock Regrowth 8936 (SV 58, icon 197), not Rejuvenation\'s SV '
          '32 nor the build\'s Twisted Tranquility.',
    raw_overrides=kit.use_raw('Heals you and your party members within $a1 yd for {pot1} every $t1 sec for $d.',
                              'Healing {pot1} every $t1 sec.', spell_level=1, DefenseType=kit.DMG_CLASS_MAGIC,
                              SpellVisualID_1=_SV_REGROWTH),
)
scripted_by(keepers_lucid_charm_218944, 'spell_mara_item_keepers_lucid_charm')

# =====================================================================================================================
# Rotgrip

# --- Gatorbite Axe 17730 (two-hand axe, Strength, Equip) -------------------------------------------------------------

rend_218952 = spell(
    id=218952, name='Rend', school=School.NORMAL, mechanic=_MECHANIC_BLEED, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=_REND_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_potency=_REND_POTENCY,
                    potency_kind='periodic', rebase_exempt=True,  # a flat amount per item level (G8 A)
                    amplitude=_REND_TICK_MS, mechanic=_MECHANIC_BLEED, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY,
                    copy_floor={'normal': _REND_NORMAL_FLOOR})],
    spell_icon_id=_ICON_REND,
    notes='Maraudon list, Gatorbite Axe 17730: the bleed (G7 A: the stock 21949 rebuilt on potency in the same shape), '
          'cast by the wearer (triggered by 218951) on the enemy hit. Physical, base potency 17 a tick only (rebase '
          'exempt, periodic, T 3 s: about 92 a tick at level 60 on the Heroic tier), a tick every 3 s for 30 s '
          '(21949\'s), no stacks, no dispel type: a new one refreshes it. Mechanic BLEED 15 on the spell and the '
          'effect, so armor never reduces a tick (Unit::IsDamageReducedByArmor). DefenseType MELEE (21949\'s; the RFD '
          'Glutton\'s Cleaver precedent): its ticks never pass Unit::CalculateSpellDamageTaken, so the Haunted set\'s '
          'Haunting Mark (ModifySpellDamageTaken, melee and ranged classes) is never consumed by it and needs no skip. '
          'Up about 99% of the time (a proc every 23.8 s): about 30 damage a second (a two-hander). Normal floor 5.75 '
          '(G3 A: 23 a tick at level 48, 21949\'s 23). ALWAYS_HIT (no dodge, parry or miss on the application), '
          'NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: stock Rend 21949 (SV 372, icon 245). The stock 21949 is not '
          'touched.',
    raw_overrides=kit.payout_raw('Wounds the enemy for {pot1} Physical damage every $t1 sec for $d.',
                                 'Bleeding: {pot1} Physical damage every $t1 sec.', defense=kit.DMG_CLASS_MELEE,
                                 SpellVisualID_1=_SV_REND),
)

gatorbite_axe_218951 = kit.equip_aura(
    218951, 'Gatorbite Axe', School.NORMAL, [_proc_trigger(rend_218952.id)],
    'Your melee hits have a chance to wound the target, causing it to bleed for ' + pot_text(rend_218952)
    + ' Physical damage every $218952t1 sec for $218952d.',
    _ICON_REND,
    'Maraudon list, Gatorbite Axe 17730 (Rotgrip, two-hand axe, Strength), the new Equip (G7 A: the stock Chance on '
    'hit 21949 rebuilt): a passive PROC_TRIGGER_SPELL aura that casts 218952 on the enemy hit. spell_proc: landed '
    'melee swings and melee abilities (0x14; ranged excluded), damage type, hit phase, normal or critical, 20%, 20 s '
    'internal cooldown (a flat chance, not the stock 1 proc a minute). spell_mara_item_gatorbite_axe (the shared hit '
    'proc script): one roll per cast, the payout rule. Item auras get no Proc Chance. The stock 21949 is not touched: '
    'the item simply drops its slot. scale="budget": the copy carries its own bleed and proc row.',
    proc_type_mask=kit.MELEE_HITS, proc_chance=int(_AXE_CHANCE),
)
_hit_proc(gatorbite_axe_218951, kit.MELEE_HITS, _AXE_CHANCE, _AXE_ICD_MS)
scripted_by(gatorbite_axe_218951, 'spell_mara_item_gatorbite_axe')

# =====================================================================================================================
# Landslide

# --- Fist of Stone 17943 (one-hand mace, Intellect, Equip; healer) ---------------------------------------------------

fist_of_stone_energize_218954 = spell(
    id=218954, name='Fist of Stone', school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.ENERGIZE, base_points=0, misc_value=_POWER_MANA,
                    implicit_target_a=kit.TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_FIST_OF_STONE,
    notes='Maraudon list, Fist of Stone 17943: the restore (G7 A: the stock 21951 rebuilt in the same shape, an '
          'energize on the wearer), cast by the wearer (triggered by 218953, PROC_TRIGGER_SPELL_WITH_VALUE) at the '
          'ally its helpful spell landed on; its effect targets the caster, so the mana goes to the wearer. The amount '
          'is the Equip\'s (the custom base point the WITH_VALUE aura passes: 150 on the Heroic tier, the tier\'s own '
          'on every copy); this spell\'s own 1 is never used. Range 100 (a triggered cast at an ally still checks '
          'range). SUPPRESS_CASTER_PROCS. Look: stock Fist of Stone 21951 (SV 32, icon 125). The stock 21951 (also on '
          'the stock twin 17733) is not touched.',
    raw_overrides=kit.raw(spell_level=0, SpellVisualID_1=_SV_FIST_OF_STONE,
                          AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)

fist_of_stone_218953 = kit.equip_aura(
    218953, 'Fist of Stone', School.NATURE,
    [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL_WITH_VALUE,
            trigger_spell=fist_of_stone_energize_218954.id, base_points=_FIST_MANA - 1,
            implicit_target_a=kit.TARGET_UNIT_CASTER,
            scale_amount=True)],  # a mana amount (no potency): the copies scale it on the primary ratio
    'Your helpful spells have a chance to restore $s1 mana to you.',
    _ICON_FIST_OF_STONE,
    'Maraudon list, Fist of Stone 17943 (Landslide, one-hand mace, Intellect, Cooldown Haste; a healer mace), the new '
    'Equip (G7 A: the stock Chance on hit 21951 rebuilt; G10 A: "your helpful spells", Systems.md section 5): a '
    'passive PROC_TRIGGER_SPELL_WITH_VALUE aura, amount 150 = the mana (BasePoints 149 + DieSides 1; '
    'scale_amount: each tier\'s copy its own amount, Normal 83 against the stock 50), that casts 218954 with that '
    'amount. spell_proc: landed positive magic and none class spells (0x4400; periodic ticks are not in the flags, so '
    'a heal over time\'s ticks roll nothing), heal or no-heal type (a buff or a heal over time\'s application lands '
    'with no heal), hit phase, normal or critical, 20%, 10 s internal cooldown (one restore every 17.7 s at 0.65 '
    'helpful spells a second: about 8.5 mana a second). spell_mara_item_fist_of_stone: the wearer\'s own spell (not '
    'an item\'s), not a self-only spell (seals, forms, mounts, tracking), on the wearer or a player of its group or '
    'raid, alive, never hostile or charmed; then one roll per cast (a Chain Heal rolls for its first such target). '
    'Item auras get no Proc Chance. The stock 21951 is not touched: the item simply drops its slot. scale="budget": '
    'the copy carries its own amount and proc row. Bots: passive.',
    proc_type_mask=_HELPFUL_SPELLS, proc_chance=int(_FIST_CHANCE),
)
procs_on(fist_of_stone_218953, proc_flags=_HELPFUL_SPELLS, spell_type_mask=_HELPFUL_TYPES,
         spell_phase_mask=kit.PROC_SPELL_PHASE_HIT, hit_mask=kit.PROC_HIT_NORMAL_OR_CRITICAL, chance=_FIST_CHANCE,
         cooldown_ms=_FIST_ICD_MS)
scripted_by(fist_of_stone_218953, 'spell_mara_item_fist_of_stone')

# --- Shardling Core (new trinket, Dodge, Versatility, Equip; tank) ---------------------------------------------------

flung_shard_218946 = spell(
    id=218946, name='Flung Shard', school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=_SHARD_POTENCY, potency_kind='direct',
                    rebase_exempt=True,  # a flat amount per item level (G8 A)
                    time_basis_ms=kit.PAYOUT_MS, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_THROW_ROCK,
    notes='Maraudon list, Shardling Core: the shard, cast by the wearer (triggered by 218945) at the attacker it '
          'dodged or parried. Nature (G23 A: no armor, no Haunting Mark question), base potency 42 only (rebase '
          'exempt, T 1.5 s: about 112 at level 60 on the Heroic tier; G8 A); the tier copies scale it. A thrown rock '
          '(Speed 40, Throw Rock 4164\'s). DefenseType MAGIC, ALWAYS_HIT, NO_REFLECTION, SUPPRESS_CASTER_PROCS. The '
          'stock Theradrim Shardling (creature 11783) is a name twin only. Look: stock Throw Rock 4164 (SV 98, icon '
          '132), not the build\'s Boulder SV 1506.',
    raw_overrides=kit.payout_raw('Flings a shard of stone at the enemy for {pot1} Nature damage.',
                                 SpellVisualID_1=_SV_THROW_ROCK, Speed=_THROW_ROCK_SPEED),
)

shardling_core_218945 = kit.equip_aura(
    218945, 'Shardling Core', School.NATURE, [_proc_trigger(flung_shard_218946.id)],
    'When you dodge or parry an attack, you fling a shard of stone at the attacker, dealing '
    + pot_text(flung_shard_218946) + ' Nature damage.',
    _ICON_THROW_ROCK,
    'Maraudon list, Shardling Core (Landslide, new trinket, no primary, Dodge, Versatility; tank), the Equip: a '
    'passive PROC_TRIGGER_SPELL aura that casts 218946 at the attacker (HandleProcTriggerSpellAuraProc: on a taken '
    'proc the trigger target is the actor). spell_proc: melee swings and melee abilities taken (0x28), dodge or parry '
    '(hit mask 0x30), 100%, 3 s internal cooldown (the doc: "once per 3 sec"; not in the tooltip, an internal '
    'cooldown) and no SpellPhaseMask (taken flags sit outside REQ_SPELL_PHASE_PROC_FLAG_MASK; Dire Maul R m1). One '
    'shard every 8 s at 1.0 swings taken a second with 20% dodged or parried: about 14 damage a second. '
    'spell_mara_item_shardling_core: the wearer alive, the attacker an enemy a payout may reach (alive, attackable, in '
    'combat, not under a crowd control damage breaks, never a player or a unit a player controls). Item auras get no '
    'Proc Chance. scale="budget": the copy carries its own shard and proc row. Bots: passive.',
    proc_type_mask=_TAKEN_MELEE, proc_chance=100,
)
procs_on(shardling_core_218945, proc_flags=_TAKEN_MELEE, hit_mask=_PROC_HIT_DODGE | _PROC_HIT_PARRY, chance=100.0,
         cooldown_ms=_SHARDLING_ICD_MS)
scripted_by(shardling_core_218945, 'spell_mara_item_shardling_core')

# =====================================================================================================================
# Tinkerer Gizlock

# --- Dud Detonator (new trinket, Crit, Proc Chance, Equip) -----------------------------------------------------------

dud_blast_look_218943 = spell(
    id=218943, name='Dud Blast', school=School.FIRE, attributes=_ATTR0_DO_NOT_LOG, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=kit.TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_BOMB,
    notes='Maraudon list, Dud Detonator: the blast\'s look, cast by the mine (301380) on itself when the fuse runs '
          'out (spell_mara_item_dud_detonator_drop, from the wearer\'s event queue). A DUMMY on itself, nothing else: '
          'the damage is the wearer\'s 218942. One spell for every tier (no text names it, so no tier copies it). '
          'Look: stock Land Mine Detonation 45768 (SV 10160, a mine explosion), not the build\'s Hypertech Mine '
          'explosion 49321 nor Bomb SV 148.',
    raw_overrides=kit.raw(SpellVisualID_1=_SV_MINE_DETONATION),
)

dud_blast_218942 = spell(
    id=218942, name='Dud Blast', school=School.FIRE, attributes=_ATTR0_ALLOW_CAST_WHILE_DEAD, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE,
    duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=_BLAST_POTENCY, potency_kind='direct',
                    rebase_exempt=True,  # a flat amount per item level (G8 A)
                    time_basis_ms=kit.PAYOUT_MS, implicit_target_a=_TARGET_DEST_DEST,
                    implicit_target_b=_TARGET_UNIT_DEST_AREA_ENEMY, radius_yards=_BLAST_RADIUS)],
    spell_icon_id=_ICON_BOMB,
    notes='Maraudon list, Dud Detonator: the blast, cast by the wearer (triggered, from its event queue) at the spot '
          'the mine lies on when the fuse runs out. Fire, base potency 36 only to each enemy (rebase exempt, T 1.5 s: '
          'about 96 at level 60 on the Heroic tier; G8 A), up to 5 enemies within 5 yd of the spot (TARGET_DEST_DEST / '
          'TARGET_UNIT_DEST_AREA_ENEMY, MaxTargets 5; sized for 3, the AoE trinket rule). '
          'spell_mara_item_dud_detonator_blast keeps enemies alive, attackable, in combat, not under a crowd control '
          'damage breaks, never player side, in sight of the spot (IGNORE_LINE_OF_SIGHT: the engine\'s check from the '
          'wearer is skipped, the sight is checked from the spot, Stockade m1), then the nearest 5. ALLOW_CAST_WHILE_'
          'DEAD: a mine dropped before the wearer died still goes off. The tier copies scale it. DefenseType MAGIC, '
          'ALWAYS_HIT, NO_REFLECTION, SUPPRESS_CASTER_PROCS (a blast\'s hit never drops another mine). No look of '
          'its own: the mine shows the explosion (218943), so nothing plays on the wearer.',
    raw_overrides=kit.payout_raw('Deals {pot1} Fire damage to up to ' f'{_BLAST_MAX_TARGETS} enemies in combat '
                                 'within $a1 yd.', attributes_ex2=kit.ATTR2_IGNORE_LINE_OF_SIGHT,
                                 MaxTargets=_BLAST_MAX_TARGETS),
)
scripted_by(dud_blast_218942, 'spell_mara_item_dud_detonator_blast')

dud_detonator_drop_218941 = spell(
    id=218941, name='Dud Detonator', school=School.FIRE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=_FUSE_MS,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_BOMB,
    notes='Maraudon list, Dud Detonator: the drop, cast by the wearer (triggered by 218940) on the enemy hit. A DUMMY '
          'on the enemy; its duration (1 s) is the fuse: spell_mara_item_dud_detonator_drop sets the mine (301380, a '
          'look) at the enemy\'s feet (its position at the hit: the mine stays where it fell), and the wearer\'s '
          'event queue, the fuse later, makes the mine show 218943 and casts the tier\'s 218942 at the spot, if the '
          'wearer is still on that map and instance (build LESSONS K1: nothing cast in a callback, guids stored, the '
          'mine found again). The tier copies run the same script (TierSpell gives the copy\'s blast); the 218940 '
          'tooltip shows the fuse ($218941d). SUPPRESS_CASTER_PROCS. DefenseType MAGIC, ALWAYS_HIT, NO_REFLECTION.',
    raw_overrides=kit.payout_raw('Drops a mine at the enemy\'s feet that blasts enemies in combat around it after $d.',
                                 SpellVisualID_1=0),
)
scripted_by(dud_detonator_drop_218941, 'spell_mara_item_dud_detonator_drop')

dud_detonator_218940 = kit.equip_aura(
    218940, 'Dud Detonator', School.FIRE, [_proc_trigger(dud_detonator_drop_218941.id)],
    'Your attacks and damaging spells have a chance to drop a mine at the target. After $218941d it blasts up to '
    f'{_BLAST_MAX_TARGETS} enemies in combat within $218942a1 yd for ' + pot_text(dud_blast_218942) + ' Fire damage.',
    _ICON_BOMB,
    'Maraudon list, Dud Detonator (Tinkerer Gizlock, new trinket, no primary, Crit, Proc Chance), the Equip (G9 A: '
    '"your attacks and damaging spells", a no-primary trinket serves casters too; the doc says "attacks"): a passive '
    'PROC_TRIGGER_SPELL aura that casts 218941 on the enemy hit. spell_proc: landed harmful magic and none class '
    'spells and melee and ranged swings and abilities (0x11154: Auto Shot, Shoot and Throw included; no periodic '
    'tick), damage type, hit phase (U12 A: a damage over time\'s application with no initial hit rolls nothing), '
    'normal or critical, 25%, 10 s internal cooldown (one mine every 13.1 s at 1.3 landed attacks a second, every 16 '
    's at 0.67 damaging casts a second). spell_mara_item_dud_detonator (the shared hit proc script): the wearer\'s own '
    'hit (never an item\'s spell), the enemy hit alive, attackable, in combat, not under a crowd control damage breaks '
    'and never player side; one roll per cast (an Arcane Explosion, a Multi-Shot or a cleave rolls for its first such '
    'enemy; Blizzard\'s ticks are triggered casts and roll nothing). Item auras get no Proc Chance. '
    'scale="budget": the copy carries its own drop, blast and proc row. Not the build\'s Hypertech Mines (their '
    'display 6271 and visuals stay the build\'s).',
    proc_type_mask=_ATTACKS_AND_DAMAGING_SPELLS, proc_chance=int(_DETONATOR_CHANCE),
)
_hit_proc(dud_detonator_218940, _ATTACKS_AND_DAMAGING_SPELLS, _DETONATOR_CHANCE, _DETONATOR_ICD_MS)
scripted_by(dud_detonator_218940, 'spell_mara_item_dud_detonator')

# =====================================================================================================================
# Princess Theradras

# --- Princess Theradras' Scepter 17766 (two-hand mace, Strength, Equip) ----------------------------------------------

wound_218956 = spell(
    id=218956, name='Wound', school=School.NORMAL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=_WOUND_MS,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=_WOUND_POTENCY, potency_kind='direct',
                    rebase_exempt=True,  # a flat amount per item level (G8 A)
                    time_basis_ms=kit.PAYOUT_MS, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY,
                    copy_floor={'normal': _WOUND_NORMAL_FLOOR}),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_RESISTANCE_PCT,
                    base_points=-(_WOUND_ARMOR_PCT + 1), misc_value=_ARMOR,
                    implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY,
                    potency_excluded='a percent armor cut (G12 A, G16 A): the same on every tier, never scaled')],
    spell_icon_id=_ICON_WOUND,
    notes='Maraudon list, Princess Theradras\' Scepter 17766: the Wound (G7 A: the stock 21961 rebuilt on potency in '
          'the same shape; G12 A: its armor cut a percent), cast by the wearer (triggered by 218955) on the enemy hit. '
          'Effect 1: Physical, base potency 155 only (rebase exempt, T 1.5 s: about 415 at level 60 on the Heroic '
          'tier before armor; G8 A); armor applies (a direct Physical hit, no bleed mechanic: '
          'Unit::IsDamageReducedByArmor); the tier copies scale it; Normal floor 82 (G3 A: 160 at level 48, 21961\'s '
          '160). Effect 2: armor -5% for 30 s (MOD_RESISTANCE_PCT on armor, BasePoints -6 + DieSides 1), the same on '
          'every tier (potency_excluded keeps the copies from scaling a stat aura\'s amount). One per target: the '
          'same tier\'s Wound from any wearer refreshes it (Aura::CanStackWith: a non-periodic aura of the same spell '
          'from another caster does not stack); different tiers are different spells and both apply. Stacking: no '
          'spell_group row, so it stacks with Sunder Armor, Expose Armor and Faerie Fire (each a MOD_RESISTANCE_PCT '
          'aura; TOTAL_PCT modifiers multiply: 20% Sunder and this 5% cut 24% of the armor, not 25%). No dispel type '
          '(21961\'s). DefenseType MELEE (a weapon\'s hit: melee crit, Versatility); a direct melee class hit passes '
          'Unit::CalculateSpellDamageTaken, so it would consume the Haunted set\'s Haunting Mark: '
          'MaraudonItems::IsItemSpell is the skip INT adds to haunted_set_bonuses.cpp. ALWAYS_HIT, NO_REFLECTION, '
          'SUPPRESS_CASTER_PROCS. Look: stock Wound 21961 (SV 121, icon 245). The stock 21961 is not touched.',
    raw_overrides=kit.payout_raw('Wounds the enemy for {pot1} Physical damage and lowers its armor by $s2% for $d.',
                                 'Armor lowered by $s2%.', defense=kit.DMG_CLASS_MELEE, SpellVisualID_1=_SV_WOUND),
)

princess_theradras_scepter_218955 = kit.equip_aura(
    218955, "Princess Theradras' Scepter", School.NORMAL, [_proc_trigger(wound_218956.id)],
    'Your melee hits have a chance to wound the target for ' + pot_text(wound_218956)
    + ' Physical damage and lower its armor by $218956s2% for $218956d.',
    _ICON_WOUND,
    'Maraudon list, Princess Theradras\' Scepter 17766 (Princess Theradras, two-hand mace, Strength), the new Equip '
    '(G7 A: the stock Chance on hit 21961 rebuilt; G12 A): a passive PROC_TRIGGER_SPELL aura that casts 218956 on the '
    'enemy hit. spell_proc: landed melee swings and melee abilities (0x14; ranged excluded), damage type, hit phase, '
    'normal or critical, 20%, 10 s internal cooldown (a flat chance, not the stock 1 proc a minute: one Wound every '
    '13.8 s, about 30 damage a second before armor; the armor cut up all the time). '
    'spell_mara_item_princess_theradras_scepter (the shared hit proc script): one roll per cast, the payout rule. '
    'Item auras get no Proc Chance. The stock 21961 is not touched: the item simply drops its slot. scale="budget": '
    'the copy carries its own Wound and proc row.',
    proc_type_mask=kit.MELEE_HITS, proc_chance=int(_SCEPTER_CHANCE),
)
_hit_proc(princess_theradras_scepter_218955, kit.MELEE_HITS, _SCEPTER_CHANCE, _SCEPTER_ICD_MS)
scripted_by(princess_theradras_scepter_218955, 'spell_mara_item_princess_theradras_scepter')
