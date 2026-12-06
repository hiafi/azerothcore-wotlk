"""
Zul'Gurub build, WP V: the visual ids the ten boss files use, one place (not loaded on its own: the leading underscore
keeps the package loader from treating it as a declaration file; boss files import it with
`from ._visuals import ...`, like `_common.py` and uldaman/_visuals.py). A boss WP asks for a change in its report;
nobody else edits this file.

Source: .agents/plans/zul-gurub-build/zul-gurub-build.VISUALS-REPORT.md (Part 1 per boss, Part 2 new rows, the per-boss
id list) and handoff s3.10 with the user rulings of s10 (s7 ruled as recommended: #25 A the Spirit of Redemption model
CDI 16031 for Mandokir's ghost, by display with no form since KT-R, #26 A Cocoon CDI 16213 at 0.8 on Vehicle 531, #27 A
Snatch rooted with a blood chain and no vehicle, #28 A the cobra at display scale 2, Df-24 marker colors by floor, Df-25
the top picks, Df-26 model info rows).
Ids, kits, mesh bounds and textures were read, nothing was rendered, so every look is unconfirmed until seen in game.

Five kinds of constant:

- MINTED (client patch-M, by apps/dbc-tools/patch_zul_gurub_vfx_models.py): `SV_*` (90900-90905) and `DISPLAY_*`
  (90920-90929, CMD 90927 the void disc). They must equal the patch script's constants (lib/test_zul_gurub_vfx.py pins
  it), all inside the reserved blocks of ids.yaml `zul_gurub`. Every minted row has a `*_FALLBACK` (the stock or
  shipped look).
- SHIPPED (already in patch-M or the working copy: Stratholme / Scarlet Monastery / Blackrock / Zul'Farrak /
  Gnomeregan / the world bosses): nothing ships for them. Names start with `SHIPPED_`.
- STOCK: ids that already exist in the 3.3.5 client. Nothing ships and no id is minted.
- TELEGRAPH MARKERS (kit displays 91000-93999: the BM cones, discs, rings, lines) are not named here: the boss files use
  the mod-boss-mechanics registry kinds and `Color(...)`, never a display id. The color words are in "Colors" below.
- BOSS-CODE names (the spec's mechanic id prefixes): JK Jeklik, VX Venoxis, ML Mar'li, TK Thekal, AR Arlokk, MK
  Mandokir, GZ Gahz'ranka, EM the Edge of Madness, JD Jin'do, HK Hakkar.

Prefixes tell the table of an id: `SV_` / `SHIPPED_` / `<boss code>_` are SpellVisual ids, `DISPLAY_` creature displays,
`GODI_` gameobject displays. A few boss-code names hold something that is NOT a SpellVisual id: see
`NOT_SPELL_VISUAL_NAMES`; the derived tuples skip them. Floats are scales and never ids. `*_ALT` /
`*_FALLBACK` names are the VR alternates (one-constant swaps if the playtest rejects the pick; `_ALT_2` a second one).

Ids that must NOT be wired are listed in the test (WRONG_*): Thousand Blades S 24649 / SV 7305 (a thrown wrench: the
look is SV 90376, `EM_BLADES`), the Liquid Fire patch object GO 180125 / GODI 4251 as the lasting look, and Blaze S
23972 (SpellVisual 0, no look at all). The lasting Liquid Fire look is `SV_LIQUID_FIRE_6` (fallback
`SHIPPED_FLAME_ZONE_8`).

SCALES (read before wiring a display, RB hazard): `Unit::SetDisplayId(id, scale)` sets the OBJECT scale, and the client
multiplies it by the display row's own CreatureModelScale. A stock form display whose row already carries a scale
(bat x2, snake x2, spider x2, tiger x2.5, panther x2) therefore takes an object scale of 1 (omit it) for its stock
size, and a bigger look is TOTAL / row scale. The cobra row is x1.0, so Hethiss passes the total directly (ruling #28
A: 2.0). `creature_model_info` radius and reach (patch SQL) are the values AT OBJECT SCALE 1 and the core multiplies
them by the object scale (the cobra at 2.0 reaches 5.0).
"""

# --- Colors (Df-24) ---------------------------------------------------------------------------------------------------

# BM marker colors by floor (VR "Marker colors by floor"; mod-boss-mechanics README "Colors"). The terrain under
# Jeklik, Mar'li, Mandokir and Jin'do is olive dirt with ferns and vines, so green and black are avoided for rings.
MARKER_DEFAULT = "red"                  # damage circles, lanes, cones
MARKER_GET_IN = "blue"                  # Nova Stack, soaks, Blessings (the kit default)
MARKER_FIRE = "orange"                  # Liquid Fire, Burning Wake
MARKER_WEB_LANE = "white"               # Web Spray lanes
MARKER_FLOOD = "blue"                   # Gahz'ranka bands and puddles
MARKER_POISON_RING = "purple"           # Hakkar's poisoned pool ring (never green: the ferns swallow it)
MARKER_SPOILED = "black"                # Hakkar's spoiled pool disc, on top of the violet void disc
MARKER_CROSS_LANES = "yellow"           # the encounter `crossLanes` color (VR "Lanes laid along the second axis")
MARKER_CELLS = "purple"                 # the encounter `cells` color
BM_COLORS = ("red", "yellow", "blue", "purple", "orange", "green", "teal", "white", "black")
AVOID_ON_FERN_FLOOR = ("green", "black")

# --- Minted (patch-M) -------------------------------------------------------------------------------------------------

# SpellVisual ids (SpellVisual = Kit number; SVEN 90900 is the flame zone model). The patch script has the rows.
SV_LIQUID_FIRE_6 = 90900        # State on the base: SPELLS\flamezone at scale 1.65, a 6 yd lasting fire patch (JK5)
SV_GHOST_AURA_RED = 90901       # State: RedGhost_state (SVEN 3034) on the base: evil spirit, Bethekk (optional)
SV_GHOST_AURA_PURPLE = 90902    # State: PurpleGhost_state (SVEN 3318) on the base: evil spirit alternate
SV_CAT_MARK_RED = 90903         # State: CatMark_Red (SVEN 6519) over the head: the Marks (hard mode, AR14)
SV_CAT_MARK_BLUE = 90904        # State: CatMark_Blue (SVEN 6544)
SV_CAT_MARK_GREEN = 90905       # State: CatMark_Green (SVEN 6495)
MINTED_SPELL_VISUALS = (SV_LIQUID_FIRE_6, SV_GHOST_AURA_RED, SV_GHOST_AURA_PURPLE, SV_CAT_MARK_RED, SV_CAT_MARK_BLUE,
                        SV_CAT_MARK_GREEN)

