/*
 * This file is part of the AzerothCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

// This is where scripts' loading functions should be declared:
// void MyExampleScript()
void AddSC_custom_xp_rates();
void AddSC_custom_pve_always_hit();
void AddSC_custom_healing_dummy();
void AddSC_custom_training_dummy();
void AddSC_custom_shapeshift_appearance();
void AddSC_custom_spell_potency();
void AddSC_custom_weapon_proficiency();
void AddSC_custom_haste_gcd();
void AddSC_custom_professions();
void AddSC_custom_gathering_ranks();
void AddSC_custom_crafting_missives();
void AddSC_custom_crafting_gems();
void AddSC_custom_crafting_enchants();
void AddSC_custom_crafting_runes();
void AddSC_custom_talent_ui();
void AddSC_custom_weapon_scaling();
void AddSC_custom_hero_test();
void AddSC_custom_hero();
void AddSC_custom_hero_class();
void AddSC_custom_hero_abilities();
void AddSC_custom_saved_builds();
void AddSC_custom_mystic_enchants();
void AddSC_custom_enchant_pure_shadow();
void AddSC_custom_enchant_frozen_chaos();
void AddSC_custom_enchant_arugal();
void AddSC_custom_enchant_harbinger();
void AddSC_custom_enchant_ice_lash();
void AddSC_custom_enchant_atonement();
void AddSC_custom_enchant_midnight_flames();
void AddSC_custom_enchant_hot_hands();
void AddSC_custom_enchant_warden();
void AddSC_custom_enchant_snowblind();
void AddSC_custom_enchant_fingers_of_death();
void AddSC_custom_enchant_consumed_by_fire();
void AddSC_custom_enchant_controlled_burn();
void AddSC_custom_enchant_frost_bomb();
void AddSC_custom_enchant_burning_darkness();
void AddSC_custom_enchant_harbinger_of_flame();
void AddSC_custom_enchant_amp_shadow_bolt();
void AddSC_custom_enchant_amp_arcane_missiles();
void AddSC_custom_enchant_amp_frostbolt();
void AddSC_custom_enchant_amp_chaos_bolt();
void AddSC_custom_enchant_amp_haunt();
void AddSC_custom_enchant_amp_wrath();
void AddSC_custom_enchant_amp_lava_lash();
void AddSC_custom_enchant_amp_smite();
void AddSC_custom_enchant_astral_bomber();
void AddSC_custom_enchant_verdant_convergence();
void AddSC_custom_enchant_winter_solstice();
void AddSC_custom_enchant_prophet_of_wrath();
void AddSC_custom_enchant_twilight_paragon();
void AddSC_custom_enchant_solar_flare();
void AddSC_custom_enchant_endless_agony();
void AddSC_custom_enchant_amp_ice_lance();
void AddSC_custom_enchant_amp_pyroblast();
void AddSC_custom_enchant_amp_holy_fire();
void AddSC_custom_enchant_arcane_thunder_seer();
void AddSC_custom_enchant_hydromancer();
void AddSC_custom_enchant_elemental_destruction();
void AddSC_custom_enchant_righteous_flames();
void AddSC_custom_enchant_holy_ascension();
void AddSC_custom_enchant_echoing_light();
void AddSC_custom_enchant_demonic_persistence();
void AddSC_custom_enchant_legacy_of_the_arcanist();
void AddSC_custom_enchant_amp_lightning_bolt();
void AddSC_custom_enchant_amp_exorcism();
void AddSC_custom_enchant_twins();
void AddSC_custom_enchant_master_of_shadows();
void AddSC_custom_enchant_blood_and_guts();
void AddSC_custom_enchant_fury_of_the_titans();
void AddSC_custom_enchant_warriors_edge();
void AddSC_custom_enchant_dragon_warrior();
void AddSC_custom_enchant_wind_rager();
void AddSC_custom_enchant_blood_for_the_blood_god();
void AddSC_custom_enchant_titanic_mutilate();
void AddSC_custom_enchant_fury_frost();
void AddSC_custom_enchant_warrior_points();
void AddSC_custom_enchant_arcane_gunslinger();
void AddSC_custom_enchant_flashpoint_operative();
void AddSC_custom_enchant_dark_ranger();
void AddSC_custom_enchant_locust_ranger();
void AddSC_custom_enchant_beast_and_blade();
void AddSC_custom_enchant_fire_watch();
void AddSC_custom_enchant_mm_ret();
void AddSC_custom_enchant_strike_hit();
void AddSC_custom_enchant_stormstrike();
void AddSC_custom_enchant_templar_of_flame();
void AddSC_custom_enchant_elemental_assassin();
void AddSC_custom_enchant_knight_of_the_eclipse();
void AddSC_custom_enchant_white_walker();
void AddSC_custom_enchant_spell_shredder();
void AddSC_custom_enchant_one_with_the_light();
void AddSC_custom_enchant_lava_sweep();
void AddSC_custom_enchant_stormborn();
void AddSC_custom_enchant_molten_earth();
void AddSC_custom_enchant_ret_enh();
void AddSC_custom_enchant_ally_heal();
void AddSC_custom_enchant_bear_gate();
void AddSC_custom_enchant_block_hook();
void AddSC_custom_enchant_stormhammer();
void AddSC_custom_enchant_crimson_champion();
void AddSC_custom_enchant_corrupted_bear_form();
void AddSC_custom_enchant_carnage_incarnate();
void AddSC_custom_enchant_cauterizing_flames();
void AddSC_custom_enchant_cryotherapist();
void AddSC_custom_enchant_vampire_lord();
void AddSC_custom_enchant_grove_ranger();
void AddSC_custom_enchant_dark_surgeon();
void AddSC_custom_enchant_holy_radiance();
void AddSC_custom_enchant_dominant_word_shield();
void AddSC_custom_enchant_pet_specials();
void AddSC_custom_enchant_trap_damage();

// The name of this function should match:
// void Add${NameOfDirectory}Scripts()
void AddCustomScripts()
{
    AddSC_custom_xp_rates();
    AddSC_custom_pve_always_hit();
    AddSC_custom_healing_dummy();
    AddSC_custom_training_dummy();
    AddSC_custom_shapeshift_appearance();
    AddSC_custom_spell_potency();
    AddSC_custom_weapon_proficiency();
    AddSC_custom_haste_gcd();
    AddSC_custom_professions();
    AddSC_custom_gathering_ranks();
    AddSC_custom_crafting_missives();
    AddSC_custom_crafting_gems();
    AddSC_custom_crafting_enchants();
    AddSC_custom_crafting_runes();
    AddSC_custom_talent_ui();
    AddSC_custom_weapon_scaling();
    AddSC_custom_hero_test();
    AddSC_custom_hero();
    AddSC_custom_hero_class();
    AddSC_custom_hero_abilities();
    AddSC_custom_saved_builds();
    AddSC_custom_mystic_enchants();
    AddSC_custom_enchant_pure_shadow();
    AddSC_custom_enchant_frozen_chaos();
    AddSC_custom_enchant_arugal();
    AddSC_custom_enchant_harbinger();
    AddSC_custom_enchant_ice_lash();
    AddSC_custom_enchant_atonement();
    AddSC_custom_enchant_midnight_flames();
    AddSC_custom_enchant_hot_hands();
    AddSC_custom_enchant_warden();
    AddSC_custom_enchant_snowblind();
    AddSC_custom_enchant_fingers_of_death();
    AddSC_custom_enchant_consumed_by_fire();
    AddSC_custom_enchant_controlled_burn();
    AddSC_custom_enchant_frost_bomb();
    AddSC_custom_enchant_burning_darkness();
    AddSC_custom_enchant_harbinger_of_flame();
    AddSC_custom_enchant_amp_shadow_bolt();
    AddSC_custom_enchant_amp_arcane_missiles();
    AddSC_custom_enchant_amp_frostbolt();
    AddSC_custom_enchant_amp_chaos_bolt();
    AddSC_custom_enchant_amp_haunt();
    AddSC_custom_enchant_amp_wrath();
    AddSC_custom_enchant_amp_lava_lash();
    AddSC_custom_enchant_amp_smite();
    AddSC_custom_enchant_astral_bomber();
    AddSC_custom_enchant_verdant_convergence();
    AddSC_custom_enchant_winter_solstice();
    AddSC_custom_enchant_prophet_of_wrath();
    AddSC_custom_enchant_twilight_paragon();
    AddSC_custom_enchant_solar_flare();
    AddSC_custom_enchant_endless_agony();
    AddSC_custom_enchant_amp_ice_lance();
    AddSC_custom_enchant_amp_pyroblast();
    AddSC_custom_enchant_amp_holy_fire();
    AddSC_custom_enchant_arcane_thunder_seer();
    AddSC_custom_enchant_hydromancer();
    AddSC_custom_enchant_elemental_destruction();
    AddSC_custom_enchant_righteous_flames();
    AddSC_custom_enchant_holy_ascension();
    AddSC_custom_enchant_echoing_light();
    AddSC_custom_enchant_demonic_persistence();
    AddSC_custom_enchant_legacy_of_the_arcanist();
    AddSC_custom_enchant_amp_lightning_bolt();
    AddSC_custom_enchant_amp_exorcism();
    AddSC_custom_enchant_twins();
    AddSC_custom_enchant_master_of_shadows();
    AddSC_custom_enchant_blood_and_guts();
    AddSC_custom_enchant_fury_of_the_titans();
    AddSC_custom_enchant_warriors_edge();
    AddSC_custom_enchant_dragon_warrior();
    AddSC_custom_enchant_wind_rager();
    AddSC_custom_enchant_blood_for_the_blood_god();
    AddSC_custom_enchant_titanic_mutilate();
    AddSC_custom_enchant_fury_frost();
    AddSC_custom_enchant_warrior_points();
    AddSC_custom_enchant_arcane_gunslinger();
    AddSC_custom_enchant_flashpoint_operative();
    AddSC_custom_enchant_dark_ranger();
    AddSC_custom_enchant_locust_ranger();
    AddSC_custom_enchant_beast_and_blade();
    AddSC_custom_enchant_fire_watch();
    AddSC_custom_enchant_mm_ret();
    AddSC_custom_enchant_strike_hit();
    AddSC_custom_enchant_stormstrike();
    AddSC_custom_enchant_templar_of_flame();
    AddSC_custom_enchant_elemental_assassin();
    AddSC_custom_enchant_knight_of_the_eclipse();
    AddSC_custom_enchant_white_walker();
    AddSC_custom_enchant_spell_shredder();
    AddSC_custom_enchant_one_with_the_light();
    AddSC_custom_enchant_lava_sweep();
    AddSC_custom_enchant_stormborn();
    AddSC_custom_enchant_molten_earth();
    AddSC_custom_enchant_ret_enh();
    AddSC_custom_enchant_ally_heal();
    AddSC_custom_enchant_bear_gate();
    AddSC_custom_enchant_block_hook();
    AddSC_custom_enchant_stormhammer();
    AddSC_custom_enchant_crimson_champion();
    AddSC_custom_enchant_corrupted_bear_form();
    AddSC_custom_enchant_carnage_incarnate();
    AddSC_custom_enchant_cauterizing_flames();
    AddSC_custom_enchant_cryotherapist();
    AddSC_custom_enchant_vampire_lord();
    AddSC_custom_enchant_grove_ranger();
    AddSC_custom_enchant_dark_surgeon();
    AddSC_custom_enchant_holy_radiance();
    AddSC_custom_enchant_dominant_word_shield();
    AddSC_custom_enchant_pet_specials();
    AddSC_custom_enchant_trap_damage();
}
