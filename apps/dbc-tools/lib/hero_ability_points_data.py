"""
Class Advancement UI H3: the Classless Hero's ability economy (`.agents/plans/classless-ui/classless-ui.H3-DESIGN.md`,
rulings 120-138; the classification is `classless-ui.H3-CLASSIFICATION.md`, revision 3). Pure data, hand-maintained;
`lib/hero_abilities.py` reads it and `write_class_advancement.py` writes it into the world table `hero_ability`
(columns `category`, `cost`, `package`) and the client's `ClassAdvancementData.lua`.

- `CATEGORIES[class id]`: the category of every Hero ability of the class (one per `hero_ability` row, 123A), package
  members included. A new, renamed or removed ability stops the writer until this table follows it.
- `PACKAGES`: the purchases that grant a group (one purchase, one cost; unlearning it removes the group). The id is the
  `hero_ability.package` value and the client's `CLASS_ADVANCEMENT_PACKAGES` key: never renumber, append new ones.
  Every member is also listed in its class's `CATEGORIES` with the package's category.
- Cost: points of one purchase. 2 by default (ability points; flavor points for Flavor, 122B), the package's cost for
  a member, `COST_EXCEPTIONS` for a single ability, 0 for Free (121A: outside the economy; after 145A only Runic Focus,
  granted automatically while the Hero knows a Death Knight ability, 149A).
- `REPLACED_BY`: abilities a talent ability takes away while it is held (147A, Legion's Call).

Comments name the spell and, where a ruling placed it, the ruling number. Caps and the point formula (10 + level, 128)
are server values, not data.
"""

from __future__ import annotations

from typing import NamedTuple

# hero_ability.category values (the server and the client read these numbers)
CORE = 0
BUFF = 1
UTILITY = 2
COOLDOWN = 3
DEFENSIVE = 4
MOBILITY = 5
FLAVOR = 6
FREE = 7
CATEGORY_NAMES = ("Core", "Buff", "Utility", "Cooldown", "Defensive", "Mobility", "Flavor", "Free")

DEFAULT_COST = 2

# ChrClasses ids
WARRIOR, PALADIN, HUNTER, ROGUE, PRIEST, DEATH_KNIGHT, SHAMAN, MAGE, WARLOCK, DRUID = 1, 2, 3, 4, 5, 6, 7, 8, 9, 11


class Package(NamedTuple):
    id: int
    class_id: int
    name: str
    category: int
    cost: int
    members: tuple[int, ...]


# Single abilities that do not cost DEFAULT_COST (Free abilities cost 0 without a listing here).
COST_EXCEPTIONS = {
    5500: 1,  # Sense Demons: Flavor at 1 flavor point (138)
    5502: 1,  # Sense Undead (145A)
    2836: 1,  # Detect Traps (145A)
    1860: 1,  # Safe Fall (145A)
    20719: 1,  # Feline Grace (145A)
    5225: 1,  # Track Humanoids (145A)
}

