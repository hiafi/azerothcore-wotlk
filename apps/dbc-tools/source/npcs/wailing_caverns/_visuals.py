"""
Wailing Caverns build, WP V: the visual ids the nine encounter files use, one place (not loaded on its own: the leading
underscore keeps the package loader from treating it as a declaration file; boss files import it with
`from ._visuals import ...`, like `_common.py` and dire_maul/_visuals.py). A boss WP asks for a change in its report;
nobody else edits this file.

Source: .agents/plans/wailing-caverns-build/wailing-caverns-build.VISUALS-REPORT.md (Part 1 per boss, Part 2 new rows,
the per-boss id list) and handoff s3.10 with the user rulings of s10:

- #25 A: three Dreaming looks. The screen effects are stock ScreenEffect rows (SCREEN_EFFECT_*), named by the Dreaming
  spell rows (KT-WC's): 282 default, 382 about 45%, 123 dark. Nothing ships for them.
- #26 B amended: Kresh keeps the stock turtle (CDI 5126), no Ascension model, no CDI 90990, no CreatureModelData row, no
  `.anim` packing. His "on his back" window is shown as a stun (the STUN_* candidates below, D2 wires one).
- #27 A amended: the Fragment of Nightmare's wisp is the stock red wisp CDI 20594 (WispRed / WispGlowRed, particle
  color 350, model info 1 / 1.5), at DisplayScale 2.0 (the plain wisp CDI 1825 is the `_ALT`). No row and no glow
  state is needed.

Ids, kits, mesh bounds and textures were read, nothing was rendered, so every look is unconfirmed until seen in game.

Kinds of constant (as dire_maul/_visuals.py):

- MINTED (client patch-M, by apps/dbc-tools/patch_wailing_caverns_vfx_models.py): `SV_*` (94050-94052) and `GODI_*`
  (90070-90071). They must equal the patch script's constants (lib/test_wailing_caverns_vfx.py pins it), all inside the
  reserved blocks of ids.yaml `wailing_caverns`. Every minted row has a stock `*_FALLBACK`.
- SHIPPED (already in patch-M or the working copy: earlier builds): `SHIPPED_*`.
- STOCK: ids that already exist in the 3.3.5 client. Nothing ships.
- TELEGRAPH MARKERS (kit displays 91000-93999) are not named here: the boss files use the mod-boss-mechanics registry
  kinds and `Color(...)`. Markers take the OWNER's phase at creation (VR headline 11): a zone that shows in both worlds
  needs an owner in phase mask 3 or two markers, a dream-only shape a phase-2 owner.
- BOSS-CODE names (the spec's mechanic id prefixes): AN Anacondra, KR Kresh, CB Cobrahn, PY Pythas, SK Skum, FD the
  Faerie Dragon, LS Lord Serpentis (the VR's "SE"; renamed because SE is a screen effect), VD Verdan, MU Mutanus,
  DW the Shared Dream.

Prefixes tell the table of an id: `SV_` / `SHIPPED_` / `<boss code>_` are SpellVisual ids, `DISPLAY_` creature
displays, `GODI_` gameobject displays, `SCREEN_EFFECT_`, `EMOTE_`, `CREATURE_` and `STAND_` none of them. Floats are
scales and never ids. `*_ALT` / `*_ALT_2` are the VR alternates (one-constant swaps if the playtest rejects the pick).

Looks that must NOT be wired (handoff s3.10 "never wired", VR flags; the test pins them): SV 12437 (Fitful Dream's sleep
pose) on any aura; SV 10713 as a seed; SV 4999, 1445, 829 as a State (anim 14, a stun pose plus Zzz); SV 87 as a State
(a cast-only visual: only `DW_CAST`, `AN_SLUMBER` and `MU_CAST` carry it); SV 3942 and 6859 on a player (a StunSwirl
State with anim 14); SV 201 as a lasting wreath (use 7460); SV 15199 as a ground shimmer. Dream State 70766 is never
copied as an aura (it carries SPELL_AURA_FLY), only its visual, SV 14991.

SCALES (read before wiring a display): `Unit::SetDisplayId(id, scale)` sets the OBJECT scale and the client multiplies
it by the display row's own CreatureModelScale (the wisp CDI 20594 has 1.0, so DisplayScale 2.0 is a x2 wisp).
`creature_model_info` radius and reach are the values AT OBJECT SCALE 1 and the core multiplies them by the object
scale.
"""

# --- Colors -----------------------------------------------------------------------------------------------------------

