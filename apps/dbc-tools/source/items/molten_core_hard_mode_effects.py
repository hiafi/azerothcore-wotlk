"""
The Molten Core hard mode item effects (the Molten Core gear stage, HM; HANDOFF sections 20 and 22; designer text:
docs/dungeons/molten-core-rework.md ## Loot, "Hard mode: Ragnaros" and "Hard mode: Hydraxian Waterlords"). The items
are molten_core_hard_mode.py; the list effects are molten_core_effects.py (FX).

Designer text, quoted:
  Splitting Blow               "Equip: your hits have a chance to split, striking two other enemies near the target for
                               Fire damage." (G12 A: the split strikes the target too.)
  Living Meteor                "Equip: your hits have a chance to call a Living Meteor onto the target for Fire damage
                               within 8 yd of it."
  Brand of the Seven Runes     "Use: for 20 sec each spell you cast lights a rune, raising your Intellect; stacks to 7.
                               2 min cooldown."
  Heart of the Living Flame    "Use: for 15 sec your direct heals leave a Living Flame on the target that heals again
                               after 3 sec. 2 min cooldown."
  Cooled Magma Heart           "Use: a Lava Shield absorbs damage for 10 sec and burns enemies that strike you. 2 min
                               cooldown."
  Mantle of the Seven Brands   "Equip: your damaging spells have a chance to burn a brand into the target for Fire
                               damage over 7 sec."
  Purging Flame Signet         "Equip: using an ability with a cooldown of 1 min or longer raises your Proc Chance for
                               10 sec." (Q18 A: the wearer's own spells and racials with a base cooldown of 60 sec or
                               more; item Uses excluded. HM-Q1 C, user 2026-12-22: at most once every 60 sec.)
  Tidecarver                   "Equip: after you dodge or parry, your next hit also splashes the target for Frost
                               damage." (Q19 A: sized on a tank's damage.)
  Frozen Ember                 "Equip: your critical strikes have a chance to deal Frost damage to the target."
  Waterlord's Scepter          "Equip: your damaging spells have a chance to send a water bolt at the target for Frost
                               damage."
  Mantle of the Rising Tide    "Equip: your heals have a chance to wash over the target and heal the lowest ally within
                               10 yd of it."
  Pearl of Quenched Embers     "Equip: taking Fire damage shields you against the next Fire damage, at most once every
                               30 sec."
  Bracers of the Seven Embers  "Equip: falling below 35% health raises your Dodge for 10 sec, at most once a minute."
  Wrath of the Firelord        "Equip: your damaging spells have a chance to loose a Wrath of Ragnaros, a Fire burst on
                               the target and enemies within 6 yd of it."
  Cauterizing Ember            "Equip: healing a target below 35% health has a chance to cauterize it, a shield against
                               the next damage it takes."

Every item sits on the one-tier `raid_t1_hard_mode` ladder (81 Epic), so its effects are declared flat at 81: no
`scale=`, no copies, and a script casts the base ids. Numbers on potency (G7): damage is a flat number per item level
(base potency only, rebase exempt, no spell or attack power); heals and the healer's absorb on spell power potency
(heal kind, not rebase exempt); the tank's absorbs (the Lava Shield, the Pearl's shield) on base potency (rebase
exempt); percents, ratings and durations unscaled. The scripts are modules/mod-dungeon-bosses
src/MoltenCore/hard_mode_items.cpp (ids mirrored in MoltenCoreHardModeItemsLogic.h, script names `spell_mc_item_<name>`;
the shared rules MoltenCoreItemsCommon.h and the engine glue MoltenCoreItemsEngine.h, both FX's). No helper creature.

Ids: the `molten_core_items` reservation (source/ids.yaml), HM slice 224680-224759; this file 224680-224712,
224713-224759 spare.

  Ragnaros
  224680  Splitting Blow           Equip: PROC_TRIGGER_SPELL -> 224681. Landed melee and ranged swings and abilities
                                   (0x154), damage type, hit phase, 20%, 6 sec internal cooldown.
                                   spell_mc_item_hm_enemy_hit: the wearer's own hit on an enemy a payout may reach, one
                                   roll per cast.
  224681  Splitting Blow           Fire, base potency 215 direct, on the enemy hit and the enemies within 8 yd of it;
                                   spell_mc_item_hm_area_payout keeps the target first, then the nearest that hold, at
                                   most MaxTargets 3 (the target and 2 others).
  224682  Living Meteor            Equip: as Splitting Blow's, 20%, 8 sec internal cooldown -> 224683.
  224683  Living Meteor            Fire, base potency 258 direct, the enemy hit and the enemies within 8 yd,
                                   MaxTargets 5.
  224684  Brand of the Seven Runes Use (2 min, off the GCD): 20 sec on the wearer, a DUMMY aura whose cast-phase proc
                                   row (0x15510, every spell class) reaches spell_mc_item_brand_of_the_seven_runes: the
                                   wearer's own cast (never an item's), once per cast, adds a stack of 224685 and pins
                                   its time to what the Use has left.
  224685  Burning Rune             +25 Intellect a stack, up to 7 stacks, 20 sec.
  224686  Heart of the Living      Use (2 min, off the GCD): 15 sec on the wearer, PROC_TRIGGER_SPELL -> 224687. Landed
          Flame                    direct heals (0x4400, heal type, hit phase), 100%. spell_mc_item_heart_of_the_living_
                                   flame: the wearer's own helpful cast on an ally the payout may reach, once per cast.
  224687  Living Flame             a heal over time on the healed ally, one tick after 3 sec, spell power potency 14.3
                                   (heal_periodic). One per ally and wearer: a new flame refreshes it.
  224688  Cooled Magma Heart       Use (2 min, off the GCD): 10 sec on the wearer, effect 1 PROC_TRIGGER_SPELL -> 224690
                                   on taken melee and ranged hits (0x2A8), 100%, 1 sec internal cooldown; effect 2
                                   TRIGGER_SPELL 224689 on the wearer. Pure data.
  224689  Lava Shield              10 sec on the wearer, SCHOOL_ABSORB every school, base potency 314 (absorb).
  224690  Lava Burn                Fire, base potency 72 direct, at the attacker.
  Hydraxian Waterlords
  224691  Mantle of the Seven      Equip: PROC_TRIGGER_SPELL -> 224692. Landed harmful magic and none class spells
          Brands                   (0x11000), damage type, hit phase, 15%, 7 sec internal cooldown. Pure data.
  224692  Searing Brand            Fire damage over time, base potency 104 a tick, a tick every sec for 7 sec.
  224693  Purging Flame Signet     Equip: a passive DUMMY aura, effect 1 amount 60 = the base cooldown threshold in sec;
                                   a cast-phase proc row (0x15510). spell_mc_item_purging_flame_signet: the wearer's own
                                   cast (never an item's) of a spell whose base cooldown (the larger of its recovery and
                                   category recovery, before Cooldown Haste) is 60 sec or more; then 224694. The proc
                                   row carries a 60 sec internal cooldown (HM-Q1 C): the engine starts it only after
                                   the script accepted the cast, so a short cooldown spell never spends it.
  224694  Purging Flame            10 sec on the wearer, +185 Proc Chance rating (MOD_RATING, CR_PROC_CHANCE 11); a new
                                   cast refreshes it.
  224695  Tidecarver               Equip: PROC_TRIGGER_SPELL -> 224696 on taken melee hits (0x28) that were dodged or
                                   parried (HitMask 0x30), 100%, 3 sec internal cooldown. Pure data.
  224696  Carving Tide             10 sec on the wearer, one charge: PROC_TRIGGER_SPELL -> 224697 on the wearer's next
                                   landed melee swing or ability (0x14, damage type, hit phase).
  224697  Tidesplash               Frost, base potency 66 direct, on the enemy hit.
  224698  Frozen Ember             Equip: PROC_TRIGGER_SPELL -> 224699. Landed critical melee and ranged swings and
                                   abilities (0x154, HitMask 0x2), 50%, 6 sec internal cooldown. Pure data.
  224699  Frozen Ember             Frost, base potency 265 direct, on the enemy crit.
  224700  Waterlord's Scepter      Equip: PROC_TRIGGER_SPELL -> 224701. Landed damaging spells (0x11000), 15%, 10 sec
                                   internal cooldown. Pure data.
  224701  Water Bolt               Frost, base potency 435 direct, on the enemy hit.
  224702  Mantle of the Rising     Equip: PROC_TRIGGER_SPELL -> 224703. Landed heals (0x4400, heal type, hit phase),
          Tide                     15%, 8 sec internal cooldown. spell_mc_item_mantle_of_the_rising_tide: the helpful
                                   rule, once per cast; after the data's heal on the target, the same heal on the group
                                   or raid member within 10 yd of the target with the lowest health percent (injured,
                                   in sight).
  224703  Rising Tide              a heal, spell power potency 21.5 (heal).
  224704  Pearl of Quenched Embers Equip: PROC_TRIGGER_SPELL -> 224705 on any damage taken (0x100000) of the Fire
                                   school, TRIGGERED_CAN_PROC, 100%, 30 sec internal cooldown, no phase mask. Pure data.
  224705  Quenched Ember           30 sec on the wearer, SCHOOL_ABSORB Fire only, base potency 235 (absorb);
                                   spell_mc_item_one_hit_shield: the first Fire hit it soaks ends it.
  224706  Bracers of the Seven     Equip: a passive DUMMY aura, effect 1 amount 35 = the health threshold in percent;
          Embers                   any damage taken, TRIGGERED_CAN_PROC, 100%, no phase mask.
                                   spell_mc_item_bracers_of_the_seven_embers: the wearer alive below 35% after the hit
                                   and no 224708; then 224708 and 224707.
  224707  Seven Embers             10 sec on the wearer, +130 Dodge rating (MOD_RATING, CR_DODGE 2).
  224708  Embers Spent             60 sec on the wearer: the visible lockout ("at most once a minute").
  224709  Wrath of the Firelord    Equip: as Splitting Blow's on landed damaging spells (0x11000), 15%, 10 sec internal
                                   cooldown -> 224710.
  224710  Wrath of Ragnaros        Fire, base potency 435 direct, the enemy hit and the enemies within 6 yd,
                                   MaxTargets 5.
  224711  Cauterizing Ember        Equip: effect 1 PROC_TRIGGER_SPELL -> 224712, effect 2 DUMMY amount 35 = the health
                                   threshold. Landed heals (0x4400, heal type, hit phase), 50%, 20 sec internal
                                   cooldown. spell_mc_item_cauterizing_ember: the helpful rule, the ally below 35%
                                   before the heal landed, once per cast.
  224712  Cauterize                10 sec on the ally, SCHOOL_ABSORB every school, spell power potency 83.5 (absorb);
                                   spell_mc_item_cauterize adds the spell power part and ends it after the first hit.
  224713-224759  spare

**Sizing** (HANDOFF section 22; the Zul'Gurub G-1 C method): an effect is worth HARD_MODE_EFFECT_BUDGET (1.5) times the
stat budget the 0.7 effect discount took off its item: 0.3 x S x 0.1% of output a point, S the item's full stat
points at 81 Epic (48 on a 0.5625 slot: trinkets, the cloak, the wrist, the one-hand weapons, the thrown; 63 on the
0.75 shoulder; 69 on the ring and the neck). Output 2,700 DPS (2,025 for a tank: 75%), 4,000 HPS; a stat buff averages
0.3 x S x 1.5 points. Attempts: 1.3 landed melee or ranged attacks a second, 2/3 casts a second for casters and healers,
a 25% crit chance (Frozen Ember), a fifth of heals on an ally below 35% (Cauterizing Ember). Cycle = internal cooldown +
1 / (chance x attempts). Potency at level 60 (lib/potency.py): a rebase exempt base point is 2.675 a direct hit (T 1.5
sec, the average), 1.783 a 1 sec tick, 10.59 an absorb; a spell power heal point at 1,160 spell power is about 36.2 (T
1.5 sec), a 3 sec heal tick about 72.3, an absorb point about 36.2.
- Splitting Blow: every 6 + 1 / (0.2 x 1.3) = 9.85 sec, about 575 on the target (potency 215): 58.4 DPS; the two others
  are a bonus.
- Living Meteor: every 8 + 3.85 = 11.85 sec, about 690 (potency 258): 58.2 DPS on one target.
- Brand of the Seven Runes: 7 runes in about 10.5 sec of casting, about 5.2 runes held over the 20 sec, every 2 min:
  25 x 5.2 x 20 / 120 = about 21.5 Intellect on average (21.6 asked).
- Heart of the Living Flame: about 10 heals in 15 sec, a flame of about 1,035 each (potency 14.3), every 2 min: 86 HPS.
- Cooled Magma Heart: 21.6 points of a tank's 2,025: 43.7 a second, 5,250 a Use; the shield about 3,325 (potency 314,
  the HANDOFF's start) and ten burns of about 193 (potency 72, one a second while struck): 5,255.
- Mantle of the Seven Brands: every 7 + 1 / (0.15 x 2/3) = 17 sec, 7 ticks of about 185 (potency 104): 76.4 DPS.
- Purging Flame Signet: 31.05 points, a qualifying cast at most once a minute (the 60 sec internal cooldown, HM-Q1 C),
  10 sec: +185 Proc Chance rating (46% at 4 rating a 1%; HM-Q1 in the STAGE-HM report).
- Tidecarver: every 3 sec plus about a second for the avoid and the next swing, about 177 (potency 66): 44 DPS (Q19 A).
- Frozen Ember: every 6 + 1 / (0.5 x 1.3 x 0.25) = 12.15 sec, about 709 (potency 265): 58.3 DPS.
- Waterlord's Scepter: every 10 + 1 / (0.15 x 2/3) = 20 sec, about 1,164 (potency 435): 58.2 DPS.
- Mantle of the Rising Tide: every 8 + 10 = 18 sec, two heals of about 778 (potency 21.5): 86.4 HPS.
- Pearl of Quenched Embers: 31.05 points of 2,700, 83.8 a second: about 2,490 a shield (potency 235) every 30 sec,
  valued as fully spent (HM-Q2).
- Bracers of the Seven Embers: 21.6 points over a 60 sec lockout and 10 sec: +130 Dodge rating.
- Wrath of the Firelord: every 20 sec, about 1,164 (potency 435): 58.2 DPS on one target; the others a bonus.
- Cauterizing Ember: every 20 + 1 / (0.5 x 2/3 x 0.2) = 35 sec, about 3,020 (potency 83.5): 86.3 HPS if spent.
lib/test_molten_core_hard_mode_items.py recomputes every one from the data and holds it within 10% of its target.

Rules (HANDOFF sections 12.4 and 14): damage reaches enemies already engaged with the wearer or its group, never a
player side unit or one under a crowd control damage breaks; the area payouts see each enemy from their spot and keep
the target first, then the nearest (FX's PickArea); a scripted proc rolls once per cast (CastStamp, filters first,
then the roll); data procs roll per target hit (Q13 B caveat, the internal cooldowns throttle them); every payout
carries SUPPRESS_CASTER_PROCS and none feeds a proc; item auras get no Proc Chance; the Uses keep their 2 min, off the
GCD, and carry an APPLY_AURA effect on the wearer (positive, so bots press them). Name twins (allowed; nothing shared):
Living Meteor, Wrath of Ragnaros (Ragnaros's 20566 is the look), Cauterize (the list's Cauterizing Band payout 224627
and the stock 60211), Lava Shield, Lava Burn, Water Bolt, Rising Tide. None of the looks were checked in game.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import pot_text, procs_on, scripted_by, spell

from source.items import dps_trinket_kit as kit

# Implicit targets (SharedDefines.h Targets) the kit does not name
_TARGET_UNIT_TARGET_ALLY = 21
_TARGET_UNIT_DEST_AREA_ENEMY = 16
_TARGET_DEST_TARGET_ENEMY = 53

_ATTR0_NO_IMMUNITIES = 0x20000000
_ATTR0_NO_AURA_CANCEL = 0x80000000
_SCHOOL_MASK_ALL = 127
_SCHOOL_MASK_FIRE = 4
_STAT_INTELLECT = 3
_DODGE_RATING_MASK = 1 << 2          # CR_DODGE (Unit.h)
_PROC_CHANCE_RATING_MASK = 1 << 11   # CR_PROC_CHANCE (Unit.h, custom: was CR_HIT_TAKEN_MELEE)

# spell_proc (SpellMgr.h) the kit does not name
_PROC_FLAG_TAKEN_MELEE_AUTO_ATTACK = 0x00000008
_PROC_FLAG_TAKEN_SPELL_MELEE_DMG_CLASS = 0x00000020
_PROC_FLAG_TAKEN_RANGED_AUTO_ATTACK = 0x00000080
_PROC_FLAG_TAKEN_SPELL_RANGED_DMG_CLASS = 0x00000200
_PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS = 0x00000400
_PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS = 0x00004000
_PROC_FLAG_TAKEN_DAMAGE = 0x00100000
_PROC_SPELL_TYPE_HEAL = 0x2
_PROC_SPELL_TYPE_MASK_ALL = 0x7
_PROC_SPELL_PHASE_CAST = 0x1
_PROC_HIT_DODGE = 0x10
_PROC_HIT_PARRY = 0x20

_TAKEN_MELEE = _PROC_FLAG_TAKEN_MELEE_AUTO_ATTACK | _PROC_FLAG_TAKEN_SPELL_MELEE_DMG_CLASS                   # 0x28
_STRUCK = _TAKEN_MELEE | _PROC_FLAG_TAKEN_RANGED_AUTO_ATTACK | _PROC_FLAG_TAKEN_SPELL_RANGED_DMG_CLASS      # 0x2A8
# "your heals" (HANDOFF 12.4): landed positive magic and none class spells with a heal (no periodic tick).
_HEALS = _PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS | _PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS                 # 0x4400
# "each spell you cast" and "using an ability": every done spell class, read at the cast phase (once per cast).
_EVERY_CAST = (kit.PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS | kit.PROC_FLAG_DONE_SPELL_RANGED_DMG_CLASS | _HEALS
               | kit.HARMFUL_SPELLS)                                                                        # 0x15510

# Stock looks and icons, read from the client Spell.dbc by spell 2026-12-22 (none checked in game yet).
_SV_FIERY_WEAPON = 2519          # Fiery Weapon 13897's fire hit (Splitting Blow)
_ICON_HAND_OF_RAGNAROS = 12      # Hand of Ragnaros 19780
_SV_METEOR = 7479                # Meteor 24340
_ICON_METEOR = 184               # Meteor 24340
_SV_MOLTEN_ARMOR = 7757          # Molten Armor 30482 (the runes)
_ICON_MOLTEN_ARMOR = 2307        # Molten Armor 30482
_ICON_RAGNAROS_EMERGE = 876      # Ragnaros Emerge 20568 (the Heart's Use)
_SV_CAUTERIZE = 12765            # Cauterize 60211 (the Living Flame)
_ICON_CAUTERIZE = 1930           # Cauterize 60211
_SV_FIRE_SHIELD = 289            # Fire Shield 134 (the Lava Shield)
_ICON_FIRE_SHIELD = 31           # Fire Shield 134
_SV_LAVA_BURN = 4326             # Lava Burn 54251
_ICON_LAVA_BURN = 937            # Lava Burn 54251
_SV_FLAME_SHOCK = 3445           # Flame Shock 8050 (the brand)
_ICON_FLAME_SHOCK = 678          # Flame Shock 8050
_SV_ELEMENTAL_MASTERY = 290      # Elemental Mastery 16166 (the Signet's raise)
_ICON_ELEMENTAL_MASTERY = 117    # Elemental Mastery 16166
_ICON_RIPTIDE_WATER = 560        # Riptide 22419 (Tidecarver's armed tide)
_SV_FROST_SHOCK = 144            # Frost Shock 8056 (the splash)
_ICON_FROST_SHOCK = 976          # Frost Shock 8056
_SV_ICE_LANCE = 7906             # Ice Lance 30455 (Frozen Ember's shard)
_ICON_ICE_LANCE = 186            # Ice Lance 30455
_ICE_LANCE_SPEED = 38.0          # 30455's missile speed
_SV_WATER_BOLT = 7774            # Water Bolt 31012
_ICON_WATER_BOLT = 176           # Water Bolt 31012
_WATER_BOLT_SPEED = 28.0         # 31012's missile speed
_SV_RIPTIDE = 12994              # Riptide 61295 (the Rising Tide's heal)
_ICON_RIPTIDE = 3786             # Riptide 61295
_SV_WATER_SHIELD = 7358          # Water Shield 24398 (the Pearl's shield)
_ICON_WATER_SHIELD = 2287        # Water Shield 24398
_ICON_MOLTEN_ARMOR_EMBERS = 1599  # Molten Armor 35915 (the Bracers' raise)
_ICON_FLAME_BUFFET = 2128        # Flame Buffet 64016 (the Bracers' lockout)
_SV_WRATH_OF_RAGNAROS = 143      # Wrath of Ragnaros 20566 (the doc names it)
_ICON_WRATH_OF_RAGNAROS = 816    # Wrath of Ragnaros 20566
_SV_FIRE_WARD = 290              # Fire Ward 543 (the Cauterize shield)
_ICON_FIRE_WARD = 16             # Fire Ward 543

# G-1 C (Zul'Gurub, user 2026-12-03): every hard mode effect is worth 1.5 times the stat budget its 0.7 discount
# removed (module docstring, Sizing).
HARD_MODE_EFFECT_BUDGET = 1.5

_USE_COOLDOWN_MS = kit.ITEM_USE_COOLDOWN_MS   # the doc: "2 min cooldown"
# Splitting Blow (G12 A)
_SPLIT_CHANCE, _SPLIT_ICD_MS = 20.0, 6000
_SPLIT_POTENCY = 215.0          # direct, flat: about 575 at level 60
_SPLIT_RADIUS, _SPLIT_TARGETS = 8.0, 3      # the target and two others
# Living Meteor
_METEOR_CHANCE, _METEOR_ICD_MS = 20.0, 8000
_METEOR_POTENCY = 258.0         # about 690
_METEOR_RADIUS, _METEOR_TARGETS = 8.0, 5    # the doc: "within 8 yd of it"; cap 5 (HANDOFF 12.4)
# Brand of the Seven Runes
_BRAND_MS = 20000               # the doc: "for 20 sec"
_RUNE_INTELLECT = 25
_RUNE_STACKS = 7                # the doc: "stacks to 7"
# Heart of the Living Flame
_HEART_MS = 15000               # the doc: "for 15 sec"
_FLAME_MS = 3000                # the doc: "heals again after 3 sec"
_FLAME_POTENCY = 14.3           # spell power, a 3 sec tick: about 1,035 at 1,160 spell power
# Cooled Magma Heart
_MAGMA_MS = 10000               # the doc: "for 10 sec"
_SHIELD_POTENCY = 314.0         # absorb, flat: about 3,325 (the HANDOFF's start)
_BURN_ICD_MS = 1000
_BURN_POTENCY = 72.0            # about 193 a burn
# Mantle of the Seven Brands
_BRANDS_CHANCE, _BRANDS_ICD_MS = 15.0, 7000
_SEARING_MS, _SEARING_TICK_MS = 7000, 1000  # the doc: "over 7 sec"; HANDOFF: 1 sec ticks
_SEARING_POTENCY = 104.0        # a tick, flat: about 185
# Purging Flame Signet (Q18 A)
_SIGNET_THRESHOLD_S = 60        # the doc: "a cooldown of 1 min or longer"
_SIGNET_ICD_MS = 60000          # HM-Q1 C (user 2026-12-22): at most once every 60 sec; equals the threshold
_PURGING_MS = 10000             # the doc: "for 10 sec"
_PURGING_RATING = 185           # module docstring, Sizing
# Tidecarver (Q19 A)
_TIDE_ICD_MS = 3000
_TIDE_MS = 10000                # the armed tide waits up to 10 sec for the next hit
_SPLASH_POTENCY = 66.0          # about 177
# Frozen Ember
_EMBER_CHANCE, _EMBER_ICD_MS = 50.0, 6000
_EMBER_POTENCY = 265.0          # about 709
# Waterlord's Scepter
_SCEPTER_CHANCE, _SCEPTER_ICD_MS = 15.0, 10000
_WATER_BOLT_POTENCY = 435.0     # about 1,164
# Mantle of the Rising Tide
_TIDE_HEAL_CHANCE, _TIDE_HEAL_ICD_MS = 15.0, 8000
_RISING_TIDE_POTENCY = 21.5     # spell power: about 778 at 1,160 spell power
_RISING_TIDE_RADIUS = 10.0      # the doc: "within 10 yd of it"
# Pearl of Quenched Embers
_PEARL_ICD_MS = 30000           # the doc: "at most once every 30 sec"
_QUENCHED_MS = 30000
_QUENCHED_POTENCY = 235.0       # absorb, flat: about 2,490
# Bracers of the Seven Embers
_EMBERS_THRESHOLD_PCT = 35      # the doc: "below 35% health"
_EMBERS_MS = 10000              # the doc: "for 10 sec"
_EMBERS_RATING = 130            # module docstring, Sizing
_EMBERS_LOCKOUT_MS = 60000      # the doc: "at most once a minute"
# Wrath of the Firelord
_WRATH_CHANCE, _WRATH_ICD_MS = 15.0, 10000
_WRATH_POTENCY = 435.0          # about 1,164
_WRATH_RADIUS, _WRATH_TARGETS = 6.0, 5      # the doc: "within 6 yd of it"; cap 5 (HANDOFF 12.4)
# Cauterizing Ember
_CAUTERIZE_CHANCE, _CAUTERIZE_ICD_MS = 50.0, 20000
_CAUTERIZE_THRESHOLD_PCT = 35   # the doc: "below 35% health"
_CAUTERIZE_MS = 10000
_CAUTERIZE_POTENCY = 83.5       # spell power (absorb): about 3,020 at 1,160 spell power


def _proc_trigger(trigger_spell: int) -> Effect:
    """A PROC_TRIGGER_SPELL aura on the wearer: the engine casts `trigger_spell` at the proc's target (the enemy hit,
    the ally healed; the attacker for a taken proc)."""
    return Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=trigger_spell,
                  implicit_target_a=kit.TARGET_UNIT_CASTER)


def _dummy(amount: int) -> Effect:
    """A DUMMY aura on the wearer whose amount is `amount` (BasePoints + the 1 of the die)."""
    return Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=amount - 1,
                  implicit_target_a=kit.TARGET_UNIT_CASTER)


def _hit_proc(aura, flags: int, chance: float, cooldown_ms: int, hit_mask: int = kit.PROC_HIT_NORMAL_OR_CRITICAL,
              charges: int = 0):
    """A landed hit proc row: `flags`, damage type, hit phase, `hit_mask`, a flat chance, an internal cooldown."""
    procs_on(aura, proc_flags=flags, spell_type_mask=kit.PROC_SPELL_TYPE_DAMAGE,
             spell_phase_mask=kit.PROC_SPELL_PHASE_HIT, hit_mask=hit_mask, chance=chance, cooldown_ms=cooldown_ms,
             charges=charges)


def _heal_proc(aura, chance: float, cooldown_ms: int):
    """A landed heal proc row ("your heals", "your direct heals"): 0x4400, heal type, hit phase."""
    procs_on(aura, proc_flags=_HEALS, spell_type_mask=_PROC_SPELL_TYPE_HEAL, spell_phase_mask=kit.PROC_SPELL_PHASE_HIT,
             hit_mask=kit.PROC_HIT_NORMAL_OR_CRITICAL, chance=chance, cooldown_ms=cooldown_ms)


def _cast_proc(aura, cooldown_ms: int = 0):
    """A cast-phase proc row on every done spell class (once per cast), 100%, an internal cooldown only if given (the
    engine starts it after the script's check passed, so a cast the script refuses never spends it)."""
    procs_on(aura, proc_flags=_EVERY_CAST, spell_type_mask=_PROC_SPELL_TYPE_MASK_ALL,
             spell_phase_mask=_PROC_SPELL_PHASE_CAST, chance=100.0, cooldown_ms=cooldown_ms)


def _direct(spell_id: int, name: str, school: int, potency: float, desc: str, sv: int, icon: int, notes: str, *,
            area: tuple | None = None, speed: float = 0.0) -> object:
    """A direct damage payout on base potency only (G7: a flat amount per item level, rebase exempt). `area` =
    (radius, max targets): the enemies around the enemy hit (targets 53 / 16), line of sight from the spot checked by
    the script, so the engine's check from the wearer is off."""
    if area is None:
        targets = {'implicit_target_a': kit.TARGET_UNIT_TARGET_ENEMY}
        more = {}
        attributes_ex2 = 0
    else:
        targets = {'implicit_target_a': _TARGET_DEST_TARGET_ENEMY, 'implicit_target_b': _TARGET_UNIT_DEST_AREA_ENEMY,
                   'radius_yards': area[0]}
        more = {'MaxTargets': area[1]}
        attributes_ex2 = kit.ATTR2_IGNORE_LINE_OF_SIGHT
    if speed:
        more['Speed'] = speed
    return spell(
        id=spell_id, name=name, school=school, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=potency, potency_kind='direct',
                        rebase_exempt=True,  # a flat amount per item level (G7)
                        time_basis_ms=kit.PAYOUT_MS, **targets)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit.payout_raw(desc, attributes_ex2=attributes_ex2, SpellVisualID_1=sv, **more),
    )