CATEGORIES: dict[int, dict[int, int]] = {
    WARRIOR: {
        2457: CORE,             # Battle Stance
        18499: CORE,            # Berserker Rage
        2458: CORE,             # Berserker Stance
        2687: CORE,             # Bloodrage
        23881: CORE,            # Bloodthirst
        845: CORE,              # Cleave
        204490: CORE,           # Colossus Smash
        71: CORE,               # Defensive Stance (129)
        20243: CORE,            # Devastate
        5308: CORE,             # Execute
        78: CORE,               # Heroic Strike
        57755: CORE,            # Heroic Throw
        12294: CORE,            # Mortal Strike
        7384: CORE,             # Overpower
        204630: CORE,           # Rampage
        772: CORE,              # Rend
        6572: CORE,             # Revenge
        23922: CORE,            # Shield Slam
        46968: CORE,            # Shockwave
        1464: CORE,             # Slam
        12678: CORE,            # Stance Mastery (145A, Warrior Stances)
        7386: CORE,             # Sunder Armor
        204493: CORE,           # Sweeping Strikes
        355: CORE,              # Taunt (129)
        6343: CORE,             # Thunder Clap
        34428: CORE,            # Victory Rush
        1680: CORE,             # Whirlwind
        6673: BUFF,             # Battle Shout
        469: BUFF,              # Commanding Shout
        1160: BUFF,             # Demoralizing Shout (132B)
        204405: BUFF,           # Skull Banner
        1161: UTILITY,          # Challenging Shout (136A)
        12809: UTILITY,         # Concussion Blow
        676: UTILITY,           # Disarm
        1715: UTILITY,          # Hamstring
        5246: UTILITY,          # Intimidating Shout
        12323: UTILITY,         # Piercing Howl
        6552: UTILITY,          # Pummel
        64382: UTILITY,         # Shattering Throw
        72: UTILITY,            # Shield Bash
        50720: UTILITY,         # Vigilance
        204492: COOLDOWN,       # Avatar
        46924: COOLDOWN,        # Bladestorm
        12292: COOLDOWN,        # Death Wish
        1719: COOLDOWN,         # Recklessness
        55694: DEFENSIVE,       # Enraged Regeneration
        12975: DEFENSIVE,       # Last Stand
        2565: DEFENSIVE,        # Shield Block
        871: DEFENSIVE,         # Shield Wall
        23920: DEFENSIVE,       # Spell Reflection
        100: MOBILITY,          # Charge
        204400: MOBILITY,       # Heroic Leap
        3411: MOBILITY,         # Intervene
    },
    PALADIN: {
        31935: CORE,            # Avenger's Shield
        53563: CORE,            # Beacon of Light
        201400: CORE,           # Blade of Justice
        26573: CORE,            # Consecration
        35395: CORE,            # Crusader Strike
        201061: CORE,           # Deliverance
        53385: CORE,            # Divine Storm
        201410: CORE,           # Execution Sentence
        879: CORE,              # Exorcism
        19750: CORE,            # Flash of Light
        53595: CORE,            # Hammer of the Righteous
        24275: CORE,            # Hammer of Wrath
        62124: CORE,            # Hand of Reckoning (129)
        635: CORE,              # Holy Light
        20925: CORE,            # Holy Shield
        20473: CORE,            # Holy Shock
        2812: CORE,             # Holy Wrath
        201060: CORE,           # Judgement
        201200: CORE,           # Light's Hammer
        31789: CORE,            # Righteous Defense (129)
        25780: CORE,            # Righteous Fury (129)
        53601: CORE,            # Sacred Shield
        20375: CORE,            # Seal of Command (131C)
        20164: CORE,            # Seal of Justice (131C)
        20165: CORE,            # Seal of Light (131C)
        21084: CORE,            # Seal of Righteousness (131C)
        31801: CORE,            # Seal of Vengeance (131C)
        20166: CORE,            # Seal of Wisdom (131C)
        53600: CORE,            # Shield of Righteousness
        201413: CORE,           # Wake of Ashes
        20217: BUFF,            # Blessing of Kings
        19740: BUFF,            # Blessing of Might
        20911: BUFF,            # Blessing of Sanctuary
        19742: BUFF,            # Blessing of Wisdom
        19746: BUFF,            # Concentration Aura (137A)
        32223: BUFF,            # Crusader Aura (137A)
        465: BUFF,              # Devotion Aura (137A)
        25898: BUFF,            # Greater Blessing of Kings
        25782: BUFF,            # Greater Blessing of Might
        25899: BUFF,            # Greater Blessing of Sanctuary
        25894: BUFF,            # Greater Blessing of Wisdom
        19876: BUFF,            # Resistance Aura (137A)
        7294: BUFF,             # Retribution Aura (137A)
        4987: UTILITY,          # Cleanse
        19752: UTILITY,         # Divine Intervention
        853: UTILITY,           # Hammer of Justice
        1044: UTILITY,          # Hand of Freedom
        1022: UTILITY,          # Hand of Protection
        6940: UTILITY,          # Hand of Sacrifice
        1038: UTILITY,          # Hand of Salvation
        1152: UTILITY,          # Purify
        201473: UTILITY,        # Rebuke
        7328: UTILITY,          # Redemption
        20066: UTILITY,         # Repentance
        10326: UTILITY,         # Turn Evil
        31884: COOLDOWN,        # Avenging Wrath
        31842: COOLDOWN,        # Divine Illumination
        54428: COOLDOWN,        # Divine Plea
        64205: COOLDOWN,        # Divine Sacrifice
        201203: COOLDOWN,       # Divine Toll
        633: COOLDOWN,          # Lay on Hands
        498: DEFENSIVE,         # Divine Protection
        642: DEFENSIVE,         # Divine Shield
        201356: DEFENSIVE,      # Guardian of Ancient Kings
        5502: FLAVOR,           # Sense Undead (145A)
    },
    HUNTER: {
        19434: CORE,            # Aimed Shot
        3044: CORE,             # Arcane Shot
        13161: CORE,            # Aspect of the Beast (137A)
        61846: CORE,            # Aspect of the Dragonhawk (137A)
        13165: CORE,            # Aspect of the Hawk (137A)
        13163: CORE,            # Aspect of the Monkey (137A)
        34074: CORE,            # Aspect of the Viper (137A)
        75: CORE,               # Auto Shot (130B)
        883: CORE,              # Call Pet
        62757: CORE,            # Call Stabled Pet
        53209: CORE,            # Chimera Shot
        202051: CORE,           # Cluster Bombs
        201800: CORE,           # Command I
        201801: CORE,           # Command II
        2641: CORE,             # Dismiss Pet
        53301: CORE,            # Explosive Shot
        13813: CORE,            # Explosive Trap
        201922: CORE,           # Falcon's Mark
        6991: CORE,             # Feed Pet
        201600: CORE,           # Glaive Toss
        13795: CORE,            # Immolation Trap
        34026: CORE,            # Kill Command
        53351: CORE,            # Kill Shot
        202040: CORE,           # Mantis Strike
        136: CORE,              # Mend Pet
        1495: CORE,             # Mongoose Bite
        2643: CORE,             # Multi-Shot
        2973: CORE,             # Raptor Strike
        982: CORE,              # Revive Pet
        1978: CORE,             # Serpent Sting
        34600: CORE,            # Snake Trap
        201920: CORE,           # Sniper's Mark
        56641: CORE,            # Steady Shot
        1515: CORE,             # Tame Beast
        202047: CORE,           # Tar Bomb
        201921: CORE,           # Viper's Mark
        1510: CORE,             # Volley
        202045: CORE,           # Wildfire Bomb
        20043: BUFF,            # Aspect of the Wild
        1130: BUFF,             # Hunter's Mark (132B)
        19506: BUFF,            # Trueshot Aura
        5116: UTILITY,          # Concussive Shot
        20736: UTILITY,         # Distracting Shot
        1543: UTILITY,          # Flare
        60192: UTILITY,         # Freezing Arrow
        1499: UTILITY,          # Freezing Trap
        13809: UTILITY,         # Frost Trap
        19577: UTILITY,         # Intimidation
        53271: UTILITY,         # Master's Call
        34477: UTILITY,         # Misdirection
        1513: UTILITY,          # Scare Beast
        19503: UTILITY,         # Scatter Shot
        3043: UTILITY,          # Scorpid Sting
        34490: UTILITY,         # Silencing Shot
        19801: UTILITY,         # Tranquilizing Shot
        3034: UTILITY,          # Viper Sting
        2974: UTILITY,          # Wing Clip
        19386: UTILITY,         # Wyvern Sting
        19574: COOLDOWN,        # Bestial Wrath
        3045: COOLDOWN,         # Rapid Fire
        23989: COOLDOWN,        # Readiness
        201802: COOLDOWN,       # Stampede
        19263: DEFENSIVE,       # Deterrence
        5384: DEFENSIVE,        # Feign Death
        781: MOBILITY,          # Disengage
        5118: FLAVOR,           # Aspect of the Cheetah
        13159: FLAVOR,          # Aspect of the Pack
        1462: FLAVOR,           # Beast Lore
        6197: FLAVOR,           # Eagle Eye
        1002: FLAVOR,           # Eyes of the Beast
        1494: FLAVOR,           # Track Beasts (145A, Hunter Tracking)
        19878: FLAVOR,          # Track Demons (145A, Hunter Tracking)
        19879: FLAVOR,          # Track Dragonkin (145A, Hunter Tracking)
        19880: FLAVOR,          # Track Elementals (145A, Hunter Tracking)
        19882: FLAVOR,          # Track Giants (145A, Hunter Tracking)
        19885: FLAVOR,          # Track Hidden (145A, Hunter Tracking)
        19883: FLAVOR,          # Track Humanoids (145A, Hunter Tracking)
        19884: FLAVOR,          # Track Undead (145A, Hunter Tracking)
    },
    ROGUE: {
        8676: CORE,             # Ambush
        203706: CORE,           # Anesthetic Poison
        53: CORE,               # Backstab
        203959: CORE,           # Between the Eyes
        13877: CORE,            # Blade Flurry
        203980: CORE,           # Blade Rush
        203704: CORE,           # Crippling Poison
        203702: CORE,           # Deadly Poison
        26679: CORE,            # Deadly Throw
        204148: CORE,           # Death from Above
        203969: CORE,           # En Garde
        203720: CORE,           # Enforcer Stance (129)
        32645: CORE,            # Envenom
        2098: CORE,             # Eviscerate
        51723: CORE,            # Fan of Knives
        703: CORE,              # Garrote
        14278: CORE,            # Ghostly Strike
        203701: CORE,           # Instant Poison
        203722: CORE,           # Insult (129)
        203822: CORE,           # Kingsbane
        203705: CORE,           # Mind-numbing Poison
        1329: CORE,             # Mutilate
        203958: CORE,           # Pistol Shot
        203807: CORE,           # Poison Bomb
        14251: CORE,            # Riposte
        1943: CORE,             # Rupture
        51713: CORE,            # Shadow Dance
        203725: CORE,           # Shiv
        1752: CORE,             # Sinister Strike
        5171: CORE,             # Slice and Dice
        1784: CORE,             # Stealth
        203703: CORE,           # Wound Poison
        8647: BUFF,             # Expose Armor (132B)
        2094: UTILITY,          # Blind
        1833: UTILITY,          # Cheap Shot
        51722: UTILITY,         # Dismantle
        1725: UTILITY,          # Distract
        1776: UTILITY,          # Gouge
        1766: UTILITY,          # Kick
        408: UTILITY,           # Kidney Shot
        6770: UTILITY,          # Sap
        203724: UTILITY,        # Shroud of Concealment
        57934: UTILITY,         # Tricks of the Trade
        13750: COOLDOWN,        # Adrenaline Rush
        14177: COOLDOWN,        # Cold Blood
        51662: COOLDOWN,        # Hunger For Blood
        51690: COOLDOWN,        # Killing Spree
        31224: DEFENSIVE,       # Cloak of Shadows
        5277: DEFENSIVE,        # Evasion
        1966: DEFENSIVE,        # Feint
        14185: DEFENSIVE,       # Preparation
        1856: DEFENSIVE,        # Vanish
        203963: MOBILITY,       # Grappling Hook
        36554: MOBILITY,        # Shadowstep
        2983: MOBILITY,         # Sprint
        2836: FLAVOR,           # Detect Traps (145A)
        1842: FLAVOR,           # Disarm Trap
        1804: FLAVOR,           # Pick Lock
        921: FLAVOR,            # Pick Pocket
        1860: FLAVOR,           # Safe Fall (145A)
    },
    PRIEST: {
        32546: CORE,            # Binding Heal
        200248: CORE,           # Call of the Void
        34861: CORE,            # Circle of Healing
        2944: CORE,             # Devouring Plague
        200133: CORE,           # Divine Star
        2061: CORE,             # Flash Heal
        2060: CORE,             # Greater Heal
        200135: CORE,           # Halo
        14914: CORE,            # Holy Fire
        15237: CORE,            # Holy Nova
        200223: CORE,           # Holy Word: Chastise
        200198: CORE,           # Holy Word: Sanctify
        200197: CORE,           # Holy Word: Serenity
        588: CORE,              # Inner Fire
        8092: CORE,             # Mind Blast
        15407: CORE,            # Mind Flay
        48045: CORE,            # Mind Sear
        47540: CORE,            # Penance
        17: CORE,               # Power Word: Shield
        596: CORE,              # Prayer of Healing
        33076: CORE,            # Prayer of Mending
        139: CORE,              # Renew
        32379: CORE,            # Shadow Word: Death
        589: CORE,              # Shadow Word: Pain
        15473: CORE,            # Shadowform
        585: CORE,              # Smite
        15286: CORE,            # Vampiric Embrace
        34914: CORE,            # Vampiric Touch
        200139: CORE,           # Void Eruption
        14752: BUFF,            # Divine Spirit
        1243: BUFF,             # Power Word: Fortitude
        21562: BUFF,            # Prayer of Fortitude
        27683: BUFF,            # Prayer of Shadow Protection
        27681: BUFF,            # Prayer of Spirit
        976: BUFF,              # Shadow Protection
        527: UTILITY,           # Dispel Magic
        6346: UTILITY,          # Fear Ward
        200137: UTILITY,        # Leap of Faith
        8129: UTILITY,          # Mana Burn
        32375: UTILITY,         # Mass Dispel
        605: UTILITY,           # Mind Control
        453: UTILITY,           # Mind Soothe
        8122: UTILITY,          # Psychic Scream
        2006: UTILITY,          # Resurrection
        9484: UTILITY,          # Shackle Undead
        15487: UTILITY,         # Silence
        200225: COOLDOWN,       # Apotheosis
        64843: COOLDOWN,        # Divine Hymn
        47788: COOLDOWN,        # Guardian Spirit
        64901: COOLDOWN,        # Hymn of Hope
        14751: COOLDOWN,        # Inner Focus
        724: COOLDOWN,          # Lightwell
        33206: COOLDOWN,        # Pain Suppression
        10060: COOLDOWN,        # Power Infusion
        200132: COOLDOWN,       # Power Word: Barrier
        34433: COOLDOWN,        # Shadowfiend
        200166: COOLDOWN,       # Spirit Shell
        200269: COOLDOWN,       # Surrender to Madness
        19236: DEFENSIVE,       # Desperate Prayer
        47585: DEFENSIVE,       # Dispersion
        586: DEFENSIVE,         # Fade
        200130: MOBILITY,       # Angelic Feather
        1706: FLAVOR,           # Levitate
        2096: FLAVOR,           # Mind Vision
    },
    DEATH_KNIGHT: {
        48721: CORE,            # Blood Boil
        203143: CORE,           # Blood Nova
        59879: CORE,            # Blood Plague (145A, Plague Strike)
        48266: CORE,            # Blood Presence (129)
        45529: CORE,            # Blood Tap
        203148: CORE,           # Bonestorm
        49158: CORE,            # Corpse Explosion
        56222: CORE,            # Dark Command (129)
        203448: CORE,           # Dark Transformation
        43265: CORE,            # Death and Decay
        47541: CORE,            # Death Coil
        49998: CORE,            # Death Strike
        203001: CORE,           # Death's Caress
        49410: CORE,            # Forceful Deflection (145A, Blood Presence)
        59921: CORE,            # Frost Fever (145A, Icy Touch)
        49143: CORE,            # Frost Strike
        203273: CORE,           # Glacial Advance
        55050: CORE,            # Heart Strike
        49184: CORE,            # Howling Blast
        45477: CORE,            # Icy Touch
        203123: CORE,           # Marrowrend
        203054: CORE,           # Obliterate
        50842: CORE,            # Pestilence
        45462: CORE,            # Plague Strike
        203452: CORE,           # Raise Abomination
        203042: CORE,           # Rune of Boiling Blight
        203040: CORE,           # Rune of Exsanguination
        53343: CORE,            # Rune of Razorice
        203044: CORE,           # Rune of the Apocalypse
        53344: CORE,            # Rune of the Fallen Crusader
        203049: CORE,           # Rune of Unending Thirst
        56815: CORE,            # Rune Strike
        48982: CORE,            # Rune Tap
        53428: CORE,            # Runeforging
        55090: CORE,            # Scourge Strike
        57330: BUFF,            # Horn of Winter
        45524: UTILITY,         # Chains of Ice
        49576: UTILITY,         # Death Grip
        203127: UTILITY,        # Gorefiend's Grasp
        47528: UTILITY,         # Mind Freeze
        61999: UTILITY,         # Raise Ally
        47476: UTILITY,         # Strangulate
        51052: COOLDOWN,        # Anti-Magic Zone
        42650: COOLDOWN,        # Army of the Dead
        203306: COOLDOWN,       # Breath of Sindragosa
        203141: COOLDOWN,       # Crimson Communion
        49028: COOLDOWN,        # Dancing Rune Weapon
        47568: COOLDOWN,        # Empower Rune Weapon
        49005: COOLDOWN,        # Mark of Blood
        203280: COOLDOWN,       # Pillar of Frost
        46584: COOLDOWN,        # Raise Dead
        49206: COOLDOWN,        # Summon Gargoyle
        48707: DEFENSIVE,       # Anti-Magic Shell
        48743: DEFENSIVE,       # Death Pact
        48792: DEFENSIVE,       # Icebound Fortitude
        49039: DEFENSIVE,       # Lichborne
        55233: DEFENSIVE,       # Vampiric Blood
        50977: FLAVOR,          # Death Gate
        3714: FLAVOR,           # Path of Frost
        61455: FREE,            # Runic Focus
    },
    SHAMAN: {
        1064: CORE,             # Chain Heal
        421: CORE,              # Chain Lightning
        202652: CORE,           # Cloudburst Totem
        2062: CORE,             # Earth Elemental Totem (138)
        974: CORE,              # Earth Shield
        8042: CORE,             # Earth Shock
        51730: CORE,            # Earthliving Weapon (137A)
        202280: CORE,           # Earthquake
        202282: CORE,           # Elemental Blast
        2894: CORE,             # Fire Elemental Totem (138)
        1535: CORE,             # Fire Nova
        8050: CORE,             # Flame Shock
        8024: CORE,             # Flametongue Weapon (137A)
        8056: CORE,             # Frost Shock
        8033: CORE,             # Frostbrand Weapon (137A)
        202283: CORE,           # Healing Rain
        5394: CORE,             # Healing Stream Totem
        331: CORE,              # Healing Wave
        51505: CORE,            # Lava Burst
        60103: CORE,            # Lava Lash
        8004: CORE,             # Lesser Healing Wave
        403: CORE,              # Lightning Bolt
        324: CORE,              # Lightning Shield
        202361: CORE,           # Living Earth
        202268: CORE,           # Magma Totem
        61295: CORE,            # Riptide
        8017: CORE,             # Rockbiter Weapon (129)
        3599: CORE,             # Searing Totem
        202273: CORE,           # Storm Elemental Totem (138)
        17364: CORE,            # Stormstrike
        51490: CORE,            # Thunderstorm
        202647: CORE,           # Undulating Currents Totem
        202272: CORE,           # Water Elemental Totem (138)
        52127: CORE,            # Water Shield
        8232: CORE,             # Windfury Weapon (137A)
        202210: BUFF,           # Air Attunement (137A)
        2825: BUFF,             # Bloodlust
        202207: BUFF,           # Earth Attunement (137A)
        202209: BUFF,           # Fire Attunement (137A)
        32182: BUFF,            # Heroism
        202208: BUFF,           # Water Attunement (137A)
        2008: UTILITY,          # Ancestral Spirit
        202265: UTILITY,        # Capacitor Totem
        51886: UTILITY,         # Cleanse Spirit
        8170: UTILITY,          # Cleansing Totem
        2484: UTILITY,          # Earthbind Totem
        8177: UTILITY,          # Grounding Totem
        51514: UTILITY,         # Hex
        370: UTILITY,           # Purge
        20608: UTILITY,         # Reincarnation (138)
        8143: UTILITY,          # Tremor Totem
        57994: UTILITY,         # Wind Shear
        202531: COOLDOWN,       # Call of the Elements
        202261: COOLDOWN,       # Earthen Wall Totem
        16166: COOLDOWN,        # Elemental Mastery
        51533: COOLDOWN,        # Elemental Spirits
        16190: COOLDOWN,        # Mana Tide Totem
        202645: COOLDOWN,       # Spirit Link Totem
        202654: COOLDOWN,       # Tidal Force
        30823: DEFENSIVE,       # Shamanistic Rage
        202263: MOBILITY,       # Windwalk Totem
        556: FLAVOR,            # Astral Recall
        6196: FLAVOR,           # Far Sight
        2645: FLAVOR,           # Ghost Wolf
        36936: FLAVOR,          # Totemic Recall
        131: FLAVOR,            # Water Breathing
        546: FLAVOR,            # Water Walking
    },
    MAGE: {
        44425: CORE,            # Arcane Barrage
        30451: CORE,            # Arcane Blast
        1449: CORE,             # Arcane Explosion
        5143: CORE,             # Arcane Missiles
        200079: CORE,           # Arcane Overload
        11113: CORE,            # Blast Wave
        10: CORE,               # Blizzard
        120: CORE,              # Cone of Cold
        31661: CORE,            # Dragon's Breath
        12051: CORE,            # Evocation (138)
        2136: CORE,             # Fire Blast
        133: CORE,              # Fireball
        2120: CORE,             # Flamestrike
        200111: CORE,           # Flashpoint
        200004: CORE,           # Flurry
        168: CORE,              # Frost Armor
        116: CORE,              # Frostbolt
        200007: CORE,           # Frozen Orb
        200002: CORE,           # Glacial Spike
        7302: CORE,             # Ice Armor
        30455: CORE,            # Ice Lance
        44457: CORE,            # Living Bomb
        6117: CORE,             # Mage Armor
        200095: CORE,           # Meteor
        11366: CORE,            # Pyroblast
        2948: CORE,             # Scorch
        200078: CORE,           # Temporal Convergence
        23028: BUFF,            # Arcane Brilliance
        205102: BUFF,           # Arcane Infusion
        1459: BUFF,             # Arcane Intellect
        200067: BUFF,           # Brilliance Aura (138)
        54646: BUFF,            # Focus Magic
        200070: BUFF,           # Time Warp
        1008: UTILITY,          # Amplify Magic
        759: UTILITY,           # Conjure Mana Gem
        2139: UTILITY,          # Counterspell
        44572: UTILITY,         # Deep Freeze
        122: UTILITY,           # Frost Nova
        200069: UTILITY,        # Mass Invisibility
        118: UTILITY,           # Polymorph
        475: UTILITY,           # Remove Curse
        31589: UTILITY,         # Slow
        30449: UTILITY,         # Spellsteal
        12042: COOLDOWN,        # Arcane Power
        11958: COOLDOWN,        # Cold Snap
        11129: COOLDOWN,        # Combustion
        12472: COOLDOWN,        # Icy Veins
        12043: COOLDOWN,        # Presence of Mind
        31687: COOLDOWN,        # Summon Water Elemental
        200068: DEFENSIVE,      # Arcane Ward
        604: DEFENSIVE,         # Dampen Magic
        543: DEFENSIVE,         # Fire Ward
        6143: DEFENSIVE,        # Frost Ward
        11426: DEFENSIVE,       # Ice Barrier
        45438: DEFENSIVE,       # Ice Block
        66: DEFENSIVE,          # Invisibility
        1463: DEFENSIVE,        # Mana Shield
        1953: MOBILITY,         # Blink
        42955: FLAVOR,          # Conjure Refreshment
        53142: FLAVOR,          # Portal: Dalaran
        11419: FLAVOR,          # Portal: Darnassus
        32266: FLAVOR,          # Portal: Exodar
        11416: FLAVOR,          # Portal: Ironforge
        11417: FLAVOR,          # Portal: Orgrimmar
        33691: FLAVOR,          # Portal: Shattrath (Alliance)
        35717: FLAVOR,          # Portal: Shattrath (Horde)
        32267: FLAVOR,          # Portal: Silvermoon
        49361: FLAVOR,          # Portal: Stonard
        10059: FLAVOR,          # Portal: Stormwind
        49360: FLAVOR,          # Portal: Theramore
        11420: FLAVOR,          # Portal: Thunder Bluff
        11418: FLAVOR,          # Portal: Undercity
        43987: FLAVOR,          # Ritual of Refreshment
        130: FLAVOR,            # Slow Fall
        53140: FLAVOR,          # Teleport: Dalaran
        3565: FLAVOR,           # Teleport: Darnassus
        32271: FLAVOR,          # Teleport: Exodar
        3562: FLAVOR,           # Teleport: Ironforge
        3567: FLAVOR,           # Teleport: Orgrimmar
        33690: FLAVOR,          # Teleport: Shattrath (Alliance)
        35715: FLAVOR,          # Teleport: Shattrath (Horde)
        32272: FLAVOR,          # Teleport: Silvermoon
        49358: FLAVOR,          # Teleport: Stonard
        3561: FLAVOR,           # Teleport: Stormwind
        49359: FLAVOR,          # Teleport: Theramore
        3566: FLAVOR,           # Teleport: Thunder Bluff
        3563: FLAVOR,           # Teleport: Undercity
    },
    WARLOCK: {
        980: CORE,              # Bane of Agony
        200825: CORE,           # Bane of Doom
        200829: CORE,           # Call Dreadstalkers
        50796: CORE,            # Chaos Bolt
        17962: CORE,            # Conflagrate
        172: CORE,              # Corruption
        6366: CORE,             # Create Firestone
        2362: CORE,             # Create Spellstone
        200835: CORE,           # Dark Apotheosis (129)
        706: CORE,              # Demon Armor
        687: CORE,              # Demon Skin
        47193: CORE,            # Demonic Empowerment
        689: CORE,              # Drain Life
        1120: CORE,             # Drain Soul
        28176: CORE,            # Fel Armor
        200820: CORE,           # Hand of Gul'dan
        48181: CORE,            # Haunt
        200974: CORE,           # Havoc
        755: CORE,              # Health Funnel
        1949: CORE,             # Hellfire
        348: CORE,              # Immolate
        200827: CORE,           # Implosion
        29722: CORE,            # Incinerate
        1454: CORE,             # Life Tap
        200729: CORE,           # Phantom Singularity
        5740: CORE,             # Rain of Fire
        5676: CORE,             # Searing Pain
        27243: CORE,            # Seed of Corruption
        686: CORE,              # Shadow Bolt
        17877: CORE,            # Shadowburn
        47897: CORE,            # Shadowflame
        30283: CORE,            # Shadowfury
        6353: CORE,             # Soul Fire
        200733: CORE,           # Soul Swap
        200734: CORE,           # Soul Swap: Exhale
        200710: CORE,           # Soulburn
        30146: CORE,            # Summon Felguard
        691: CORE,              # Summon Felhunter
        688: CORE,              # Summon Imp
        712: CORE,              # Summon Succubus
        697: CORE,              # Summon Voidwalker
        30108: CORE,            # Unstable Affliction
        1490: BUFF,             # Curse of the Elements (132B)
        1714: BUFF,             # Curse of Tongues (132B)
        702: BUFF,              # Curse of Weakness (132B)
        710: UTILITY,           # Banish
        6201: UTILITY,          # Create Healthstone
        693: UTILITY,           # Create Soulstone
        18223: UTILITY,         # Curse of Exhaustion
        6789: UTILITY,          # Death Coil
        5138: UTILITY,          # Drain Mana
        1098: UTILITY,          # Enslave Demon
        5782: UTILITY,          # Fear
        18708: UTILITY,         # Fel Domination
        5484: UTILITY,          # Howl of Terror
        29893: UTILITY,         # Ritual of Souls
        200978: COOLDOWN,       # Chaos Rift
        200732: COOLDOWN,       # Dark Soul: Misery
        1122: COOLDOWN,         # Inferno
        47241: COOLDOWN,        # Metamorphosis
        200736: COOLDOWN,       # Soul Harvest
        200831: COOLDOWN,       # Summon Doomguard
        200833: COOLDOWN,       # Summon Infernal
        6229: DEFENSIVE,        # Shadow Ward
        19028: DEFENSIVE,       # Soul Link
        29858: DEFENSIVE,       # Soulshatter
        200826: DEFENSIVE,      # Unending Resolve
        200738: MOBILITY,       # Burning Rush
        48018: MOBILITY,        # Demonic Circle: Summon
        48020: MOBILITY,        # Demonic Circle: Teleport
        132: FLAVOR,            # Detect Invisibility
        126: FLAVOR,            # Eye of Kilrogg
        18540: FLAVOR,          # Ritual of Doom
        698: FLAVOR,            # Ritual of Summoning
        5500: FLAVOR,           # Sense Demons (138)
        5697: FLAVOR,           # Unending Breath
    },
    DRUID: {
        5487: CORE,             # Bear Form (129)
        200425: CORE,           # Bestial Fury
        200560: CORE,           # Bloom
        768: CORE,              # Cat Form
        200562: CORE,           # Cenarion Ward
        5229: CORE,             # Enrage
        22568: CORE,            # Ferocious Bite
        200336: CORE,           # Fury of Elune
        6795: CORE,             # Growl (129)
        5185: CORE,             # Healing Touch
        16914: CORE,            # Hurricane
        5570: CORE,             # Insect Swarm
        200420: CORE,           # Ironfur
        33745: CORE,            # Lacerate
        33763: CORE,            # Lifebloom
        33878: CORE,            # Mangle (Bear) (134B)
        33876: CORE,            # Mangle (Cat) (134B)
        6807: CORE,             # Maul
        8921: CORE,             # Moonfire
        24858: CORE,            # Moonkin Form
        200472: CORE,           # Primal Wrath
        5215: CORE,             # Prowl
        200421: CORE,           # Pulverize
        1822: CORE,             # Rake
        6785: CORE,             # Ravage
        8936: CORE,             # Regrowth
        774: CORE,              # Rejuvenation
        1079: CORE,             # Rip
        200439: CORE,           # Savage Bite
        5221: CORE,             # Shred
        2912: CORE,             # Starfire
        200333: CORE,           # Starsurge
        18562: CORE,            # Swiftmend
        779: CORE,              # Swipe (Bear) (134B)
        62078: CORE,            # Swipe (Cat) (134B)
        200423: CORE,           # Thrash (134B)
        200474: CORE,           # Thrash (Cat) (134B)
        5217: CORE,             # Tiger's Fury
        200422: CORE,           # Upheaval
        48438: CORE,            # Wild Growth
        5176: CORE,             # Wrath
        99: BUFF,               # Demoralizing Roar (132B)
        770: BUFF,              # Faerie Fire (132B)
        16857: BUFF,            # Faerie Fire (Feral) (132B)
        21849: BUFF,            # Gift of the Wild
        1126: BUFF,             # Mark of the Wild
        467: BUFF,              # Thorns
        2893: UTILITY,          # Abolish Poison
        5211: UTILITY,          # Bash
        5209: UTILITY,          # Challenging Roar (136A)
        8946: UTILITY,          # Cure Poison
        33786: UTILITY,         # Cyclone
        339: UTILITY,           # Entangling Roots
        2637: UTILITY,          # Hibernate
        29166: UTILITY,         # Innervate (138)
        22570: UTILITY,         # Maim
        200334: UTILITY,        # Mass Entanglement
        200604: UTILITY,        # Nature's Cure
        16689: UTILITY,         # Nature's Grasp
        9005: UTILITY,          # Pounce
        20484: UTILITY,         # Rebirth
        50769: UTILITY,         # Revive
        200605: UTILITY,        # Skull Bash
        200335: UTILITY,        # Solar Beam
        2908: UTILITY,          # Soothe Animal
        50516: UTILITY,         # Typhoon
        50334: COOLDOWN,        # Berserk
        200564: COOLDOWN,       # Flourish
        33831: COOLDOWN,        # Force of Nature
        17116: COOLDOWN,        # Natural Alacrity
        48505: COOLDOWN,        # Starfall
        740: COOLDOWN,          # Tranquility
        33891: COOLDOWN,        # Tree of Life
        22812: DEFENSIVE,       # Barkskin
        8998: DEFENSIVE,        # Cower
        22842: DEFENSIVE,       # Frenzied Regeneration
        61336: DEFENSIVE,       # Survival Instincts
        1850: MOBILITY,         # Dash
        16979: MOBILITY,        # Feral Charge - Bear
        49376: MOBILITY,        # Feral Charge - Cat
        1066: FLAVOR,           # Aquatic Form
        20719: FLAVOR,          # Feline Grace (145A)
        40120: FLAVOR,          # Swift Flight Form
        5225: FLAVOR,           # Track Humanoids (145A)
        783: FLAVOR,            # Travel Form
    },
}

