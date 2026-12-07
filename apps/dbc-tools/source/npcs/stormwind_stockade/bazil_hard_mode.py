"""
Stormwind Stockade build D6H: Storm the Room, Bazil Thredd's heroic hard mode
(.agents/plans/stormwind-stockade-build/stormwind-stockade-build.HANDOFF.md s3.5 D6H digest, s3.6, s3.7, s10 #20;
build spec docs/dungeons/stormwind-stockade-rework.md "Hard mode" and the Build spec's hard mode rows, SP 1527-1637,
1705-1717, 1750-1767; rulings 32-39, 42). WP-D6H owns this file: its spells 216930-216944 (StockadeRework.h
kSpellsStormTheRoom 216930-217009; BazilHardModeLogic.h names the same ids) and the hard mode's units 301529-301534.
The engine side is modules/mod-dungeon-bosses src/Stockade/bazil_hard_mode.cpp (the package D6's Bazil builds at an
armed heroic pull).

Units (summoned by the package through Bazil; heroic only, so they run on their normal entry at level 60 with no
heroic copy: world/dungeons/stormwind_stockade.py lists none of them). Faction 17 Defias (s7 #10 A: fights start), no
loot and no gold (s7 #30 i), neither calling nor answering assistance. Health is the script's too (StockadeRework.h
Health: lieutenants 15,000, the Raised Rioter 3,750, Marzon 112,500); the rows hold the same on the level 60 base
(warrior and rogue 3,052):

  301529  The Headsman       HM5, Targorr's trick (the Execution: a flat 5,000 shield, a 5 s Shadow channel), Defias
                             Taskmaster's look with an axe; npc_stockade_lieutenant
  301530  The Bottle Man     HM5, Dextren's trick (raises a dead rioter that Gnaws a guard), Dextren's look
  301531  The Sapper         HM5, Kam's trick (a keg by a guard and a spark 8 s away), a Dark Iron Demolitionist
  301532  The Brute          HM5, Hamhock's trick (throws a guard), an ogre
                             The four: elite, ordinary threat, about 200 a 2.0 s swing (DamageModifier 2.6 on the
                             level 60 warrior row's damage 34 and attack power 252: about 5% of the 34h:60 tank row)
  301533  Raised Rioter      the Bottle Man's add: a puppet the Gnaw trick drives (D3's npc_stockade_risen_rework, the
                             generic passive AI D3's report offers), 3,750, undead, the rioters' looks, no melee
  301534  Marzon the Silent Blade
                             HM6 / HM7 (s7 #25 A: escapes at 0 health or at Bazil's death, the lore reason): the look
                             of the stock Marzon 1755 (display 2045) on a new entry, 112,500, passive, no melee, no XP
                             (he never dies); npc_stockade_marzon_rework

Spells. Most are looks (V's HM_ ids); the room choke is a registry hit (a copy of the mod-boss-mechanics resolve
spell); the bombs are a flat 2,500 Fire hit; Pinned is +50% damage taken:

  216930  Shield Bash        HM4 Targorr's trio: a guard's bash on a lieutenant (Shield Bash 72's SV 42; look only)
  216931  Torch              HM4 Dextren's trio: the torch in the guard's hand for 2 s as a cloud burns away
  216932  Leftover Bomb      HM4 Kam's trio: 2,500 Fire to a rioter within 5 yd of the door (Throw Dynamite's SV 148)
  216933  Raise the Fallen   HM5 the Bottle Man's 1.5 s bar (not kickable)
  216934  Light the Fuse     HM5 the Sapper's 1.5 s bar (not kickable)
  216935  Stalked            HM6 the 8 s mark on the guard Marzon stands over (SV 90903, the red cat mark)
  216936  Pinned             HM7 Marzon held: +50% damage taken (Net 6533's SV 683)
  216937  In the Smoke       HM6 Marzon hidden between Stalks (bots ignore him; Vanish's SV 255)
  216938  In the Smoke       HM6 the fade in and out (SV 255; look only)
  216939  Silent Blade       HM6 the blow on a guard nobody saved (Ambush's SV 155; look only: the script kills)
  216940  Lantern Light      HM8 a living guard's 5 yd light (V's SV 90952)
  216941  Lantern Light      HM8 Dextren's trio's 8 yd light (V's SV 90953)
  216942  Lights Out         HM8 the room smoke on its stalker (V's SV 90951)
  216943  Choking            HM8 20% Nature every 2 s to a player in the dark (resolve copy, the registry's hit)
  216944  Lights Out         HM8 Bazil smashes the lamps (SV 8083; look only)
  216945-217009 spare

The lieutenants' tricks use their bosses' spells (Targorr's 216580-216639, Dextren's, Kam's, Hamhock's). Every look is
unconfirmed until seen in game.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import creature_model, creature_template, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    FLAGS_EXTRA_DONT_CALL_ASSISTANCE,
    FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    FLAGS_EXTRA_NO_XP,
    KIT_CREATURE,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_UNDEAD,
    cast_bar,
    kit_raw,
    resolve_copy,
    self_visual,
)
from ._visuals import (
    BT_STRIKE,
    DISPLAY_BOTTLE_MAN,
    DISPLAY_BRUTE,
    DISPLAY_HEADSMAN,
    DISPLAY_MARZON,
    DISPLAY_RIOTERS,
    DISPLAY_SAPPER,
    HM_BOMB,
    HM_LANTERN_5,
    HM_LANTERN_8,
    HM_MARZON_FADE,
    HM_PIN,
    HM_ROOM_SMOKE,
    HM_SHIELD_BASH,
    HM_SMASH_LAMPS,
    HM_STALK,
    HM_TORCH,
)

_D6H = 'Stormwind Stockade build WP-D6H (Storm the Room)'

# Spell ids (BazilHardModeLogic.h StormRoomSpells).
(SHIELD_BASH, TORCH, LEFTOVER_BOMB, RAISE_BAR, LIGHT_BAR, STALKED, PINNED, MARZON_HIDDEN, MARZON_FADE, STALK_STRIKE,
 LANTERN_LIGHT, LANTERN_LIGHT_WIDE, ROOM_SMOKE, ROOM_CHOKE, SMASH_LAMPS) = range(216930, 216945)

# Creature ids (StockadeRework.h StockadeCreatures).
HEADSMAN = 301529
BOTTLE_MAN = 301530
SAPPER = 301531
BRUTE = 301532
RAISED_RIOTER = 301533
MARZON = 301534

_TARGET_UNIT_TARGET_ENEMY = 6
_ATTR0_DO_NOT_DISPLAY = 0x00000080
_ATTR0_DO_NOT_LOG = 0x00000100
_ATTR0_NO_ACTIVE_DEFENSE = 0x00200000
_ATTR1_NO_REDIRECTION = 0x00000008
_ATTR1_NO_REFLECTION = 0x00000080
_ATTR1_NO_THREAT = 0x00000400
_ATTR2_IGNORE_LINE_OF_SIGHT = 0x00000004
_ATTR2_CANT_CRIT = 0x20000000
_ATTR3_NOT_A_PROC = 0x00000200
_ATTR3_ALWAYS_HIT = 0x00040000
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_SCHOOL_MASK_ALL = 127
_DEFENSE_MAGIC = 1

# Icons (the working-copy Spell.dbc).
_ICON_SHIELD_BASH = 280             # Shield Bash 72
_ICON_TORCH = 37                    # Torch 13381 (and Throw Dynamite 7978)
_ICON_DYNAMITE = 37                 # Throw Dynamite 7978
_ICON_GENERIC = 1
_ICON_NET = 69                      # Net 6533
_ICON_VANISH = 252                  # Vanish 1856
_ICON_AMBUSH = 856                  # Ambush 8676
_ICON_FLARE = 136                   # Flare 1543

# Numbers (BazilHardModeLogic.h Tune; lib/test_stormwind_stockade_bazil_hard_mode.py pins them).
_BAR_MS = 1500                      # kBarMs
_TORCH_LOOK_MS = 2000               # kTorchLookMs
_BOMB_DAMAGE = 2500                 # kBombDamage
_STALK_MS = 8000                    # kStalkMs
_PIN_MS = 13000                     # kStalkMs + kPinExtraMs (the script sets the clock)
_PINNED_TAKEN = 50                  # kPinnedTakenPct

# Health on the level 60 base 3,052 (warrior 1 and rogue 4, creature_classlevelstats basehp0, SELECT 2026-12-06).
_BASE_60 = 3052
_LIEUTENANT_HEALTH = 15000          # Tune::kLieutenantHealth
_RAISED_HEALTH = 3750               # Tune::kRaisedHealth
_MARZON_HEALTH = 112500             # Tune::kMarzonHealth
_LIEUTENANT_DAMAGE = 2.6            # about 200 a 2.0 s swing at level 60 (5% of the 34h:60 tank row 4,110)


def _look(spell_id: int, name: str, visual: int, icon: int, duration_ms: int, notes: str, *, target: int,
          debuff: bool = False, aura_desc: str = '', desc: str = ''):
    """A DUMMY aura that carries a look (its StateKit plays while it is up). Not passive (a passive aura is never sent
    to the client); no dispel type; lands through immunities; dropped on a map change; no threat."""
    attributes = ATTR0_NO_IMMUNITIES | (ATTR0_AURA_IS_DEBUFF if debuff else (_ATTR0_DO_NOT_DISPLAY | _ATTR0_DO_NOT_LOG))
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0, attributes=attributes, cast_time_ms=0,
        cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
        range_yards=RANGE_SELF if target == TARGET_UNIT_CASTER else 100.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=target)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, aura_desc, CastingTimeIndex=1, SpellVisualID_1=visual,
                              AttributesEx=_ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                              AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
    )


def _target_look(spell_id: int, name: str, visual: int, icon: int, notes: str, *, target: int):
    """Visual only: an instant DUMMY cast (triggered) on another unit: the visual plays on the caster and the target.
    No threat, no log."""
    return spell(
        id=spell_id, name=name, school=School.NORMAL, attributes=_ATTR0_DO_NOT_DISPLAY | _ATTR0_DO_NOT_LOG,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=0, effects=[Effect(type=EffectType.DUMMY, implicit_target_a=target)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=_ATTR1_NO_THREAT,
                              AttributesEx2=_ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
    )


# --- the hard mode's units --------------------------------------------------------------------------------------------

_UNIT = {
    **KIT_CREATURE, 'minlevel': 60, 'maxlevel': 60, 'unit_flags': 0,
    'flags_extra': FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    'detection_range': 0.0, 'lootid': 0, 'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0, 'maxgold': 0,
}
_LIEUTENANT = {
    **_UNIT, 'rank': 1, 'unit_class': 1, 'HealthModifier': round(_LIEUTENANT_HEALTH / _BASE_60, 4),
    'DamageModifier': _LIEUTENANT_DAMAGE, 'ScriptName': 'npc_stockade_lieutenant',
}

headsman_301529 = creature_template(HEADSMAN, 'The Headsman', **_LIEUTENANT)
bottle_man_301530 = creature_template(BOTTLE_MAN, 'The Bottle Man', **_LIEUTENANT)
sapper_301531 = creature_template(SAPPER, 'The Sapper', **_LIEUTENANT)
brute_301532 = creature_template(BRUTE, 'The Brute', **_LIEUTENANT)
creature_model(HEADSMAN, display_id=DISPLAY_HEADSMAN)
creature_model(BOTTLE_MAN, display_id=DISPLAY_BOTTLE_MAN)
creature_model(SAPPER, display_id=DISPLAY_SAPPER)
creature_model(BRUTE, display_id=DISPLAY_BRUTE)

raised_rioter_301533 = creature_template(
    RAISED_RIOTER, 'Raised Rioter', **{
        **_UNIT, 'type': TYPE_UNDEAD, 'rank': 0, 'unit_class': 1,
        'HealthModifier': round(_RAISED_HEALTH / _BASE_60, 4), 'DamageModifier': 0.0,
        'ScriptName': 'npc_stockade_risen_rework',
    },
)
for _idx, _display in enumerate(DISPLAY_RIOTERS):
    creature_model(RAISED_RIOTER, display_id=_display, idx=_idx)

marzon_301534 = creature_template(
    MARZON, 'Marzon the Silent Blade', **{
        **_UNIT, 'rank': 1, 'unit_class': 4, 'HealthModifier': round(_MARZON_HEALTH / _BASE_60, 4),
        'DamageModifier': 0.0, 'flags_extra': _UNIT['flags_extra'] | FLAGS_EXTRA_NO_XP,
        'ScriptName': 'npc_stockade_marzon_rework',
    },
)
creature_model(MARZON, display_id=DISPLAY_MARZON)

# --- HM4 the trio perks -----------------------------------------------------------------------------------------------

shield_bash_216930 = _target_look(
    SHIELD_BASH, 'Shield Bash', HM_SHIELD_BASH, _ICON_SHIELD_BASH,
    f'{_D6H}, HM4 Targorr\'s trio: a living guard of Targorr\'s trio bashes a lieutenant and that round\'s trick stops '
    '(the Execution, the raise, the light, or the scoop; a guard in the air is too late). One per 60 s per living '
    'guard of the trio (three: every 20 s). Shield Bash 72\'s SV 42. Look only (the script stops the trick).',
    target=_TARGET_UNIT_TARGET_ENEMY,
)

torch_216931 = _look(
    TORCH, 'Torch', HM_TORCH, _ICON_TORCH, _TORCH_LOOK_MS,
    f'{_D6H}, HM4 Dextren\'s trio: a guard of Dextren\'s trio holds up a torch for 2 s as the cloud nearest him burns '
    'away (BazilFight::ClearCloud: the cloud\'s poof is D6\'s SV 12200). One per 60 s per living guard of the trio. '
    'The shipped Blackrock torch State. Look only.',
    target=TARGET_UNIT_CASTER,
)

leftover_bomb_216932 = spell(
    id=LEFTOVER_BOMB, name='Leftover Bomb', school=School.FIRE, dispel=0, mechanic=0,
    attributes=_ATTR0_NO_ACTIVE_DEFENSE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=_BOMB_DAMAGE - 1, die_sides=1,
                    implicit_target_a=_TARGET_UNIT_TARGET_ENEMY,
                    potency_excluded='Leftover Bomb: a flat 2,500 on a rioter (a third of its health), not scaled')],
    spell_icon_id=_ICON_DYNAMITE,
    notes=f'{_D6H}, HM4 Kam\'s trio: a guard of Kam\'s trio throws a leftover bomb as a stream rioter comes through '
          'the door: 2,500 Fire to every rioter within 5 yd of the door (one cast per rioter, triggered), a third of '
          'its 7,500. One per 15 s per living guard of the trio (three: every 5 s, one per stream rioter, about 500 '
          'a second of the stream\'s 1,500). Ignores caster modifiers, always hits, cannot crit, no threat. Throw '
          'Dynamite 7978\'s SV 148.',
    raw_overrides=kit_raw('Throws a leftover bomb.', instant=True, DefenseType=_DEFENSE_MAGIC, InterruptFlags=0,
                          PreventionType=0, SpellVisualID_1=HM_BOMB,
                          AttributesEx=_ATTR1_NO_REDIRECTION | _ATTR1_NO_REFLECTION | _ATTR1_NO_THREAT,
                          AttributesEx2=_ATTR2_IGNORE_LINE_OF_SIGHT | _ATTR2_CANT_CRIT,
                          AttributesEx3=_ATTR3_NOT_A_PROC | _ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- HM5 the lieutenants' bars (the tricks' own spells are their bosses') ---------------------------------------------

raise_bar_216933 = cast_bar(
    RAISE_BAR, 'Raise the Fallen', _BAR_MS, 'Raises a dead rioter.',
    f'{_D6H}, HM5 the Bottle Man: 1.5 s, then a Raised Rioter (301533, 3,750) rises at the latest rioter\'s corpse '
    'and walks to a guard to Gnaw him for 8 s (Dextren\'s trick, HostageTricks Gnaw). Every 10 s. Not kickable '
    '(cast_bar: the kick list is the Headsman\'s Execution and the Gnaw); a Shield Bash from Targorr\'s trio stops it.',
)

light_bar_216934 = cast_bar(
    LIGHT_BAR, 'Light the Fuse', _BAR_MS, 'Sets a keg by a guard and lights a spark.',
    f'{_D6H}, HM5 the Sapper: 1.5 s, then a keg by a guard and a spark 14 yd off crawling to it in 8 s (Kam\'s trick, '
    'HostageTricks KegSpark): stamp it (20%, 60% if Singed) or the guard dies and the keg blasts 60% + Weakened in 8 '
    'yd. Every 10 s. Not kickable (cast_bar); a Shield Bash from Targorr\'s trio stops it.',
)

# --- HM6 / HM7 Marzon -------------------------------------------------------------------------------------------------

stalked_216935 = _look(
    STALKED, 'Stalked', HM_STALK, _ICON_AMBUSH, _STALK_MS,
    f'{_D6H}, HM6: the guard Marzon stands over for 8 s (the script sets the clock). Unless the group deals 11,250 to '
    'Marzon in those 8 s the guard dies. Not dispellable (rule 27), lands through immunities. The shipped red cat mark '
    'State (SV 90903).',
    target=TARGET_UNIT_TARGET_ANY, debuff=True, desc='Marked by the Silent Blade.',
    aura_desc='Marked by the Silent Blade.',
)

pinned_216936 = spell(
    id=PINNED, name='Pinned', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=_PIN_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                    base_points=_PINNED_TAKEN, die_sides=0, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded='Pinned: a flat +50% damage taken, not a damage or heal value')],
    spell_icon_id=_ICON_NET,
    notes=f'{_D6H}, HM7: four or more free guards at a Stalk\'s start pin Marzon: he cannot leave for 5 s past the '
          'Stalk\'s 8 s and takes 50% more damage, every school (the script puts it on him for 13 s and the free '
          'guards hit him). A damage-taken aura, no mechanic. Not dispellable or stealable. Net 6533\'s SV 683.',
    raw_overrides=kit_raw('Held fast. Damage taken increased.', 'Held fast. Damage taken increased by $s1%.',
                          CastingTimeIndex=1, SpellVisualID_1=HM_PIN, AttributesEx=_ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

marzon_hidden_216937 = _look(
    MARZON_HIDDEN, 'In the Smoke', HM_MARZON_FADE, _ICON_VANISH, -1,
    f'{_D6H}, HM6: Marzon between Stalks, in the smoke: the script also makes him unselectable, immune to players and '
    'invisible (the stalker skin); the bots\' boss data ignores a Marzon with this aura. Vanish\'s SV 255.',
    target=TARGET_UNIT_CASTER,
)

marzon_fade_216938 = self_visual(
    MARZON_FADE, 'In the Smoke', HM_MARZON_FADE,
    f'{_D6H}, HM6: Marzon fading out of or into the smoke (a Stalk\'s start and end, his escape). Vanish\'s SV 255.',
    icon=_ICON_VANISH,
)

stalk_strike_216939 = _target_look(
    STALK_STRIKE, 'Silent Blade', BT_STRIKE, _ICON_AMBUSH,
    f'{_D6H}, HM6: the Stalk nobody broke: Marzon strikes the guard (the script kills him: DealDamage with skipCombat, '
    'rule 30). Ambush 8676\'s SV 155. Look only.',
    target=TARGET_UNIT_TARGET_ANY,
)

# --- HM8 Lights Out ---------------------------------------------------------------------------------------------------

lantern_light_216940 = _look(
    LANTERN_LIGHT, 'Lantern Light', HM_LANTERN_5, _ICON_FLARE, -1,
    f'{_D6H}, HM8: a living guard\'s lantern at Lights Out: 5 yd of clear air round him while his lantern is lit (the '
    'script keeps it on a usable lantern and takes it off a dark or dead one; KT-S LanternAssigner judges the light). '
    'V\'s SV 90952 (the stock flare_state_base at 0.72; SV 10387 climbs 8.5 yd and is WRONG). Look only.',
    target=TARGET_UNIT_CASTER,
)

lantern_light_wide_216941 = _look(
    LANTERN_LIGHT_WIDE, 'Lantern Light', HM_LANTERN_8, _ICON_FLARE, -1,
    f'{_D6H}, HM8: a guard of Dextren\'s trio\'s lantern: 8 yd of clear air. V\'s SV 90953 (flare_state_base at 1.15). '
    'Look only.',
    target=TARGET_UNIT_CASTER,
)

room_smoke_216942 = _look(
    ROOM_SMOKE, 'Lights Out', HM_ROOM_SMOKE, _ICON_GENERIC, -1,
    f'{_D6H}, HM8: the room smoke of Lights Out, on the shared room smoke stalker 301539 at the hall\'s center. V\'s '
    'SV 90951 (the Ascension Tol Dagor smoke at 0.6, about 25 yd across; fallback four stalkers on SV 14902). Look '
    'only: the dark is the script\'s (outside every lit lantern).',
    target=TARGET_UNIT_CASTER,
)

room_choke_216943 = resolve_copy(
    ROOM_CHOKE, 'Choking', School.NATURE, 'The dark chokes everyone outside the light.',
    f'{_D6H}, HM8: Lights Out\'s choke: 20% of the reference row every 2 s to every player of the fight standing in '
    'the dark outside the clouds (D6\'s clouds tick on their own there), the tank too (its own row), through the '
    'registry (DungeonKit::RegistryHit, owner Bazil, tag 478). Copy of the resolve spell 205004 (Nature). No Weakened '
    '(lingering, SP HM8 "None").',
)

smash_lamps_216944 = self_visual(
    SMASH_LAMPS, 'Lights Out', HM_SMASH_LAMPS,
    f'{_D6H}, HM8: Bazil smashes the lamps at 20% (yell line 17), as the room smoke rises: a ring and a shake (SV '
    '8083). Look only.',
)