def _buff(spell_id: int, name: str, school: int, duration_ms: int, effect: Effect, icon: int, desc: str,
          aura_desc: str, notes: str, *, sv: int = 0, **more) -> object:
    """A visible buff on the wearer (triggered by an Equip or a Use)."""
    return spell(
        id=spell_id, name=name, school=school, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=duration_ms, effects=[effect], spell_icon_id=icon,
        notes=notes,
        raw_overrides=kit.raw(desc, aura_desc, spell_level=1, SpellVisualID_1=sv,
                              AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, **more),
    )


def _rating(mask: int, amount: int) -> Effect:
    return Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_RATING, base_points=amount - 1, misc_value=mask,
                  implicit_target_a=kit.TARGET_UNIT_CASTER)


_ENEMY_HIT_NOTES = (
    'spell_mc_item_hm_enemy_hit: the wearer\'s own hit (never an item\'s spell), the enemy hit alive, attackable, '
    'engaged with the wearer or its group, not under a crowd control damage breaks and never player side; then one '
    'roll per cast (a cleave or a Multi-Shot rolls for its first enemy that passes; a periodic tick or a triggered '
    'spell never reaches the row). The engine checks the internal cooldown before the script and rolls the chance '
    'after it. Item auras get no Proc Chance. Bots: passive.')

