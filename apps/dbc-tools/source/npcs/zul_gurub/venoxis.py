"""
Zul'Gurub build WP-D2: High Priest Venoxis (14507). STUB by WP-S0: WP-D2 owns this file from now on (spells in its
slice, its creatures, texts; HANDOFF section 3.7.2; SPEC lines 784-1026). Bound now (wave 1): the ScriptName edit
below.
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_columns

creature_template_columns(14507, **boss_columns('boss_venoxis_rework'))
