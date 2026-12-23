"""
The Molten Core list item effects (the Molten Core gear stage, FX; HANDOFF section 16; designer text:
docs/dungeons/molten-core-rework.md ## Loot, the list table): the 18 effects of the list, 17 items plus Thunderstrike,
Shadowstrike's partner (G6 A). The items are the three LIST files (molten_core_list_a.py: Lucifron's Lifted Doom,
Frenzied Hound's Fang, Earthshaker, Eskhandar's Right Claw, Ring of Spell Power, Gutgore Ripper, Drillborer Disk;
molten_core_list_b.py: Shazzrah's Gate Shard, Shard of the Flame, Talisman of Ephemeral Power, Shadowstrike,
Thunderstrike, Link of the Burning Chain; molten_core_list_c.py: Cauterizing Band, Essence of the Pure Flame,
Perdition's Blade, Spinal Reaper, Bonereaver's Edge); the hard mode effects are molten_core_hard_mode_effects.py (HM).

The designer's texts (quoted from the list table):

  Lucifron's Lifted Doom      "Use: your next 3 heals also remove a curse or magic effect and heal for more"
  Frenzied Hound's Fang       "proc: Frenzy, Crit for 10 sec"
  Earthshaker 17073           "keeps its knockdown proc"
  Eskhandar's Right Claw 18203 "keeps its haste proc"
  Ring of Spell Power 19147   "proc: Intellect for 10 sec"
  Gutgore Ripper 17071        "keeps its Shadow Bolt proc"
  Drillborer Disk 17066       "keeps its thorns"
  Shazzrah's Gate Shard       "proc: an Arcane burst on the target"
  Shard of the Flame 17082    "proc: Versatility for 15 sec when struck or healed"
  Talisman of Ephemeral Power 18820 "keeps its Use"
  Shadowstrike 17074          "keeps its Drain Life proc and its change into Thunderstrike"
  Link of the Burning Chain   "Use: Strength for 15 sec"
  Cauterizing Band 19140      "proc: a heal also mends the target over 6 sec"
  Essence of the Pure Flame 18815 "keeps its fire when struck"
  Perdition's Blade 18816     "keeps its Firebolt proc"
  Spinal Reaper 17104         "keeps its on-kill effect"
  Bonereaver's Edge 17076     "keeps its armor proc"
  (Thunderstrike 17223, the partner: stock Chain Lightning and the Use back to Shadowstrike.)

No stock effect spell is edited or kept on any tier of these items (G19): 21151, 21152, 21153, 21170, 21179, 21180,
21181, 21185, 22640, 23210, 23266, 23267, 23271, 15438 and 18050 (and the absorbed stock stat spells) are dropped from
their slots; each kept effect is a new spell here in the stock spell's look (its SpellVisual and icon).

Every scaled effect is declared at the Heroic tier (76 Epic, RAID_T1's effect reference) and carried with
`scale="budget"`: the Normal tier (66 Epic) gets a copy at budget(66) / budget(76) = 0.9123 (potency, primary stat
auras), 0.7429 for the secondary-curve ratings (lib/item_spell_copies.py). Two Equips carry no number a copy could scale
and are declared without `scale=` (the same spells on both tiers): Earthshaker's stun and Spinal Reaper's restore (a
plain ENERGIZE: the copy builder scales aura amounts only; designer question in the STAGE-FX report). Damage is a flat
number per item level (G7 A: base potency only, rebase exempt, no spell power or attack power coefficient); the two
heals are spell power potency, heal kinds (G7 A); percents and durations stay. No Normal floor binds (section 14.6:
every rebuilt payout reads several times its stock number on Normal; the STAGE-FX report prints the comparison).

Ids: the `molten_core_items` reservation (source/ids.yaml), FX slice 224600-224679: this file 224600-224635,
224636-224679 spare. No creature (302240-302241 unused).

  224600  Lucifron's Lifted Doom  Use (2 min, off the GCD): 20 sec on the wearer, PROC_TRIGGER_SPELL -> 224601, 3
                                  charges. Landed direct heals on a friendly unit (0x4400, heal type, hit phase).
                                  spell_mc_item_lifted_doom: the wearer's own heal (never an item's) on a living
                                  friendly unit, one charge per cast; after the extra heal it removes one curse (else
                                  one magic effect) harmful to the healed unit.
  224601  Lifted Doom             the extra heal on the healed unit: spell power potency 58 (heal).
  224602  Frenzied Hound's Fang   Equip: PROC_TRIGGER_SPELL -> 224603; landed melee and ranged hits (0x154), 10%,
                                  45 sec internal cooldown.
  224603  Frenzy                  10 sec on the wearer: Crit rating +70.
  224604  Earthshaker             Equip: PROC_TRIGGER_SPELL -> 224605; landed melee hits (0x14), 5%, 20 sec.
  224605  Earthshaker             a 3 sec stun on the target and enemies within 5 yd of it (TARGET_DEST_TARGET_ENEMY /
                                  TARGET_UNIT_DEST_AREA_ENEMY, MaxTargets 5); spell_mc_item_earthshaker keeps the
                                  target and the enemies a payout may reach, nearest first, 5 in all.
  224606  Eskhandar's Right Claw  Equip: PROC_TRIGGER_SPELL -> 224607; landed melee hits (0x14), 10%, 30 sec.
  224607  Eskhandar's Rage        5 sec on the wearer: Haste rating +100.
  224608  Ring of Spell Power     Equip: PROC_TRIGGER_SPELL -> 224609; landed spells that deal damage or heal
                                  (0x15400, damage and heal types), 10%, 45 sec.
  224609  Molten Insight          10 sec on the wearer: Intellect +105.
  224610  Gutgore Ripper          Equip: PROC_TRIGGER_SPELL -> 224611; landed melee hits (0x14), 15%, 10 sec.
  224611  Shadow Bolt             Shadow, base potency 180 direct.
  224612  Drillborer Disk         Equip: PROC_TRIGGER_SPELL -> 224613; melee hits taken (0x28), 100%, 2 sec.
  224613  Thorns                  Arcane, base potency 18 direct, at the attacker.
  224614  Shazzrah's Gate Shard   Equip: PROC_TRIGGER_SPELL -> 224615; landed damaging spells (0x11000, damage type),
                                  15%, 10 sec.
  224615  Arcane Burst            Arcane, base potency 240 direct.
  224616  Shard of the Flame      Equip: PROC_TRIGGER_SPELL -> 224617; melee and ranged hits and heals taken (0x8AA8),
                                  100%, 45 sec; no phase mask (a TAKEN row).
  224617  Flame Resolve           15 sec on the wearer: Versatility rating +40.
  224618  Ephemeral Power         Use (90 sec, off the GCD): 15 sec on the wearer, Intellect +75 (G11 A).
  224619  Shadowstrike            Equip: PROC_TRIGGER_SPELL -> 224620; landed melee hits (0x14), 15%, 10 sec.
  224620  Drain Life              Shadow, a health leech, base potency 320 direct; the wearer heals what it drains.
  224621  Summon Thunderstrike    Use: SUMMON_CHANGE_ITEM to the same tier's Thunderstrike (G6 A), category 1150,
                                  60 sec category cooldown.
  224622  Thunderstrike           Equip: PROC_TRIGGER_SPELL -> 224623; landed melee hits (0x14), 15%, 10 sec.
  224623  Chain Lightning         Nature, base potency 320 direct on the target, 3 targets, each jump x0.7;
                                  spell_mc_item_thunderstrike keeps the jumps on enemies a payout may reach.
  224624  Summon Shadowstrike     Use: SUMMON_CHANGE_ITEM to the same tier's Shadowstrike, category 1150, 60 sec.
  224625  Burning Chain           Use (2 min, off the GCD): 15 sec on the wearer, Strength +100.
  224626  Cauterizing Band        Equip: PROC_TRIGGER_SPELL -> 224627; landed direct heals (0x4400, heal type), 20%,
                                  10 sec.
  224627  Cauterize               on the healed unit: a heal every 2 sec for 6 sec, spell power potency 8.6 a tick.
  224628  Essence of the Pure Flame
                                  Equip: PROC_TRIGGER_SPELL -> 224629; melee hits taken (0x28), 100%, 2 sec.
  224629  Fiery Aura              Fire, base potency 18 direct, at the attacker.
  224630  Perdition's Blade       Equip: PROC_TRIGGER_SPELL -> 224631; landed melee hits (0x14), 15%, 10 sec.
  224631  Firebolt                Fire, base potency 180 direct.
  224632  Spinal Reaper           Equip: PROC_TRIGGER_SPELL -> 224633; a killing blow that yields experience or honor
                                  (0x2, PROC_ATTR_REQ_EXP_OR_HONOR, the stock 21185 row), 10 sec.
  224633  Spinal Reaper           150 mana, 20 rage or 20 runic power (Q16 B adds the runic power).
  224634  Bonereaver's Edge       Equip: PROC_TRIGGER_SPELL -> 224635; landed melee hits (0x14), 15%, 3 sec.
  224635  Bonereaver's Edge       10 sec on the wearer: Armor Penetration rating +10, stacks to 3.

**Triggers** (HANDOFF 12.4): "melee" = landed melee swings and melee abilities (0x14); "attacks" adds ranged (0x154);
"damaging spells" = landed harmful magic and none class spells that deal damage (0x11000, damage type, hit phase: a
damage over time application with no initial hit rolls nothing); "heals" = landed positive magic and none class
spells that heal (0x4400, heal type: a heal over time application has no heal at the hit and rolls nothing, its ticks
are periodic and never roll); "struck" = melee (and for Shard of the Flame ranged) hits taken; Ring of Spell Power
takes both its damaging and its healing spells (0x15400, damage or heal type: a buff or a debuff with neither rolls
nothing, so "helpful spells" reads as heals here; STAGE-FX report). Data procs roll once per target hit (Q13 B); the
internal cooldowns throttle an area spell. Lifted Doom's script keeps one charge per cast (CastStamp). Item auras get
no Proc Chance. The proc target (SpellAuraEffects.cpp HandleProcTriggerSpellAuraProc): the triggered spell goes to the
action target when the wearer is the actor (the enemy hit, the healed ally), else to the actor (the attacker that
struck, for the thorns).

**Sizing** (HANDOFF section 22, the Heroic reference 76 Epic): worth 0.3 x S x 0.1% x D, S the item's full stat points
at 76 Epic (43 a trinket or one-hander, 59 jewelry, 76 a two-hander), D = 2,500 DPS, 4,000 HPS, 1,875 a tank's damage.
Attempts: 1.3 landed melee or ranged attacks a second, 0.67 casts a second. Cycle = ICD + 1 / (chance x attempts).
Potency (lib/potency.py, level 60): a rebase exempt base potency point is 2.675 damage a direct hit (T 1.5 sec, the
average); a spell power heal potency point 36.2 a direct heal at 1,160 in-combat spell power (3.65 from the level, 32.5
from spell power), 48.2 a 2 sec heal over time tick. A buff's points = 0.3 x S / uptime.
- Lifted Doom: 3 heals of about 2,098 (potency 58) every 2 min: 52.5 HPS (target 52), plus up to 3 dispels.
- Fang: one every 45 + 7.7 = 52.7 sec, 10 sec up (0.19): +70 Crit, 13.3 points (target 12.9).
- Right Claw: one every 30 + 7.7 = 37.7 sec, 5 sec up (0.13): +100 Haste, 13.3 points (12.9).
- Ring of Spell Power: one every 45 + 14.9 = 59.9 sec, 10 sec up (0.17): +105 Intellect, 17.5 points (17.7).
- Gutgore Ripper, Perdition's Blade: one every 10 + 5.1 = 15.1 sec, about 482 (potency 180): 31.8 DPS (32).
- Drillborer Disk, Essence of the Pure Flame: one every 2 sec while struck, about 48 (potency 18): 24 DPS (tank, 24).
- Gate Shard: one every 10 + 10 = 20 sec at 0.67 casts, about 642 (potency 240): 32.2 DPS (32).
- Shard of the Flame: one every 45 sec while struck or healed, 15 sec up (0.33): +40 Versatility, 13.3 points (12.9).
- Talisman: +75 Intellect 15 of every 90 sec: 12.5 points (12.9). Link: +100 Strength 15 of every 120 sec: 12.5.
- Shadowstrike: one drain every 15.1 sec, about 856 (potency 320): 56.6 DPS (57), and the wearer heals as much.
- Thunderstrike: one every 15.1 sec, about 856 on the target (potency 320): 56.6 DPS on one target; the jumps (599 and
  419 at x0.7) are a bonus on packs.
- Cauterizing Band: one every 10 + 7.5 = 17.5 sec, 3 ticks of about 415 (potency 8.6): 1,244, 71.3 HPS (71).
- Bonereaver's Edge: a proc every 3 + 5.1 = 8.1 sec refreshes 10 sec, so 3 stacks hold: +30 Armor Penetration rating
  (4.27 a 1% at level 60: 7.0% of the cap) takes a level 63 boss's 4,641 armor to 4,362, +2.73% physical damage: 68
  DPS at 2,500 all physical, over the 57 target because the stack takes the +10 floor (G21's rule; +8 would read
  54); a real kit is not all armor-bound, so the floor's surplus is small in play (STAGE-FX report).
- Earthshaker and Spinal Reaper: utility, not sized (the table's "utility").

**Rules** (HANDOFF 12.4, G24-G27): every triggered spell has a range (100 yd for a payout, self for a buff); every
proc aura has an explicit spell_proc row; every payout and Use carries SUPPRESS_CASTER_PROCS (none feeds a proc) and
ALWAYS_HIT, never reflected; the area and jump payouts (Earthshaker, Chain Lightning) reach only enemies in combat with
the wearer or its group, never a player or a player's unit, never one under a crowd control damage breaks, in sight of
the spot, capped (5 and 3). The Uses keep their cooldowns on every tier, off the GCD; the positive ones (Lifted Doom,
Talisman, Link) are APPLY_AURA effects that read positive. Name twins (allowed): Frenzy, Eskhandar's Rage, Shadow Bolt,
Thorns, Arcane Burst, Drain Life, Chain Lightning, Cauterize, Fiery Aura, Firebolt, Ephemeral Power, Summon
Thunderstrike and Summon Shadowstrike (the stock spells). None of the looks were checked in game.
"""

