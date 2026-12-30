"""
Razorfen Downs build, WP V: the visual ids the encounter files use, one place (not loaded on its own: the leading
underscore keeps the package loader from treating it as a declaration file; boss files import it with
`from ._visuals import ...`, like `_common.py` and blackfathom_deeps/_visuals.py). A boss WP asks for a change in its
report; nobody else edits this file.

Source: .agents/plans/razorfen-downs-build/razorfen-downs-build.VISUALS-REPORT.md (Part 1 per boss, the headline
findings) and HANDOFF s3.10 with the user rulings of s7 (all ruled 2026-12-12): #3 A, #31 A (the strand is a ChannelKit
copy of Web Beam plus the BM Line), #32 A (Glutton's corpses on stand state DEAD, fallback ready), #33 A with C as the
fallback (Krasus's model at a server scale that offsets his 1.9), #36 A (the Phylactery is a stock GODI: 8365, else
8122), #37 A (the Captain wears the Horde CTF flag State).

Ids, kits, mesh bounds and textures were read, nothing was rendered, so every look is unconfirmed until seen in game
(the "V smoke" list in razorfen-downs-build.GM-TASKS.md).

Kinds of constant (as blackfathom_deeps/_visuals.py):

- MINTED (client patch-M, by apps/dbc-tools/patch_razorfen_downs_vfx_models.py): `SV_*` (94140-94151). They must equal
  the patch script's constants (lib/test_razorfen_downs_vfx.py pins it), all inside the reserved block of ids.yaml
  `razorfen_downs`. No creature display, game object display or sound is minted: every look is a stock CDI or GODI and
  CDI/CMD 90400-90419 stay held (the end NPC's fallback only). 94152 (Frenzy State, optional in the handoff) is not
  minted: the stock SV 870 (red tint State plus head glow) is VR's pick for Ravenous.
- SHIPPED (already in patch-M or the working copy: earlier builds): `SHIPPED_*`.
- STOCK: ids that already exist in the 3.3.5 client. Nothing ships.
- TELEGRAPH MARKERS (kit displays 91000-93999) are not named here: the boss files use the mod-boss-mechanics registry
  kinds and `Color(...)`.
- BOSS-CODE names (the spec's mechanic id prefixes): ID The Idol, TK Tuten'kash, MO Mordresh, GL Glutton, RG
  Ragglesnout, AM Amnennar, LC The Long Cold (the hard mode).

Prefixes tell the table of an id: `SV_` / `SHIPPED_` / `<boss code>_` are SpellVisual ids, `DISPLAY_` creature
displays, `GODI_` gameobject displays. Floats are scales and never ids. `*_ALT` are VR alternates (one-constant swaps
if the playtest rejects the pick).

Looks that must NOT be wired as an id (HANDOFF s3.10 "never wired"; the test pins them): Flame Breath 9573 unscaled
(SV 1483 reaches 104 yd), Flame Strike 36731 unscaled (SV 8989 is 23 yd across), Slime Pool 66882 (SV 118, a one-shot
cloud) as the Bile pool, Pounce 9005 (SV 3942, a stun swirl), Explode 25699 at stock size as Bone Burst (SV 963 is
Mordresh's own nova, wired only as MO_NOVA), the stock Blizzard 9490 and Death and Decay 9735 (dynobject kits: nothing
shows on a stalker) and Frost Armor 124 (no State).

SCALES (read before wiring a display): `Unit::SetDisplayId(id, scale)` sets the OBJECT scale and the client multiplies
it by the display row's own CreatureModelScale. `creature_model_info` radius and reach are the values AT OBJECT SCALE 1
and the core multiplies them by the object scale.
"""

# --- Colors -----------------------------------------------------------------------------------------------------------

# BM marker colors (mod-boss-mechanics README "Colors").
MARKER_DEFAULT = "red"                  # what hurts
MARKER_GET_IN = "blue"                  # get-in: Soak, Stack
MARKER_LINGERING = "yellow"             # a lingering harmless zone, a live strand (BM Line 2 yd wide)
MARKER_BONE_BURST = "red"               # ruling #37 A: Bone Burst is red and smaller than Mordresh's nova
BM_COLORS = ("red", "yellow", "blue", "purple", "orange", "green", "teal", "white", "black")

# --- Minted (patch-M) -------------------------------------------------------------------------------------------------

