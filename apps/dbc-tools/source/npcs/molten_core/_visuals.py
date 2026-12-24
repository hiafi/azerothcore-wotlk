"""
Molten Core build, WP V: the visual ids the encounter files use, one place (not loaded on its own: the leading
underscore keeps the package loader from treating it as a declaration file; boss files import it with `from ._visuals
import ...`, like `_common.py`). A boss WP asks for a change in its report; nobody else edits this file.

Source: .agents/plans/molten-core-build/molten-core-build.VISUALS-REPORT.md (Part 1 per boss, Part 1b trash, brands,
runes and chest, Part 2 the new rows, the "Per-boss constants" block, flags 1-13) and HANDOFF s3.3 and s3.10 with the
user rulings of s10. Ids, kits, mesh bounds and textures were read, nothing was rendered, so every look is unconfirmed
until seen in game (the eye list of the V report).

Kinds of constant (as the earlier dungeon _visuals.py files):

- MINTED (client patch-M, by apps/dbc-tools/patch_molten_core_vfx_models.py): the `SV_*`, `CDI_*` and `GODI_*` of the
  next section. They must equal the patch script's constants (lib/test_mcore_visuals.py pins it), all inside the
  reserved blocks of ids.yaml `molten_core`.
- SHIPPED (already in patch-M or the working copy: earlier builds): a SpellVisual or creature display of 90000 and up
  that is not minted here (FlameZone 90900, the Odyn rings 90613 / 90614 / 90657, CDI 90871, ...).
- STOCK: ids below 90000 (and SV 94013 "Chain Heat", which is Dire Maul's, shipped). Nothing ships.
- TELEGRAPH MARKERS (kit displays 91000-93999: rings, donuts, cones at 30 to 330 degrees incl. 120, lines, arc bands)
  are not named here: the boss files use the mod-boss-mechanics registry kinds and `Color(...)`. The Molten Core floor
  is dark rock with lava glow: red, orange, white, teal and green read; black does not.

Every constant is named `<CODE>_<KIND>_<WHAT>` where KIND is one token, so the patch script and the test classify them
by name alone: `SV` a SpellVisual id, `CDI` a creature display, `GODI` a game object display. A name that ends in `_ALT`
(`_ALT2`) is the VR alternate, a one-constant swap if the playtest rejects the pick; it is never the primary look. A
tuple holds ids of the one kind its name says. Floats (scales) have no kind token and are never ids. Codes: LUC Lucifron
and his party, MAG Magmadar and his hounds, GEH Gehennas, GAR Garr and the Firesworn, SHA Shazzrah, GED Baron Geddon,
SUL Sulfuron Harbinger, GOL Golemagg and the Core Hounds, MAJ Majordomo Executus and his guards, RAG Ragnaros and the
hard mode, TRK the twelve trash kits, BRAND the seven brands, RUNE the runes and the chest.

LOOKS THE REPORT MARKS WRONG OR RISKY ARE NOT WIRED AS A PRIMARY (lib/test_mcore_visuals.py pins every one): each gets
its replacement, and where the cited stock row is still useful as a companion (a shake, an anim) it is named for that
and the ring, disc or cone of the marker kit is the readable half (`_SHAKE`). The ones to remember:

- Lava Bomb 5300, Core Hound plays dead 19822 and 17683 (SV 0), Rain of Fire 10379, Magma Spit 4059, Scorched 2519,
  Frenzy and The Call 5319, Self Destruct 1463, Beam Firesworn 12655, Cracked 785 (SV 0 on 20481), the Shazzrah portal
  ritual 2186, Torrent 262, the Geddon lava floor 10379, the Sulfuron spear return 121, Impale 11765, Force spear 8855,
  Molten and Overheated 7757 and 13185, Golemagg's chain 7761, Refuses to die (SV 0), Shackle Shatter 1305, Shatter
  8129, the Majordomo Hot Coal 795, Ward 1743, Enlarge 5793, Seed of Corruption 8339 and 7682, Smash 12734 and 7436,
  Lava Shield 289, Immolation Trap 4500 as a trap, Sulfuras raised 5959 and 5723, the rune burn 6045, Rune broken 3441,
  3444, Flamestrike 10383 and the four Lucifron curses 346, 785, 8785, 1265.

Not wired because the design uses no stock look: Impale (an animation only), the Sulfuron "pull the spear" channel (a
click spell with the `Fire_Precast_Hand` cast kit: no stock SpellVisual id carries it), the Majordomo wing color trade
(a BM white ring and a purple ring on the wing), Hard mode rise (the model plays the animation) and Sulfuras raised (the
buried hammer object is the visual).

PORTALS (read this): the VR and HANDOFF "portal CDI 3595 / 3593 / 3591 / 3594 / 3592" are SpellVisualEffectName ids, not
creature displays; as displays they are Human and Dwarf models. The portal displays are minted: `CDI_PORTAL_*`
90501-90505 (blue, gold, red, green, purple) on the stock large portal models, scale 0.3 to 0.4 set on the creature
(`PORTAL_SCALE`). The stock alternates are the small particle portal game objects (GODI 9030 blue, 9010 yellow) and the
existing displays 22742 (Purple x3) and 28287 (Green x1).

SCALES (read before wiring a display): `Unit::SetDisplayId(id, scale)` sets the OBJECT scale and the client multiplies
it by the display row's own CreatureModelScale. `creature_model_info` radius and reach are the values AT OBJECT SCALE 1
and include the display row's scale; the core multiplies them by the object scale. The minted displays have row scale
1.0, so their object scale is the size: a portal about 3.5 yd tall at 0.35, the buried hammer 1.7 yd long at 1.0 (4 to 6
in play). `creature_model_info` rows the patch script's SQL writes: 90500 (0.5 / 1.0), 90501-90505 (3.0 / 5.0), 29538
(2.0 / 3.0), 90506 (0.5 / 1.5) and UPDATEs of 12391 (2.5 / 3.75) and 22814 (1.5 / 2.0). The harpoon spear display
24931 keeps its stock 0 / 0 row (stock creature 27924 wears it; nothing built wears it). The STANDARD a player clicks
wears 90506 (`BRAND_CDI_KORO_STANDARD`, `SUL_CDI_STANDARD`): the stock skull spear doodad, standing up, 5 yd tall at
creature scale 1.0 (the display row's own scale is 1.64), with a collision box. Every boss
body below already has a row except the ones just listed.

Deferred to the playtest (only the client can say): see the report's eye list.
"""