from lib import item_key_refs
from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import pot_text, procs_on, scripted_by, spell

from source.items import dps_trinket_kit as kit

_HEALTH_LEECH = 9               # SPELL_EFFECT_HEALTH_LEECH (lib.dsl EffectType does not name it)
_SUMMON_CHANGE_ITEM = 34        # SPELL_EFFECT_SUMMON_CHANGE_ITEM (the stock 21180 / 21181 effect)
_TARGET_UNIT_TARGET_ALLY = 21   # SharedDefines.h Targets
_TARGET_UNIT_DEST_AREA_ENEMY = 16
_TARGET_DEST_TARGET_ENEMY = 53
_MECHANIC_STUN = 12
_POWER_MANA, _POWER_RAGE, _POWER_RUNIC_POWER = 0, 1, 6
_STAT_STRENGTH, _STAT_INTELLECT = 0, 3

# MOD_RATING masks (Unit.h CombatRating): Crit 8-10 and Haste 17-19 (kit), Versatility 21, Armor Penetration 24. All
# on the level 60 secondary curve: each Normal copy takes the secondary ratio (0.7429).
_VERSATILITY_RATING_MASK = 1 << 21
_ARMOR_PENETRATION_RATING_MASK = 1 << 24

# spell_proc (SpellMgr.h)
_PROC_FLAG_TAKEN_MELEE_AUTO_ATTACK = 0x00000008
_PROC_FLAG_TAKEN_SPELL_MELEE_DMG_CLASS = 0x00000020
_PROC_FLAG_TAKEN_RANGED_AUTO_ATTACK = 0x00000080
_PROC_FLAG_TAKEN_SPELL_RANGED_DMG_CLASS = 0x00000200
_PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS = 0x00000400
_PROC_FLAG_TAKEN_SPELL_NONE_DMG_CLASS_POS = 0x00000800
_PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS = 0x00004000
_PROC_FLAG_TAKEN_SPELL_MAGIC_DMG_CLASS_POS = 0x00008000
_PROC_SPELL_TYPE_HEAL = 0x2
_PROC_SPELL_TYPE_MASK_ALL = 0x7
_PROC_ATTR_REQ_EXP_OR_HONOR = 0x1

HEALS = _PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS | _PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS              # 0x4400
DAMAGING_AND_HEALING_SPELLS = kit.HARMFUL_SPELLS | HEALS                                                  # 0x15400
MELEE_TAKEN = _PROC_FLAG_TAKEN_MELEE_AUTO_ATTACK | _PROC_FLAG_TAKEN_SPELL_MELEE_DMG_CLASS                 # 0x28
STRUCK_OR_HEALED = (MELEE_TAKEN | _PROC_FLAG_TAKEN_RANGED_AUTO_ATTACK | _PROC_FLAG_TAKEN_SPELL_RANGED_DMG_CLASS
                    | _PROC_FLAG_TAKEN_SPELL_MAGIC_DMG_CLASS_POS | _PROC_FLAG_TAKEN_SPELL_NONE_DMG_CLASS_POS)  # 0x8AA8

# Stock looks and icons, read from the client Spell.dbc by spell 2026-12-22 (none checked in game).
_SV_REMOVE_CURSE, _ICON_REMOVE_CURSE = 186, 195             # Remove Curse 475 (Lifted Doom)
_SV_ENRAGE, _ICON_ENRAGE = 5301, 957                        # Magmadar's Enrage 19451 (the Fang's Frenzy)
_SV_EARTHSHAKER, _ICON_EARTHSHAKER = 6043, 1460             # Earthshaker 21152
_SV_ESKHANDARS_RAGE, _ICON_ESKHANDARS_RAGE = 1508, 1562     # Eskhandar's Rage 22640
_SV_OBSIDIAN_INSIGHT, _ICON_OBSIDIAN_INSIGHT = 335, 1790    # Obsidian Insight 26166 (Ring of Spell Power's buff)
_SV_GUTGORE, _ICON_SHADOW_BOLT = 1503, 213                  # Gutgore Ripper 21151 (its Shadow Bolt)
_ICON_THORNS = 19                                           # Thorns 15438 and Fiery Aura 23266 (no visual of their own)
_SV_ARCANE_BURST, _ICON_ARCANE_BURST = 965, 122             # Arcane Burst 568 (Arcane Explosion 19712's look)
_SV_FIRE_SHIELD, _ICON_VITALITY = 289, 321                  # Fire Shield 134's look; Vitality 23210's icon (Shard)
_SV_EPHEMERAL_POWER, _ICON_EPHEMERAL_POWER = 969, 502       # Ephemeral Power 23271
_SV_DRAIN_LIFE, _ICON_DRAIN_LIFE = 64, 546                  # Drain Life 21170
_SV_SUMMON_ITEM, _ICON_SUMMON_ITEM = 76, 1                  # Summon Thunderstrike 21180 / Summon Shadowstrike 21181
_SV_CHAIN_LIGHTNING, _ICON_CHAIN_LIGHTNING = 7303, 62       # Chain Lightning 21179
_CHAIN_LIGHTNING_SPEED = 20.0                               # 21179's missile
_SV_EARTHSTRIKE, _ICON_EARTHSTRIKE = 3160, 263              # Earthstrike 25891 (the Link's Strength buff)
_SV_CAUTERIZING_HEAL, _ICON_CAUTERIZING_HEAL = 285, 683     # Cauterizing Heal 69733
_SV_FIREBOLT, _ICON_FIREBOLT = 143, 12                      # Firebolt 23267
_SV_SPINAL_REAPER, _ICON_SPINAL_REAPER = 32, 70             # Spinal Reaper 21186 (the restore)
_ICON_SPINAL_REAPER_AURA = 502                              # Spinal Reaper 21185
_SV_BONEREAVER, _ICON_BONEREAVER = 7577, 544                # Bonereaver's Edge 21153

