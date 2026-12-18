"""
Stormwind Stockade build, WP V: the visual ids the boss files use, one place (not loaded on its own: the leading
underscore keeps the package loader from treating it as a declaration file; boss files import it with
`from ._visuals import ...`, like `_common.py` and uldaman/_visuals.py). A boss WP asks for a change in its report;
nobody else edits this file.

Source: .agents/plans/stormwind-stockade-build/stormwind-stockade-build.VISUALS-REPORT.md "Per-boss id list" and the
per-boss digests of HANDOFF s3.5 / s3.10 (ids, kits, mesh bounds and textures read, nothing rendered, so every look is
unconfirmed until seen in game), with the user rulings of HANDOFF s10 (s7 ruled as recommended: #29 A the nine WRONG
looks replaced by the picks; #20 Bazil fights in Hamhock's hall from the pull on every difficulty, so his smoke looks
sit on the hall floor, not in his chamber).

Five kinds of constant:

- MINTED (client patch-M, by apps/dbc-tools/patch_stormwind_stockade_vfx_models.py): `SV_*` (90950-90958). They must
  equal the patch script's constants (lib/test_stormwind_stockade_vfx.py pins it), all inside the reserved block of
  ids.yaml `stormwind_stockade`. No creature display, GO display or sound is minted.
- SHIPPED (already in patch-M or the working copy: Deadmines / Blackrock / Scarlet Monastery / Zul'Gurub /
  Gnomeregan / Uldaman / the class reworks): nothing ships for them. Names start with `SHIPPED_`.
- STOCK: ids that already exist in the 3.3.5 client. Nothing ships and no id is minted.
- TELEGRAPH MARKERS (kit displays 91000-93999: the BM cones, discs, rings) are not named here: the boss files use the
  mod-boss-mechanics registry kinds and `Color(...)`, never a display id. The color words below are the BM color words
  of README "Colors".
- BOSS-CODE names (the spec's mechanic id prefixes): TG Targorr, BR Bruegal, DW Dextren, KD Kam, HH Hamhock, BT Bazil,
  HM the hard mode (Storm the Room), QN the quest NPCs, HS the hostages (shared).

Prefixes tell the table of an id: `SV_` / `SHIPPED_` / `<boss code>_` are SpellVisual ids, `DISPLAY_` creature
displays, `GODI_` gameobject displays. A few boss-code names hold something that is NOT a SpellVisual id (a marker
color word, a scale, a width): see `NOT_SPELL_VISUAL_NAMES`; the derived tuples skip them. `*_ALT` / `*_FALLBACK`
names are the VR alternates (one-constant swaps if the playtest rejects the pick; `_ALT_2` a second one). Every minted
row has a `*_FALLBACK` (the stock or shipped look).

Never wired (HANDOFF s3.10, the WRONG looks; the test pins each): SV 121 as a channel (only the kill burst), 712, 804 as
a cloud, 6944 on Kam (right only on Hamhock's Static), 1506, 1164 as a cloud or aura (only its cast kit as the palm),
211, 10387, 1305, and SV 68 / 8371 as the chain (SV 12156 is the chain; SV 68 is only Bruegal's cast kit). SV 345 and
3442 are one-shot flashes (the raise only); SV 2519 is a single chest puff (a hit, never the keg blast).

How to wire a SpellVisual: put the id in the custom spell's `SpellVisualID_1`. A STATE look plays on every unit that
carries the aura. An impact kit plays once, so a lasting effect re-casts it every 2-3 s or uses a lasting twin. A State
chain (SV 12156) draws from the aura's CASTER to its holder: the caster is a stalker at the wall, the pile, the corner
or the keg creature, never the holder itself.

Colors (VR 11, 19): BM black never on the Stockade floor (the root WMO floors average RGB (88, 84, 71) and (80, 78, 64),
black does not read on them). Powder trails are white, catches yellow, bodies red, the duel timer ring red.
"""

# --- Colors (marker words of mod-boss-mechanics README "Colors") ---------------------------------------------------