# Creature displays (CreatureModelData = CreatureDisplayInfo number where a model row is minted: only 90927).
DISPLAY_SPIRIT_VENOXIS = 90920      # copy of CDI 15217 at alpha 128 (VX13, the Spirit of Venoxis)
DISPLAY_SPIRIT_THEKAL = 90921       # copy of CDI 15216 at alpha 128 (TK17)
DISPLAY_SPIRIT_LORKHAN = 90922      # copy of CDI 11219 at alpha 128 (TK17)
DISPLAY_SPIRIT_ZATH = 90923         # copy of CDI 11189 at alpha 128 (TK6 Zath's shadows, TK17)
DISPLAY_LORKHAN_TIGER = 90924       # TigonMale (CMD 2091), skin Sha'keerSkinTan, row scale 2.3 (hard mode)
DISPLAY_ZATH_TIGER = 90925          # TigonMale (CMD 2091), skin CATMANSKIN_BLACK, row scale 2.0 (hard mode)
DISPLAY_ARLOKK_CLONE = 90926        # TigonFemale (CMD 2131), skin CATMANSKIN_BLACK, alpha 128, row scale 1.5 (AR10)
DISPLAY_VOID_DISC = 90927           # Ascension target_void_state_projected (CMD 90927): a 9.6 yd quad, scale r / 4.8
DISPLAY_HIREEK_SHADE = 90928        # copy of CDI 15191 at alpha 128 (JK14, optional)
DISPLAY_ARLOKK_TROLL = 90929        # copy of CDI 15218 (Arlokk's troll form) with its own model info 0.43 / 2.1 (Df-26)
MINTED_CREATURE_DISPLAYS = (DISPLAY_SPIRIT_VENOXIS, DISPLAY_SPIRIT_THEKAL, DISPLAY_SPIRIT_LORKHAN, DISPLAY_SPIRIT_ZATH,
                            DISPLAY_LORKHAN_TIGER, DISPLAY_ZATH_TIGER, DISPLAY_ARLOKK_CLONE, DISPLAY_VOID_DISC,
                            DISPLAY_HIREEK_SHADE, DISPLAY_ARLOKK_TROLL)

# Their stock fallbacks (what a boss uses if the playtest rejects the minted look).
DISPLAY_SPIRIT_VENOXIS_FALLBACK = 15217     # + SV 1712 (GreenGhost_state) on the unit
DISPLAY_SPIRIT_THEKAL_FALLBACK = 15216      # + the Ghost aura (SV 886)
DISPLAY_SPIRIT_LORKHAN_FALLBACK = 11219
DISPLAY_SPIRIT_ZATH_FALLBACK = 11189        # + SV 3619 (Shadowform)
DISPLAY_LORKHAN_TIGER_FALLBACK = 616        # stock Tiger.mdx rows (zero minted rows)
DISPLAY_ZATH_TIGER_FALLBACK = 1095
DISPLAY_ARLOKK_CLONE_FALLBACK = 15013       # + SV 3619
DISPLAY_HIREEK_SHADE_FALLBACK = 15191       # + S 22650 (SV 886, the Ghost visual aura)
DISPLAY_ARLOKK_TROLL_FALLBACK = 15218       # radius 2 / reach 5 (the panther's): accept it only as a last resort
SV_LIQUID_FIRE_6_FALLBACK = 90508           # SHIPPED_FLAME_ZONE_8 (8 yd) or SHIPPED_LAVA_6
SV_VOID_DISC_FALLBACK = 90605               # SHIPPED_SHADOW_QUAD_6: the violet shadow quad under the black disc
SV_GHOST_AURA_RED_FALLBACK = 886            # the stock Ghost_state, tinted blue
SV_GHOST_AURA_PURPLE_FALLBACK = 886
SV_CAT_MARK_FALLBACK = 7262                 # the white Mark

DISC_QUAD_RADIUS = 4.8          # the family discs are 9.6 yd quads at object scale 1.0 (VR: 4 vertices, 9.6 x 9.6)
FLAME_ZONE_SIZE_SCALE = 1.65    # SPELLS\flamezone at 1.65 is a 6 yd radius patch (3.7 yd radius per scale 1)


def disc_scale(radius_yards: float) -> float:
    """Object scale of a family disc (the void disc, the nature disc CDI 90850) for a radius in yards."""
    return radius_yards / DISC_QUAD_RADIUS


# creature_model_info the patch SQL sets (radius, reach), AT OBJECT SCALE 1; here so the boss files and tests read one
# source. Stock form displays whose rows are 0 / 0 today (VR flag 11, Df-26), and the new displays.
MODEL_INFO_BAT_FORM = (1.5, 3.5)            # CDI 15191
MODEL_INFO_SNAKE_FORM = (0.9, 3.0)          # CDI 15102: NOT written (shared with 28151; R-INST m3), stays 0 / 0
MODEL_INFO_SPIDER_FORM = (2.2, 5.0)         # CDI 15226
MODEL_INFO_THEKAL_TIGER = (1.6, 3.0)        # CDI 14792
MODEL_INFO_PANTHER_FORM = (1.3, 2.6)        # CDI 15013
MODEL_INFO_COBRA = (1.5, 2.5)               # CDI 14558: NOT written (shared with Serpent 18740), stays 0 / 0
MODEL_INFO_TROLL_FORM = (0.43, 2.1)         # the priest and priestess trolls x1.4 (Df-26: Arlokk's copy 90929)
MODEL_INFO_TIGER_SPIRIT = (1.4, 2.6)        # CDI 28871: NOT written (shared with Gondria 33776), stays 0 / 0
MODEL_INFO_WUSHOOLAY = (0.612, 3.0)         # CDI 15269 had reach 0: a troll x2.0
MODEL_INFO_LASHER_ILLUSION = (1.5, 3.0)     # CDI 15296 had 0 / 0
MODEL_INFO_FLAT = (0.5, 0.5)                # the void disc: melee must not see it

# --- Shipped (patch-M and the working copy) ---------------------------------------------------------------------------

