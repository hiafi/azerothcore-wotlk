"""
Class Advancement UI H4: the enchants of the Mystic tab (`.agents/plans/classless-ui/h4-census/H4-BUILD-SPEC.md`;
rulings 180B-197A, open decisions 198-207 built as option A) and the classless enchants stage P1
(`.agents/plans/classless-fusions/`). Evoker is declared here, each P1 pilot in its own file under
`lib/mystic_enchants_p1/` (stage W1: `lib/mystic_enchants_w1/`, stage W2: `lib/mystic_enchants_w2/`, stage W3:
`lib/mystic_enchants_w3/`, stage W4: `lib/mystic_enchants_w4/`, stage W5: `lib/mystic_enchants_w5/`, stage W6:
`lib/mystic_enchants_w6/`, stage W7: `lib/mystic_enchants_w7/`, stage W8: `lib/mystic_enchants_w8/`, stage W9:
`lib/mystic_enchants_w9/`, stage W10: `lib/mystic_enchants_w10/`, stage W11: `lib/mystic_enchants_w11/`), and
`ENCHANTS` / `ADDED_SPELLS` below hold them all.
Pure data, the one table every copy comes from:

- `source/world/mystic_enchants.py` and `source/world/mystic_enchants_<pilot>.py` declare the spells;
- `write_mystic_enchants.py` writes the client table `MysticEnchantData.lua` (patch-X) and the pending world SQL: the
  world tables `mystic_enchant`, `mystic_enchant_clause`, `mystic_enchant_clause_aura` and `mystic_enchant_spell` the
  server loads at startup (`MysticEnchants::LoadDefinitions`) and the scrolls' `item_template` rows;
- `source/items.csv` holds the scrolls' Item.dbc / item_dbc rows (checked against SCROLLS by
  `lib/test_mystic_enchants.py`);
- the core names the same ids in `src/server/game/Entities/Player/MysticEnchants.h` and `Enchant<Pilot>.h` (checked by
  the same test).

A clause's `requires` is an AND of groups, a group an OR of requirements (`lib/mystic_enchants_types.py`). The server
computes the usable clause mask from the same rows (190A: each clause works alone when its requirement is met), the
client colors an unusable clause red (197A).
"""

from __future__ import annotations

from lib.mystic_enchants_p1 import arugal, atonement, frozen_chaos, harbinger, ice_lash, pure_shadow
from lib.mystic_enchants_w1 import (
    amp_arcane_missiles, amp_chaos_bolt, amp_frostbolt, amp_haunt, amp_lava_lash, amp_shadow_bolt, amp_smite, amp_wrath,
    burning_darkness, consumed_by_fire, controlled_burn, fingers_of_death, frost_bomb, harbinger_of_flame, hot_hands,
    midnight_flames, snowblind, warden,
)
from lib.mystic_enchants_w2 import (
    amp_holy_fire, amp_ice_lance, amp_pyroblast, astral_bomber, endless_agony, prophet_of_wrath, solar_flare,
    twilight_paragon, verdant_convergence, winter_solstice,
)
from lib.mystic_enchants_w3 import (
    amp_exorcism, amp_lightning_bolt, arcane_thunder_seer, demonic_persistence, echoing_light, elemental_destruction,
    holy_ascension, hydromancer, legacy_of_the_arcanist, righteous_flames,
)
from lib.mystic_enchants_w4 import (
    blood_and_guts, blood_for_the_blood_god, dragon_warrior, fury_frost, fury_of_the_titans, master_of_shadows,
    titanic_mutilate, warriors_edge, wind_rager,
)
from lib.mystic_enchants_w5 import (
    arcane_gunslinger, beast_and_blade, dark_ranger, fire_watch, flashpoint_operative, locust_ranger, mm_ret,
)
from lib.mystic_enchants_w6 import (
    elemental_assassin, knight_of_the_eclipse, lava_sweep, molten_earth, one_with_the_light, ret_enh, spell_shredder,
    stormborn, templar_of_flame, white_walker,
)
from lib.mystic_enchants_w7 import carnage_incarnate, corrupted_bear_form, crimson_champion, stormhammer
from lib.mystic_enchants_w8 import (
    cauterizing_flames, cryotherapist, dark_surgeon, dominant_word_shield, grove_ranger, holy_radiance, vampire_lord,
)
from lib.mystic_enchants_w9 import (
    blooming_growth, disciple_of_the_tides, low_tide, mending_tide, oracle_of_the_eclipse, overflow, seed_of_life,
    tidecaller,
)
from lib.mystic_enchants_w10 import champion_of_justice, forbidden_technique, steward_of_eternity
from lib.mystic_enchants_w11 import curse_of_arugal, hoplite, serpent_form, thermal_void
from lib.mystic_enchants_types import (  # noqa: F401 - re-exported
    CLOTH_CHEST, FOCUS_AURAS, KINDS, KINDS_WITHOUT_VALUE, KIND_CLOTH_CHEST, KIND_ENCHANT, KIND_FOCUS, KIND_OFFHAND,
    KIND_POLEARM, KIND_SHIELD, KIND_SPELL, OFFHAND_WEAPON, POLEARM, SHIELD, SPIRIT_FOCUS, AddedSpell, Clause, Enchant,
    Requirement, all_of, any_of, enchant_on, helper_spell, taught_spell,
)