TRAIL_MARKER_COLOR = "white"            # Kam's powder trails (VR 11; PT1: the strips no longer draw, the rope does)
CATCH_MARKER_COLOR = "yellow"           # Hamhock's catch circle (3 yd)
BODY_MARKER_COLOR = "red"               # Hamhock's body circle (8 yd, heroic 6 yd)
BAZIL_CIRCLE_COLOR = "red"              # Out of the Smoke 4 yd, the Stalk circles
DUEL_TIMER_COLOR = "red"                # the hard mode's 30 s duel timer ring (friendly nameplates are off by default)
FORBIDDEN_MARKER_COLORS = ("black",)    # BM black darkens the dark floors: no Stockade marker uses it

# --- Minted (patch-M) -------------------------------------------------------------------------------------------------

# SpellVisual ids (SpellVisual = Kit = EffectName number where they have them; the patch script has the rows).
SV_SMOKE_CLOUD = 90950          # State on the Base: Ascension Tol Dagor smoke bomb at scale 0.25 (about 10 yd across)
SV_ROOM_SMOKE = 90951           # the same model at scale 0.6 (about 25 yd across): the hard mode's Lights Out
SV_LANTERN_5 = 90952            # State on the Base: stock flare_state_base at 0.72 (about 5 yd): a lantern's light
SV_LANTERN_8 = 90953            # the same at 1.15 (about 8 yd): Dextren's trio's lantern
SV_CHAINS_CHEST = 90954         # State on the chest: Ascension Custom_Chains_Chest (optional; fallback SV 12156 alone)
SV_BLADE_FLURRY = 90955         # State on the Base: Ascension rogue_bladeflurry at 1.5 (optional; fallback SV 90376)
SV_SHROUDED = 90956             # State: a gray body tint 0x7E7E7E, no particles (fallback SV 1845)
SV_POWDER_SPARK = 90957         # State: stratholmefiresmokeembers x0.35 plus the stock sparktrail (fallback SV 10141)
SV_FUSE_ROPE = 90958            # State chain: SV 9759's rope (chain effect 267), caster to holder (fallback SV 12156)
MINTED_SPELL_VISUALS = (
    SV_SMOKE_CLOUD, SV_ROOM_SMOKE, SV_LANTERN_5, SV_LANTERN_8, SV_CHAINS_CHEST, SV_BLADE_FLURRY, SV_SHROUDED,
    SV_POWDER_SPARK, SV_FUSE_ROPE,
)
SV_OPTIONAL = (SV_CHAINS_CHEST, SV_BLADE_FLURRY, SV_SHROUDED, SV_POWDER_SPARK, SV_FUSE_ROPE)    # each has a fallback

SHROUDED_TINT = 0x7E7E7E        # CharProc 1 body tint of SV 90956 (information; the patch script mints it)

# --- Shipped (patch-M and the working copy) ---------------------------------------------------------------------------

SHIPPED_RED_AURA = 90554                # Scarlet Monastery deathknight_plaguestrikestatered State (the red aura)
SHIPPED_TORCH = 90603                   # Blackrock TorchSpell State in the right hand
SHIPPED_FLOOR_CRACK = 90651             # Blackrock Depths groundcrack_fire_state x0.35, a 10.3 yd quad
SHIPPED_FIRE_ZONE = 90508               # Deadmines flamezone x2.2
SHIPPED_FIRE_ZONE_ZG = 90900            # Zul'Gurub flamezone x1.65
SHIPPED_PLAGUE_STATE = 90854            # Gnomeregan SoulFunnel_Impact_Chest State with a purple tint (Devouring Plague)
SHIPPED_STATIC_STACKS = 90751           # Gnomeregan lightning State (Static alternate)
SHIPPED_CHOKING_SMOKE = 90810           # Uldaman StratholmeFireSmokeEmberM State (a player's choking)
SHIPPED_CAT_MARK_RED = 90903            # Zul'Gurub catmark_red head State (the Stalk, a fixate)
SHIPPED_SINGED = 90026                  # the Warlock rework's Immolate_State_Base with a tint
SHIPPED_FAN_OF_KNIVES = 90376           # the Rogue rework's Fan of Knives (the Flurry's fallback)
SHIPPED_EXECUTE = 90374                 # the Rogue rework's Execute copy (the chop's alternate)