# --- Colors -----------------------------------------------------------------------------------------------------------

# BM marker colors (mod-boss-mechanics README "Colors").
MARKER_DEFAULT = "red"                  # what hurts
MARKER_GET_IN = "blue"                  # get-in: Soak, Stack
MARKER_LINGERING = "yellow"             # a lingering harmless zone
BM_COLORS = ("red", "yellow", "blue", "purple", "orange", "green", "teal", "white", "black")

# --- Minted (patch-M) -------------------------------------------------------------------------------------------------

# SpellVisual ids. The patch script has the rows (SpellVisual = Kit = EffectName number where they have them).
SV_CRACKED = 94260              # Cracked on Garr: a lava ground crack State on his base (0.15)
SV_CRACKED_H = 94261            # Cracked heroic stacks: the same crack larger (0.25)
SV_PORTAL_BLUE = 94262          # a standing portal State for a stalker (0.35), the pair color blue
SV_PORTAL_GOLD = 94263          # gold (the stock Yellow model)
SV_PORTAL_GREEN = 94264         # green (heroic re-deal)
SV_PORTAL_PURPLE = 94265        # purple (heroic re-deal)
SV_LAVA_FLOOR_17 = 94266        # Geddon's lava floor tile, 17 yd radius (magmazone, scale 5.862)
SV_LAVA_FLOOR_12 = 94267        # the 12 yd radius tile (4.138)
SV_WALL_NEAR = 94268            # Engulfing Flames ring, near band rim 30 yd (FlameCircleEffect, 12.857)
SV_WALL_MIDDLE = 94269          # middle band rim 48 yd (20.571)
SV_WALL_FAR = 94270             # far band rim 60 yd (25.714)
SV_METEOR_TRAIL = 94271         # Living Meteor rolling trail: embers State on its base (1.5)
SV_HAMMER_GLOW = 94272          # buried Sulfuras glow: ground crack (0.3) and embers on the base attachment
MINTED_SPELL_VISUALS = (
    SV_CRACKED, SV_CRACKED_H, SV_PORTAL_BLUE, SV_PORTAL_GOLD, SV_PORTAL_GREEN, SV_PORTAL_PURPLE, SV_LAVA_FLOOR_17,
    SV_LAVA_FLOOR_12, SV_WALL_NEAR, SV_WALL_MIDDLE, SV_WALL_FAR, SV_METEOR_TRAIL, SV_HAMMER_GLOW,
)

# Creature displays (CreatureModelData the same number): the buried Sulfuras, the five portals and the standard (row
# scale 1.0).
CDI_BURIED_SULFURAS = 90500     # the mined Ascension hammer model as a creature (a stalker that wears it)
CDI_PORTAL_BLUE = 90501         # Creature_SpellPortalLarge_Blue (about 10 yd tall at scale 1)
CDI_PORTAL_GOLD = 90502         # ..._Yellow
CDI_PORTAL_RED = 90503          # ..._Red
CDI_PORTAL_GREEN = 90504        # ..._Green
CDI_PORTAL_PURPLE = 90505       # ..._Purple
CDI_STANDARD_SPEAR = 90506      # skull-and-feather spear standing in the ground, 5 yd tall (display scale 1.64)
MINTED_CREATURE_DISPLAYS = (
    CDI_BURIED_SULFURAS, CDI_PORTAL_BLUE, CDI_PORTAL_GOLD, CDI_PORTAL_RED, CDI_PORTAL_GREEN, CDI_PORTAL_PURPLE,
    CDI_STANDARD_SPEAR,
)
PORTAL_PAIR_ORDER = ("blue", "gold", "red", "green", "purple")      # the SetDisplayId deal order of the heroic re-deal

# Game object displays: the buried Sulfuras and its stock fallback.
# SPELLS\mace_2h_sulfuras_d_01.M2 (patch-TW item component, the object-skin texture hard-coded)
GODI_BURIED_SULFURAS = 90002
GODI_BURIED_SULFURAS_STOCK = 90003   # item\objectcomponents\weapon\hammer_2h_standard_e_01.mdx (stock, no asset)
MINTED_GAMEOBJECT_DISPLAYS = (GODI_BURIED_SULFURAS, GODI_BURIED_SULFURAS_STOCK)

