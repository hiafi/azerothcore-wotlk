#!/usr/bin/env bash
# Builds and runs the standalone mod-dungeon-bosses tests with every available host compiler (g++ and clang++).
# Pure headers only (src/<Dungeon>/*Logic.h, src/DungeonSets/*Logic.h, DeadminesKitMath.h, DeadminesRework.h,
# ShadowfangKeepRework.h, ScholomanceRework.h, SoloLessonLogic.h, StratholmeRework.h, BlackrockSpireRework.h,
# BlackrockDepthsRework.h, ScarletMonasteryRework.h, RagefireChasmRework.h, ZulFarrakRework.h, GnomereganRework.h,
# UldamanRework.h, ZulGurubRework.h, StockadeItemsLogic.h, StockadeRework.h, the Dire Maul gear's
# DireMaulItemsLogic.h and DireMaulHardModeItemsLogic.h, the Wailing Caverns gear's WailingCavernsItemsLogic.h and
# WailingCavernsHardModeItemsLogic.h, the Razorfen Kraul gear's RazorfenKraulItemsLogic.h and
# RazorfenKraulHardModeItemsLogic.h, the Blackfathom Deeps gear's BlackfathomDeepsItemsCommon.h,
# BlackfathomDeepsItemsLogic.h and BlackfathomDeepsHardModeItemsLogic.h, the Razorfen Downs gear's
# RazorfenDownsItemsCommon.h, RazorfenDownsItemsLogic.h and RazorfenDownsHardModeItemsLogic.h, the Maraudon gear's
# MaraudonItemsCommon.h, MaraudonItemsLogic.h and MaraudonHardModeItemsLogic.h, the Sunken Temple gear's
# SunkenTempleItemsCommon.h, SunkenTempleItemsLogic.h and SunkenTempleHardModeItemsLogic.h, the Molten Core gear's
# MoltenCoreItemsCommon.h, MoltenCoreListItemsLogic.h and MoltenCoreHardModeItemsLogic.h, the healer trinkets'
# HealerTrinketsLogic.h,
# the tank trinkets' TankTrinketsLogic.h, the dps trinkets' DpsTrinketsLogic.h, WailingCavernsRework.h, the
# Wailing Caverns bosses' AnacondraLogic.h,
# KreshLogic.h, CobrahnLogic.h, PythasLogic.h, SkumLogic.h, DeviateFaerieDragonLogic.h, SerpentisLogic.h,
# VerdanLogic.h, MutanusLogic.h and MutanusHardModeLogic.h, RazorfenKraulRework.h, RazorfenKraulKitLogic.h, the
# Razorfen Kraul bosses' RoogugLogic.h, JargbaLogic.h, AggemLogic.h, RamtuskLogic.h, HalmgarLogic.h,
# AgathelosLogic.h, BlindHunterLogic.h, CharlgaLogic.h, CharlgaHardModeLogic.h and TaintedBloodLogic.h,
# BlackfathomDeepsRework.h, BlackfathomDeepsSharedLogic.h, the Blackfathom Deeps bosses' BaronAquanisLogic.h,
# GhamooraLogic.h, LadySarevessLogic.h, GelihastLogic.h, LorgusJettLogic.h, KelrisLogic.h, OldSerrakisLogic.h,
# AkumaiLogic.h and TheVoidLogic.h, RazorfenDownsRework.h, RazorfenDownsKitLogic.h, RazorfenDownsClimbLogic.h, the
# Razorfen Downs bosses' IdolLogic.h, TutenkashLogic.h, MordreshLogic.h, GluttonLogic.h, RagglesnoutLogic.h,
# AmnennarLogic.h and TheLongColdLogic.h, MaraudonRework.h, the Maraudon bosses' NoxxionLogic.h, RazorlashLogic.h,
# VyletongueLogic.h, MeshlokLogic.h, CelebrasLogic.h, RotgripLogic.h, LandslideLogic.h, GizlockLogic.h,
# TheradrasLogic.h and MotherOfTheCentaurLogic.h, MoltenCoreRework.h, the Molten Core bosses' and trash kits'
# src/MoltenCore/*Logic.h, the shared kit's pure
# src/Kit/DungeonKit{Math,State,Arena,Logic,Ids,Floor,Flow,WallLogic,FrontLogic,RingLogic,ZoneLogic,WingLogic,
# WaterLogic,SoakLogic,ArenaEdgeLogic,LightLogic,MineLogic,ComboLogic,SwapLogic,RaidCount,Loot,RaidLogic,TrailLogic,
# GuardLogic,LanternLogic,DreamLogic,FieldsLogic,BarLatch,LaneLogic,TouchLogic,RoamerLogic,WallRayLogic,FeastLogic,
# KillOrderLogic,ChaseLogic}.h and
# DungeonKitStatic.h, the
# generated src/Generated/ItemSpellCopies.h): no server build needed.
# A boss WP adds nothing here: every tests/<boss>_test.cpp is listed below already (one per boss file).
#
# usage: run.sh [-j N] [filter]
#   filter  a dungeon alias (`run.sh wailing_caverns`: its tests and its kit tests; `run.sh --aliases` lists them) or
#           an extended regex matched (unanchored) against each test name, e.g. `run.sh '^kit_'`; no filter runs every
#           test. A filter matching no test, or only skipped ones, is a usage error (exit 2), so a typo never passes.
#   -j N    parallel compiles (or JOBS=N); the test programs then run one at a time, so timing checks run alone.
#           Default sized from MemAvailable: (MemAvailable - RESERVE_MB) / JOB_MB, capped at nproc; any value, -j
#           included, is capped at JOBS_CAP (8, 2 under `lock.sh light`), at least 1. A compile starts only while
#           MemAvailable stays above RESERVE_MB + JOB_MB (else it waits for a running one to end), so the runner never
#           eats the headroom the host lock's light jobs and the system need (the 2026-12-02 RAM hangs,
#           mem:host-memory-crashes-1202).
#   CXX=... one compiler only (default: g++ and clang++, each when present). BM_SRC / DD_SRC: the parity tests' module
#           sources (default: the sibling modules). ccache is used for the compiles when on PATH (NO_CCACHE=1: off).
# Output: each test's "== <cxx> <test>" block in list order whatever order the compiles finish in, then one summary
# line.
# Exit: 0 every test compiled and passed, 1 any compile or test failure, 2 usage error.
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
root="$(dirname "$here")"

