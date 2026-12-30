"""
Sunken Temple build, WP SUNK-V: the visual ids the encounter files use, one place (not loaded on its own: the leading
underscore keeps the package loader from treating it as a declaration file; boss files import it with
`from ._visuals import ...`, like `_common.py` and maraudon/_visuals.py). A boss WP asks for a change in its report;
nobody else edits this file.

Source: .agents/plans/sunken-temple-build/sunken-temple-build.VISUALS-REPORT.md (Part 1 per boss, Part 2 the new rows,
the "Per-boss id constants" list) and HANDOFF s3.3 and s3.10 with the user rulings of s10 (#17-#21 and s10: every WRONG
pick of the report is replaced). Ids, kits, mesh bounds and textures were read, nothing was rendered, so every look is
unconfirmed until seen in game (the designer-eye list of the V report).

Kinds of constant (as maraudon/_visuals.py):

- MINTED (client patch-M, by apps/dbc-tools/patch_sunken_temple_vfx_models.py): `SV_*` (94210-94226). They must equal
  the patch script's constants (lib/test_sunk_visuals.py pins it), all inside the reserved block of ids.yaml
  `sunken_temple` (94210-94259). No creature display and no game object display is minted (the block 90430-90439 stays
  spare); the only server row besides SpellVisual is the `creature_model_info` row of the stock CDI 12820.
- SHIPPED (already in patch-M or the working copy: earlier builds): `SHIPPED_*`.
- STOCK: ids that already exist in the 3.3.5 client. Nothing ships.
- TELEGRAPH MARKERS (kit displays 91000-93999) are not named here: the boss files use the mod-boss-mechanics registry
  kinds and `Color(...)`.
- BOSS-CODE names: DS Dreamscythe, WV Weaver, MH Morphaz and Hazzas, JO Jammal'an and Ogom, AV Avatar of Hakkar (and its
  Bloodkeepers), SH Shade of Eranikus (and the Dreamwalker, the whelps, the hard mode body), AT Atal'alarion (and the
  Defenders, the statues and the seals), QU quest NPCs and objects.

Prefixes tell the table of an id: `SV_` / `SHIPPED_` / `<boss code>_` are SpellVisual ids unless the name ends in `_CDI`
(creature display, any prefix), `_GODI` (game object display) or is listed in NOT_SPELL_VISUAL_NAMES (a screen effect).
Floats are scales and never ids. `*_ALT` are VR alternates (one-constant swaps if the playtest rejects the pick).

Looks that must NOT be wired as an id (VISUALS-REPORT flags 1-17; lib/test_sunk_visuals.py pins them): Slime Pool
66883, Gale 56861, Nightmare Cloud 71939, Nature's Fury 62589, Flame Patch 35383 (SV 8314), Chains of Kel'Thuzad 28410
(SV 7597), Blood Siphon 24324 (SV 7271), the stock Wing Buffet SV 4961, Holy Nova SV 3643 (a one-shot), Corrupted Blood
SV 7273, Waking Nightmare SV 336 and Sleep SV 87 as the stock rows, the stock Psychic Scream ring SV 247 (4.1 yd), the
stock Cave In SV 8455, Eranikus the Chained CDI 7804 (a Rabbit x0.01) and the Dreamwalker donor Wanderer CDI 181.

CHECKED AND LEFT OUT: the Eternal Slumber shell borrows BFD's 94118; Holy Strike and Devoured have no source (a buff
icon); Restless is a buff icon only; the Morphaz dream aura 219440 is a spell, never copied (it carries FLY). The Shield
Wall's front half is a BM cone marker (the kit's); AT_SHIELD_WALL is only its raising flash.

F-1e additions (stock rows only, no new SpellVisual minted): the eight Defender spells that had no look (AT_FRAILTY_BAR
to AT_FIREBOLT) and D6H's brood constants (SH_HM_*). Each pick is a stock row read from the working-copy SpellVisual and
SpellVisualKit tables, named for the stock spell that uses it. Bar looks are hands-only rows (no missile, no impact), so
a kickable bar shows the caster's hands and the landed spell carries the missile or the impact. Stock missile rows
(SV 64, 67) fly only when the spell has a Speed: see F1E-VISUALS-READY.

SCALES (read before wiring a display): `Unit::SetDisplayId(id, scale)` sets the OBJECT scale and the client multiplies
it by the display row's own CreatureModelScale. `creature_model_info` radius and reach are the values AT OBJECT SCALE 1
and include the display row's scale; the core multiplies them by the object scale. CDI 12820 is the DrakeSkin twin at
display scale 1.5 with alpha 128: Morphaz in the dream wears it at object scale MH_DREAM_BODY_SCALE (1.5 x 0.667 = 1.0
of the drake model, the size of his own display 7975); the shipped row for it is 2.25 / 4.5 (as CDI 7553).
"""