SHIPPED_FLAME_ZONE_10 = 90507           # Stratholme flamezone State, 10 yd
SHIPPED_FLAME_ZONE_8 = 90508            # 8 yd (Burning Wake, the Liquid Fire fallback)
SHIPPED_LAVA_6 = 90608                  # Blackrock magmazone 6 yd (the Liquid Fire alternate)
SHIPPED_FOG_6 = 90558                   # Scarlet Monastery green fog 6 yd (Poison Cloud)
SHIPPED_FOG_9 = 90559
SHIPPED_FOG_12 = 90560
SHIPPED_HOLY_ZONE_6 = 90511             # holy zone 6 yd (Consecrated ground, small)
SHIPPED_HOLY_ZONE_8 = 90512             # 8 yd (Consecrated ground)
SHIPPED_HOLY_ZONE_MID = 90562           # Consecrated ground alternate
SHIPPED_SHADOW_QUAD_6 = 90605           # Blackrock shadow quad 6 yd (violet, additive): the void disc fallback
SHIPPED_PLAGUE_AURA = 90554             # red plague aura State (Corrupted, Broken Oath)
SHIPPED_GLOW_GOLD = 90801               # Uldaman gold glow (Jin'do's real ward alternate)
SHIPPED_INFUSION_GLOW_HOLY = 90803      # Uldaman holy glow (Holy Fire's mark alternate)
SHIPPED_GOO_PUDDLE = 90551              # goo puddle rungs (acid pool alternate)
SHIPPED_BLADESTORM = 90703              # Zul'Farrak / RFC blades State, anim 126 (TK4)
SHIPPED_LIGHTNING_SHIELD_7 = 90707      # Lightning Shield 7 yd (TK5 heroic)
SHIPPED_SONIC_BOOM = 90753              # ThunderClap_Cast_Base IArea (Sonic Boom, the Shriek alternate)
SHIPPED_FAN_OF_KNIVES = 90376           # Thousand Blades (replaces SV 7305, a thrown wrench)
SHIPPED_BURST_90091 = 90091             # Jin'do's whammy alternate (an impact burst plus an area kit)
SHIPPED_SERENITY = 90041                # Blessing of Serenity (VX13, hard mode)
SHIPPED_INFERNAL_IMPACT = 90857         # the Sons' arrival (world bosses)
SHIPPED_ICE_WALL_DISPLAY = 90740        # Frostwhisper ice wall (the ice block alternate): a creature display
SHIPPED_NATURE_DISC_DISPLAY = 90850     # Gnomeregan nature disc (poisoned and acid pools): a creature display
SHIPPED_WATER_DISC_DISPLAY = 90830      # Zul'Farrak water disc (Gahz'ranka puddles): a creature display
SHIPPED_FROST_DISC_DISPLAY = 90831      # frost disc (the ice floe): a creature display

SHIPPED_SPELL_VISUALS = (
    SHIPPED_FLAME_ZONE_10, SHIPPED_FLAME_ZONE_8, SHIPPED_LAVA_6, SHIPPED_FOG_6, SHIPPED_FOG_9, SHIPPED_FOG_12,
    SHIPPED_HOLY_ZONE_6, SHIPPED_HOLY_ZONE_8, SHIPPED_HOLY_ZONE_MID, SHIPPED_SHADOW_QUAD_6, SHIPPED_PLAGUE_AURA,
    SHIPPED_GLOW_GOLD, SHIPPED_INFUSION_GLOW_HOLY, SHIPPED_GOO_PUDDLE, SHIPPED_BLADESTORM,
    SHIPPED_LIGHTNING_SHIELD_7, SHIPPED_SONIC_BOOM,
    SHIPPED_FAN_OF_KNIVES, SHIPPED_BURST_90091, SHIPPED_SERENITY, SHIPPED_INFERNAL_IMPACT,
)
SHIPPED_CREATURE_DISPLAYS = (SHIPPED_ICE_WALL_DISPLAY, SHIPPED_NATURE_DISC_DISPLAY, SHIPPED_WATER_DISC_DISPLAY,
                             SHIPPED_FROST_DISC_DISPLAY)

# The invisible stalker skin every kit helper wears (CDI 11686; scarlet_monastery/_visuals.py, the BRD / BRS / Strat
# precedent). D1 and D2 asked for it (SF-1); Mar'li's hard mode, Arlokk, Gahz'ranka, the Edge and Jin'do use it too
# (SF-2).
DISPLAY_INVISIBLE_STALKER = 11686

# Scale hints set on the creature, not in the DBC (floats on purpose: not ids).
COCOON_SCALE = 0.8                      # CDI 16213 object scale (Stratholme's web cocoon uses it too), ruling #26 A
ICE_TOMB_SCALE = 0.35                   # CDI 30890, Stratholme and Scholomance use it
HETHISS_SCALE = 2.0                     # ruling #28 A: the cobra row is x1.0, so the object scale is the total (18 yd)
HETHISS_SCALE_ALT = 3.0                 # ruling #28 B (27 yd): not built
BETHEKK_TOTAL_SCALE = 3.0               # the panther looks 3x its mesh: the row is x2.0, so the object scale is 1.5
BETHEKK_OBJECT_SCALE = BETHEKK_TOTAL_SCALE / 2.0
AVATAR_TOTAL_SCALE = 3.0                # Mar'li's spider avatar: the row is x2.0, so the object scale is 1.5
AVATAR_OBJECT_SCALE = AVATAR_TOTAL_SCALE / 2.0
ALTAR_HIREEK_SIZE = 0.25                # GODI 7954 is 14.8 yd: a 3.7 yd altar
ALTAR_SHADRA_SIZE = 1.5                 # the Egg of Shadra 301427 on the altar (GODI 6171 is a 1.8 yd egg)
THEKAL_TIGER_ROW_SCALE = 2.5            # information: CDI 14792 holds it, the object scale stays 1

# Ruling #25 A as built (KT-R, D6): Mandokir's ghost look is DISPLAY_GHOST_FORM 16031 set by SetDisplayId, no form.
# FORM_GHOST is kept for the ruling's record only: DO NOT USE (form 32 kills on removal: 27795 / aura 176).
FORM_GHOST = 32                         # SpellShapeshiftForm 32 Spirit of Redemption: do not use (KT-R)
FORM_GHOST_ALT_SPELL = 8326             # ruling #25 B (the Ghost aura keeping the player's model): not built
# Ruling #26 A: the stock Strangulate seat (uncontrolled, no CAN_ATTACK, selectable); no vehicle_dbc row is minted.
VEHICLE_COCOON = 531                    # creature_template.VehicleId of the cocoon creature
VEHICLE_COCOON_ALT = 532                # the Val'kyr carry seat
# Ruling #27 A: Snatch has no vehicle. Alternate (B): Vehicle 6 seat 441 (sit pose, can attack and cast).
VEHICLE_SNATCH_ALT = 6

# ===== Jeklik =====