_AREA_NOTES = (
    'spell_mc_item_hm_area_payout (OnObjectAreaTargetSelect, FX\'s FilterArea): of the enemies around the enemy hit, '
    'only those a payout may reach (alive, engaged with the wearer or its group, no breakable crowd control, never '
    'player side) and that the spot can see; the enemy hit first, then the nearest, at most MaxTargets (the cap, '
    'data). IGNORE_LINE_OF_SIGHT: the script checks the sight from the spot instead of the wearer\'s. Each kept enemy '
    'takes the full hit (the extra targets are a bonus; the sizing counts the target alone). DefenseType MAGIC, '
    'ALWAYS_HIT, NO_REFLECTION, SUPPRESS_CASTER_PROCS (it never procs an item, this one included). Range 100: a '
    'triggered cast still checks range.')

# =====================================================================================================================
# Hard mode: Ragnaros

# --- Splitting Blow (trinket, Strength, Proc Chance) -----------------------------------------------------------------

splitting_blow_strike_224681 = _direct(
    224681, 'Splitting Blow', School.FIRE, _SPLIT_POTENCY,
    'Strikes the target and up to $i enemies near it in all for {pot1} Fire damage each.',
    _SV_FIERY_WEAPON, _ICON_HAND_OF_RAGNAROS,
    'Molten Core hard mode, Splitting Blow: the split, cast by the wearer (triggered by 224680) at the enemy hit. '
    'Fire, base potency 215 only (rebase exempt, T 1.5 s: about 575 at level 60; G7), targets 53 / 16 (the enemy '
    'hit\'s spot, then the enemies within 8 yd of it), MaxTargets 3: G12 A, the target and up to two others. '
    + _AREA_NOTES + ' Look: stock Fiery Weapon 13897\'s fire hit (SV 2519), Hand of Ragnaros\'s icon 12.',
    area=(_SPLIT_RADIUS, _SPLIT_TARGETS))