# --- Colors -----------------------------------------------------------------------------------------------------------

# BM marker colors (mod-boss-mechanics README "Colors").
MARKER_DEFAULT = "red"                  # what hurts
MARKER_GET_IN = "blue"                  # get-in: Soak, Stack
MARKER_LINGERING = "yellow"             # a lingering harmless zone
BM_COLORS = ("red", "yellow", "blue", "purple", "orange", "green", "teal", "white", "black")

# --- Minted (patch-M) -------------------------------------------------------------------------------------------------

# SpellVisual ids. The patch script has the rows (SpellVisual = Kit = EffectName = ModelAttach number where they
# have them).
SV_WING_BUFFET = 94210          # Wing Buffet: SV 4961 without its 18 yd golden healing ring (cast kit 13377)
SV_DREAM_LANCE = 94211          # Dream Lance: a thick green Banish-chest beam on chain 30 (a copy of SV 8940)
SV_DREAM_CLOUD = 94212          # Dream Cloud State: fog x0.9 (5 yd radius) and a Banish chest x1
SV_PSYCHIC_SCREAM = 94213       # Psychic Scream: SV 247 with its ring at x7.4 (15 yd radius), Fear State kept
SV_WAKING_NIGHTMARE = 94214     # Waking Nightmare: SV 336 cast kit only, red Nightmare_Impact_Base on the target
SV_TAIL_SWEEP = 94215           # Tail Sweep: SV 3879 with a DustCloud_Land impact
SV_SLEEP = 94216                # Sleep: the Zzz State alone (SV 87's State is the stun pose)
SV_GROUND_TREMOR = 94217        # Ground Tremor: SV 858 on anim 16 (TrollDire has no anim 32) plus a dust ring
SV_MARKERS = (94218, 94219, 94220, 94221, 94222, 94223)   # six Defender power markers: a feather above the head each
SV_ACID_GOO_4 = 94224           # green goo, 4 yd across (State)
SV_ACID_GOO_3 = 94225           # green goo, 6 yd across (State): the heroic Acid Pool's 3 yd radius
SV_ACID_BREATH = 94226          # Acid Breath lane: SV 2619 with the breath at x0.6
SV_HOLY_NOVA_ZONE = 94230       # Holy Nova's zone: the 6 yd holyzone as a PersistentAreaKit (a dynamic object's look)
SV_DRAIN_BLOOD = 94231          # Drain Blood: a red drip through the bar, then the red liquid breath (x0.5 on him)
MINTED_SPELL_VISUALS = (
    SV_WING_BUFFET, SV_DREAM_LANCE, SV_DREAM_CLOUD, SV_PSYCHIC_SCREAM, SV_WAKING_NIGHTMARE, SV_TAIL_SWEEP, SV_SLEEP,
    SV_GROUND_TREMOR, *SV_MARKERS, SV_ACID_GOO_4, SV_ACID_GOO_3, SV_ACID_BREATH,
    SV_HOLY_NOVA_ZONE, SV_DRAIN_BLOOD,
)

# Creature displays: none minted (90430-90439 stay spare). Game object displays: none.
MINTED_CREATURE_DISPLAYS = ()
MINTED_GAMEOBJECT_DISPLAYS = ()
# The one creature_model_info row the patch script's SQL ships (a stock display with a 0 radius row: RB-10).
MODEL_INFO_ROW_CDI = (12820,)

# --- Shipped (patch-M and the working copy) ---------------------------------------------------------------------------