# BM marker colors (mod-boss-mechanics README "Colors"). The Wailing Caverns floors are dark; the Dreaming overlay is an
# 80% green (SE 282), so red damage shapes stay red and nothing in the dream is green (VR flag 2). The playtest
# confirms these.
MARKER_DEFAULT = "red"                  # damage circles, lanes, cones
MARKER_GET_IN = "blue"                  # soaks, safe spots, the seeds' Soak circles
MARKER_DREAM_NEUTRAL = "white"          # dream-only helpers that must not read as damage (readable on the green)
MARKER_LIGHTNING = "teal"               # Churning Water lane, the storm shapes where a second color helps
BM_COLORS = ("red", "yellow", "blue", "purple", "orange", "green", "teal", "white", "black")

# --- Minted (patch-M) -------------------------------------------------------------------------------------------------

# SpellVisual ids. The patch script has the rows.
SV_ANCIENT_SHELL = 94050        # State: a copy of SV 7425's shell bubble at scale 0.6 (a 4.4 yd turtle, not a dome)
SV_VERDAN_SLAM = 94051          # a copy of SV 8083 (ring + shake 6) whose precast is anim 53, the bog beast's raise
SV_MIST_BREATH = 94052          # a copy of SV 10683 with the breath cast `acidcloudbreath` at scale 2 (the 25 yd cone)
MINTED_SPELL_VISUALS = (SV_ANCIENT_SHELL, SV_VERDAN_SLAM, SV_MIST_BREATH)
# Game object displays (stock models, no vmap collision: a prop that must block line of sight uses another GO).
GODI_THUNDERSPINE = 90070       # WC_DruidOfTheThunderSpine (2.4 x 0.9 x 3.6 yd): Pythas's Lightning Rod
# Spells\Creature_SpellPortal_Green (1.6 x 5.0 x 4.2 yd). Particles only, no mesh: players could not click it, so GOs
# 301540 and 301547 wear the stock green instance portal 6450 instead (rev_wc_dream_portal_clickable.sql).
GODI_DREAM_PORTAL = 90071
MINTED_GAMEOBJECT_DISPLAYS = (GODI_THUNDERSPINE, GODI_DREAM_PORTAL)
MINTED_CREATURE_DISPLAYS = ()   # ruling #26 B amended and #27 A amended: nothing minted (CDI / CMD 90990-90994 unused)

# Their fallbacks (what a boss uses if the playtest rejects the minted look).
SV_ANCIENT_SHELL_FALLBACK = 7425        # the unscaled bubble (4.0 x 7.1 x 6.1 yd: expect a dome over the whole boss)
SV_VERDAN_SLAM_FALLBACK = 8083          # the ring and the shake, with the emote 463 for the raise
SV_MIST_BREATH_FALLBACK = 10683         # the stock breath (about 12 yd) under the BM cone, which is the truth
GODI_THUNDERSPINE_FALLBACK = 3431       # Silithus crystal spike (7266, a spike)
GODI_THUNDERSPINE_FALLBACK_2 = 7266
GODI_DREAM_PORTAL_FALLBACK = 5231       # the stock mage portal (Maraudon)

# Scale hints set on the creature or object, not in the DBC (floats on purpose: not ids).
FRAGMENT_SCALE = 2.0                    # DisplayScale of the Fragment's wisp (CDI 20594 has model scale 1.0)
DISC_QUAD_RADIUS = 4.8                  # the family discs (CDI 90850 and the school discs) are 9.6 yd quads
ANCIENT_SHELL_SCALE = 0.6               # information: the patch script's own SVEN scale
MIST_BREATH_SCALE = 2.0
SEED_SIZE = 1.5                         # GODI 6946 (1.1 x 1.4 x 1.5 yd) at GO size about 1.5 for a dream seed
THORN_BODY_SIZE = 2.0                   # GODI 6946 at GO size 2.0 on dream Naralex's body (2.3 x 2.8 x 3.0 yd)
WAKING_THORN_SCALE = 1.5                # DisplayScale of the black Lasher (CDI 19034)
LIVING_VINE_SCALE = 2.0                 # DisplayScale of the Deviate Lasher (CDI 8172): 2.6 x 5.0 x 2.7 yd
DREAM_MUTANUS_SCALE = 2.0               # object scale of the dream Mutanus over Naralex
SWALLOW_DISC_SCALE = 6.9                # the void disc CDI 90927 for the 66 yd danger floor (radius / 4.8)
LIGHTNING_DISC_QUAD_RADIUS = DISC_QUAD_RADIUS


