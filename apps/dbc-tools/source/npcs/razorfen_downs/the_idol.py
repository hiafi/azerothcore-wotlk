"""
Razorfen Downs build D1, The Idol (slot 4, encounter 1179) (.agents/plans/razorfen-downs-build/
razorfen-downs-build.HANDOFF.md s3.5 D1, s3.6; build spec docs/dungeons/razorfen-downs-rework.md). WP-D1 owns this
file: its spells sit in 221600-221699, its creatures in 301970-301975 (Patron, Flamecaller, Captain, Chef, the oven
and mouth triggers) (modules/mod-dungeon-bosses src/RazorfenDowns/RazorfenDownsRework.h).

- 7356 Plaguemaw the Rotting, the event's last unit and the encounter's credit: WP-S0's binding below (boss_binding:
  boss_plaguemaw_rework, SmartAI off (the S0 rev drops the stock row), the s3.6 normal HealthModifier, immunity 1977,
  INSTANCE_BIND with both assist flags, detection 12): warrior 37 base 1,336 x 59.881 = 80,002; the stock
  DamageModifier, level and faction 152 stay.
- 8516 Belnistrasz, the controller: npc_belnistrasz_rework, SmartAI off, npcflag 3 (gossip added to his stock quest
  giver flag) and the gossip menu 5300066 (Q writes its text, D1 its "Begin the ritual" option; Q turns the quest flag
  off). The stock npc_belnistrasz script stays in the core, unbound. The S0 rev moves his spawn to the channel point.

One creature_template_columns call per entry (never declare it twice): a WP adds its columns to these calls. D1
adds Plaguemaw's subname (Build spec: "the Gourmand") and nothing to Belnistrasz.

WP-D1's creatures (IdolLogic.h; the C++ sets every wave unit's health itself, Idol::Health, so the HealthModifier
below is the template's fallback at the spec's normal value on the live bases, creature_classlevelstats basehp0 SELECT
2026-12-12: warrior 36 1,277, mage 36 935, warrior 37 1,336):

- 301970 Death's Head Patron: warrior 36, normal, 1,500 (x 1.175), melee fodder; heroic stage 2's walkers (Hungry).
- 301971 Death's Head Flamecaller: mage 36, normal, 3,000 (x 3.209): Flame Strike, heroic Stoke the Oven.
- 301972 Death's Head Captain: warrior 36, elite, 5,000 (x 3.916): Battle Command, heroic Bloodlust.
- 301973 The Chef: warrior 37, elite, 12,000 (x 8.982), immunity 1977 (stun immune, Build spec): Meat Hook, Cleaver;
  he wields "Monster - Cleaver" 2827 (the script's virtual item).
- 301974 Idol Oven: the oven trigger (a look: the flare at each new Heat stack). KIT_HELPER, no script.
- 301975 The Idol: the mouth trigger, the registry owner (hostile KIT_HELPER: the BM resolve marker copies the owner's
  faction, so the friendly Belnistrasz cannot own the hits), the summoner of every wave unit and of Plaguemaw, the
  Breath's speaker. npc_rfd_idol_mouth_rework.

The four wave units share npc_rfd_idol_wave_rework (one AI by entry), faction 152, no XP, no loot and both assist
flags (rule 29). They are combat adds: WP-H lists them in `extra=` (shared-file request in the D1 report); until it
mints their heroic entries the script sets the heroic health itself and _heroic_column adds nothing.

Spells. Every hit is a percent of the reference row (the tank row on the tank) set per target by the registry (resolve
copies) or by spell_dungeon_refflat_periodic (Oven Heat). The kick table (s3.5): Flame Strike; heroic Bloodlust, then
Stoke the Oven, all kickable (InterruptFlags 15, PreventionType 1). The Chef's two bars and Putrid Belch must land
(InterruptFlags 0, PreventionType 0; rule 124: Physical and Nature, no kickable bar of the same unit shares it).

  221600  Oven Heat          ID2 the stacking Fire periodic on everyone in the room (0.5% a stack every 2 s)
  221601  Flame Spit         ID3 the 5 yd circle's hit: resolve copy (Fire)
  221602  Burning Fat        ID3 the fat's tick: resolve copy (Fire)
  221603  Flame Strike       ID5 the Flamecaller's 2 s bar (Fire, kickable)
  221604  Flame Strike       ID5 its 5 yd circle's hit: resolve copy (Fire, V ID_STRIKE)
  221605  The Idol's Breath  ID4 the cone's hit: resolve copy (Fire)
  221606  The Idol's Breath  ID4 the flame from the mouth (look, V ID_BREATH)
  221607  The Idol's Breath  ID4 the mark on the marked player
  221608  Battle Command     ID5 the Captain's banner (look, V ID_CAPTAIN_FLAG)
  221609  Battle Command     ID5 on a Patron within 15 yd: damage done +50% (heroic 100%), refreshed every second
  221610  Meat Hook          ID5 the Chef's 1.5 s wind-up (Physical, must land)
  221611  Meat Hook          ID5 the first player's hit: resolve copy (Physical)
  221612  Meat Hook          ID5 the chain at the pull (look, V ID_HOOK)
  221613  Cleaver            ID5 the Chef's 1.5 s wind-up (Physical, must land)
  221614  Cleaver            ID5 the 8 yd frontal's hit: resolve copy (Physical)
  221615  Devour             ID6 Plaguemaw pulls a meal in (look, V ID_DEVOUR)
  221616  Glutted            ID6 a stack a meal: damage done +10%
  221617  Putrid Belch       ID6 the 2 s bar (Nature, must land, V ID_BELCH)
  221618  Putrid Belch       ID6 the 10 yd circle's hit: resolve copy (Nature)
  221619  Putrid Stench      ID6 the rider: Disease, Strength and Agility down 10 s
  221620  Putrid Belch       ID6 the mark on everyone within 10 yd at the cast (P8 pre-heal)
  221621  Stoke the Oven     ID5 heroic the Flamecaller's 2.5 s bar (Fire, kickable)
  221622  Bloodlust          ID5 heroic the Captain's 3 s bar (Nature, kickable)
  221623  Bloodlust          ID5 heroic the buff: attacks and casts 30% faster until the unit dies (Magic)
  221624  Hungry             ID1 heroic a walking Patron's mark (the bots' control target)
  221625  Oven Flare         ID2 the oven flares at each new Heat stack (look)
  221626  Flame Spit         ID3 the spit from the mouth (look, V ID_FLAME_SPIT)
  221627  Putrid Belch       ID6 the cloud round him at the hit (look, V ID_BELCH_BURST)
  221628-221699 spare.

Visual ids are WP-V's (._visuals; every look is unconfirmed until seen in game).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR0_DO_NOT_LOG,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
)
from lib.dsl.registry import (
    creature_model,
    creature_template,
    creature_template_columns,
    custom_attr,
    scripted_by,
    spell,
)

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    BELNISTRASZ,
    FACTION_RAZORFEN,
    FLAGS_EXTRA_DONT_CALL_ASSISTANCE,
    FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    FLAGS_EXTRA_NO_XP,
    IMMUNITY_RFD_BOSS,
    KIT_CREATURE,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_HUMANOID,
    TYPE_NOT_SPECIFIED,
    aura_text,
    belnistrasz_binding,
    boss_binding,
    boss_emote,
    heroic_entry,
    kit_raw,
    resolve_copy,
    say,
    self_visual,
    yell,
)
from ._visuals import (
    CAPTAIN_SCALE,
    CHEF_SCALE,
    DISPLAY_CAPTAIN,
    DISPLAY_CHEF,
    DISPLAY_FLAMECALLER,
    DISPLAY_INVISIBLE_STALKER,
    DISPLAY_PATRON,
    DISPLAY_PLAGUEMAW,
    ID_BELCH,
    ID_BELCH_BURST,
    ID_BLOODLUST,
    ID_BREATH,
    ID_CAPTAIN_FLAG,
    ID_DEVOUR,
    ID_FIREBALL,
    ID_FLAME_SPIT,
    ID_HOOK,
    ID_PATRON_GLOW,
    ID_STRIKE,
    PLAGUEMAW_SCALE,
)

PLAGUEMAW = 7356

plaguemaw_7356 = creature_template_columns(PLAGUEMAW, **boss_binding(PLAGUEMAW, subname='the Gourmand'))
# V's look: the stock zombie display at x1.4 (HANDOFF section 3.10; R-1-LOOT Minor 1: the scale was never applied).
creature_model(PLAGUEMAW, display_id=DISPLAY_PLAGUEMAW, scale=PLAGUEMAW_SCALE)
belnistrasz_8516 = creature_template_columns(BELNISTRASZ, **belnistrasz_binding())

_D1 = 'Razorfen Downs build WP-D1 (The Idol)'

# --- ids (IdolLogic.h IdolSpells: kSpellSlice.first + n; the creatures RazorfenDownsRework.h) -------------------------

SPELL_OVEN_HEAT = 221600
SPELL_FLAME_SPIT = 221601
SPELL_SPIT_FAT = 221602
SPELL_FLAME_STRIKE_BAR = 221603
SPELL_FLAME_STRIKE = 221604
SPELL_BREATH = 221605
SPELL_BREATH_LOOK = 221606
SPELL_BREATH_MARK = 221607
SPELL_BATTLE_COMMAND = 221608
SPELL_COMMANDED = 221609
SPELL_MEAT_HOOK_BAR = 221610
SPELL_MEAT_HOOK = 221611
SPELL_MEAT_HOOK_LOOK = 221612
SPELL_CLEAVER_BAR = 221613
SPELL_CLEAVER = 221614
SPELL_DEVOUR_LOOK = 221615
SPELL_GLUTTED = 221616
SPELL_BELCH_BAR = 221617
SPELL_BELCH = 221618
SPELL_PUTRID_STENCH = 221619
SPELL_BELCH_MARK = 221620
SPELL_STOKE_BAR = 221621
SPELL_BLOODLUST_BAR = 221622
SPELL_BLOODLUST = 221623
SPELL_HUNGRY = 221624
SPELL_OVEN_FLARE = 221625
SPELL_SPIT_LOOK = 221626
SPELL_BELCH_BURST = 221627
SPELLS_USED = 28

NPC_PATRON = 301970
NPC_FLAMECALLER = 301971
NPC_CAPTAIN = 301972
NPC_CHEF = 301973
NPC_OVEN = 301974
NPC_MOUTH = 301975

WAVE_SCRIPT = 'npc_rfd_idol_wave_rework'
MOUTH_SCRIPT = 'npc_rfd_idol_mouth_rework'

# --- numbers (IdolLogic.h Tune; the DT test pins them) ----------------------------------------------------------------

HEAT_HUNDREDTHS = 50                # Tune::kHeatHundredths: 0.5% of the reference row a stack a tick
HEAT_TICK_MS = 2000                 # Tune::kHeatTickMs
HEAT_CAP = 10                       # Tune::kHeatCap: the clock stops at 10 stacks (the user's #8 B)
HEAT_AURA_MS = 6000                 # Tune::kHeatAuraMs: refreshed every 1 s on the room's players (R-1-A M1)
STRIKE_CAST_MS = 2000               # Tune::kStrikeCastMs
HOOK_WIND_MS = 1500                 # Tune::kHookWindMs
CLEAVER_WIND_MS = 1500              # Tune::kCleaverWindMs
BELCH_CAST_MS = 2000                # Tune::kBelchCastMs
STOKE_CAST_MS = 2500                # Tune::kStokeCastMs
LUST_CAST_MS = 3000                 # Tune::kLustCastMs
LUST_HASTE_PCT = 30                 # Tune::kLustHastePct
COMMAND_PCT = 50                    # Tune::kCommandPct.normal (the script sends the difficulty's value as base point 0)
COMMAND_AURA_MS = 2500              # Tune::kCommandAuraMs: refreshed every 1 s pulse, lapses 1.5 s out of range
GLUTTED_PCT = 10                    # Tune::kGluttedPct
STENCH_MS = 10000                   # Tune::kStenchMs
STENCH_STAT_PCT = 10                # Tune::kStenchStatPct
SPIT_SPEED = 25.0                   # Tune::kSpitMissileSpeed (yd/s)
BREATH_MARK_MS = 2500               # outlasts the 2 s warning (Tune::kBreathWarnMs); the hit ends the threat
BELCH_MARK_MS = 2500                # outlasts the 2 s cast (Tune::kBelchCastMs)
STACK_LIMIT = 255                   # CumulativeAura: the client's counter (no design cap: heroic Glutted)
SCHOOL_MASK_ALL = 127
LEVEL_WAVE = 36
LEVEL_CHEF = 37

_INTERRUPT_FLAGS_KICKABLE = 15      # movement, pushback, interrupt, auto attack (the stock 9532 value)
_PREVENTION_SILENCE = 1
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000
_TARGET_DEST_DEST = 87
_TARGET_FLAG_DEST_LOCATION = 0x40
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_CU_AURA_CANNOT_BE_SAVED = 0x01000000   # SpellInfo.h SPELL_ATTR0_CU_AURA_CANNOT_BE_SAVED
_DISPEL_MAGIC = 1
_DISPEL_DISEASE = 3
_STAT_STRENGTH = 0
_STAT_AGILITY = 1
_REFFLAT_PERIODIC = 'spell_dungeon_refflat_periodic'
_REFFLAT_EXCLUDED = (f'{_D1}: a percent of the reference row (hundredths in the value) through the kit\'s '
                     'spell_dungeon_refflat_periodic')
_FIXED_PCT = f'{_D1}: a flat percent of a stat, not a damage or heal value'

# Icons of the stock spells each one stands in for (stock SpellIconID as other DT files cite them).
_ICON_HEAT = 1197                   # Heat Wave 35236
_ICON_FIREBALL = 185                # Fireball Volley 11988
_ICON_FLAMESTRIKE = 37              # Flamestrike 2120
_ICON_FLAME_BREATH = 11             # Flame Breath 16390
_ICON_BATTLE_SHOUT = 456            # Battle Shout 2048
_ICON_HOOK = 2735                   # INV_Misc_Hook_01
_ICON_CLEAVE = 277                  # Cleave 15496
_ICON_DEVOUR = 243                  # Devour 38895
_ICON_GORGED = 169                  # Death Wish 12292
_ICON_PLAGUE_CLOUD = 1614           # Plague Cloud 3256
_ICON_FIRE_NOVA = 33                # Fire Nova 11969
_ICON_BLOODLUST = 38                # Bloodlust 6742
_ICON_HUNGRY = 146                  # Cannibalize 20577

# --- texts (rule 99: yells type 14, says type 12, boss emotes type 41; hand SQL in rev_the_idol_razorfen_downs.sql,
# rendered by _common.creature_text_sql; IdolLogic.h names the groups). Belnistrasz's stock groups 0-7 stay. ----------

TEXT_COMMENT_BELNISTRASZ = 'Belnistrasz (Razorfen Downs build D1)'
TEXTS_BELNISTRASZ = [
    yell(10, 'Here they come! Keep them off me while I work the ritual!'),
    yell(11, 'Flamecallers! Stop their spells before they burn us all!'),
    yell(12, 'A captain leads this pack. Cut him down first!'),
    yell(13, 'That brute is their butcher. Stay out of his reach!'),
    yell(14, 'Something foul comes for the oven. Plaguemaw! Kill him and the idol falls silent!'),
    yell(15, 'It is done! The idol\'s fire is out.'),
    say(16, 'The ritual has failed. Speak to me when you are ready to try again.'),
    say(17, 'Clear this room first, $n. I cannot work the ritual with their kind still here.'),
]
TEXT_COMMENT_MOUTH = 'The Idol (Razorfen Downs build D1)'
TEXTS_MOUTH = [
    boss_emote(0, "%s's mouth turns toward $N!"),
]
TEXT_COMMENT_PLAGUEMAW = 'Plaguemaw the Rotting (Razorfen Downs build D1)'
TEXTS_PLAGUEMAW = [
    boss_emote(0, '%s smells the oven and comes to eat.'),
]
TEXT_COMMENT_CHEF = 'The Chef (Razorfen Downs build D1)'
TEXTS_CHEF = [
    yell(0, 'Into the pot with you!'),
]


# --- helpers ----------------------------------------------------------------------------------------------------------

def _heroic_column(entry: int) -> dict:
    """`difficulty_entry_1` of a build unit once WP-H has predicted or minted its heroic entry (heroic_entry reads the
    lock, then HEROIC_PREDICTED); until then the unit has none and the script sets the heroic health itself."""
    try:
        return {'difficulty_entry_1': heroic_entry(entry)}
    except KeyError:
        return {}


def _kick_bar(spell_id: int, name: str, school: School, cast_ms: int, desc: str, notes: str, *, visual: int,
              icon: int):
    """A kickable named cast with no effect of its own (DUMMY on the caster; the script lands the mechanic at its end,
    the kit's BarLatch): InterruptFlags 15 and silence, DefenseType 0 (no haste shortens it), the swing timer left
    alone."""
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, DefenseType=0, SpellVisualID_1=visual, InterruptFlags=_INTERRUPT_FLAGS_KICKABLE,
                              PreventionType=_PREVENTION_SILENCE,
                              AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                              AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS, AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _land_bar(spell_id: int, name: str, cast_ms: int, desc: str, notes: str, *, icon: int, visual: int = 0,
              school: School = School.NORMAL):
    """A must-land named cast: the kit's cast_bar (DUMMY on the caster, InterruptFlags 0, PreventionType 0) plus
    ATTR2_DO_NOT_RESET_COMBAT_TIMERS, so the caster's swing timer runs on through the bar (R-1-A M3). Local: the
    shared cast_bar stays byte-identical for the other dungeons."""
    raw = kit_raw(desc, InterruptFlags=0, PreventionType=0, AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
                  AttributesEx4=ATTR4_NO_CAST_LOG)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, cast_time_ms=cast_ms, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _worn_look(spell_id: int, name: str, visual: int, notes: str, *, icon: int, school: School = School.NORMAL):
    """A look a unit wears on itself until the script removes it or the unit dies (duration -1, DUMMY aura, no
    handler). Hidden from the log and the aura bar."""
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0,
        attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _aimed_look(spell_id: int, name: str, visual: int, notes: str, *, icon: int, school: School = School.NORMAL):
    """Visual only, aimed: an instant DUMMY (no handler) cast at a unit, triggered (the missile, the chain or the
    stream from the caster to it). DO_NOT_DISPLAY | DO_NOT_LOG, no threat, ignores line of sight."""
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0,
        attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _mark(spell_id: int, name: str, duration_ms: int, desc: str, aura_desc: str, notes: str, *, icon: int,
          school: School = School.FIRE):
    """A harmless debuff on a player (DUMMY, no handler) the players and bots read; the script puts it on."""
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0,
        attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, aura_text(aura_desc), CastingTimeIndex=1, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                              AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
    )


# --- the wave units and the idol triggers -----------------------------------------------------------------------------

_WAVE_FLAGS_EXTRA = FLAGS_EXTRA_NO_XP | FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS

_WAVE = {**KIT_CREATURE, 'faction': FACTION_RAZORFEN, 'type': TYPE_HUMANOID, 'minlevel': LEVEL_WAVE,
         'maxlevel': LEVEL_WAVE, 'unit_class': 1, 'rank': 0, 'unit_flags': 0, 'detection_range': 0.0, 'lootid': 0,
         'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0, 'maxgold': 0, 'flags_extra': _WAVE_FLAGS_EXTRA,
         'ScriptName': WAVE_SCRIPT}

death_s_head_patron_301970 = creature_template(
    NPC_PATRON, "Death's Head Patron",
    **{**_WAVE, 'HealthModifier': 1.175, 'DamageModifier': 0.6, **_heroic_column(NPC_PATRON)},
)
creature_model(NPC_PATRON, display_id=DISPLAY_PATRON)

death_s_head_flamecaller_301971 = creature_template(
    NPC_FLAMECALLER, "Death's Head Flamecaller",
    **{**_WAVE, 'unit_class': 8, 'HealthModifier': 3.209, 'DamageModifier': 1.0, **_heroic_column(NPC_FLAMECALLER)},
)
creature_model(NPC_FLAMECALLER, display_id=DISPLAY_FLAMECALLER)

death_s_head_captain_301972 = creature_template(
    NPC_CAPTAIN, "Death's Head Captain",
    **{**_WAVE, 'rank': 1, 'HealthModifier': 3.916, 'DamageModifier': 1.7, **_heroic_column(NPC_CAPTAIN)},
)
creature_model(NPC_CAPTAIN, display_id=DISPLAY_CAPTAIN, scale=CAPTAIN_SCALE)

the_chef_301973 = creature_template(
    NPC_CHEF, 'The Chef',
    **{**_WAVE, 'minlevel': LEVEL_CHEF, 'maxlevel': LEVEL_CHEF, 'rank': 1, 'HealthModifier': 8.982,
       'DamageModifier': 3.0, 'CreatureImmunitiesId': IMMUNITY_RFD_BOSS, **_heroic_column(NPC_CHEF)},
)
creature_model(NPC_CHEF, display_id=DISPLAY_CHEF, scale=CHEF_SCALE)

_HELPER = {**KIT_HELPER, 'minlevel': LEVEL_CHEF, 'maxlevel': LEVEL_CHEF, 'rank': 0, 'unit_class': 1,
           'type': TYPE_NOT_SPECIFIED}

idol_oven_301974 = creature_template(NPC_OVEN, 'Idol Oven', **{**_HELPER, 'ScriptName': ''})
creature_model(NPC_OVEN, display_id=DISPLAY_INVISIBLE_STALKER)

the_idol_301975 = creature_template(NPC_MOUTH, 'The Idol', **{**_HELPER, 'ScriptName': MOUTH_SCRIPT})
creature_model(NPC_MOUTH, display_id=DISPLAY_INVISIBLE_STALKER)

# --- ID2 Oven Heat ----------------------------------------------------------------------------------------------------

oven_heat_221600 = spell(
    id=SPELL_OVEN_HEAT, name='Oven Heat', school=School.FIRE, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=HEAT_AURA_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE,
                    base_points=HEAT_HUNDREDTHS - 1, die_sides=1, amplitude=HEAT_TICK_MS,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_REFFLAT_EXCLUDED)],
    spell_icon_id=_ICON_HEAT,
    notes=f'{_D1}: the fight\'s clock on everyone in the idol room: one stack at "Begin the ritual", one more every '
          '20 s, heroic one more per landed Stoke the Oven, at most 10 (the soft enrage; the user\'s #8 B). Each '
          'stack 0.5% of the reference row every 2 s (the tank row on the tank) through '
          'spell_dungeon_refflat_periodic (the engine multiplies '
          'by the stacks). The controller keeps every living room player at the clock\'s count (the mouth is the '
          'caster) and takes it off at the win or the wipe end. 6 s long, refreshed by the controller\'s 1 s tick on '
          'the room\'s players, and never saved (CU_AURA_CANNOT_BE_SAVED): it lapses off a player who left the room '
          'or logged out (R-1-A M1). Unavoidable: Dispel none, NO_IMMUNITIES.',
    raw_overrides=kit_raw('The idol\'s heat.', aura_text('The idol\'s heat. Fire damage over time, more with each '
                                                         'stack.'),
                          instant=True, CumulativeAura=HEAT_CAP,
                          AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
scripted_by(oven_heat_221600, _REFFLAT_PERIODIC)
custom_attr(oven_heat_221600, _CU_AURA_CANNOT_BE_SAVED)

oven_flare_221625 = self_visual(
    SPELL_OVEN_FLARE, 'Oven Flare', ID_FIREBALL,
    f'{_D1}: the oven trigger (301974) flares at each new Heat stack. V ID_FIREBALL (SV 516, the Fireball impact; '
    'no VR pick for the oven: a playtest look). Visual only.', icon=_ICON_HEAT, school=School.FIRE,
)

# --- ID3 Flame Spit and the fat ---------------------------------------------------------------------------------------

flame_spit_221601 = resolve_copy(
    SPELL_FLAME_SPIT, 'Flame Spit', School.FIRE, 'Spat on by the idol.',
    f'{_D1}: every 10 s (heroic 8 s) from 5 s, 5 yd circles at the feet of two (heroic three) random room players, '
    'the tank included, 2 s warning (tag 1060, heroic 1074): 30% (heroic 50%) of the reference row, the tank row on '
    'the tank, and Weakened. Copy of the resolve spell (Fire).', icon=_ICON_FIREBALL,
)

spit_fat_221602 = resolve_copy(
    SPELL_SPIT_FAT, 'Burning Fat', School.FIRE, 'Standing in burning fat.',
    f'{_D1}: each spit leaves the fat where it landed for 8 s (a persistent 5 yd circle, tag 1061, heroic 1076): 2% '
    'of the reference row a second, the tank row on the tank. No Weakened. Copy of the resolve spell (Fire).',
    icon=_ICON_FIREBALL,
)

spit_look_221626 = spell(
    id=SPELL_SPIT_LOOK, name='Flame Spit', school=School.FIRE, attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=0, effects=[Effect(type=EffectType.DUMMY, implicit_target_a=_TARGET_DEST_DEST)],
    spell_icon_id=_ICON_FIREBALL,
    notes=f'{_D1}: the fireball from the mouth trigger, cast (triggered) at each circle\'s center and launched so it '
          'bursts as the 2 s warning ends (SpitLaunchDelayMs). V ID_FLAME_SPIT (SV 94153: the Fireball missile, Fire '
          'Blast\'s burst where it lands) at SPIT_SPEED. Look only (the hit is 221601).',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=ID_FLAME_SPIT, Speed=SPIT_SPEED,
                          Targets=_TARGET_FLAG_DEST_LOCATION, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- ID4 The Idol's Breath --------------------------------------------------------------------------------------------

breath_221605 = resolve_copy(
    SPELL_BREATH, "The Idol's Breath", School.FIRE, 'Burned by the idol\'s breath.',
    f'{_D1}: from 40 s, every 20 s (heroic 15 s): a 30 degree, 40 yd cone from the mouth through a marked random '
    'room player, locked at the mark, 2 s warning (tag 1065, heroic 1075): 40% (heroic 60%) of the reference row, '
    'the tank row on the tank, and Weakened. Copy of the resolve spell (Fire).', icon=_ICON_FLAME_BREATH,
)

breath_look_221606 = self_visual(
    SPELL_BREATH_LOOK, "The Idol's Breath", ID_BREATH,
    f'{_D1}: the flame from the mouth trigger (faced along the cone), kBreathLookLeadMs before the cone lands. V '
    'ID_BREATH (SV 94141, the minted Flame Breath at about 40 yd, pitched down onto the floor; never SV 1483 '
    'unscaled). Visual only.', icon=_ICON_FLAME_BREATH,
    school=School.FIRE,
)

breath_mark_221607 = _mark(
    SPELL_BREATH_MARK, "The Idol's Breath", BREATH_MARK_MS, 'The idol turns its mouth on you.',
    'The idol\'s mouth turns toward you. Move out of the line.',
    f'{_D1}: on the Breath\'s marked player with the mouth\'s emote, for the 2 s warning. Harmless (DUMMY): the '
    'registry cone is the mechanic.', icon=_ICON_FLAME_BREATH,
)

# --- ID5 Flame Strike (Flamecaller) -----------------------------------------------------------------------------------

flame_strike_bar_221603 = _kick_bar(
    SPELL_FLAME_STRIKE_BAR, 'Flame Strike', School.FIRE, STRIKE_CAST_MS, 'Calls down fire.',
    f'{_D1}: a Flamecaller\'s 2 s bar every 8 s from 4 s, while a 5 yd circle is drawn under a random room player '
    'within 40 yd. Kickable (the interrupt list: Flame Strike 1): a kick wipes the circle. No effect of its own: the '
    'registry circle (221604, tag 1062) owns the hit. V ID_FIREBALL (SV 516, the hand precast).',
    visual=ID_FIREBALL, icon=_ICON_FLAMESTRIKE,
)

flame_strike_221604 = resolve_copy(
    SPELL_FLAME_STRIKE, 'Flame Strike', School.FIRE, 'Burned by a Flame Strike.',
    f'{_D1}: the 5 yd circle at the bar\'s end (tag 1062): 30% (heroic 50%) of the reference row, the tank row on '
    'the tank, and Weakened. Copy of the resolve spell (Fire). V ID_STRIKE (SV 94140, the minted ground flame at '
    'about 10 yd across).', icon=_ICON_FLAMESTRIKE, visual=ID_STRIKE,
)

# --- ID5 Battle Command (Captain) -------------------------------------------------------------------------------------

battle_command_221608 = _worn_look(
    SPELL_BATTLE_COMMAND, 'Battle Command', ID_CAPTAIN_FLAG,
    f'{_D1}: the Captain\'s banner, worn from his summon to his death (ruling #37 A: the Horde CTF flag State, V '
    'ID_CAPTAIN_FLAG SV 6823). Look only: the script pulses 221609 on the Patrons within 15 yd every second.',
    icon=_ICON_BATTLE_SHOUT,
)

commanded_221609 = spell(
    id=SPELL_COMMANDED, name='Battle Command', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=COMMAND_AURA_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, base_points=COMMAND_PCT,
                    die_sides=0, misc_value=SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_FIXED_PCT)],
    spell_icon_id=_ICON_BATTLE_SHOUT,
    notes=f'{_D1}: on every Patron within 15 yd of a living Captain, refreshed by his 1 s pulse (2.5 s: it lapses '
          '1.5 s after the Patron leaves the 15 yd or he dies): damage done +50% (heroic +100%; the script sends '
          'the difficulty\'s value as base point 0). Not dispellable (kill order, or drag the Patrons out). V '
          'ID_PATRON_GLOW (SV 6682, the hand glow).',
    raw_overrides=kit_raw('Damage done increased.', aura_text('Commanded by the Captain. Hits harder.'), instant=True,
                          SpellVisualID_1=ID_PATRON_GLOW, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- ID5 Meat Hook and Cleaver (the Chef) -----------------------------------------------------------------------------

meat_hook_bar_221610 = _land_bar(
    SPELL_MEAT_HOOK_BAR, 'Meat Hook', HOOK_WIND_MS, 'Winds up a hook.',
    f'{_D1}: the Chef\'s 1.5 s wind-up every 12 s from 6 s, facing the room player farthest from him, while a 3 yd '
    'line is drawn from him through that player and 3 yd past (tag 1077, no damage of its own). Physical and must '
    'land (InterruptFlags 0, PreventionType 0). The line\'s first player takes 221611 and is pulled.',
    icon=_ICON_HOOK,
)

meat_hook_221611 = resolve_copy(
    SPELL_MEAT_HOOK, 'Meat Hook', School.NORMAL, 'Hooked by the Chef.',
    f'{_D1}: the first player in the hook\'s line (the nearest to the Chef, tag 1066): 30% (heroic 50%) of the '
    'reference row, the tank row on the tank, and Weakened; then the pull to 2 yd in front of him (DungeonKit::'
    'JumpTo; the player\'s pet comes too, rule 110). Copy of the resolve spell (Physical).', icon=_ICON_HOOK,
)

meat_hook_look_221612 = _aimed_look(
    SPELL_MEAT_HOOK_LOOK, 'Meat Hook', ID_HOOK,
    f'{_D1}: the chain from the Chef to the hooked player at the pull. V ID_HOOK (SV 11055, Scourge Hook 50335\'s '
    'Beam_ChainIron; the quilboar has no anim 107, fine). Look only.', icon=_ICON_HOOK,
)

cleaver_bar_221613 = _land_bar(
    SPELL_CLEAVER_BAR, 'Cleaver', CLEAVER_WIND_MS, 'Raises the cleaver.',
    f'{_D1}: the Chef\'s 1.5 s wind-up every 8 s from 4 s while an 8 yd, 90 degree frontal is drawn in front of him '
    '(tag 1068, his target spared). Physical and must land. The registry frontal (221614) owns the hit.',
    icon=_ICON_CLEAVE,
)

cleaver_221614 = resolve_copy(
    SPELL_CLEAVER, 'Cleaver', School.NORMAL, 'Cut by the Chef\'s cleaver.',
    f'{_D1}: the 8 yd frontal at the wind-up\'s end: 30% (heroic 50%) of the reference row to anyone in it but his '
    'target, and Weakened (tag 1068). Copy of the resolve spell (Physical).', icon=_ICON_CLEAVE,
)

# --- ID5 heroic Stoke the Oven and Bloodlust --------------------------------------------------------------------------

stoke_bar_221621 = _kick_bar(
    SPELL_STOKE_BAR, 'Stoke the Oven', School.FIRE, STOKE_CAST_MS, 'Feeds the idol\'s fire.',
    f'{_D1}: heroic, a Flamecaller\'s 2.5 s bar every 10 s from 12 s after it enters. Landed: one more Oven Heat '
    'stack for good (the controller\'s count). Kickable (the interrupt list: Stoke 2). No effect of its own. V '
    'ID_FIREBALL (SV 516, the hand precast).', visual=ID_FIREBALL, icon=_ICON_FIRE_NOVA,
)

bloodlust_bar_221622 = _kick_bar(
    SPELL_BLOODLUST_BAR, 'Bloodlust', School.NATURE, LUST_CAST_MS, 'Drives the pack into a frenzy.',
    f'{_D1}: heroic, the Captain\'s 3 s bar 2 s after he enters. Landed: 221623 on every Patron and Flamecaller in '
    'the room within 60 yd, once; kicked: he tries again 20 s later. Kickable (the interrupt list: Bloodlust 3). No '
    'effect of its own. V ID_BLOODLUST (SV 7870).', visual=ID_BLOODLUST, icon=_ICON_BLOODLUST,
)

bloodlust_221623 = spell(
    id=SPELL_BLOODLUST, name='Bloodlust', school=School.NATURE, dispel=_DISPEL_MAGIC, mechanic=0, attributes=0,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_MELEE_HASTE, base_points=LUST_HASTE_PCT,
                    die_sides=0, implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_FIXED_PCT),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_CASTING_SPEED_NOT_STACK,
                    base_points=LUST_HASTE_PCT, die_sides=0, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_FIXED_PCT)],
    spell_icon_id=_ICON_BLOODLUST,
    notes=f'{_D1}: heroic, on every Patron and Flamecaller the Captain\'s bar reaches: attacks and casts 30% faster '
          'until the unit dies. Magic: a purge takes it off one add at a time (the descriptor\'s purge list). V '
          'ID_BLOODLUST (SV 7870).',
    raw_overrides=kit_raw('Attacks and casts faster.', aura_text('Bloodlust. Attacks and casts faster.'),
                          instant=True, SpellVisualID_1=ID_BLOODLUST, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

hungry_221624 = spell(
    id=SPELL_HUNGRY, name='Hungry', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_HUNGRY,
    notes=f'{_D1}: heroic, on a Patron called after Plaguemaw: it walks to him to be eaten and never fights. The '
          'bots\' control target (the descriptor\'s ControlEntry WhileAura: slow, root, stun). Harmless (DUMMY).',
    raw_overrides=kit_raw('Going to be eaten.', aura_text('Hungry for the oven. Runs to Plaguemaw.'), instant=True,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- ID6 Plaguemaw: Devour, Glutted, Putrid Belch ---------------------------------------------------------------------

devour_look_221615 = _aimed_look(
    SPELL_DEVOUR_LOOK, 'Devour', ID_DEVOUR,
    f'{_D1}: Plaguemaw at the wave add he pulls in (every 5 s from his arrival, one within 30 yd; the Chef on heroic '
    'only). V ID_DEVOUR (SV 10890, Consume 49380). Look only: the Feast heals him 2.5% at the meal (the user\'s '
    '#8 C).',
    icon=_ICON_DEVOUR, school=School.SHADOW,
)

glutted_221616 = spell(
    id=SPELL_GLUTTED, name='Glutted', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, base_points=GLUTTED_PCT,
                    die_sides=0, misc_value=SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded=_FIXED_PCT)],
    spell_icon_id=_ICON_GORGED,
    notes=f'{_D1}: a stack per meal for the fight: +10% damage done a stack; normal caps at 5 (the Feast stops '
          'adding), heroic none and the Chef is 3. Removed on his reset, evade or death.',
    raw_overrides=kit_raw('Damage done increased.', aura_text('Glutted. Hits harder.'), instant=True,
                          CumulativeAura=STACK_LIMIT, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

belch_bar_221617 = _land_bar(
    SPELL_BELCH_BAR, 'Putrid Belch', BELCH_CAST_MS, 'Belches a putrid cloud.',
    f'{_D1}: Plaguemaw\'s 2 s cast every 15 s from 10 s after his arrival, while a 10 yd circle is drawn on him (tag '
    '1069; the tank steps out too). Nature and must land. The registry circle (221618) owns the hit. V ID_BELCH (SV '
    '7335, Noxious Breath\'s stream).', icon=_ICON_PLAGUE_CLOUD, visual=ID_BELCH, school=School.NATURE,
)

belch_221618 = resolve_copy(
    SPELL_BELCH, 'Putrid Belch', School.NATURE, 'Caught in a putrid belch.',
    f'{_D1}: the 10 yd circle on Plaguemaw at the cast\'s end (tag 1069): 30% (heroic 50%) of the reference row, the '
    'tank row on the tank, Weakened and the rider Putrid Stench (221619). Copy of the resolve spell (Nature).',
    icon=_ICON_PLAGUE_CLOUD,
)

putrid_stench_221619 = spell(
    id=SPELL_PUTRID_STENCH, name='Putrid Stench', school=School.NATURE, dispel=_DISPEL_DISEASE, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=STENCH_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_TOTAL_STAT_PERCENTAGE,
                    base_points=-STENCH_STAT_PCT, die_sides=0, misc_value=_STAT_STRENGTH,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_FIXED_PCT),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_TOTAL_STAT_PERCENTAGE,
                    base_points=-STENCH_STAT_PCT, die_sides=0, misc_value=_STAT_AGILITY,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_FIXED_PCT)],
    spell_icon_id=_ICON_PLAGUE_CLOUD,
    notes=f'{_D1}: Putrid Belch\'s rider (the registry casts it with the owner as the original caster): Strength '
          'and Agility -10% for 10 s, no silence (changed from the stock Putrid Stench). A Disease: the dispel list '
          '(a reward).',
    raw_overrides=kit_raw('Strength and Agility reduced.', aura_text('Putrid Stench. Strength and Agility reduced.'),
                          instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

belch_mark_221620 = _mark(
    SPELL_BELCH_MARK, 'Putrid Belch', BELCH_MARK_MS, 'Plaguemaw is about to belch.',
    'Plaguemaw is about to belch. Get away from him.',
    f'{_D1}: on everyone within 10 yd of Plaguemaw as the Belch starts. The descriptor\'s pre-heal entry names this '
    'aura (P8): the bots heal its carrier to 95% first. Harmless (DUMMY).', icon=_ICON_PLAGUE_CLOUD,
    school=School.NATURE,
)

belch_burst_221627 = self_visual(
    SPELL_BELCH_BURST, 'Putrid Belch', ID_BELCH_BURST,
    f'{_D1}: the cloud round Plaguemaw as the Belch lands. V ID_BELCH_BURST (SV 94142, the minted 10 yd cloud; never '
    'SV 118). Visual only.', icon=_ICON_PLAGUE_CLOUD, school=School.NATURE,
)
