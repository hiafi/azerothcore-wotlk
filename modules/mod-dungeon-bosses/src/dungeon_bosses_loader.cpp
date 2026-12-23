/*
 * mod-dungeon-bosses: script loader. Every boss file's AddSC_ is declared and called here; a boss WP fills its own
 * file and never needs to edit this one. The module needs mod-boss-mechanics (mod-dungeon-bosses.cmake checks it).
 */

// The shared dungeon kit (KT-1): spell_dungeon_refflat_damage / spell_dungeon_refflat_periodic
void AddSC_dungeon_kit_spells();
void AddSC_dungeon_kit_raid();
void AddSC_dungeon_kit_flight();                    // StraightFlights (Molten Core KT-MC)

// Deadmines (map 36): the shared kit
void AddSC_instance_deadmines_rework();
void AddSC_dungeon_bosses_dmtest_commandscript();

// Deadmines bosses (one file per boss WP)
void AddSC_boss_rhahk_zor_rework();         // B1: boss_rhahk_zor_rework, npc_dm_watchman, npc_dm_evoker
void AddSC_boss_miner_johnson_rework();     // B2: boss_miner_johnson_rework, npc_dm_working_miner
void AddSC_boss_sneed_rework();             // B3: boss_sneeds_shredder_rework, boss_sneed_rework
void AddSC_boss_gilnid_rework();            // B4: boss_gilnid_rework, npc_dm_iron_shot, npc_dm_land_mine
void AddSC_boss_mr_smite_rework();          // B5: boss_mr_smite_rework
void AddSC_boss_cookie_rework();            // B6: boss_cookie_rework
void AddSC_boss_captain_greenskin_rework(); // B7: boss_captain_greenskin_rework, go_dm_harpoon_rope
void AddSC_boss_edwin_vancleef_rework();    // B8: boss_edwin_vancleef_rework, npc_dm_blackguard, npc_dm_shadow_image
void AddSC_vancleef_hard_mode();            // B9: go_dm_powder_keg

// Deadmines hard mode items (item variants IV6): the VanCleef hard mode item effects
void AddSC_dm_hard_mode_items();            // spell_dm_powder_keg_fuse, spell_dm_blackguards_signet,
                                            // spell_dm_lantern_of_the_roaring_flame

// Shadowfang Keep (map 33): the SFK layer (WP-K): the instance (registered under the stock name
// instance_shadowfang_keep, replacing the stock one) and the `.sfktest` shell
void AddSC_instance_shadowfang_keep_rework();
void AddSC_dungeon_bosses_sfktest_commandscript();

// Shadowfang Keep bosses (one file per boss WP)
void AddSC_boss_rethilgore_rework();            // S1: boss_rethilgore_rework
void AddSC_boss_razorclaw_rework();             // S2: boss_razorclaw_rework
void AddSC_boss_baron_silverlaine_rework();     // S3: boss_baron_silverlaine_rework
void AddSC_boss_commander_springvale_rework();  // S4: boss_commander_springvale_rework
void AddSC_boss_odo_the_blindwatcher_rework();  // S5: boss_odo_the_blindwatcher_rework, go_sfk_alarm_bell
void AddSC_boss_deathsworn_captain_rework();    // S6: boss_deathsworn_captain_rework
void AddSC_boss_fenrus_the_devourer_rework();   // S7: boss_fenrus_the_devourer_rework
void AddSC_boss_wolf_master_nandos_rework();    // S8: boss_wolf_master_nandos_rework
void AddSC_boss_archmage_arugal_rework();       // S9: boss_archmage_arugal_rework, npc_sfk_lair_prisoner
void AddSC_sfk_face_him_alone();                // S10: Arugal's hard mode (`.sfktest hardmode`)

// Scholomance (map 289): the Scholomance kit (WP-KS): the instance (registered under the stock name
// instance_scholomance, replacing the stock one; the stock Kirtonos, Kormok and Occultist AIs keep working) and the
// `.dbtest scholo` shell
void AddSC_instance_scholomance_rework();
void AddSC_dungeon_bosses_scholo_commandscript();

// Scholomance bosses (one file per boss WP)
void AddSC_boss_jandice_barov_rework();             // S1: boss_jandice_barov_rework
void AddSC_boss_rattlegore_rework();                // S2: boss_rattlegore_rework
void AddSC_boss_marduk_vectus_rework();             // S3: boss_marduk_blackpool_rework, boss_vectus_rework
void AddSC_boss_ras_frostwhisper_rework();          // S4: boss_ras_frostwhisper_rework
void AddSC_boss_instructor_malicia_rework();        // S5: boss_instructor_malicia_rework
void AddSC_boss_doctor_theolen_krastinov_rework();  // S6: boss_doctor_theolen_krastinov_rework
void AddSC_boss_lorekeeper_polkelt_rework();        // S7: boss_lorekeeper_polkelt_rework
void AddSC_boss_the_ravenian_rework();              // S8: boss_the_ravenian_rework
void AddSC_boss_lord_alexei_barov_rework();         // S9: boss_lord_alexei_barov_rework
void AddSC_boss_lady_illucia_barov_rework();        // S10: boss_lady_illucia_barov_rework
void AddSC_boss_darkmaster_gandling_rework();       // S11: boss_darkmaster_gandling_rework
void AddSC_scholo_ras_hard_mode();                  // S12: Ras's hard mode (`.dbtest scholo keepsake`)
void AddSC_scholo_graduate_exam();                  // S13: Gandling's hard mode (`.dbtest scholo exam`)

// Stratholme (map 329): the Stratholme skeleton (WP-S0): the instance (registered under the stock name
// instance_stratholme, replacing the stock one; the stock Jarien, Sothos and scarlet thread scripts keep working) and
// the `.dbtest strat` shell
void AddSC_instance_stratholme_rework();
void AddSC_dungeon_bosses_strat_commandscript();

// Stratholme bosses (one file per boss WP). Wave 1, the Service Entrance:
void AddSC_boss_magistrate_barthilas_rework();      // S9: boss_magistrate_barthilas_rework
void AddSC_boss_baroness_anastari_rework();         // S10: boss_baroness_anastari_rework
void AddSC_boss_nerubenkan_rework();                // S11: boss_nerubenkan_rework
void AddSC_boss_maleki_the_pallid_rework();         // S12: boss_maleki_the_pallid_rework
void AddSC_boss_ramstein_the_gorger_rework();       // S13: boss_ramstein_the_gorger_rework
void AddSC_boss_baron_rivendare_rework();           // S14: boss_baron_rivendare_rework
void AddSC_strat_baron_hard_mode();                 // S15: the Baron's hard mode (`.dbtest strat ultimatum`)
// Wave 2, the Main Gate (registered, bound to nothing until wave 2 flips kWave2Bound / BIND_WAVE_2):
void AddSC_boss_the_unforgiven_rework();            // S1: boss_the_unforgiven_rework
void AddSC_boss_hearthsinger_forresten_rework();    // S2: boss_hearthsinger_forresten_rework
void AddSC_boss_timmy_the_cruel_rework();           // S3: boss_timmy_the_cruel_rework
void AddSC_boss_malor_the_zealous_rework();         // S4: boss_malor_the_zealous_rework
void AddSC_boss_cannon_master_willey_rework();      // S5: boss_cannon_master_willey_rework
void AddSC_boss_archivist_galford_rework();         // S6: boss_archivist_galford_rework
void AddSC_boss_dathrohan_balnazzar_rework();       // S7: boss_dathrohan_balnazzar_rework (10812 and 10813)
void AddSC_strat_balnazzar_hard_mode();             // S8: Balnazzar's hard mode (`.dbtest strat grandlie`)