def disc_scale(radius_yards: float) -> float:
    """Object scale of a family disc (CDI 90850, the school discs 90830 to 90832, 90927) for a radius in yards."""
    return radius_yards / DISC_QUAD_RADIUS


# --- Shipped (patch-M and the working copy) ---------------------------------------------------------------------------

SHIPPED_RED_AURA = 90554                # Scarlet Monastery red State on the body (Recoil, Waking Nightmare, Fed)
SHIPPED_KEENED_SKULL = 90506            # Stratholme head State (a debuff mark; the generic fallback)
SHIPPED_SPLINTER = 90344                # Deadmines splinter burst (a thorn pulled, a vine cut)
SHIPPED_CALL_LIGHTNING = 90702          # Zul'Farrak's call-lightning strike (SV 3's InstantAreaKit only)
SHIPPED_STATIC_BIG = 90751              # Gnomeregan's LightningShield x5 (Skum's own Static, Gathering Storm tier 3)
SHIPPED_HAND_GLOW_CYAN = 90800          # Uldaman right-hand glow (Gathering Storm stack 1)
SHIPPED_CAT_MARK_RED = 90903            # Zul'Gurub cat mark over the head (the Kill Command mark alternate)
SHIPPED_VINE_BOND = 94005               # Dire Maul's thin vine State beam (Verdan's feeding beam)
SHIPPED_TENDRIL = 94006                 # Dire Maul's thick vine channel beam (Verdan's drag)
SHIPPED_CORRUPTION_DOTS = 94007         # Dire Maul's Corruption dots State (Cobrahn's Deep Terrors)
# Shipped creature displays: the projected discs and the BM markers' school discs.
SHIPPED_NATURE_DISC_DISPLAY = 90850     # nature disc (Anacondra's brambles)
SHIPPED_LIGHTNING_DISC_DISPLAY = 90832  # lightning disc (Pythas's circles, Skum's pool): scale = radius / 4.8
SHIPPED_VOID_DISC_DISPLAY = 90927       # Zul'Gurub void disc (Mutanus's Swallowed Whole floor)

SHIPPED_SPELL_VISUALS = (
    SHIPPED_RED_AURA, SHIPPED_KEENED_SKULL, SHIPPED_SPLINTER, SHIPPED_CALL_LIGHTNING, SHIPPED_STATIC_BIG,
    SHIPPED_HAND_GLOW_CYAN, SHIPPED_CAT_MARK_RED, SHIPPED_VINE_BOND, SHIPPED_TENDRIL, SHIPPED_CORRUPTION_DOTS,
)
SHIPPED_CREATURE_DISPLAYS = (
    SHIPPED_NATURE_DISC_DISPLAY, SHIPPED_LIGHTNING_DISC_DISPLAY, SHIPPED_VOID_DISC_DISPLAY,
)

# The invisible stalker skins every kit helper wears (CDI 30844 is Valithria's, CDI 11686 the shared one).
DISPLAY_INVISIBLE_STALKER = 30844
DISPLAY_INVISIBLE_STALKER_ALT = 11686

# ===== The Shared Dream (DW) =====

