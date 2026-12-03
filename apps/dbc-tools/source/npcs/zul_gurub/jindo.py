"""
Zul'Gurub build WP-D9: Jin'do the Hexxer (11380). STUB by WP-S0: WP-D9 owns this file from now on (spells in its
slice, its creatures, texts; HANDOFF section 3.7.9; SPEC lines 2399-2592). Wave 2: bound only once BIND_WAVE_2 flips
(W2-SETUP, with kWave2Bound); until then the stock ScriptName stays.
"""

from lib.dsl.registry import creature_template_columns

from ._common import BIND_WAVE_2, boss_columns

if BIND_WAVE_2:
    creature_template_columns(11380, **boss_columns('boss_jindo_rework'))