# Lucifron's Lifted Doom (Q15 A)
_DOOM_COOLDOWN_MS, _DOOM_MS, _DOOM_CHARGES = 120000, 20000, 3
_DOOM_HEAL_POTENCY = 58.0                       # spell power, heal: about 2,098 at 1,160 spell power
# Frenzied Hound's Fang
_FANG_CHANCE, _FANG_ICD_MS, _FANG_MS, _FANG_CRIT = 10.0, 45000, 10000, 70
# Earthshaker (F-8: bosses are immune to stuns)
_QUAKE_CHANCE, _QUAKE_ICD_MS, _QUAKE_STUN_MS = 5.0, 20000, 3000
_QUAKE_RADIUS, _QUAKE_MAX_TARGETS = 5.0, 5
# Eskhandar's Right Claw (G5 A)
_CLAW_CHANCE, _CLAW_ICD_MS, _CLAW_MS, _CLAW_HASTE = 10.0, 30000, 5000, 100
# Ring of Spell Power
_RING_CHANCE, _RING_ICD_MS, _RING_MS, _RING_INTELLECT = 10.0, 45000, 10000, 105
# Gutgore Ripper (Q17 B: the stock -26 all stats dropped)
_GUTGORE_CHANCE, _GUTGORE_ICD_MS, _GUTGORE_POTENCY = 15.0, 10000, 180.0
# Drillborer Disk and Essence of the Pure Flame: thorns at the attacker
_THORNS_ICD_MS, _THORNS_POTENCY = 2000, 18.0
# Shazzrah's Gate Shard
_GATE_CHANCE, _GATE_ICD_MS, _GATE_POTENCY = 15.0, 10000, 240.0
# Shard of the Flame
_SHARD_ICD_MS, _SHARD_MS, _SHARD_VERSATILITY = 45000, 15000, 40
# Talisman of Ephemeral Power (G11 A)
_TALISMAN_COOLDOWN_MS, _TALISMAN_MS, _TALISMAN_INTELLECT = 90000, 15000, 75
# Shadowstrike and Thunderstrike (G6 A)
_STRIKE_CHANCE, _STRIKE_ICD_MS, _STRIKE_POTENCY = 15.0, 10000, 320.0
_TRANSFORM_CATEGORY, _TRANSFORM_CATEGORY_COOLDOWN_MS = 1150, 60000     # the stock items' spellcategory_2 and cooldown
_CHAIN_TARGETS, _CHAIN_AMPLITUDE = 3, 0.7                               # 21179's
# Link of the Burning Chain
_LINK_COOLDOWN_MS, _LINK_MS, _LINK_STRENGTH = 120000, 15000, 100
# Cauterizing Band
_BAND_CHANCE, _BAND_ICD_MS = 20.0, 10000
_CAUTERIZE_MS, _CAUTERIZE_TICK_MS, _CAUTERIZE_POTENCY = 6000, 2000, 8.6   # spell power, a tick: about 415
# Perdition's Blade
_PERDITION_CHANCE, _PERDITION_ICD_MS, _PERDITION_POTENCY = 15.0, 10000, 180.0
# Spinal Reaper (Q16 B): the stock 21186's 150 mana and 20 rage, plus 20 runic power (rage and runic power x10)
_REAPER_ICD_MS, _REAPER_MANA, _REAPER_RAGE, _REAPER_RUNIC_POWER = 10000, 150, 200, 200
# Bonereaver's Edge
_BONEREAVER_CHANCE, _BONEREAVER_ICD_MS, _BONEREAVER_MS = 15.0, 3000, 10000
_BONEREAVER_ARP, _BONEREAVER_STACKS = 10, 3


def _proc_trigger(trigger_spell: int) -> Effect:
    """A PROC_TRIGGER_SPELL aura on the wearer: the engine casts `trigger_spell` (the tier's copy) at the proc
    target."""
    return Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=trigger_spell,
                  implicit_target_a=kit.TARGET_UNIT_CASTER)


def _done_proc(equip, flags: int, chance: float, cooldown_ms: int, type_mask: int = kit.PROC_SPELL_TYPE_DAMAGE) -> None:
    """A DONE row: landed hits (normal or critical), hit phase, a flat chance, an internal cooldown."""
    procs_on(equip, proc_flags=flags, spell_type_mask=type_mask, spell_phase_mask=kit.PROC_SPELL_PHASE_HIT,
             hit_mask=kit.PROC_HIT_NORMAL_OR_CRITICAL, chance=chance, cooldown_ms=cooldown_ms)


def _taken_proc(equip, flags: int, cooldown_ms: int, type_mask: int = _PROC_SPELL_TYPE_MASK_ALL) -> None:
    """A TAKEN row: no phase mask (LoadSpellProcs ignores it on TAKEN flags), landed hits, 100%, an internal
    cooldown."""
    procs_on(equip, proc_flags=flags, spell_type_mask=type_mask, hit_mask=kit.PROC_HIT_NORMAL_OR_CRITICAL,
             chance=100.0, cooldown_ms=cooldown_ms)


def _equip(spell_id: int, name: str, school: int, payout_id: int, desc: str, icon: int, notes: str, *, flags: int,
           chance: float) -> object:
    return kit.equip_aura(spell_id, name, school, [_proc_trigger(payout_id)], desc, icon, notes,
                          proc_type_mask=flags, proc_chance=int(chance))


def _strike(spell_id: int, name: str, school: int, potency: float, icon: int, desc: str, notes: str, *,
            visual: int = 0, **more) -> object:
    """A one-target damage payout cast by the wearer on the proc target: base potency only, direct, rebase exempt."""
    raw = kit.payout_raw(desc, **({'SpellVisualID_1': visual} if visual else {}), **more)
    return spell(
        id=spell_id, name=name, school=school, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=potency, potency_kind='direct',
                        rebase_exempt=True,  # a flat amount per item level (G7 A)
                        time_basis_ms=kit.PAYOUT_MS, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _self_buff(spell_id: int, name: str, school: int, duration_ms: int, effect: Effect, icon: int, visual: int,
               desc: str, aura_desc: str, notes: str, **more) -> object:
    """A visible buff on the wearer, triggered by an Equip proc."""
    return spell(
        id=spell_id, name=name, school=school, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=duration_ms, effects=[effect], spell_icon_id=icon,
        notes=notes,
        raw_overrides=kit.raw(desc, aura_desc, SpellVisualID_1=visual, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS,
                              **more),
    )


def _use_buff(spell_id: int, name: str, school: int, cooldown_ms: int, duration_ms: int, effect: Effect, icon: int,
              visual: int, desc: str, aura_desc: str, notes: str) -> object:
    """An item Use: a visible buff on the wearer, off the GCD, the item's cooldown on the spell."""
    return spell(
        id=spell_id, name=name, school=school, cast_time_ms=0, cooldown_ms=cooldown_ms, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=duration_ms, effects=[effect],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit.use_raw(desc, aura_desc, spell_level=1, SpellVisualID_1=visual),
    )


def _rating(mask: int, amount: int) -> Effect:
    return Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_RATING, base_points=amount - 1,
                  misc_value=mask, implicit_target_a=kit.TARGET_UNIT_CASTER)


def _stat(stat: int, amount: int) -> Effect:
    return Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_STAT, base_points=amount - 1, misc_value=stat,
                  implicit_target_a=kit.TARGET_UNIT_CASTER)


def _transform(spell_id: int, name: str, partner_key: str, desc: str, notes: str) -> object:
    """A weapon's Use that turns it into its partner (SUMMON_CHANGE_ITEM): the Heroic declaration names the partner's
    Heroic tier; the Normal copy names the partner's Normal tier (lib/item_spell_copies.py, G6 A)."""
    return spell(
        id=spell_id, name=name, school=School.NORMAL, category=_TRANSFORM_CATEGORY, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=_TRANSFORM_CATEGORY_COOLDOWN_MS, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=0, effects=[Effect(type=_SUMMON_CHANGE_ITEM, implicit_target_a=kit.TARGET_UNIT_CASTER)],
        spell_icon_id=_ICON_SUMMON_ITEM, notes=notes,
        raw_overrides=kit.use_raw(desc, SpellVisualID_1=_SV_SUMMON_ITEM,
                                  EffectItemType_1=item_key_refs.ref(partner_key, 'heroic')),
    )