# Per-dungeon filter aliases: `run.sh <dungeon>` runs that dungeon's tests whatever prefix they use (older dungeons use
# abbreviations: strat_, scholo_, sfk_, brs_, brd_, sm_, rfc_, zf_, gnomer_, zg_), plus the kit tests written for that
# dungeon. Any other filter is a regex. `run.sh --aliases` prints the map. A new dungeon adds its line here (S0).
declare -A aliases=(
  [deadmines]='^(rhahk_zor|miner_johnson|sneed|gilnid|mr_smite|cookie|greenskin|vancleef|hard_mode(_items)?)_test$'
  [shadowfang_keep]='^(shadowfang_keep|sfk)_'
  [scholomance]='^(scholomance|scholo)_'
  [stratholme]='^(stratholme|strat)_|^kit_walls_test$'
  [blackrock_spire]='^(blackrock_spire|brs)_|^kit_fronts(_parity)?_test$'
  [blackrock_depths]='^(blackrock_depths|brd)_'
  [scarlet_monastery]='^(scarlet_monastery|sm)_'
  [ragefire_chasm]='^(ragefire_chasm|rfc)_|^kit_edge_test$'
  [zul_farrak]='^(zul_farrak|zf)_|^kit_(water|edge|soak)_test$'
  [gnomeregan]='^(gnomeregan|gnomer)_|^kit_(lights|mines|combo)_test$|^landing_marker_test$'
  [uldaman]='^uldaman_|^kit_swap_test$'
  [world_bosses]='^world_bosses_|^kit_(raid_count|loot)_test$'
  [zul_gurub]='^(zul_gurub|zg)_|^kit_raid_test$'
  [stockade]='^stockade_|^kit_stockade_test$'
  [dire_maul]='^dire_maul_'
  [wailing_caverns]='^wailing_caverns_|^kit_dream(_worlds)?_test$'
  [razorfen_downs]='^razorfen_downs_|^kit_(roamers|arena_pause|lanes)_test$'
  [maraudon]='^maraudon_'
  [sunken_temple]='^sunken_temple_'
  [molten_core]='^molten_core_'
  [mara]='^mara_|^kit_(feast|kill_order|chase_ramp)_test$'
  [sunk]='^sunk_|^kit_(dream|dream_worlds|touch|bar_latch)_test$'
  [mcore]='^mcore_|^ragnaros_bots_bm_test$'
  [razorfen_kraul]='^razorfen_kraul_|^kit_(fields|bar_latch|lanes)_test$'
  [blackfathom_deeps]='^blackfathom_deeps_|^kit_(lanes|touch|lights|fronts)_test$'
  [kit]='^(dungeon_)?kit_'
)