# Fixed ids, in class order; append only.
PACKAGES: tuple[Package, ...] = (
    Package(1, WARRIOR, "Warrior Stances", CORE, 3, (  # 131B, 145A
        2458,           # Berserker Stance
        2457,           # Battle Stance
        12678,          # Stance Mastery (145A)
    )),
    Package(2, WARRIOR, "Defensive Stance", CORE, 2, (  # 129
        71,             # Defensive Stance
        355,            # Taunt
    )),
    Package(3, PALADIN, "Paladin Auras", BUFF, 3, (  # 137A
        465,            # Devotion Aura
        7294,           # Retribution Aura
        32223,          # Crusader Aura
        19746,          # Concentration Aura
        19876,          # Resistance Aura
    )),
    Package(4, PALADIN, "Blessing of Might", BUFF, 2, (
        19740,          # Blessing of Might
        25782,          # Greater Blessing of Might
    )),
    Package(5, PALADIN, "Cleanse", UTILITY, 2, (
        1152,           # Purify
        4987,           # Cleanse
    )),
    Package(6, PALADIN, "Blessing of Wisdom", BUFF, 2, (
        19742,          # Blessing of Wisdom
        25894,          # Greater Blessing of Wisdom
    )),
    Package(7, PALADIN, "Righteous Fury", CORE, 2, (  # 129
        31789,          # Righteous Defense
        25780,          # Righteous Fury
        62124,          # Hand of Reckoning
    )),
    Package(8, PALADIN, "Blessing of Kings", BUFF, 2, (
        20217,          # Blessing of Kings
        25898,          # Greater Blessing of Kings
    )),
    Package(9, PALADIN, "Blessing of Sanctuary", BUFF, 2, (
        25899,          # Greater Blessing of Sanctuary
        20911,          # Blessing of Sanctuary
    )),
    Package(10, HUNTER, "Beast Taming", CORE, 2, (
        883,            # Call Pet
        982,            # Revive Pet
        1515,           # Tame Beast
        2641,           # Dismiss Pet
        6991,           # Feed Pet
        62757,          # Call Stabled Pet
    )),
    Package(11, HUNTER, "Freezing Trap", UTILITY, 2, (
        1499,           # Freezing Trap
        60192,          # Freezing Arrow
    )),
    Package(12, HUNTER, "Aspect of the Pack", FLAVOR, 2, (
        5118,           # Aspect of the Cheetah
        13159,          # Aspect of the Pack
    )),
    Package(13, ROGUE, "Enforcer Stance", CORE, 2, (  # 129
        203720,         # Enforcer Stance
        203722,         # Insult
    )),
    Package(14, ROGUE, "Rogue Poisons", CORE, 3, (  # 137A
        203701,         # Instant Poison
        203704,         # Crippling Poison
        203705,         # Mind-numbing Poison
        203702,         # Deadly Poison
        203703,         # Wound Poison
        203706,         # Anesthetic Poison
    )),
    Package(15, PRIEST, "Power Word: Fortitude", BUFF, 2, (
        1243,           # Power Word: Fortitude
        21562,          # Prayer of Fortitude
    )),
    Package(16, PRIEST, "Shadow Protection", BUFF, 2, (
        976,            # Shadow Protection
        27683,          # Prayer of Shadow Protection
    )),
    Package(17, PRIEST, "Divine Spirit", BUFF, 2, (
        14752,          # Divine Spirit
        27681,          # Prayer of Spirit
    )),
    Package(18, DEATH_KNIGHT, "Runeforging", CORE, 3, (  # 137A
        53344,          # Rune of the Fallen Crusader
        53343,          # Rune of Razorice
        203040,         # Rune of Exsanguination
        203042,         # Rune of Boiling Blight
        203044,         # Rune of the Apocalypse
        203049,         # Rune of Unending Thirst
        53428,          # Runeforging
    )),
    Package(19, DEATH_KNIGHT, "Blood Presence", CORE, 2, (  # 129, 145A
        48266,          # Blood Presence
        56222,          # Dark Command
        49410,          # Forceful Deflection (145A)
    )),
    Package(20, SHAMAN, "Shaman Shields", CORE, 2, (  # 137A
        324,            # Lightning Shield
        52127,          # Water Shield
    )),
    Package(21, SHAMAN, "Shaman Attunements", BUFF, 3, (  # 137A
        202207,         # Earth Attunement
        202208,         # Water Attunement
        202209,         # Fire Attunement
        202210,         # Air Attunement
    )),
    Package(22, SHAMAN, "Heroism", BUFF, 2, (
        2825,           # Bloodlust
        32182,          # Heroism
    )),
    Package(23, MAGE, "Mage Armors", CORE, 2, (  # 137A
        7302,           # Ice Armor
        6117,           # Mage Armor
        168,            # Frost Armor
    )),
    Package(24, MAGE, "Arcane Intellect", BUFF, 2, (
        1459,           # Arcane Intellect
        23028,          # Arcane Brilliance
    )),
    Package(25, MAGE, "Conjure Refreshment", FLAVOR, 2, (
        42955,          # Conjure Refreshment
        43987,          # Ritual of Refreshment
    )),
    Package(26, MAGE, "Mage Wards", DEFENSIVE, 2, (
        543,            # Fire Ward
        200068,         # Arcane Ward
        6143,           # Frost Ward
    )),
    Package(27, MAGE, "Portal Mastery", FLAVOR, 2, (
        3561,           # Teleport: Stormwind
        3562,           # Teleport: Ironforge
        3563,           # Teleport: Undercity
        3567,           # Teleport: Orgrimmar
        32271,          # Teleport: Exodar
        32272,          # Teleport: Silvermoon
        49358,          # Teleport: Stonard
        49359,          # Teleport: Theramore
        3565,           # Teleport: Darnassus
        3566,           # Teleport: Thunder Bluff
        49360,          # Portal: Theramore
        49361,          # Portal: Stonard
        10059,          # Portal: Stormwind
        11416,          # Portal: Ironforge
        11417,          # Portal: Orgrimmar
        11418,          # Portal: Undercity
        32266,          # Portal: Exodar
        32267,          # Portal: Silvermoon
        11419,          # Portal: Darnassus
        11420,          # Portal: Thunder Bluff
        33690,          # Teleport: Shattrath (Alliance)
        35715,          # Teleport: Shattrath (Horde)
        33691,          # Portal: Shattrath (Alliance)
        35717,          # Portal: Shattrath (Horde)
        53140,          # Teleport: Dalaran
        53142,          # Portal: Dalaran
    )),
    Package(28, WARLOCK, "Warlock Armors", CORE, 2, (  # 137A
        706,            # Demon Armor
        28176,          # Fel Armor
        687,            # Demon Skin
    )),
    Package(29, WARLOCK, "Summon Demons", CORE, 2, (
        688,            # Summon Imp
        697,            # Summon Voidwalker
        712,            # Summon Succubus
        691,            # Summon Felhunter
    )),
    Package(30, WARLOCK, "Healthstones", UTILITY, 2, (
        6201,           # Create Healthstone
        29893,          # Ritual of Souls
    )),
    Package(31, WARLOCK, "Warlock Stones", CORE, 2, (
        6366,           # Create Firestone
        2362,           # Create Spellstone
    )),
    Package(32, WARLOCK, "Soul Swap", CORE, 2, (
        200733,         # Soul Swap
        200734,         # Soul Swap: Exhale
    )),
    Package(33, WARLOCK, "Demonic Circle", MOBILITY, 2, (
        48018,          # Demonic Circle: Summon
        48020,          # Demonic Circle: Teleport
    )),
    Package(34, DRUID, "Mark of the Wild", BUFF, 2, (
        1126,           # Mark of the Wild
        21849,          # Gift of the Wild
    )),
    Package(35, DRUID, "Bear Form", CORE, 2, (  # 129
        5487,           # Bear Form
        6795,           # Growl
    )),
    Package(36, DRUID, "Mangle", CORE, 2, (  # 134B
        33878,          # Mangle (Bear)
        33876,          # Mangle (Cat)
    )),
    Package(37, DRUID, "Cure Poison", UTILITY, 2, (
        8946,           # Cure Poison
        2893,           # Abolish Poison
    )),
    Package(38, DRUID, "Swipe", CORE, 2, (  # 134B
        779,            # Swipe (Bear)
        62078,          # Swipe (Cat)
    )),
    Package(39, DRUID, "Druid Travel Forms", FLAVOR, 2, (
        1066,           # Aquatic Form
        783,            # Travel Form
        40120,          # Swift Flight Form
    )),
    Package(40, DRUID, "Faerie Fire", BUFF, 2, (  # 132B
        770,            # Faerie Fire
        16857,          # Faerie Fire (Feral)
    )),
    Package(41, DRUID, "Feral Charge", MOBILITY, 2, (
        16979,          # Feral Charge - Bear
        49376,          # Feral Charge - Cat
    )),
    Package(42, DRUID, "Thrash", CORE, 2, (  # 134B
        200423,         # Thrash
        200474,         # Thrash (Cat)
    )),
    Package(43, HUNTER, "Hunter Tracking", FLAVOR, 2, (  # 145A
        1494,           # Track Beasts
        19878,          # Track Demons
        19879,          # Track Dragonkin
        19880,          # Track Elementals
        19882,          # Track Giants
        19883,          # Track Humanoids
        19884,          # Track Undead
        19885,          # Track Hidden
    )),
    Package(44, DEATH_KNIGHT, "Plague Strike", CORE, 2, (  # 145A
        45462,          # Plague Strike
        59879,          # Blood Plague
    )),
    Package(45, DEATH_KNIGHT, "Icy Touch", CORE, 2, (  # 145A
        45477,          # Icy Touch
        59921,          # Frost Fever
    )),
)

# Ruling 147A: abilities a talent ability takes away (spell -> Talent.dbc id of the talent ability). A Classic Warlock
# who takes Legion's Call loses Inferno and Ritual of Doom (`Warlock::SyncLegionsCall`); a Hero who buys Legion's Call
# with ability points has them unlearned (their points refunded) and cannot buy them while it holds Legion's Call.
# Unlearning Legion's Call makes them buyable again; nothing is restored by itself. `hero_ability.replaced_by`.
REPLACED_BY = {
    1122: 60092,    # Inferno: Legion's Call
    18540: 60092,   # Ritual of Doom: Legion's Call
}