def _melee_notes(item: str, stock: str, payout: int, chance: float, cooldown_ms: int, rate: str) -> str:
    return (f'Molten Core list, {item}, the Equip (G19, G20: the stock {stock} rebuilt on potency, a flat chance): a '
            f'passive PROC_TRIGGER_SPELL aura that casts {payout} on the enemy hit. spell_proc: landed melee swings '
            f'and melee abilities (0x14; ranged excluded), damage type, hit phase, normal or critical, {int(chance)}%, '
            f'{cooldown_ms // 1000} s internal cooldown ({rate}). Pure data: a data proc rolls once per target hit '
            '(Q13 B; the internal cooldown throttles a cleave). Item auras get no Proc Chance. scale="budget": the '
            'copy carries its own payout and proc row.')


# =====================================================================================================================
# Lucifron

# --- Lucifron's Lifted Doom (new trinket, Intellect, Versatility, Use; healer) ----------------------------------------

lifted_doom_heal_224601 = spell(
    id=224601, name="Lucifron's Lifted Doom", school=School.HOLY, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL, sp_potency=_DOOM_HEAL_POTENCY, potency_kind='heal',
                    time_basis_ms=kit.PAYOUT_MS, implicit_target_a=_TARGET_UNIT_TARGET_ALLY)],
    spell_icon_id=_ICON_REMOVE_CURSE,
    notes='Molten Core list, Lucifron\'s Lifted Doom: the extra heal (Q15 A: "heal for more" is a flat extra heal), '
          'cast by the wearer (triggered by 224600) on the unit its own heal landed on. Holy, spell power potency 58 '
          '(heal kind, T 1.5 s, G7 A: a healer item, the heal rule): about 2,098 at 1,160 in-combat spell power on '
          'the Heroic tier (3.65 a point from the level, 32.5 from spell power), the Normal copy x0.912 (about 1,913). '
          'Three a Use: about 52 HPS over the 2 min. DefenseType MAGIC (spell power and spell crit), '
          'SUPPRESS_CASTER_PROCS (it rolls no item, the Use\'s own aura included: triggered anyway). Look: stock '
          'Remove Curse 475 (SV 186, icon 195), the cleansing glow on the healed unit.',
    raw_overrides=kit.payout_raw('Heals the target for {pot1}.', SpellVisualID_1=_SV_REMOVE_CURSE),
)

lucifrons_lifted_doom_224600 = spell(
    id=224600, name="Lucifron's Lifted Doom", school=School.HOLY, cast_time_ms=0, cooldown_ms=_DOOM_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_DOOM_MS,
    effects=[_proc_trigger(lifted_doom_heal_224601.id)],
    spell_icon_id=_ICON_REMOVE_CURSE,
    notes='Molten Core list, Lucifron\'s Lifted Doom (Lucifron, new trinket, Intellect, Versatility; healer), the Use '
          '(designer: "your next 3 heals also remove a curse or magic effect and heal for more"; Q15 A): 2 min '
          'cooldown, off the GCD (StartRecoveryCategory 0; Cooldown Haste never touches an item\'s cooldown). 20 s on '
          'the wearer, a PROC_TRIGGER_SPELL aura with 3 charges that casts 224601 (the tier\'s) on the healed unit. '
          'spell_proc: landed positive magic and none class spells (0x4400), heal type (a heal over time '
          'application heals nothing at the hit and rolls nothing; its ticks are periodic), hit phase, normal or '
          'critical, 100%, 3 charges. spell_mc_item_lifted_doom: the wearer\'s own heal (never an item\'s), on a '
          'living friendly unit (the wearer included), one charge per cast (a Chain Heal or a Prayer of Healing '
          'spends one, on its first unit: CastStamp); after the extra heal it removes one curse harmful to the '
          'healed unit, else one harmful magic effect (Unit::GetDispellableAuraList, as a Remove Curse or a '
          'Cleanse would), none if it carries neither. A positive self Use with an APPLY_AURA effect: the bots\' '
          '"use trinket" presses it on generic boost. scale="budget": each tier its own Use, cooldown, proc row and '
          'heal (G26). SUPPRESS_CASTER_PROCS.',
    raw_overrides=kit.use_raw('Your next $n heals within $d also remove a curse or magic effect from their target and '
                              'heal it for an additional ' + pot_text(lifted_doom_heal_224601) + '.',
                              'Your next heals also remove a curse or magic effect and heal for '
                              + pot_text(lifted_doom_heal_224601) + ' more.',
                              spell_level=1, SpellVisualID_1=_SV_REMOVE_CURSE, ProcTypeMask=HEALS, ProcChance=100,
                              ProcCharges=_DOOM_CHARGES),
)
procs_on(lucifrons_lifted_doom_224600, proc_flags=HEALS, spell_type_mask=_PROC_SPELL_TYPE_HEAL,
         spell_phase_mask=kit.PROC_SPELL_PHASE_HIT, hit_mask=kit.PROC_HIT_NORMAL_OR_CRITICAL, chance=100.0,
         charges=_DOOM_CHARGES)
scripted_by(lucifrons_lifted_doom_224600, 'spell_mc_item_lifted_doom')

# =====================================================================================================================
# Magmadar

# --- Frenzied Hound's Fang (new trinket, Agility, Proc Chance, Equip) -------------------------------------------------

frenzy_224603 = _self_buff(
    224603, 'Frenzy', School.NORMAL, _FANG_MS, _rating(kit.CRIT_RATING_MASK, _FANG_CRIT), _ICON_ENRAGE, _SV_ENRAGE,
    'Increases your critical strike rating by $s1 for $d.', 'Critical strike rating increased by $s1.',
    'Molten Core list, Frenzied Hound\'s Fang: the buff 224602 triggers. 10 s on the wearer, crit rating +70 '
    '(MOD_RATING, the melee, ranged and spell crit mask; BasePoints 69 + DieSides 1); a new proc refreshes it (the '
    'internal cooldown is longer). On the secondary curve: the Normal copy reads +52 (x0.743). Visible, not passive. '
    'SUPPRESS_CASTER_PROCS. Look: Magmadar\'s Frenzy, stock Enrage 19451 (SV 5301, icon 957).',
)

frenzied_hounds_fang_224602 = _equip(
    224602, "Frenzied Hound's Fang", School.NORMAL, frenzy_224603.id,
    'Your melee and ranged attacks have a chance to send you into a Frenzy, increasing your critical strike rating by '
    '$224603s1 for $224603d.',
    _ICON_ENRAGE,
    'Molten Core list, Frenzied Hound\'s Fang (Magmadar, new trinket, Agility, Proc Chance), the Equip (designer: '
    '"proc: Frenzy, Crit for 10 sec"): a passive PROC_TRIGGER_SPELL aura that casts 224603 on the wearer. spell_proc: '
    'landed melee and ranged swings and abilities (0x154), damage type, hit phase, normal or critical, 10%, 45 s '
    'internal cooldown (one every 52.7 s at 1.3 landed attacks a second, up 0.19). Pure data. Item auras get no Proc '
    'Chance. scale="budget": the copy carries its own buff and proc row.',
    flags=kit.WEAPON_HITS, chance=_FANG_CHANCE,
)
_done_proc(frenzied_hounds_fang_224602, kit.WEAPON_HITS, _FANG_CHANCE, _FANG_ICD_MS)

# --- Earthshaker 17073 (two-hand mace, Strength, Versatility, Equip) -------------------------------------------------

earthshaker_stun_224605 = spell(
    id=224605, name='Earthshaker', school=School.NORMAL, mechanic=_MECHANIC_STUN, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=_QUAKE_STUN_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_STUN, mechanic=_MECHANIC_STUN,
                    implicit_target_a=_TARGET_DEST_TARGET_ENEMY, implicit_target_b=_TARGET_UNIT_DEST_AREA_ENEMY,
                    radius_yards=_QUAKE_RADIUS)],
    spell_icon_id=_ICON_EARTHSHAKER,
    notes='Molten Core list, Earthshaker 17073: the knockdown (the stock 21152 rebuilt: its 3 s stun, no damage), cast '
          'by the wearer (triggered by 224604) at the enemy hit\'s spot: the enemy hit and the enemies within 5 yd of '
          'it (TARGET_DEST_TARGET_ENEMY / TARGET_UNIT_DEST_AREA_ENEMY, MaxTargets 5). Mechanic STUN 12 on the spell '
          'and the effect, so stun immunity holds: bosses are immune and take nothing (F-8, approved). '
          'spell_mc_item_earthshaker (OnObjectAreaTargetSelect): keeps enemies a payout may reach (alive, attackable, '
          'in combat with the wearer or its group, not under a crowd control damage breaks, never a player or a '
          'player\'s unit) that the spot can see (IGNORE_LINE_OF_SIGHT: the engine\'s check from the wearer is '
          'skipped), the enemy hit first, then the nearest, 5 in all (G24). No number: the same spell on both tiers '
          '(the item declares it without scale=). DefenseType MAGIC, ALWAYS_HIT, NO_REFLECTION, '
          'SUPPRESS_CASTER_PROCS. Look: stock Earthshaker 21152 (SV 6043, icon 1460).',
    raw_overrides=kit.payout_raw('Knocks down the enemy and its nearby enemies for $d.', 'Stunned.',
                                 attributes_ex2=kit.ATTR2_IGNORE_LINE_OF_SIGHT, SpellVisualID_1=_SV_EARTHSHAKER,
                                 MaxTargets=_QUAKE_MAX_TARGETS),
)
scripted_by(earthshaker_stun_224605, 'spell_mc_item_earthshaker')