SHIPPED_SPELL_VISUALS = (
    SHIPPED_RED_AURA, SHIPPED_TORCH, SHIPPED_FLOOR_CRACK, SHIPPED_FIRE_ZONE, SHIPPED_FIRE_ZONE_ZG,
    SHIPPED_PLAGUE_STATE, SHIPPED_STATIC_STACKS, SHIPPED_CHOKING_SMOKE, SHIPPED_CAT_MARK_RED, SHIPPED_SINGED,
    SHIPPED_FAN_OF_KNIVES, SHIPPED_EXECUTE,
)

# Shipped creature displays (Uldaman): the Dark Iron keg and its broken twin (creatures, untargetable).
SHIPPED_KEG_DISPLAY = 90875             # model info 0.6 / 1.0 live; creature scale 0.5 to 0.6 (1.4 to 1.6 yd)
SHIPPED_KEG_BROKEN_DISPLAY = 90876      # model info 0.6 / 0.6; creature scale 0.4
SHIPPED_CREATURE_DISPLAYS = (SHIPPED_KEG_DISPLAY, SHIPPED_KEG_BROKEN_DISPLAY)

# ===== Shared: displays, the stalker, the chain, the hostages =====

DISPLAY_INVISIBLE_STALKER = 11686       # the stalker skin every kit helper wears (chains, clouds, sparks, glows anchor)
DISPLAY_GUARDS = (2989, 2990, 2991, 2992)   # the Stormwind guard look (HumanMale, Tabard 6255): four equal-weight rows
DISPLAY_GUARD_FIXED = 2989              # the guard with the dialogue (a fixed display so the player recognizes him)
DISPLAY_INMATES = (2144, 2145, 2146, 2147, 2148)    # the stock inmate looks (Defias Captive ... Prisoner, Helm 15308)
DISPLAY_RIOTERS = (2148, 2145, 2146, 2147)          # the Defias Rioter 5043's four displays

HS_CHAIN = 12156                        # Obedience Chains: StateKit Beam_ChainIron caster to holder (SV 68 draws none)
HS_CHAIN_ALT = 14876                    # Blood Mirror (a blue-white spirit link)
HS_CHAIN_ALT_2 = 13219                  # Shackle (a channel; needs a channeling caster)
HS_CHAIN_CHEST = SV_CHAINS_CHEST        # optional chains on the chest, on top of the beam
HS_BREAK_FREE = 4343                    # Dispel Magic ring flash as the chains break (SV 1305 is a banish glow)
HS_BREAK_FREE_ALT = 8097                # Shatter (exploding_stone_impact)
HS_FEIGN_DEATH = 149                    # Feign Death (spell 5384): holds a living creature in the dead pose
HS_KNEEL_EMOTE_STATE = 75               # anim id (information: the kneel emote state; not a SpellVisual)

# ===== Targorr the Dread =====

DISPLAY_TARGORR = 517                   # OrcMaleWarriorLight BlackRock skin x1.2; model info 0.451 / 1.8
TG_CHOP_IMPACT = 250                    # Execute: both-hand BloodLust cast anim 57, a chest BloodyExplosion
TG_CHOP_IMPACT_ALT = SHIPPED_EXECUTE
TG_SHIELD = 8024                        # Spell Shield: a lasting chest State while the absorb holds
TG_SHIELD_START = 345                   # DefensiveStance impact: a one-shot at the raise (never the lasting look)
TG_SHIELD_ALT = 784                     # Power Word: Shield bubble
TG_EXECUTION_CHANNEL = 6682             # Bloodlust: BloodLust_State_Hand on both hands, a lasting State (5 s)
TG_EXECUTION_KILL = 121                 # blood burst on the victim at completion (never the channel)
TG_STAGGER = 6859                       # StunSwirl_State_Head (the orc has anim 14)
TG_STAGGER_SHAKE = 522                  # Knockdown once for the shake (its anim 121 is absent on the orc)
TG_CHAIN = HS_CHAIN                     # guards chained: a stalker at the wall casts it on each guard
TG_CHAIN_ALT = SV_CHAINS_CHEST
TG_BREAK_FREE = HS_BREAK_FREE
TG_BREAK_FREE_ALT = HS_BREAK_FREE_ALT
TG_FRENZY = 870                         # Enrage: BeastRageCaster on the head, a red body tint
TG_BLOOD_AXE = SHIPPED_RED_AURA         # Blood on the Axe stacks (apart from the Frenzy's tint)
TG_GRIP = 10906                         # Death Grip chain (heroic Dragged to the Block), then TG_STAGGER
TG_GRIP_ALT = 11055                     # Scourge Hook (an iron chain)
TG_SHATTER_PULSE = 8083                 # Ground Slam ring (heroic shield shatter pulse), shake 6
TG_SHATTER_PULSE_ALT = 145              # Thunder Clap flash