# Spells (ids.yaml reservation mystic_enchants, 222220-222239; MysticEnchants.h MysticEnchantSpells).
SPELL_EVOKER_AURA = 222220
SPELL_EVOKER_CRIT = 222221
SPELL_EVOKER_HASTE = 222222
SPELL_MYSTIC_SCROLL = 222223

# Items (the same reservation, 70930-70939).
ITEM_SCROLL_EVOKER = 70930

# Enchant ids (the library, the slots and the CMYS protocol; MysticEnchants.h Enchant).
ENCHANT_EVOKER = 1

# The talents Evoker names (first ranks).
MISSILE_BARRAGE = 44404
BRAIN_FREEZE = 44546

# Evoker's numbers (186A, H4 ruling 198B ruled 15%; 185B, 187A; 191: first pass, tuned later in sims). Round visible
# numbers.
EVOKER_PROC_BONUS_PCT = 15
EVOKER_STACK_PCT = 2
EVOKER_STACK_DURATION_S = 15
EVOKER_MAX_STACKS = 5

ICON_MISSILE_BARRAGE = 3261     # SpellIcon.dbc Interface\Icons\Ability_Mage_MissileBarrage
ICON_BRAIN_FREEZE = 2938        # Interface\Icons\Ability_Mage_BrainFreeze
TEXTURE_MISSILE_BARRAGE = 'Interface\\Icons\\Ability_Mage_MissileBarrage'


EVOKER_ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_EVOKER, name='Evoker', item=ITEM_SCROLL_EVOKER, aura=SPELL_EVOKER_AURA,
        icon=TEXTURE_MISSILE_BARRAGE,
        clauses=(
            # 184B, 186A (H4 ruling 198B ruled 15%): multiplies like Proc Chance; each half works for the talent owned.
            Clause(f'Increases the chance to trigger Missile Barrage and Brain Freeze by {EVOKER_PROC_BONUS_PCT}%.',
                   all_of(any_of(MISSILE_BARRAGE, BRAIN_FREEZE))),
            # H4 ruling 199A (Fireball only), 200A (all crit).
            Clause(f'Fireball cast with Brain Freeze grants {EVOKER_STACK_PCT}% critical strike chance for '
                   f'{EVOKER_STACK_DURATION_S} sec, stacking up to {EVOKER_MAX_STACKS} times.', all_of(BRAIN_FREEZE)),
            # 188A: all haste.
            Clause(f'Arcane Missiles cast with Missile Barrage grants {EVOKER_STACK_PCT}% haste for '
                   f'{EVOKER_STACK_DURATION_S} sec, stacking up to {EVOKER_MAX_STACKS} times.',
                   all_of(MISSILE_BARRAGE)),
        ),
    ),
)