# SpellVisual ids. The patch script has the rows (SpellVisual = Kit = EffectName number where they have them).
SV_STRIKE = 94140               # Flame Strike: SV 8989, ground flame at 0.65 (about 10 yd across)
SV_BREATH = 94141               # Flame Breath: SV 1483 with the dragon breath at 0.38 (about 40 yd, ruling #20)
SV_BELCH_BURST = 94142          # Belch burst: SV 118's poison cloud at 0.5 (about a 10 yd circle)
SV_BONE_BURST = 94143           # Bone Burst: SV 963's fire nova ring at 0.45 (about 5 yd)
SV_STRAND = 94144               # the strand: a ChannelKit copy of Web Beam SV 14782 (the white web cord, chain 970)
SV_POUNCE = 94145               # Pounce impact: SV 3942 without its stun swirl and the missing cast anim
SV_STORM_6 = 94146              # Blizzard storm State on a stalker at 0.55 (about a 6 yd radius, ruling #26)
SV_STORM_5 = 94147              # ramp storm State on a stalker at 0.235 (5 yd across, a 2.5 yd radius, ruling #25 A)
SV_DECAY = 94148                # Death and Decay State on a stalker: the runes at 2.1 (about a 8 yd radius)
SV_FROST_NOVA_8 = 94149         # the spectre's Frost Nova: SV 17 at 0.62 (about an 8 yd radius), no big State
SV_SHADOW_BURST = 94150         # the shadow burst at 0.65 (about 8 yd): Ragglesnout's and the shadow spectre's nova
SV_FROST_ARMOR = 94151          # Frost Armor with a lasting State: an ice tint plus the head frost
SV_FLAME_SPIT = 94153           # Flame Spit: SV 516's fireball at a point, Fire Blast's burst (5 yd) where it lands
MINTED_SPELL_VISUALS = (SV_STRIKE, SV_BREATH, SV_BELCH_BURST, SV_BONE_BURST, SV_STRAND, SV_POUNCE, SV_STORM_6,
                        SV_STORM_5, SV_DECAY, SV_FROST_NOVA_8, SV_SHADOW_BURST, SV_FROST_ARMOR, SV_FLAME_SPIT)
MINTED_CREATURE_DISPLAYS = ()   # every wave unit and the end NPC are stock displays (VR headline 1)
MINTED_GAMEOBJECT_DISPLAYS = ()  # ruling #36 A: the Phylactery is stock GODI 8365 (else 8122)

# Their fallbacks (what a boss uses if the playtest rejects the minted look); absent means none (the BM shape is the
# truth: the stock rows are WRONG, see the module docstring).
SV_BELCH_BURST_FALLBACK = 7335          # Noxious Breath's 12 yd stream (VR: wrong shape for a circle, plays)
SV_BONE_BURST_FALLBACK = 963            # Mordresh's own nova (RISKY: identical to the 10 yd one)
SV_FROST_NOVA_8_FALLBACK = 17           # stock Frost Nova (the State is large on one victim)
SV_SHADOW_BURST_FALLBACK = 7547         # Shadow_Fissure_Base x2.25 (Blackfathom Deeps' Void Blast, stock row)
SV_FROST_ARMOR_FALLBACK = 90856         # shipped Gnomeregan frost slow State

# Scale hints set on the creature or object, not in the DBC (floats on purpose: not ids).
END_NPC_SCALE = 1.0 / 1.9               # ruling #33 A: CDI 24976 (Krasus) has CreatureModelScale 1.9: this offsets it
END_NPC_FALLBACK_NOTE = "ruling #33 C: a new CDI in 90400-90419 (Krasus's model at scale 1.0) if the net scale fails"
CHEF_SCALE = 1.6                        # CDI 6109 (armored white warrior) at 1.6: a butcher's silhouette
CAPTAIN_SCALE = 1.3                     # CDI 4758 at about 1.3 for presence
PLAGUEMAW_SCALE = 1.4                   # CDI 6124 (zombie x1.5) at 1.4
TUTENKASH_SCALE = 1.0                   # CDI 7845 CryptFiend is already x2.5 in the display row
GLUTTON_SCALE = 1.0                     # CDI 7864 FleshGolem is already x1.45 in the display row
CHEF_WEAPON_ITEM = 2827                 # "Monster - Cleaver" (display 7431, no loot); never items 10772 or 1292
PATRON_MODEL_INFO = (0.348, 1.5)        # radius, reach of CDI 4755 at object scale 1 (the server row V mints)


# --- Shipped (patch-M and the working copy) ---------------------------------------------------------------------------