// Blackrock Spire (map 229): the Blackrock Spire skeleton (WP-S0): the instance (registered under the stock name
// instance_blackrock_spire, replacing the stock one; the stock Valthalak, Mor Grayhoof, Vaelastrasz, Father Flame and
// area trigger scripts keep working) and the `.dbtest brs` shell
void AddSC_instance_blackrock_spire_rework();
void AddSC_dungeon_bosses_brs_commandscript();
// Blackrock Spire bosses (one file per boss WP). Wave 1, Lower Blackrock Spire:
void AddSC_boss_highlord_omokk_rework();            // B1: boss_highlord_omokk_rework
void AddSC_boss_shadow_hunter_voshgajin_rework();   // B2: boss_shadow_hunter_voshgajin_rework
void AddSC_boss_warmaster_voone_rework();           // B3: boss_warmaster_voone_rework
void AddSC_boss_mother_smolderweb_rework();         // B4: boss_mother_smolderweb_rework
void AddSC_boss_urok_doomhowl_rework();             // B5: boss_urok_doomhowl_rework
void AddSC_boss_quartermaster_zigris_rework();      // B6: boss_quartermaster_zigris_rework
void AddSC_boss_halycon_gizrul_rework();            // B7: boss_halycon_gizrul_rework (10220 and 10268)
void AddSC_boss_overlord_wyrmthalak_rework();       // B8: boss_overlord_wyrmthalak_rework
void AddSC_brs_wyrmthalak_hard_mode();              // B9: Wyrmthalak's hard mode (`.dbtest brs warhorn`)
// Wave 2, Upper Blackrock Spire (AIs registered only once wave 2 flips kWave2Bound / BIND_WAVE_2):
void AddSC_boss_pyroguard_emberseer_rework();       // B10: boss_pyroguard_emberseer_rework
void AddSC_boss_solakar_flamewreath_rework();       // B11: boss_solakar_flamewreath_rework
void AddSC_boss_rend_blackhand_rework();            // B12: boss_rend_blackhand_rework
void AddSC_boss_gyth_rework();                      // B12: boss_gyth_rework
void AddSC_boss_the_beast_rework();                 // B13: boss_the_beast_rework
void AddSC_boss_drakkisath_rework();                // B14: boss_drakkisath_rework
void AddSC_brs_drakkisath_hard_mode();              // B15: Drakkisath's hard mode (`.dbtest brs army`)
// Blackrock Depths (map 230): the Blackrock Depths skeleton (WP-S0): the instance (registered under the stock name
// instance_blackrock_depths, replacing the stock one; Rocknot, Nagmara, the braziers, at_ring_of_law, Grimstone,
// Phalanx, the Tomb and the stock bosses of the wave not yet bound keep working) and the `.dbtest brd` shell
void AddSC_instance_blackrock_depths_rework();
void AddSC_dungeon_bosses_brd_commandscript();
// Blackrock Depths bosses (one file per boss WP). Wave 1, Detention Block and Shadowforge City:
void AddSC_boss_high_interrogator_gerstahn_rework();    // D1: boss_high_interrogator_gerstahn_rework
void AddSC_boss_lord_roccor_rework();                   // D2: boss_lord_roccor_rework
void AddSC_boss_houndmaster_grebmar_rework();           // D3: boss_houndmaster_grebmar_rework
void AddSC_npc_grimstone_rework();                      // D4: npc_grimstone_rework (registered once D4 binds it)
void AddSC_npc_ring_beast_rework();                     // D4: npc_ring_beast_rework (idem)
void AddSC_boss_ring_champions_rework();                // D5: the six boss_<champion>_rework (once D5 binds them)
void AddSC_brd_ring_encore_hard_mode();                 // D6: the Encore (`.dbtest brd encore`)
void AddSC_boss_pyromancer_loregrain_rework();          // D7: boss_pyromancer_loregrain_rework
void AddSC_boss_warder_stilgiss_rework();               // D8: boss_warder_stilgiss_rework, npc_verek_rework
void AddSC_boss_watchman_doomgrip_rework();             // D9: boss_watchman_doomgrip_rework
void AddSC_npc_fineous_darkvire_rework();               // D10: npc_fineous_darkvire_rework
void AddSC_boss_lord_incendius_rework();                // D11: boss_lord_incendius_rework
void AddSC_brd_incendius_hard_mode();                   // D12: Lord of the Lake (`.dbtest brd lake`)
void AddSC_boss_baelgar_rework();                       // D13: boss_baelgar_rework
// Wave 2, Manufactory and Imperial Seat (AIs registered only once wave 2 flips kWave2Bound / BIND_WAVE_2; D17 is
// data only):
void AddSC_boss_general_angerforge_rework();            // D14: boss_general_angerforge_rework
void AddSC_boss_golem_lord_argelmach_rework();          // D15: boss_golem_lord_argelmach_rework
void AddSC_brd_argelmach_hard_mode();                   // D16: the Prototype (`.dbtest brd prototype`)
void AddSC_boss_hurley_blackbreath_rework();            // D18: Hurley and npc_blackbreath_crony_rework
void AddSC_npc_phalanx_rework();                        // D19: npc_phalanx_rework
void AddSC_boss_ambassador_flamelash_rework();          // D20: Flamelash and npc_burning_spirit_rework
void AddSC_boss_the_seven_rework();                     // D21: boss_the_seven_rework (all seven)
void AddSC_boss_magmus_rework();                        // D22: boss_magmus_rework, npc_ironhand_guardian_rework
void AddSC_boss_emperor_dagran_thaurissan_rework();     // D23: boss_emperor_dagran_thaurissan_rework
void AddSC_boss_moira_bronzebeard_rework();             // D23: boss_moira_bronzebeard_rework (8929 and 10076)
void AddSC_brd_emperor_hard_mode();                     // D24: the Avatar of Ragnaros (`.dbtest brd avatar`)
void AddSC_npc_brd_marshal_windsor();                  // dungeon quests Q4: the Jail Break! escort (9023)
// Scarlet Monastery (map 189): the Scarlet Monastery skeleton (WP-S0): the instance (registered under the stock name
// instance_scarlet_monastery, replacing the stock one; the stock Ashbringer spell scripts and the Horseman keep
// working), go_sm_chapel_door, go_sm_wing_portal, and the `.dbtest sm` shell
void AddSC_instance_scarlet_monastery_rework();
void AddSC_dungeon_bosses_sm_commandscript();
// Scarlet Monastery bosses (one file per boss WP). Wave 1, the Graveyard and the Library:
void AddSC_boss_interrogator_vishas_rework();           // D1: boss_interrogator_vishas_rework
void AddSC_boss_ironspine_rework();                     // D2: boss_ironspine_rework
void AddSC_boss_azshir_fallen_champion_rework();        // D3: boss_fallen_champion_rework, boss_azshir_*_rework
void AddSC_boss_bloodmage_thalnos_rework();             // D4: boss_bloodmage_thalnos_rework
void AddSC_sm_thalnos_hard_mode();                      // D4H: the Desecration (`.dbtest sm desecration`)
void AddSC_boss_houndmaster_loksey_rework();            // D5: boss_houndmaster_loksey_rework
void AddSC_boss_ambrose_kell_rework();                  // D6: boss_ambrose_kell_rework (registered once D6 binds it)
void AddSC_boss_lector_hollis_grey_rework();            // D7: boss_lector_hollis_grey_rework (idem, D7)
void AddSC_boss_arcanist_doan_rework();                 // D8: boss_arcanist_doan_rework
void AddSC_sm_doan_hard_mode();                         // D8H: the Kel'Thuzad Heresy (`.dbtest sm heresy`)
// Wave 2, the Armory and the Cathedral (AIs registered only once wave 2 flips kWave2Bound / BIND_WAVE_2):
void AddSC_boss_forgemaster_gideon_crell_rework();      // D9: boss_forgemaster_gideon_crell_rework
void AddSC_boss_drillmaster_corin_halden_rework();      // D10: boss_drillmaster_corin_halden_rework
void AddSC_boss_herod_rework();                         // D11: boss_herod_rework
void AddSC_sm_herod_hard_mode();                        // D11H: Call to Arms (`.dbtest sm calltoarms`)
void AddSC_boss_gardener_rework();                      // D12: boss_gardener_rework (Brother Aldous Thorne)
void AddSC_boss_mograine_rework();                      // D13: boss_mograine_rework (the Last Stand)
void AddSC_boss_whitemane_rework();                     // D14: boss_whitemane_rework
void AddSC_sm_whitemane_hard_mode();                    // D14H: The Truth (`.dbtest sm truth`)
// Ragefire Chasm (map 389): the Ragefire Chasm skeleton (WP-S0): the bosses (one file per boss WP), the instance
// (registered under the stock name instance_ragefire_chasm, replacing the empty stock one) and the `.dbtest rfc` shell
void AddSC_boss_oggleflint_rework();        // D1: boss_oggleflint_rework, npc_rfc_borer
void AddSC_boss_jergosh_rework();           // D2: boss_jergosh_rework, npc_rfc_soul_wisp
void AddSC_boss_bazzalan_rework();          // D3: boss_bazzalan_rework
void AddSC_boss_taragaman_rework();         // D4: boss_taragaman_rework
void AddSC_rfc_taragaman_hard_mode();       // D4H: Starving: go_rfc_blood_shrine, go_rfc_pour_spot,
                                            // npc_rfc_blood_globule (`.dbtest rfc starving`)