jobs="${JOBS:-}"
filter=""
while [[ $# -gt 0 ]]; do
  case "$1" in
    -j) jobs="${2:?-j needs a number}"; shift 2 ;;
    -j*) jobs="${1#-j}"; shift ;;
    -h|--help) sed -n '2,/^set -euo/p' "${BASH_SOURCE[0]}" | sed '$d'; exit 0 ;;
    --aliases) for k in $(printf '%s\n' "${!aliases[@]}" | sort); do echo "$k ${aliases[$k]}"; done; exit 0 ;;
    *) [[ -z "$filter" ]] || { echo "usage: run.sh [-j N] [filter]" >&2; exit 2; }; filter="$1"; shift ;;
  esac
done
if [[ -n "$filter" && -n "${aliases[$filter]:-}" ]]; then
  echo "run.sh: filter '$filter' = '${aliases[$filter]}'"
  filter="${aliases[$filter]}"
fi

out="$(mktemp -d)"
trap 'rm -rf "$out"' EXIT

compilers=()
if [[ -n "${CXX:-}" ]]; then
  compilers=("$CXX")
else
  for c in g++ clang++; do
    if command -v "$c" > /dev/null; then
      compilers+=("$c")
    fi
  done
fi

tests=(
  dungeon_kit_test
  kit_test
  rhahk_zor_test
  miner_johnson_test
  sneed_test
  gilnid_test
  mr_smite_test
  cookie_test
  greenskin_test
  vancleef_test
  hard_mode_test
  hard_mode_items_test
  scholomance_items_test
  stratholme_hard_mode_items_test
  shadowfang_keep_hard_mode_items_test
  blackrock_spire_hard_mode_items_test
  blackrock_depths_hard_mode_items_test
  scarlet_monastery_hard_mode_items_test
  ragefire_chasm_hard_mode_items_test
  zul_farrak_hard_mode_items_test
  zul_farrak_sulthraze_join_test
  gnomeregan_hard_mode_items_test
  uldaman_hard_mode_items_test
  zul_gurub_hard_mode_items_test
  stockade_items_test
  dire_maul_items_test
  dire_maul_hard_mode_items_test
  wailing_caverns_items_test
  wailing_caverns_hard_mode_items_test
  razorfen_kraul_items_test
  razorfen_kraul_hard_mode_items_test
  blackfathom_deeps_items_test
  blackfathom_deeps_hard_mode_items_test
  razorfen_downs_items_test
  razorfen_downs_hard_mode_items_test
  maraudon_items_test
  maraudon_hard_mode_items_test
  sunken_temple_items_test
  sunken_temple_hard_mode_items_test
  molten_core_list_items_test
  molten_core_hard_mode_items_test
  healer_trinkets_test
  tank_trinkets_test
  dps_trinkets_test
  haunted_set_test
  molten_set_test
  zealot_set_test
  dire_maul_set_bonuses_test
  wailing_caverns_set_bonuses_test
  shadowfang_keep_test
  sfk_rethilgore_test
  sfk_razorclaw_test
  sfk_silverlaine_test
  sfk_springvale_test
  sfk_odo_test
  sfk_deathsworn_captain_test
  sfk_fenrus_test
  sfk_nandos_test
  sfk_arugal_test
  sfk_face_him_alone_test
  scholomance_test
  scholo_jandice_test
  scholo_rattlegore_test
  scholo_marduk_test
  scholo_ras_test
  scholo_malicia_test
  scholo_krastinov_test
  scholo_polkelt_test
  scholo_ravenian_test
  scholo_alexei_test
  scholo_illucia_test
  scholo_gandling_test
  scholo_keepsake_test
  scholo_exam_test
  stratholme_test
  strat_barthilas_test
  strat_baroness_test
  strat_nerubenkan_test
  strat_maleki_test
  strat_ramstein_test
  strat_baron_test
  strat_ultimatum_test
  strat_unforgiven_test
  strat_forresten_test
  strat_timmy_test
  strat_malor_test
  strat_willey_test
  strat_galford_test
  strat_dathrohan_test
  strat_grand_lie_test
  kit_walls_test
  kit_fronts_test
  kit_water_test
  kit_edge_test
  kit_soak_test
  kit_lights_test
  kit_lanes_test
  kit_touch_test
  kit_mines_test
  kit_combo_test
  kit_raid_test
  kit_swap_test
  kit_raid_count_test
  kit_loot_test
  kit_stockade_test
  blackrock_spire_test
  brs_omokk_test
  brs_voshgajin_test
  brs_voone_test
  brs_smolderweb_test
  brs_urok_test
  brs_zigris_test
  brs_halycon_gizrul_test
  brs_wyrmthalak_test
  brs_wyrmthalak_hard_mode_test
  brs_emberseer_test
  brs_solakar_test
  brs_rend_gyth_test
  brs_beast_test
  brs_drakkisath_test
  brs_drakkisath_hard_mode_test
  blackrock_depths_test
  brd_gerstahn_test
  brd_roccor_test
  brd_grebmar_test
  brd_ring_of_law_test
  brd_ring_champions_test
  brd_ring_encore_test
  brd_loregrain_test
  brd_stilgiss_verek_test
  brd_vault_test
  brd_fineous_test
  brd_incendius_test
  brd_incendius_hard_mode_test
  brd_baelgar_test
  brd_angerforge_test
  brd_argelmach_test
  brd_argelmach_hard_mode_test
  brd_guzzler_test
  brd_hurley_test
  brd_phalanx_test
  brd_flamelash_test
  brd_the_seven_test
  brd_magmus_test
  brd_emperor_test
  brd_emperor_hard_mode_test
  scarlet_monastery_test
  sm_vishas_test
  sm_ironspine_test
  sm_council_test
  sm_thalnos_test
  sm_thalnos_hard_mode_test
  sm_loksey_test
  sm_kell_test
  sm_hollis_grey_test
  sm_doan_test
  sm_doan_hard_mode_test
  sm_crell_test
  sm_halden_test
  sm_herod_test
  sm_herod_hard_mode_test
  sm_thorne_test
  sm_last_stand_test
  sm_whitemane_test
  sm_whitemane_hard_mode_test
  ragefire_chasm_test
  rfc_oggleflint_test
  rfc_jergosh_test
  rfc_bazzalan_test
  rfc_taragaman_test
  rfc_taragaman_hard_mode_test
  zul_farrak_test
  zf_theka_test
  zf_antusul_test
  zf_zumrah_test
  zf_block_test
  zf_stair_test
  zf_crew_test
  zf_crewfight_test
  zf_ukorz_test
  zf_gahzrilla_test
  zf_hard_mode_test
  zf_deluge_test
  gnomeregan_test
  gnomer_techbot_test
  gnomer_fallout_test
  gnomer_electro_test
  gnomer_alert_test
  gnomer_pummeler_test
  gnomer_thermaplugg_test
  gnomer_hard_mode_test
  gnomer_hard_mode_machines_test
  uldaman_test
  uldaman_revelosh_test
  uldaman_dwarves_test
  uldaman_makers_lights_test
  uldaman_ironaya_test
  uldaman_sentinel_test
  uldaman_keeper_test
  uldaman_galgann_test
  uldaman_grimlok_test
  uldaman_keepers_test
  uldaman_archaedas_test
  uldaman_hard_mode_test
  world_bosses_test
  world_bosses_azuregos_test
  world_bosses_kazzak_test
  zul_gurub_test
  zg_jeklik_test
  zg_venoxis_test
  zg_marli_test
  zg_thekal_test
  zg_arlokk_test
  zg_mandokir_test
  zg_gahzranka_test
  zg_edge_test
  zg_jindo_test
  zg_hakkar_test
  zg_jeklik_hard_mode_test
  zg_venoxis_hard_mode_test
  zg_marli_hard_mode_test
  zg_thekal_hard_mode_test
  zg_arlokk_hard_mode_test
  zg_hakkar_hard_mode_test
  stockade_test
  stockade_targorr_test
  stockade_bruegal_test
  stockade_dextren_test
  stockade_kam_test
  stockade_hamhock_test
  stockade_bazil_test
  stockade_hard_mode_test
  dire_maul_test
  dire_maul_kit_test
  dire_maul_zevrim_test
  dire_maul_hydrospawn_test
  dire_maul_lethtendris_test
  dire_maul_alzzin_test
  dire_maul_alzzin_hard_mode_test
  dire_maul_tendris_test
  dire_maul_illyanna_test
  dire_maul_kalendris_test
  dire_maul_prince_test
  dire_maul_immolthar_test
  dire_maul_immolthar_hard_mode_test
  dire_maul_moldar_test
  dire_maul_kreeg_test
  dire_maul_fengus_test
  dire_maul_slipkik_test
  dire_maul_kromcrush_test
  dire_maul_gordok_test
  dire_maul_gordok_hard_mode_test
  wailing_caverns_test
  wailing_caverns_anacondra_test
  wailing_caverns_kresh_test
  wailing_caverns_cobrahn_test
  wailing_caverns_pythas_test
  wailing_caverns_skum_test
  wailing_caverns_faerie_dragon_test
  wailing_caverns_serpentis_test
  wailing_caverns_mutanus_test
  wailing_caverns_mutanus_hard_mode_test
  wailing_caverns_verdan_test
  kit_dream_test
  kit_fields_test
  kit_bar_latch_test
  razorfen_kraul_test
  razorfen_kraul_kit_test
  razorfen_kraul_roogug_test
  razorfen_kraul_jargba_test
  razorfen_kraul_aggem_test
  razorfen_kraul_ramtusk_test
  razorfen_kraul_halmgar_test
  razorfen_kraul_agathelos_test
  razorfen_kraul_blind_hunter_test
  razorfen_kraul_charlga_test
  razorfen_kraul_charlga_hard_mode_test
  razorfen_kraul_tainted_blood_test
  razorfen_kraul_willix_test
  blackfathom_deeps_test
  blackfathom_deeps_shared_test
  blackfathom_deeps_baron_aquanis_test
  blackfathom_deeps_ghamoora_test
  blackfathom_deeps_lady_sarevess_test
  blackfathom_deeps_gelihast_test
  blackfathom_deeps_lorgus_jett_test
  blackfathom_deeps_kelris_test
  blackfathom_deeps_old_serrakis_test
  blackfathom_deeps_akumai_test
  blackfathom_deeps_the_void_test
  kit_roamers_test
  kit_arena_pause_test
  razorfen_downs_climb_test
  razorfen_downs_test
  razorfen_downs_shared_test
  razorfen_downs_the_idol_test
  razorfen_downs_tutenkash_test
  razorfen_downs_mordresh_fire_eye_test
  razorfen_downs_glutton_test
  razorfen_downs_ragglesnout_test
  razorfen_downs_amnennar_test
  razorfen_downs_the_long_cold_test
  kit_feast_test
  kit_kill_order_test
  kit_chase_ramp_test
  mara_test
  mara_shared_test
  mara_noxxion_test
  mara_razorlash_test
  mara_lord_vyletongue_test
  mara_meshlok_test
  mara_celebras_test
  mara_rotgrip_test
  mara_landslide_test
  mara_gizlock_test
  mara_theradras_test
  mara_mother_of_the_centaur_test
  sunk_test
  sunk_shared_test
  sunk_dreamscythe_test
  sunk_weaver_test
  sunk_morphaz_hazzas_test
  sunk_jammalan_ogom_test
  sunk_avatar_test
  sunk_shade_test
  sunk_wake_the_dreamer_test
  sunk_atalalarion_test
  sunk_wardens_return_test
  sunk_defenders_test
  sunk_kit_test
  mcore_test
  mcore_kit_test
  mcore_checkpoint_test
  mcore_brands_test
  mcore_trash_test
  mcore_lucifron_test
  mcore_magmadar_test
  mcore_gehennas_test
  mcore_garr_test
  mcore_shazzrah_test
  mcore_geddon_test
  mcore_sulfuron_test
  mcore_golemagg_test
  mcore_majordomo_test
  mcore_ragnaros_test
  mcore_seven_runes_test
  mcore_trash_a_test
  mcore_trash_b_test
  kit_dream_worlds_test
)

