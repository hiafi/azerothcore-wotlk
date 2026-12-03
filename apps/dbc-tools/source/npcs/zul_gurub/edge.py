"""
Zul'Gurub build WP-D8: The Edge of Madness (15082, 15083, 15084, 15085). STUB by WP-S0: WP-D8 owns this file from
now on (spells in its slice, its creatures, texts; HANDOFF section 3.7.8; SPEC lines 2189-2398). Wave 2: bound only
once BIND_WAVE_2 flips (W2-SETUP, with kWave2Bound); until then the stock ScriptName stays.
"""

from lib.dsl.registry import creature_template_columns

from ._common import BIND_WAVE_2, boss_columns

if BIND_WAVE_2:
    creature_template_columns(15082, **boss_columns('boss_edge_of_madness_rework'))
    creature_template_columns(15083, **boss_columns('boss_edge_of_madness_rework'))
    creature_template_columns(15084, **boss_columns('boss_edge_of_madness_rework'))
    creature_template_columns(15085, **boss_columns('boss_edge_of_madness_rework'))