earthshaker_224604 = _equip(
    224604, 'Earthshaker', School.NORMAL, earthshaker_stun_224605.id,
    'Your melee hits have a chance to knock down the target and the enemies in combat within $224605a1 yd of it, '
    '$224605i in all, for $224605d.',
    _ICON_EARTHSHAKER,
    _melee_notes('Earthshaker 17073 (Magmadar, two-hand mace, Strength, Versatility)', 'Chance on hit 21152 (1 ppm)',
                 224605, _QUAKE_CHANCE, _QUAKE_ICD_MS, 'one every 20 + 15.4 = 35.4 s; utility, not sized; bosses are '
                 'immune to stuns').replace('scale="budget": the copy carries its own payout and proc row.',
                                            'Declared without scale= (a stun has no number): one spell for both '
                                            'tiers.'),
    flags=kit.MELEE_HITS, chance=_QUAKE_CHANCE,
)
_done_proc(earthshaker_224604, kit.MELEE_HITS, _QUAKE_CHANCE, _QUAKE_ICD_MS)

# --- Eskhandar's Right Claw 18203 (fist weapon, main hand, Agility, Crit, Equip) --------------------------------------

eskhandars_rage_224607 = _self_buff(
    224607, "Eskhandar's Rage", School.NORMAL, _CLAW_MS, _rating(kit.HASTE_RATING_MASK, _CLAW_HASTE),
    _ICON_ESKHANDARS_RAGE, _SV_ESKHANDARS_RAGE,
    'Increases your haste rating by $s1 for $d.', 'Haste rating increased by $s1.',
    'Molten Core list, Eskhandar\'s Right Claw 18203: the buff 224606 triggers (G5 A: the stock 22640, +300 haste '
    'rating for 5 s at 2.4 procs a minute, rebuilt on the level 60 curve). 5 s on the wearer, haste rating +100 '
    '(MOD_RATING, melee, ranged and spell haste; BasePoints 99 + DieSides 1); the Normal copy reads +74 (x0.743, far '
    'under the stock 300, a 3.3.5 number: risk 7). SUPPRESS_CASTER_PROCS. Look: stock 22640 (SV 1508, icon 1562).',
)

eskhandars_right_claw_224606 = _equip(
    224606, "Eskhandar's Right Claw", School.NORMAL, eskhandars_rage_224607.id,
    'Your melee hits have a chance to increase your haste rating by $224607s1 for $224607d.',
    _ICON_ESKHANDARS_RAGE,
    _melee_notes('Eskhandar\'s Right Claw 18203 (Magmadar, fist weapon, main hand, Agility, Crit; G5 A)',
                 'Chance on hit 22640 (2.4 ppm)', 224607, _CLAW_CHANCE, _CLAW_ICD_MS,
                 'one every 37.7 s at 1.3 landed melee hits a second, up 0.13'),
    flags=kit.MELEE_HITS, chance=_CLAW_CHANCE,
)
_done_proc(eskhandars_right_claw_224606, kit.MELEE_HITS, _CLAW_CHANCE, _CLAW_ICD_MS)

# =====================================================================================================================
# Gehennas

# --- Ring of Spell Power 19147 (ring, Proc Chance, Equip) -------------------------------------------------------------

molten_insight_224609 = _self_buff(
    224609, 'Molten Insight', School.FIRE, _RING_MS, _stat(_STAT_INTELLECT, _RING_INTELLECT), _ICON_OBSIDIAN_INSIGHT,
    _SV_OBSIDIAN_INSIGHT,
    'Increases your Intellect by $s1 for $d.', 'Intellect increased by $s1.',
    'Molten Core list, Ring of Spell Power 19147: the buff 224608 triggers. 10 s on the wearer, Intellect +105 '
    '(MOD_STAT, BasePoints 104 + DieSides 1; spell power follows through the half-Intellect rule); a new proc '
    'refreshes it. A primary stat: the Normal copy reads +96 (x0.912). SUPPRESS_CASTER_PROCS. Look: stock Obsidian '
    'Insight 26166 (SV 335, icon 1790).',
)

ring_of_spell_power_224608 = _equip(
    224608, 'Ring of Spell Power', School.FIRE, molten_insight_224609.id,
    'Your damaging and healing spells have a chance to increase your Intellect by $224609s1 for $224609d.',
    _ICON_OBSIDIAN_INSIGHT,
    'Molten Core list, Ring of Spell Power 19147 (Gehennas, ring, Proc Chance), the Equip (designer: "proc: '
    'Intellect for 10 sec"; the stock +33 spell power 18050 dropped, G19): a passive PROC_TRIGGER_SPELL aura that '
    'casts 224609 on the wearer. spell_proc: landed harmful and positive magic and none class spells (0x15400), '
    'damage or heal type (a buff or a debuff that neither damages nor heals rolls nothing), hit phase, normal or '
    'critical, 10%, 45 s internal cooldown (one every 59.9 s at 0.67 casts a second, up 0.17). Pure data. Item auras '
    'get no Proc Chance. scale="budget": the copy carries its own buff and proc row.',
    flags=DAMAGING_AND_HEALING_SPELLS, chance=_RING_CHANCE,
)
_done_proc(ring_of_spell_power_224608, DAMAGING_AND_HEALING_SPELLS, _RING_CHANCE, _RING_ICD_MS,
           type_mask=kit.PROC_SPELL_TYPE_DAMAGE | _PROC_SPELL_TYPE_HEAL)

# =====================================================================================================================
# Garr

# --- Gutgore Ripper 17071 (dagger, one hand, Agility, Versatility, Equip) --------------------------------------------

shadow_bolt_224611 = _strike(
    224611, 'Shadow Bolt', School.SHADOW, _GUTGORE_POTENCY, _ICON_SHADOW_BOLT,
    'Sends a shadowy bolt at the enemy for {pot1} Shadow damage.',
    'Molten Core list, Gutgore Ripper 17071: the bolt (the stock 21151 rebuilt on potency, Q17 B: its -26 all stats '
    'debuff dropped, the bolt carries the whole budget), cast by the wearer (triggered by 224610) on the enemy hit. '
    'Shadow, base potency 180 only (rebase exempt, T 1.5 s: about 482 at level 60 on the Heroic tier, the Normal '
    'copy about 439; stock 75). One every 15.1 s: about 32 DPS. 100 yd (a triggered cast still checks range). '
    'DefenseType MAGIC, ALWAYS_HIT, NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: stock 21151 (SV 1503, icon 213).',
    visual=_SV_GUTGORE,
)

gutgore_ripper_224610 = _equip(
    224610, 'Gutgore Ripper', School.SHADOW, shadow_bolt_224611.id,
    'Your melee hits have a chance to send a shadowy bolt at the target for ' + pot_text(shadow_bolt_224611)
    + ' Shadow damage.',
    _ICON_SHADOW_BOLT,
    _melee_notes('Gutgore Ripper 17071 (Garr, dagger, Agility, Versatility)', 'Chance on hit 21151 (2.2 ppm)', 224611,
                 _GUTGORE_CHANCE, _GUTGORE_ICD_MS, 'one every 15.1 s at 1.3 landed melee hits a second, about 32 DPS'),
    flags=kit.MELEE_HITS, chance=_GUTGORE_CHANCE,
)
_done_proc(gutgore_ripper_224610, kit.MELEE_HITS, _GUTGORE_CHANCE, _GUTGORE_ICD_MS)

# --- Drillborer Disk 17066 (shield, Strength, Block, Equip; tank) ----------------------------------------------------

drillborer_thorns_224613 = _strike(
    224613, 'Thorns', School.ARCANE, _THORNS_POTENCY, _ICON_THORNS,
    'Deals {pot1} Arcane damage to the attacker.',
    'Molten Core list, Drillborer Disk 17066: the thorns (the stock 15438, a flat 3 Arcane damage shield, rebuilt as a '
    'proc, never a DAMAGE_SHIELD: the engine prices a damage shield twice off a stale snapshot, dire_maul_effects.py), '
    'cast by the wearer (triggered by 224612) at the attacker that struck it in melee. Arcane, base potency 18 only '
    '(rebase exempt, T 1.5 s: about 48 at level 60 on the Heroic tier, the Normal copy about 44; stock 3), at most '
    'one every 2 s: about 24 DPS, a tank\'s share. 100 yd. DefenseType MAGIC, ALWAYS_HIT, NO_REFLECTION, '
    'SUPPRESS_CASTER_PROCS. Look: no visual (the stock thorns had none), Thorns icon 19.',
)

drillborer_disk_224612 = _equip(
    224612, 'Drillborer Disk', School.ARCANE, drillborer_thorns_224613.id,
    'When struck in melee, deals ' + pot_text(drillborer_thorns_224613) + ' Arcane damage to the attacker. This '
    'effect cannot occur more than once every 2 sec.',
    _ICON_THORNS,
    'Molten Core list, Drillborer Disk 17066 (Garr, shield, Strength, Block; tank), the Equip (designer: "keeps its '
    'thorns"; the stock 15438 thorns and the block value 22852 dropped, the block value absorbed by the budget): a '
    'passive PROC_TRIGGER_SPELL aura. spell_proc: landed melee hits taken (auto attacks and melee abilities, 0x28), '
    'every spell type, no phase mask (a TAKEN row), normal or critical, 100%, 2 s internal cooldown (a pack pays what '
    'one boss swinging every 2 s pays). The engine casts the trigger at the attacker (the actor). Pure data. Item '
    'auras get no Proc Chance. scale="budget".',
    flags=MELEE_TAKEN, chance=100.0,
)
_taken_proc(drillborer_disk_224612, MELEE_TAKEN, _THORNS_ICD_MS)