# ===== Bruegal Ironknuckle =====

DISPLAY_BRUEGAL = 2142                  # DwarfMale (player model: every anim); model info 0.347 / 1.5
BR_CAST = 68                            # Shackle's precast and cast kits as the 1.5 s cast ONLY (the aura is BR_CHAIN)
BR_CHAIN = HS_CHAIN                     # the chain between two players: A casts the State on B
BR_CHAIN_ALT = HS_CHAIN_ALT
BR_CHAIN_ALT_2 = HS_CHAIN_ALT_2
BR_CUFFS = SV_CHAINS_CHEST              # optional cuffs on a player
BR_SNAP = 10906                         # Death Grip: the drag to the midpoint (the position change is script)
BR_HAYMAKER = 2069                      # Uppercut (cast anim 16, impact anim 9)
BR_LUNGE = 867                          # Charge: ChargeTrail chest, DustCloud_Land base
BR_LUNGE_ALT = 2416                     # Sprint
BR_SHANK = 611                          # Shank at the draw (the claw impact)
BR_BLEED_TICK = 372                     # Rend: one BloodyExplosion flash per tick (the stock client has no bleed State)
BR_RATTLE = 145                         # Thunder Clap at each cuffing (an impact, not a traveling pulse)
BR_RATTLE_ALT = 36

# ===== Dextren Ward =====

DISPLAY_DEXTREN = 2149                  # HumanMale ext 747; model info 0.306 / 1.5
DISPLAY_RISEN = 987                     # Hissing Ghoul (anim 203 eat present); model info 0.533 / 1.5
DISPLAY_RISEN_ALT = 1065                # Decrepit / Boneflayer Ghoul
DW_RISEN_GUARD_SCALE = 1.3              # the heroic Risen Guard is CDI 987 at 1.3 (never CDI 7848, a teal skeleton)
DW_RISEN_GUARD_ALT = 886                # Ghost Visual: a pale tint at 50 percent alpha on the guard display
DW_VIAL = 10712                         # Flask of Blight: the alchemy bottle missile, green burst (712: none)
DW_VIAL_ALT = 9705                      # Plague Vial
DW_VIAL_ALT_2 = 8944                    # Throw Tar Bottle
DW_RISE = 14312                         # Raise Dead (Shadowfang's rise): Shadow hands, SummonGhouls
DW_RISE_ALT = 634
DW_GNAW = 5724                          # Cannibalize: anim 203 and the food heal effect (8 s channel)
DW_FUMES = 761                          # Plague Cloud
DW_PLAGUE_APPLY = 346                   # Devouring Plague once at the apply (no State of its own)
DW_PLAGUE_STATE = SHIPPED_PLAGUE_STATE  # the 12 s look on every player
DW_CONE = 7431                          # Scouring Sands (about 34 degrees x 12.5 yd, narrower than the BM cone)
DW_FEAR = 247                           # the fear State (plays only with the aura)
DW_DUST_CLOUD = 14902                   # whiteradiationfog State on a stalker (about 9.4 yd across; SV 804 is WRONG)
DW_DUST_CLOUD_ALT = 10225               # blackradiationfog: BM black rule applies to dark floors, a fog alt only
DW_DUST_CLOUD_ALT_2 = SHIPPED_CHOKING_SMOKE
DW_FIXATE = 3239                        # Hunter's Mark: a red arrow over the chosen player
DW_FIXATE_ALT = SHIPPED_CAT_MARK_RED
DW_CHAIN = HS_CHAIN                     # guards bound in the corner: a corner stalker casts it
DW_FEIGN_DEATH = HS_FEIGN_DEATH         # the six bodies