scripted_by(splitting_blow_strike_224681, 'spell_mc_item_hm_area_payout')

splitting_blow_224680 = kit.equip_aura(
    224680, 'Splitting Blow', School.FIRE, [_proc_trigger(splitting_blow_strike_224681.id)],
    'Your melee and ranged attacks have a chance to split, striking the target and up to two other enemies near it '
    'for ' + pot_text(splitting_blow_strike_224681) + ' Fire damage each.',
    _ICON_HAND_OF_RAGNAROS,
    'Molten Core hard mode, Splitting Blow (Ragnaros; trinket, Strength, Proc Chance), the Equip: a passive '
    'PROC_TRIGGER_SPELL aura that casts 224681 at the enemy hit. spell_proc: landed melee and ranged swings and '
    'abilities (0x154: "your hits"), damage type, hit phase, normal or critical, 20%, 6 s internal cooldown (one split '
    'every 9.85 s at 1.3 landed attacks a second). ' + _ENEMY_HIT_NOTES,
    proc_type_mask=kit.WEAPON_HITS, proc_chance=int(_SPLIT_CHANCE),
)
_hit_proc(splitting_blow_224680, kit.WEAPON_HITS, _SPLIT_CHANCE, _SPLIT_ICD_MS)
scripted_by(splitting_blow_224680, 'spell_mc_item_hm_enemy_hit')

# --- Living Meteor (trinket, Agility, Mastery) -----------------------------------------------------------------------

living_meteor_impact_224683 = _direct(
    224683, 'Living Meteor', School.FIRE, _METEOR_POTENCY,
    'Calls a Living Meteor onto the target, dealing {pot1} Fire damage to it and up to $i enemies within $a1 yd of it '
    'in all.',
    _SV_METEOR, _ICON_METEOR,
    'Molten Core hard mode, Living Meteor: the meteor, cast by the wearer (triggered by 224682) at the enemy hit. '
    'Fire, base potency 258 only (rebase exempt, T 1.5 s: about 690 at level 60; G7), targets 53 / 16 (the enemy '
    'hit\'s spot, then the enemies within 8 yd of it), MaxTargets 5 (HANDOFF 12.4). ' + _AREA_NOTES
    + ' A name twin of nothing in 3.3.5 (Living Meteor is a later Ragnaros\'s). Look: stock Meteor 24340 (SV 7479, '
    'icon 184).',
    area=(_METEOR_RADIUS, _METEOR_TARGETS))
scripted_by(living_meteor_impact_224683, 'spell_mc_item_hm_area_payout')

living_meteor_224682 = kit.equip_aura(
    224682, 'Living Meteor', School.FIRE, [_proc_trigger(living_meteor_impact_224683.id)],
    'Your melee and ranged attacks have a chance to call a Living Meteor onto the target, dealing '
    + pot_text(living_meteor_impact_224683) + ' Fire damage to it and up to $224683i enemies within $224683a1 yd of '
    'it in all.',
    _ICON_METEOR,
    'Molten Core hard mode, Living Meteor (Ragnaros; trinket, Agility, Mastery), the Equip: a passive '
    'PROC_TRIGGER_SPELL aura that casts 224683 at the enemy hit. spell_proc: landed melee and ranged swings and '
    'abilities (0x154), damage type, hit phase, normal or critical, 20%, 8 s internal cooldown (one meteor every '
    '11.85 s). ' + _ENEMY_HIT_NOTES,
    proc_type_mask=kit.WEAPON_HITS, proc_chance=int(_METEOR_CHANCE),
)
_hit_proc(living_meteor_224682, kit.WEAPON_HITS, _METEOR_CHANCE, _METEOR_ICD_MS)
scripted_by(living_meteor_224682, 'spell_mc_item_hm_enemy_hit')

# --- Brand of the Seven Runes (trinket, Intellect, Cooldown Haste, Proc Chance; Use) ---------------------------------

burning_rune_224685 = _buff(
    224685, 'Burning Rune', School.FIRE, _BRAND_MS,
    Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_STAT, base_points=_RUNE_INTELLECT - 1,
           misc_value=_STAT_INTELLECT, implicit_target_a=kit.TARGET_UNIT_CASTER),
    _ICON_MOLTEN_ARMOR, 'Increases Intellect by $s1 for each rune lit.', 'Intellect increased by $s1 a rune.',
    'Molten Core hard mode, Brand of the Seven Runes: a rune, cast by the wearer on itself (triggered) from '
    'spell_mc_item_brand_of_the_seven_runes for each spell the wearer casts while the Brand lasts. +25 Intellect a '
    'stack (MOD_STAT, STAT_INTELLECT 3; BasePoints 24 + DieSides 1), up to 7 stacks (CumulativeAura, "stacks to 7"); '
    'each cast adds one, and the script then sets the runes\' time to what the Brand 224684 has left, so the runes end '
    'with the Brand (a later Use starts them again). Visible, positive, no dispel type. SUPPRESS_CASTER_PROCS. Look: '
    'stock Molten Armor icon 2307.',
    CumulativeAura=_RUNE_STACKS)

brand_of_the_seven_runes_224684 = spell(
    id=224684, name='Brand of the Seven Runes', school=School.FIRE, cast_time_ms=0, cooldown_ms=_USE_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_BRAND_MS,
    effects=[_dummy(1)],
    spell_icon_id=_ICON_MOLTEN_ARMOR,
    notes='Molten Core hard mode, Brand of the Seven Runes (Ragnaros; trinket, Intellect, Cooldown Haste, Proc '
          'Chance), the Use: 2 min cooldown, off the GCD (StartRecoveryCategory 0; Cooldown Haste never touches an '
          'item\'s cooldown). 20 s on the wearer: effect 1 a DUMMY aura (amount 1, no number) whose spell_proc row '
          'reads every done spell class at the cast phase (0x15510, PROC_SPELL_PHASE_CAST: the engine raises it once '
          'per cast, at the cast\'s end), every spell type, 100%, no internal cooldown. '
          'spell_mc_item_brand_of_the_seven_runes: the wearer\'s own cast, never an item\'s (the Use itself, a '
          'potion), once per cast (CastStamp); then a stack of 224685 on the wearer, its time pinned to the Brand\'s. '
          'Triggered spells never reach the row (no TRIGGERED_CAN_PROC). Positive with an APPLY_AURA effect (a DUMMY '
          'on the caster reads positive), so the bots\' "use trinket" presses it on generic boost. No dispel type. '
          'SUPPRESS_CASTER_PROCS. Look: stock Molten Armor 30482 (SV 7757, icon 2307).',
    raw_overrides=kit.use_raw('For $d, each spell you cast lights a rune, increasing your Intellect by $224685s1. '
                              'Stacks up to $224685u times.', 'Each spell you cast lights a rune.', spell_level=1,
                              SpellVisualID_1=_SV_MOLTEN_ARMOR, ProcTypeMask=_EVERY_CAST, ProcChance=100),
)
_cast_proc(brand_of_the_seven_runes_224684)
scripted_by(brand_of_the_seven_runes_224684, 'spell_mc_item_brand_of_the_seven_runes')