# Scales (floats, never ids): set on the creature or the spawned object.
PORTAL_SCALE = 0.35             # a portal creature's object scale (0.3 to 0.4); the Mazj pair under players 0.3
BURIED_HAMMER_SCALE = 5.0       # the hammer object's scale (4 to 6 in play)

# --- Shipped (patch-M and the working copy) ---------------------------------------------------------------------------

SV_FLAME_ZONE_6 = 90900         # Liquid Fire 6 yd State (shipped): the pool, the trap, the coal, the standard
SV_FLAME_ZONE_8 = 90508         # Flame Zone 8 yd State
SV_FLAME_ZONE_10 = 90507        # Flame Zone 10 yd State
SV_GROUNDCRACK = 90651          # groundcrack_fire_state x0.35 (10.3 yd)
SV_RING_OF_FIRE_12 = 90616      # FlameCircleEffect 12 yd radius State
SV_PORTAL_RED_SHIPPED = 90658   # Spell Portal Large Red x0.4 State (Blackrock Depths): the red portal on a stalker
SV_CHAIN_HEAT = 94013           # Dire Maul "Chain Heat": the Scourge Hook channel on chain 344 (Beam_FireRed, w0.7)
SV_EMBERS = 90810               # Stratholme embers State
SV_ODYN_RING_ORANGE = 90613     # Odyn runic brand rings: orange, yellow, purple (the brand marker under a bearer)
SV_ODYN_RING_YELLOW = 90614
SV_ODYN_RING_PURPLE = 90657
SV_FIRE_NOVA_SMALL = 94143      # Razorfen Downs FireNova ring x0.45 (10.4 yd)
SV_BREATH_SMALL = 94004         # shipped dragonflamebreath x0.12
SV_METEOR_IMPACT_SHIPPED = 90003    # mage_meteor_missile impact State
CDI_METEOR_SHIPPED = 90003      # mage_meteor_missile
CDI_ARCANE_DISC = 90871         # target_arcane_state_projected (9.6 yd quad): the Force spear ground
CDI_FIRE_DISC = 90874           # target_fire_state_projected (fire marker)

# The invisible stalker skin every kit helper wears.
CDI_INVISIBLE_STALKER = 11686

# ===== LUC Lucifron, his Flamewaker party, the Molten Giant and Lava Spawn adds =====

LUC_SV_CURSE = 824                  # Lucifron's Curse and Impending Doom: one shadow hand glow for both (alt SV 183)
LUC_SV_CURSE_ALT = 183
LUC_SV_DOOM = 5019                  # Curse of Doom aura: its own State
LUC_SV_DOOM_ALT = 183
LUC_SV_ENRAGE = 5301                # Enrage, +25%: BloodLust hands and BeastRage head State
LUC_SV_CHARGE = 867                 # Charge rush: ChargeTrail and dust
LUC_SV_LEAP = 11441                 # Heroic Leap: the cast; the 8 yd warning is a BM red disc under the leap point
LUC_SV_LEAP_TRAIL = 29
LUC_SV_THUNDER_CLAP = 145           # Thunder Clap cast (alt: a BM ring 8)
LUC_SV_FLAMESTRIKE = SV_FLAME_ZONE_8    # Flamestrike 8 yd, 8 sec ground: BM disc + FlameZone (10383 is one-shot-prone)
LUC_SV_FLAMESTRIKE_ALT = 10383
LUC_SV_HEAL = 135                   # Heal (holy hand glow)
LUC_SV_RENEW = 280                  # Renew (has a State)
LUC_SV_GREATER_HEAL = 57
LUC_SV_AMBUSH = 155
LUC_SV_CHEAP_SHOT = 266             # the stun swirl
LUC_SV_SHADOW_SHOCK = 4209
LUC_SV_MIND_CONTROL = 137           # Mind Control
LUC_SV_KNEEL = 14427                # the Kneel State (anim 115 only, no model)
LUC_SV_SMASH_SHAKE = 5559           # Molten Giant Smash: anim and shake only; the BM red disc 10 yd is the read
LUC_SV_SMASH_SHAKE_ALT = 2643
LUC_SV_KNOCK_AWAY = 2069            # DecisiveStrike impact
LUC_SV_LAVA_SPAWN = 33              # Lava Spawn spawn and Split: fire hands, Immolate State, a channel
LUC_SV_SOUL_BURN = 46               # fire hands cast
LUC_SV_FLAME_PATCH = 10483          # Molten Path ground fire (archimonde_fire x0.75, per step)
LUC_SV_FLAME_PATCH_ALT = SV_FLAME_ZONE_6
LUC_SV_NOVA = 963                   # Flame Imp nova (FireNova_Area cast)
LUC_SV_NOVA_AREA = 5442             # the instant area of the nova chorus
LUC_CDI_BODY = 13031                # Lucifron: Salamander black x3 (model info 3 / 4.5)
LUC_CDI_FLAME_ADD = 12030           # Flamewaker Priest and the party: Salamander red x2

# ===== MAG Magmadar and his Core Hounds =====