# ---- job list: one entry per (compiler, test), in the order the output prints ----
JOB_MB="${JOB_MB:-512}"
RESERVE_MB="${RESERVE_MB:-6144}"
JOBS_CAP="${JOBS_CAP:-8}"
ccache=""
if [[ -z "${NO_CCACHE:-}" ]] && command -v ccache > /dev/null; then
  ccache="ccache"
fi
job_label=()
job_cxx=()
job_args=()
job_skip=()
matches() { [[ -z "$filter" || "$1" =~ $filter ]]; }
# add_job <match name> <compiler> <label> <output name> <args...>: args are the compile flags and the source.
add_job() {
  local name="$1" cxx="$2" label="$3" exe="$4"
  shift 4
  matches "$name" || return 0
  job_label+=("$label")
  job_cxx+=("$cxx")
  job_skip+=("")
  local IFS=$'\x1f'
  job_args+=("$exe$IFS$*")
}
add_skip() {
  matches "$1" || return 0
  job_label+=("$2")
  job_cxx+=("")
  job_skip+=("1")
  job_args+=("")
}
base_flags=(-std=c++20 -Wall -Wextra -Werror -O1)

for cxx in "${compilers[@]}"; do
  for test in "${tests[@]}"; do
    add_job "$test" "$cxx" "$cxx $test" "$test-$cxx" "${base_flags[@]}" -I "$root/src/Kit" -I "$root/src/Deadmines" \
      -I "$root/src/ShadowfangKeep" -I "$root/src/Scholomance" -I "$root/src/Stratholme" -I "$root/src/Generated" \
      -I "$root/src/BlackrockSpire" -I "$root/src/BlackrockDepths" -I "$root/src/ScarletMonastery" \
      -I "$root/src/RagefireChasm" -I "$root/src/ZulFarrak" -I "$root/src/Gnomeregan" -I "$root/src/Uldaman" \
      -I "$root/src/WorldBosses" -I "$root/src/ZulGurub" -I "$root/src/Stockade" -I "$root/src/DireMaul" \
      -I "$root/src/WailingCaverns" -I "$root/src/RazorfenKraul" -I "$root/src/BlackfathomDeeps" \
      -I "$root/src/RazorfenDowns" -I "$root/src/Maraudon" -I "$root/src/SunkenTemple" \
      -I "$root/src/MoltenCore" -I "$here" "$here/$test.cpp"
  done