DISPLAY_JEKLIK_TROLL = 15219            # TrollFemale x1.4; model info 0.4284 / 2.1
DISPLAY_BAT_FORM = 15191                # Mobat x2 (MobatSkinBlue); model info MODEL_INFO_BAT_FORM (patch SQL)
DISPLAY_BAT_RIDER = 15303               # BatRider (model info 0.5 / 1.0)
DISPLAY_BAT = 14562                     # FelBat x0.6, the bloodseeker pack (model info 0.21 / 0.9)
JK_BAT_FORM = 7059                      # S 23966: aura 56 to creature 14941 whose model is CDI 15191
JK_SHRIEK = 875                         # Deafening Shriek: no PrecastKit, the burst plays at the end
JK_SHRIEK_ALT = SHIPPED_SONIC_BOOM
JK_DIVE = 3783                          # Charge trail (the lane is a BM line, red)
JK_SONIC_BOOM = SHIPPED_SONIC_BOOM
JK_SONIC_BOOM_ALT = 145
JK_LIQUID_FIRE_THROW = 7139             # the torch missile (S 23970); the patch object GO 180125 is NOT the look
JK_LIQUID_FIRE_PATCH = SV_LIQUID_FIRE_6     # the lasting 6 yd State on a stalker (Blaze S 23972 has SV 0: WRONG)
JK_LIQUID_FIRE_PATCH_FALLBACK = SHIPPED_FLAME_ZONE_8
JK_LIQUID_FIRE_PATCH_ALT = SHIPPED_LAVA_6
JK_GREAT_HEAL = 7261
JK_MIND_FLAY = 277                      # ManaFunnel chain 9
JK_PAIN = 71
JK_SCREAM = 247                         # Psychic Scream; the BM disc 10 carries the radius
JK_BLOOD_LEECH = 2376                   # Blood Leech / Drained; also the bats eaten and the altar offering
JK_BLOOD_LEECH_ALT = 12655
# ruling #27 A: a blood chain (bloodbolt_chest, chain 13) from the bat to the player
JK_SNATCH = 7270
JK_SNATCH_ALT = 12655
JK_SNATCH_ALT_2 = 680
JK_SHADE_AURA = 886                     # Hir'eek's shade: Ghost_state on the bat form (S 22650)
JK_ENRAGE = 870
JK_OFFERING = JK_BLOOD_LEECH            # the altar offering burst on the player (ruling 37)
JK_OFFERING_ALT = 7273
# ZG TrollBatTotem at GO size ALTAR_HIREEK_SIZE; type 2 or 10, never type 5 (Df-11)
GODI_ALTAR_HIREEK = 7954
GODI_ALTAR_HIREEK_ALT = 2615
# the optional alpha 128 copy (fallback DISPLAY_BAT_FORM + JK_SHADE_AURA)
DISPLAY_JEKLIK_SHADE = DISPLAY_HIREEK_SHADE

# ===== Venoxis =====

DISPLAY_VENOXIS = 15217                 # TrollMale x1.4; model info 0.4284 / 2.1
# Slith x2 (SnakeManGreen): a standing snake-man; model info MODEL_INFO_SNAKE_FORM
DISPLAY_SNAKE = 15102
DISPLAY_HETHISS = 14558                 # Serpent x1.0 (SerpantSkinGreen), object scale HETHISS_SCALE (ruling #28 A)
DISPLAY_HETHISS_ALT = 15295             # Hakkar's model (too close to the last boss)
DISPLAY_HETHISS_ALT_2 = 8053
DISPLAY_VENOXIS_SPIRIT = DISPLAY_SPIRIT_VENOXIS
DISPLAY_COBRA = 14559                   # Razzashi Cobra (Serpent x1.3, model info 1.3 / 1.625)
DISPLAY_PARASITIC_SERPENT = 15133
VX_NOVA = 3643                          # Holy Nova; the BM disc 12 (blue) carries the radius
VX_FIRE = 3400                          # Holy Fire cast
VX_FIRE_MARK = 3239                     # the mark over the head
VX_FIRE_MARK_ALT = SHIPPED_INFUSION_GLOW_HOLY
# Poison Cloud: a registry zone shows nothing from S 23861's SV 10397 (VR flag 2)
VX_CLOUD = SHIPPED_FOG_6
VX_CLOUD_ALT = 7184
VX_POISON_NOVA = 12084
VX_CAUSTIC = 4199                       # Caustic Fire breath
VX_CAUSTIC_ALT = 712
VX_CONSECRATED = SHIPPED_HOLY_ZONE_8
VX_CONSECRATED_ALT = SHIPPED_HOLY_ZONE_6
VX_CONSECRATED_ALT_2 = SHIPPED_HOLY_ZONE_MID
VX_VENOM_STATE = 809                    # green chest State per stack
VX_SPILL = 7204                         # Venom spill on death (heroic)
VX_MOLT = 7059                          # the form flash at the Molt (+ VX_BURST)
VX_SNAKE_FORM = 7059                    # the snake form (stock S 23849's SV); D2 wires VX_MOLT, the same id
VX_RENEW = 280                          # Renew (stock S 23895's SV) for the copy 215509
VX_BURST = 11510
VX_ACID_SPLASH = 712
DISPLAY_ACID_POOL_DISC = SHIPPED_NATURE_DISC_DISPLAY    # the acid pool: disc_scale(radius) on a stalker
VX_BLESSING = SHIPPED_SERENITY          # Blessing of Serenity (hard mode) + the BM disc 12 (blue)
VX_BLESSING_ALT = 3643
GODI_ALTAR_HETHISS = 2615               # SerpentAltar (Sunken Temple), type 2 or 10

# ===== Mar'li =====