void AddSC_instance_ragefire_chasm_rework();
void AddSC_dungeon_bosses_rfc_commandscript();
// Zul'Farrak (map 209): the Zul'Farrak skeleton (WP-S0): the bosses and the crew (one file per WP), the instance
// (registered under the stock name instance_zulfarrak, replacing the stock one) and the `.dbtest zf` shell
void AddSC_boss_theka_rework();             // D1: boss_theka_rework
void AddSC_boss_antusul_rework();           // D2: boss_antusul_rework, npc_antusul_servant_rework
void AddSC_boss_zumrah_rework();            // D3: boss_zumrah_rework
void AddSC_boss_sandfury_executioner_rework();  // D4a: boss_sandfury_executioner_rework (the Block, stage 1)
void AddSC_pyramid_stair_rework();          // D4b: the Stair and the Altar's directors (stages 2, 3), the specialists
void AddSC_boss_sezzziz_rework();           // D4b: boss_sezzziz_rework, boss_nekrum_rework
void AddSC_zf_bly_crew();                   // CR: npc_bly_crew_bly, _raven, _oro, _weegli, _murta
void AddSC_bly_crew_fight_rework();         // D5: the crew's fight (`.dbtest zf blyfight`)
void AddSC_boss_ukorz_rework();             // D6: boss_ukorz_rework, boss_ruuzlu_rework
void AddSC_boss_gahzrilla_rework();         // D7: boss_velratha_rework, boss_gahzrilla_rework
void AddSC_gahzrilla_crew_hard_mode();      // D7Ha: The Crew at the Pool (`.dbtest zf poolcrew`)
void AddSC_gahzrilla_deluge();              // D7Hb: the Deluge (`.dbtest zf deluge`)
void AddSC_instance_zulfarrak_rework();     // S0: the instance, go_zf_troll_cage
void AddSC_dungeon_bosses_zf_commandscript();
// Gnomeregan (map 90): the Gnomeregan skeleton (WP-S0): the bosses (one file per WP), the hard mode packages, the
// instance (registered under the stock name instance_gnomeregan, replacing the stock one; npc_kernobee stays) and the
// `.dbtest gnomer` shell
void AddSC_boss_techbot_rework();               // D1: boss_techbot_rework
void AddSC_boss_viscous_fallout_rework();       // D2: boss_viscous_fallout_rework
void AddSC_boss_electrocutioner_rework();       // D3: boss_electrocutioner_rework
void AddSC_boss_mobile_alert_system_rework();   // D4: boss_mobile_alert_system_rework
void AddSC_boss_crowd_pummeler_rework();        // D5: boss_crowd_pummeler_rework
void AddSC_boss_thermaplugg_rework();           // D6: boss_thermaplugg_rework (ThermapluggFight.h's registry)
void AddSC_thermaplugg_hard_mode();             // D6Ha: the Whole Workshop, part a (`.dbtest gnomer workshop`)
void AddSC_thermaplugg_hard_mode_machines();    // D6Hb: the Whole Workshop, part b (`.dbtest gnomer schematics`)
void AddSC_instance_gnomeregan_rework();        // S0: the instance, go_gnomer_workshop_door
void AddSC_dungeon_bosses_gnomer_commandscript();
// Uldaman (map 70): the Uldaman skeleton (WP-S0): the bosses (one file per WP; sections 2 and 3 registered, bound by
// their WPs), the hard mode package, the Makers' Lights helper (no AddSC_: Ironaya and the hard mode call it), the
// instance (registered under the stock name instance_uldaman, replacing the stock one; the three stock spell scripts
// stay) and the `.dbtest uldaman` shell
void AddSC_boss_revelosh_rework();              // D1: boss_revelosh_rework
void AddSC_boss_lost_dwarves_rework();          // D2: boss_baelog_rework, boss_eric_rework, boss_olaf_rework
void AddSC_boss_ironaya_rework();               // D3: boss_ironaya_rework
void AddSC_boss_obsidian_sentinel_rework();     // D4: boss_obsidian_sentinel_rework
void AddSC_boss_ancient_stone_keeper_rework();  // D5: boss_ancient_stone_keeper_rework
void AddSC_boss_galgann_firehammer_rework();    // D6: boss_galgann_firehammer_rework
void AddSC_boss_grimlok_rework();               // D7: boss_grimlok_rework
void AddSC_boss_stone_keepers_rework();         // D8: boss_stone_keeper_rework
void AddSC_boss_archaedas_rework();             // D9: boss_archaedas_rework (ArchaedasFight.h's registry)
void AddSC_archaedas_hard_mode();               // D9H: The Makers' Lights (`.dbtest uldaman makers`)
void AddSC_instance_uldaman_rework();           // S0: the instance
void AddSC_dungeon_bosses_uldaman_commandscript();
// Zul'Gurub (map 309): the Zul'Gurub skeleton (WP-S0): the bosses (one file per WP on the raid boss frame; wave 1, the
// five priests, bound; wave 2 registers only while ZulGurubRework::kWave2Bound), the hard mode packages, the kit (the
// altars go_zg_altar, spell_zg_blood_offering), the instance (registered under the stock name instance_zulgurub,
// replacing the stock one; the stock creature, gameobject and spell scripts stay registered) and the `.dbtest zg` shell
void AddSC_boss_jeklik_rework();                // D1: boss_jeklik_rework
void AddSC_boss_venoxis_rework();               // D2: boss_venoxis_rework
void AddSC_boss_marli_rework();                 // D3: boss_marli_rework
void AddSC_boss_thekal_rework();                // D4: boss_thekal_rework
void AddSC_boss_arlokk_rework();                // D5: boss_arlokk_rework
void AddSC_zg_jeklik_hard_mode();               // D1H: The low flight (`.dbtest zg jeklikhm`)
void AddSC_zg_venoxis_hard_mode();              // D2H: Serenity (`.dbtest zg venoxishm`)
void AddSC_zg_marli_hard_mode();                // D3H: Two bodies (`.dbtest zg marlihm`)
void AddSC_zg_thekal_hard_mode();               // D4H: Tigers (`.dbtest zg thekalhm`)
void AddSC_zg_arlokk_hard_mode();               // D5H: Bethekk (`.dbtest zg arlokkhm`)
void AddSC_boss_mandokir_rework();              // D6: boss_mandokir_rework (wave 2)
void AddSC_boss_gahzranka_rework();             // D7: boss_gahzranka_rework (wave 2)
void AddSC_boss_edge_of_madness_rework();       // D8: boss_edge_of_madness_rework (wave 2)
void AddSC_boss_jindo_rework();                 // D9: boss_jindo_rework (wave 2)
void AddSC_boss_hakkar_rework();                // D10: boss_hakkar_rework (wave 2)
void AddSC_zg_hakkar_hard_mode();               // D10H: Aspects (`.dbtest zg hakkarhm`)
void AddSC_zul_gurub_kit();                     // S0: go_zg_altar, spell_zg_blood_offering
void AddSC_instance_zulgurub_rework();          // S0: the instance
void AddSC_dungeon_bosses_zg_commandscript();
// Stormwind Stockade (map 34): the Stockade skeleton (WP-S0): the bosses (one file per WP, all six bound by S0's
// dbc-tools files), the hard mode package, the hostage tricks (no AddSC_: the bosses and the hard mode call them), the
// instance (registered under the stock name instance_the_stockade, replacing the empty stock one; also the guards'
// AIs npc_stockade_captured_guard, npc_stockade_rescued_guard and npc_stockade_dialogue_guard) and the
// `.dbtest stockade` shell
void AddSC_boss_targorr_rework();               // D1: boss_targorr_rework
void AddSC_boss_bruegal_ironknuckle_rework();   // D2: boss_bruegal_ironknuckle_rework
void AddSC_boss_dextren_ward_rework();          // D3: boss_dextren_ward_rework
void AddSC_boss_kam_deepfury_rework();          // D4: boss_kam_deepfury_rework
void AddSC_boss_hamhock_rework();               // D5: boss_hamhock_rework
void AddSC_boss_bazil_thredd_rework();          // D6: boss_bazil_thredd_rework (BazilFight.h's registry)
void AddSC_bazil_hard_mode();                   // D6H: Storm the Room (`.dbtest stockade stormroom`)
void AddSC_instance_the_stockade_rework();      // S0: the instance and the guards' AIs
void AddSC_dungeon_bosses_stockade_commandscript();
// Dire Maul (map 429): the Dire Maul skeleton (WP-S0): the kit (go_dm_fel_ripe_pod, go_dm_arcane_limiter, the
// henchman move registry), the instance (registered under the stock name instance_dire_maul, replacing the stock
// one; stock boss_isalien stays) and the `.dbtest diremaul` shell. The boss WPs add their lines here through the
// orchestrator.
void AddSC_dire_maul_kit();                     // S0: go_dm_fel_ripe_pod, go_dm_arcane_limiter
void AddSC_instance_dire_maul_rework();         // S0: the instance
void AddSC_boss_zevrim_thornhoof_rework();      // D1: boss_zevrim_thornhoof_rework, npc_dm_thorn_bindings
void AddSC_boss_hydrospawn_rework();            // D2: boss_hydrospawn_rework, npc_hydroling_rework
void AddSC_boss_lethtendris_rework();           // D3: boss_lethtendris_rework and Pimgib's AI
void AddSC_boss_alzzin_rework();                // D4: boss_alzzin_rework (AlzzinFight.h's hooks)
void AddSC_alzzin_hard_mode();                  // D4H: The Nightmare Grove (`.dbtest diremaul grove`)
void AddSC_boss_tendris_warpwood_rework();      // D5: boss_tendris_warpwood_rework
void AddSC_boss_illyanna_ravenoak_rework();     // D6: boss_illyanna_ravenoak_rework, npc_ferra_rework
void AddSC_boss_magister_kalendris_rework();    // D7: boss_magister_kalendris_rework, npc_dm_shade_of_kalendris
void AddSC_boss_prince_tortheldrin_rework();    // D8: boss_prince_tortheldrin_rework
void AddSC_boss_immolthar_rework();             // D9: boss_immolthar_rework (ImmoltharFight.h's hooks)
void AddSC_immolthar_hard_mode();               // D9H: Chain Him Yourselves (`.dbtest diremaul chains`)
void AddSC_boss_guard_moldar_rework();          // D10: boss_guard_moldar_rework + Da Court lane and door moves
void AddSC_boss_stomper_kreeg_rework();         // D11: boss_stomper_kreeg_rework + Da Court round move
void AddSC_boss_guard_fengus_rework();          // D12: boss_guard_fengus_rework + Da Court chase and whirlwind
void AddSC_boss_guard_slipkik_rework();         // D13: boss_guard_slipkik_rework + Da Court web move
void AddSC_boss_captain_kromcrush_rework();     // D14: Kromcrush, his squads, Da Court orders
void AddSC_boss_king_gordok_rework();           // D15: King Gordok and Cho'Rush (GordokFight.h's hooks)
void AddSC_gordok_hard_mode();                  // D15H: Da Court (`.dbtest diremaul court`)
void AddSC_dungeon_bosses_diremaul_commandscript();
// Wailing Caverns (map 43): the Wailing Caverns skeleton (WP-S0): the kit (go_wc_dwell_object, the dream and Fragment
// helpers, the awakening's helpers), the instance (registered under the stock name instance_wailing_caverns, replacing
// the stock one) and the `.dbtest wailing` shell. The boss WPs (D1 to D9, D9H) add their lines here through the
// orchestrator.
void AddSC_wailing_caverns_kit();               // S0: go_wc_dwell_object
void AddSC_instance_wailing_caverns_rework();   // S0: the instance
void AddSC_boss_lady_anacondra_rework();         // D1: Lady Anacondra (.dbtest wailing anacondra)
void AddSC_boss_kresh_rework();                 // D2: Kresh (.dbtest wailing kresh)
void AddSC_boss_lord_cobrahn_rework();          // D3: Lord Cobrahn and the Dream Serpent (.dbtest wailing cobrahn)
void AddSC_boss_lord_pythas_rework();           // D4: Lord Pythas (.dbtest wailing pythas)
void AddSC_boss_skum_rework();                  // D5: Skum (.dbtest wailing skum)
void AddSC_boss_deviate_faerie_dragon_rework(); // D6: the Deviate Faerie Dragon, the rare (.dbtest wailing dragon)
void AddSC_boss_lord_serpentis_rework();        // D7: Lord Serpentis and the Stable (.dbtest wailing serpentis)
void AddSC_boss_mutanus_the_devourer_rework(); // D9: Mutanus, the ectoplasms and thorns (.dbtest wailing mutanus)
void AddSC_npc_naralex_awakening_rework();     // D9: the Disciple and Naralex, the awakening scene
void AddSC_mutanus_hard_mode();                // D9H: Wake Him All at Once (.dbtest wailing wakeall)
void AddSC_boss_verdan_the_everliving_rework(); // D8: Verdan and the Living Vine (.dbtest wailing verdan)
void AddSC_dungeon_bosses_wailing_commandscript();
// Razorfen Kraul (map 47): the Razorfen Kraul skeleton (WP-S0): the instance (registered under the stock name
// instance_razorfen_kraul, replacing the stock one), the boss stubs every boss WP fills and the `.dbtest kraul` shell.
// The boss WPs (D1 to D9, D8H) and Q add their lines here through the orchestrator.
void AddSC_instance_razorfen_kraul_rework();        // S0: the instance
void AddSC_boss_roogug_rework();                    // D1: Roogug (.dbtest kraul roogug)
void AddSC_boss_death_speaker_jargba_rework();      // D2: Death Speaker Jargba (.dbtest kraul jargba)
void AddSC_boss_aggem_thorncurse_rework();          // D3: Aggem Thorncurse and the Boar Spirit (.dbtest kraul aggem)
void AddSC_boss_overlord_ramtusk_rework();          // D4: Overlord Ramtusk and the Spearhides (.dbtest kraul ramtusk)
void AddSC_boss_earthcaller_halmgar_rework();       // D5: Earthcaller Halmgar, the rare (.dbtest kraul halmgar)
void AddSC_boss_agathelos_the_raging_rework();      // D6: Agathelos the Raging and his walk (.dbtest kraul agathelos)
void AddSC_boss_blind_hunter_rework();              // D7: the Blind Hunter, the rare (.dbtest kraul hunter)
void AddSC_boss_charlga_razorflank_rework();        // D8: Charlga Razorflank (CharlgaFight.h's hooks)
void AddSC_charlga_hard_mode();                     // D8H: Our New Allies (.dbtest kraul allies)
void AddSC_boss_the_tainted_blood_rework();         // D9: The Tainted Blood (.dbtest kraul tainted)
void AddSC_npc_willix_defense_rework();             // Q: Willix's defense (registers nothing until Q binds 4508)
void AddSC_dungeon_bosses_kraul_commandscript();
// Blackfathom Deeps (map 48): the Blackfathom Deeps skeleton (WP-S0): the instance (registered under the stock name
// instance_blackfathom_deeps, replacing the stock one), the boss stubs every boss WP fills and the `.dbtest bfd` shell.
// The boss WPs (D1 to D8, D8H) and Q add their lines here through the orchestrator.
void AddSC_instance_blackfathom_deeps_rework();     // S0: the instance
void AddSC_boss_baron_aquanis_rework();             // D1: Baron Aquanis (.dbtest bfd baron)
void AddSC_boss_ghamoora_rework();                  // D2: Ghamoo-ra (.dbtest bfd ghamoora)
void AddSC_boss_lady_sarevess_rework();             // D3: Lady Sarevess (.dbtest bfd sarevess)
void AddSC_boss_gelihast_rework();                  // D4: Gelihast (.dbtest bfd gelihast)
void AddSC_boss_lorgus_jett_rework();               // D5: Lorgus Jett (.dbtest bfd lorgus)
void AddSC_boss_kelris_rework();                    // D6: Twilight Lord Kelris (.dbtest bfd kelris)
void AddSC_boss_old_serrakis_rework();              // D7: Old Serra'kis (.dbtest bfd serrakis)
void AddSC_boss_akumai_rework();                    // D8: Aku'mai (AkumaiFight.h's hooks)
void AddSC_akumai_hard_mode_rework();               // D8H: The Void (.dbtest bfd void)
void AddSC_go_twilight_reliquary_rework();          // D8H: the Twilight Reliquary (.dbtest bfd reliquary)
void AddSC_dungeon_bosses_bfd_commandscript();
// Razorfen Downs (map 129): the Razorfen Downs skeleton (WP-S0): the instance (registered under the stock name
// instance_razorfen_downs, replacing the stock one), the boss stubs every boss WP fills and the `.dbtest rfd` shell.
// The boss WPs (D1 to D6, D6H) and Q add their lines here through the orchestrator.
void AddSC_instance_razorfen_downs_rework();        // S0: the instance
void AddSC_boss_the_idol_rework();                  // D1: The Idol, Plaguemaw (.dbtest rfd idol)
void AddSC_boss_tutenkash_rework();                 // D2: Tuten'kash (.dbtest rfd tutenkash)
void AddSC_boss_mordresh_fire_eye_rework();         // D3: Mordresh Fire Eye (.dbtest rfd mordresh)
void AddSC_boss_glutton_rework();                   // D4: Glutton (.dbtest rfd glutton)
void AddSC_boss_ragglesnout_rework();               // D5: Ragglesnout, the rare (.dbtest rfd ragglesnout)
void AddSC_boss_amnennar_the_coldbringer_rework();  // D6: Amnennar the Coldbringer (AmnennarFight.h's hooks)
void AddSC_amnennar_hard_mode_rework();             // D6H: The Long Cold (.dbtest rfd longcold)
void AddSC_go_coldbringers_phylactery_rework();     // D6H: the Coldbringer's Phylactery (.dbtest rfd phylactery)
void AddSC_dungeon_bosses_rfd_commandscript();
// Maraudon (map 349): the Maraudon skeleton (WP-S0): the instance (registered under the stock name instance_maraudon,
// replacing the stock one), the boss stubs every boss WP fills and the `.dbtest mara` shell. The boss WPs (D1 to D9,
// D9H) and Q add their lines here through the orchestrator.
void AddSC_instance_maraudon_rework();              // S0: the instance
void AddSC_boss_noxxion_rework();                   // D1: Noxxion (.dbtest mara noxxion)
void AddSC_boss_razorlash_rework();                 // D2: Razorlash (.dbtest mara razorlash)
void AddSC_boss_lord_vyletongue_rework();           // D3: Lord Vyletongue (.dbtest mara vyletongue)
void AddSC_boss_meshlok_rework();                   // D4: Meshlok the Harvester, the rare (.dbtest mara meshlok)
void AddSC_boss_celebras_the_cursed_rework();       // D5: Celebras the Cursed (.dbtest mara celebras)
void AddSC_boss_rotgrip_rework();                   // D6: Rotgrip (.dbtest mara rotgrip)
void AddSC_boss_landslide_rework();                 // D7: Landslide (.dbtest mara landslide)
void AddSC_boss_tinkerer_gizlock_rework();          // D8: Tinkerer Gizlock (.dbtest mara gizlock)
void AddSC_boss_princess_theradras_rework();        // D9: Princess Theradras (TheradrasFight.h's hooks)
void AddSC_theradras_hard_mode_rework();            // D9H: Mother of the Centaur (.dbtest mara mother)
void AddSC_npc_zaetar_bound_spirit_rework();        // D9H: Zaetar's Bound Spirit (.dbtest mara bound)
void AddSC_dungeon_bosses_mara_commandscript();
// Sunken Temple (map 109): the Sunken Temple skeleton (WP-S0): the instance (registered under the stock name
// instance_sunken_temple, replacing the stock one; with go_sunk_atalai_statue and the inert Hex of Jammal'an and Awaken
// the Soulflayer spell scripts), the boss stubs every boss WP fills and the `.dbtest sunk` shell. The boss WPs (D1 to
// D8, D6H, D7H) and Q add their lines here through the orchestrator. KT-ST's SunkenTempleKit has no AddSC_.
void AddSC_instance_sunken_temple_rework();         // S0: the instance, the statues, the two inert spell scripts
void AddSC_boss_dreamscythe_rework();               // D1: Dreamscythe (.dbtest sunk dreamscythe)
void AddSC_boss_weaver_rework();                    // D2: Weaver (.dbtest sunk weaver)
void AddSC_boss_morphaz_hazzas_rework();            // D3: Morphaz and Hazzas (.dbtest sunk pair)
void AddSC_boss_jammalan_ogom_rework();             // D4: Jammal'an and Ogom (.dbtest sunk jammalan)
void AddSC_boss_avatar_of_hakkar_rework();          // D5: the Avatar of Hakkar (.dbtest sunk avatar)
void AddSC_boss_shade_of_eranikus_rework();         // D6: the Shade of Eranikus (ShadeFight.h's hooks)
void AddSC_shade_of_eranikus_hard_mode_rework();    // D6H: Wake the Dreamer (.dbtest sunk shadehm)
void AddSC_go_essence_font_wake_rework();           // D6H: the Essence Font (go_essence_font_wake)
void AddSC_boss_atalalarion_rework();               // D7: Atal'alarion (AtalalarionFight.h's hooks)
void AddSC_atalalarion_hard_mode_rework();          // D7H: The Wardens Return (.dbtest sunk atalhm)
void AddSC_defenders_sunken_temple_rework();        // D8: the six statue Defenders (.dbtest sunk defenders)
void AddSC_dungeon_bosses_sunk_commandscript();
// Molten Core (map 409, a raid): the instance with the runes and the brands, the boss, hard mode and trash kit stubs
// every WP fills (src/MoltenCore/; HANDOFF 3.2) and the `.dbtest mc` shell. The gear's two files keep their own lines.
void AddSC_instance_molten_core_rework();           // S0: the instance, the runes (go_mcore_rune)
void AddSC_mcore_kit();                             // KT-MC: the encounter kit, the brands and the trash frame
void AddSC_boss_lucifron_rework();                  // D1: Lucifron (.dbtest mc lucifron)
void AddSC_boss_magmadar_rework();                  // D2: Magmadar (.dbtest mc magmadar)
void AddSC_boss_gehennas_rework();                  // D3: Gehennas (.dbtest mc gehennas)
void AddSC_boss_garr_rework();                      // D4: Garr (.dbtest mc garr)
void AddSC_boss_shazzrah_rework();                  // D5: Shazzrah (.dbtest mc shazzrah)
void AddSC_boss_baron_geddon_rework();              // D6: Baron Geddon (.dbtest mc geddon)
void AddSC_boss_sulfuron_rework();                  // D7: Sulfuron Harbinger (.dbtest mc sulfuron)
void AddSC_boss_golemagg_rework();                  // D8: Golemagg (.dbtest mc golemagg)
void AddSC_boss_majordomo_rework();                 // D9: Majordomo Executus (.dbtest mc majordomo)
void AddSC_boss_ragnaros_rework();                  // D10: Ragnaros (RagnarosFight.h's hooks; .dbtest mc ragnaros)
void AddSC_ragnaros_hard_mode_rework();             // D10H: the seven runes (.dbtest mc runes)
void AddSC_mcore_trash_kits_a();                    // T1: trash kit A
void AddSC_mcore_trash_kits_b();                    // T2: trash kit B
void AddSC_mcore_trash_packs();                     // T0: the pack table (pull to spawn guid)
void AddSC_mcore_drills();                          // G0: the drill drivers (registered in a dpssim run only)
void AddSC_dungeon_bosses_mc_commandscript();
// T1 world bosses (Azuregos map 1, Lord Kazzak map 0; WP-WS0): the open-world frame's lockout hooks, both bosses and
// `.wbtest` (src/WorldBosses/WorldBossKit.cpp; the boss WPs never edit this file)
void AddSC_world_bosses_rework();
// Stratholme hard mode items (wave 1 dungeon items): the Balnazzar and Baron Rivendare hard mode item effects
void AddSC_strat_hard_mode_items();         // spell_strat_dust_of_the_nathrezim, spell_strat_two_faced_tome,
                                            // spell_strat_ysidas_locket, spell_strat_blade_of_the_condemned,
                                            // spell_strat_deathchargers_spur, StratholmeCondemnedDamage