# =====================================================================================================================
# Shazzrah

# --- Shazzrah's Gate Shard (new trinket, Intellect, Proc Chance, Equip) ----------------------------------------------

arcane_burst_224615 = _strike(
    224615, 'Arcane Burst', School.ARCANE, _GATE_POTENCY, _ICON_ARCANE_BURST,
    'Blasts the enemy for {pot1} Arcane damage.',
    'Molten Core list, Shazzrah\'s Gate Shard: the burst, cast by the wearer (triggered by 224614) on the enemy its '
    'spell hit. Arcane, base potency 240 only (rebase exempt, T 1.5 s: about 642 at level 60 on the Heroic tier, the '
    'Normal copy about 586). One every 20 s at 0.67 casts a second: about 32 DPS. 100 yd. DefenseType MAGIC, '
    'ALWAYS_HIT, NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: stock Arcane Burst 568 (SV 965, icon 122), Shazzrah\'s '
    'Arcane Explosion look.',
    visual=_SV_ARCANE_BURST,
)

shazzrahs_gate_shard_224614 = _equip(
    224614, "Shazzrah's Gate Shard", School.ARCANE, arcane_burst_224615.id,
    'Your damaging spells have a chance to blast the target with an Arcane burst for ' + pot_text(arcane_burst_224615)
    + ' Arcane damage.',
    _ICON_ARCANE_BURST,
    'Molten Core list, Shazzrah\'s Gate Shard (Shazzrah, new trinket, Intellect, Proc Chance), the Equip (designer: '
    '"proc: an Arcane burst on the target"): a passive PROC_TRIGGER_SPELL aura that casts 224615 on the enemy hit. '
    'spell_proc: landed harmful magic and none class spells (0x11000), damage type, hit phase (a damage over time '
    'application with no initial hit rolls nothing), normal or critical, 15%, 10 s internal cooldown. Pure data: an '
    'area spell rolls once per enemy hit (Q13 B), the internal cooldown throttles it. Item auras get no Proc Chance. '
    'scale="budget": the copy carries its own payout and proc row.',
    flags=kit.HARMFUL_SPELLS, chance=_GATE_CHANCE,
)
_done_proc(shazzrahs_gate_shard_224614, kit.HARMFUL_SPELLS, _GATE_CHANCE, _GATE_ICD_MS)

# =====================================================================================================================
# Baron Geddon

# --- Shard of the Flame 17082 (trinket, Versatility, Mastery, Equip; tank) -------------------------------------------

flame_resolve_224617 = _self_buff(
    224617, 'Flame Resolve', School.FIRE, _SHARD_MS, _rating(_VERSATILITY_RATING_MASK, _SHARD_VERSATILITY),
    _ICON_VITALITY, _SV_FIRE_SHIELD,
    'Increases your versatility rating by $s1 for $d.', 'Versatility rating increased by $s1.',
    'Molten Core list, Shard of the Flame 17082: the buff 224616 triggers. 15 s on the wearer, versatility rating +40 '
    '(MOD_RATING, CR_VERSATILITY 21; BasePoints 39 + DieSides 1); the Normal copy reads +30 (x0.743). '
    'SUPPRESS_CASTER_PROCS. Look: stock Fire Shield 134\'s SV 289 and the stock Vitality 23210\'s icon 321.',
)

shard_of_the_flame_224616 = _equip(
    224616, 'Shard of the Flame', School.FIRE, flame_resolve_224617.id,
    'When struck or healed, increases your versatility rating by $224617s1 for $224617d. This effect cannot occur '
    'more than once every 45 sec.',
    _ICON_VITALITY,
    'Molten Core list, Shard of the Flame 17082 (Baron Geddon, trinket, Versatility, Mastery; tank), the Equip '
    '(designer: "proc: Versatility for 15 sec when struck or healed"; the stock Vitality 23210 dropped, G19; set 241 '
    'cleared, G8): a passive PROC_TRIGGER_SPELL aura that casts 224617 on the wearer (the buff targets the caster '
    'whatever unit the proc names). spell_proc: landed melee and ranged hits taken (0x28 | 0x280) and landed heals '
    'taken (positive magic and none class, 0x8800), damage or heal type, no phase mask (a TAKEN row), normal or '
    'critical, 100%, 45 s internal cooldown (up 0.33 while it tanks). Heal over time ticks are periodic and never '
    'roll. Pure data. Item auras get no Proc Chance. scale="budget".',
    flags=STRUCK_OR_HEALED, chance=100.0,
)
_taken_proc(shard_of_the_flame_224616, STRUCK_OR_HEALED, _SHARD_ICD_MS,
            type_mask=kit.PROC_SPELL_TYPE_DAMAGE | _PROC_SPELL_TYPE_HEAL)

# --- Talisman of Ephemeral Power 18820 (trinket, Intellect, Crit, Use) -----------------------------------------------

ephemeral_power_224618 = _use_buff(
    224618, 'Ephemeral Power', School.ARCANE, _TALISMAN_COOLDOWN_MS, _TALISMAN_MS,
    _stat(_STAT_INTELLECT, _TALISMAN_INTELLECT), _ICON_EPHEMERAL_POWER, _SV_EPHEMERAL_POWER,
    'Increases your Intellect by $s1 for $d.', 'Intellect increased by $s1.',
    'Molten Core list, Talisman of Ephemeral Power 18820 (Baron Geddon, trinket, Intellect, Crit), the Use (designer: '
    '"keeps its Use"; G11 A: the stock 23271\'s +175 spell power becomes Intellect, spell power comes from potency '
    'rules): 90 s cooldown (the stock one), off the GCD. 15 s on the wearer, Intellect +75 (MOD_STAT, BasePoints 74 + '
    'DieSides 1); the Normal copy +68 (x0.912). The stock shared trinket category 1141 is dropped: about 100 stock '
    'trinkets and a few minted tier rows of stock items share it, no custom gear Use does (ZG, ST), so the Talisman '
    'now shares no cooldown with another trinket. A positive self Use with an APPLY_AURA effect: the bots press it on '
    'generic boost. scale="budget": each tier its own Use and cooldown (G26). SUPPRESS_CASTER_PROCS. Look: stock '
    '23271 (SV 969, icon 502).',
)

# =====================================================================================================================
# Sulfuron Harbinger

# --- Shadowstrike 17074 (polearm, Agility, Cooldown Haste, Equip and Use) --------------------------------------------

drain_life_224620 = spell(
    id=224620, name='Drain Life', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=_HEALTH_LEECH, base_potency=_STRIKE_POTENCY, potency_kind='direct',
                    rebase_exempt=True,  # a flat amount per item level (G7 A)
                    time_basis_ms=kit.PAYOUT_MS, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_DRAIN_LIFE,
    notes='Molten Core list, Shadowstrike 17074: the drain (the stock 21170, 100 to 180, rebuilt on potency in the '
          'same shape), cast by the wearer (triggered by 224619) on the enemy hit. Shadow, a health leech '
          '(SPELL_EFFECT_HEALTH_LEECH), base potency 320 only (rebase exempt, T 1.5 s: about 856 at level 60 on the '
          'Heroic tier, the Normal copy about 781); the wearer heals for the damage drained (EffectMultipleValue 1: '
          'Spell::DoSpellHitOnUnit heals the caster by the damage dealt; the Sunken Temple Fist of the Damned shape). '
          'One every 15.1 s: about 57 DPS (a two-hander) and as much healing. 100 yd. DefenseType MAGIC, ALWAYS_HIT, '
          'NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: stock 21170 (SV 64, icon 546).',
    raw_overrides=kit.payout_raw('Drains {pot1} health from the enemy and heals you for the amount drained.',
                                 SpellVisualID_1=_SV_DRAIN_LIFE, EffectMultipleValue_1=1.0),
)

shadowstrike_224619 = _equip(
    224619, 'Shadowstrike', School.SHADOW, drain_life_224620.id,
    'Your melee hits have a chance to drain ' + pot_text(drain_life_224620) + ' health from the target and heal you '
    'for the amount drained.',
    _ICON_DRAIN_LIFE,
    _melee_notes('Shadowstrike 17074 (Sulfuron Harbinger, polearm, Agility, Cooldown Haste)',
                 'Chance on hit 21170 (2 ppm)', 224620, _STRIKE_CHANCE, _STRIKE_ICD_MS,
                 'one every 15.1 s at 1.3 landed melee hits a second, about 57 DPS'),
    flags=kit.MELEE_HITS, chance=_STRIKE_CHANCE,
)
_done_proc(shadowstrike_224619, kit.MELEE_HITS, _STRIKE_CHANCE, _STRIKE_ICD_MS)