DISPLAY_MARLI_TROLL = 15220             # TrollFemale x1.4; model info 0.4284 / 2.1
# Dryder x2 (anims 32 and 60 only: no cast poses); model info MODEL_INFO_SPIDER_FORM
DISPLAY_MARLI_SPIDER = 15226
DISPLAY_AVATAR = 15226                  # the Avatar: object scale AVATAR_OBJECT_SCALE (total 3.0)
DISPLAY_AVATAR_ALT = 17180
# Cocoon.mdx (3.3 x 3.0 x 2.8 yd), object scale COCOON_SCALE; model info 1.0 / 1.0
DISPLAY_COCOON = 16213
DISPLAY_SPAWN = 15136                   # MineSpider x0.2, grows by display scale
DISPLAY_HATCHLING = 957
DISPLAY_WEBBER = 23569
DISPLAY_WEBBER_ALT = 23564
DISPLAY_BURSTER = 963
DISPLAY_BURSTER_ALT = 21043
DISPLAY_LEAPER = 18831
DISPLAY_LEAPER_ALT = 23057
ML_WRAP = 7610                          # Web Wrap
ML_WRAP_ALT = 11417
ML_WRAP_ALT_2 = 684
ML_WEB_PULL = 11417                     # VR ML10 Web Pull's chain (215620); D3 wires ML_WRAP_ALT, the same id
ML_WEB_SPRAY = 7613                     # the lane is a BM line, white
ML_CORROSIVE = 835
ML_SHOCK = 7204                         # Poison Shock
ML_VOLLEY = 7200
ML_DRAIN = 7595
ML_ENLARGE = 905
ML_FEED = 7270                          # the mother feeds on the Spawn: the blood chain
ML_BURST = 11510
ML_ENRAGE = 870
GODI_EGG = 6171                         # NastySpiderEgg (the egg, 1.8 yd)
GODI_ALTAR_SHADRA = 2615                # the serpent altar, an egg on top (rev_altar_moves_zul_gurub, 2026-12-06)

# ===== Thekal =====

DISPLAY_THEKAL_TROLL = 15216            # TrollMale x1.4; model info 0.4284 / 2.1
DISPLAY_THEKAL_TIGER = 14792            # TigonMale x2.5 (CatManSkin_Orange; tiger anims 55, 126); model info 1.6 / 3.0
DISPLAY_LORKHAN = 11219                 # TrollFemale x1.2; model info 0.3672 / 1.8
DISPLAY_ZATH = 11189                    # TrollMale x1.2
DISPLAY_LORKHAN_TIGER_FORM = DISPLAY_LORKHAN_TIGER      # hard mode (ruling: gap 6)
DISPLAY_ZATH_TIGER_FORM = DISPLAY_ZATH_TIGER
DISPLAY_TIGER_SPIRIT = 28871            # SpectralTigerFeral (purple x2.0): Thekal's Blessing
DISPLAY_TIGER_SPIRIT_ALT = 28867
DISPLAY_TIGER_SPIRIT_ALT_2 = 28873
DISPLAY_GUARDIAN = 11029                # Zulian Guardian: Tiger x2.0 (model info 2 / 2.6)
DISPLAY_TIGER = 11031                   # Zulian Tiger x1.6
TK_REVIVE = 7220
TK_BLOODLUST = 6682
TK_BLADESTORM = SHIPPED_BLADESTORM      # State on the moving boss; the BM disc 10 grows in the heroic turn (VR flag 7)
TK_BLADESTORM_ALT = 6044
TK_PRAYER = 194
TK_SHIELD = 784
TK_SHIELD_HEROIC = SHIPPED_LIGHTNING_SHIELD_7
TK_SHIELD_HEROIC_ALT = 37
TK_SHADOWSTEP = 8262
TK_SHADOWS = 3619                       # Zath's shadows (Shadowform) on DISPLAY_SPIRIT_ZATH
TK_SMITE = 128
TK_GREAT_HEAL = 7261
TK_CLEAVE = 39
TK_SILENCE = 179
TK_POUNCE = 3783
TK_PUNCH = 7240
TK_ROAR = 3949                          # the Tigon has anim 55 (BattleRoar); the Tiger and SpectralTiger do not
TK_ROAR_ALT = 748
TK_LACERATE = 802
TK_MAUL = 166
TK_LEAP = 29
TK_SCENT = 7262                         # the white Mark
GODI_ALTAR_SHIRVALLAH = 2615            # no tiger doodad exists in ZG: the serpent altar

# ===== Arlokk =====

DISPLAY_ARLOKK = DISPLAY_ARLOKK_TROLL   # the minted troll copy with its own model info (Df-26); never CDI 15218 (2 / 5)
DISPLAY_PANTHER = 15013                 # TigonFemale x2 (CATMANSKIN_BLACK); model info MODEL_INFO_PANTHER_FORM
DISPLAY_BETHEKK = 15013                 # the panther, object scale BETHEKK_OBJECT_SCALE (total 3.0) with a ghost aura
DISPLAY_BETHEKK_ALT = 25501
DISPLAY_CLONE = DISPLAY_ARLOKK_CLONE    # AR10: fallback DISPLAY_PANTHER + AR_BURST_SWELL
DISPLAY_PROWLER = 613                   # Zulian Prowler: Tiger x1.45 (TigerSkinBlack)
AR_MARK = 7262                          # the white Mark
AR_MARK_ALT = 3239
AR_MARK_RED = SV_CAT_MARK_RED           # hard mode: three colored Marks (fallback AR_MARK)
AR_MARK_BLUE = SV_CAT_MARK_BLUE
AR_MARK_GREEN = SV_CAT_MARK_GREEN
AR_VANISH = 255
AR_FOUND = 192
AR_FOUND_ALT = 841
AR_RAVAGE = 7244
AR_SCATTER = 2377
AR_SCATTER_ALT = 7240
AR_POUNCE = 3783
AR_GOUGE = 256
AR_EXPOSED = 3441
AR_GONG = 841
AR_PAIN = 71
AR_LEAP = 29
AR_BURST_SWELL = 3619
AR_BURST = 7951
AR_SHROUD = 10294
AR_SHROUD_ALT = 90605                   # SHIPPED_SHADOW_QUAD_6
AR_REND = 802
AR_PANTHER_FORM = 7059                  # the panther form flash (stock transform 24190's SV), on 215801 (SF-2)
GODI_GONG = 1827                        # the gong (two displays: GODI_GONG_2 is the second model)
GODI_GONG_2 = 6383
GODI_ALTAR_BETHEKK = 2615

# ===== Mandokir =====

DISPLAY_MANDOKIR = 11288                # TrollMale x1.4; model info 0.4284 / 2.1
DISPLAY_OHGAN = 15271                   # PvPRidingRaptor (model info 0.35 / 1.5)
DISPLAY_CHAINED_SPIRIT = 14560          # Ghost (white x1.5)
DISPLAY_EVIL_SPIRIT = 11649             # Ghost (GhostSkinPurple x1.5)
DISPLAY_EVIL_SPIRIT_ALT = 10553
DISPLAY_TRIBUTE = 28244
DISPLAY_TRIBUTE_ALT = 6494
# SpellShapeshiftForm 32's display: SpiritOfRedemption.mdx, alpha 150 (ruling #25 A)
DISPLAY_GHOST_FORM = 16031
MK_GHOST_AURA = SV_GHOST_AURA_RED       # optional red aura on the evil spirits (fallback 886)
MK_GHOST_AURA_ALT = SV_GHOST_AURA_PURPLE
MK_LEVEL_UP = 7265                      # Level Up (S 24312's SV)
MK_SHOUT = 246
MK_SHOUT_ALT = 865
MK_ENRAGE = 870
MK_REVIVE = 41
MK_SPIRIT_SPENT = 4490                  # the spirit puff
MK_GAZE = 7266
MK_GAZE_ALT = 3239
MK_GUILLOTINE = 250
MK_WHIRLWIND = 8377
MK_WHIRLWIND_ALT = SHIPPED_BLADESTORM
MK_CHARGE = 3783
MK_EXECUTE_MARK = 3239
MK_MORTAL_STRIKE = 39
MK_LEAP = 29
MK_BLEED = 802