# ===== Kam Deepfury =====

DISPLAY_KAM = 825                       # DwarfMale ext 1713 (the Dark Iron Dwarf 1051 look); model info 0.347 / 1.5
DISPLAY_KEG = SHIPPED_KEG_DISPLAY       # a creature, untargetable, casts the chain on its guard
DISPLAY_KEG_BROKEN = SHIPPED_KEG_BROKEN_DISPLAY
KEG_SCALE_RANGE = (0.5, 0.6)            # creature scale of CDI 90875 (2.7 yd model) -> 1.4 to 1.6 yd
KEG_BROKEN_SCALE = 0.4
GODI_KEG_ALT = 33                       # PowderKeg01 (0.62 x 0.71 x 0.97 yd) if the creature keg is rejected
GODI_KEG_FUSED_ALT = 112                # PowderKegFused (the swap when a spark nears)
GODI_KEG_WRECK_ALT = 9                  # BrokenBarrel02 (1.66 x 1.4 x 1.05) as the wreck
KD_CHAIN = HS_CHAIN                     # the keg creature casts it on its guard
KD_SPARK = 10141                        # stratholmefiresmokeembers x0.35 State on a moving stalker (SV 6944 is WRONG)
KD_SPARK_ALT = SV_POWDER_SPARK          # embers plus the stock sparktrail
KD_SPARK_ALT_2 = 12528                  # Treasure Sparkle
KD_SPARK_ALT_3 = 12998                  # sparktrail x0.5 missile
KD_MATCH_THROW = 3819                   # the match flung: the throw pose (anim 107), then KD_SPARK
KD_BLAST = 1463                         # Self Destruct: FireNova ring and Bomb_ExplosionA on the keg
KD_BLAST_ALT = 889
KD_FLOOR = SHIPPED_FLOOR_CRACK          # burning floor on a stalker at the wall, plus the BM 180 degree cone
KD_FLOOR_ALT = SHIPPED_FIRE_ZONE
KD_BOMB = 3819                          # Dark Iron Bomb throw
KD_BOMB_FIRE = SHIPPED_FIRE_ZONE        # heroic 6 s patches on a stalker at each landing
KD_BOMB_FIRE_ALT = SHIPPED_FIRE_ZONE_ZG
KD_SHIELD = 8024                        # Shield Up (6 s) as a State
KD_SHIELD_START = 3442                  # Shield Block once at the raise (one flash)
KD_SLAM = 1103                          # Shield Slam
KD_SINGED = SHIPPED_SINGED
KD_MATCH_FLASH = 2519                   # the heroic 15 percent flash on each player (a hit; never the keg blast)
KD_STAMP_FLASH = 2519                   # a spark stamped out
KD_TRAIL_WIDTH = 2.0                    # yards: the BM `Line` per trail (the bots' keep-off; PT1: no longer drawn)
# PT1 (user 2026-12-18): the fuse is a rope, not a drawn line: a Chain Anchor 301536 at every trail vertex holds the
# State chain from the one before it (Kam's spell 216769), so a trail of n points is n - 1 rope segments.
KD_ROPE = SV_FUSE_ROPE                  # Rope Beam 43368's rope (SV 9759's chain effect 267) as a State: no channel
KD_ROPE_FALLBACK = HS_CHAIN             # the iron chain State (SV 12156), one constant away

# ===== Hamhock =====