SHIPPED_GOO_AREA = 90342                # Deadmines goo 4 yd, persistent area: the Bile pool (never SV 118)
SHIPPED_GOO_STATE = 90343
SHIPPED_GROUNDED = 90956                # shipped gray tint State: Thick Hide
SHIPPED_DREAM_MIST_6 = 90558            # green fog 6 yd: Disease Cloud (VR pick; stock SV 1712 is only 3.7 yd)
SHIPPED_CURSE_HEAD = 90506              # head curse State: Curse of Tuten'kash
SHIPPED_FLAMEZONE_5 = 90900             # Zul'Gurub flamezone State (about 4.6 yd radius): Mordresh's burning fat patch
SHIPPED_SHADOW_DOTS = 94007             # Dire Maul shadow dots: Grave Rot
SHIPPED_FROST_SLOW = 90856              # Gnomeregan frost slow State: Deepening Cold
SHIPPED_SPELL_VISUALS = (
    SHIPPED_GOO_AREA, SHIPPED_GOO_STATE, SHIPPED_GROUNDED, SHIPPED_DREAM_MIST_6, SHIPPED_CURSE_HEAD,
    SHIPPED_FLAMEZONE_5, SHIPPED_SHADOW_DOTS, SHIPPED_FROST_SLOW,
)
SHIPPED_CREATURE_DISPLAYS = ()
SHIPPED_GAMEOBJECT_DISPLAYS = ()

# The invisible stalker skins every kit helper wears (CDI 30844 is Valithria's, CDI 11686 the shared one).
DISPLAY_INVISIBLE_STALKER = 30844
DISPLAY_INVISIBLE_STALKER_ALT = 11686

# ===== ID The Idol (Belnistrasz's wave: Chef, Captain, Patron, Flamecaller; Plaguemaw closes it) =====

DISPLAY_PATRON = 4755                   # QuillBoar Death's Head x1.0 (a creature_model_info row, server SQL)
DISPLAY_PATRON_ALT = 4645               # x1.2 (0/0 info: needs the same kind of row)
DISPLAY_FLAMECALLER = 6098              # QuillBoarCaster black x1.3, red robe, valid info (never 6100: stock Geomancer)
DISPLAY_CAPTAIN = 4758                  # armored Death's Head x1.25, valid info
DISPLAY_CHEF = 6109                     # armored white x1.25, valid info, at CHEF_SCALE
DISPLAY_PLAGUEMAW = 6124                # zombie x1.5, at PLAGUEMAW_SCALE
DISPLAY_BELNISTRASZ = 7851              # HumanMale ext 5372 (stock)
ID_STRIKE = SV_STRIKE                   # Flame Strike (circle 5 yd; the BM Circle draws it)
ID_BREATH = SV_BREATH                   # Flame Breath from the idol's mouth (stalker at the mouth with facing)
ID_FLAME_SPIT = SV_FLAME_SPIT           # the spit: a fireball that bursts at the circle's center
ID_HOOK = 11055                         # Scourge Hook 50335: anim 107 (absent on quilboars: fine) plus chain 502
ID_DEVOUR = 10890                       # Consume 49380 (DemoralizingShout ring plus shadow chest impact)
ID_BELCH = 7335                         # Noxious Breath 24818: the 12 yd acid stream (never SV 118)
ID_BELCH_BURST = SV_BELCH_BURST         # the 10 yd cloud under it
ID_BELCH_BURST_ALT = SV_BELCH_BURST_FALLBACK
ID_BILE = 2619                          # Bile Vomit 27807: acidliquidbreath stream (RFD owns it as the donor)
ID_BILE_POOL = SHIPPED_GOO_AREA         # the Bile pool's area form (Deadmines goo 4 yd; the vfx test pins it)
ID_BILE_POOL_STATE = SHIPPED_GOO_STATE  # the form Glutton wires
ID_CAPTAIN_FLAG = 6823                  # ruling #37 A: the Horde CTF flag State on the Captain (Chest)
ID_PATRON_GLOW = 6682                   # the hand-glow State on a Patron under the flag
ID_BLOODLUST = 7870                     # Bloodlust 2825 (heroic): cast anim 55, head burst, hands State
ID_FIREBALL = 516                       # Flamecaller Fireball 12466 (Fireball_Missile_High plus FireBlast)
ID_SHUTDOWN = 12774                     # stock Idol Shutdown Visual (kept: it plays as written)
ID_DOMINATE = 7645                      # Dominate Mind (Ragglesnout's, shared)

# ===== TK Tuten'kash (CDI 7845 CryptFiend x2.5 purple; anims 51-54, 124, 125, no 107 or 170) =====

