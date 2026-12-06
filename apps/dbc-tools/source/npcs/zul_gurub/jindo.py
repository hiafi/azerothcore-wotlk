"""
Zul'Gurub build WP-D9: Jin'do the Hexxer (11380), The Great Show (.agents/plans/zul-gurub-build/
zul-gurub-build.HANDOFF.md s3.7.9, s3.5 rules 1-40, s7 #21 A, Df-13; build spec docs/dungeons/zul-gurub-rework.md
"## Jin'do the Hexxer", JD1-JD8, rulings 120-127, Build spec gap 11). WP-D9 owns this file: its spells are
kSpellsJindo 216120-216189 of modules/mod-dungeon-bosses src/ZulGurub/ZulGurubRework.h (JindoLogic.h names the same ids
at the same offsets and holds every number; lib/test_zul_gurub_jindo.py pins both sides), its creatures
301481-301486 and the Delusions item 70990 (DELUSIONS_ITEM below: the item_template row is the D9 rev, the Item.dbc /
item_dbc row source/items.csv). His texts, the item_template row, the ten stock Sacrificed Troll spawns and the
Withered Mistress patrol (s7 #21 A) are the D9 rev (data/sql/updates/pending_db_world/rev_jindo_zul_gurub.sql).

- 11380 Jin'do the Hexxer: wave 2, so bound here to boss_jindo_rework only once BIND_WAVE_2 flips (W2-SETUP); SmartAI
  off (S0's boss_columns). Health comes from the raid frame (per player x the held count), so HealthModifier stays
  stock; immunities stay stock (Df-12). Everything else in this file declares new ids and is harmless while the stock
  boss_jindo runs.
- 301481 Shade of Jin'do: the stock Shade 14986's look (CDI 15233, alpha 200), level 60, on npc_zg_jindo_shade: stands
  where it rises, does nothing on its own (the boss casts its shocks), unseen until a carrier comes within 10 yd.
- 301482 Powerful Healing Ward: the stock ward 14987's look (CDI 15292), the real ward AND the false ones (one entry,
  one name: nothing but the carrier's glow tells them apart), npc_zg_jindo_ward.
- 301483 Brain Wash Totem: the stock totem 15112's look (CDI 15291), never selectable or attackable (ruling 125).
- 301484 Sacrificed Troll: the stock troll 14826's look and melee (CDI 14391, DamageModifier 1.5), npc_zg_jindo_troll:
  one per volunteer, fights in the pit only. The stock 14826 (SmartAI) stays as it is; its ten spawns go (the D9 rev).
- 301485 Delusion's Glow: the real ward's glow, an unseen helper on the invisible stalker skin.
- 301486 Blood Ritual: the pit's chain source (a helper on the invisible stalker skin).

Spells. Percent hits are the kit's generic spell_dungeon_refflat_damage (the percent in hundredths in the effect's
value, the heroic one in EffectMiscValueB); registry hits (the false ward's burst, the whammies) are copies of the
mod-boss-mechanics resolve spell; the burn and the ward's heal are custom values the boss sets (CastCustomSpell). Every
damage spell ignores the caster's modifiers and cannot be redirected or reflected (rule 2). The stock spells the spec
rescales are copies (rule 22, Df-13): Delusions of Jin'do 24306, Shade of Jin'do Passive 24307 (as the unseen),
Shadow Shock 19460, the ward's heal 24311, Hex 17172, Banish 24466 (its look; the script teleports), Brain Wash 24261.
The unseen and the sight are stock's own pair: invisibility type 2, which only Delusions of Jin'do 24306 detects in the
client's Spell.dbc (no live spell_dbc row detects type 2; SELECT 2026-12-03). Nothing of his is kickable or dispellable.

  216120  Delusions of Jin'do   JD1 the carrier's curse: detects the unseen (type 2), the purple head (SV 7263)
  216121  Pass the Delusions    JD1 item 70990's use: to a friend within 30 yd (spell_zg_jindo_pass), SV 841
  216122  Delusions of Jin'do   JD1 the carrier's burn, each second (a custom value)
  216123  Unseen                the Shades, the vanished Jin'do, the glow, heroic trolls: invisibility type 2
  216124  Dragged into the Light  shown to everyone (SV 9343, look only)
  216125  Shadow Shock          JD2 a Shade's shock: 15%
  216126  Powerful Healing Ward JD3 a ward rises (SV 135, look only)
  216127  Powerful Healing Ward JD3 the real ward's heal on him (a custom value: 1% / 2% of his health), SV 865
  216128  Delusion's Glow       JD3 the real ward's glow on its unseen stalker (SV 4381, look only)
  216129  Swelling Ward         JD3 a dying false ward swells (scale +50%) for its 1.5 s
  216130  Ward Burst            JD3 the false ward's burst: resolve copy, Nature (30%, heroic 60%), SV 713
  216131  Ward Burst            JD3 the burst (SV 713, look only)
  216132  Shell Game            JD3 (heroic) the wards change places (SV 255, look only)
  216133  Hex                   JD4 a frog (Island Frog 7552) until the Delusions arrive
  216134  Banish                JD5 a volunteer is sent to the pit (SV 681, look only)
  216135  Blood Ritual          JD5 4% (heroic 6%) a second to the raid while a troll lives
  216136  Blood Ritual          JD5 the chain from the pit to him (SV 7270, a channeled look)
  216137  Vanish                JD6 the vanish puff (SV 255, look only)
  216138  Bag of Whammies       JD7 a whammy: resolve copy, Shadow (40%, heroic 60%), SV 713
  216139  Shrunk                JD7 damage dealt -50% and smaller for 10 s (SV 279)
  216140  Brain Wash            JD8 the charm, for the rest of the fight (SV 3699)
  216141  Brain Wash            JD8 the totem's hold on its victim (SV 177, look only)
  216142  Brain Wash Totem      JD8 the totem rises (SV 368, look only)
  216143-216189 spare.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR0_DO_NOT_DISPLAY, ATTR0_NO_ACTIVE_DEFENSE, ATTR2_IGNORE_LINE_OF_SIGHT, \
    ATTR3_NOT_A_PROC, self_visual
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
    ATTR3_ALWAYS_HIT,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    BIND_WAVE_2,
    KIT_CREATURE,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    boss_columns,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    DISPLAY_BRAIN_WASH_TOTEM,
    DISPLAY_INVISIBLE_STALKER,
    DISPLAY_SACRIFICED_TROLL,
    DISPLAY_SHADE,
    DISPLAY_WARD,
    JD_BANISH,
    JD_BRAIN_WASH,
    JD_CHARM,
    JD_DELUSIONS,
    JD_HEX,
    JD_PASS,
    JD_RITUAL,
    JD_SHOCK,
    JD_SHOWN,
    JD_SHRUNK,
    JD_TOTEM,
    JD_VANISH,
    JD_WARD_BURST,
    JD_WARD_CAST,
    JD_WARD_GLOW,
    JD_WARD_HEAL,
    JD_WHAMMY,
)

_D9 = "Zul'Gurub WP-D9 (Jin'do)"

# --- ids (JindoLogic.h Spells and Creatures: the same names at the same offsets; the test pins them) ------------------

SPELL_DELUSIONS = 216120
SPELL_PASS = 216121
SPELL_BURN = 216122
SPELL_UNSEEN = 216123
SPELL_SHOWN_LOOK = 216124
SPELL_SHADOW_SHOCK = 216125
SPELL_WARD_PLANT_LOOK = 216126
SPELL_WARD_HEAL = 216127
SPELL_WARD_GLOW = 216128
SPELL_WARD_SWELL = 216129
SPELL_WARD_BURST_HIT = 216130
SPELL_WARD_BURST_LOOK = 216131
SPELL_WARD_SHUFFLE_LOOK = 216132
SPELL_HEX = 216133
SPELL_BANISH_LOOK = 216134
SPELL_BLOOD_RITUAL = 216135
SPELL_RITUAL_BEAM = 216136
SPELL_VANISH_LOOK = 216137
SPELL_WHAMMY_HIT = 216138
SPELL_SHRUNK = 216139
SPELL_BRAIN_WASH = 216140
SPELL_BRAIN_WASH_LOOK = 216141
SPELL_TOTEM_LOOK = 216142

JINDO = 11380
NPC_SHADE = 301481
NPC_WARD = 301482
NPC_TOTEM = 301483
NPC_TROLL = 301484
NPC_GLOW = 301485
NPC_PIT_STALKER = 301486
SCRIPT_SHADE = 'npc_zg_jindo_shade'
SCRIPT_WARD = 'npc_zg_jindo_ward'
SCRIPT_TROLL = 'npc_zg_jindo_troll'
SCRIPT_PASS = 'spell_zg_jindo_pass'

ITEM_DELUSIONS = 70990              # JindoLogic.h kItemDelusions
MAP_ZUL_GURUB = 309

# --- numbers (JindoLogic.h Tune: the test pins each pair) -------------------------------------------------------------

SHADOW_SHOCK_HUNDREDTHS = 1500      # 15%
RITUAL_HUNDREDTHS = 400             # 4%
RITUAL_HEROIC_HUNDREDTHS = 600      # 6%
PASS_RANGE = 30.0                   # kPassRangeYd
PASS_COOLDOWN_MS = 1000             # one pass at a time
SHRUNK_MS = 10000                   # kShrunkMs
SHRUNK_PCT = 50                     # kShrunkPct
SWELL_SCALE_PCT = 50
SWELL_MS = 1500                     # kWardSwellMs (the aura outlasts it by a second, rule 31)
TROLL_DAMAGE_MODIFIER = 1.5         # the stock Sacrificed Troll 14826's
SHADE_SPEED_WALK = 1.95             # the stock Shade 14986's

# --- engine values (SharedDefines.h, SpellAuraDefines.h, SpellInfo.h) -------------------------------------------------

_TARGET_UNIT_TARGET_ENEMY = 6
_TARGET_UNIT_TARGET_ALLY = 21
_DEFENSE_MAGIC = 1
_SCHOOL_MASK_ALL = 127
_AURA_MOD_CHARM = 6                 # SPELL_AURA_MOD_CHARM
_AURA_MOD_INVISIBILITY = 18         # SPELL_AURA_MOD_INVISIBILITY
_AURA_MOD_INVISIBILITY_DETECT = 19  # SPELL_AURA_MOD_INVISIBILITY_DETECT
_AURA_MOD_PACIFY_SILENCE = 60       # SPELL_AURA_MOD_PACIFY_SILENCE
_INVISIBILITY_DELUSIONS = 2         # INVISIBILITY_UNK2: stock 24307 hides with it, only 24306 detects it
_INVISIBILITY_AMOUNT = 1000         # stock 24307's value; the curse detects up to 10,000 (stock 24306)
_ENTRY_ISLAND_FROG = 7552           # stock Hex 17172's transform (CDI 6297)
_ATTR0_NO_AURA_CANCEL = 0x80000000
_ATTR1_IS_CHANNELED = 0x00000004
_ATTR5_ALLOW_WHILE_STUNNED = 0x00000008
_ATTR5_ALLOW_ACTION_DURING_CHANNEL = 0x00000001
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # leaving Zul'Gurub drops it
_FLAGS_EXTRA_NO_XP = 0x40
_TYPE_UNDEAD = 6
_TYPE_TOTEM = 11

_ICON_DELUSIONS = 95                # Delusions of Jin'do 24306
_ICON_SHADE = 9                     # Shade of Jin'do Passive 24307
_ICON_SHADOW_SHOCK = 213            # Shadow Shock 19460
_ICON_WARD = 79                     # Powerful Healing Ward 24309
_ICON_WARD_HEAL = 73                # 24311
_ICON_HEX = 82                      # Hex 17172
_ICON_BANISH = 331                  # Banish 24466
_ICON_BRAIN_WASH = 99               # Brain Wash 24261
_ICON_TOTEM = 120                   # Summon Brain Wash Totem 24262
_ICON_SHRINK = 207                  # Shrink 7289
_ICON_VANISH = 252                  # Vanish 24223
_ICON_RITUAL = 153                  # Blood Siphon 24322

_SCRIPT_EXCLUDED = ('Zul\'Gurub WP-D9: a percent of the reference row (hundredths in the value, the heroic one in '
                    'EffectMiscValueB) through the kit\'s spell_dungeon_refflat_damage')
_CUSTOM_EXCLUDED = 'Zul\'Gurub WP-D9: a custom value the boss script sets (DungeonKit::RefFlatOn or his own health)'
_FLAT_EXCLUDED = 'Zul\'Gurub WP-D9: a flat modifier, not a damage or heal value'
_REFFLAT_DAMAGE = 'spell_dungeon_refflat_damage'

# --- the Delusions item (Build spec gap 11; the Father Flame pattern, source/world/blackrock_spire_father_flame.py).
# The SQL rev's item_template row and source/items.csv's Item.dbc row carry these values; the test checks all three
# (literal values: the test reads them without loading the module).
DELUSIONS_ITEM = {
    'entry': 70990,         # ITEM_DELUSIONS
    'name': 'Delusions of Jin\'do',
    'class': 15,            # Miscellaneous
    'subclass': 4,          # Other
    'material': 3,          # stock Jin'do's Evil Eye 19885's
    'display': 32335,       # stock Jin'do's Evil Eye 19885's icon
    'inventory_type': 0,    # INVTYPE_NON_EQUIP: used from the bags
    'sheath': 0,
    'spell': 216121,        # SPELL_PASS
    'map': 309,             # MAP_ZUL_GURUB
    'description': 'You see what the show hides. It burns: use it on an ally to pass the sight.',
}

# --- the creatures ----------------------------------------------------------------------------------------------------

if BIND_WAVE_2:
    creature_template_columns(JINDO, **boss_columns('boss_jindo_rework'))

shade_301481 = creature_template(
    NPC_SHADE, 'Shade of Jin\'do',
    **{**KIT_CREATURE, 'type': _TYPE_UNDEAD, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1,
       'HealthModifier': 1.0, 'DamageModifier': 1.0, 'speed_walk': SHADE_SPEED_WALK, 'detection_range': 0.0,
       'flags_extra': _FLAGS_EXTRA_NO_XP, 'ScriptName': SCRIPT_SHADE},
)
creature_model(NPC_SHADE, display_id=DISPLAY_SHADE)

ward_301482 = creature_template(
    NPC_WARD, 'Powerful Healing Ward',
    **{**KIT_CREATURE, 'type': _TYPE_TOTEM, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1,
       'HealthModifier': 1.0, 'DamageModifier': 0.0, 'detection_range': 0.0, 'flags_extra': _FLAGS_EXTRA_NO_XP,
       'ScriptName': SCRIPT_WARD},
)
creature_model(NPC_WARD, display_id=DISPLAY_WARD)

totem_301483 = creature_template(
    NPC_TOTEM, 'Brain Wash Totem',
    **{**KIT_HELPER, 'type': _TYPE_TOTEM, 'minlevel': 63, 'maxlevel': 63, 'rank': 0, 'unit_class': 1},
)
creature_model(NPC_TOTEM, display_id=DISPLAY_BRAIN_WASH_TOTEM)

troll_301484 = creature_template(
    NPC_TROLL, 'Sacrificed Troll',
    **{**KIT_CREATURE, 'type': _TYPE_UNDEAD, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1,
       'HealthModifier': 1.0, 'DamageModifier': TROLL_DAMAGE_MODIFIER, 'detection_range': 0.0,
       'flags_extra': _FLAGS_EXTRA_NO_XP, 'ScriptName': SCRIPT_TROLL},
)
creature_model(NPC_TROLL, display_id=DISPLAY_SACRIFICED_TROLL)

glow_301485 = creature_template(
    NPC_GLOW, 'Delusion\'s Glow',
    **{**KIT_HELPER, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1},
)
creature_model(NPC_GLOW, display_id=DISPLAY_INVISIBLE_STALKER)

pit_stalker_301486 = creature_template(
    NPC_PIT_STALKER, 'Blood Ritual',
    **{**KIT_HELPER, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1},
)
creature_model(NPC_PIT_STALKER, display_id=DISPLAY_INVISIBLE_STALKER)


# --- builders ---------------------------------------------------------------------------------------------------------

def _raw(desc: str, aura_desc: str = '', **more) -> dict:
    """His spells' common columns (rule 2): ignores caster modifiers, not redirected or reflected, no threat, cannot
    crit, ignores line of sight, instant, no cast log."""
    columns = dict(AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION | ATTR1_NO_THREAT,
                   AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT,
                   AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_IGNORE_CASTER_MODIFIERS,
                   AttributesEx4=ATTR4_NO_CAST_LOG, DefenseType=_DEFENSE_MAGIC)
    columns.update(more)
    return kit_raw(desc, aura_desc, instant=True, **columns)


def _look(spell_id: int, name: str, visual: int, notes: str, *, icon: int, target: int = TARGET_UNIT_CASTER,
          duration_ms: int = -1, more: dict | None = None):
    """A look a unit wears (a State visual) for `duration_ms` (-1: until it despawns). No dispel, never shown on a
    bar."""
    return spell(
        id=spell_id, name=name, school=School.SHADOW, dispel=0, mechanic=0,
        attributes=ATTR0_NO_IMMUNITIES | ATTR0_DO_NOT_DISPLAY, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
        range_yards=RANGE_SELF if target == TARGET_UNIT_CASTER else 100.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=target)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, **{**dict(SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                                                       AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                                                       AttributesEx4=ATTR4_NO_CAST_LOG), **(more or {})}),
    )


# --- JD1 the Delusions ------------------------------------------------------------------------------------------------

delusions_216120 = spell(
    id=SPELL_DELUSIONS, name='Delusions of Jin\'do', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY),
             Effect(type=EffectType.APPLY_AURA, apply_aura=_AURA_MOD_INVISIBILITY_DETECT, base_points=9999,
                    misc_value=_INVISIBILITY_DELUSIONS, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_FLAT_EXCLUDED)],
    spell_icon_id=_ICON_DELUSIONS,
    notes=f'{_D9}, JD1: the carrier\'s curse (1 player per 20 at the pull; the carrier is whoever has it; '
          'mod-boss-mechanics\' PassEntry reads it). Detects invisibility type 2 at 10,000 (stock 24306\'s effect 3), '
          'so the carrier sees the Shades, the real ward\'s glow, the vanished Jin\'do and the heroic pit trolls; '
          'the script shows a Shade, the vanished Jin\'do or a heroic troll to everyone while a carrier stands within '
          '10 yd. With it, item 70990 in the bags; using the item (216121) passes both. The burn is the script\'s '
          '(216122 each second). It cannot be removed: no dispel, no cancel, NO_IMMUNITIES, and the script puts it '
          'back if anything takes it; a carrier who dies, leaves or is charmed hands it to the nearest player. '
          'Stock 24306\'s SV 7263 (the purple head). Leaving Zul\'Gurub drops it.',
    raw_overrides=kit_raw('You see what the show hides, and it burns. Use the Delusions of Jin\'do on an ally to pass '
                          'the sight.', 'Sees the unseen. Burning, hotter every second held.', CastingTimeIndex=1,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx3=ATTR3_ALWAYS_HIT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP, SpellVisualID_1=JD_DELUSIONS),
)

pass_216121 = spell(
    id=SPELL_PASS, name='Pass the Delusions', school=School.SHADOW, cast_time_ms=0, cooldown_ms=PASS_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=PASS_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=_TARGET_UNIT_TARGET_ALLY)],
    spell_icon_id=_ICON_DELUSIONS,
    notes=f'{_D9}, JD1 (Build spec gap 11): item 70990\'s on-use (spelltrigger 0), the Father Flame pattern. Only the '
          'carrier can use it (CasterAuraSpell 216120); a friendly player within 30 yd who is alive, not charmed, '
          'not a carrier and has room in their bags (spell_zg_jindo_pass CheckCast; "bags full" to the thrower). '
          'Instant: the hit queues the pass and the boss moves the curse and the item on its next update (never '
          'inside this spell, which reads its cast item after the hit: review fix R-W2-B B1), frees a frog (JD4) '
          'and emotes "$n sees through the Delusions of Jin\'do." Sapta Sight 8202\'s SV 841 on the receiver (VR\'s '
          'pick). Usable while stunned. A 1 s cooldown. Bots pass it by PlayerbotAI::ImbueItem (PassEntry::WithItem).',
    raw_overrides=kit_raw('Pass the Delusions of Jin\'do to an ally: they see what the show hides, and it burns them '
                          'instead.', instant=True, SpellVisualID_1=JD_PASS, CasterAuraSpell=SPELL_DELUSIONS,
                          InterruptFlags=0, PreventionType=0, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AttributesEx5=_ATTR5_ALLOW_WHILE_STUNNED),
)
scripted_by(pass_216121, SCRIPT_PASS)

burn_216122 = spell(
    id=SPELL_BURN, name='Delusions of Jin\'do', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_NO_ACTIVE_DEFENSE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=1,
                    implicit_target_a=_TARGET_UNIT_TARGET_ENEMY, potency_excluded=_CUSTOM_EXCLUDED)],
    spell_icon_id=_ICON_DELUSIONS,
    notes=f'{_D9}, JD1: the carrier\'s burn, cast by Jin\'do on each carrier every second, its amount the base points '
          'the script passes: the reference row x 3% on the first second, 1% more each second held (heroic 2%), '
          'from 3% again with each new carrier; normal stops rising at 12% (the 10th second: 10 s held is the spec\'s '
          '75%), heroic has no ceiling (JindoLogic.h BurnPct). Shadow, ignores caster modifiers.',
    raw_overrides=_raw('The sight burns.', AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_ALWAYS_HIT
                       | ATTR3_IGNORE_CASTER_MODIFIERS),
)

unseen_216123 = spell(
    id=SPELL_UNSEEN, name='Unseen', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES | ATTR0_DO_NOT_DISPLAY | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=_AURA_MOD_INVISIBILITY, base_points=_INVISIBILITY_AMOUNT - 1,
                    die_sides=1, misc_value=_INVISIBILITY_DELUSIONS, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded=_FLAT_EXCLUDED)],
    spell_icon_id=_ICON_SHADE,
    notes=f'{_D9}, JD2 / JD3 / JD5 / JD6: what only the Delusions see: invisibility type 2 at 1,000 (a copy of stock '
          'Shade of Jin\'do Passive 24307). A permanent aura (duration -1), so an unseen creature can still fight '
          '(Object.cpp CanDetectInvisibilityOf). On the Shades, the vanished Jin\'do, the real ward\'s glow and the '
          'heroic pit trolls; the script takes it off while a carrier stands within 10 yd (shown to everyone) and '
          'puts it back 3 s after (Jin\'do stays shown).',
    raw_overrides=kit_raw(instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

shown_look_216124 = self_visual(
    SPELL_SHOWN_LOOK, 'Dragged into the Light', JD_SHOWN,
    f'{_D9}, JD2 / JD6: the flare as an unseen unit is shown to everyone (SV 9343, VR\'s pick). Look only.',
    icon=_ICON_SHADE, school=School.SHADOW,
)

# --- JD2 the Shades ---------------------------------------------------------------------------------------------------

shadow_shock_216125 = spell(
    id=SPELL_SHADOW_SHOCK, name='Shadow Shock', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_NO_ACTIVE_DEFENSE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=SHADOW_SHOCK_HUNDREDTHS - 1, die_sides=1,
                    implicit_target_a=_TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXCLUDED)],
    spell_icon_id=_ICON_SHADOW_SHOCK,
    notes=f'{_D9}, JD2: a Shade of Jin\'do\'s shock on a random player of the fight (never one in the pit), every 2 s '
          'each: 15% of the reference row (the tank row on a tank; the same on heroic). A copy of Shadow Shock 19460 '
          '(SV 4209). Shadow, ignores caster modifiers, no LoS.',
    raw_overrides=_raw('Lashes the target with dark magic.', AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_ALWAYS_HIT
                       | ATTR3_IGNORE_CASTER_MODIFIERS, SpellVisualID_1=JD_SHOCK),
)
scripted_by(shadow_shock_216125, _REFFLAT_DAMAGE)

# --- JD3 the shell game -----------------------------------------------------------------------------------------------

ward_plant_look_216126 = self_visual(
    SPELL_WARD_PLANT_LOOK, 'Powerful Healing Ward', JD_WARD_CAST,
    f'{_D9}, JD3: a ward rises, the real one and the false alike (Powerful Healing Ward 24309\'s SV 135). Look only.',
    icon=_ICON_WARD,
)

ward_heal_216127 = spell(
    id=SPELL_WARD_HEAL, name='Powerful Healing Ward', school=School.NATURE, dispel=0, mechanic=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL, base_points=0, die_sides=1, implicit_target_a=_TARGET_UNIT_TARGET_ALLY,
                    potency_excluded=_CUSTOM_EXCLUDED)],
    spell_icon_id=_ICON_WARD_HEAL,
    notes=f'{_D9}, JD3: the real ward heals Jin\'do every 3 s while it stands: 1% of his health (heroic 2%), the '
          'amount the script passes (his max health x the percent). A copy of the stock heal 24311 (10,000 flat; SV '
          '865). Ignores caster modifiers; no threat.',
    raw_overrides=_raw('Heals Jin\'do.', AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_ALWAYS_HIT
                       | ATTR3_IGNORE_CASTER_MODIFIERS, SpellVisualID_1=JD_WARD_HEAL),
)

ward_glow_216128 = _look(
    SPELL_WARD_GLOW, 'Delusion\'s Glow', JD_WARD_GLOW,
    f'{_D9}, JD3: the real ward\'s glow, worn by an unseen stalker (216123, type 2) standing on the real ward: only a '
    'carrier sees it (VR finding 7: no per-viewer look exists in 3.3.5, so the glow rides on a unit the curse alone '
    'detects; [unverified] that a State on an unseen stalker plays for a detecting viewer). SV 4381, the white '
    'focused-casting glow (VR\'s pick; ALT SV 90801). Look only.',
    icon=_ICON_WARD,
)

ward_swell_216129 = spell(
    id=SPELL_WARD_SWELL, name='Swelling Ward', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=SWELL_MS + 1000,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_SCALE, base_points=SWELL_SCALE_PCT - 1,
                    die_sides=1, implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_FLAT_EXCLUDED)],
    spell_icon_id=_ICON_WARD,
    notes=f'{_D9}, JD3: a false ward that took a lethal hit holds at 1 health and swells for 1.5 s (scale +50%) under '
          'the 8 yd circle of its burst (the warning); then it bursts (216130) and dies. 2.5 s long (rule 31).',
    raw_overrides=kit_raw('Swelling.', 'Swelling.', instant=True, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, SpellVisualID_1=JD_WARD_BURST),
)

ward_burst_hit_216130 = resolve_copy(
    SPELL_WARD_BURST_HIT, 'Ward Burst', School.NATURE, 'A false ward bursts.',
    f'{_D9}, JD3: a false ward\'s burst, the registry\'s 8 yd Circle on it 1.5 s after the lethal hit: 30% of the '
    'reference row (heroic 60%; the tank row on a tank). SV 713, Sapper Explode (VR\'s pick).',
    icon=_ICON_WARD, visual=JD_WARD_BURST,
)

ward_burst_look_216131 = self_visual(
    SPELL_WARD_BURST_LOOK, 'Ward Burst', JD_WARD_BURST,
    f'{_D9}, JD3: the false ward\'s burst where it stood (SV 713). Look only.',
    icon=_ICON_WARD,
)

ward_shuffle_look_216132 = self_visual(
    SPELL_WARD_SHUFFLE_LOOK, 'Shell Game', JD_VANISH,
    f'{_D9}, JD3 (heroic): the puff on every ward as they change places, 5 s after they rise (SV 255). Look only.',
    icon=_ICON_WARD,
)

# --- JD4 Hex ----------------------------------------------------------------------------------------------------------

hex_216133 = spell(
    id=SPELL_HEX, name='Hex', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.TRANSFORM, misc_value=_ENTRY_ISLAND_FROG,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY),
             Effect(type=EffectType.APPLY_AURA, apply_aura=_AURA_MOD_PACIFY_SILENCE,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_HEX,
    notes=f'{_D9}, JD4: at 10, 30 and 50 s on his tank (heroic: and 1 player per 10 besides): a frog (stock Hex '
          '17172\'s transform, Island Frog 7552, CDI 6297) that can neither attack nor cast until the Delusions reach '
          'them (the pass takes it off: "the curse sees through the hex"). The other tank takes him (the bots\' taunt '
          'swap event). It lasts for good otherwise: no dispel, no cancel, no mechanic (nothing breaks it), not broken '
          'by damage. Stock SV 2295. Leaving Zul\'Gurub drops it; the fight\'s end strips it.',
    raw_overrides=kit_raw('Turned into a frog. Only the Delusions of Jin\'do see through it.',
                          'A frog: cannot attack or cast. The Delusions of Jin\'do see through it.', CastingTimeIndex=1,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx3=ATTR3_ALWAYS_HIT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP, SpellVisualID_1=JD_HEX),
)

# --- JD5 the volunteers -----------------------------------------------------------------------------------------------

banish_look_216134 = _look(
    SPELL_BANISH_LOOK, 'Banish', JD_BANISH,
    f'{_D9}, JD5: on each volunteer as Jin\'do sends them to the pit (stock Banish 24466\'s SV 681); the script '
    'teleports them to the pit\'s floor (section 7 #21 A: the stock target copied at z 78, no 12 yd drop). Look only.',
    icon=_ICON_BANISH, target=TARGET_UNIT_TARGET_ANY, duration_ms=1000,
)

blood_ritual_216135 = spell(
    id=SPELL_BLOOD_RITUAL, name='Blood Ritual', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_NO_ACTIVE_DEFENSE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=200.0, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=RITUAL_HUNDREDTHS - 1, die_sides=1,
                    implicit_target_a=_TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXCLUDED)],
    spell_icon_id=_ICON_RITUAL,
    notes=f'{_D9}, JD5: while any Sacrificed Troll lives, every second, on every player of the fight (the pit too, the '
          'charmed aside): 4% of the reference row (heroic 6%: EffectMiscValueB 600). Shadow, ignores caster '
          'modifiers.',
    raw_overrides=_raw('The ritual drinks the raid\'s blood.', AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_ALWAYS_HIT
                       | ATTR3_IGNORE_CASTER_MODIFIERS, EffectMiscValueB_1=RITUAL_HEROIC_HUNDREDTHS),
)
scripted_by(blood_ritual_216135, _REFFLAT_DAMAGE)

ritual_beam_216136 = _look(
    SPELL_RITUAL_BEAM, 'Blood Ritual', JD_RITUAL,
    f'{_D9}, JD5: one blood chain from the pit\'s center to Jin\'do while the trolls live (VR\'s call: one chain, not '
    'one per troll): channeled by the Blood Ritual stalker 301486 at him (triggered), until the stalker despawns. '
    'SV 7270 (bloodbolt chest chain). IS_CHANNELED, no interrupt flags, ALLOW_ACTION_DURING_CHANNEL. Look only.',
    icon=_ICON_RITUAL, target=TARGET_UNIT_TARGET_ANY,
    more=dict(InterruptFlags=0, AuraInterruptFlags=0, ChannelInterruptFlags=0,
              AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT, AttributesEx3=ATTR3_ALWAYS_HIT,
              AttributesEx5=_ATTR5_ALLOW_ACTION_DURING_CHANNEL),
)

# --- JD6 the vanishing act, JD7 the Bag of Whammies -------------------------------------------------------------------

vanish_look_216137 = self_visual(
    SPELL_VANISH_LOOK, 'Vanish', JD_VANISH,
    f'{_D9}, JD6: the puff where he stands as he vanishes at 50 s (Vanish Visual 24222\'s SV 255). Look only.',
    icon=_ICON_VANISH,
)

whammy_hit_216138 = resolve_copy(
    SPELL_WHAMMY_HIT, 'Bag of Whammies', School.SHADOW, 'A whammy from the bag.',
    f'{_D9}, JD7: a whammy, the registry\'s 6 yd Circle on a random player\'s spot 2 s after it lands: 40% of the '
    'reference row (heroic 60%; the tank row on a tank), with Shrunk (216139) as its rider. Three volleys 2 s apart '
    'from 50 s. SV 713 (Sapper Explode, VR\'s pick).',
    icon=_ICON_SHRINK, visual=JD_WHAMMY,
)

shrunk_216139 = spell(
    id=SPELL_SHRUNK, name='Shrunk', school=School.SHADOW, dispel=0, mechanic=0, attributes=ATTR0_AURA_IS_DEBUFF,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=SHRUNK_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE,
                    base_points=-SHRUNK_PCT - 1, die_sides=1, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_FLAT_EXCLUDED),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_SCALE, base_points=-SHRUNK_PCT - 1,
                    die_sides=1, implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_FLAT_EXCLUDED)],
    spell_icon_id=_ICON_SHRINK,
    notes=f'{_D9}, JD7: a whammy\'s rider: damage dealt -50% (every school) and half size for 10 s. A new hit '
          'refreshes it. No dispel. Shrink 7289\'s SV 279.',
    raw_overrides=kit_raw('Shrunk by a whammy.', 'Damage dealt reduced by $s1%.', CastingTimeIndex=1,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx3=ATTR3_ALWAYS_HIT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP, SpellVisualID_1=JD_SHRUNK),
)

# --- JD8 the Brain Wash Totem -----------------------------------------------------------------------------------------

brain_wash_216140 = spell(
    id=SPELL_BRAIN_WASH, name='Brain Wash', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=200.0, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=_AURA_MOD_CHARM, base_points=99,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_BRAIN_WASH,
    notes=f'{_D9}, JD8 (rulings 121, 122, 125, 127): from 5:00 each Brain Wash Totem\'s victims (1 per 10, heroic 1 '
          'per 5, one more each totem; tanks and carriers last) are Jin\'do\'s for the rest of the fight: MOD_CHARM '
          '(BasePoints 99 + DieSides 1: up to level 100; the Arugal precedent 206069), cast by Jin\'do so the core\'s '
          'charm AI fights for him beside his melee (the totem is the look and the line). Not channeled (a copy of '
          'Brain Wash 24261 without its channel: one caster holds many), so nothing ends it but the fight\'s end; '
          'the totem cannot be attacked. The charmed deal full damage; they may be killed or crowd controlled (ruling '
          '127); the bots read it as a turned teammate (the descriptor\'s hostilePlayerAuras). Mechanic none, Dispel '
          'none, NO_IMMUNITIES. When every living player of the fight is charmed the script kills them (the wipe). '
          'Mind Control 15690\'s SV 3699 (VR\'s pick).',
    raw_overrides=kit_raw('Charmed by the Brain Wash Totem: Jin\'do\'s for the rest of the show.',
                          'Charmed: fighting for Jin\'do.', CastingTimeIndex=1, SpellVisualID_1=JD_CHARM,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=ATTR3_ALWAYS_HIT,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

brain_wash_look_216141 = _look(
    SPELL_BRAIN_WASH_LOOK, 'Brain Wash', JD_BRAIN_WASH,
    f'{_D9}, JD8: the totem\'s hold on each player it takes, cast by the totem (Brain Wash 24261\'s SV 177). Look '
    'only.',
    icon=_ICON_BRAIN_WASH, target=TARGET_UNIT_TARGET_ANY, duration_ms=2000,
)

totem_look_216142 = self_visual(
    SPELL_TOTEM_LOOK, 'Brain Wash Totem', JD_TOTEM,
    f'{_D9}, JD8: the totem rises beside Jin\'do (Summon Brain Wash Totem 24262\'s SV 368). Look only.',
    icon=_ICON_TOTEM,
)