DISPLAY_HAMHOCK = 3250                  # OgreMage yellow skin (1.05 x 2.29 x 2.96 yd); model info 1.0 / 1.5
DISPLAY_HAMHOCK_ALT = 415               # plain Ogre, same size
HH_CATCH_COLOR = CATCH_MARKER_COLOR     # BM Circle 3 yd, yellow
HH_BODY_COLOR = BODY_MARKER_COLOR       # BM Circle 8 yd (heroic 6 yd), red
HH_LAND_SOFT = 12200                    # Jump Land: DustCloud_Land x2 (a catch)
HH_LAND_SOFT_ALT = 12500                # Leap
HH_LAND_HARD = 8083                     # Ground Slam ring, shake 6 (a guard or body hits the stone)
HH_LAND_HARD_BLOOD = 121                # blood burst on the guard (never on a bystander)
HH_LAND_HARD_ALT = 10996                # Boulder at x4 (a 2 yd rock) for a thrown inmate (SV 1506 is WRONG)
HH_LIGHTNING = 36                       # Chain Lightning (jump beams cast struck-to-next, else the chest impact)
HH_STATIC = 6944                        # LightningShield_State_Base: three blue orbs (RIGHT here, WRONG on Kam)
HH_STATIC_ALT = 37                      # Lightning Shield with hands and an impact
HH_STATIC_ALT_2 = SHIPPED_STATIC_STACKS
HH_CRUSH = 11023                        # Crush: the cast only (anim 58, both fists raised); it lands as a knife flurry
HH_CRUSH_LAND = 8083                    # the slam at the landing
HH_BLOODLUST = 6682
HH_BLOOD_STONE = SHIPPED_RED_AURA       # Blood on the Stone stacks
HH_WINDED = 84                          # Dazed: stars (a tooltip alone is acceptable)
HH_FEIGN_DEATH = HS_FEIGN_DEATH         # the heroic Dead Inmate props (CDI 2144 to 2148)
HH_CHAIN = HS_CHAIN                     # chains on the pile from a stalker
HH_CHARGE = 867                         # PT1: his charge to a guard (Charge 100: trail and landing dust)

# ===== Bazil Thredd (normal and heroic; he fights in Hamhock's hall from the pull: these sit on the hall floor) ====

DISPLAY_BAZIL = 1621                    # HumanMale ext 328; model info 0.306 / 1.5
BT_RALLY = 246                          # Battle Shout
BT_SMOKE_BOMB_PALM = 1164               # Smoke Bomb's CAST KIT only (anim 16); its State is a stun pose
BT_CLOUD = SV_SMOKE_CLOUD               # a lasting State on a stalker at the drop (5 yd; heroic seven clouds)
BT_CLOUD_FALLBACK = 14902               # whiteradiationfog (about 9.4 yd across)
BT_CLOUD_ALT = 10225                    # blackradiationfog: a gray stone floor; keep it a last resort (VR 11)
BT_CHOKE = SHIPPED_CHOKING_SMOKE        # the player's choking in the cloud
BT_CHOKE_ALT = 2718                     # Ghost_state wisps
BT_SHROUDED = SV_SHROUDED               # Bazil in his smoke (75 percent less)
BT_SHROUDED_FALLBACK = 1845             # the stock Stoned tint
BT_VANISH = 255                         # the fade State (procs 7 and 14)
BT_MARK = 3239                          # Hunter's Mark
BT_MARK_ALT = SHIPPED_CAT_MARK_RED
BT_STRIKE = 155                         # Ambush (anim 85, the human has it)
BT_DASH = 867                           # Charge trail and dust, then BT_VANISH
BT_FLURRY = SV_BLADE_FLURRY             # the blades State on the Base (the BM Frontal draws the cone)
BT_FLURRY_FALLBACK = SHIPPED_FAN_OF_KNIVES
BT_FLURRY_ALT = 10704                   # warrior_bladestorm State
BT_CLEAR_CLOUD = 12200                  # a dust poof on the cloud's stalker as its aura is removed
BT_CLEAR_CLOUD_ALT = 8083
BT_RILED = SHIPPED_RED_AURA

# ===== The hard mode: Storm the Room =====