// Shadowfang Keep hard mode items (wave 1 dungeon items): the Archmage Arugal hard mode item effects
void AddSC_sfk_hard_mode_items();           // spell_sfk_arugals_shadow_tome, spell_sfk_arugals_voidwalker

// Scholomance items (wave 1 dungeon items): the scripted Scholomance item effects
void AddSC_scholo_items();                  // spell_scholo_phylactery_shard, spell_scholo_bonechill_blade,
                                            // spell_scholo_transfer_papers, spell_scholo_darkmasters_portal_rod

// Blackrock Spire hard mode items (wave 2 dungeon items): the Wyrmthalak and Drakkisath hard mode item effects
void AddSC_brs_hard_mode_items();           // spell_brs_ward_of_the_three_tribes, spell_brs_champions_mark

// Blackrock Depths hard mode items (wave 2 dungeon items): the Encore, Incendius, Argelmach and Emperor items
void AddSC_brd_hard_mode_items();           // BrdExecutionerDamage, spell_brd_korvs_spirit_fetish,
                                            // spell_brd_scepter_of_the_molten_lake, spell_brd_lava_spawn,
                                            // spell_brd_prototype_power_core, spell_brd_golemwrights_mending_rod,
                                            // spell_brd_mending_servo, spell_brd_electrons_lethal_coil,
                                            // spell_brd_volcanic_heartstone, spell_brd_orb_of_the_sorcerer_thane