# Screen effects (stock ScreenEffect.dbc rows the Dreaming spell rows name as aura 260's misc value; dbc-tools has no
# ScreenEffect table, so nothing is minted). SE 282 is "Icecrown - Emerald Nightmare", an 80% green overlay.
SCREEN_EFFECT_DREAM = 282               # the default look (Fitful Dream's own)
SCREEN_EFFECT_DREAM_SOFT = 382          # about 45% (0x73BFEE00): the softer variant
SCREEN_EFFECT_DREAM_DARK = 123          # a dark 52%: the dark variant
SCREEN_EFFECT_DREAM_GREEN_ALT = 61      # 0xCC75BE5B, a stock alternate of 282
SCREEN_EFFECTS = (SCREEN_EFFECT_DREAM, SCREEN_EFFECT_DREAM_SOFT, SCREEN_EFFECT_DREAM_DARK)
DREAM_PHASE = 2                         # the dream's phase mask (Fitful Dream's aura 261 misc)
DW_GHOST = 14991                        # Dream State's ghost: Banish_Chest cast, GreenGhost_state (CharProc 14 = 0.5)
DW_GHOST_ALT = 15012                    # Emerald Vigor's State
DW_PORTAL = 14990                       # creature_spellportal_green on a stalker (GO 301540: GODI_DREAM_PORTAL)
DW_PORTAL_RED = 15214                   # the Nightmare Portal (Mutanus's, GO 301541)
DW_PORTAL_OPEN = 15085                  # Summon Dream Portal cast: Nature chest, Banish_Chest x2 (optional)
DW_FOG = 15011                          # Dream Cloud fog on stalkers (optional garnish)
DW_WAKE_CLEAN = 58                      # Healing Touch: Restoration_Impact_Base on the dreamer who wakes clean
DW_STOMP = 12200                        # a seed stomped: a dust poof (instant area)
DW_STOMP_ALT = 90344
DW_WAKING_LIGHT = 7402                  # MoonBeam_Impact_Base State (7 yd wide, 20 yd tall) on a stalker
DW_CAST = 87                            # Druid's Slumber: its Precast and Cast hands ONLY, never its State (anim 14)
DISPLAY_FRAGMENT = 20594                # WispRed x1.0 (model info 1 / 1.5): ruling #27 A amended, at FRAGMENT_SCALE
DISPLAY_FRAGMENT_ALT = 1825             # the plain blue wisp (model info 1 / 1.5)
DISPLAY_FRAGMENT_ALT_2 = 10553          # the Nightmare Phantasm shade x1.5
GODI_SEED = 6946                        # Bush_NightmareVine (1.1 x 1.4 x 1.5 yd), phase 2, size SEED_SIZE
GODI_SEED_ALT = 391                     # the stock Warpwood pod
GODI_SEED_ALT_2 = 2991                  # wailingPlantPurple01 (3.0 x 2.8 x 2.8 yd)

# ===== AN Lady Anacondra =====

DISPLAY_ANACONDRA = 4313                # NightElfFemale x1 (model info 0.306 / 1.5)
AN_CHANNEL = 2916                       # her stock kneeling channel (aura 13236): clear at the pull, restore
AN_ROOTS = 38                           # Entangling Roots' State, the bramble patch (6 yd; the BM circle is the truth)
AN_ROOTS_ALT = 838
AN_LAND = 838                           # Grasping Vines: the landing burst (anim 130, shake 4)
AN_VOLLEY = 6159                        # Thorn Volley: missiles to five players
AN_VOLLEY_ALT = 8083
AN_THORNS = 7460                        # Thorns (25777): the lasting State, never SV 201
AN_BOLT = 173
AN_HEAL = 58
AN_SLUMBER = 87                         # Druid's Slumber cast hands only (the State is a stun pose): never on the boss
AN_SLUMBER_ALT = 2916

# ===== KR Kresh (CDI 5126, stock turtle, ruling #26 B amended) =====

DISPLAY_KRESH = 5126                    # SeaTurtle blue (4.4 x 2.7 x 2.4 yd; model info 0.35 / 0.8: check melee reach)
KR_SHELL = SV_ANCIENT_SHELL             # Ancient Shell (-50% / -75%): the scaled bubble
KR_SHELL_ALT = 7425                     # the unscaled Shell Shield
KR_SLIDE = 867                          # Charge's trail and dust along the Shell Slide lane
KR_QUAKE = 8083                         # Impact and Cavern Quake: the 13 yd ring and shake 6
KR_QUAKE_ALT = 358
KR_SPIN_SPLASH = 7680                   # Righting Spin's end: WaterElemental impact (an InstantAreaKit)
# The stun look for his "on his back" window (D2 wires one; the stock turtle has no anim 14, so these are stars
# overhead only). All three are StunSwirl_State_Head with no animation (kits 7326, 7377, 10206), one StateKit each.
KR_STUN = 8538
KR_STUN_ALT = 8645
KR_STUN_ALT_2 = 11065
KR_STUN_CANDIDATES = (KR_STUN, KR_STUN_ALT, KR_STUN_ALT_2)

# ===== CB Lord Cobrahn =====