MAG_SV_BOMB_STATE = 11840           # Lava Bomb mark: Living Bomb State (SV 5300 is a hand glow and a missile)
MAG_SV_BOMB_STATE_ALT = 3479        # Mark of Flames State
MAG_SV_POOL = SV_FLAME_ZONE_6       # the 4 yd pool: FlameZone 6 yd under a BM disc (GO 177704's smoke has no mesh)
MAG_GODI_POOL_SMOKE_ALT = 4452      # StratholmeFireSmokeEmberM particles only: the smoke, not the pool
MAG_SV_FRENZY = 5301                # Frenzy: as the Lucifron Enrage
MAG_SV_BREATH = 4062                # Lava Breath: dragonflamebreath180 on the Breath slot at scale 1 (about 70 yd)
MAG_SV_BREATH_ALT = SV_BREATH_SMALL
MAG_SV_NOVA = 5442                  # pool detonation, chain reaction, stand-up: FireNova_Area instant area
MAG_SV_NOVA_ALT = SV_FIRE_NOVA_SMALL
MAG_SV_SCORCHED = 4500              # Scorched and Magma Spit stacks: the Immolate State (2519 and 4059 are one-shots)
MAG_SV_SPIT_STACKS = 4500
MAG_SV_FEAR = 5299                  # Panic windup: Fear head and base State
MAG_SV_FEAR_STATE = 336             # the Fear State of the flight
MAG_SV_FUSE = 5360                  # Fear lights the fuse: hand glows, Fire_ImpactDD_High and a missile
MAG_SV_SURGE = 3783                 # Surge charge: ChargeTrail, dust and a stun swirl impact
# Core Hound plays dead and stands up: the nova on the stand-up (the lie-down is the anim)
MAG_SV_STAND_UP = 5442
MAG_CDI_BODY = 10193                # Magmadar (the live template's display; model info exists)
MAG_CDI_HOUND = 11997               # Core Hound: FelBeast red-black x1.5 (model info 0.525 / 6)
MAG_CDI_ANCIENT_HOUND = 12189       # Ancient Core Hound: FelBeast x2.0 (0.7 / 8)

# ===== GEH Gehennas =====

GEH_SV_CURSE = 561                  # Gehennas' Curse and Brand of Mohn: shadow hand glows, cast and aura
GEH_SV_HEAL_REDUCTION = 561         # no separate look (the green poison impacts 5100 and 19 are the wrong theme)
GEH_SV_BURN_OFF = 5442              # fire burns off the stacks: a nova on the player
GEH_SV_FIREFALL = SV_FLAME_ZONE_8   # Rain of Fire 10 yd: a BM red disc, then this fire State as the fall
GEH_SV_FIREFALL_ALT = 10383         # the stock Flamestrike area
GEH_SV_VOLLEY = 2318                # Shadow Bolt volley: shadow hands
GEH_SV_BOLT = 64                    # the bolt: missile
GEH_SV_FIST = 322                   # Fist of Ragnaros: FistOfJustice cast, a stun swirl, a BM red disc 8
GEH_SV_MELEE_IMPACTS = (219, 406, 39)   # Sunder Armor and Strike: stock melee impacts
GEH_SV_CURSE_REMOVAL = (186, 187)   # holy and nature flashes
GEH_SV_DROUGHT = 561                # The Drought (no heal): the curse look cast on all (SV 39 is a melee impact)
GEH_SV_TREMOR_SHAKE = 2643          # Massive Tremor 13 yd: anim and shake only; the BM red disc 13 yd is the read
GEH_SV_TREMOR_SHAKE_ALT = 5559
GEH_CDI_BODY = 13030                # Gehennas: Salamander dark red x3

# ===== GAR Garr and the Firesworn =====

GAR_SV_SWELL = 5301                 # The Call, a Firesworn swells, Frenzy stacks: BloodLust State (5319 is a one-shot)
GAR_SV_SWELL_ALT = 108
GAR_SV_FRENZY = 5301
GAR_SV_CHAIN = SV_CHAIN_HEAT        # the beam from a Firesworn to Garr (12655 is a purple Lifetap)
GAR_SV_SELF_DESTRUCT = 11642        # Self Destruct channel: Drain Power (fire base); 1463 reads as a puff
GAR_SV_ERUPT = 889                  # Eruption 15 yd and Massive Eruption: Bomb_ExplosionA, MoltenBlast, instant area
GAR_SV_KNEEL = 14427
GAR_SV_CRACKED = SV_CRACKED         # Cracked: the ground crack State on his base (785 is a shadow curse head cast)
GAR_SV_CRACKED_H = SV_CRACKED_H
GAR_SV_CRACKED_ALT = 774            # Skin of Rock State
GAR_SV_CRACKED_ALT2 = 3479          # Mark of Flames State
GAR_SV_SHACKLE = 5307               # Magma Shackles: slow impact and State
GAR_SV_ANTIMAGIC_PULSE = 5306       # Dispel_Low base
GAR_SV_SEPARATION_ANXIETY = 47      # BeastRage head, BloodLust hands
GAR_SV_QUICKENING = 7870            # player bloodlust State
GAR_SV_SPAWN = 33                   # Reforged spawn
GAR_CDI_BODY = 12110                # ElementalEarth RockElementalSkinBlack x3
GAR_CDI_FIRESWORN = 5781            # the Firesworn: Lava Elemental

# ===== SHA Shazzrah and his portals =====