DISPLAY_TUTENKASH = 7845
DISPLAY_TOMB_FIEND = 6842               # CryptFiend x0.5 green, valid info
DISPLAY_TOMB_REAVER = 3004              # CryptFiend x1, valid info
TK_STRAND = SV_STRAND                   # the strand cord (no stock alternate: the BM Line is the truth, ruling #31)
TK_STRAND_LINE_COLOR = MARKER_LINGERING  # a live strand: yellow lingering, 2 yd wide
TK_POUNCE = SV_POUNCE                   # the Pounce impact at the tug spot (never SV 3942)
TK_WEB = 684                            # Web 745 (tug, root hit) and the Web Spray fan: Web_Missile, Web_State
TK_WEB_SPRAY_ALT = 7613                 # stock Naxx Web Spray 29484 (webspin State on the Base)
TK_SPIT = 809                           # Venom Spit 6917: GooBolt, green burst and tint
TK_FRENZY = 870                         # Ravenous: red tint State plus head State (VR; SV 2657 is a one-shot)
TK_THICK_HIDE = SHIPPED_GROUNDED
TK_CURSE = SHIPPED_CURSE_HEAD           # Curse of Tuten'kash
TK_CHARGE = 867                         # Gore: for a charge (SV 39 needs anim 57 the CryptFiend lacks)

# ===== MO Mordresh Fire Eye (CDI 8055 SkeletonNaked x2) =====

DISPLAY_MORDRESH = 8055
DISPLAY_MALCIN = 12909                  # ScourgeMale ext 8764 (stock)
DISPLAY_SKELETON_1 = 7550               # Splinterbone: the Flaming Skeleton swap displays (a model change, not a morph)
DISPLAY_SKELETON_2 = 9783               # blue (also Glutton's Frostweaver corpse)
DISPLAY_SKELETON_3 = 9786               # black
DISPLAY_SKELETON_4 = 5231
DISPLAY_SKELETON_5 = 7847
DISPLAY_SKELETON_6 = 7848
MO_FIREBALL = 516
MO_NOVA = 963                           # Fire Nova 12470 (10 yd): FireNova_Area plus the State tint (his own)
MO_BONE_BURST = SV_BONE_BURST           # Bone Burst (5 yd): the 0.45 copy, red marker
MO_BONE_BURST_ALT = SV_BONE_BURST_FALLBACK
MO_ON_FIRE = 4101                       # On Fire 36301: Immolate_State_Base plus an orange tint
MO_BLINK = 263                          # Blink 1953: blink_impact_chest at start and end
MO_RISE = 634                           # Raise Dead 17475
MO_FAT_PATCH = SHIPPED_FLAMEZONE_5      # the burning fat patch (5 yd)

# ===== GL Glutton (CDI 7864 FleshGolem x1.45; anims incl. 107, 131, 132) =====

DISPLAY_GLUTTON = 7864
DISPLAY_CORPSE_QUILGUARD = 11383        # the dead the Glutton eats: stand state DEAD (ruling #32 A, smoke first)
DISPLAY_CORPSE_FROSTWEAVER = 9783
DISPLAY_CORPSE_TOMB_FIEND = 6842
DISPLAY_CORPSE_GHOUL = 1065
DISPLAY_CORPSE_BOAR = 6121
GL_MEAL = 5724                          # Cannibalize / the meal: Food_HealEffect glow (no anim 203 on the model)
GL_DEVOUR = 10890
GL_BREATH = 632                         # the Frost Breath
GL_SPIT = 809
GL_RAVENOUS = 870                       # Ravenous (the optional SV 94152 is not minted)
GL_CLOUD = SHIPPED_DREAM_MIST_6
GL_THICK_HIDE = SHIPPED_GROUNDED
GL_GORE = TK_CHARGE                     # Gore: the run on him (SV 867; D4 wires it as TK_CHARGE)

# ===== RG Ragglesnout (CDI 11382 QuillBoar Death's Head x2.0) =====

DISPLAY_RAGGLESNOUT = 11382
RG_SHADOW_BURST = SV_SHADOW_BURST       # the 8 yd shadow burst: EN 3112 (noprojection) at 0.65
RG_SHADOW_BURST_ALT = SV_SHADOW_BURST_FALLBACK
RG_DOMINATE = 7645
RG_GRAVE_ROT = SHIPPED_SHADOW_DOTS
RG_SHADOW_BOLT = 64                     # Shadow Bolt 12471 (its stock SpellVisualID_1)
RG_HEAL = 135                           # Heal 12039
RG_PAIN = 71                            # Shadow Word: Pain 11639