summon_thunderstrike_224621 = _transform(
    224621, 'Summon Thunderstrike', 'mc_thunderstrike', 'Transforms Shadowstrike into Thunderstrike.',
    'Molten Core list, Shadowstrike 17074, the Use (designer: "keeps ... its change into Thunderstrike"; G6 A, the '
    'stock 21180 rebuilt per tier): SUMMON_CHANGE_ITEM, the engine replaces the used item with EffectItemType_1 and '
    'keeps its enchants and durability. EffectItemType_1 = item_key_refs.ref("mc_thunderstrike", "heroic") here; the '
    'Normal copy names the "normal" tier (lib/item_spell_copies.py: a copy\'s item references follow its tier), which '
    'resolves to the stock 17223, so each tier turns into its own Thunderstrike. Category 1150 with a 60 s category '
    'cooldown (the stock items\' spellcategory_2 and cooldown, here on the spell so every tier\'s copy carries it; '
    'the item columns stay at their defaults), shared with the four transforms: no flip back for 60 s. Off the GCD. '
    'Not an aura (a transform, not a buff): the bots never press it (UseTrinketAction reads the trinket slots only); '
    'a bot keeps the form it holds. scale="budget" (only the item reference differs per tier). SUPPRESS_CASTER_PROCS. '
    'Look: stock 21180 (SV 76, icon 1).',
)

# --- Thunderstrike 17223 (polearm, the partner, Equip and Use) -------------------------------------------------------

chain_lightning_224623 = spell(
    id=224623, name='Chain Lightning', school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=_STRIKE_POTENCY, potency_kind='direct',
                    rebase_exempt=True,  # a flat amount per item level (G7 A)
                    time_basis_ms=kit.PAYOUT_MS, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY,
                    chain_targets=_CHAIN_TARGETS)],
    spell_icon_id=_ICON_CHAIN_LIGHTNING,
    notes='Molten Core list, Thunderstrike 17223: the lightning (the stock 21179, 150 to 250 on up to 3 targets, '
          'rebuilt on potency in the same shape), cast by the wearer (triggered by 224622) on the enemy hit. Nature, '
          'base potency 320 only (rebase exempt, T 1.5 s: about 856 on the enemy hit at level 60 on the Heroic tier, '
          'the Normal copy about 781), 3 targets (EffectChainTargets 3), each jump x0.7 (EffectChainAmplitude 0.7, '
          '21179\'s: about 599 and 419), the engine\'s 10 yd magic jump. Sized on the enemy hit alone (57 DPS); the '
          'jumps are a bonus on packs. spell_mc_item_thunderstrike (OnObjectAreaTargetSelect on the chain): the enemy '
          'hit stays; a jump lands only on an enemy a payout may reach (alive, attackable, in combat with the wearer '
          'or its group, not under a crowd control damage breaks, never a player or a player\'s unit), at most 3 in '
          'all (G24). 100 yd. DefenseType MAGIC, ALWAYS_HIT, NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: stock 21179 '
          '(SV 7303, icon 62, Speed 20).',
    raw_overrides=kit.payout_raw('Blasts up to 3 enemies for {pot1} Nature damage. Each target after the first takes '
                                 'less damage.', SpellVisualID_1=_SV_CHAIN_LIGHTNING, Speed=_CHAIN_LIGHTNING_SPEED,
                                 EffectChainAmplitude_1=_CHAIN_AMPLITUDE),
)
scripted_by(chain_lightning_224623, 'spell_mc_item_thunderstrike')

thunderstrike_224622 = _equip(
    224622, 'Thunderstrike', School.NATURE, chain_lightning_224623.id,
    'Your melee hits have a chance to blast the target with lightning for ' + pot_text(chain_lightning_224623)
    + ' Nature damage, jumping to up to 2 other enemies in combat. Each target after the first takes less damage.',
    _ICON_CHAIN_LIGHTNING,
    _melee_notes('Thunderstrike 17223 (Sulfuron Harbinger, the Q6 A partner of Shadowstrike; polearm, its stats)',
                 'Chance on hit 21179 (2 ppm)', 224623, _STRIKE_CHANCE, _STRIKE_ICD_MS,
                 'one every 15.1 s at 1.3 landed melee hits a second, about 57 DPS on one target'),
    flags=kit.MELEE_HITS, chance=_STRIKE_CHANCE,
)
_done_proc(thunderstrike_224622, kit.MELEE_HITS, _STRIKE_CHANCE, _STRIKE_ICD_MS)

summon_shadowstrike_224624 = _transform(
    224624, 'Summon Shadowstrike', 'mc_shadowstrike', 'Transforms Thunderstrike into Shadowstrike.',
    'Molten Core list, Thunderstrike 17223, the Use (G6 A, the stock 21181 rebuilt per tier): SUMMON_CHANGE_ITEM to '
    'EffectItemType_1 = item_key_refs.ref("mc_shadowstrike", "heroic"); the Normal copy names "normal", the stock '
    '17074. Category 1150, 60 s category cooldown on the spell (shared with Summon Thunderstrike). Off the GCD. Not an '
    'aura: the bots never press it. scale="budget" (only the item reference differs per tier). SUPPRESS_CASTER_PROCS. '
    'Look: stock 21181 (SV 76, icon 1).',
)

# =====================================================================================================================
# Golemagg the Incinerator

# --- Link of the Burning Chain (new trinket, Strength, Cooldown Haste, Use) ------------------------------------------

burning_chain_224625 = _use_buff(
    224625, 'Burning Chain', School.FIRE, _LINK_COOLDOWN_MS, _LINK_MS, _stat(_STAT_STRENGTH, _LINK_STRENGTH),
    _ICON_EARTHSTRIKE, _SV_EARTHSTRIKE,
    'Increases your Strength by $s1 for $d.', 'Strength increased by $s1.',
    'Molten Core list, Link of the Burning Chain (Golemagg the Incinerator, new trinket, Strength, Cooldown Haste), '
    'the Use (designer: "Use: Strength for 15 sec"): 2 min cooldown, off the GCD. 15 s on the wearer, Strength +100 '
    '(MOD_STAT, BasePoints 99 + DieSides 1); the Normal copy +91 (x0.912). 12.5 points over the 2 min. A positive '
    'self Use with an APPLY_AURA effect: the bots press it on generic boost. scale="budget": each tier its own Use '
    'and cooldown (G26). SUPPRESS_CASTER_PROCS. Look: stock Earthstrike 25891 (SV 3160, icon 263).',
)

# =====================================================================================================================
# Majordomo Executus

# --- Cauterizing Band 19140 (ring, Mastery, Equip; healer) -----------------------------------------------------------

cauterize_224627 = spell(
    id=224627, name='Cauterize', school=School.FIRE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=_CAUTERIZE_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_HEAL, sp_potency=_CAUTERIZE_POTENCY,
                    potency_kind='heal_periodic', amplitude=_CAUTERIZE_TICK_MS,
                    implicit_target_a=_TARGET_UNIT_TARGET_ALLY)],
    spell_icon_id=_ICON_CAUTERIZING_HEAL,
    notes='Molten Core list, Cauterizing Band 19140: the mend, cast by the wearer (triggered by 224626) on the unit '
          'its heal landed on. Fire, a heal every 2 s for 6 s (3 ticks), spell power potency 8.6 a tick (heal over '
          'time, G7 A: a healer item, the heal rule): about 415 a tick, 1,244 in all at 1,160 in-combat spell power '
          'on the Heroic tier, the Normal copy about 1,135. One every 17.5 s at 0.67 heals a second: about 71 HPS. No '
          'stacks: a new one refreshes it. Positive, no dispel type. DefenseType MAGIC, SUPPRESS_CASTER_PROCS (its '
          'ticks are periodic and roll nothing anyway). Look: stock Cauterizing Heal 69733 (SV 285, icon 683).',
    raw_overrides=kit.raw('Heals the target for {pot1} every $t1 sec for $d.', 'Heals {pot1} every $t1 sec.',
                          spell_level=1, DefenseType=kit.DMG_CLASS_MAGIC, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS,
                          SpellVisualID_1=_SV_CAUTERIZING_HEAL),
)

cauterizing_band_224626 = _equip(
    224626, 'Cauterizing Band', School.FIRE, cauterize_224627.id,
    'Your heals have a chance to cauterize the target, healing it for ' + pot_text(cauterize_224627) + ' every '
    '$224627t1 sec for $224627d.',
    _ICON_CAUTERIZING_HEAL,
    'Molten Core list, Cauterizing Band 19140 (Majordomo Executus, ring, Mastery; healer), the Equip (designer: '
    '"proc: a heal also mends the target over 6 sec"): a passive PROC_TRIGGER_SPELL aura that casts 224627 on the '
    'healed unit (the action target: the wearer is the actor). spell_proc: landed positive magic and none class '
    'spells (0x4400), heal type (a heal over time application heals nothing at the hit and rolls nothing), hit phase, '
    'normal or critical, 20%, 10 s internal cooldown. Pure data: a Chain Heal rolls once per unit it heals (Q13 B), '
    'the internal cooldown throttles it. Item auras get no Proc Chance. scale="budget": the copy carries its own '
    'mend and proc row.',
    flags=HEALS, chance=_BAND_CHANCE,
)
_done_proc(cauterizing_band_224626, HEALS, _BAND_CHANCE, _BAND_ICD_MS, type_mask=_PROC_SPELL_TYPE_HEAL)

# =====================================================================================================================
# Ragnaros

# --- Essence of the Pure Flame 18815 (trinket, Dodge, Mastery, Equip; tank) ------------------------------------------