SHIPPED_GOO_12_AREA = 90504             # green goo_flow_state, 12 yd across (Strat gut puddle rung)
SHIPPED_GOO_12_STATE = 90505            # the State form
SHIPPED_GOO_8_AREA = 90342              # green goo, 8 yd across (Deadmines stew puddle; never SV 14860, a 47.8 yd mesh)
SHIPPED_GOO_8_STATE = 90343
SHIPPED_MIST = (90558, 90559, 90560)    # Scarlet Monastery Dream Mist: fog for 6 / 9 / 12 yd
SHIPPED_FLAME_STATE = 90651             # BRD groundcrack_fire_state x0.35 (10.3 yd)
SHIPPED_FLAME_STATE_ALT = 90652         # FlameCircleEffect x0.64 (4.8 yd)
SHIPPED_FIRE_NOVA_RING = 94143          # Razorfen Downs FireNova ring x0.45 (10.4 yd)
SHIPPED_BOULDER = 90809                 # the Boulder missile x4
SHIPPED_BOULDER_ALT = 94186             # Maraudon boulder land (x2.25 + dust nova 13.7 yd)
SHIPPED_CAVE_IN = 94178                 # Maraudon lane dust: grounddust x1.5 State (13.8 yd)
SHIPPED_BREATH_ALT = 94052              # Wailing Caverns breath x2 (25 yd)
SHIPPED_SHELL = 94118                   # Blackfathom ShellShield_State_Base x2.7 (11.2 x 19.1 yd)
SHIPPED_RED_STATE = 90554               # ZG / Maraudon red plague aura State (2.7 yd)
SHIPPED_HOLY_ZONE = 90509               # holyzone State x1.2 (13 yd)
SHIPPED_HOLY_ZONE_ALT = (90510, 90511, 90512)   # larger holyzone rungs (90511 6 yd, 90512 8 yd)
SHIPPED_GOLD_TINT = 90803               # gold #FFD100 tint State
SHIPPED_PURPLE_TINT = 90804             # purple #B060FF
SHIPPED_MAGENTA_TINT = 90854            # #BA2CBA
SHIPPED_GREEN_TINT = 90812              # Jade green tint
SHIPPED_GRAY_TINT = 90956               # gray tint State
SHIPPED_RED_TINT = 94140                # red tint
SHIPPED_CHAINS = 90954                  # Stockade chains (the Bound alternate)
SHIPPED_SHELL_SMALL = 94050             # Wailing Caverns ShellShield_State_Base x0.6 (sized for a 4.4 yd turtle)
SHIPPED_SPELL_VISUALS = (
    SHIPPED_GOO_12_AREA, SHIPPED_GOO_12_STATE, SHIPPED_GOO_8_AREA, SHIPPED_GOO_8_STATE, *SHIPPED_MIST,
    SHIPPED_FLAME_STATE, SHIPPED_FLAME_STATE_ALT, SHIPPED_FIRE_NOVA_RING, SHIPPED_BOULDER, SHIPPED_BOULDER_ALT,
    SHIPPED_CAVE_IN, SHIPPED_BREATH_ALT, SHIPPED_SHELL, SHIPPED_RED_STATE, SHIPPED_HOLY_ZONE, *SHIPPED_HOLY_ZONE_ALT,
    SHIPPED_GOLD_TINT, SHIPPED_PURPLE_TINT, SHIPPED_MAGENTA_TINT, SHIPPED_GREEN_TINT, SHIPPED_GRAY_TINT,
    SHIPPED_RED_TINT, SHIPPED_CHAINS, SHIPPED_SHELL_SMALL,
)
SHIPPED_CREATURE_DISPLAYS = (90980,)    # Dire Maul's blood pool (10.08 x 9.94 yd flat)
SHIPPED_GAMEOBJECT_DISPLAYS = ()

# The invisible stalker skin every kit helper wears.
DISPLAY_INVISIBLE_STALKER = 11686

# ===== DS Dreamscythe (CDI 7553 drake x1.5: cast anims 51-54, Fly 135; Drake.mdx 10.9 x 11.2 x 8.2 yd at x1) =====