# --- Heart of the Living Flame (trinket, Intellect, Mastery, Cooldown Haste; Use; healer) ----------------------------

living_flame_224687 = spell(
    id=224687, name='Living Flame', school=School.FIRE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=_FLAME_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_HEAL, sp_potency=_FLAME_POTENCY,
                    potency_kind='heal_periodic', amplitude=_FLAME_MS, implicit_target_a=_TARGET_UNIT_TARGET_ALLY)],
    spell_icon_id=_ICON_CAUTERIZE,
    notes='Molten Core hard mode, Heart of the Living Flame: the flame, cast by the wearer (triggered by 224686) on '
          'the ally its direct heal landed on. A heal over time with one tick: 3 s, amplitude 3 s (the doc: "heals '
          'again after 3 sec"; the engine ticks at the duration\'s end, AuraEffect::Update reads a duration of 0). '
          'Spell power potency 14.3 (heal_periodic, T 3 s: about 1,035 at 1,160 spell power; G7, the heal rule). One '
          'per ally and wearer: a new flame refreshes it (the earlier tick is lost; HANDOFF section 20). Visible, '
          'positive, no dispel type. SUPPRESS_CASTER_PROCS: its tick never procs anything. Look: stock Cauterize 60211 '
          '(SV 12765, icon 1930).',
    raw_overrides=kit.raw('Heals the target for {pot1} after $d.', 'A Living Flame: heals for {pot1} when it ends.',
                          spell_level=1, DefenseType=kit.DMG_CLASS_MAGIC, SpellVisualID_1=_SV_CAUTERIZE,
                          AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)

heart_of_the_living_flame_224686 = spell(
    id=224686, name='Heart of the Living Flame', school=School.FIRE, cast_time_ms=0, cooldown_ms=_USE_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_HEART_MS,
    effects=[_proc_trigger(living_flame_224687.id)],
    spell_icon_id=_ICON_RAGNAROS_EMERGE,
    notes='Molten Core hard mode, Heart of the Living Flame (Ragnaros; trinket, Intellect, Mastery, Cooldown Haste; '
          'healer), the Use: 2 min cooldown, off the GCD. 15 s on the wearer: a PROC_TRIGGER_SPELL aura that casts '
          '224687 on the ally healed. spell_proc: landed positive magic and none class spells (0x4400), heal type '
          '("your direct heals": a heal over time\'s ticks and buffs land with no heal and never reach it), hit phase, '
          'normal or critical, 100%, no internal cooldown. spell_mc_item_heart_of_the_living_flame: the wearer\'s own '
          'helpful cast (never an item\'s, never a self-only spell), on the wearer or a player of its group or raid, '
          'alive, never hostile or charmed; then once per cast (a Chain Heal leaves one flame, on its first ally that '
          'passes). About 10 flames a Use at 2/3 heals a second. Positive with an APPLY_AURA effect (a proc aura on '
          'the caster), so the bots press it on generic boost. No dispel type. SUPPRESS_CASTER_PROCS. Look: stock '
          'Ragnaros Emerge icon 876.',
    raw_overrides=kit.use_raw('For $d, your direct heals leave a Living Flame on the target that heals it for '
                              + pot_text(living_flame_224687) + ' after $224687d.',
                              'Your direct heals leave a Living Flame on the target.', spell_level=1,
                              ProcTypeMask=_HEALS, ProcChance=100),
)
_heal_proc(heart_of_the_living_flame_224686, 100.0, 0)
scripted_by(heart_of_the_living_flame_224686, 'spell_mc_item_heart_of_the_living_flame')

# --- Cooled Magma Heart (trinket, Parry, Versatility; Use; tank) -----------------------------------------------------

