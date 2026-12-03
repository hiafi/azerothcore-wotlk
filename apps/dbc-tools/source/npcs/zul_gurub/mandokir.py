"""
Zul'Gurub build WP-D6: Bloodlord Mandokir (11382). STUB by WP-S0: WP-D6 owns this file from now on (spells in its
slice, its creatures, texts; HANDOFF section 3.7.6; SPEC lines 1778-1996). Wave 2: bound only once BIND_WAVE_2 flips
(W2-SETUP, with kWave2Bound); until then the stock ScriptName stays.
"""

from lib.dsl.registry import creature_template_columns

from ._common import BIND_WAVE_2, boss_columns

if BIND_WAVE_2:
    creature_template_columns(11382, **boss_columns('boss_mandokir_rework'))