DS_BODY_CDI = 7553
DS_ACID_BATH_AREA = SHIPPED_GOO_12_AREA     # Slime Pool 66883 is WRONG (a stalker plus a 42 yd one-shot cloud)
DS_ACID_BATH_STATE = SHIPPED_GOO_12_STATE   # three stalkers along the 30 yd strip; the wired form
DS_ACID_BATH_ALT = SHIPPED_GOO_8_STATE      # the 8 yd tile
DS_ACID_POOL = SV_ACID_GOO_3                # the heroic Acid Pool (a 3 yd radius Circle)
DS_BREATH = 2619                            # Acid Breath: EN 2980 acidliquidbreath 17.6 x 9.6 yd; green tint State
DS_BREATH_ALT = SV_ACID_BREATH              # the x0.6 copy if creature scale 1.5 multiplies the breath (lane 7 x 15 yd)
DS_WING_BUFFET = SV_WING_BUFFET
DS_GUST = 9801                              # Gust of Wind: Cyclone_State 5.8 x 6.1 x 6.9 yd at the target's feet
DS_MIST_6, DS_MIST_9, DS_MIST_12 = SHIPPED_MIST     # the mist line: 2-3 stalkers across the 14 yd hall
DS_BLINK = 263                              # Driven Out teleport: blink_impact_chest 5 yd (alt Astral Recall 220)
DS_BLINK_ALT = 220

# ===== WV Weaver (CDI 6375 drake x1.15) =====

WV_BODY_CDI = 6375
WV_BEAM = 7859                              # the thin thread: chain 8 SoulBeam (green 0.25 wide) + Banish chest
WV_LANCE = SV_DREAM_LANCE                   # Nature's Fury 62589 is WRONG (a missile); alt stock SV 8940
WV_LANCE_ALT = 8940
WV_SPIT_AREA = SHIPPED_GOO_8_AREA           # the spit pool, 4 yd radius
WV_SPIT_STATE = SHIPPED_GOO_8_STATE
WV_WING_BUFFET = SV_WING_BUFFET

# ===== MH Morphaz and Hazzas (CDI 7975 x1.0 and 9584 x1.3) =====

MH_MORPHAZ_CDI = 7975
MH_HAZZAS_CDI = 9584
MH_DREAM_BODY_CDI = 12820                   # the translucent drake twin (x1.5, alpha 128)
MH_DREAM_BODY_SCALE = 0.667                 # object scale for Morphaz's own size (a float, not an id)
MH_DREAM_STATE = 14991                      # Dreaming: greenghost State (visual only: the aura carries FLY)
MH_LUCID = 15011                            # Lucid Dreaming cast: Banish_Chest x2 9 x 11 yd + fog x1.5 16 yd
MH_LUCID_ALT = SV_DREAM_CLOUD               # the 5 yd cloud
MH_SCREEN_EFFECT_LIT = 382                  # ScreenEffect of the lit ring (aura 260), 45% green
MH_SCREEN_EFFECT_ALT = 282                  # 80% green
MH_SCREEN_EFFECT_DARK = 123                 # dark 52%
MH_FLAME = SHIPPED_FLAME_STATE              # Flame Patch 35383 is WRONG (a 23 yd one-shot)
MH_FLAME_ALT = SHIPPED_FLAME_STATE_ALT
MH_BURST = SHIPPED_FIRE_NOVA_RING           # the 2 s fire burst
MH_CAVE_IN = SHIPPED_CAVE_IN                # stock Cave In 36240 / SV 8455 is a 4.6 yd puff
MH_ROCKS = SHIPPED_BOULDER                  # from a stalker 12 yd above the target
MH_ROCKS_ALT = SHIPPED_BOULDER_ALT
MH_BREATH = 7335                            # Corrupted Breath: acidcloudbreath 12.5 x 9.3 yd
MH_BREATH_ALT = SHIPPED_BREATH_ALT
MH_SHELL = SHIPPED_SHELL                    # Eternal Slumber on Morphaz (gap 6)
MH_WAKE = 58                                # Wake Up: Healing Touch impact
MH_WAKE_ALT = 7402                          # Moonbeam

# ===== JO Jammal'an and Ogom (CDI 6708 and 6709) =====

