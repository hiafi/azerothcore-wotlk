"""
Sunken Temple build D7H, The Wardens Return: Atal'alarion's hard mode (heroic only, human only)
(.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md s3.5 D7H, s3.6; build spec
docs/dungeons/sunken-temple-rework.md S:1650-1702). WP-D7H owns this file: its spells sit in kSpellsAtalHardMode
224370-224449, its creatures in 302195-302209 (modules/mod-dungeon-bosses src/SunkenTemple/SunkenTempleRework.h;
WardensReturnLogic.h names the same ids; lib/test_sunk_atalalarion_hard_mode.py pins both lists; the texts are the core
SQL rev rev_atalalarion_hard_mode_sunken_temple.sql).

The trigger: the sixth statue lit in order on heroic (the instance's go_sunk_atalai_statue path; bots refused); the
instance keeps the flag (DATA_ATAL_HM_ARMED 104, saved), decides the pull and writes the kill slot 16. The engine side
is the package (atalalarion_hard_mode.cpp on D7's AtalalarionFight.h hooks) and the instance.

The pit Defenders: one a chain, landing on their statues' seals in the Altar's order. The statue Defenders' looks and
classes at level 49, elite of their faction, no XP, no loot, both assist flags; immunity 1982 (-93 plus STUN, the
kick table's Defender row). The script sets their exact health (WardensReturnLogic.h Tune::kPitDefenderHealth, flex
scaled); the HealthModifier lands on 40,000 at level 49 too. Their kit is D8's (D8's spells, adds and add AI): this
file mints no add. No heroic template until WP-H lists them in `extra=` (they come on the heroic map only).

- 302195 Gasher (pit): warrior 2,138 x 18.710; Rending Strikes. CDI 6698.
- 302196 Zul'Lor (pit): warrior 2,138 x 18.710; Frailty, Cleave. CDI 6701.
- 302197 Zolo (pit): paladin 1,710 x 23.392; Forked Lightning, Skeleton Totem. CDI 6699.
- 302198 Loro (pit): warrior 2,138 x 18.710; Shield Wall, Shield Slam. CDI 6700.
- 302199 Hukku (pit): mage 1,497 x 26.721; Shadow Bolt Volley, his Guardians, Shadow Bolt. CDI 6702.
- 302200 Mijan (pit): paladin 1,710 x 23.392; Healing Ward, Healing Wave, Renew. CDI 6707.

Spells: the feathers. Atal'alarion puts one on himself for each power he takes (AddAura); number-free text; the look
is V's SV_MARKERS (a feather over the head each, the playtest judges the color).

  224370  Gasher's Feather    Rending Strikes taken (SV 94218)
  224371  Zul'Lor's Feather   Frailty taken (SV 94219)
  224372  Zolo's Feather      Forked Lightning taken (SV 94220)
  224373  Loro's Feather      Shield Wall taken (SV 94221)
  224374  Hukku's Feather     Shadow Bolt Volley taken (SV 94222)
  224375  Mijan's Feather     Healing Ward taken (SV 94223)
  224376-224449 spare. Creatures 302201-302209 spare.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR1_NO_THREAT
from lib.dsl.registry import creature_model, creature_template, spell

from ._common import (
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    FLAGS_EXTRA_DONT_CALL_ASSISTANCE,
    FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    FLAGS_EXTRA_NO_XP,
    IMMUNITY_DEFENDER,
    TARGET_UNIT_CASTER,
    TEXT_TYPE_BOSS_EMOTE,
    TYPE_UNDEAD,
    _line,
    aura_text,
    heroic_entry,
    kit_creature,
    kit_raw,
    yell,
)
from ._visuals import AT_DEFENDER_CDI, AT_MARKERS

_D7H = 'Sunken Temple build WP-D7H (The Wardens Return, Atal\'alarion\'s hard mode)'

PIT_GASHER = 302195
PIT_ZULLOR = 302196
PIT_ZOLO = 302197
PIT_LORO = 302198
PIT_HUKKU = 302199
PIT_MIJAN = 302200
PIT_SCRIPT = 'npc_sunk_pit_defender_rework'     # WardensReturnLogic.h kPitScriptName

SPELL_FEATHER_GASHER = 224370
SPELL_FEATHER_ZULLOR = 224371
SPELL_FEATHER_ZOLO = 224372
SPELL_FEATHER_LORO = 224373
SPELL_FEATHER_HUKKU = 224374
SPELL_FEATHER_MIJAN = 224375
SPELLS_USED = 6

# --- constants (WardensReturnLogic.h; lib/test_sunk_atalalarion_hard_mode.py pins each against the header) ----------

LEVEL = 49
FACTION_DEFENDER = 37               # the stock Defenders' faction (SELECT 2026-12-19)
DAMAGE_MODIFIER = 2.4               # the stock Defenders' DamageModifier (SELECT 2026-12-19, all six)
UNIT_CLASS_WARRIOR = 1
UNIT_CLASS_PALADIN = 2
UNIT_CLASS_MAGE = 8
# Tune::kPitDefenderHealth 40,000 over creature_classlevelstats basehp0 at level 49 (SunkenTempleRework.h).
HEALTH_MODIFIER = {
    UNIT_CLASS_WARRIOR: 18.710,     # x 2,138 = 40,002 (Tune::kPitModifierWarrior)
    UNIT_CLASS_PALADIN: 23.392,     # x 1,710 = 40,000 (Tune::kPitModifierPaladin)
    UNIT_CLASS_MAGE: 26.721,        # x 1,497 = 40,001 (Tune::kPitModifierMage)
}

# Stock icons (the D8 file's picks for the same powers).
_ICON_REND = 245                    # Ability_Gouge (Rend)
_ICON_FRAILTY = 692                 # Spell_Shadow_CurseOfTounges
_ICON_LIGHTNING = 165               # Spell_Nature_ChainLightning
_ICON_SHIELD_WALL = 281             # Ability_Warrior_ShieldWall
_ICON_SHADOW_BOLT = 213             # Spell_Shadow_ShadowBolt
_ICON_HEALING_WAVE = 13             # Healing Wave 547's

_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # SpellDefines.h AURA_INTERRUPT_FLAG_CHANGE_MAP: leaving the map
_PIT_FLAGS_EXTRA = FLAGS_EXTRA_NO_XP | FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS

TEXTS = [
    yell(10, 'My jailers. Come down and die with them.'),
    _line(11, '%s takes the fallen Defender\'s power!', TEXT_TYPE_BOSS_EMOTE),
    yell(12, 'Break them faster!'),
    yell(13, 'Six jailers, six chains, all spent.'),
]
TEXT_COMMENT = 'Atal\'alarion (Sunken Temple build D7H)'


def _heroic_column(entry: int) -> dict:
    """`difficulty_entry_1` once WP-H has predicted or minted the unit's heroic entry; until then none (the pit
    Defenders come on the heroic map only and the script sets their health)."""
    try:
        return {'difficulty_entry_1': heroic_entry(entry)}
    except KeyError:
        return {}


def _pit(entry: int, unit_class: int) -> dict:
    """A pit Defender: level 49 elite (rank 1) of the Defenders' faction on the pit script, no XP, no loot, both
    assist flags, immunity 1982 (the kick table's Defender row: -93 plus STUN)."""
    return {**kit_creature(faction=FACTION_DEFENDER, type=TYPE_UNDEAD), 'minlevel': LEVEL, 'maxlevel': LEVEL,
            'unit_class': unit_class, 'rank': 1, 'unit_flags': 0, 'HealthModifier': HEALTH_MODIFIER[unit_class],
            'DamageModifier': DAMAGE_MODIFIER, 'CreatureImmunitiesId': IMMUNITY_DEFENDER, 'detection_range': 0.0,
            'lootid': 0, 'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0, 'maxgold': 0,
            'flags_extra': _PIT_FLAGS_EXTRA, 'ScriptName': PIT_SCRIPT, **_heroic_column(entry)}


# --- the pit Defenders (the chain order). _visuals.AT_DEFENDER_CDI lists the stock looks by display id: Gasher 6698,
# Zolo 6699, Loro 6700, Zul'Lor 6701, Hukku 6702, Mijan 6707 (their stock rows, SELECT 2026-12-19) ---------------------

_CDI_GASHER, _CDI_ZOLO, _CDI_LORO, _CDI_ZULLOR, _CDI_HUKKU, _CDI_MIJAN = AT_DEFENDER_CDI

pit_gasher_302195 = creature_template(PIT_GASHER, 'Gasher', **_pit(PIT_GASHER, UNIT_CLASS_WARRIOR))
creature_model(PIT_GASHER, display_id=_CDI_GASHER)

pit_zullor_302196 = creature_template(PIT_ZULLOR, 'Zul\'Lor', **_pit(PIT_ZULLOR, UNIT_CLASS_WARRIOR))
creature_model(PIT_ZULLOR, display_id=_CDI_ZULLOR)

pit_zolo_302197 = creature_template(PIT_ZOLO, 'Zolo', **_pit(PIT_ZOLO, UNIT_CLASS_PALADIN))
creature_model(PIT_ZOLO, display_id=_CDI_ZOLO)

pit_loro_302198 = creature_template(PIT_LORO, 'Loro', **_pit(PIT_LORO, UNIT_CLASS_WARRIOR))
creature_model(PIT_LORO, display_id=_CDI_LORO)

pit_hukku_302199 = creature_template(PIT_HUKKU, 'Hukku', **_pit(PIT_HUKKU, UNIT_CLASS_MAGE))
creature_model(PIT_HUKKU, display_id=_CDI_HUKKU)

pit_mijan_302200 = creature_template(PIT_MIJAN, 'Mijan', **_pit(PIT_MIJAN, UNIT_CLASS_PALADIN))
creature_model(PIT_MIJAN, display_id=_CDI_MIJAN)


# --- the feathers -----------------------------------------------------------------------------------------------------

def _feather(spell_id: int, name: str, power: str, index: int, icon: int, aura_desc: str):
    """A taken power's label on him (AddAura): lands through his immunity row (NO_IMMUNITIES), no threat, until the
    fight ends (the script takes it off; CHANGE_MAP). The aura text is number-free (rule 99); the look is the power's
    feather (AT_MARKERS[index])."""
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon,
        notes=f'{_D7H}: the hard mode\'s label for the {power} he took from a fallen pit Defender (one feather a '
              'power, six at most). The script (atalalarion_hard_mode.cpp) adds it at the take and removes every '
              'feather when the fight ends; the power itself is KT-ST\'s DefenderPowers on him. V AT_MARKERS: a '
              'feather over his head (SV_MARKERS, the playtest judges the look).',
        raw_overrides=kit_raw(f'{power} taken from a fallen Defender.', aura_text(aura_desc), instant=True,
                              AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                              AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP, SpellVisualID_1=AT_MARKERS[index]),
    )