// Scarlet Monastery hard mode items (scarlet gear): the Thalnos, Doan, Herod and Whitemane items
void AddSC_sm_hard_mode_items();            // spell_sm_pureblood_rallying_standard, spell_sm_one_roll_per_cast,
                                            // spell_sm_fathers_verdict, spell_sm_inquisitors_rosary

// Ragefire Chasm hard mode items (ragefire gear): the Taragaman, Starving items
void AddSC_rfc_hard_mode_items();           // spell_rfc_taragamans_fang, spell_rfc_hungering_bite,
                                            // spell_rfc_heart_of_the_starving, spell_rfc_one_roll_per_cast

// Zul'Farrak hard mode items (zul-farrak gear): the Crew at the Pool items
void AddSC_zf_hard_mode_items();            // spell_zf_scale_of_the_storm_god, spell_zf_static_discharge,
                                            // spell_zf_stormcharged_fang, spell_zf_sergeants_whistle

// Zul'Farrak list items (zul-farrak gear): the tier-matched Sul'thraze join
void AddSC_zf_sulthraze_join();             // spell_zf_call_of_sulthraze, SulthrazeJoinWorldScript

// Gnomeregan hard mode items (gnomeregan gear): the Whole Workshop items
void AddSC_gnomer_hard_mode_items();        // spell_gnomer_item_meltdown_pulse, spell_gnomer_item_walking_bomb,
                                            // spell_gnomer_item_walking_bomb_launcher,
                                            // spell_gnomer_item_walking_bomb_blast,
                                            // spell_gnomer_item_master_punch_card