DISPLAY_COBRAHN = 4213                  # NightElfMale x1.2 (model info 0.467 / 1.8)
DISPLAY_SERPENT = 4435                  # Serpent green x1.5 (13.5 x 4.2 x 2 yd; model info 1.5 / 1.875), Dream Serpent
DISPLAY_SERPENT_ALT = 25164             # brown x1.6
CB_RECOIL = SHIPPED_RED_AURA            # Recoil (both bodies +25%) and One Soul's stacking State
CB_RECOIL_ALT = SHIPPED_KEENED_SKULL
CB_ONE_SOUL = SHIPPED_RED_AURA
CB_HEAL = 58
CB_BOLT = 173
CB_MERGE = 813                          # Cobrahn Serpent Form: DruidMorph_Impact_Base, then the transform to CDI 4435
CB_VENOM = 10683                        # Poison Breath's green State tint (the venom on the tank)
CB_VENOM_ALT = 19                       # a Poison burst
CB_TERROR_AWAKE = SHIPPED_RED_AURA      # Waking Nightmare (awake)
CB_TERROR_DREAM = SHIPPED_CORRUPTION_DOTS   # Deep Terrors (dream): shadow dots, two looks for two worlds
CB_TERROR_DREAM_ALT = SHIPPED_KEENED_SKULL
CB_SHUDDER = 8083                       # the shake only
CB_RISE = 344                           # Twin Death rise: Resurrection_Low_Base
CB_WAKING_LIGHT = DW_WAKING_LIGHT       # heroic: the way back
CB_PORTAL = DW_PORTAL                   # heroic: the portal that never closes

# ===== PY Lord Pythas =====

DISPLAY_PYTHAS = 4214                   # NightElfMale x1.2
PY_STORM_STACK = SHIPPED_HAND_GLOW_CYAN     # Gathering Storm stack 1 (a hand glow stands in for a weapon crackle)
PY_STORM_ORBS = 37                      # LightningShield orbs from stack 2
PY_STORM_ORBS_ALT = SHIPPED_STATIC_BIG
PY_STRIKE = SHIPPED_CALL_LIGHTNING      # the Thunderstorm landing on a stalker
PY_STRIKE_ALT = 3
PY_CLAP = 145                           # Thunderclap: ring 13 yd, shake 3, Slow_Impact_Base on the slowed
PY_BOLT = 173
PY_CLOUD = 8999                         # LightningStorm_Cloud_State (16 x 16 x 15 yd) on a stalker
PY_CLOUD_ALT = 10461
PY_OVERLOAD = SHIPPED_CALL_LIGHTNING    # Rod overload burst (the disc is SHIPPED_LIGHTNING_DISC_DISPLAY)
PY_LEAP = 12500                         # Storm Leap: DustCloud_Land at the landing
PY_LEAP_ALT = 867
PY_EYE_ALT = 8377                       # Whirlwind_State_Base (the Eye of the Storm; the pick is the emote below)
EMOTE_WHIRLWIND = 382                   # STATE_WHIRLWIND (anim 126, night elf models have it)
GODI_ROD = GODI_THUNDERSPINE            # the Lightning Rod (clickable in the dream, planted when awake)

# ===== SK Skum =====

DISPLAY_SKUM = 4203                     # ThunderLizard black (11.9 x 5.4 x 6.0 yd; model info 1.2 / 1.75)
SK_STATIC = 7867                        # the player aura (arcanepower_state_chest State, lightning hands)
SK_STATIC_BIG = SHIPPED_STATIC_BIG      # Skum's own Static (small orbs on a 12 yd lizard otherwise)
SK_STATIC_BIG_ALT = 37
SK_DISCHARGE = 3                        # Call Lightning on a stalker at the carrier (plus a BM ring 8 yd)
SK_DISCHARGE_ALT = SHIPPED_CALL_LIGHTNING
SK_BOLT = 36                            # Chained Bolt (Chain Lightning: CE 743 ShockLightning)
SK_LANE = 867                           # Stampede trail along each pass
SK_DUST = 12200                         # a stalagmite broken, the paw
SK_QUAKE = 8083                         # a falling stalagmite's impact
GODI_STALAGMITE = 5073                  # Stalagmite01 (3.6 x 2.6 x 4.8 yd): the heroic drain object
GODI_STALAGTITE = 5072                  # Stalagtite01 (4.1 x 2.6 x 5.9 yd): the visible ceiling piece
EMOTE_READY_SPELL_OMNI = 474            # the paw (anim 52) and the serpent's rear

# ===== FD Deviate Faerie Dragon (rare) =====

DISPLAY_DRAGON = 1267                   # FaerieDragon (1.8 x 4.35 x 1.26 yd; model info 1 / 1; anims 16, 32 only)
FD_BLINK = 263                          # Blink: blink_impact_chest, instant area (out and in)
FD_BLINK_ALT = 255
FD_MIST = SV_MIST_BREATH                # Dream Mist breath with the scaled acidcloudbreath
FD_MIST_ALT = 10683
FD_MIST_ALT_2 = 7335
FD_FOG = 7320                           # the fog that hangs on heroic (an InstantAreaKit, blue-green x1)

# ===== LS Lord Serpentis and the Stable =====