fiery_aura_224629 = _strike(
    224629, 'Fiery Aura', School.FIRE, _THORNS_POTENCY, _ICON_THORNS,
    'Deals {pot1} Fire damage to the attacker.',
    'Molten Core list, Essence of the Pure Flame 18815: the fire (the stock 23266, a flat 13 Fire damage shield, '
    'rebuilt as a proc, never a DAMAGE_SHIELD: dire_maul_effects.py), cast by the wearer (triggered by 224628) at the '
    'attacker that struck it in melee. Fire, base potency 18 only (rebase exempt, T 1.5 s: about 48 at level 60 on '
    'the Heroic tier, the Normal copy about 44; stock 13), at most one every 2 s: about 24 DPS, a tank\'s share. '
    '100 yd. DefenseType MAGIC, ALWAYS_HIT, NO_REFLECTION, SUPPRESS_CASTER_PROCS. Its own spell (a separate family '
    'from the Disk\'s 224613). Look: no visual (the stock aura had none), icon 19.',
)

essence_of_the_pure_flame_224628 = _equip(
    224628, 'Essence of the Pure Flame', School.FIRE, fiery_aura_224629.id,
    'When struck in melee, deals ' + pot_text(fiery_aura_224629) + ' Fire damage to the attacker. This effect cannot '
    'occur more than once every 2 sec.',
    _ICON_THORNS,
    'Molten Core list, Essence of the Pure Flame 18815 (Ragnaros, trinket, Dodge, Mastery; tank), the Equip (designer: '
    '"keeps its fire when struck"; the stock 23266 dropped, G19): a passive PROC_TRIGGER_SPELL aura. spell_proc: '
    'landed melee hits taken (0x28), every spell type, no phase mask (a TAKEN row), normal or critical, 100%, 2 s '
    'internal cooldown. The engine casts the trigger at the attacker. Pure data. Item auras get no Proc Chance. '
    'scale="budget".',
    flags=MELEE_TAKEN, chance=100.0,
)
_taken_proc(essence_of_the_pure_flame_224628, MELEE_TAKEN, _THORNS_ICD_MS)

# --- Perdition's Blade 18816 (dagger, one hand, Agility, Cooldown Haste, Equip) --------------------------------------

firebolt_224631 = _strike(
    224631, 'Firebolt', School.FIRE, _PERDITION_POTENCY, _ICON_FIREBOLT,
    'Blasts the enemy for {pot1} Fire damage.',
    'Molten Core list, Perdition\'s Blade 18816: the Firebolt (the stock 23267, 40 to 56, rebuilt on potency), cast by '
    'the wearer (triggered by 224630) on the enemy hit. Fire, base potency 180 only (rebase exempt, T 1.5 s: about '
    '482 at level 60 on the Heroic tier, the Normal copy about 439). One every 15.1 s: about 32 DPS. Its own range '
    'row, 100 yd (the stock spell\'s live range overlay 30202 does not carry to a new spell). DefenseType MAGIC, '
    'ALWAYS_HIT, NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: stock 23267 (SV 143, icon 12).',
    visual=_SV_FIREBOLT,
)

perditions_blade_224630 = _equip(
    224630, "Perdition's Blade", School.FIRE, firebolt_224631.id,
    'Your melee hits have a chance to blast the target for ' + pot_text(firebolt_224631) + ' Fire damage.',
    _ICON_FIREBOLT,
    _melee_notes('Perdition\'s Blade 18816 (Ragnaros, dagger, Agility, Cooldown Haste)',
                 'Chance on hit 23267 (2.2 ppm)', 224631, _PERDITION_CHANCE, _PERDITION_ICD_MS,
                 'one every 15.1 s at 1.3 landed melee hits a second, about 32 DPS'),
    flags=kit.MELEE_HITS, chance=_PERDITION_CHANCE,
)
_done_proc(perditions_blade_224630, kit.MELEE_HITS, _PERDITION_CHANCE, _PERDITION_ICD_MS)

# --- Spinal Reaper 17104 (two-hand axe, Strength, Proc Chance, Equip) ------------------------------------------------

spinal_reaper_restore_224633 = spell(
    id=224633, name='Spinal Reaper', school=School.NORMAL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.ENERGIZE, base_points=_REAPER_MANA - 1, misc_value=_POWER_MANA,
                    implicit_target_a=kit.TARGET_UNIT_CASTER),
             Effect(type=EffectType.ENERGIZE, base_points=_REAPER_RAGE - 1, misc_value=_POWER_RAGE,
                    implicit_target_a=kit.TARGET_UNIT_CASTER),
             Effect(type=EffectType.ENERGIZE, base_points=_REAPER_RUNIC_POWER - 1, misc_value=_POWER_RUNIC_POWER,
                    implicit_target_a=kit.TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_SPINAL_REAPER,
    notes='Molten Core list, Spinal Reaper 17104: the restore (the stock 21186 rebuilt in the same shape, Q16 B adds '
          'runic power), cast by the wearer on itself (triggered by 224632). Three ENERGIZE effects: 150 mana (the '
          'stock\'s), 20 rage (200, the engine stores rage x10) and 20 runic power (200, x10); the engine gives each '
          'unit only the powers it has (a warrior has no mana, a Death Knight no rage), as the stock spell did. No '
          'number scales: a plain ENERGIZE is not an aura, so the copy builder would keep it (scale_amount acts on '
          'aura effects only); the item declares it without scale= and both tiers restore the same (designer '
          'question, STAGE-FX report). SUPPRESS_CASTER_PROCS. Look: stock 21186 (SV 32, icon 70).',
    raw_overrides=kit.raw('Restores $s1 mana, $/10;s2 rage or $/10;s3 runic power.', spell_level=1,
                          SpellVisualID_1=_SV_SPINAL_REAPER, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)

spinal_reaper_224632 = kit.equip_aura(
    224632, 'Spinal Reaper', School.NORMAL, [_proc_trigger(spinal_reaper_restore_224633.id)],
    'When you kill a target that yields experience or honor, restores $224633s1 mana, $/10;224633s2 rage or '
    '$/10;224633s3 runic power. This effect cannot occur more than once every 10 sec.',
    _ICON_SPINAL_REAPER_AURA,
    'Molten Core list, Spinal Reaper 17104 (Ragnaros, two-hand axe, Strength, Proc Chance), the Equip (designer: '
    '"keeps its on-kill effect"; the stock 21185 and its +34 attack power 15806 dropped, G19): a passive '
    'PROC_TRIGGER_SPELL aura that casts 224633 (a self restore: TARGET_UNIT_CASTER whatever the proc target). '
    'spell_proc: a killing blow (PROC_FLAG_KILL 0x2, as stock), PROC_ATTR_REQ_EXP_OR_HONOR (the stock 21185 row\'s '
    'AttributesMask 1: the victim yields experience or honor), 100%, 10 s internal cooldown (the stock one), no phase '
    'or hit mask. Pure data. Item auras get no Proc Chance. Declared without scale= (no number the copy builder '
    'scales): one spell for both tiers.',
    proc_type_mask=kit.PROC_FLAG_KILL, proc_chance=100,
)
procs_on(spinal_reaper_224632, proc_flags=kit.PROC_FLAG_KILL, attributes_mask=_PROC_ATTR_REQ_EXP_OR_HONOR,
         chance=100.0, cooldown_ms=_REAPER_ICD_MS)

# --- Bonereaver's Edge 17076 (two-hand sword, Strength, Crit, Equip) -------------------------------------------------

bonereavers_edge_buff_224635 = _self_buff(
    224635, "Bonereaver's Edge", School.SHADOW, _BONEREAVER_MS,
    _rating(_ARMOR_PENETRATION_RATING_MASK, _BONEREAVER_ARP), _ICON_BONEREAVER, _SV_BONEREAVER,
    'You gain $s1 armor penetration rating for $d. This effect stacks up to $u times.',
    'Armor penetration rating increased by $s1.',
    'Molten Core list, Bonereaver\'s Edge 17076: the buff 224634 triggers (the stock 21153, +100 armor penetration '
    'rating a stack, rebuilt on the level 60 curve). 10 s on the wearer, armor penetration rating +10 a stack '
    '(MOD_RATING, CR_ARMOR_PENETRATION 24; BasePoints 9 + DieSides 1), stacks to 3 (CumulativeAura 3, the stock '
    'one); each proc adds a stack and refreshes the duration. 3 stacks (+30, about 7.0% of the armor cap at 4.27 '
    'rating a 1%) take a level 63 boss\'s 4,641 armor to about 4,362 (Unit::CalcArmorReducedDamage): +2.7% physical '
    'damage, about 68 DPS at 2,500, over the 57 target because a stack keeps the +10 floor (G21; +8 would read 54). '
    'The Normal copy reads +7 a stack (x0.743; a rating takes no floor). SUPPRESS_CASTER_PROCS. Look: stock 21153 '
    '(SV 7577, icon 544).',
    CumulativeAura=_BONEREAVER_STACKS,
)

bonereavers_edge_224634 = _equip(
    224634, "Bonereaver's Edge", School.SHADOW, bonereavers_edge_buff_224635.id,
    'Your melee hits have a chance to increase your armor penetration rating by $224635s1 for $224635d. This effect '
    'stacks up to $224635u times.',
    _ICON_BONEREAVER,
    _melee_notes('Bonereaver\'s Edge 17076 (Ragnaros, two-hand sword, Strength, Crit)', 'Chance on hit 21153 (2 ppm)',
                 224635, _BONEREAVER_CHANCE, _BONEREAVER_ICD_MS,
                 'one every 8.1 s at 1.3 landed melee hits a second against a 10 s buff: 3 stacks hold'),
    flags=kit.MELEE_HITS, chance=_BONEREAVER_CHANCE,
)
_done_proc(bonereavers_edge_224634, kit.MELEE_HITS, _BONEREAVER_CHANCE, _BONEREAVER_ICD_MS)