JO_JAMMALAN_CDI = 6708
JO_OGOM_CDI = 6709
JO_SMITE = 128
JO_NOVA_ZONE = SV_HOLY_NOVA_ZONE            # Holy Nova's zone is a dynamic object: it needs a PersistentAreaKit
JO_NOVA_ZONE_ALT = (SHIPPED_HOLY_ZONE, *SHIPPED_HOLY_ZONE_ALT)  # States: only for a stalker that wears them
JO_HOLY_FIRE = 3400                         # a 23 yd column one-shot, with the gold tint as the second visual
JO_HOLY_FIRE_TINT = SHIPPED_GOLD_TINT
JO_CURSE_OF_AGONY = 824
JO_DRAIN_SOUL = 12656                       # SoulFunnel, chain 723 purple
JO_CANNIBALIZE = 5724                       # the eating anim 203 (Maraudon's donor, theirs now)
JO_SHADOW_WORD_PAIN = 71
JO_PSYCHIC_SCREAM = SV_PSYCHIC_SCREAM       # the 15 yd ring; the copy carries the target Fear State
JO_PENANCE = 10980                          # channel hands only; no beam
JO_PENANCE_BOLT = 10982                     # Penance 47666: the holy bolt and its impact, one a player a pulse
JO_CONSECRATION = 5600                      # consecration_impact_base 23.2 yd (10 yd radius fits)
JO_DIVINE_STORM = 12006                     # 6.7 x 6.8 x 16.7 yd
JO_HAMMER_OF_JUSTICE = 322
JO_SHADOWFORM = 3619                        # Jammal'an's stage 2 shadow column
JO_OGOM_TINT = SHIPPED_GOLD_TINT            # Ogom's stage 2
JO_TINT_ALTS = (SHIPPED_PURPLE_TINT, SHIPPED_MAGENTA_TINT, SHIPPED_GREEN_TINT, SHIPPED_GRAY_TINT, SHIPPED_RED_TINT)

# ===== AV Avatar of Hakkar (CDI 8053 x2.5) and the Bloodkeepers (CDI 7829) =====

AV_BODY_CDI = 8053
AV_SHADE_CDI = 7690                         # the Shade of Hakkar (alpha 50) that becomes the Avatar
AV_BLOODKEEPER_CDI = 7829                   # WindSerpent black x1.5 (model info 1.5 / 1.5)
AV_POOL_CDI = 90980                         # blood quad 10.08 x 9.94 yd: object scale = radius / 5.04 [unverified]
AV_POOL_QUAD_HALF_YARDS = 5.04
AV_CARRIER = SHIPPED_RED_STATE              # Corrupted Blood's carrier marker (SV 7273 is a one-shot missile)
AV_CARRIER_ALT = 870                        # the enrage red tint
AV_DRAIN_BREATH = SV_DRAIN_BLOOD            # his bar and breath
AV_DRAIN_LINE = 12655                       # Drain Life 689: the beam (chain 719) to everyone he drinks
AV_SIPHON = 7269                            # visible drink beam (chain 8 + Banish chest); Blood Siphon SV 7271 has none
AV_SIPHON_ALT = 7270                        # the clean bloodbolt chest
AV_BLOOD_NOVA = 15283
AV_CURSE_OF_TONGUES = 339
AV_CAUSE_INSANITY = 137
AV_LASH = 808                               # anim 118 + shake only: the BM cone is the read
AV_START_OBJECT_GODI = 1327                 # Summon_Ritual at (-467.1, 276.6, -90.5); alts 7358, 4972
AV_START_OBJECT_ALT_GODI = (7358, 4972)
AV_FLAMES_GODI = 2570                       # G_BrazierTroll

# ===== SH Shade of Eranikus (CDI 7806 NorthrendDragon x0.8 alpha 126: anims 74 roar, 99-101 sleep, 180-182) =====

