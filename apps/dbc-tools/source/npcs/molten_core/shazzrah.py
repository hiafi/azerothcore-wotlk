"""
Molten Core build D5: Shazzrah (12264), docs/dungeons/molten-core-shazzrah-rework.md. Spells 225240-225258 of the slice
225240-225319, creatures 302295 and 302296 of 302295-302309 (`._common` SPELL_SLICES). No gameobject: a portal is a
creature with a spell click. The C++ twin is modules/mod-dungeon-bosses src/MoltenCore/ShazzrahLogic.h (ids and
numbers), boss_shazzrah_rework.cpp and PortalPairs.cpp (the portals' script); lib/test_mcore_shazzrah.py pins both
sides. The texts and the spell click are rev_shazzrah_molten_core.sql.

Health is the script's (the raid frame's), and the stock immunity row stays: he takes no interrupt, stun, silence or
root. The heroic template is WP H's.

Creatures:
- 302295 a portal: faction 35 and selectable, so a player clicks it (npc_spellclick_spells, 225256). The script sets
  its color's display and scale.
- 302296 never spawned: the invisible model a held traveler wears (225257 names it).

Spells. Every percent hit is a copy of the registry's resolve spell (Arcane); the script multiplies Inspire's +25% in.

  225240  Arcane Explosion      the 8 s bar
  225241  Arcane Explosion      90%, heroic 100%, to everyone not in transit
  225242  Arcane Torrent        the same, in transit through the pair the stream is in
  225243  Arcane Pulse          the nova on him (look)
  225244  Arcane Pulse          10%
  225245  Arcane Torrent        the stream (look)
  225246  Arcane Orb            the orb on its way in (look)
  225247  Arcane Orb            40% within 10 yd of the way out
  225248  Arcane Orb            met it in transit: its burst spares them
  225249  Gate of Shazzrah      whoever steps in or out (look)
  225250  Gate of Shazzrah      20% within 10 yd of him
  225251  Counterspell          the 2 s bar
  225252  Counterspell          the interrupt and its 6 s lockout
  225253  Shazzrah's Curse      double Arcane damage taken, 30 s, Curse
  225254  Shazzrah's Curse      heroic: 40% within 10 yd of a portal a cursed player left
  225255  Magic Grounding       on him: 25% less magic damage taken, 10 s, Magic
  225256  Enter the Portal      the click
  225257  In Transit            held: rooted, silent, unseen
  225258  In Transit            held: nothing in the room reaches them
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR2_IGNORE_LINE_OF_SIGHT, TARGET_UNIT_TARGET_ENEMY
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR3_ALWAYS_HIT,
    ATTR4_NO_CAST_LOG,
    KIT_CREATURE,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    aura_text,
    boss_binding,
    kit_raw,
    resolve_copy,
    self_visual,
)
from ._visuals import (
    CDI_INVISIBLE_STALKER,
    SHA_CDI_PORTAL_BLUE,
    SHA_SV_BEAM,
    SHA_SV_COUNTERSPELL,
    SHA_SV_CURSE,
    SHA_SV_EXPLOSION,
    SHA_SV_GATE,
    SHA_SV_MAGIC_GROUNDING,
    SHA_SV_ORB_IMPACT,
    SHA_SV_ORB_MISSILE,
)

_D5 = 'Molten Core WP D5, Shazzrah'

# --- ids (ShazzrahLogic.h: the same names; the test pins them) --------------------------------------------------------

SHAZZRAH = 12264
SCRIPT_PORTAL = 'npc_mcore_portal'      # PortalPairs.h kPortalScript

SPELL_EXPLOSION_CAST = 225240
SPELL_EXPLOSION_HIT = 225241
SPELL_TORRENT_HIT = 225242
SPELL_NOVA_LOOK = 225243
SPELL_PULSE_HIT = 225244
SPELL_BEAM = 225245
SPELL_ORB_FLIGHT = 225246
SPELL_ORB_HIT = 225247
SPELL_ORB_MET = 225248
SPELL_GATE_LOOK = 225249
SPELL_LAND_HIT = 225250
SPELL_COUNTER_CAST = 225251
SPELL_COUNTER_LOCK = 225252
SPELL_CURSE = 225253
SPELL_CURSE_BURST = 225254
SPELL_GROUNDING = 225255
SPELL_ENTER = 225256
SPELL_TRANSIT = 225257
SPELL_SHELTER = 225258

NPC_GATE = 302295
NPC_UNSEEN = 302296

# --- numbers (ShazzrahLogic.h Tune; the test pins each pair) ----------------------------------------------------------

CAST_MS = 8000
COUNTER_CAST_MS = 2000
COUNTER_LOCK_MS = 6000
CURSE_MS = 30000
CURSE_TAKEN_PCT = 100
WARD_MS = 10000
WARD_TAKEN_PCT = -25
ORB_MET_MS = 3500                   # past the burst of the orb they met (3 s at most)
ORB_SPEED = 24.0
TRANSIT_MS = 12000                  # a safety net: the script takes both off when they come out
CLICK_RANGE_YD = 10.0               # past the script's own 8 yd, so the script is what refuses a click

# --- engine values (SharedDefines.h, SpellAuraDefines.h) --------------------------------------------------------------

_DISPEL_MAGIC = 1
_DISPEL_CURSE = 2
_SCHOOL_MASK_ALL = 127
_SCHOOL_MASK_MAGIC = 126
_SCHOOL_MASK_ARCANE = 64
_AURA_MOD_PACIFY_SILENCE = 60       # neither attacks nor casts (not in the DSL's AuraType)
_ATTR1_IS_CHANNELED = 0x00000004
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # another map drops it; a portal's step of 50 yd does not
_DEFENSE_NONE = 0                   # its cast time ignores cast speed
_FACTION_FRIENDLY = 35
_TYPE_NOT_SPECIFIED = 10
_FLAGS_EXTRA_NO_XP = 0x40
_FLAGS_EXTRA_NO_ASSIST = 0x02000000 | 0x04000000    # neither calls for help nor answers a call

# Stock icons (client Spell.dbc).
_ICON_EXPLOSION = 122               # Arcane Explosion 19712
_ICON_CURSE = 207                   # Shazzrah's Curse 19713
_ICON_GROUNDING = 305               # Magic Grounding 19714
_ICON_COUNTERSPELL = 17             # Counterspell 19715
_ICON_GATE = 1480                   # Gate of Shazzrah 23139
_ICON_TORRENT = 225                 # Arcane Missiles 7269
_ICON_ORB = 3376                    # Arcane Barrage 44425

_FIXED_PCT = f'{_D5}: a flat percent the design fixes, not a damage or healing value'


# --- the creatures ----------------------------------------------------------------------------------------------------

shazzrah_12264 = creature_template_columns(SHAZZRAH, **boss_binding(SHAZZRAH))

gate_302295 = creature_template(
    NPC_GATE, 'Arcane Portal',
    **{**KIT_CREATURE, 'faction': _FACTION_FRIENDLY, 'type': _TYPE_NOT_SPECIFIED, 'unit_flags': 0, 'minlevel': 60,
       'maxlevel': 60, 'rank': 0, 'unit_class': 1, 'HealthModifier': 1.0, 'DamageModifier': 0.0, 'lootid': 0,
       'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0, 'maxgold': 0, 'detection_range': 0.0, 'RegenHealth': 0,
       'flags_extra': _FLAGS_EXTRA_NO_XP | _FLAGS_EXTRA_NO_ASSIST, 'ScriptName': SCRIPT_PORTAL},
)
creature_model(NPC_GATE, display_id=SHA_CDI_PORTAL_BLUE)

unseen_302296 = creature_template(
    NPC_UNSEEN, 'In Transit',
    **{**KIT_HELPER, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1, 'ScriptName': ''},
)
creature_model(NPC_UNSEEN, display_id=CDI_INVISIBLE_STALKER)


# --- builders ---------------------------------------------------------------------------------------------------------

def _bar(spell_id: int, name: str, cast_ms: int, desc: str, notes: str, *, icon: int, visual: int = 0):
    """His cast bars: a DUMMY on himself, not interruptible; the script lands the hit at its end. DefenseType none, so
    nothing shortens a warning."""
    raw = kit_raw(desc, InterruptFlags=0, PreventionType=0, DefenseType=_DEFENSE_NONE,
                  AttributesEx4=ATTR4_NO_CAST_LOG)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=School.ARCANE, cast_time_ms=cast_ms, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _aura(aura: AuraType | int, amount: int = 0, *, misc: int = 0, target: int = TARGET_UNIT_CASTER) -> Effect:
    return Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=amount, die_sides=0, misc_value=misc,
                  implicit_target_a=target, potency_excluded=_FIXED_PCT)


def _worn(spell_id: int, name: str, duration_ms: int, effects: list, text: str, notes: str, *, icon: int,
          attributes: int, dispel: int = 0, range_yards: float = 100.0, **raw):
    """An instant aura: on whoever the script names, or (RANGE_SELF) on the caster."""
    return spell(
        id=spell_id, name=name, school=School.ARCANE, dispel=dispel, mechanic=0, attributes=attributes, cast_time_ms=0,
        cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=range_yards,
        duration_ms=duration_ms, effects=effects, spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(text, aura_text(text), instant=True, InterruptFlags=0, PreventionType=0,
                              AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                              AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG, **raw),
    )


# --- N2 the long cast, N3 the stream ----------------------------------------------------------------------------------

explosion_cast_225240 = _bar(
    SPELL_EXPLOSION_CAST, 'Arcane Explosion', CAST_MS, 'The room fills with arcane power.',
    f'{_D5}, N2: the 8 s bar on the beat (every 30 s from 0:20); the hit is 225241.', icon=_ICON_EXPLOSION,
    visual=SHA_SV_EXPLOSION,
)

explosion_hit_225241 = resolve_copy(
    SPELL_EXPLOSION_HIT, 'Arcane Explosion', School.ARCANE, 'Arcane power fills the room.',
    f'{_D5}, N2: 90% (heroic 100%) of the reference row to every player who is not in transit when the cast ends; not '
    'Weakened. A copy of the resolve spell (Arcane).', icon=_ICON_EXPLOSION,
)

torrent_hit_225242 = resolve_copy(
    SPELL_TORRENT_HIT, 'Arcane Torrent', School.ARCANE, 'The stream runs through the portal.',
    f'{_D5}, N3: the long cast\'s percent to whoever is in transit through the pair the stream is in, on the way in '
    'or (H1) as it swings; not Weakened. A copy of the resolve spell (Arcane).', icon=_ICON_TORRENT,
)

beam_225245 = spell(
    id=SPELL_BEAM, name='Arcane Torrent', school=School.ARCANE, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=200.0,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_TORRENT,
    notes=f'{_D5}, N3: the stream, a channel (Arcane Beam\'s SV 9204) the kit\'s stalker at his spot holds on a portal '
          'until the cast ends or the stream swings: he is casting and cannot channel. Look only.',
    raw_overrides=kit_raw(instant=True, InterruptFlags=0, ChannelInterruptFlags=0, PreventionType=0,
                          SpellVisualID_1=SHA_SV_BEAM, AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- N6 the pulse -----------------------------------------------------------------------------------------------------

nova_look_225243 = self_visual(
    SPELL_NOVA_LOOK, 'Arcane Pulse', SHA_SV_EXPLOSION,
    f'{_D5}, N6 and N5: the nova on him, with each pulse and as his landing bursts. Look only.', icon=_ICON_EXPLOSION,
    school=School.ARCANE,
)

pulse_hit_225244 = resolve_copy(
    SPELL_PULSE_HIT, 'Arcane Pulse', School.ARCANE, 'Arcane power rolls through the room.',
    f'{_D5}, N6: 10% of the reference row to every player every 5 s, not in transit; never Weakened. A copy of the '
    'resolve spell (Arcane).', icon=_ICON_EXPLOSION,
)

# --- N4 the orb -------------------------------------------------------------------------------------------------------

orb_flight_225246 = spell(
    id=SPELL_ORB_FLIGHT, name='Arcane Orb', school=School.ARCANE, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=200.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_ORB,
    notes=f'{_D5}, N4: the orb from him into a portal (SV 269) at 24 yd a second. A DUMMY with no handler: look only.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=SHA_SV_ORB_MISSILE, Speed=ORB_SPEED,
                          AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

orb_hit_225247 = resolve_copy(
    SPELL_ORB_HIT, 'Arcane Orb', School.ARCANE, 'The orb bursts out of the portal.',
    f'{_D5}, N4: 40% of the reference row within 10 yd of the partner, 3 s after the throw, tanks too, Weakened; and '
    'to whoever is in transit with it. A copy of the resolve spell (Arcane).', icon=_ICON_ORB, visual=SHA_SV_ORB_IMPACT,
)

orb_met_225248 = _worn(
    SPELL_ORB_MET, 'Arcane Orb', ORB_MET_MS, [_aura(AuraType.DUMMY, target=TARGET_UNIT_TARGET_ANY)],
    'You met the orb inside the portal.',
    f'{_D5}, N4: on a player who met the orb in transit, so its burst does not hit them a second time. A marker the '
    'script reads.', icon=_ICON_ORB, attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES,
    AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP,
)

# --- N5 the step ------------------------------------------------------------------------------------------------------

gate_look_225249 = self_visual(
    SPELL_GATE_LOOK, 'Gate of Shazzrah', SHA_SV_GATE,
    f'{_D5}, N1 and N5: he, or a player, steps into or out of a portal (SV 681). Look only.', icon=_ICON_GATE,
    school=School.ARCANE,
)

land_hit_225250 = resolve_copy(
    SPELL_LAND_HIT, 'Gate of Shazzrah', School.ARCANE, 'He bursts out of the portal.',
    f'{_D5}, N5: 20% of the reference row within 10 yd of where he came out, 2 s after; whoever he is on takes it too '
    'when near. Not Weakened. A copy of the resolve spell (Arcane).', icon=_ICON_GATE,
)

# --- N7 Counterspell --------------------------------------------------------------------------------------------------

counter_cast_225251 = _bar(
    SPELL_COUNTER_CAST, 'Counterspell', COUNTER_CAST_MS, 'Prepares to counter every spell.',
    f'{_D5}, N7: the 2 s bar; at its end the script casts 225252 on every player still casting.',
    icon=_ICON_COUNTERSPELL,
)

counter_lock_225252 = spell(
    id=SPELL_COUNTER_LOCK, name='Counterspell', school=School.ARCANE, dispel=0, mechanic=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=200.0,
    duration_ms=COUNTER_LOCK_MS,
    effects=[Effect(type=EffectType.INTERRUPT_CAST, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_COUNTERSPELL,
    notes=f'{_D5}, N7: the interrupt on a player caught casting and a 6 s lockout of that school '
          '(Spell::EffectInterruptCast). A cast the effect cannot take (no silence prevention) is stopped by the '
          'script with no lockout.',
    raw_overrides=kit_raw('Counters the target\'s spell.', instant=True, SpellVisualID_1=SHA_SV_COUNTERSPELL,
                          AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=ATTR3_ALWAYS_HIT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- N8 the curse, H2 its burst ---------------------------------------------------------------------------------------

curse_225253 = _worn(
    SPELL_CURSE, 'Shazzrah\'s Curse', CURSE_MS,
    [_aura(AuraType.MOD_DAMAGE_PERCENT_TAKEN, CURSE_TAKEN_PCT, misc=_SCHOOL_MASK_ARCANE,
           target=TARGET_UNIT_TARGET_ANY)],
    'Arcane damage taken doubled.',
    f'{_D5}, N8: double Arcane damage taken for 30 s, on 1 per 5 players at 0:12 of the loop; every hit of his is '
    'Arcane. Curse: the decurse of the fight. On heroic it bursts at the portal its carrier comes out of (225254). The '
    'stock look (SV 969); the stock 19713 takes every magic school.',
    icon=_ICON_CURSE, attributes=ATTR0_AURA_IS_DEBUFF, dispel=_DISPEL_CURSE, range_yards=200.0,
    SpellVisualID_1=SHA_SV_CURSE, AttributesEx3=ATTR3_ALWAYS_HIT, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP,
)

curse_burst_225254 = resolve_copy(
    SPELL_CURSE_BURST, 'Shazzrah\'s Curse', School.ARCANE, 'The curse bursts out of the portal.',
    f'{_D5}, H2, heroic: 40% of the reference row within 10 yd of a portal a cursed player came out of, once a wave; '
    'the cursed are spared. A copy of the resolve spell (Arcane).', icon=_ICON_CURSE,
)

# --- N9 Magic Grounding -----------------------------------------------------------------------------------------------

grounding_225255 = _worn(
    SPELL_GROUNDING, 'Magic Grounding', WARD_MS,
    [_aura(AuraType.MOD_DAMAGE_PERCENT_TAKEN, WARD_TAKEN_PCT, misc=_SCHOOL_MASK_MAGIC)],
    'Magic damage taken reduced.',
    f'{_D5}, N9: 25% less magic damage taken for 10 s, every 20 s (s7 row k; the stock 19714 takes 50%). Magic, on '
    'him: a Purge, a Dispel Magic or a Spellsteal takes it off. The stock look (SV 970).',
    icon=_ICON_GROUNDING, attributes=0, dispel=_DISPEL_MAGIC, range_yards=RANGE_SELF,
    SpellVisualID_1=SHA_SV_MAGIC_GROUNDING,
)

# --- N1 the portals ---------------------------------------------------------------------------------------------------

enter_225256 = spell(
    id=SPELL_ENTER, name='Enter the Portal', school=School.ARCANE, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=CLICK_RANGE_YD,
    duration_ms=0, effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_GATE,
    notes=f'{_D5}, N1: what a click on a portal casts (npc_spellclick_spells 302295, cast_flags 1, user_type 0). It '
          'does nothing: the row is there for the client\'s click cursor, and the portal\'s script (PortalPairs) takes '
          'the player through. No global cooldown, and no silence stops it.',
    raw_overrides=kit_raw('Step into the portal.', instant=True, InterruptFlags=0, PreventionType=0,
                          DefenseType=_DEFENSE_NONE, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

transit_225257 = _worn(
    SPELL_TRANSIT, 'In Transit', TRANSIT_MS,
    [_aura(AuraType.MOD_ROOT), _aura(_AURA_MOD_PACIFY_SILENCE), _aura(AuraType.TRANSFORM, misc=NPC_UNSEEN)],
    'Inside the portals. Cannot move or act.',
    f'{_D5}, N1: on a player held in transit: rooted at the portal they went into, silent, and the model of 302296, '
    'which nobody sees. Not an invisibility, which would drop them off his threat table. The script takes it off when '
    'they come out; its own 12 s is past any hold.',
    icon=_ICON_GATE, attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, range_yards=RANGE_SELF,
    AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP,
)

shelter_225258 = _worn(
    SPELL_SHELTER, 'In Transit', TRANSIT_MS,
    [_aura(AuraType.MOD_DAMAGE_PERCENT_TAKEN, -100, misc=_SCHOOL_MASK_ALL)],
    'Nothing in the room reaches you.',
    f'{_D5}, N1: beside 225257, off for a moment when the stream or an orb is in there with them. Not an immunity, '
    'so their threat stays.',
    icon=_ICON_GATE, attributes=ATTR0_NO_IMMUNITIES, range_yards=RANGE_SELF,
    AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP,
)