feather_gasher_224370 = _feather(SPELL_FEATHER_GASHER, 'Gasher\'s Feather', 'Rending Strikes', 0, _ICON_REND,
                                 'His strikes leave a bleed on his target. A chain clears it.')
feather_zullor_224371 = _feather(SPELL_FEATHER_ZULLOR, 'Zul\'Lor\'s Feather', 'Frailty', 1, _ICON_FRAILTY,
                                 'Casts Frailty on everyone nearby.')
feather_zolo_224372 = _feather(SPELL_FEATHER_ZOLO, 'Zolo\'s Feather', 'Forked Lightning', 2, _ICON_LIGHTNING,
                               'Casts Forked Lightning, which forks between players standing close.')
feather_loro_224373 = _feather(SPELL_FEATHER_LORO, 'Loro\'s Feather', 'Shield Wall', 3, _ICON_SHIELD_WALL,
                               'Takes less damage from the front.')
feather_hukku_224374 = _feather(SPELL_FEATHER_HUKKU, 'Hukku\'s Feather', 'Shadow Bolt Volley', 4, _ICON_SHADOW_BOLT,
                                'Casts Shadow Bolt Volley on everyone.')
feather_mijan_224375 = _feather(SPELL_FEATHER_MIJAN, 'Mijan\'s Feather', 'Healing Ward', 5, _ICON_HEALING_WAVE,
                                'Raises Healing Wards that heal him.')