SH_BODY_CDI = 7806
SH_CLOUD = SV_DREAM_CLOUD                   # Dream Cloud 70876 is a 16 yd fog; the 5 yd radius copy
SH_NIGHTMARE = SV_WAKING_NIGHTMARE          # Waking Nightmare 66552 (SV 336) is a fear swirl
SH_ROAR = 4939                              # Bellowing Roar: anim 74 + shake 6
SH_TAIL_SWEEP = SV_TAIL_SWEEP
SH_SLEEP = SV_SLEEP                         # [unverified] stand state SLEEP on the Shade
SH_CORROSIVE_BREATH = 2619
SH_POISON_TINT = SHIPPED_GREEN_TINT         # Lethargic Poison: this tint plus the impact below
SH_POISON_IMPACT = 5100                     # Poison_Impact_Chest
SH_DREAMWALKER_CDI = 196                    # DragonSpawn blue (info 1.967 / 1.5) at x1.6-1.75
SH_DREAMWALKER_ALT_CDI = (2078, 363)        # Ent dead skin, red
SH_PERSONAL_NIGHTMARE_CDI = 10553           # Nightmare Phantasm x1.5 (model info 1.5 / 1.5)
SH_BROOD_CDI = 621                          # Nightmare Whelp (shared with the gear's Waking Nightmare helper 301386)
SH_HM_BODY_CDI = 2717                       # DragonSkin1Green alpha 255, the hard mode stage 2 solid body
SH_HM_BODY_SCALE = 0.8                      # a float, not an id
SH_FONT_GODI = 524                          # the Essence Font
SH_ALTAR_GODI = 2615                        # the Altar
# D6H Wake the Dreamer (shade_hard_mode.py): the brood's three stock displays and its three spell looks.
SH_HM_WYRMKIN_CDI = 7863                    # Nightmare Wyrmkin 5280's display (model info 1.5 / 1.5)
SH_HM_WANDERER_CDI = 181                    # Nightmare Wanderer 5283's display (not for the Dreamwalker)
SH_HM_SCALEBANE_CDI = 7903                  # Nightmare Scalebane 5277's display (model info 2.25 / 2.625)
SH_HM_LULL = 7982                           # the Lull bar: magic hands only (Polymorph Cast Visual); never SV 87
SH_HM_DRINK = 830                           # Drink the Dream: anim 61 and Food_HealEffect_Base, no prop (Deviate Fish)
SH_HM_DRINK_ALT = 101                       # Drink 430's own row: a tankard in the hand (a dragonspawn may show none)
SH_HM_CLEAVE = 219                          # Cleave's swing (Cleave_Cast_Base on anim 57) and chest impact

# ===== AT Atal'alarion (CDI 7873 TrollDire x2: anims 0, 1, 4, 5, 9, 10, 16 only) and the six Defenders =====

AT_BODY_CDI = 7873
AT_DEFENDER_CDI = (6698, 6699, 6700, 6701, 6702, 6707)  # TrollMale extended displays, alpha 128
AT_CHAIN = 12293                            # Spear Chain Beam: chain 667 Beam_ChainIron w0.88, about 50 yd
AT_BOUND = 1507                             # Shackle Undead (UnholyShackles_State_Base 5.1 yd)
AT_BOUND_ALT = SHIPPED_CHAINS
AT_ENRAGE = 870
AT_GROUND_TREMOR = SV_GROUND_TREMOR
AT_SWEEPING_SLAM = 2717                     # (the same number as CDI 2717; a different table)
AT_REND_FLESH = 110                         # anim 176 is absent on TrollDire; the lasting red marker is the read
AT_REND_MARK = SHIPPED_RED_STATE
AT_FRAILTY = 183
AT_CHAIN_LIGHTNING = 36                     # chain 743
AT_SHADOW_BOLT_VOLLEY = 2318
AT_HEALING_WARD = 135
AT_WARD_CDI = 2030                          # the Greater Healing Ward's creature display (model info 0.7 / 0.7)
AT_SKELETON_TOTEM_CDI = 2420                # Atal'ai Totem 8510
AT_SKELETON_CDI = 7555                      # Atal'ai Skeleton 8324 (model info 1 / 1.5)
AT_GUARDIAN_CDI = (1132, 4162, 4449)        # Hukku's Guardians and the stock kits
# The eight Defender spells that had no look (D8 224312, 224318, 224322-224326, 224328-224330). Stock rows only.
AT_FRAILTY_BAR = 4082                       # Zul'Lor's Frailty bar: shadow hands only (Crypt Scarabs' row; no impact)
AT_SHIELD_WALL = 345                        # Loro's Shield Wall: Shield Wall 871's flash, once at the pull
AT_SHIELD_WALL_ALT = SHIPPED_SHELL_SMALL    # a whole-body dome (not front only): an alt if the flash reads too little
AT_SHADOW_BOLT_BAR = 4082                   # Hukku's Shadow Bolt bar: the same shadow hands
AT_SHADOW_BOLT = 64                         # the landed bolt: Shadow Bolt 686's hands, missile and chest impact
AT_HEALING_WAVE_BAR = 5781                  # Mijan's Healing Wave bar: nature hands only (Summon Treant Allies' row)
AT_HEALING_WAVE = 2499                      # the landed heal: Restoration_Impact_Base only (Unsurpassed Vigor's row)
AT_RENEW = 280                              # Mijan's Renew: Renew 139's hands, chest burst and the Renew_Base State
AT_LASH = 792                               # the Succubus's Lash of Pain 7814: lash cast base, demon chest impact
AT_SEDUCTION = 2576                         # Seduction 6358: shadow hands, the State_Head hearts on the target
AT_FIREBOLT = 67                            # the Imp's Firebolt 3110: fire hands, missile, Molten Blast chest impact
AT_MARKERS = SV_MARKERS                     # six power markers (feathers; the weakest look, the playtest judges)
AT_STATUE_GLOW_GO = (148937, 148883)        # stock Atal'ai Light BIG / SMALL (GO entries)
AT_STATUE_GODI = 212                        # SerpentStatue02 (anim 0 only, no lit state)
AT_IDOL_GODI = 212
AT_SEAL_GODI = 5812                         # WarlockMountRitualCircle01, 13 yd flat (alt 7782 Nexus_Sigil_Blue 13.3 yd)
AT_SEAL_ALT_GODI = 7782