# ===== Gahz'ranka =====

DISPLAY_GAHZRANKA = 15288               # Hydra x3 (HydraSkinGreen, about 24 x 11 x 15 yd); model info 2 / 8.5
DISPLAY_ICE_TOMB = 30890                # Ice Tomb at object scale ICE_TOMB_SCALE (stock model info 7.5 / 6)
DISPLAY_ICE_TOMB_ALT = SHIPPED_ICE_WALL_DISPLAY
DISPLAY_PUDDLE_DISC = SHIPPED_WATER_DISC_DISPLAY    # puddles: disc_scale(5.0) under a BM circle
DISPLAY_ICE_DISC = SHIPPED_FROST_DISC_DISPLAY       # the ice floe
GZ_LURE = 7294
GZ_FROZEN = 4325                        # the Ice Block shell on the player
GZ_FROZEN_ALT = 2335
GZ_FROZEN_ALT_2 = 6778
GZ_GEYSER = 6501
GZ_GEYSER_ALT = 7680
GZ_COLD_SNAP = 8782
GZ_COLD_SNAP_ALT = 5939
GZ_BREATH = 632
GZ_BREATH_ALT = 5940
GZ_FROSTBITE = 5939
GZ_SLAM = 2377
GZ_RIPTIDE = 5939
GZ_UNDERTOW = 7294
GODI_LURE = 6366

# ===== The Edge of Madness =====

DISPLAY_GRILEK = 8390                   # TrollDire x1.5 (model info 2 / 3.36)
DISPLAY_HAZZARAH = 15267                # TrollMale x2.0 (model info 2 / 5)
DISPLAY_RENATAKI = 15268
DISPLAY_WUSHOOLAY = 15269               # model info reach was 0: MODEL_INFO_WUSHOOLAY
DISPLAY_ILLUSION_FELGUARD = 15301       # four stock forms: FelGuard x3, Lasher x4, Wight x3, TRex x2.5
DISPLAY_ILLUSION_LASHER = 15296         # model info was 0 / 0: MODEL_INFO_LASHER_ILLUSION
DISPLAY_ILLUSION_WIGHT = 15297
DISPLAY_ILLUSION_TREX = 5240
EM_FORM_FLASH = 7059
EM_AVATAR = 7304
EM_FIXATE = 3239
EM_FIXATE_ALT = 7266
EM_ROOTS = 38
EM_TREMOR = 858
EM_STRIKES = 3136
EM_SLEEP = 87
EM_LUCID = 4381
EM_LUCID_ALT = 3239
EM_WAKE = 841
EM_ILLUSION_SUMMON = 2639
EM_CHAIN_BURN = 7309
EM_BLADES = SHIPPED_FAN_OF_KNIVES       # Thousand Blades: NEVER S 24649's SV 7305 (a thrown wrench)
EM_AMBUSH = 155
EM_VANISH = 255
EM_GOUGE = 256
EM_CLOUD = 986
EM_FORKED = 944
EM_CHAIN = 36
EM_SHARED = 870                         # EM15 Shared Madness (216065): VR's pick (SF-2)
GODI_BRAZIER = 2570

# ===== Jin'do the Hexxer =====

DISPLAY_JINDO = 11311                   # TrollMale x1.4
DISPLAY_SHADE = 15233                   # TrollMale alpha 200 (model info 2 / 5.8)
DISPLAY_WARD = 15292                    # HealingTotem x1.5 (real and false; model info 1.5 / 1.5)
DISPLAY_SACRIFICED_TROLL = 14391        # SkeletonNaked green x1.15
DISPLAY_BRAIN_WASH_TOTEM = 15291        # SentryTotem x1.5
JD_DELUSIONS = 7263                     # S 24306's SV: a purple head glow
JD_PASS = 841
JD_PASS_ALT = 192
JD_SHOCK = 4209
JD_WARD_CAST = 135
JD_WARD_HEAL = 865
JD_WARD_GLOW = 4381                     # NOT per-viewer: no such look exists in 3.3.5 (VR finding 7)
JD_WARD_GLOW_ALT = SHIPPED_GLOW_GOLD
JD_WARD_BURST = 713
JD_WARD_BURST_ALT = 7951
JD_HEX = 2295
JD_BANISH = 681
JD_BANISH_ALT = 9343
JD_RITUAL = 7270
JD_VANISH = 255
JD_SHOWN = 9343
JD_SHOWN_ALT = 681
JD_WHAMMY = 713
JD_WHAMMY_ALT = SHIPPED_BURST_90091
JD_SHRUNK = 279
JD_TOTEM = 368
JD_BRAIN_WASH = 177
JD_CHARM = 3699
JD_CHARM_ALT = 137

# ===== Hakkar =====

DISPLAY_HAKKAR = 15295                  # Hakkar x7.0 (model info 2.38 / 10.5)
DISPLAY_SON = 15275                     # WindSerpent red x0.85
DISPLAY_POOL_POISONED = SHIPPED_NATURE_DISC_DISPLAY     # disc_scale(radius) plus a BM ring in MARKER_POISON_RING
DISPLAY_POOL_SPOILED = DISPLAY_VOID_DISC                # disc_scale(radius) under a BM black disc
HK_SIPHON_POSE = 7271
HK_SIPHON_CLEAN = 7270
HK_SIPHON_POISON = 7269
HK_SIPHON_POISON_ALT = 12655
HK_SON_ARRIVE = SHIPPED_INFERNAL_IMPACT
HK_SON_ARRIVE_ALT = 9343
HK_POISONOUS_BLOOD = 7267
HK_CORRUPTED = 7273
HK_CORRUPTED_CARRIER = SHIPPED_PLAGUE_AURA
HK_CORRUPTED_CARRIER_ALT = 870
HK_FAVOR = 7304
HK_FRENZY = 870
HK_SOUL_FLAY = 12656
HK_SOUL_FLAY_ALT = 751
HK_DREAD = 336
HK_DREAD_ALT = 247
HK_TENTH = 7271
HK_SHRIEK = 875
HK_DIVE = 3783
HK_FUMES = 1712                         # GreenGhost_state
HK_VENOM = 809
HK_LACERATE = 802
HK_OATH = 7220
HK_BURST = 7951
DISPLAY_HAKKAR_COCOON = DISPLAY_COCOON  # HK14: the same cocoon and Vehicle 531 as Mar'li's
CHAR_TITLE_GODSLAYER = 178              # the CharTitles id (bit 143): DT-T, patch-Z; no visual dependency
GODI_LADDER_CHEST = 1387                # D10H's ladder chest 301426: the Four Horsemen Chest (stock) at size 1.5