HM_TORCH = SHIPPED_TORCH                # the guard's torch; a cloud's aura is removed with HM_TORCH_CLEAR
HM_TORCH_CLEAR = 12200
HM_SHIELD_BASH = 42                     # Targorr's trio
HM_SHIELD = TG_SHIELD                   # the Headsman's 5,000 shield
HM_EXECUTION_CHANNEL = TG_EXECUTION_CHANNEL
HM_EXECUTION_KILL = TG_EXECUTION_KILL
HM_BOMB = 148                           # Throw Dynamite (Kam's trio's leftover bombs)
HM_BOMB_ALT = 3819
HM_SPARK = KD_SPARK                     # the Sapper's keg and spark
HM_PIN = 683                            # Net
DISPLAY_HEADSMAN = 2440                 # Defias Taskmaster (ext 940: hood Helm 15308), with an axe
DISPLAY_BOTTLE_MAN = 2149               # Dextren's look
DISPLAY_SAPPER = 3487                   # Dark Iron Demolitionist (ext 1745)
DISPLAY_SAPPER_ALT = 3490
DISPLAY_SAPPER_ALT_2 = 3954
DISPLAY_BRUTE = 415                     # Ogre (1.05 x 2.29 x 2.96 yd)
DISPLAY_BRUTE_ALT = 3250
DISPLAY_MARZON = 2045                   # HumanMale ext 657 (hood Helm 15396), hostile on a new entry
HM_MARZON_FADE = 255                    # in and out of the smoke
HM_STALK = SHIPPED_CAT_MARK_RED         # the Stalk marks a guard
HM_STALK_ALT = 3239
HM_ESCAPE = SV_SMOKE_CLOUD              # Marzon's smoke at his feet, then despawn
HM_ESCAPE_ALT = 255
HM_LANTERN_5 = SV_LANTERN_5             # a living guard's light (5 yd); the BM `Stack` circle carries the rule
HM_LANTERN_8 = SV_LANTERN_8             # Dextren's trio's guards (8 yd); SV 10387 climbs 8.5 yd and is WRONG
HM_LANTERN_FALLBACK = SHIPPED_TORCH     # the torch alone
HM_ROOM_SMOKE = SV_ROOM_SMOKE           # Lights Out: one stalker at the chamber center (25 yd across)
HM_ROOM_SMOKE_FALLBACK = 14902          # four stalkers on the stock fog
HM_SMASH_LAMPS = 8083                   # a ring and shake 6 when the cloud rises
HM_TIMER_COLOR = DUEL_TIMER_COLOR       # BM `Timer ring` under each dueling guard

# ===== Quest NPCs =====

DISPLAY_MARLOWE = 2989                  # Guard Sergeant Marlowe (a Stockade Guard look), faction 35
DISPLAY_MARLOWE_ALT = 3167              # Stormwind City Guard (ext 346, plate)

# Boss-code names that do NOT hold a SpellVisual id (display ids, scales, widths, anim ids, colors, tuples).
BOSS_CODE_DISPLAY_NAMES = frozenset({
    "DW_RISEN_GUARD_SCALE", "KD_TRAIL_WIDTH", "HH_CATCH_COLOR", "HH_BODY_COLOR", "HM_TIMER_COLOR",
    "HS_KNEEL_EMOTE_STATE",
})
NOT_SPELL_VISUAL_NAMES = BOSS_CODE_DISPLAY_NAMES

_BOSS_PREFIXES = ("HS_", "TG_", "BR_", "DW_", "KD_", "HH_", "BT_", "HM_", "QN_")


def _spell_visuals() -> set[int]:
    """Every SpellVisual id named above by a boss-code constant (an int constant whose prefix is a boss code)."""
    values = set()
    for name, value in globals().items():
        if name.startswith(_BOSS_PREFIXES) and type(value) is int and name not in NOT_SPELL_VISUAL_NAMES:
            values.add(value)
    return values


# Every stock SpellVisual id above (the SpellVisual existence check): the boss-code constants minus minted and shipped.
STOCK_SPELL_VISUALS = tuple(sorted(_spell_visuals() - set(MINTED_SPELL_VISUALS) - set(SHIPPED_SPELL_VISUALS)))

_DISPLAY_TUPLES = ("DISPLAY_GUARDS", "DISPLAY_INMATES", "DISPLAY_RIOTERS")
STOCK_CREATURE_DISPLAYS = tuple(sorted(
    ({value for name, value in globals().items() if name.startswith("DISPLAY_") and type(value) is int}
     | {v for name in _DISPLAY_TUPLES for v in globals()[name]}) - set(SHIPPED_CREATURE_DISPLAYS)))
STOCK_GAMEOBJECT_DISPLAYS = tuple(sorted({
    value for name, value in globals().items() if name.startswith("GODI_") and type(value) is int
}))