SHA_CDI_PORTAL_BLUE = CDI_PORTAL_BLUE       # minted: the stock 3595 / 3593 / ... ARE EFFECT ids (see the docstring)
SHA_CDI_PORTAL_GOLD = CDI_PORTAL_GOLD
SHA_CDI_PORTAL_RED = CDI_PORTAL_RED
SHA_CDI_PORTAL_GREEN = CDI_PORTAL_GREEN
SHA_CDI_PORTAL_PURPLE = CDI_PORTAL_PURPLE
SHA_CDI_PORTAL_ALL = (CDI_PORTAL_BLUE, CDI_PORTAL_GOLD, CDI_PORTAL_RED, CDI_PORTAL_GREEN, CDI_PORTAL_PURPLE)
SHA_CDI_PORTAL_STOCK_ALT = (22742, 28287)   # the stock Purple x3 and Green x1 displays
SHA_GODI_PORTAL_BLUE_ALT = 9030             # the small particle portal objects: blue
SHA_GODI_PORTAL_GOLD_ALT = 9010             # and yellow
SHA_SV_PORTAL_BLUE = SV_PORTAL_BLUE         # the standing-portal States for a stalker
SHA_SV_PORTAL_GOLD = SV_PORTAL_GOLD
SHA_SV_PORTAL_GREEN = SV_PORTAL_GREEN
SHA_SV_PORTAL_PURPLE = SV_PORTAL_PURPLE
SHA_SV_PORTAL_RED = SV_PORTAL_RED_SHIPPED
SHA_SV_BEAM = 9204                  # Torrent into a portal: Arcane Beam (a beam kit; 262 is a hands glow)
SHA_SV_EXPLOSION = 965              # Arcane Explosion cast: arcane hands and a nova
SHA_SV_GATE = 681                   # Gate of Shazzrah and Twin Teleport: vanish and appear
SHA_SV_ORB_MISSILE = 269            # Arcane Orb
SHA_SV_ORB_IMPACT = 9947
SHA_SV_COUNTERSPELL = 239
SHA_SV_CURSE = 969                  # Shazzrah's Curse State
SHA_SV_MAGIC_GROUNDING = 970        # ward State
SHA_CDI_BODY = 13032                # Salamander blue x3 (model info 3 / 4.5)

# ===== GED Baron Geddon =====

# Living Bomb aura: CycloneFire State on the carrier, and the Brand of Zeth (no jump)
GED_SV_BOMB = 11840
GED_SV_EXPLOSION = 5679             # Uber chest impact, FireNova_Area, instant area
GED_SV_JUMP = 67                    # the bomb's jump to the next carrier: Fireball missile
GED_SV_JUMP_ALT = 15674             # the firebomb missile (scale 2)
GED_SV_SCORCHED = 764               # Scorched, Ignite Mana, Seared: Ignite (an Immolate State); 46 is a cast glow
GED_SV_INFERNO = 781                # Inferno root: HellFire impact
GED_SV_INFERNO_PULSE = 5728
GED_SV_ARMAGEDDON = 5419            # Armageddon shake and area
GED_SV_ARMAGEDDON_NOVA = 4486       # FireNova_Area
GED_SV_LAVA_BREATH = 4062           # the Lava Wave cast (the flood itself is the floor tile below)
GED_SV_LAVA_FLOOR = SV_LAVA_FLOOR_17    # the lava floor tile, 20 sec (Rain of Fire's area is empty)
GED_SV_LAVA_FLOOR_SMALL = SV_LAVA_FLOOR_12
GED_SV_LAVA_FLOOR_ALT = SV_FLAME_ZONE_10
GED_SV_LAVA_FLOOR_ALT2 = SV_GROUNDCRACK
GED_CDI_BODY = 12129                # FireElemental x4

# ===== SUL Sulfuron Harbinger, his flamewakers and the Flame Spears =====

SUL_CDI_SPEAR = 24931               # Harpoon_Fire_Missile as a creature display (unused: the flight is SV 5421)
SUL_CDI_STANDARD = CDI_STANDARD_SPEAR   # the standing spear with a hit box: the Standard a player clicks to pull out
SUL_SV_SPEAR = 5421                 # Flame Spear flight: FireBolt_Missile_Low and a FireNova impact
SUL_SV_SPEAR_ALT = 12968            # the stock harpoon missile (a bigger spear)
# the spear returns: the same missile aimed at the flamewaker (15860 is a blood puff)
SUL_SV_SPEAR_RETURN = 5421
SUL_GODI_SPEAR_ALT = 5994           # G_KruskSpear
SUL_GODI_SPEAR_ALT2 = 2067          # skullspear01
SUL_SV_STANDARD_FIRE = SV_FLAME_ZONE_8      # the Standard's burning ground 10 yd (10383 is one-shot-prone)
SUL_SV_STANDARD_FIRE_ALT = SV_FLAME_ZONE_10
SUL_SV_INSPIRE = 290                # hand glows and FireWard State
SUL_SV_RALLYING_SHOUT = 210
SUL_SV_HAND = 5420                  # Hand of Ragnaros and the Force knockback: fire hands and an impact
SUL_SV_SHADOW_WORD_PAIN = 71
SUL_SV_DARK_MENDING = 27
SUL_SV_SHADOW = 8680                # the heroic Shadow spear: DeathBolt missile
SUL_SV_SHADOW_GROUND = 9735         # the heroic Shadow standard: DeathAndDecay_Area_Runes
SUL_SV_FORCE_SPEAR = 5421           # the heroic Force spear: the Flame Spear missile (8855 has no missile)
SUL_SV_FORCE_SPEAR_ALT = 12968
SUL_CDI_FORCE_GROUND = CDI_ARCANE_DISC  # the Force spear's ground: the arcane disc quad (alt: a BM white disc)
SUL_CDI_BODY = 13030                # Salamander dark red x3 (model info exists)

# ===== GOL Golemagg and the Core Hounds =====