DISPLAY_SERPENTIS = 4215                # NightElfMale x1.2
DISPLAY_ZEPHYRA = 2703                  # WindSerpent white x1.0 (model info 1 / 1)
DISPLAY_ZEPHYRA_ALT = 2705
DISPLAY_ZEPHYRA_ALT_2 = 7569
DISPLAY_RIPCLAW = 2573                  # Raptor red x1.75 (model info 1.88 / 2.63)
DISPLAY_RIPCLAW_ALT = 2574
DISPLAY_OLDCOIL = 25164                 # Serpent brown x1.6 (14.4 x 4.4 x 2.1 yd; model info 1.6 / 2.0)
DISPLAY_OLDCOIL_ALT = 4768
LS_NAME = 3239                          # Hunter's Mark State on the named player (his point is ONESHOT_POINT)
LS_NAME_ALT = SHIPPED_CAT_MARK_RED
LS_CONE = 4200                          # Zephyra's Lightning Breath (the breath attachment may not exist)
LS_POUNCE = 12500                       # Ripclaw lands: DustCloud_Land (never Pounce SV 3942)
LS_LUNGE = 867                          # Old Coil's lane
LS_LUNGE_ALT = 372
LS_SOOTHE = 6439                        # Soothe Animal on a pet's dream-self
LS_ASLEEP = 3379                        # a Zzz head State, no pose change (SV 4999 is never wired)
LS_FERAL = 870                          # Frenzy: BeastRageCaster head, red tint
LS_FERAL_ALT = 7481
LS_HEAL = 58
LS_GUARD = 8024                         # King's Guard
LS_GUARD_ALT = 7425
LS_KINGSBLOOD = 6682                    # Bloodlust hands State on the pet
LS_KINGSBLOOD_ALT = SHIPPED_RED_AURA
LS_RAISE = 344
LS_BOLT = 173
EMOTE_POINT = 25                        # ONESHOT_POINT (anim 84): "he points and names"

# ===== VD Verdan the Everliving =====

DISPLAY_VERDAN = 4256                   # BogBeast diseased x4.5 (model info 6.05 / 6.75), SetObjectScale per Overgrowth
DISPLAY_VINE = 8172                     # Deviate Lasher x0.5 at LIVING_VINE_SCALE (model info 0.5 / 0.75)
DISPLAY_VINE_ALT = 12962
DISPLAY_VINE_ALT_2 = 28634
VD_SLAM = SV_VERDAN_SLAM                # Slam and Earthshaker: the ring and shake after the raised arms
VD_SLAM_ALT = 8083
VD_VINES = 838                          # Grasping Vines (EntanglingRoots_State plus a burst)
VD_VINES_ALT = 38
VD_FEED = SHIPPED_VINE_BOND             # a vine feeds him: a thin State beam (a lot of beams on heroic)
VD_DRAG = SHIPPED_TENDRIL               # Lumbering drag: a thick channel beam to the dragged player
VD_PRUNE = SHIPPED_SPLINTER             # a vine cut (with ONESHOT_SUBMERGE 374)
VD_PRUNE_ALT = 12200
EMOTE_SPELLCAST_OMNI = 463              # the raise: anim 54 (a bog beast has 53 and 54, not 118)
EMOTE_EMERGE = 449                      # a vine takes root
EMOTE_SUBMERGE = 374                    # a vine is cut

# ===== MU Mutanus the Devourer, with Naralex and the Disciple =====