// Uldaman hard mode items (uldaman gear): The Makers' Lights items
void AddSC_uldaman_hard_mode_items();       // spell_uldaman_item_waking_stone, spell_uldaman_item_earthen_trample,
                                            // spell_uldaman_item_lightbound_choker,
                                            // spell_uldaman_item_fragment_of_the_disks,
                                            // spell_uldaman_item_disk_replay

// Zul'Gurub hard mode items (zul gurub gear): the sixteen Hakkari-tier item effects
void AddSC_zg_hard_mode_items();            // spell_zg_item_* (Wings of Vengeance, Censer of Serenity, Blessed
                                            // Ground, Broodmother's Silk Leggings, Spiderling Bite, Bethekk's Shroud,
                                            // Mark of Arlokk, Shadow Panther, Heartspike, Corrupted Blood, Bulwark of
                                            // the Five Loa, loa aids, Scepter of the Soulflayer, one roll per cast,
                                            // wound on hit)

// Stormwind Stockade gear: the list effects and the three hard mode items
void AddSC_stockade_items();                // spell_stockade_item_* (Token of the Reprieve, Thandol Span Charge, fuse
                                            // and blast, Smoke Bomb, Prison Shank, Guard's Lantern, Riot Leader's
                                            // Whistle, Blade Left in the Dark), npc_stockade_item_riot_guard

// Dire Maul list items (dire maul gear): the list effects (Pimgib's Collar, Mindtap Talisman, Last Call Bell)
void AddSC_dire_maul_items();  // Dire Maul gear: spell_dmaul_item_* (list effects)

// Dire Maul hard mode items (dire maul gear): The Nightmare Grove, Chain Him Yourselves and Da Court items
void AddSC_dire_maul_hard_mode_items();     // spell_dmaul_item_* (Fel-ripe Seed, Wildshaper's Hide, Felvine
                                            // Scythe, Link of the Binding Chain, Eye of Immol'thar, Summoner's
                                            // Severed Cuffs, Cho'Rush's Gavel, Chain of Da Court, Kingslayer's
                                            // Pauldrons)

// Wailing Caverns list items (wailing caverns gear): the list effects (Pythas's Lightning Rod, Stinging Viper,
// Venomstrike, Naralex's Dreamcatcher, Ripclaw's Collar)
void AddSC_wailing_caverns_items();  // Wailing Caverns gear: spell_wc_item_* (list effects)

// Wailing Caverns hard mode items (wailing caverns gear): Mutanus the Devourer, Wake Him All at Once
void AddSC_wailing_caverns_hard_mode_items();  // spell_wc_item_* (Fragment of Nightmare, The Devourer's Maw)

// Razorfen Kraul list items (razorfen kraul gear): the list effects (Volatile Flask, Ramtusk's Broken Tusk,
// Draught of the Boar God)
void AddSC_razorfen_kraul_items();  // Razorfen Kraul gear: spell_rfk_item_* (list effects)

// Razorfen Kraul hard mode items (razorfen kraul gear): Charlga Razorflank, The Plagued Well
void AddSC_razorfen_kraul_hard_mode_items();  // spell_rfk_item_* (Jawbone of the Risen Crone, Vial of Tainted Blood)

// Blackfathom Deeps list items (blackfathom deeps gear): the list effects (Geyser Stone, Darkwater Talwar, Puffer
// Bladder, Bite of Serra'kis, Strike of the Hydra, Fang of Aku'mai)
void AddSC_blackfathom_deeps_items();  // Blackfathom Deeps gear: spell_bfd_item_* (list effects)

// Blackfathom Deeps hard mode items (blackfathom deeps gear): Aku'mai, The Void
void AddSC_blackfathom_deeps_hard_mode_items();  // spell_bfd_item_* (Void-touched Fang, Cloak of Dark Protection, Vial)

// Razorfen Downs list items (razorfen downs gear): the list effects (Cinder of the Quenched Idol, Second Helping,
// Hand of the Coldbringer, Glutton's Cleaver, Coldrage Dagger)
void AddSC_razorfen_downs_items();  // Razorfen Downs gear: spell_rfd_item_* (list effects)

// Razorfen Downs hard mode items (razorfen downs gear): Amnennar the Coldbringer, The Long Cold
void AddSC_razorfen_downs_hard_mode_items();  // spell_rfd_item_* (Longclimb Greaves, Rimeblade, Shroud)

// Maraudon list items (maraudon gear): the list effects (Dud Detonator, Keeper's Lucid Charm, Shardling Core, Satyr's
// Lash, Claw of Celebras, Gatorbite Axe, Fist of Stone, Princess Theradras' Scepter)
void AddSC_maraudon_items();  // Maraudon gear: spell_mara_item_* (list effects)

// Maraudon hard mode items (maraudon gear): Princess Theradras, Mother of the Centaur
void AddSC_maraudon_hard_mode_items();  // spell_mara_item_* (Maraudon hard mode: Blade, Chain, Bond of Stone,
                                        // Zaetar's Last Breath, Mother's Grief)

// Sunken Temple list items (sunken temple gear): the list effects (the six rebuilt weapon procs, Vial of Corrupted
// Blood, Shed Scale of the Dreamer)
void AddSC_sunken_temple_items();  // Sunken Temple gear: spell_sunk_item_* (list effects)

// Sunken Temple hard mode items (sunken temple gear): the Shade of Eranikus, Atal'alarion
void AddSC_sunken_temple_hard_mode_items();  // spell_sunk_item_* (Sunken Temple hard mode: the Lid, Waking
                                             // Nightmare, the Shroud, the Seal, the Band, the Torc, the Fetish)

// Molten Core list items (molten core gear): the 18 list effects (Lifted Doom, Earthshaker and Thunderstrike scripts)
void AddSC_molten_core_list_items();  // Molten Core gear: spell_mc_item_* (list effects)

// Molten Core hard mode items (molten core gear): Ragnaros's five trinkets and the Hydraxian ten
void AddSC_molten_core_hard_mode_items();  // spell_mc_item_* (Molten Core hard mode: Ragnaros's trinkets, the
                                           // Hydraxian ten)

// Healer trinkets (healer trinket effects): Shard of the Blood Filled Orb, Undying Ember, Whitemane's Vigil Candle,
// Martyr's Reliquary
void AddSC_healer_trinkets();               // spell_rfc_item_*, spell_brd_item_*, spell_sm_item_*, spell_zf_item_*

// Tank trinkets (tank trinket effects): Ringside Bell (Heart of the Scale and Deadman's Hand are pure data)
void AddSC_tank_trinkets();                 // spell_gnomer_item_ringside_bell

// Caster and melee trinkets (dps trinket effects): the thirteen Gnomeregan, Ragefire Chasm, Scarlet Monastery,
// Zul'Farrak, Uldaman, Blackrock Spire and Stratholme effects
void AddSC_dps_trinkets();                  // spell_gnomer_item_*, spell_rfc_item_*, spell_sm_item_*, spell_zf_item_*,
                                            // spell_uldaman_item_*, spell_brs_item_*, spell_strat_item_*

// Dungeon sets (item variants, Haunted set track): the Haunted set bonuses
void AddSC_haunted_set_bonuses();           // spell_haunted_* bonus scripts, HauntedSetSpellHooks, HauntedSetUnitHooks

// Dungeon sets (blackrock gear): the Molten set bonuses
void AddSC_molten_set_bonuses();            // spell_molten_* bonus scripts (Heat, eruptions, cooldown hooks)

// Dungeon sets (scarlet gear): the Zealot's set bonuses
void AddSC_zealot_set_bonuses();            // spell_zealot_* bonus scripts, ZealotSetUnitHooks

// Dungeon sets (dire maul gear): the four 2 piece jewelry sets
void AddSC_dire_maul_set_bonuses();         // spell_dmaul_set_* Dire Maul jewelry set bonuses

// Dungeon sets (wailing caverns gear): Embrace of the Viper (stock ItemSet 162, restated)
void AddSC_wailing_caverns_set_bonuses();   // spell_wc_set_* Embrace of the Viper (ItemSet 162)