# --- Owners (the table the stage report prints; the test pins that every id name has one) -----------------------------

BOSS_CODES = {"JK": "Jeklik", "VX": "Venoxis", "ML": "Mar'li", "TK": "Thekal", "AR": "Arlokk", "MK": "Mandokir",
              "GZ": "Gahz'ranka", "EM": "The Edge of Madness", "JD": "Jin'do", "HK": "Hakkar"}
ALL_BOSSES = tuple(BOSS_CODES.values())

# Boss-code names that hold something other than a SpellVisual id (none: displays use DISPLAY_ / GODI_, and the form and
# vehicle ids have no boss prefix).
NOT_SPELL_VISUAL_NAMES: frozenset[str] = frozenset()   # none: displays use DISPLAY_ / GODI_, forms and vehicles none

# Owner of every DISPLAY_ / GODI_ / SV_ / SHIPPED_ name (boss-code names take the owner from their prefix). A minted id
# used by several bosses lists them all (the first is the boss WP that wires it).
OWNERS = {
    "SV_LIQUID_FIRE_6": ("Jeklik",),
    "VX_RENEW": ("Venoxis", "Mar'li"),     # D3H's Mend look on the Avatar (SF-2)
    "SV_GHOST_AURA_RED": ("Mandokir", "Arlokk"),
    "SV_GHOST_AURA_PURPLE": ("Mandokir",),
    "SV_CAT_MARK_RED": ("Arlokk", "Hakkar"),      # D10H: the Hunt's Mark (red) and the Gaze's Marks (blue)
    "SV_CAT_MARK_BLUE": ("Arlokk", "Hakkar"),
    "SV_CAT_MARK_GREEN": ("Arlokk",),
    "DISPLAY_SPIRIT_VENOXIS": ("Venoxis",),
    "DISPLAY_SPIRIT_THEKAL": ("Thekal",),
    "DISPLAY_SPIRIT_LORKHAN": ("Thekal",),
    "DISPLAY_SPIRIT_ZATH": ("Thekal",),
    "DISPLAY_LORKHAN_TIGER": ("Thekal",),
    "DISPLAY_ZATH_TIGER": ("Thekal",),
    "DISPLAY_ARLOKK_CLONE": ("Arlokk",),
    "DISPLAY_VOID_DISC": ("Hakkar",),
    "DISPLAY_HIREEK_SHADE": ("Jeklik", "Hakkar"),
    "DISPLAY_ARLOKK_TROLL": ("Arlokk",),
    "DISPLAY_JEKLIK_TROLL": ("Jeklik",), "DISPLAY_BAT_FORM": ("Jeklik",), "DISPLAY_BAT_RIDER": ("Jeklik",),
    "DISPLAY_BAT": ("Jeklik",), "DISPLAY_JEKLIK_SHADE": ("Jeklik",), "GODI_ALTAR_HIREEK": ("Jeklik",),
    "GODI_ALTAR_HIREEK_ALT": ("Jeklik",), "DISPLAY_INVISIBLE_STALKER": (
        "Jeklik", "Venoxis", "Mar'li", "Arlokk", "Gahz'ranka", "The Edge of Madness", "Jin'do"),
    "DISPLAY_VENOXIS": ("Venoxis",), "DISPLAY_SNAKE": ("Venoxis",), "DISPLAY_HETHISS": ("Venoxis",),
    "DISPLAY_HETHISS_ALT": ("Venoxis",), "DISPLAY_HETHISS_ALT_2": ("Venoxis",),
    "DISPLAY_VENOXIS_SPIRIT": ("Venoxis",), "DISPLAY_COBRA": ("Venoxis",), "DISPLAY_ACID_POOL_DISC": ("Venoxis",),
    "DISPLAY_PARASITIC_SERPENT": ("Venoxis",), "GODI_ALTAR_HETHISS": ("Venoxis",),
    "DISPLAY_MARLI_TROLL": ("Mar'li",), "DISPLAY_MARLI_SPIDER": ("Mar'li",), "DISPLAY_AVATAR": ("Mar'li",),
    "DISPLAY_AVATAR_ALT": ("Mar'li",), "DISPLAY_COCOON": ("Mar'li", "Hakkar"), "DISPLAY_SPAWN": ("Mar'li", "Hakkar"),
    "DISPLAY_HATCHLING": ("Mar'li",), "DISPLAY_WEBBER": ("Mar'li",), "DISPLAY_WEBBER_ALT": ("Mar'li",),
    "DISPLAY_BURSTER": ("Mar'li",), "DISPLAY_BURSTER_ALT": ("Mar'li",), "DISPLAY_LEAPER": ("Mar'li",),
    "DISPLAY_LEAPER_ALT": ("Mar'li",), "GODI_EGG": ("Mar'li",), "GODI_ALTAR_SHADRA": ("Mar'li",),
    "DISPLAY_THEKAL_TROLL": ("Thekal",), "DISPLAY_THEKAL_TIGER": ("Thekal",), "DISPLAY_LORKHAN": ("Thekal",),
    "DISPLAY_ZATH": ("Thekal",), "DISPLAY_LORKHAN_TIGER_FORM": ("Thekal",), "DISPLAY_ZATH_TIGER_FORM": ("Thekal",),
    "DISPLAY_TIGER_SPIRIT": ("Thekal",), "DISPLAY_TIGER_SPIRIT_ALT": ("Thekal",),
    "DISPLAY_TIGER_SPIRIT_ALT_2": ("Thekal",), "DISPLAY_GUARDIAN": ("Thekal",), "DISPLAY_TIGER": ("Thekal",),
    "GODI_ALTAR_SHIRVALLAH": ("Thekal",),
    "DISPLAY_ARLOKK": ("Arlokk",), "DISPLAY_PANTHER": ("Arlokk",), "DISPLAY_BETHEKK": ("Arlokk",),
    "DISPLAY_BETHEKK_ALT": ("Arlokk",), "DISPLAY_CLONE": ("Arlokk",), "DISPLAY_PROWLER": ("Arlokk", "Hakkar"),
    "GODI_GONG": ("Arlokk",), "GODI_GONG_2": ("Arlokk",), "GODI_ALTAR_BETHEKK": ("Arlokk",),
    "DISPLAY_MANDOKIR": ("Mandokir",), "DISPLAY_OHGAN": ("Mandokir",), "DISPLAY_CHAINED_SPIRIT": ("Mandokir",),
    "DISPLAY_EVIL_SPIRIT": ("Mandokir",), "DISPLAY_EVIL_SPIRIT_ALT": ("Mandokir",), "DISPLAY_TRIBUTE": ("Mandokir",),
    "DISPLAY_TRIBUTE_ALT": ("Mandokir",), "DISPLAY_GHOST_FORM": ("Mandokir",),
    "DISPLAY_GAHZRANKA": ("Gahz'ranka",), "DISPLAY_ICE_TOMB": ("Gahz'ranka",), "DISPLAY_ICE_TOMB_ALT": ("Gahz'ranka",),
    "DISPLAY_PUDDLE_DISC": ("Gahz'ranka",), "DISPLAY_ICE_DISC": ("Gahz'ranka",), "GODI_LURE": ("Gahz'ranka",),
    "DISPLAY_GRILEK": ("The Edge of Madness",), "DISPLAY_HAZZARAH": ("The Edge of Madness",),
    "DISPLAY_RENATAKI": ("The Edge of Madness",), "DISPLAY_WUSHOOLAY": ("The Edge of Madness",),
    "DISPLAY_ILLUSION_FELGUARD": ("The Edge of Madness",), "DISPLAY_ILLUSION_LASHER": ("The Edge of Madness",),
    "DISPLAY_ILLUSION_WIGHT": ("The Edge of Madness",), "DISPLAY_ILLUSION_TREX": ("The Edge of Madness",),
    "GODI_BRAZIER": ("The Edge of Madness",),
    "DISPLAY_JINDO": ("Jin'do",), "DISPLAY_SHADE": ("Jin'do",), "DISPLAY_WARD": ("Jin'do",),
    "DISPLAY_SACRIFICED_TROLL": ("Jin'do",), "DISPLAY_BRAIN_WASH_TOTEM": ("Jin'do",),
    "DISPLAY_HAKKAR": ("Hakkar",), "DISPLAY_SON": ("Hakkar",), "DISPLAY_POOL_POISONED": ("Hakkar", "Venoxis"),
    "DISPLAY_POOL_SPOILED": ("Hakkar",), "DISPLAY_HAKKAR_COCOON": ("Hakkar",), "GODI_LADDER_CHEST": ("Hakkar",),
    "SHIPPED_FLAME_ZONE_10": ("Jeklik",), "SHIPPED_FLAME_ZONE_8": ("Jeklik",), "SHIPPED_LAVA_6": ("Jeklik",),
    "SHIPPED_FOG_6": ("Venoxis",), "SHIPPED_FOG_9": ("Venoxis",), "SHIPPED_FOG_12": ("Venoxis",),
    "SHIPPED_HOLY_ZONE_6": ("Venoxis",), "SHIPPED_HOLY_ZONE_8": ("Venoxis",), "SHIPPED_HOLY_ZONE_MID": ("Venoxis",),
    "SHIPPED_SHADOW_QUAD_6": ("Hakkar", "Arlokk"), "SHIPPED_PLAGUE_AURA": ("Hakkar",),
    "SHIPPED_GLOW_GOLD": ("Jin'do",), "SHIPPED_INFUSION_GLOW_HOLY": ("Venoxis",),
    "SHIPPED_GOO_PUDDLE": ("Venoxis",), "SHIPPED_BLADESTORM": ("Thekal",),
    "SHIPPED_LIGHTNING_SHIELD_7": ("Thekal",), "SHIPPED_SONIC_BOOM": ("Jeklik",),
    "SHIPPED_FAN_OF_KNIVES": ("The Edge of Madness",), "SHIPPED_BURST_90091": ("Jin'do",),
    "SHIPPED_SERENITY": ("Venoxis",), "SHIPPED_INFERNAL_IMPACT": ("Hakkar",),
    "SHIPPED_ICE_WALL_DISPLAY": ("Gahz'ranka",), "SHIPPED_NATURE_DISC_DISPLAY": ("Hakkar", "Venoxis"),
    "SHIPPED_WATER_DISC_DISPLAY": ("Gahz'ranka",), "SHIPPED_FROST_DISC_DISPLAY": ("Gahz'ranka",),
}