DISPLAY_MUTANUS = 4088                  # Murloc white x4 (4.1 x 3.5 x 5.6 yd; model info 1.67 / 6; no cast anims)
DISPLAY_NARALEX = 4216                  # NightElfMale, stand state SLEEP
DISPLAY_DISCIPLE = 1941                 # TaurenMale x1.2
DISPLAY_THORN_WAKING = 19034            # Lasher black x0.7 at WAKING_THORN_SCALE (model info 0.7 / 1.05)
DISPLAY_THORN_WAKING_ALT = 15296
DISPLAY_ECTOPLASM = 470                 # the four stock Nightmare Ectoplasm displays (Slime x1)
DISPLAY_ECTOPLASM_2 = 360
DISPLAY_ECTOPLASM_3 = 2028
DISPLAY_ECTOPLASM_4 = 358
DISPLAY_SHADE = 10553                   # Nightmare Phantasm shade x1.5 (model info 1.5 / 1.5): hard mode's pet
DISPLAY_ECHO_SERPENT = DISPLAY_SERPENT  # the hard mode's Cobrahn echo, under the ghost
MU_CAST = 87                            # Naralex's Nightmare: Precast and Cast hands ONLY, never the State
MU_CAST_ALT = 2916
MU_PORTAL = DW_PORTAL_RED               # Mutanus's portal (the red Nightmare Portal)
MU_PORTAL_ALT = DW_PORTAL
MU_AWAKENING = 274                      # the Disciple: Rejuvenation_Impact_Base, State anim 125
MU_OWL = 653                            # Owl Form (spell 8153): the Disciple flies ahead
GODI_THORN = GODI_SEED                  # Nightmare Vine on dream Naralex's body (size THORN_BODY_SIZE)
GODI_THORN_ALT = 3255
MU_THORN_PULL = SHIPPED_SPLINTER        # a thorn pulled
MU_THORN_PULL_ALT = 12200
MU_DEVOUR = 10906                       # Death Grip chain on each pulled unit (the jaws are STATE_SPECIALUNARMED 451)
MU_DEVOUR_ALT = 11055
MU_SWALLOW_PULL = 10906
MU_SWALLOW_PULL_ALT = 681
MU_FED = SHIPPED_RED_AURA               # Fed stacks
MU_GORGED = 4056                        # Gorged: red tint State (plus a script scale)
MU_GORGED_ALT = 6682
MU_CRACK = 358                          # Thundercrack: ring 13 yd, shake 4
MU_TERRIFY = 736                        # IntimidatingShout cast, shadow chest impact
MU_TERRIFY_ALT = SHIPPED_KEENED_SKULL
MU_OUT = 263                            # the Disciple pulls everyone out: a blink on each player
MU_OUT_ALT = 681
DISPLAY_SWALLOW_DISC = SHIPPED_VOID_DISC_DISPLAY  # the void disc (a creature display), at SWALLOW_DISC_SCALE
EMOTE_SPECIAL_UNARMED = 451             # Devour's open jaws (anim 118, the murloc has it)

# Quest NPCs (displays only; the creature rows are the quest WP's).
DISPLAY_TAMRA = 4290                    # Ebru's: NightElfFemale
DISPLAY_HALWEN = 4289                   # Nalpak's: TaurenMale
DISPLAY_MAGGLISH = 7221                 # GoblinMale

# Boss-code names (SpellVisual ids), their WP and the owners of every display / GO name.
BOSS_CODES = {
    "AN": "Anacondra", "KR": "Kresh", "CB": "Cobrahn", "PY": "Pythas", "SK": "Skum", "FD": "Faerie Dragon",
    "LS": "Serpentis", "VD": "Verdan", "MU": "Mutanus", "DW": "Shared Dream",
}
ALL_BOSSES = tuple(BOSS_CODES.values())
# Names under a boss prefix that are not SpellVisual ids (emotes, scales, colors).
NOT_SPELL_VISUAL_NAMES = frozenset({
    "EMOTE_WHIRLWIND", "EMOTE_READY_SPELL_OMNI", "EMOTE_POINT", "EMOTE_SPELLCAST_OMNI", "EMOTE_EMERGE",
    "EMOTE_SUBMERGE", "EMOTE_SPECIAL_UNARMED",
})
QUEST_OWNER = "Quest NPCs"
ALL_OWNERS = (*ALL_BOSSES, QUEST_OWNER)