# Molten state and Overheated stacks: the Immolate State on his base (7757 is a flash)
GOL_SV_MOLTEN = 4500
GOL_SV_MOLTEN_ALT = 11840
GOL_SV_MOLTEN_ALT2 = 3479
GOL_SV_OVERHEATED = 4500
GOL_SV_CRUSTED = 774                # Crusted: Skin of Rock (a persistent dust puff on every attachment)
GOL_SV_SPLASH = 3221                # Magma Splash: a BM red disc 3 yd, then this impact (alt SV 22)
GOL_SV_SPLASH_ALT = 22
GOL_SV_EARTHQUAKE_SHAKE = 5424      # Earthquake 18 yd: anim, shake and a stun swirl; the BM ring 18 yd is the read
GOL_SV_EARTHQUAKE_SHAKE_ALT = 2643
GOL_SV_CHAIN = SV_CHAIN_HEAT        # the chain, taut and burning (the slack bloodbolt 7761 is red, not a chain)
GOL_SV_CHAIN_ALT = 11556            # Flamethrower (chain 344)
GOL_SV_CHAIN_ALT2 = 10162           # chain 324
GOL_SV_CHAIN_SLOW = 5307            # the taut chain's Magma Shackles slow impact
GOL_SV_TRUST = 5726                 # Trust: BloodLust State hands
GOL_SV_REFUSE_DOG = 280             # Refuses to die: Renew on the dog (SV 0 on the stock spell)
GOL_SV_REFUSE_WOUND = 3221          # and the wound on Golemagg
GOL_SV_REFUSE_ALT = 5442
GOL_SV_CRUST_BREAK = 5679           # the cracked crust breaks: the Explosion impact (1305 and 8129 are shadow glows)
GOL_SV_SIC = 3239                   # the Sic mark: HuntersMark head, chest impact, State
GOL_SV_MANGLE = 372
GOL_SV_PYROBLAST = 5439
GOL_CDI_BODY = 11986                # MountainGiant x3
GOL_CDI_HOUND = 11997               # FelBeast red-black x1.5
GOL_CDI_HOUND_LARGE = 12189         # FelBeast x2.0

# ===== MAJ Majordomo Executus, the wings and his guards =====

MAJ_SV_SHIELD_WHITE = 784           # white wing shield: PW:S bubble State
MAJ_SV_SHIELD_WHITE_ALT = 2476
MAJ_SV_SHIELD_PURPLE = 13991        # purple wing shield: the shadowshield State
MAJ_SV_SHIELD_PURPLE_ALT = 9631
MAJ_SV_SHIELD_PURPLE_ALT2 = 343
MAJ_SV_TELEPORT = 5305              # teleport into the coals: fire hands and a FlameStrike base impact
# the Hot Coal burn on the ground (795 is a one-shot; GO 178164's display is invisible)
MAJ_SV_COAL = SV_FLAME_ZONE_6
MAJ_GODI_COAL_ALT = 2470            # HOTCOALS (GO 177000, 20 yd)
MAJ_SV_COAL_CARRIED = 3479          # carried coal: FireWard chest impact and State
MAJ_SV_COAL_CARRIED_ALT = 6505
MAJ_SV_BURNED_GUARD = 764           # Ignite, the burned guard and the raid-wide Ignite: Immolate State
MAJ_SV_CHARGE = 867
MAJ_SV_THUNDER_CLAP = 145
# the Flame Strike circle: a BM red disc 4 yd and this State (10383 is one-shot-prone)
MAJ_SV_FLAME_STRIKE = SV_FLAME_ZONE_6
MAJ_SV_FIREBALL = 67
MAJ_SV_SHADOW_STEP = 8262           # shadowsteps_fx
MAJ_SV_SHADOW_STEP_AREA = 6628      # the instant area
MAJ_SV_SHADOW_BOLT_VOLLEY = 2318
MAJ_SV_WARD = 154                   # Ward: the gold bubble (9906 / SV 1743 is a Fear State head, wrong)
MAJ_SV_HOLY_FIRE = 3400
MAJ_SV_RENEW = 280
MAJ_SV_ENLARGE = 280                # the Champion's enlarge: the scale growth is the look; Renew is the cast flash
MAJ_SV_ENCOURAGEMENT = 343          # shadow ward glows
# missile (deathbolt) and the shadow nova area; the BM purple disc 6 yd is the warning
MAJ_SV_SHADOW_CRASH = 12835
MAJ_SV_SHADOW_CRASH_CAST = 12834
MAJ_SV_WHIRL = 8182                 # Whirlwind_State_Base
MAJ_SV_HOLY_NOVA = 3643             # Holy Nova (alt: a BM white ring 10 yd)
MAJ_CDI_CASTER = 12391              # Flame Caster: Salamander red x2.5 (model info INSERTed by the V rev: 2.5 / 3.75)
MAJ_CDI_WEAVER = 29538              # Shadow Weaver: Salamander black x2.0 (model info INSERTed: 2.0 / 3.0)
MAJ_CDI_CASTER_ALT = 12030          # red x2
MAJ_CDI_WEAVER_ALT = 13032          # blue x3
MAJ_CDI_ELITE = 12002               # Flamewaker Elite: Salamander red x3
MAJ_CDI_HEALER = 13029              # Flamewaker Healer: dark red x2
MAJ_CDI_BODY = 12029                # Salamander black x4

# ===== RAG Ragnaros, the Sons of Flame and the seven runes =====

