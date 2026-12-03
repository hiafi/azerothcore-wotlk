"""
Zul'Gurub build WP-D7: Gahz'ranka (15114). STUB by WP-S0: WP-D7 owns this file from now on (spells in its slice, its
creatures, texts; HANDOFF section 3.7.7; SPEC lines 1997-2188). Wave 2: bound only once BIND_WAVE_2 flips (W2-SETUP,
with kWave2Bound); until then the stock ScriptName stays.
"""

from lib.dsl.registry import creature_template_columns

from ._common import BIND_WAVE_2, boss_columns

if BIND_WAVE_2:
    creature_template_columns(15114, **boss_columns('boss_gahzranka_rework'))