# Which boss WP wires each DISPLAY_ / GODI_ / SHIPPED_ / SV_ name (a boss-code name belongs to its prefix's boss).
_OWNED = (
    ("Shared Dream", "DISPLAY_FRAGMENT", "DISPLAY_FRAGMENT_ALT", "DISPLAY_FRAGMENT_ALT_2", "GODI_SEED", "GODI_SEED_ALT",
     "GODI_SEED_ALT_2", "GODI_DREAM_PORTAL"),
    ("Anacondra", "DISPLAY_ANACONDRA", "SHIPPED_NATURE_DISC_DISPLAY", "GODI_SEED", "GODI_SEED_ALT", "GODI_SEED_ALT_2"),
    ("Kresh", "DISPLAY_KRESH", "SV_ANCIENT_SHELL"),
    ("Cobrahn", "DISPLAY_COBRAHN", "DISPLAY_SERPENT", "DISPLAY_SERPENT_ALT", "SHIPPED_RED_AURA", "SHIPPED_KEENED_SKULL",
     "SHIPPED_CORRUPTION_DOTS"),
    ("Pythas", "DISPLAY_PYTHAS", "GODI_THUNDERSPINE", "GODI_ROD", "SHIPPED_HAND_GLOW_CYAN", "SHIPPED_STATIC_BIG",
     "SHIPPED_CALL_LIGHTNING", "SHIPPED_LIGHTNING_DISC_DISPLAY"),
    ("Skum", "DISPLAY_SKUM", "GODI_STALAGMITE", "GODI_STALAGTITE", "SHIPPED_STATIC_BIG", "SHIPPED_CALL_LIGHTNING",
     "SHIPPED_LIGHTNING_DISC_DISPLAY"),
    ("Faerie Dragon", "DISPLAY_DRAGON", "SV_MIST_BREATH"),
    ("Serpentis", "DISPLAY_SERPENTIS", "DISPLAY_ZEPHYRA", "DISPLAY_ZEPHYRA_ALT", "DISPLAY_ZEPHYRA_ALT_2",
     "DISPLAY_RIPCLAW", "DISPLAY_RIPCLAW_ALT", "DISPLAY_OLDCOIL", "DISPLAY_OLDCOIL_ALT", "SHIPPED_CAT_MARK_RED",
     "SHIPPED_RED_AURA"),
    ("Verdan", "DISPLAY_VERDAN", "DISPLAY_VINE", "DISPLAY_VINE_ALT", "DISPLAY_VINE_ALT_2", "SV_VERDAN_SLAM",
     "SHIPPED_VINE_BOND", "SHIPPED_TENDRIL", "SHIPPED_SPLINTER"),
    ("Mutanus", "DISPLAY_MUTANUS", "DISPLAY_NARALEX", "DISPLAY_DISCIPLE", "DISPLAY_THORN_WAKING",
     "DISPLAY_THORN_WAKING_ALT", "DISPLAY_ECTOPLASM", "DISPLAY_ECTOPLASM_2", "DISPLAY_ECTOPLASM_3",
     "DISPLAY_ECTOPLASM_4", "DISPLAY_SHADE", "DISPLAY_ECHO_SERPENT", "DISPLAY_SWALLOW_DISC", "GODI_THORN",
     "GODI_THORN_ALT", "SHIPPED_VOID_DISC_DISPLAY", "SHIPPED_RED_AURA", "SHIPPED_SPLINTER", "SHIPPED_KEENED_SKULL"),
    (QUEST_OWNER, "DISPLAY_TAMRA", "DISPLAY_HALWEN", "DISPLAY_MAGGLISH"),
)


def _build_owners() -> dict[str, tuple[str, ...]]:
    owners: dict[str, list[str]] = {}
    for boss, *names in _OWNED:
        for name in names:
            if boss not in owners.setdefault(name, []):
                owners[name].append(boss)
    return {name: tuple(bosses) for name, bosses in owners.items()}


OWNERS = _build_owners()
# The stalker skins every kit helper wears: every boss with a kit helper asks for them.
OWNERS["DISPLAY_INVISIBLE_STALKER"] = ALL_BOSSES
OWNERS["DISPLAY_INVISIBLE_STALKER_ALT"] = ALL_BOSSES
_BOSS_PREFIXES = tuple(f"{code}_" for code in BOSS_CODES)


def owners_of(name: str) -> tuple[str, ...]:
    """The WPs that wire a constant (a boss-code name has its prefix's boss; the rest are in OWNERS)."""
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


# Every stock SpellVisual id above (the SpellVisual existence check): the boss-code constants and the `SV_*_FALLBACK`
# ints minus minted and shipped.
STOCK_SPELL_VISUALS = tuple(sorted(
    (_spell_visuals() | {value for name, value in globals().items()
                         if name.startswith("SV_") and name.endswith("_FALLBACK") and type(value) is int})
    - set(MINTED_SPELL_VISUALS) - set(SHIPPED_SPELL_VISUALS)
))

_NOT_STOCK_DISPLAYS = set(MINTED_CREATURE_DISPLAYS) | set(SHIPPED_CREATURE_DISPLAYS)
STOCK_CREATURE_DISPLAYS = tuple(sorted(
    {value for name, value in globals().items() if name.startswith("DISPLAY_") and type(value) is int}
    - _NOT_STOCK_DISPLAYS))
# The GO fallbacks are stock displays too (they are checked for existence like the primaries).
STOCK_GAMEOBJECT_DISPLAYS = tuple(sorted(
    {value for name, value in globals().items() if name.startswith("GODI_") and type(value) is int}
    - set(MINTED_GAMEOBJECT_DISPLAYS)))