done

# HEROIC-8 B: core's "land in front" marker (src/server/game/Entities/Unit/LandingMechanics.h, pure angle rules) on
# Crowd Pummeler's pocket.
core_unit="$(dirname "$(dirname "$root")")/src/server/game/Entities/Unit"
if [[ -f "$core_unit/LandingMechanics.h" ]]; then
  for cxx in "${compilers[@]}"; do
    add_job landing_marker_test "$cxx" "$cxx landing_marker_test" "landing_marker_test-$cxx" "${base_flags[@]}" \
      -I "$root/src/Kit" -I "$root/src/Gnomeregan" -I "$core_unit" -I "$here" "$here/landing_marker_test.cpp"
  done
else
  add_skip landing_marker_test "skip landing_marker_test (no core LandingMechanics.h next to the module)"
fi
# WP-KT-B1: the kit's flex rules against mod-dungeon-difficulties' FlexMath.h, when DD's source is on hand.
dd_src="${DD_SRC:-$(dirname "$root")/mod-dungeon-difficulties/src}"
if [[ -f "$dd_src/FlexMath.h" ]]; then
  for cxx in "${compilers[@]}"; do
    add_job kit_flex_parity_test "$cxx" "$cxx kit_flex_parity_test" "kit_flex_parity_test-$cxx" "${base_flags[@]}" \
      -I "$root/src/Kit" -I "$dd_src" -I "$here" "$here/kit_flex_parity_test.cpp"
  done