# The P1 pilots, in enchant id order.
P1_PILOTS = (pure_shadow, frozen_chaos, arugal, harbinger, ice_lash, atonement)
# Stage W1, in enchant id order: ten caster enchants (11-20), then the eight spell amplifiers (21-28).
W1_ENCHANTS = (
    midnight_flames, hot_hands, warden, snowblind, fingers_of_death, consumed_by_fire, controlled_burn, frost_bomb,
    burning_darkness, harbinger_of_flame,
    amp_shadow_bolt, amp_arcane_missiles, amp_frostbolt, amp_chaos_bolt, amp_haunt, amp_wrath, amp_lava_lash, amp_smite,
)
# Every enchant package (one file each under lib/mystic_enchants_p1/ or lib/mystic_enchants_w1/), in enchant id order.
# Stage W2, in enchant id order: seven caster enchants (29-35), then the three spell amplifiers (36-38).
W2_ENCHANTS = (
    astral_bomber, verdant_convergence, winter_solstice, prophet_of_wrath, twilight_paragon, solar_flare, endless_agony,
    amp_ice_lance, amp_pyroblast, amp_holy_fire,
)
# Stage W3, in enchant id order: eight caster enchants (39-46), then the two spell amplifiers (47-48).
W3_ENCHANTS = (
    arcane_thunder_seer, hydromancer, elemental_destruction, righteous_flames, holy_ascension, echoing_light,
    demonic_persistence, legacy_of_the_arcanist,
    amp_lightning_bolt, amp_exorcism,
)
# Stage W4, in enchant id order: the melee wave's batch 4, seven engines (49-55), then the two epics (56-57).
W4_ENCHANTS = (
    master_of_shadows, blood_and_guts, fury_of_the_titans, warriors_edge, dragon_warrior, wind_rager,
    blood_for_the_blood_god,
    titanic_mutilate, fury_frost,
)
# Stage W5, in enchant id order: the melee wave's batch 5 (hunters and pets), six engines (58-63), then the epic (64).
W5_ENCHANTS = (
    arcane_gunslinger, flashpoint_operative, dark_ranger, locust_ranger, beast_and_blade, fire_watch,
    mm_ret,
)
# Stage W6, in enchant id order: the melee wave's batch 6 (paladin, shaman and hybrids), six engines (65-70), then the
# four epics (71-74).
W6_ENCHANTS = (
    templar_of_flame, elemental_assassin, knight_of_the_eclipse, white_walker, spell_shredder, one_with_the_light,
    lava_sweep, stormborn, molten_earth, ret_enh,
)
# Stage W7, in enchant id order: the tank and healer wave's batch 1, the four tank engines (75-78).
W7_ENCHANTS = (stormhammer, crimson_champion, corrupted_bear_form, carnage_incarnate)
# Stage W8, in enchant id order: the tank and healer wave's batch 2, five healers by damage (79-83), then the two priest
# epics (84-85).
W8_ENCHANTS = (
    cauterizing_flames, cryotherapist, vampire_lord, grove_ranger, dark_surgeon,
    holy_radiance, dominant_word_shield,
)
# Stage W9, in enchant id order: the tank and healer wave's batch 3, four Nature healer engines (86-89), then four epics
# (90-93).
W9_ENCHANTS = (
    oracle_of_the_eclipse, disciple_of_the_tides, seed_of_life, overflow,
    low_tide, blooming_growth, mending_tide, tidecaller,
)
# Stage W10, in enchant id order: the first three of the hard seven, one damage engine and two healer engines (94-96).
W10_ENCHANTS = (forbidden_technique, champion_of_justice, steward_of_eternity)
# Stage W11, in enchant id order: the last four of the hard seven, three damage engines and a tank engine (97-100).
W11_ENCHANTS = (serpent_form, curse_of_arugal, hoplite, thermal_void)
PILOTS = (
    P1_PILOTS + W1_ENCHANTS + W2_ENCHANTS + W3_ENCHANTS + W4_ENCHANTS + W5_ENCHANTS + W6_ENCHANTS + W7_ENCHANTS +
    W8_ENCHANTS + W9_ENCHANTS + W10_ENCHANTS + W11_ENCHANTS
)

ENCHANTS: tuple[Enchant, ...] = EVOKER_ENCHANTS + tuple(e for pilot in PILOTS for e in pilot.ENCHANTS)

# The spells the enchants add (the world table mystic_enchant_spell). Evoker adds none.
ADDED_SPELLS: tuple[AddedSpell, ...] = tuple(s for pilot in PILOTS for s in pilot.ADDED_SPELLS)

# The scrolls (194A, H4 ruling 203A): epic, Bind on Pickup, used up on use, sold to a vendor when the account already
# knows the enchant. The class, subclass, material and display are a stock scroll's (Scroll of Agility IV 10309:
# class 0 / 4, material 7, display 3331); InventoryType 0, so it is used from the bags.
SCROLL_SELL_PRICE = 10000       # 1 gold
SCROLLS: tuple[dict, ...] = tuple(
    {
        'entry': enchant.item,
        'enchant': enchant.id,
        'name': f'Mystic Scroll: {enchant.name}',
        'class': 0,             # Consumable
        'subclass': 4,          # Scroll
        'material': 7,          # the stock scrolls'
        'display': 3331,        # the stock Scroll of Agility IV / Spirit IV look
        'inventory_type': 0,    # INVTYPE_NON_EQUIP
        'sheath': 0,
        'quality': 4,           # Epic
        'bonding': 1,           # Bind on Pickup
        'item_level': 60,
        'spell': SPELL_MYSTIC_SCROLL,
        'sell_price': SCROLL_SELL_PRICE,
        'description': f'Teaches the enchant {enchant.name}.',
    }
    for enchant in ENCHANTS
)