void Addmod_dungeon_bossesScripts()
{
    AddSC_dungeon_kit_spells();
    AddSC_dungeon_kit_raid();
    AddSC_dungeon_kit_flight();
    AddSC_instance_deadmines_rework();
    AddSC_boss_rhahk_zor_rework();
    AddSC_boss_miner_johnson_rework();
    AddSC_boss_sneed_rework();
    AddSC_boss_gilnid_rework();
    AddSC_boss_mr_smite_rework();
    AddSC_boss_cookie_rework();
    AddSC_boss_captain_greenskin_rework();
    AddSC_boss_edwin_vancleef_rework();
    AddSC_vancleef_hard_mode();
    AddSC_dm_hard_mode_items();
    AddSC_instance_shadowfang_keep_rework();
    AddSC_boss_rethilgore_rework();
    AddSC_boss_razorclaw_rework();
    AddSC_boss_baron_silverlaine_rework();
    AddSC_boss_commander_springvale_rework();
    AddSC_boss_odo_the_blindwatcher_rework();
    AddSC_boss_deathsworn_captain_rework();
    AddSC_boss_fenrus_the_devourer_rework();
    AddSC_boss_wolf_master_nandos_rework();
    AddSC_boss_archmage_arugal_rework();
    AddSC_sfk_face_him_alone();
    AddSC_instance_scholomance_rework();
    AddSC_boss_jandice_barov_rework();
    AddSC_boss_rattlegore_rework();
    AddSC_boss_marduk_vectus_rework();
    AddSC_boss_ras_frostwhisper_rework();
    AddSC_boss_instructor_malicia_rework();
    AddSC_boss_doctor_theolen_krastinov_rework();
    AddSC_boss_lorekeeper_polkelt_rework();
    AddSC_boss_the_ravenian_rework();
    AddSC_boss_lord_alexei_barov_rework();
    AddSC_boss_lady_illucia_barov_rework();
    AddSC_boss_darkmaster_gandling_rework();
    AddSC_scholo_ras_hard_mode();
    AddSC_scholo_graduate_exam();
    AddSC_scholo_items();
    AddSC_instance_stratholme_rework();
    AddSC_boss_magistrate_barthilas_rework();
    AddSC_boss_baroness_anastari_rework();
    AddSC_boss_nerubenkan_rework();
    AddSC_boss_maleki_the_pallid_rework();
    AddSC_boss_ramstein_the_gorger_rework();
    AddSC_boss_baron_rivendare_rework();
    AddSC_strat_baron_hard_mode();
    AddSC_boss_the_unforgiven_rework();
    AddSC_boss_hearthsinger_forresten_rework();
    AddSC_boss_timmy_the_cruel_rework();
    AddSC_boss_malor_the_zealous_rework();
    AddSC_boss_cannon_master_willey_rework();
    AddSC_boss_archivist_galford_rework();
    AddSC_boss_dathrohan_balnazzar_rework();
    AddSC_strat_balnazzar_hard_mode();
    AddSC_instance_blackrock_spire_rework();
    AddSC_boss_highlord_omokk_rework();
    AddSC_boss_shadow_hunter_voshgajin_rework();
    AddSC_boss_warmaster_voone_rework();
    AddSC_boss_mother_smolderweb_rework();
    AddSC_boss_urok_doomhowl_rework();
    AddSC_boss_quartermaster_zigris_rework();
    AddSC_boss_halycon_gizrul_rework();
    AddSC_boss_overlord_wyrmthalak_rework();
    AddSC_brs_wyrmthalak_hard_mode();
    AddSC_boss_pyroguard_emberseer_rework();
    AddSC_boss_solakar_flamewreath_rework();
    AddSC_boss_rend_blackhand_rework();
    AddSC_boss_gyth_rework();
    AddSC_boss_the_beast_rework();
    AddSC_boss_drakkisath_rework();
    AddSC_brs_drakkisath_hard_mode();
    AddSC_instance_blackrock_depths_rework();
    AddSC_boss_high_interrogator_gerstahn_rework();
    AddSC_boss_lord_roccor_rework();
    AddSC_boss_houndmaster_grebmar_rework();
    AddSC_npc_grimstone_rework();
    AddSC_npc_ring_beast_rework();
    AddSC_boss_ring_champions_rework();
    AddSC_brd_ring_encore_hard_mode();
    AddSC_boss_pyromancer_loregrain_rework();
    AddSC_boss_warder_stilgiss_rework();
    AddSC_boss_watchman_doomgrip_rework();
    AddSC_npc_fineous_darkvire_rework();
    AddSC_boss_lord_incendius_rework();
    AddSC_brd_incendius_hard_mode();
    AddSC_boss_baelgar_rework();
    AddSC_boss_general_angerforge_rework();
    AddSC_boss_golem_lord_argelmach_rework();
    AddSC_brd_argelmach_hard_mode();
    AddSC_boss_hurley_blackbreath_rework();
    AddSC_npc_phalanx_rework();
    AddSC_boss_ambassador_flamelash_rework();
    AddSC_boss_the_seven_rework();
    AddSC_boss_magmus_rework();
    AddSC_boss_emperor_dagran_thaurissan_rework();
    AddSC_boss_moira_bronzebeard_rework();
    AddSC_brd_emperor_hard_mode();
    AddSC_npc_brd_marshal_windsor();
    AddSC_instance_scarlet_monastery_rework();
    AddSC_boss_interrogator_vishas_rework();
    AddSC_boss_ironspine_rework();
    AddSC_boss_azshir_fallen_champion_rework();
    AddSC_boss_bloodmage_thalnos_rework();
    AddSC_sm_thalnos_hard_mode();
    AddSC_boss_houndmaster_loksey_rework();
    AddSC_boss_ambrose_kell_rework();
    AddSC_boss_lector_hollis_grey_rework();
    AddSC_boss_arcanist_doan_rework();
    AddSC_sm_doan_hard_mode();
    AddSC_boss_forgemaster_gideon_crell_rework();
    AddSC_boss_drillmaster_corin_halden_rework();
    AddSC_boss_herod_rework();
    AddSC_sm_herod_hard_mode();
    AddSC_boss_gardener_rework();
    AddSC_boss_mograine_rework();
    AddSC_boss_whitemane_rework();
    AddSC_sm_whitemane_hard_mode();
    AddSC_boss_oggleflint_rework();
    AddSC_boss_jergosh_rework();
    AddSC_boss_bazzalan_rework();
    AddSC_boss_taragaman_rework();
    AddSC_rfc_taragaman_hard_mode();
    AddSC_instance_ragefire_chasm_rework();
    AddSC_boss_theka_rework();
    AddSC_boss_antusul_rework();
    AddSC_boss_zumrah_rework();
    AddSC_boss_sandfury_executioner_rework();
    AddSC_pyramid_stair_rework();
    AddSC_boss_sezzziz_rework();
    AddSC_zf_bly_crew();
    AddSC_bly_crew_fight_rework();
    AddSC_boss_ukorz_rework();
    AddSC_boss_gahzrilla_rework();
    AddSC_gahzrilla_crew_hard_mode();
    AddSC_gahzrilla_deluge();
    AddSC_instance_zulfarrak_rework();
    AddSC_boss_techbot_rework();
    AddSC_boss_viscous_fallout_rework();
    AddSC_boss_electrocutioner_rework();
    AddSC_boss_mobile_alert_system_rework();
    AddSC_boss_crowd_pummeler_rework();
    AddSC_boss_thermaplugg_rework();
    AddSC_thermaplugg_hard_mode();
    AddSC_thermaplugg_hard_mode_machines();
    AddSC_instance_gnomeregan_rework();
    AddSC_boss_revelosh_rework();
    AddSC_boss_lost_dwarves_rework();
    AddSC_boss_ironaya_rework();
    AddSC_boss_obsidian_sentinel_rework();
    AddSC_boss_ancient_stone_keeper_rework();
    AddSC_boss_galgann_firehammer_rework();
    AddSC_boss_grimlok_rework();
    AddSC_boss_stone_keepers_rework();
    AddSC_boss_archaedas_rework();
    AddSC_archaedas_hard_mode();
    AddSC_instance_uldaman_rework();
    AddSC_boss_jeklik_rework();
    AddSC_boss_venoxis_rework();
    AddSC_boss_marli_rework();
    AddSC_boss_thekal_rework();
    AddSC_boss_arlokk_rework();
    AddSC_zg_jeklik_hard_mode();
    AddSC_zg_venoxis_hard_mode();
    AddSC_zg_marli_hard_mode();
    AddSC_zg_thekal_hard_mode();
    AddSC_zg_arlokk_hard_mode();
    AddSC_boss_mandokir_rework();
    AddSC_boss_gahzranka_rework();
    AddSC_boss_edge_of_madness_rework();
    AddSC_boss_jindo_rework();
    AddSC_boss_hakkar_rework();
    AddSC_zg_hakkar_hard_mode();
    AddSC_zul_gurub_kit();
    AddSC_instance_zulgurub_rework();
    AddSC_boss_targorr_rework();
    AddSC_boss_bruegal_ironknuckle_rework();
    AddSC_boss_dextren_ward_rework();
    AddSC_boss_kam_deepfury_rework();
    AddSC_boss_hamhock_rework();
    AddSC_boss_bazil_thredd_rework();
    AddSC_bazil_hard_mode();
    AddSC_instance_the_stockade_rework();
    AddSC_dire_maul_kit();
    AddSC_instance_dire_maul_rework();
    AddSC_boss_zevrim_thornhoof_rework();
    AddSC_boss_hydrospawn_rework();
    AddSC_boss_lethtendris_rework();
    AddSC_boss_alzzin_rework();
    AddSC_alzzin_hard_mode();
    AddSC_boss_tendris_warpwood_rework();
    AddSC_boss_illyanna_ravenoak_rework();
    AddSC_boss_magister_kalendris_rework();
    AddSC_boss_prince_tortheldrin_rework();
    AddSC_boss_immolthar_rework();
    AddSC_immolthar_hard_mode();
    AddSC_boss_guard_moldar_rework();
    AddSC_boss_stomper_kreeg_rework();
    AddSC_boss_guard_fengus_rework();
    AddSC_boss_guard_slipkik_rework();
    AddSC_boss_captain_kromcrush_rework();
    AddSC_boss_king_gordok_rework();
    AddSC_gordok_hard_mode();
    AddSC_wailing_caverns_kit();
    AddSC_instance_wailing_caverns_rework();
    AddSC_boss_lady_anacondra_rework();
    AddSC_boss_kresh_rework();
    AddSC_boss_lord_cobrahn_rework();
    AddSC_boss_lord_pythas_rework();
    AddSC_boss_skum_rework();
    AddSC_boss_deviate_faerie_dragon_rework();
    AddSC_boss_lord_serpentis_rework();
    AddSC_boss_mutanus_the_devourer_rework();
    AddSC_npc_naralex_awakening_rework();
    AddSC_mutanus_hard_mode();
    AddSC_boss_verdan_the_everliving_rework();
    AddSC_instance_razorfen_kraul_rework();
    AddSC_boss_roogug_rework();
    AddSC_boss_death_speaker_jargba_rework();
    AddSC_boss_aggem_thorncurse_rework();
    AddSC_boss_overlord_ramtusk_rework();
    AddSC_boss_earthcaller_halmgar_rework();
    AddSC_boss_agathelos_the_raging_rework();
    AddSC_boss_blind_hunter_rework();
    AddSC_boss_charlga_razorflank_rework();
    AddSC_charlga_hard_mode();
    AddSC_boss_the_tainted_blood_rework();
    AddSC_npc_willix_defense_rework();
    AddSC_instance_blackfathom_deeps_rework();
    AddSC_boss_baron_aquanis_rework();
    AddSC_boss_ghamoora_rework();
    AddSC_boss_lady_sarevess_rework();
    AddSC_boss_gelihast_rework();
    AddSC_boss_lorgus_jett_rework();
    AddSC_boss_kelris_rework();
    AddSC_boss_old_serrakis_rework();
    AddSC_boss_akumai_rework();
    AddSC_akumai_hard_mode_rework();
    AddSC_go_twilight_reliquary_rework();
    AddSC_instance_razorfen_downs_rework();
    AddSC_boss_the_idol_rework();
    AddSC_boss_tutenkash_rework();
    AddSC_boss_mordresh_fire_eye_rework();
    AddSC_boss_glutton_rework();
    AddSC_boss_ragglesnout_rework();
    AddSC_boss_amnennar_the_coldbringer_rework();
    AddSC_amnennar_hard_mode_rework();
    AddSC_go_coldbringers_phylactery_rework();
    AddSC_instance_maraudon_rework();
    AddSC_boss_noxxion_rework();
    AddSC_boss_razorlash_rework();
    AddSC_boss_lord_vyletongue_rework();
    AddSC_boss_meshlok_rework();
    AddSC_boss_celebras_the_cursed_rework();
    AddSC_boss_rotgrip_rework();
    AddSC_boss_landslide_rework();
    AddSC_boss_tinkerer_gizlock_rework();
    AddSC_boss_princess_theradras_rework();
    AddSC_theradras_hard_mode_rework();
    AddSC_npc_zaetar_bound_spirit_rework();
    AddSC_instance_sunken_temple_rework();
    AddSC_boss_dreamscythe_rework();
    AddSC_boss_weaver_rework();
    AddSC_boss_morphaz_hazzas_rework();
    AddSC_boss_jammalan_ogom_rework();
    AddSC_boss_avatar_of_hakkar_rework();
    AddSC_boss_shade_of_eranikus_rework();
    AddSC_shade_of_eranikus_hard_mode_rework();
    AddSC_go_essence_font_wake_rework();
    AddSC_boss_atalalarion_rework();
    AddSC_atalalarion_hard_mode_rework();
    AddSC_defenders_sunken_temple_rework();
    AddSC_instance_molten_core_rework();
    AddSC_mcore_kit();
    AddSC_boss_lucifron_rework();
    AddSC_boss_magmadar_rework();
    AddSC_boss_gehennas_rework();
    AddSC_boss_garr_rework();
    AddSC_boss_shazzrah_rework();
    AddSC_boss_baron_geddon_rework();
    AddSC_boss_sulfuron_rework();
    AddSC_boss_golemagg_rework();
    AddSC_boss_majordomo_rework();
    AddSC_boss_ragnaros_rework();
    AddSC_ragnaros_hard_mode_rework();
    AddSC_mcore_trash_kits_a();
    AddSC_mcore_trash_kits_b();
    AddSC_mcore_trash_packs();
    AddSC_mcore_drills();
    AddSC_world_bosses_rework();
    AddSC_strat_hard_mode_items();
    AddSC_sfk_hard_mode_items();
    AddSC_brs_hard_mode_items();
    AddSC_brd_hard_mode_items();
    AddSC_sm_hard_mode_items();
    AddSC_rfc_hard_mode_items();
    AddSC_zf_hard_mode_items();
    AddSC_zf_sulthraze_join();
    AddSC_gnomer_hard_mode_items();
    AddSC_uldaman_hard_mode_items();
    AddSC_zg_hard_mode_items();
    AddSC_stockade_items();
    AddSC_dire_maul_items();
    AddSC_dire_maul_hard_mode_items();
    AddSC_wailing_caverns_items();
    AddSC_wailing_caverns_hard_mode_items();
    AddSC_razorfen_kraul_items();
    AddSC_razorfen_kraul_hard_mode_items();
    AddSC_blackfathom_deeps_items();
    AddSC_blackfathom_deeps_hard_mode_items();
    AddSC_razorfen_downs_items();
    AddSC_razorfen_downs_hard_mode_items();
    AddSC_maraudon_items();
    AddSC_maraudon_hard_mode_items();
    AddSC_sunken_temple_items();
    AddSC_sunken_temple_hard_mode_items();
    AddSC_molten_core_list_items();
    AddSC_molten_core_hard_mode_items();
    AddSC_healer_trinkets();
    AddSC_tank_trinkets();
    AddSC_dps_trinkets();
    AddSC_haunted_set_bonuses();
    AddSC_molten_set_bonuses();
    AddSC_zealot_set_bonuses();
    AddSC_dire_maul_set_bonuses();
    AddSC_wailing_caverns_set_bonuses();
    // after the boss files: they register their `.dmtest` / `.sfktest` / `.dbtest scholo` / `.dbtest strat` /
    // `.dbtest brs` / `.dbtest brd` / `.dbtest sm` / `.dbtest rfc` / `.dbtest zf` / `.dbtest gnomer` /
    // `.dbtest uldaman` / `.dbtest zg` / `.dbtest stockade` / `.dbtest diremaul` / `.dbtest wailing` /
    // `.dbtest kraul` / `.dbtest bfd` / `.dbtest rfd` / `.dbtest mara` / `.dbtest sunk` / `.dbtest mc` tables from
    // their AddSC_ functions
    AddSC_dungeon_bosses_dmtest_commandscript();
    AddSC_dungeon_bosses_sfktest_commandscript();
    AddSC_dungeon_bosses_scholo_commandscript();
    AddSC_dungeon_bosses_strat_commandscript();
    AddSC_dungeon_bosses_brs_commandscript();
    AddSC_dungeon_bosses_brd_commandscript();
    AddSC_dungeon_bosses_sm_commandscript();
    AddSC_dungeon_bosses_rfc_commandscript();
    AddSC_dungeon_bosses_zf_commandscript();
    AddSC_dungeon_bosses_gnomer_commandscript();
    AddSC_dungeon_bosses_uldaman_commandscript();
    AddSC_dungeon_bosses_zg_commandscript();
    AddSC_dungeon_bosses_stockade_commandscript();
    AddSC_dungeon_bosses_diremaul_commandscript();
    AddSC_dungeon_bosses_wailing_commandscript();
    AddSC_dungeon_bosses_kraul_commandscript();
    AddSC_dungeon_bosses_bfd_commandscript();
    AddSC_dungeon_bosses_rfd_commandscript();
    AddSC_dungeon_bosses_mara_commandscript();
    AddSC_dungeon_bosses_sunk_commandscript();
    AddSC_dungeon_bosses_mc_commandscript();
}