# ===== AM Amnennar the Coldbringer (CDI 7971 Lich x1.25) =====

DISPLAY_AMNENNAR = 7971
DISPLAY_FROST_SPECTRE = 146             # Ghost alpha 128, valid info: Frozen Soul, Freezing Spirit, Frost Spectre 8585
DISPLAY_SHADOW_SPECTRE = 10701          # Ghost purple, same model, alpha 255 (the heroic shadow swap)
AM_WRATH = 2778                         # Amnennar's Wrath 13009 (anim 118 plus ShieldBash impact)
AM_FROST_NOVA = SV_FROST_NOVA_8         # the spectre's nova (8 yd)
AM_FROST_NOVA_ALT = SV_FROST_NOVA_8_FALLBACK
AM_ICE_LANCE = 7906
AM_BLIZZARD = SV_STORM_6                # the following Blizzard (6 yd radius)
AM_DECAY = SV_DECAY                     # Death and Decay (8 yd radius, State on a stalker)
AM_VOLLEY = 2318                        # Shadow Bolt Volley 9081
AM_FROST_ARMOR = SV_FROST_ARMOR         # Frost Armor 12556 with a lasting look
AM_FROST_ARMOR_ALT = SV_FROST_ARMOR_FALLBACK
AM_SHADOW_NOVA = SV_SHADOW_BURST        # the heroic shadow spectre's nova (shared with Ragglesnout)
AM_FROST_SLOW = SHIPPED_FROST_SLOW      # Deepening Cold / Chilled

# ===== LC The Long Cold (Amnennar's hard mode, heroic only) =====

LC_STORM = SV_STORM_5                   # the ramp storms (5 yd across, a 2.5 yd radius)
LC_DEEPENING_COLD = SHIPPED_FROST_SLOW
LC_CAST_DOWN = 263                      # stock Blink (the "falls to the landing" read is the model's movement)
LC_PHYLACTERY_GLOW = 2335               # icebarrier_state (tint 93B9FF) on the Phylactery (alternate: SV 90856)
GODI_PHYLACTERY = 8365                  # SC_BloodOrb (0.9 x 0.9 x 1.9 yd), ruling #36 A; GOs 192933 and 193058 use it
GODI_PHYLACTERY_ALT = 8122              # Sc_Crystal (2.5 x 2.5 x 3.8 yd)

# ===== Quest NPCs =====

DISPLAY_ENTRANCE_NPC = 15481            # HumanMale ext 10637, Kandrostrasz's look (faction 35)
DISPLAY_END_NPC = 24976                 # Krasus (BloodElfMale, CreatureModelScale 1.9) at END_NPC_SCALE, ruling #33 A

# Boss-code names (SpellVisual ids).
BOSS_CODES = {
    "ID": "Idol", "TK": "Tuten'kash", "MO": "Mordresh", "GL": "Glutton", "RG": "Ragglesnout", "AM": "Amnennar",
    "LC": "Long Cold",
}
# Names under a boss prefix that are not SpellVisual ids (a display, a GODI, a color, a note, a scale).
NOT_SPELL_VISUAL_NAMES = frozenset({"TK_STRAND_LINE_COLOR"})


def _spell_visuals() -> set[int]:
    """Every SpellVisual id named above by a boss-code constant (an int constant whose prefix is a boss code)."""
    prefixes = tuple(f"{code}_" for code in BOSS_CODES)
    return {value for name, value in globals().items()
            if name.startswith(prefixes) and type(value) is int and name not in NOT_SPELL_VISUAL_NAMES}


# Every stock SpellVisual id above (the SpellVisual existence check): the boss-code constants and the `SV_*_FALLBACK`
# ints minus minted and shipped.
STOCK_SPELL_VISUALS = tuple(sorted(
    (_spell_visuals() | {value for name, value in globals().items()
                         if name.startswith("SV_") and name.endswith("_FALLBACK") and type(value) is int})
    - set(MINTED_SPELL_VISUALS) - set(SHIPPED_SPELL_VISUALS)
))

STOCK_CREATURE_DISPLAYS = tuple(sorted(
    {value for name, value in globals().items() if name.startswith("DISPLAY_") and type(value) is int}
    - set(MINTED_CREATURE_DISPLAYS) - set(SHIPPED_CREATURE_DISPLAYS)))
STOCK_GAMEOBJECT_DISPLAYS = tuple(sorted(
    {value for name, value in globals().items() if name.startswith("GODI_") and type(value) is int}
    - set(MINTED_GAMEOBJECT_DISPLAYS)))