else
  add_skip kit_flex_parity_test "skip kit_flex_parity_test (no mod-dungeon-difficulties source: set DD_SRC)"
fi
# WP-KT-B2: the kit's front rules against mod-boss-mechanics' MechanicFront.h, when BM's source is on hand.
bm_src="${BM_SRC:-$(dirname "$root")/mod-boss-mechanics/src}"
if [[ -f "$bm_src/MechanicFront.h" ]]; then
  for cxx in "${compilers[@]}"; do
    add_job kit_fronts_parity_test "$cxx" "$cxx kit_fronts_parity_test" "kit_fronts_parity_test-$cxx" \
      "${base_flags[@]}" -I "$root/src/Kit" -I "$bm_src" -I "$here" "$here/kit_fronts_parity_test.cpp"
  done
else
  add_skip kit_fronts_parity_test "skip kit_fronts_parity_test (no mod-boss-mechanics source: set BM_SRC)"
fi
# Wailing Caverns G1-A: the drill's copy of the portal's bot order (BM MechanicDrill.h) against the kit's.
if [[ -f "$bm_src/MechanicDrill.h" ]]; then
  for cxx in "${compilers[@]}"; do
    add_job kit_dream_test "$cxx" "$cxx kit_dream_test (drill parity)" "kit_dream_drill_parity_test-$cxx" \
      "${base_flags[@]}" -DKIT_DREAM_DRILL_PARITY -I "$root/src/Kit" -I "$root/src/Gnomeregan" -I "$bm_src" \
      -I "$here" "$here/kit_dream_test.cpp"
  done
else
  add_skip kit_dream_test "skip kit_dream_test drill parity (no mod-boss-mechanics source: set BM_SRC)"
fi
# Sunken Temple RF-1B n1: the drill's claim windows and Gale timing (BM MechanicDrill.h, read as text) against the
# bosses' constants.
if [[ -f "$bm_src/MechanicDrill.h" ]]; then
  for cxx in "${compilers[@]}"; do
    add_job sunk_drill_parity_test "$cxx" "$cxx sunk_drill_parity_test" "sunk_drill_parity_test-$cxx" \
      "${base_flags[@]}" "-DSUNK_BM_DRILL_H=\"$bm_src/MechanicDrill.h\"" -I "$root/src/Kit" \
      -I "$root/src/SunkenTemple" -I "$here" "$here/sunk_drill_parity_test.cpp"
  done