_BOSS_PREFIXES = tuple(f"{code}_" for code in BOSS_CODES)
DISPLAY_NAME_PREFIXES = ("DISPLAY_", "GODI_")


def owners_of(name: str) -> tuple[str, ...]:
    """The boss WPs that wire a constant (a boss-code name has its prefix's boss; the rest are in OWNERS)."""
    if name in OWNERS:
        return OWNERS[name]
    for code, boss in BOSS_CODES.items():
        if name.startswith(f"{code}_"):
            return (boss,)
    return ()


def _spell_visuals() -> set[int]:
    """Every SpellVisual id named above by a boss-code constant (an int constant whose prefix is a boss code)."""
    values = set()
    for name, value in globals().items():
        if name.startswith(_BOSS_PREFIXES) and type(value) is int and name not in NOT_SPELL_VISUAL_NAMES:
            values.add(value)
    return values


# Every stock SpellVisual id above (the SpellVisual existence check): the boss-code constants minus minted and shipped.
STOCK_SPELL_VISUALS = tuple(sorted(
    (_spell_visuals() | {value for name, value in globals().items()
                         if name.startswith("SV_") and name.endswith("_FALLBACK") and type(value) is int})
    - set(MINTED_SPELL_VISUALS) - set(SHIPPED_SPELL_VISUALS)))

_NOT_STOCK_DISPLAYS = set(MINTED_CREATURE_DISPLAYS) | set(SHIPPED_CREATURE_DISPLAYS)
STOCK_CREATURE_DISPLAYS = tuple(sorted(
    {value for name, value in globals().items()
     if name.startswith("DISPLAY_") and type(value) is int} - _NOT_STOCK_DISPLAYS))
STOCK_GAMEOBJECT_DISPLAYS = tuple(sorted({
    value for name, value in globals().items() if name.startswith("GODI_") and type(value) is int
}))