RAG_CDI_BODY = 11121                # Ragnaros (model info 1 / 20; the Ascension ragnaros3 model is not used, ruling 97)
RAG_CDI_METEOR = 22814              # the Living Meteor body: Meteor_Ball_Missile x2 (model info UPDATEd: 1.5 / 2.0)
RAG_CDI_METEOR_ALT = CDI_METEOR_SHIPPED
RAG_SV_METEOR_FALL = 7479           # the fall: Meteor_Impact_Base, 8.7 x 12.5 x 23.4 yd (too large for the 8 yd touch)
RAG_SV_METEOR_MISSILE = 15674       # the fall's missile: firebomb
RAG_SV_METEOR_ALT = SV_METEOR_IMPACT_SHIPPED
RAG_SV_METEOR_TRAIL = SV_METEOR_TRAIL
RAG_SV_METEOR_TOUCH = 5442          # the touch burst, 8 yd (7479 is for the fall only); a BM red disc 8 yd under it
RAG_SV_METEOR_TOUCH_ALT = SV_FIRE_NOVA_SMALL
RAG_SV_HAMMER_GLOW = SV_HAMMER_GLOW
RAG_SV_HAMMER_GLOW_ALT = 4500
# the buried Sulfuras object (the +20% window; 289 and 13185 are one-shots)
RAG_GODI_HAMMER = GODI_BURIED_SULFURAS
RAG_GODI_HAMMER_FALLBACK = GODI_BURIED_SULFURAS_STOCK
RAG_CDI_HAMMER = CDI_BURIED_SULFURAS            # the same model as a creature
RAG_SV_SMASH_MARK = 3239            # Smash mark: Hunter's Mark
RAG_SV_SMASH_MARK_ALT = 3479        # Mark of Flames
RAG_SV_SMASH_IMPACT = 5679          # Smash 10 yd: a BM red disc for the warning, then this (12734 and 7436 are shakes)
RAG_SV_WAVE_EMBERS = SV_EMBERS      # Lava Waves: a BM line 8 yd wide and the embers (33804 is a hand glow)
RAG_SV_TRAP = SV_FLAME_ZONE_6       # Magma Trap armed: FlameZone 6 yd (13797 / SV 4500 is a unit Immolate State)
RAG_SV_TRAP_RING = SV_RING_OF_FIRE_12
RAG_SV_TRAP_ALT = SV_GROUNDCRACK
RAG_SV_TRAP_BURST = 10389           # the trap triggers: FireDD chest impact, Flamestrike_Impact_Base area
RAG_SV_WRATH = 143                  # Wrath of Ragnaros circle: the stock impact and a BM red disc 6 yd
RAG_SV_HAND = 5420                  # Hand of Ragnaros and the throws: fire hands and an impact; a BM red disc 15 yd
RAG_SV_BURNING_WOUND = 4500         # Burning Wound: the Immolate State (a persistent aura)
RAG_SV_BURNING_WOUND_ALT = 11840
RAG_SV_SONS_RISE = 5442             # the Sons rise: the nova (19774 / SV 5419 is the Armageddon impact)
RAG_SV_SUPERNOVA = 14908            # FireNova_State
RAG_SV_SUPERNOVA_NOVA = 963
RAG_SV_WALL = (SV_WALL_NEAR, SV_WALL_MIDDLE, SV_WALL_FAR)   # Engulfing Flames burning: ring rungs at 30 / 48 / 60 yd
RAG_SV_WALL_ALT = SV_FLAME_ZONE_8   # a ring of FlameZone stalkers
RAG_SV_SEED = 11840                 # Molten Seeds: the Living Bomb State (27243 is a shadow Seed of Corruption)
RAG_SV_SEED_BURST = 5679
RAG_SV_MOLTEN_ELEMENTAL = 11520     # MoltenBlast x2 impact and missile
RAG_SV_MAGMA_BLAST = 5721
RAG_SV_RUNE_BROKEN = 3479           # a rune broken, the vulnerability: Mark of Flames State
RAG_SV_LIVING_FLAME = 733           # Living Flame pulse (alt SV 7306)
RAG_SV_LIVING_FLAME_ALT = 7306
# hard mode "runes burn": the FlameCircle emitter on a stalker (6045 is a drinking anim)
RAG_GODI_RUNE_FIRE = 410
RAG_SV_RUNE_FIRE_ALT = SV_ODYN_RING_ORANGE
RAG_SV_SEVEN_BRAND = SV_ODYN_RING_PURPLE    # the Brand of Mazj marker ring (purple), shown on the runes' bearers

# ===== TRK The twelve trash kits (Part 1b) =====

TRK_SV_GIANT_SMASH_SHAKE = 5559     # Molten Giant Meteor Fists: anim and shake; a BM red disc 10 yd is the read
TRK_SV_FIRELORD_SPAWN = 33          # Firelord Lava Spawn
TRK_SV_ANNIHILATOR_PATH = 10483     # Lava Annihilator Molten Path
TRK_SV_IMP_NOVA = 963               # Flame Imp nova chorus
TRK_SV_IMP_NOVA_AREA = 5442
TRK_SV_HOUND_DIES = 5442            # Core Hound pack dies and rises: an anim and the nova (Play Dead is SV 0)
TRK_SV_SURGE = 3783                 # Lava Surger Surge
TRK_SV_TREMOR_SHAKE = 2643          # Molten Destroyer Tremor 13 yd: a BM red disc 13 yd carries the read
TRK_SV_FIRE_BLOSSOM = 5360          # Firewalker Fire Blossom: the rooted channel (missile 503)