lava_shield_224689 = spell(
    id=224689, name='Lava Shield', school=School.FIRE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_MAGMA_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.SCHOOL_ABSORB, misc_value=_SCHOOL_MASK_ALL,
                    base_potency=_SHIELD_POTENCY, potency_kind='absorb', rebase_exempt=True,  # a tank absorb (G7)
                    implicit_target_a=kit.TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_FIRE_SHIELD,
    notes='Molten Core hard mode, Cooled Magma Heart: the shield, cast by the wearer on itself (triggered by the '
          'Use\'s effect 2). 10 s, SCHOOL_ABSORB every school, base potency 314 only (absorb, rebase exempt: about '
          '3,325 at level 60; G7, a tank absorb on base potency; the HANDOFF\'s start). A plain absorb: it stacks with '
          'other shields and soaks in the engine\'s absorb order; spent, it ends, and the Use\'s burn goes on. No '
          'dispel type. SUPPRESS_CASTER_PROCS. Look: stock Fire Shield 134 (SV 289, icon 31).',
    raw_overrides=kit.raw('Absorbs {pot1} damage.', 'Absorbs {pot1} damage.', spell_level=1,
                          SpellVisualID_1=_SV_FIRE_SHIELD, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)

lava_burn_224690 = _direct(
    224690, 'Lava Burn', School.FIRE, _BURN_POTENCY, 'Burns the attacker for {pot1} Fire damage.',
    _SV_LAVA_BURN, _ICON_LAVA_BURN,
    'Molten Core hard mode, Cooled Magma Heart: a burn, cast by the wearer (triggered by the Use\'s effect 1) at the '
    'enemy that struck it (a taken proc casts at the actor). Fire, base potency 72 only (rebase exempt, T 1.5 s: about '
    '193 at level 60; G7). A PROC_TRIGGER_SPELL at the attacker, never DAMAGE_SHIELD (FX\'s thorns precedent). '
    'DefenseType MAGIC, ALWAYS_HIT, NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: stock Lava Burn 54251 (SV 4326, icon '
    '937).')

cooled_magma_heart_224688 = spell(
    id=224688, name='Cooled Magma Heart', school=School.FIRE, cast_time_ms=0, cooldown_ms=_USE_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_MAGMA_MS,
    effects=[_proc_trigger(lava_burn_224690.id),
             Effect(type=EffectType.TRIGGER_SPELL, trigger_spell=lava_shield_224689.id,
                    implicit_target_a=kit.TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_FIRE_SHIELD,
    notes='Molten Core hard mode, Cooled Magma Heart (Ragnaros; trinket, Parry, Versatility; tank), the Use: 2 min '
          'cooldown, off the GCD. 10 s on the wearer. Effect 1: a PROC_TRIGGER_SPELL aura that burns each enemy that '
          'strikes the wearer with 224690 (the triggered spell goes to the actor, the attacker). spell_proc: taken '
          'melee and ranged swings and abilities (0x2A8), any hit (no HitMask: normal or critical, the taken default), '
          '100%, 1 s internal cooldown (at most ten burns a Use), no SpellPhaseMask (a TAKEN row). Effect 2: '
          'TRIGGER_SPELL 224689, the Lava Shield on the wearer; its own aura, so a spent shield never ends the burn '
          '(the doc: "absorbs damage for 10 sec and burns enemies that strike you"; HANDOFF section 22, one budget: '
          'the shield about 3,325 and ten burns of about 193 against 21.6 points of a tank\'s 2,025 DPS, 5,250 a '
          'Use). Pure data. Positive with an APPLY_AURA effect, so the bots press it on generic boost (a '
          'PROC_TRIGGER_SPELL aura is no "defensive tank" effect). No dispel type. SUPPRESS_CASTER_PROCS. Look: stock '
          'Fire Shield 134 icon 31.',
    raw_overrides=kit.use_raw('A Lava Shield absorbs ' + pot_text(lava_shield_224689) + ' damage for $224689d, and for '
                              '$d enemies that strike you burn for ' + pot_text(lava_burn_224690) + ' Fire damage.',
                              'Enemies that strike you burn.', spell_level=1, SpellVisualID_1=_SV_FIRE_SHIELD,
                              ProcTypeMask=_STRUCK, ProcChance=100),
)
procs_on(cooled_magma_heart_224688, proc_flags=_STRUCK, chance=100.0, cooldown_ms=_BURN_ICD_MS)

# =====================================================================================================================
# Hard mode: Hydraxian Waterlords

# --- Mantle of the Seven Brands (cloth shoulder, Intellect, Cooldown Haste, Proc Chance) -----------------------------

searing_brand_224692 = spell(
    id=224692, name='Searing Brand', school=School.FIRE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=_SEARING_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_potency=_SEARING_POTENCY,
                    potency_kind='periodic', rebase_exempt=True,  # a flat amount per item level (G7)
                    amplitude=_SEARING_TICK_MS, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_FLAME_SHOCK,
    notes='Molten Core hard mode, Mantle of the Seven Brands: the brand, cast by the wearer (triggered by 224691) on '
          'the enemy its damaging spell hit. Fire damage over time, base potency 104 a tick only (rebase exempt, '
          'periodic, T 1 s: about 185 a tick at level 60; G7), a tick every 1 s for 7 s (the doc: "over 7 sec"). One '
          'per enemy and wearer: a new brand refreshes it (the 7 s internal cooldown equals the brand, so one never '
          'overlaps the next). No stacks, no dispel type. DefenseType MAGIC, ALWAYS_HIT, NO_REFLECTION, '
          'SUPPRESS_CASTER_PROCS (the engine raises DONE_PERIODIC for the ticks anyway; no item row here reads '
          'periodic). Look: stock Flame Shock 8050 (SV 3445, icon 678).',
    raw_overrides=kit.payout_raw('Burns the target for {pot1} Fire damage every $t1 sec for $d.',
                                 'Burning for {pot1} Fire damage every $t1 sec.', SpellVisualID_1=_SV_FLAME_SHOCK),
)

mantle_of_the_seven_brands_224691 = kit.equip_aura(
    224691, 'Mantle of the Seven Brands', School.FIRE, [_proc_trigger(searing_brand_224692.id)],
    'Your damaging spells have a chance to burn a brand into the target, dealing ' + pot_text(searing_brand_224692)
    + ' Fire damage every $224692t1 sec for $224692d.',
    _ICON_FLAME_SHOCK,
    'Molten Core hard mode, Mantle of the Seven Brands (Hydraxian Waterlords; cloth shoulder, Intellect, Cooldown '
    'Haste, Proc Chance), the Equip: a passive PROC_TRIGGER_SPELL aura that casts 224692 on the enemy hit. spell_proc: '
    'landed harmful magic and none class spells (0x11000: no periodic tick, no wand shot), damage type (a damage over '
    'time\'s application with no initial hit rolls nothing), hit phase, normal or critical, 15%, 7 s internal cooldown '
    '(a brand every 17 s at 2/3 damaging casts a second). Pure data: a data proc rolls once per enemy hit (Q13 B '
    'caveat); the internal cooldown throttles an area spell. The enemy was just hit by the wearer, so it is in combat. '
    'Item auras get no Proc Chance. Bots: passive.',
    proc_type_mask=kit.HARMFUL_SPELLS, proc_chance=int(_BRANDS_CHANCE),
)
_hit_proc(mantle_of_the_seven_brands_224691, kit.HARMFUL_SPELLS, _BRANDS_CHANCE, _BRANDS_ICD_MS)

# --- Purging Flame Signet (ring, Haste, Cooldown Haste, Proc Chance) -------------------------------------------------

purging_flame_224694 = _buff(
    224694, 'Purging Flame', School.FIRE, _PURGING_MS, _rating(_PROC_CHANCE_RATING_MASK, _PURGING_RATING),
    _ICON_ELEMENTAL_MASTERY, 'Increases your Proc Chance rating by $s1 for $d.', 'Proc Chance rating increased by $s1.',
    'Molten Core hard mode, Purging Flame Signet: the raise, cast by the wearer on itself (triggered) from '
    'spell_mc_item_purging_flame_signet. 10 s, +185 Proc Chance rating (MOD_RATING, CR_PROC_CHANCE 11, mask 2048; '
    'BasePoints 184 + DieSides 1): about 46% Proc Chance at level 60 (4 rating a 1%), so the wearer\'s class procs '
    'roll 1.46 times as often (Systems.md section 5; item auras, this one\'s own items included, get none). A new '
    'qualifying cast refreshes it. Sized at 31.05 points over a qualifying cast a minute, which the Signet\'s 60 s '
    'internal cooldown now guarantees (module docstring, Sizing; HM-Q1 C). Visible, positive, no dispel type. '
    'SUPPRESS_CASTER_PROCS. Look: stock Elemental Mastery 16166 (SV 290, icon 117).',
    sv=_SV_ELEMENTAL_MASTERY)

purging_flame_signet_224693 = kit.equip_aura(
    224693, 'Purging Flame Signet', School.FIRE, [_dummy(_SIGNET_THRESHOLD_S)],
    'Using an ability with a cooldown of $s1 sec or longer raises your Proc Chance rating by $224694s1 for $224694d. '
    'This cannot occur more than once every $s1 sec.',
    _ICON_ELEMENTAL_MASTERY,
    'Molten Core hard mode, Purging Flame Signet (Hydraxian Waterlords; ring, Haste, Cooldown Haste, Proc Chance), '
    'the Equip (Q18 A): a passive DUMMY aura, effect 1 amount 60 = the base cooldown threshold in seconds (BasePoints '
    '59 + DieSides 1). spell_proc: every done spell class (0x15510) at the cast phase (PROC_SPELL_PHASE_CAST: once per '
    'cast, at the cast\'s end), every spell type, 100%, 60 s internal cooldown (HM-Q1 C, user 2026-12-22: the engine '
    'starts it in PrepareProcToTrigger, after the script\'s CheckProc, so only a qualifying cast spends it; the '
    'tooltip shows it with $s1, the same amount as the threshold, pinned equal by the lib test). '
    'spell_mc_item_purging_flame_signet: the wearer\'s own cast (never an item\'s: a Use, a potion, an engineering '
    'device), once per cast, of a spell whose base cooldown is the threshold or more: the larger of its RecoveryTime '
    'and CategoryRecoveryTime as the SpellInfo holds them, before Cooldown Haste and before talents (a racial '
    'counts; a triggered spell never reaches the row); then 224694 on the wearer. Item auras get no Proc Chance. '
    'Bots: passive.',
    proc_type_mask=_EVERY_CAST, proc_chance=100,
)
_cast_proc(purging_flame_signet_224693, _SIGNET_ICD_MS)
scripted_by(purging_flame_signet_224693, 'spell_mc_item_purging_flame_signet')

# --- Tidecarver (one-hand axe, Strength, Dodge, Versatility; tank) ---------------------------------------------------

tidesplash_224697 = _direct(
    224697, 'Tidesplash', School.FROST, _SPLASH_POTENCY, 'Splashes the target for {pot1} Frost damage.',
    _SV_FROST_SHOCK, _ICON_FROST_SHOCK,
    'Molten Core hard mode, Tidecarver: the splash, cast by the wearer (triggered by the armed tide 224696) at the '
    'enemy its next landed melee hit struck. Frost, base potency 66 only (rebase exempt, T 1.5 s: about 177 at level '
    '60; G7; Q19 A: sized on a tank\'s damage). DefenseType MAGIC, ALWAYS_HIT, NO_REFLECTION, SUPPRESS_CASTER_PROCS. '
    'Look: stock Frost Shock 8056 (SV 144, icon 976).')

carving_tide_224696 = spell(
    id=224696, name='Carving Tide', school=School.FROST, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_TIDE_MS,
    effects=[_proc_trigger(tidesplash_224697.id)],
    spell_icon_id=_ICON_RIPTIDE_WATER,
    notes='Molten Core hard mode, Tidecarver: the armed tide, cast by the wearer on itself (triggered by 224695; '
          'target TARGET_UNIT_CASTER, so it lands on the wearer although a taken proc casts at the attacker). 10 s, '
          'one charge: a PROC_TRIGGER_SPELL aura that casts 224697 at the enemy the wearer\'s next landed melee hit '
          'struck. spell_proc: landed melee swings and abilities (0x14), damage type, hit phase, normal or critical, '
          '100%, 1 charge (the hit spends it). A new avoid while it waits only refreshes it. Visible, positive, no '
          'dispel type. SUPPRESS_CASTER_PROCS. Look: stock Riptide 22419 icon 560.',
    raw_overrides=kit.raw('Your next melee hit splashes the target for ' + pot_text(tidesplash_224697)
                          + ' Frost damage.', 'Your next melee hit splashes the target with Frost.', spell_level=1,
                          ProcTypeMask=kit.MELEE_HITS, ProcChance=100, ProcCharges=1,
                          AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
_hit_proc(carving_tide_224696, kit.MELEE_HITS, 100.0, 0, charges=1)

tidecarver_224695 = kit.equip_aura(
    224695, 'Tidecarver', School.FROST, [_proc_trigger(carving_tide_224696.id)],
    'After you dodge or parry, your next melee hit also splashes the target for ' + pot_text(tidesplash_224697)
    + ' Frost damage.',
    _ICON_RIPTIDE_WATER,
    'Molten Core hard mode, Tidecarver (Hydraxian Waterlords; one-hand axe, Strength, Dodge, Versatility; tank), the '
    'Equip (Q19 A): a passive PROC_TRIGGER_SPELL aura that arms the wearer with 224696. spell_proc: taken melee swings '
    'and abilities (0x28) that the wearer dodged or parried (HitMask 0x30), 100%, 3 s internal cooldown (the arming: '
    'a splash at most every 3 s plus the next swing, about one every 4 s on a tank that is struck often; 44 DPS), no '
    'SpellPhaseMask (a TAKEN row). Pure data. Item auras get no Proc Chance. Bots: passive.',
    proc_type_mask=_TAKEN_MELEE, proc_chance=100,
)
procs_on(tidecarver_224695, proc_flags=_TAKEN_MELEE, hit_mask=_PROC_HIT_DODGE | _PROC_HIT_PARRY, chance=100.0,
         cooldown_ms=_TIDE_ICD_MS)

# --- Frozen Ember (thrown, Agility, Cooldown Haste) ------------------------------------------------------------------

frozen_ember_shard_224699 = _direct(
    224699, 'Frozen Ember', School.FROST, _EMBER_POTENCY, 'Strikes the target for {pot1} Frost damage.',
    _SV_ICE_LANCE, _ICON_ICE_LANCE,
    'Molten Core hard mode, Frozen Ember: the frost, cast by the wearer (triggered by 224698) at the enemy it crit. '
    'Frost, base potency 265 only (rebase exempt, T 1.5 s: about 709 at level 60; G7). Speed 38 (the look\'s). '
    'DefenseType MAGIC, ALWAYS_HIT, NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: stock Ice Lance 30455 (SV 7906, icon '
    '186).',
    speed=_ICE_LANCE_SPEED)

frozen_ember_224698 = kit.equip_aura(
    224698, 'Frozen Ember', School.FROST, [_proc_trigger(frozen_ember_shard_224699.id)],
    'Your critical strikes with melee and ranged attacks have a chance to deal ' + pot_text(frozen_ember_shard_224699)
    + ' Frost damage to the target.',
    _ICON_ICE_LANCE,
    'Molten Core hard mode, Frozen Ember (Hydraxian Waterlords; thrown, Agility, Cooldown Haste), the Equip: a passive '
    'PROC_TRIGGER_SPELL aura that casts 224699 at the enemy crit. spell_proc: landed melee and ranged swings and '
    'abilities (0x154), damage type, hit phase, critical only (HitMask 0x2: "your critical strikes"), 50%, 6 s '
    'internal cooldown (one every 12.15 s at 1.3 landed attacks a second and 25% crit; the trigger rate grows with '
    'crit). Pure data. Item auras get no Proc Chance. Bots: passive.',
    proc_type_mask=kit.WEAPON_HITS, proc_chance=int(_EMBER_CHANCE),
)
_hit_proc(frozen_ember_224698, kit.WEAPON_HITS, _EMBER_CHANCE, _EMBER_ICD_MS, kit.PROC_HIT_CRITICAL)

# --- Waterlord's Scepter (main-hand mace, Intellect, Crit, Proc Chance) ----------------------------------------------

water_bolt_224701 = _direct(
    224701, 'Water Bolt', School.FROST, _WATER_BOLT_POTENCY, 'Strikes the target for {pot1} Frost damage.',
    _SV_WATER_BOLT, _ICON_WATER_BOLT,
    'Molten Core hard mode, Waterlord\'s Scepter: the water bolt, cast by the wearer (triggered by 224700) at the '
    'enemy its damaging spell hit. Frost, base potency 435 only (rebase exempt, T 1.5 s: about 1,164 at level 60; G7). '
    'Speed 28 (the look\'s). DefenseType MAGIC, ALWAYS_HIT, NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: stock Water '
    'Bolt 31012 (SV 7774, icon 176).',
    speed=_WATER_BOLT_SPEED)

waterlords_scepter_224700 = kit.equip_aura(
    224700, "Waterlord's Scepter", School.FROST, [_proc_trigger(water_bolt_224701.id)],
    'Your damaging spells have a chance to send a water bolt at the target, dealing ' + pot_text(water_bolt_224701)
    + ' Frost damage.',
    _ICON_WATER_BOLT,
    'Molten Core hard mode, Waterlord\'s Scepter (Hydraxian Waterlords; main-hand mace, Intellect, Crit, Proc Chance), '
    'the Equip: a passive PROC_TRIGGER_SPELL aura that casts 224701 at the enemy hit. spell_proc: landed harmful magic '
    'and none class spells (0x11000), damage type, hit phase, normal or critical, 15%, 10 s internal cooldown (a bolt '
    'every 20 s at 2/3 damaging casts a second). Pure data. Item auras get no Proc Chance. Bots: passive.',
    proc_type_mask=kit.HARMFUL_SPELLS, proc_chance=int(_SCEPTER_CHANCE),
)
_hit_proc(waterlords_scepter_224700, kit.HARMFUL_SPELLS, _SCEPTER_CHANCE, _SCEPTER_ICD_MS)

# --- Mantle of the Rising Tide (cloak, Intellect, Mastery, Cooldown Haste; healer) -----------------------------------

rising_tide_224703 = spell(
    id=224703, name='Rising Tide', school=School.FROST, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL, sp_potency=_RISING_TIDE_POTENCY, potency_kind='heal',
                    time_basis_ms=kit.PAYOUT_MS, implicit_target_a=_TARGET_UNIT_TARGET_ALLY,
                    # the second heal's reach, for the Mantle's $224703a1 token only: a single-target ally effect never
                    # reads its radius; the script searches with kRisingTideRadius, the same 10 yd (the test pins both)
                    radius_yards=_RISING_TIDE_RADIUS)],
    spell_icon_id=_ICON_RIPTIDE,
    notes='Molten Core hard mode, Mantle of the Rising Tide: the tide\'s heal, cast by the wearer (triggered) on the '
          'ally healed (the data\'s PROC_TRIGGER_SPELL) and, from spell_mc_item_mantle_of_the_rising_tide, on the '
          'lowest ally within 10 yd of it. Spell power potency 21.5 (heal, T 1.5 s: about 778 at 1,160 spell power; '
          'G7, the heal rule). DefenseType MAGIC (a DmgClass NONE heal gets no spell power). SUPPRESS_CASTER_PROCS: it '
          'never procs the Mantle again. Look: stock Riptide 61295 (SV 12994, icon 3786).',
    raw_overrides=kit.raw('Heals the target for {pot1}.', spell_level=1, DefenseType=kit.DMG_CLASS_MAGIC,
                          SpellVisualID_1=_SV_RIPTIDE, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)

mantle_of_the_rising_tide_224702 = kit.equip_aura(
    224702, 'Mantle of the Rising Tide', School.FROST, [_proc_trigger(rising_tide_224703.id)],
    'Your heals have a chance to wash over the target, healing it for ' + pot_text(rising_tide_224703) + ' and the '
    'lowest injured ally within $224703a1 yd of it for as much.',
    _ICON_RIPTIDE,
    'Molten Core hard mode, Mantle of the Rising Tide (Hydraxian Waterlords; cloak, Intellect, Mastery, Cooldown '
    'Haste; healer), the Equip: a passive PROC_TRIGGER_SPELL aura that heals the ally healed with 224703. spell_proc: '
    'landed positive magic and none class spells (0x4400), heal type ("your heals": a heal over time\'s ticks are not '
    'in the flags), hit phase, normal or critical, 15%, 8 s internal cooldown (a tide every 18 s at 2/3 heals a '
    'second). spell_mc_item_mantle_of_the_rising_tide: the wearer\'s own helpful cast (never an item\'s, never a '
    'self-only spell) on an ally the payout may reach (the wearer or a player of its group or raid, alive, never '
    'hostile or charmed), once per cast; after the data\'s heal (AfterEffectProc) the wearer casts 224703 on the '
    'injured group or raid member (the wearer included) within 10 yd of the healed ally with the lowest health '
    'percent, not the healed ally itself, alive and in the healed ally\'s sight; none, no second heal. Item auras get '
    'no Proc Chance. Bots: passive.',
    proc_type_mask=_HEALS, proc_chance=int(_TIDE_HEAL_CHANCE),
)
_heal_proc(mantle_of_the_rising_tide_224702, _TIDE_HEAL_CHANCE, _TIDE_HEAL_ICD_MS)
scripted_by(mantle_of_the_rising_tide_224702, 'spell_mc_item_mantle_of_the_rising_tide')

# --- Pearl of Quenched Embers (neck, Haste, Proc Chance) -------------------------------------------------------------

quenched_ember_224705 = spell(
    id=224705, name='Quenched Ember', school=School.FROST, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_QUENCHED_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.SCHOOL_ABSORB, misc_value=_SCHOOL_MASK_FIRE,
                    base_potency=_QUENCHED_POTENCY, potency_kind='absorb', rebase_exempt=True,  # base potency (G7)
                    implicit_target_a=kit.TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_WATER_SHIELD,
    notes='Molten Core hard mode, Pearl of Quenched Embers: the shield, cast by the wearer on itself (triggered by '
          '224704; target TARGET_UNIT_CASTER, so it lands on the wearer although a taken proc casts at the attacker). '
          '30 s, SCHOOL_ABSORB Fire only (MiscValue 4), base potency 235 only (absorb, rebase exempt: about 2,490 at '
          'level 60; G7, a self absorb on base potency; HM-Q2). spell_mc_item_one_hit_shield: the first Fire hit it '
          'soaks ends it, whatever is left ("the next Fire damage"); other schools pass it by. No dispel type. '
          'SUPPRESS_CASTER_PROCS. Look: stock Water Shield 24398 (SV 7358, icon 2287).',
    raw_overrides=kit.raw('Absorbs up to {pot1} of the next Fire damage you take.',
                          'Absorbs up to {pot1} of the next Fire damage.', spell_level=1,
                          SpellVisualID_1=_SV_WATER_SHIELD, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
scripted_by(quenched_ember_224705, 'spell_mc_item_one_hit_shield')

pearl_of_quenched_embers_224704 = kit.equip_aura(
    224704, 'Pearl of Quenched Embers', School.FROST, [_proc_trigger(quenched_ember_224705.id)],
    'Taking Fire damage shields you, absorbing up to ' + pot_text(quenched_ember_224705) + ' of the next Fire damage '
    f'you take. This cannot occur more than once every {_PEARL_ICD_MS // 1000} sec.',
    _ICON_WATER_SHIELD,
    'Molten Core hard mode, Pearl of Quenched Embers (Hydraxian Waterlords; neck, Haste, Proc Chance), the Equip: a '
    'passive PROC_TRIGGER_SPELL aura that shields the wearer with 224705. spell_proc: any damage taken (0x100000: '
    'melee, spells and periodic ticks) of the Fire school (SchoolMask 4), TRIGGERED_CAN_PROC (a boss\'s triggered '
    'spell counts), 100%, 30 s internal cooldown (the doc: "at most once every 30 sec"), no SpellPhaseMask (a TAKEN '
    'row; Dire Maul R m1). The hit that procs it is not absorbed (the proc runs after the damage). Pure data but the '
    'shield\'s one-hit end. Item auras get no Proc Chance. Bots: passive.',
    proc_type_mask=_PROC_FLAG_TAKEN_DAMAGE, proc_chance=100,
)
procs_on(pearl_of_quenched_embers_224704, proc_flags=_PROC_FLAG_TAKEN_DAMAGE, school_mask=_SCHOOL_MASK_FIRE,
         attributes_mask=kit.PROC_ATTR_TRIGGERED_CAN_PROC, chance=100.0, cooldown_ms=_PEARL_ICD_MS)

# --- Bracers of the Seven Embers (leather wrist, Agility, Dodge, Mastery) --------------------------------------------

seven_embers_224707 = _buff(
    224707, 'Seven Embers', School.FIRE, _EMBERS_MS, _rating(_DODGE_RATING_MASK, _EMBERS_RATING),
    _ICON_MOLTEN_ARMOR_EMBERS, 'Increases your Dodge rating by $s1 for $d.', 'Dodge rating increased by $s1.',
    'Molten Core hard mode, Bracers of the Seven Embers: the raise, cast by the wearer on itself (triggered) from '
    'spell_mc_item_bracers_of_the_seven_embers. 10 s, +130 Dodge rating (MOD_RATING, CR_DODGE 2, mask 4; BasePoints '
    '129 + DieSides 1): 21.6 points over the 60 s lockout (module docstring, Sizing). Visible, positive, no dispel '
    'type. SUPPRESS_CASTER_PROCS. Look: stock Molten Armor 35915 icon 1599.')

embers_spent_224708 = spell(
    id=224708, name='Embers Spent', school=School.FIRE,
    attributes=kit.ATTR0_AURA_IS_DEBUFF | _ATTR0_NO_IMMUNITIES | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_EMBERS_LOCKOUT_MS,
    effects=[_dummy(1)],
    spell_icon_id=_ICON_FLAME_BUFFET,
    notes='Molten Core hard mode, Bracers of the Seven Embers: the lockout ("at most once a minute"), cast by the '
          'wearer on itself (triggered) from spell_mc_item_bracers_of_the_seven_embers before the raise. 60 s, a '
          'visible DUMMY marker: while it lasts the Bracers cannot fire (the Sunken Temple Dream Spent shape). '
          'AURA_IS_DEBUFF and NO_AURA_CANCEL (no right-click); no dispel type (nothing dispels it); NO_IMMUNITIES (an '
          'immune wearer still gets it). SUPPRESS_CASTER_PROCS. Look: stock Flame Buffet 64016 icon 2128.',
    raw_overrides=kit.raw('Your Bracers of the Seven Embers cannot protect you.',
                          'Your Bracers of the Seven Embers cannot protect you.', spell_level=1,
                          AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)

bracers_of_the_seven_embers_224706 = kit.equip_aura(
    224706, 'Bracers of the Seven Embers', School.FIRE, [_dummy(_EMBERS_THRESHOLD_PCT)],
    'When a hit leaves you below $s1% health, your Dodge rating is increased by $224707s1 for $224707d. This cannot '
    f'occur more than once every {_EMBERS_LOCKOUT_MS // 60000} min.',
    _ICON_MOLTEN_ARMOR_EMBERS,
    'Molten Core hard mode, Bracers of the Seven Embers (Hydraxian Waterlords; leather wrist, Agility, Dodge, '
    'Mastery), the Equip (the Sunken Temple Shroud of the Green Flight shape): a passive DUMMY aura, effect 1 amount '
    '35 = the health threshold in percent (BasePoints 34 + DieSides 1). spell_proc: any damage taken (0x100000: melee, '
    'spells and periodic ticks), TRIGGERED_CAN_PROC (a boss\'s triggered spell counts), 100%, no internal cooldown in '
    'spell_proc (the lockout carries it, 60 s) and no SpellPhaseMask (a TAKEN row). '
    'spell_mc_item_bracers_of_the_seven_embers: the wearer alive and below 35% of its health after the hit (the proc '
    'runs after the damage; a killing blow never fires it; a wearer already below 35% when the lockout ends is caught '
    'by the next hit) and Embers Spent 224708 not up; then 224708 and 224707 on the wearer. Item auras get no Proc '
    'Chance. Bots: passive.',
    proc_type_mask=_PROC_FLAG_TAKEN_DAMAGE, proc_chance=100,
)
procs_on(bracers_of_the_seven_embers_224706, proc_flags=_PROC_FLAG_TAKEN_DAMAGE,
         attributes_mask=kit.PROC_ATTR_TRIGGERED_CAN_PROC, chance=100.0)
scripted_by(bracers_of_the_seven_embers_224706, 'spell_mc_item_bracers_of_the_seven_embers')

# --- Wrath of the Firelord (trinket, Intellect, Crit, Versatility) ---------------------------------------------------

wrath_of_ragnaros_224710 = _direct(
    224710, 'Wrath of Ragnaros', School.FIRE, _WRATH_POTENCY,
    'A Fire burst deals {pot1} Fire damage to the target and up to $i enemies within $a1 yd of it in all.',
    _SV_WRATH_OF_RAGNAROS, _ICON_WRATH_OF_RAGNAROS,
    'Molten Core hard mode, Wrath of the Firelord: the burst, cast by the wearer (triggered by 224709) at the enemy '
    'its damaging spell hit. Fire, base potency 435 only (rebase exempt, T 1.5 s: about 1,164 at level 60; G7), '
    'targets 53 / 16 (the enemy hit\'s spot, then the enemies within 6 yd of it), MaxTargets 5 (HANDOFF 12.4). '
    + _AREA_NOTES + ' A name twin of Ragnaros\'s Wrath of Ragnaros 20566 (its look only: SV 143, icon 816; the doc '
    'names it); no knockback.',
    area=(_WRATH_RADIUS, _WRATH_TARGETS))
scripted_by(wrath_of_ragnaros_224710, 'spell_mc_item_hm_area_payout')

wrath_of_the_firelord_224709 = kit.equip_aura(
    224709, 'Wrath of the Firelord', School.FIRE, [_proc_trigger(wrath_of_ragnaros_224710.id)],
    'Your damaging spells have a chance to loose a Wrath of Ragnaros, dealing ' + pot_text(wrath_of_ragnaros_224710)
    + ' Fire damage to the target and up to $224710i enemies within $224710a1 yd of it in all.',
    _ICON_WRATH_OF_RAGNAROS,
    'Molten Core hard mode, Wrath of the Firelord (Hydraxian Waterlords; trinket, Intellect, Crit, Versatility), the '
    'Equip: a passive PROC_TRIGGER_SPELL aura that casts 224710 at the enemy hit. spell_proc: landed harmful magic and '
    'none class spells (0x11000), damage type, hit phase, normal or critical, 15%, 10 s internal cooldown (a burst '
    'every 20 s at 2/3 damaging casts a second). ' + _ENEMY_HIT_NOTES,
    proc_type_mask=kit.HARMFUL_SPELLS, proc_chance=int(_WRATH_CHANCE),
)
_hit_proc(wrath_of_the_firelord_224709, kit.HARMFUL_SPELLS, _WRATH_CHANCE, _WRATH_ICD_MS)
scripted_by(wrath_of_the_firelord_224709, 'spell_mc_item_hm_enemy_hit')

# --- Cauterizing Ember (trinket, Spirit, Versatility; healer) --------------------------------------------------------

cauterize_224712 = spell(
    id=224712, name='Cauterize', school=School.FIRE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=_CAUTERIZE_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.SCHOOL_ABSORB, misc_value=_SCHOOL_MASK_ALL,
                    sp_potency=_CAUTERIZE_POTENCY, potency_kind='absorb', implicit_target_a=_TARGET_UNIT_TARGET_ALLY)],
    spell_icon_id=_ICON_FIRE_WARD,
    notes='Molten Core hard mode, Cauterizing Ember: the shield, cast by the wearer (triggered by 224711) on the ally '
          'healed. 10 s, SCHOOL_ABSORB every school, spell power potency 83.5 (absorb kind, G7: a healer absorb on '
          'spell power, not rebase exempt): about 3,020 at 1,160 spell power. spell_mc_item_cauterize: the engine adds '
          'no spell power to an absorb, so the script adds the generated coefficient (EffectBonusMultiplier) times the '
          'wearer\'s healing power (the Sunken Temple Jailer\'s Ward way); and the first hit it soaks ends it, '
          'whatever is left ("a shield against the next damage it takes"). One per ally and wearer: a new one '
          'refreshes it at full. No dispel type. A name twin of the list\'s Cauterizing Band payout 224627 and stock '
          '60211 (nothing shared). SUPPRESS_CASTER_PROCS. Look: stock Fire Ward 543 (SV 290, icon 16).',
    raw_overrides=kit.raw('Absorbs up to {pot1} of the next damage the target takes.',
                          'Cauterized: absorbs up to {pot1} of the next damage taken.', spell_level=1,
                          SpellVisualID_1=_SV_FIRE_WARD, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
scripted_by(cauterize_224712, 'spell_mc_item_cauterize')

cauterizing_ember_224711 = kit.equip_aura(
    224711, 'Cauterizing Ember', School.FIRE, [_proc_trigger(cauterize_224712.id), _dummy(_CAUTERIZE_THRESHOLD_PCT)],
    'Healing a target below $s2% health has a chance to cauterize it, absorbing up to ' + pot_text(cauterize_224712)
    + ' of the next damage it takes.',
    _ICON_FIRE_WARD,
    'Molten Core hard mode, Cauterizing Ember (Hydraxian Waterlords; trinket, Spirit, Versatility; healer), the '
    'Equip: effect 1 a passive PROC_TRIGGER_SPELL aura that shields the ally healed with 224712; effect 2 a DUMMY, '
    'amount 35 = the health threshold in percent (BasePoints 34 + DieSides 1). spell_proc: landed positive magic and '
    'none class spells (0x4400), heal type, hit phase, normal or critical, 50%, 20 s internal cooldown (a shield every '
    '35 s at 2/3 heals a second, a fifth of them on an ally below 35%). spell_mc_item_cauterizing_ember: the wearer\'s '
    'own helpful cast (never an item\'s, never a self-only spell) on an ally the payout may reach (the wearer or a '
    'player of its group or raid, alive, never hostile or charmed), the ally below 35% before the heal landed (its '
    'health less the heal\'s effective part), once per cast. The engine checks the internal cooldown before the script '
    'and rolls the 50% after it. Item auras get no Proc Chance. Bots: passive.',
    proc_type_mask=_HEALS, proc_chance=int(_CAUTERIZE_CHANCE),
)
_heal_proc(cauterizing_ember_224711, _CAUTERIZE_CHANCE, _CAUTERIZE_ICD_MS)
scripted_by(cauterizing_ember_224711, 'spell_mc_item_cauterizing_ember')
