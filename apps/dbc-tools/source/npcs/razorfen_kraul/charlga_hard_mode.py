"""
Razorfen Kraul build D8H, Our New Allies (The Plagued Well), Charlga Razorflank's heroic hard mode
(.agents/plans/razorfen-kraul-build/razorfen-kraul-build.HANDOFF.md s3.5 D8H digest, s3.7, s3.9 row 11, s7 #7 A, #13 A,
#27 A, #30 A, #33 A; build spec docs/dungeons/razorfen-kraul-rework.md S:1077-1119, 1149-1171). WP-D8H owns this file:
its spells sit in the kSpells slice 220790-220849 (modules/mod-dungeon-bosses src/RazorfenKraul/RazorfenKraulRework.h),
its creatures in 301894-301897 (301896 stays unused: s7 #7 A, the crone is Charlga herself rising);
CharlgaHardModeLogic.h names the same ids at the same offsets (lib/test_razorfen_kraul_charlga_hard_mode.py pins both
sides). The engine side is src/RazorfenKraul/charlga_hard_mode.cpp (the package D8's Charlga builds at an armed heroic
pull, CharlgaFight.h). The trigger item that arms it is source/items/razorfen_kraul_x_hard_mode_trigger.py (the
TRIGGER VIAL, item 70920: a use item, not the gear's hard mode trinket of the same name, 76385-76388).

Units (summoned by the package through Charlga; heroic only, so they run on their normal entry at level 60 with no
heroic copy, the Stockade D6H precedent; world/dungeons/razorfen_kraul.py lists none of them). Faction 16, neither
calling nor answering assistance, no loot, no gold, detection 0 (the package puts them in combat). Health is the
script's too (RazorfenKraulRework.h Health: the Risen 25,000, the Abomination 150,000); the rows hold the same on the
level 60 warrior base 3,052:

  301894  Risen Death's Head   a Razorfen Downs zombie (V DISPLAY_RISEN), undead, no melee; npc_rfk_risen_deaths_head:
                               rises 2 s, walks at 2 yd/s to a pool (slows and roots work: no immunity set), drinks 2 s
  301895  Plagued Abomination  CDI 11384 at x1.4 (V DISPLAY_ABOMINATION, ABOMINATION_SCALE), undead, elite; about 205
                               a 2.0 s swing (DamageModifier 1.70, the Stockade lieutenants' 5% of the 34h:60 tank row);
                               npc_rfk_plagued_abomination: a 2 s cleave bar and its 8 yd cloud
  301897  Plague patch         the invisible stalker under a Plague Bolt patch (a kit helper); npc_rfk_plague_patch

Spells. The hits are copies of the mod-boss-mechanics resolve spell (the registry sets the percent per target, the tank
row on the tank); the stage 3 Disease is the one script amount (CastCustomSpell base point 0, RefFlatOn). Both bars are
must-land (InterruptFlags 0, PreventionType 0): nothing here is kickable (s3.5: the hard mode adds no kick).

  220790  Vial of Tainted Blood  the trigger vial's use on Charlga (a DUMMY on the target, a conditions row keeps it to
                                 4421): spell_rfk_vial_of_tainted_blood arms the flag, then her drink and the line
  220791  Tainted Blood          her drink of the vial (V CH_DRINK, SV 147)
  220792  Tainted Pool           a tainted pool darkens 2 s after it rises (V CH_TAINT on the pool)
  220793  Plagued Blood          a player's tainted drink: 20% less healing received a stack (no power)
  220794  Plague Bolts           on her for 20 s after she drinks a tainted pool: each bolt leaves patches
  220795  Plague Patch           a patch's tick: resolve copy (Nature)
  220796  Plague Patch           the patch stalker's goo (V CH_PLAGUE_PATCH_STATE)
  220797  Plague Bolt            stage 3: the Disease, 5% a second for 10 s (the dispel reward)
  220798  Rise                   a Risen (or an Abomination) rising (V CH_RISE)
  220799  Drink                  a Risen's 2 s drink at its pool (must land; V CH_DRINK)
  220800  Burst                  a Risen bursts at a pure pool: resolve copy (Nature)
  220801  Cleave                 the Abomination's 2 s bar (must land)
  220802  Cleave                 its 8 yd frontal and the tank hit: resolve copy (Physical)
  220803  Plague Cloud           the cloud on the Abomination (V CH_ABOM_CLOUD)
  220804  Plague Cloud           the cloud's tick: resolve copy (Nature)
  220805  The Crone Rises        her fall and rise (V CH_RISE)
  220806  Bloat                  stage 3: the pulse, 3% a Swollen stack she fell with: resolve copy (Nature)
  220807  Rot                    stage 3: everyone, +10% damage taken a stack every 5 s, no cap
  220808-220849 spare.

Festering Ground (stage 3's grown stains) ticks with D8's Bloodstain resolve copy 220742 (charlga_razorflank.py).
Her texts (groups 5-8 on 4421, group 0 on 301894) and the conditions row are hand SQL in
data/sql/updates/pending_db_world/rev_charlga_hard_mode_razorfen_kraul.sql (CHARLGA_TEXTS and RISEN_TEXTS below,
rendered by creature_text_sql, so the rev and the DT test agree). Visual ids are WP-V's (._visuals; every look is
unconfirmed until seen in game).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR1_NO_THREAT, ATTR2_IGNORE_LINE_OF_SIGHT, TARGET_UNIT_TARGET_ENEMY
from lib.dsl.registry import creature_model, creature_template, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    FACTION_MONSTER,
    FLAGS_EXTRA_DONT_CALL_ASSISTANCE,
    FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    FLAGS_EXTRA_NO_XP,
    KIT_CREATURE,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_NOT_SPECIFIED,
    TYPE_UNDEAD,
    aura_text,
    cast_bar,
    kit_raw,
    resolve_copy,
    self_visual,
)
from ._visuals import (
    ABOMINATION_SCALE,
    CH_ABOM_CLOUD,
    CH_DRINK,
    CH_PLAGUE_PATCH_STATE,
    CH_RISE,
    CH_TAINT,
    DISPLAY_ABOMINATION,
    DISPLAY_INVISIBLE_STALKER,
    DISPLAY_RISEN,
    SHIPPED_SHADOW_DOTS,
)

_D8H = 'Razorfen Kraul build WP-D8H (Our New Allies)'

# --- ids (CharlgaHardModeLogic.h AlliesSpells: kSpellSlice.first + n) -------------------------------------------------

SPELL_VIAL_USE = 220790
SPELL_VIAL_DRINK_LOOK = 220791
SPELL_TAINT_LOOK = 220792
SPELL_PLAGUED_BLOOD = 220793
SPELL_PLAGUE_BOLTS = 220794
SPELL_PATCH_HIT = 220795
SPELL_PATCH_LOOK = 220796
SPELL_PLAGUE_BOLT_DOT = 220797
SPELL_RISEN_RISE_LOOK = 220798
SPELL_RISEN_DRINK = 220799
SPELL_RISEN_BURST = 220800
SPELL_ABOM_CLEAVE = 220801
SPELL_ABOM_CLEAVE_HIT = 220802
SPELL_ABOM_CLOUD_LOOK = 220803
SPELL_ABOM_CLOUD_HIT = 220804
SPELL_CRONE_RISE_LOOK = 220805
SPELL_BLOAT_HIT = 220806
SPELL_ROT = 220807
SPELLS_USED = 18

NPC_RISEN = 301894
NPC_ABOMINATION = 301895
NPC_PATCH = 301897
CHARLGA = 4421
ITEM_TRIGGER_VIAL = 70920          # source/items/razorfen_kraul_x_hard_mode_trigger.py TRIGGER_VIAL

# --- numbers (CharlgaHardModeLogic.h Tune; the DT test pins them) -----------------------------------------------------

RISEN_DRINK_MS = 2000               # kRisenDrinkMs
CLEAVE_CAST_MS = 2000               # kCleaveCastMs
PLAGUE_BOLTS_MS = 20000             # kPlagueBoltsMs
BOLT_DOT_MS = 10000                 # kBoltDotMs
BOLT_DOT_TICK_MS = 1000             # kBoltDotTickMs
PLAGUED_BLOOD_PCT = 20              # kPlaguedBloodPct: less healing received a stack
ROT_PCT = 10                        # kRotPct: more damage taken a stack
VIAL_RANGE_YD = 30.0                # R-1-C M1: past her 12 yd heroic aggro (_common BOSS_DETECTION_RANGE), so it is
#                                     handed over from below the ramp without pulling her (about 20 yd in the playtest)
STACK_LIMIT = 255                   # the aura counter's limit (Rot has no cap; Plagued Blood stops at the floor)

# Health on the level 60 warrior base 3,052 (creature_classlevelstats basehp0, the Stockade D6H's SELECT 2026-12-06).
_BASE_60 = 3052
RISEN_HEALTH = 25000                # Health::kRisenDeathsHead
ABOMINATION_HEALTH = 150000         # Health::kPlaguedAbomination
ABOMINATION_DAMAGE = 1.70           # about 205 a 2.0 s swing at 60 (5% of the 34h:60 tank row 4,110; R-1-C m2)

# --- engine values (SharedDefines.h) ----------------------------------------------------------------------------------

_ATTR0_DO_NOT_DISPLAY = 0x00000080
_ATTR0_DO_NOT_LOG = 0x00000100
_ATTR0_CANT_CANCEL = 0x80000000
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_DISPEL_DISEASE = 3
_SCHOOL_MASK_ALL = 127

_SCRIPT_EXACT = f'{_D8H}: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn)'
_STACK_EXCLUDED = f'{_D8H}: a flat percent a stack (the stack meter), not a scaled amount'

# Icons of the stock spells each one stands in for (stock Spell.dbc SpellIconID, the D8 file's reads 2026-12-10).
_ICON_CHAIN_BOLT = 165              # Chain Bolt 8292 (Plague Bolts, Plague Bolt)
_ICON_BLOOD = 2725                  # Blood Boil 48721 (the vial, the tainted blood, the stains)
_ICON_DRINK = 104                   # Drink Potion 3359 (the Risen's drink)
_ICON_GENERIC = 1

# --- texts (rule 99; CharlgaHardModeLogic.h AlliesTexts names the groups). Her stock line "Our new allies will avenge
# us!" (4421 group 4, D8's TEXT_ALLIES) is the vial's opener; the rest are new. ---------------------------------------

TEXT_COMMENT = 'Charlga Razorflank (Razorfen Kraul build D8H, Our New Allies)'
RISEN_TEXT_COMMENT = "Risen Death's Head (Razorfen Kraul build D8H, Our New Allies)"
# (group, kind, text): kind 'yell' (type 14) or 'emote' (a boss emote, type 41, "%s " the speaker). Plain literals, so
# the DT test reads them without running this file; the rev renders them with _common.creature_text_sql.
CHARLGA_TEXTS = [
    (5, 'emote', '%s drinks the tainted blood. Plague seeps from her bolts!'),        # TEXT_TAINT_DRINK
    (6, 'yell', 'Rise, my allies! Drink of the Boar God!'),                            # TEXT_ALLIES_COME
    (7, 'emote', '%s falls... and the taint in her blood begins to stir.'),            # TEXT_FALL
    (8, 'emote', '%s rises, a crone of rot and plague!'),                             # TEXT_RISE
]
RISEN_TEXTS = [
    (0, 'emote', '%s drinks the tainted blood and swells into an abomination!'),      # TEXT_RISEN_SWELLS
]


# --- helpers ----------------------------------------------------------------------------------------------------------

def _aura_look(spell_id: int, name: str, visual: int, notes: str, *, duration_ms: int = -1, icon: int = _ICON_GENERIC,
               desc: str = '', aura_desc: str = '', shown: bool = False, school: School = School.NORMAL):
    """A DUMMY aura on the caster that carries a look (its StateKit plays while it is up). Not passive (a passive aura
    is never sent to the client); no dispel type; lands through immunities; dropped on a map change; no threat. Shown
    (`shown`): the players read it on the unit (Plague Bolts); else hidden and unlogged."""
    attributes = ATTR0_NO_IMMUNITIES | (0 if shown else (_ATTR0_DO_NOT_DISPLAY | _ATTR0_DO_NOT_LOG))
    raw = kit_raw(desc, aura_desc, instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                  AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, attributes=attributes, cast_time_ms=0,
        cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _stack_debuff(spell_id: int, name: str, aura: AuraType, pct: int, notes: str, *, icon: int, desc: str,
                  aura_desc: str, visual: int = 0):
    """A player's stacking debuff for the fight (DungeonKit::AddStacks from the package): one effect of `pct` a stack
    on every school, not dispellable, the player cannot cancel it, dropped on a map change (the package removes it at
    the encounter's end)."""
    raw = kit_raw(desc, aura_text(aura_desc), instant=True, CumulativeAura=STACK_LIMIT, AttributesEx=ATTR1_NO_THREAT,
                  AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=School.NATURE, dispel=0, mechanic=0,
        attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES | _ATTR0_CANT_CANCEL, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=pct, die_sides=0,
                        misc_value=_SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_CASTER,
                        potency_excluded=_STACK_EXCLUDED)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


# --- the units --------------------------------------------------------------------------------------------------------

_UNIT = {
    **KIT_CREATURE, 'faction': FACTION_MONSTER, 'type': TYPE_UNDEAD, 'minlevel': 60, 'maxlevel': 60,
    'unit_flags': 0, 'unit_class': 1,
    'flags_extra': FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS | FLAGS_EXTRA_NO_XP,
    'detection_range': 0.0, 'lootid': 0, 'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0, 'maxgold': 0,
}

risen_deaths_head_301894 = creature_template(
    NPC_RISEN, "Risen Death's Head", **{
        **_UNIT, 'rank': 0, 'HealthModifier': round(RISEN_HEALTH / _BASE_60, 4), 'DamageModifier': 0.0,
        'ScriptName': 'npc_rfk_risen_deaths_head',
    },
)
creature_model(NPC_RISEN, display_id=DISPLAY_RISEN)

plagued_abomination_301895 = creature_template(
    NPC_ABOMINATION, 'Plagued Abomination', **{
        **_UNIT, 'rank': 1, 'HealthModifier': round(ABOMINATION_HEALTH / _BASE_60, 4),
        'DamageModifier': ABOMINATION_DAMAGE, 'ScriptName': 'npc_rfk_plagued_abomination',
    },
)
creature_model(NPC_ABOMINATION, display_id=DISPLAY_ABOMINATION, scale=ABOMINATION_SCALE)

plague_patch_301897 = creature_template(
    NPC_PATCH, 'Plague Patch', **{
        **KIT_HELPER, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1, 'type': TYPE_NOT_SPECIFIED,
        'ScriptName': 'npc_rfk_plague_patch',
    },
)
creature_model(NPC_PATCH, display_id=DISPLAY_INVISIBLE_STALKER)

# --- the trigger vial -------------------------------------------------------------------------------------------------

vial_use_220790 = spell(
    id=SPELL_VIAL_USE, name='Vial of Tainted Blood', school=School.NATURE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=VIAL_RANGE_YD, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_BLOOD,
    notes=f'{_D8H}, s7 #13 A: the trigger vial\'s use (item 70920, the TRIGGER vial, not the gear\'s hard mode trinket '
          'Vial of Tainted Blood 76385-76388). A DUMMY on the target (TARGET_UNIT_TARGET_ANY: a positive spell, so '
          'giving it never pulls her), 30 yd (outside her 12 yd heroic aggro, R-1-C M1); the D8H rev\'s conditions '
          'row keeps the target to Charlga 4421. '
          'spell_rfk_vial_of_tainted_blood refuses in CheckCast with a notification and no consume: heroic, the '
          'flag not already set, slot 9 not DONE, Charlga alive and out of combat and not mid-pull, the user out of '
          'combat and a human (bots never trigger a hard mode). The landing sets the flag first (DATA_HARD_MODE_ARM, '
          'rule 98), then she drinks it (220791) and yells "Our new allies will avenge us!". The loot bit is the '
          'instance\'s at the pull (s3.2 item 3). Consumed on the cast (spellcharges -1).',
    raw_overrides=kit_raw('Give Charlga Razorflank the tainted blood. She will drink it, and her new allies will '
                          'come.', instant=True, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT),
)
scripted_by(vial_use_220790, 'spell_rfk_vial_of_tainted_blood')

vial_drink_look_220791 = self_visual(
    SPELL_VIAL_DRINK_LOOK, 'Tainted Blood', CH_DRINK,
    f'{_D8H}: Charlga drinks the trigger vial (V CH_DRINK, SV 147, her own drink\'s look). Visual only.',
    icon=_ICON_BLOOD, school=School.NATURE,
)

# --- stage 1: the tainted pools, Plagued Blood, Plague Bolts ----------------------------------------------------------

taint_look_220792 = _aura_look(
    SPELL_TAINT_LOOK, 'Tainted Pool', CH_TAINT,
    f'{_D8H}, HM1: one pool in three (stages 1 and 2) is tainted; 2 s after it rises the package casts this on the '
    'pool (D8\'s blood quad): the shadow State on top of the blood (V CH_TAINT). Lasts while the pool stands.',
    icon=_ICON_BLOOD,
)

plagued_blood_220793 = _stack_debuff(
    SPELL_PLAGUED_BLOOD, 'Plagued Blood', AuraType.MOD_HEALING_PCT, -PLAGUED_BLOOD_PCT,
    f'{_D8H}, HM1: a player who drinks a tainted pool gains no Boar God\'s Blood and takes a stack of this instead: '
    '20% less healing received a stack, for the fight (the package removes it at the end). Not dispellable; the '
    'player cannot cancel it. Five stacks reach the engine\'s floor of no healing at all (designer question in '
    'STAGE-D8H-REPORT.md).',
    icon=_ICON_BLOOD, desc='The tainted blood sours in the veins.',
    aura_desc='Plagued blood. Healing received reduced.',
)

plague_bolts_220794 = _aura_look(
    SPELL_PLAGUE_BOLTS, 'Plague Bolts', 0,
    f'{_D8H}, HM1: on Charlga for 20 s after she drinks a tainted pool (and loses a Swollen stack): each Chain Bolt '
    'leaves a 4 yd Plague patch (220795) under its target and every jump for 20 s. No effect of its own (the package '
    'keeps the clock); shown so the players read it on her.',
    duration_ms=PLAGUE_BOLTS_MS, icon=_ICON_CHAIN_BOLT, shown=True, school=School.NATURE,
    desc='Her bolts leave plague where they strike.', aura_desc=aura_text('Her bolts leave plague where they strike.'),
)

patch_hit_220795 = resolve_copy(
    SPELL_PATCH_HIT, 'Plague Patch', School.NATURE, 'Standing in plague.',
    f'{_D8H}, HM1: a Plague Bolt patch (4 yd, armed after 1 s, 20 s; D8\'s one PuddleField, tag 837): 10% of the '
    'reference row a second to every player inside, the tank row on the tank (s7 #33 A). Players only, no Weakened '
    '(lingering). Copy of the resolve spell (Nature).', icon=_ICON_CHAIN_BOLT,
)

patch_look_220796 = _aura_look(
    SPELL_PATCH_LOOK, 'Plague Patch', CH_PLAGUE_PATCH_STATE,
    f'{_D8H}, HM1: the patch stalker 301897\'s goo (V CH_PLAGUE_PATCH_STATE, the Deadmines 4 yd goo State); the '
    'stalker despawns with the patch.', icon=_ICON_CHAIN_BOLT,
)

# --- stage 3: Plague Bolt ---------------------------------------------------------------------------------------------

plague_bolt_dot_220797 = spell(
    id=SPELL_PLAGUE_BOLT_DOT, name='Plague Bolt', school=School.NATURE, dispel=_DISPEL_DISEASE, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=BOLT_DOT_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_points=0, die_sides=0,
                    amplitude=BOLT_DOT_TICK_MS, implicit_target_a=TARGET_UNIT_TARGET_ENEMY,
                    potency_excluded=_SCRIPT_EXACT)],
    spell_icon_id=_ICON_CHAIN_BOLT,
    notes=f'{_D8H}, HM3: stage 3 turns Chain Bolt into this Disease on its target and every jump, in place of the '
          'bolt\'s damage: 5% of the reference row a second for 10 s, the tank row on the tank (the script\'s base '
          'point, RefFlatOn). A Disease: a cure or a dispel takes it (the bots\' dispel entry, priority 2, the '
          'reward). Ignores caster modifiers (her Swollen never stacks on the script\'s number). A kick on D8\'s '
          'Chain Bolt bar stops it as it stops the bolt.',
    raw_overrides=kit_raw('Plague burns in the blood.', aura_text('Diseased. Taking Nature damage over time.'),
                          instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- stage 2: the Risen Death's Head ----------------------------------------------------------------------------------

risen_rise_look_220798 = self_visual(
    SPELL_RISEN_RISE_LOOK, 'Rise', CH_RISE,
    f'{_D8H}, HM2: a Risen Death\'s Head (and a Plagued Abomination) rising for 2 s before it walks (V CH_RISE, SV '
    '344). Visual only.', school=School.SHADOW,
)

risen_drink_220799 = cast_bar(
    SPELL_RISEN_DRINK, 'Drink', RISEN_DRINK_MS, 'Drinks from the blood.',
    f'{_D8H}, HM2: a Risen at its pool drinks for 2 s (the kit\'s latch, must land: a stun drops it and it starts '
    'over). Pure: Charlga gains a Swollen stack, the pool leaves a stain and the Risen bursts for 30% within 8 yd '
    '(220800, drawn for the bar). Tainted: it swells into a Plagued Abomination. Drink Potion 3359\'s look (V '
    'CH_DRINK, SV 147).', icon=_ICON_DRINK, visual=CH_DRINK,
)

risen_burst_220800 = resolve_copy(
    SPELL_RISEN_BURST, 'Burst', School.NATURE, 'Caught in a bursting corpse.',
    f'{_D8H}, HM2: a Risen that drinks a pure pool bursts: 30% of the reference row to everyone within 8 yd of it, '
    'the tank row on the tank, and Weakened (the registry, tag 852, drawn for the 2 s drink). Copy of the resolve '
    'spell (Nature).', icon=_ICON_BLOOD,
)

# --- the Plagued Abomination ------------------------------------------------------------------------------------------

abom_cleave_220801 = cast_bar(
    SPELL_ABOM_CLEAVE, 'Cleave', CLEAVE_CAST_MS, 'A great swing of rotten arms.',
    f'{_D8H}, HM2: every 8 s from 5 s, a 2 s bar at its victim (the kit\'s latch, must land); the 8 yd 90 degree '
    'frontal is drawn for it (220802). Physical.', icon=_ICON_GENERIC,
)

abom_cleave_hit_220802 = resolve_copy(
    SPELL_ABOM_CLEAVE_HIT, 'Cleave', School.NORMAL, 'Struck by a rotten cleave.',
    f'{_D8H}, HM2: the cleave\'s 8 yd 90 degree frontal: 40% of the reference row and Weakened on everyone in it but '
    'the tank (TankExempt, tag 839); the tank takes 40% of the tank row as it lands (no Weakened, s7 #33 A). Copy of '
    'the resolve spell (Physical).', icon=_ICON_GENERIC,
)

abom_cloud_look_220803 = _aura_look(
    SPELL_ABOM_CLOUD_LOOK, 'Plague Cloud', CH_ABOM_CLOUD,
    f'{_D8H}, HM2: the Abomination\'s 8 yd plague cloud (V CH_ABOM_CLOUD, the Scarlet Monastery cloud SV 90561); the '
    'registry zone that ticks it is 220804.', school=School.NATURE,
)

abom_cloud_hit_220804 = resolve_copy(
    SPELL_ABOM_CLOUD_HIT, 'Plague Cloud', School.NATURE, 'Choking on plague.',
    f'{_D8H}, HM2: the cloud: 5% of the reference row a second within 8 yd of the Abomination, the tank row on the '
    'tank (a persistent registry zone on it, tag 851, drill row 11). Its death ends it (rule 31). Copy of the resolve '
    'spell (Nature).', icon=_ICON_GENERIC,
)

# --- her fall and the risen crone -------------------------------------------------------------------------------------

crone_rise_look_220805 = self_visual(
    SPELL_CRONE_RISE_LOOK, 'The Crone Rises', CH_RISE,
    f'{_D8H}, HM3 (s7 #7 A): Charlga falls at her first lethal hit (D8\'s LethalGuard) and 5 s later rises as the '
    'risen crone (CDI 6120, 230,000 health); this plays at the fall and the rise (V CH_RISE). Visual only.',
    school=School.SHADOW,
)

bloat_hit_220806 = resolve_copy(
    SPELL_BLOAT_HIT, 'Bloat', School.NATURE, 'The crone\'s swollen body pulses.',
    f'{_D8H}, HM3: every 3 s, 3% of the reference row for every Swollen stack she fell with, to every player in the '
    'fight, the tank row on the tank (tag 844, no Weakened). Copy of the resolve spell (Nature).', icon=_ICON_BLOOD,
)

rot_220807 = _stack_debuff(
    SPELL_ROT, 'Rot', AuraType.MOD_DAMAGE_PERCENT_TAKEN, ROT_PCT,
    f'{_D8H}, HM3: every 5 s every player in the fight takes a stack: 10% more damage taken a stack, no cap (the '
    'stage\'s clock). Not dispellable; the package removes it at the end. The shadow dots (V SHIPPED_SHADOW_DOTS, SV '
    '94007).',
    icon=_ICON_GENERIC, desc='The rot spreads.', aura_desc='Rotting. Damage taken increased.',
    visual=SHIPPED_SHADOW_DOTS,
)