# ===== BRAND The seven brands (Part 1b) =====

BRAND_SV_KRESS_POOL = SV_FLAME_ZONE_6       # Kress: a pool (with a BM disc)
BRAND_SV_MOHN_CURSE = 561                   # Mohn: the curse
BRAND_SV_BLAZ_SPAWN = 33                    # Blaz: a Firesworn rises (and the chain)
BRAND_SV_BLAZ_CHAIN = SV_CHAIN_HEAT
BRAND_CDI_MAZJ_PORTAL_BLUE = CDI_PORTAL_BLUE    # Mazj: a portal pair at two players, blue and gold
BRAND_CDI_MAZJ_PORTAL_GOLD = CDI_PORTAL_GOLD
BRAND_SV_ZETH_BOMB = 11840                  # Zeth: Living Bomb (its own spell id, never the Geddon bomb's, rule 12)
BRAND_SV_KORO_SPEAR = 5421                  # Koro: spear and standard
BRAND_CDI_KORO_SPEAR = 24931               # the harpoon display (0 / 0 info, 20 yd long: not the standard)
BRAND_CDI_KORO_STANDARD = CDI_STANDARD_SPEAR    # the planted standard: 5 yd tall, clickable (collision, info 0.5 / 1.5)
BRAND_SV_KORO_STANDARD = SV_FLAME_ZONE_6
BRAND_SV_THERI_CHAIN = SV_CHAIN_HEAT        # Theri: the burning chain between two players (alt Flamethrower 11556)
BRAND_SV_THERI_CHAIN_ALT = 11556
BRAND_SV_MARKER_ORANGE = SV_ODYN_RING_ORANGE    # the ring marker under a bearer: orange, yellow, purple (3 of 7 colors)
BRAND_SV_MARKER_YELLOW = SV_ODYN_RING_YELLOW
BRAND_SV_MARKER_PURPLE = SV_ODYN_RING_PURPLE

# ===== RUNE The seven runes and the brand chest (Part 1b) =====

RUNE_GODI_SLABS = (2670, 2671, 2672, 2673, 2771, 2772, 2773)    # DarkIronDwarfRune_A..G (GO 176951-176957)
# FlameCircle (GO 178187-178193): "burning"; the stock circle despawns on a douse
RUNE_GODI_CIRCLE = 410
RUNE_GODI_CHEST = 51                        # TitanChest (Cache of the Firelord, GO 179703)
RUNE_GODI_CHEST_ALT = 10                    # Chest01

# --- Classification (the patch script and the test read these) --------------------------------------------------------

BOSS_CODES = {
    "LUC": "Lucifron", "MAG": "Magmadar", "GEH": "Gehennas", "GAR": "Garr", "SHA": "Shazzrah", "GED": "Baron Geddon",
    "SUL": "Sulfuron Harbinger", "GOL": "Golemagg", "MAJ": "Majordomo Executus", "RAG": "Ragnaros", "TRK": "Trash kits",
    "BRAND": "Brands", "RUNE": "Runes and chest",
}


def _wired() -> dict[str, object]:
    """Every id constant a boss code or a top-level SV_ / CDI_ / GODI_ names (an int or a tuple of ints), by name."""
    prefixes = (*(f"{code}_" for code in BOSS_CODES), "SV_", "CDI_", "GODI_")
    return {name: value for name, value in globals().items()
            if name.startswith(prefixes) and (type(value) is int or (type(value) is tuple and value
                                                                      and all(type(v) is int for v in value)))}


def _kind(name: str) -> str:
    """'sv', 'cdi' or 'godi' by the kind token of a constant's name."""
    tokens = name.split("_")
    kinds = [t for t in tokens if t in ("SV", "CDI", "GODI")]
    if len(kinds) != 1:
        raise ValueError(f"{name}: needs exactly one SV / CDI / GODI token")
    return kinds[0].lower()


def _ids(kind: str) -> set[int]:
    out: set[int] = set()
    for name, value in _wired().items():
        if _kind(name) == kind:
            out |= set(value) if isinstance(value, tuple) else {value}
    return out


# Every id above by table, split by owner: minted here, shipped by an earlier build (90000 and up, SV 94013 included),
# stock.
WIRED_SPELL_VISUALS = frozenset(_ids("sv"))
WIRED_CREATURE_DISPLAYS = frozenset(_ids("cdi"))
WIRED_GAMEOBJECT_DISPLAYS = frozenset(_ids("godi"))
SHIPPED_SPELL_VISUALS = tuple(sorted(
    v for v in WIRED_SPELL_VISUALS if v >= 90000 and v not in MINTED_SPELL_VISUALS))
SHIPPED_CREATURE_DISPLAYS = tuple(sorted(
    v for v in WIRED_CREATURE_DISPLAYS if v >= 90000 and v not in MINTED_CREATURE_DISPLAYS))
STOCK_SPELL_VISUALS = tuple(sorted(v for v in WIRED_SPELL_VISUALS if v < 90000))
STOCK_CREATURE_DISPLAYS = tuple(sorted(v for v in WIRED_CREATURE_DISPLAYS if v < 90000))
STOCK_GAMEOBJECT_DISPLAYS = tuple(sorted(v for v in WIRED_GAMEOBJECT_DISPLAYS if v < 90000))