# ===== QU Quest NPCs and objects =====

QU_EXILE_CDI = 6590                         # Atal'ai Exile, reused (model info 0.306 / 1.5)
QU_TABLET_GODI = 403                        # the stock tablet (GO 37099; its map-109 copy 301630)

# Boss-code names (SpellVisual ids unless the name ends in _CDI or _GODI).
BOSS_CODES = {
    "DS": "Dreamscythe", "WV": "Weaver", "MH": "Morphaz and Hazzas", "JO": "Jammal'an and Ogom",
    "AV": "Avatar of Hakkar", "SH": "Shade of Eranikus", "AT": "Atal'alarion", "QU": "Quests",
}
# Names under a boss prefix that are not SpellVisual ids (the three screen effects).
NOT_SPELL_VISUAL_NAMES = frozenset({
    "MH_SCREEN_EFFECT_LIT", "MH_SCREEN_EFFECT_ALT", "MH_SCREEN_EFFECT_DARK",
})

# SpellVisual ids that sit in a tuple constant (the loop over names only sees plain ints).
_ALL_TUPLES = frozenset({*JO_TINT_ALTS, *AT_MARKERS, *JO_NOVA_ZONE_ALT})


def _boss_ints() -> dict[str, int]:
    prefixes = tuple(f"{code}_" for code in BOSS_CODES)
    return {name: value for name, value in globals().items()
            if name.startswith(prefixes) and type(value) is int and name not in NOT_SPELL_VISUAL_NAMES}


def _spell_visuals() -> set[int]:
    """Every SpellVisual id named above by a boss-code constant (an int constant whose name is not a display) plus the
    tuples of SpellVisual ids."""
    return {value for name, value in _boss_ints().items() if not name.endswith(("_CDI", "_GODI"))} | _ALL_TUPLES


# Every stock SpellVisual id above (the SpellVisual existence check): the boss-code constants minus minted and shipped.
STOCK_SPELL_VISUALS = tuple(sorted(_spell_visuals() - set(MINTED_SPELL_VISUALS) - set(SHIPPED_SPELL_VISUALS)))

_CREATURE_DISPLAYS = (
    {value for name, value in _boss_ints().items() if name.endswith("_CDI")}
    | {value for name, value in globals().items() if name.startswith("DISPLAY_") and type(value) is int}
    | set(AT_DEFENDER_CDI) | set(AT_GUARDIAN_CDI) | set(SH_DREAMWALKER_ALT_CDI)
)
STOCK_CREATURE_DISPLAYS = tuple(sorted(
    _CREATURE_DISPLAYS - set(MINTED_CREATURE_DISPLAYS) - set(SHIPPED_CREATURE_DISPLAYS)))
_GAMEOBJECT_DISPLAYS = (
    {value for name, value in _boss_ints().items() if name.endswith("_GODI")}
    | set(AV_START_OBJECT_ALT_GODI)
)
STOCK_GAMEOBJECT_DISPLAYS = tuple(sorted(_GAMEOBJECT_DISPLAYS - set(MINTED_GAMEOBJECT_DISPLAYS)))