else
  add_skip sunk_drill_parity_test "skip sunk_drill_parity_test (no mod-boss-mechanics source: set BM_SRC)"
fi
# Razorfen Kraul KT-RFK H1: the kit's patch network against BM's MechanicGeometry.h, when BM's source is on hand.
if [[ -f "$bm_src/MechanicGeometry.h" ]]; then
  for cxx in "${compilers[@]}"; do
    add_job kit_fields_test "$cxx" "$cxx kit_fields_test (geometry parity)" "kit_fields_geometry_parity_test-$cxx" \
      "${base_flags[@]}" -DKIT_FIELDS_BM_PARITY -I "$root/src/Kit" -I "$bm_src" -I "$here" "$here/kit_fields_test.cpp"
  done
else
  add_skip kit_fields_test "skip kit_fields_test geometry parity (no mod-boss-mechanics source: set BM_SRC)"
fi
# Blackfathom Deeps KT-BFD F24: the line light's judge against BM's MechanicGeometry.h (Line), when BM is on hand.
if [[ -f "$bm_src/MechanicGeometry.h" ]]; then
  for cxx in "${compilers[@]}"; do
    add_job kit_lights_test "$cxx" "$cxx kit_lights_test (line parity)" "kit_lights_line_parity_test-$cxx" \
      "${base_flags[@]}" -DKIT_LIGHTS_BM_PARITY -I "$root/src/Kit" -I "$bm_src" -I "$here" "$here/kit_lights_test.cpp"
  done
else
  add_skip kit_lights_test "skip kit_lights_test line parity (no mod-boss-mechanics source: set BM_SRC)"
fi
# F-1d (Gnomeregan): Thermaplugg's plate plan against BM's claim model (one claim per bot, nearest free plate).
if [[ -f "$bm_src/MechanicAssign.h" ]]; then
  for cxx in "${compilers[@]}"; do
    add_job gnomer_plate_plan_bm_test "$cxx" "$cxx gnomer_plate_plan_bm_test" "gnomer_plate_plan_bm_test-$cxx" \
      "${base_flags[@]}" -I "$root/src/Kit" -I "$root/src/Gnomeregan" -I "$bm_src" -I "$here" \
      "$here/gnomer_plate_plan_bm_test.cpp"
  done
else
  add_skip gnomer_plate_plan_bm_test "skip gnomer_plate_plan_bm_test (no mod-boss-mechanics source: set BM_SRC)"
fi
# STAGE-HEROIC-11 A and B (Gnomeregan): the Mobile Alert System heroic's look-ahead trap on BM's solver.
if [[ -f "$bm_src/MechanicSolver.h" ]]; then
  for cxx in "${compilers[@]}"; do
    add_job gnomer_alert_bm_test "$cxx" "$cxx gnomer_alert_bm_test" "gnomer_alert_bm_test-$cxx" "${base_flags[@]}" \
      -I "$root/src/Kit" -I "$root/src/Gnomeregan" -I "$bm_src" -I "$here" "$here/gnomer_alert_bm_test.cpp"
  done
else
  add_skip gnomer_alert_bm_test "skip gnomer_alert_bm_test (no mod-boss-mechanics source: set BM_SRC)"
fi
# Molten Core: the melee's way out of Ragnaros's burning bands on BM's solver, touching bands as one shape or as two.
if [[ -f "$bm_src/MechanicSolver.h" ]]; then
  for cxx in "${compilers[@]}"; do
    add_job ragnaros_bots_bm_test "$cxx" "$cxx ragnaros_bots_bm_test" "ragnaros_bots_bm_test-$cxx" \
      "${base_flags[@]}" -I "$root/src/Kit" -I "$root/src/MoltenCore" -I "$bm_src" -I "$here" \
      "$here/ragnaros_bots_bm_test.cpp"
  done
else
  add_skip ragnaros_bots_bm_test "skip ragnaros_bots_bm_test (no mod-boss-mechanics source: set BM_SRC)"
fi
# WP-B10: Emberseer's pulses against BM's solver and brain model (the bots' ring and nova hits).
if [[ -f "$bm_src/MechanicFront.h" && -f "$bm_src/../tests/brain_model.h" ]]; then
  for cxx in "${compilers[@]}"; do
    add_job brs_emberseer_bots_test "$cxx" "$cxx brs_emberseer_bots_test" "brs_emberseer_bots_test-$cxx" \
      "${base_flags[@]}" -I "$root/src/Kit" -I "$root/src/BlackrockSpire" -I "$here" -I "$bm_src" \
      -I "$bm_src/../tests" "$here/brs_emberseer_bots_test.cpp"
  done
else
  add_skip brs_emberseer_bots_test "skip brs_emberseer_bots_test (no mod-boss-mechanics source: set BM_SRC)"
fi

if [[ ${#job_label[@]} -eq 0 ]]; then
  echo "run.sh: filter '$filter' matches no test" >&2
  exit 2
fi

# ---- runner: a few compiles at a time under a memory budget, then the runs in list order ----
avail_mb() { awk '/MemAvailable/ {print int($2 / 1024)}' /proc/meminfo; }
if [[ -z "$jobs" ]]; then
  jobs=$(( ($(avail_mb) - RESERVE_MB) / JOB_MB ))
  cores=$(nproc 2> /dev/null || echo 1)
  (( jobs > cores )) && jobs=$cores
fi
[[ "$jobs" =~ ^[0-9]+$ ]] || { echo "run.sh: -j needs a number" >&2; exit 2; }
(( jobs > JOBS_CAP )) && jobs=$JOBS_CAP   # caps an explicit -j / JOBS too (`lock.sh light` sets JOBS_CAP=2)
(( jobs < 1 )) && jobs=1

# Two phases: the compiles run a few at a time, then the test programs run one at a time in list order, alone on the
# runner (BM's solver and route tests check timing limits that parallel compiles would break).
# run_job <index>: compile one test; the log first, then the exit code file (renamed in, so it appears whole).
run_job() {
  local i="$1" log="$out/log.$1" rc=0 exe
  local IFS=$'\x1f'
  local -a a
  read -r -a a <<< "${job_args[$i]}"
  exe="$out/${a[0]}"
  local cxx="${job_cxx[$i]}"
  {
    echo "== ${job_label[$i]}"
    if [[ -n "$ccache" ]]; then
      $ccache "$cxx" "${a[@]:1}" -c -o "$exe.o" && "$cxx" "$exe.o" -o "$exe" || rc=3
    else
      "$cxx" "${a[@]:1}" -o "$exe" || rc=3
    fi
  } > "$log" 2>&1
  echo "$rc" > "$out/rc.$i.tmp"
  mv "$out/rc.$i.tmp" "$out/rc.$i"
}

next=0
passed=0
failed=()
skipped=0
flush() {
  while [[ $next -lt ${#job_label[@]} && -f "$out/rc.$next" ]]; do
    cat "$out/log.$next"
    rc="$(cat "$out/rc.$next")"
    if [[ "$rc" == 0 ]]; then
      "$out/${exe_name[$next]}" || rc=1
    fi
    case "$rc" in
      0) passed=$((passed + 1)) ;;
      skip) skipped=$((skipped + 1)) ;;
      3) failed+=("${job_label[$next]} (compile)") ;;
      *) failed+=("${job_label[$next]}") ;;
    esac
    next=$((next + 1))
  done
}

running=0
for i in "${!job_label[@]}"; do
  if [[ -n "${job_skip[$i]}" ]]; then
    echo "== ${job_label[$i]}" > "$out/log.$i"
    echo skip > "$out/rc.$i"
    continue
  fi
  # Wait for a free slot, and while memory is short wait for a running job to end (never below one running job).
  while (( running >= jobs )) || { (( running > 0 )) && (( $(avail_mb) < RESERVE_MB + JOB_MB )); }; do
    wait -n || true
    running=$((running - 1))
  done
  run_job "$i" &
  running=$((running + 1))
done
wait
exe_name=()
for i in "${!job_label[@]}"; do
  exe_name+=("${job_args[$i]%%$'\x1f'*}")
done
flush
# A compile job that died before writing its result would stop the flush early: never report that as a pass.
if [[ $next -lt ${#job_label[@]} ]]; then
  echo "run.sh: ${job_label[$next]} left no result (and $(( ${#job_label[@]} - next - 1 )) after it); failing" >&2
  exit 1
fi

total=$(( passed + ${#failed[@]} ))
if [[ -n "$filter" && $total -eq 0 ]]; then
  echo "run.sh: filter '$filter' matched only skipped tests; nothing ran" >&2
  exit 2
fi
echo "run.sh: $passed of $total passed, ${#failed[@]} failed, $skipped skipped" \
  "(jobs=$jobs${filter:+, filter '$filter'})"
for f in "${failed[@]}"; do
  echo "FAILED: $f"
done
[[ ${#failed[@]} -eq 0 ]]
